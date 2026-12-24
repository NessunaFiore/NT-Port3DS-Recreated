#include "nt3ds_link.h"

#include <3ds.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "nt_online.h"

#define SOC_BYTES 0x80000u
#define RELAY_HOST "nt3ds-relay.merimerixan.workers.dev"

static u32 *s_soc;
static int s_fd = -1;
static bool s_online;
static NtOnline s_net;
static char s_trace[48] = "-"; /* the last network step that failed, for the screen and the log */

static void trace(const char *step, int code) { (void)snprintf(s_trace, sizeof(s_trace), "%s %d", step, code); }

/* ---- sockets for NtOnline ---- */
static void tcp_close(void *ctx)
{
    (void)ctx;
    if (s_fd >= 0) close(s_fd);
    s_fd = -1;
}

static bool tcp_open(void *ctx)
{
    struct addrinfo hints, *res = NULL;
    const int on = 1;
    int error;
    tcp_close(ctx);
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    error = getaddrinfo(RELAY_HOST, "80", &hints, &res);
    if (error != 0) { trace("dns", error); return false; }
    s_fd = socket(res->ai_family, res->ai_socktype, 0);
    if (s_fd < 0) trace("socket", errno);
    /* Connect while still blocking: a non blocking connect reports "try again" (errno 11) on the console. */
    else if (connect(s_fd, res->ai_addr, res->ai_addrlen) != 0) { trace("connect", errno); tcp_close(ctx); }
    freeaddrinfo(res);
    if (s_fd < 0) return false;
    fcntl(s_fd, F_SETFL, fcntl(s_fd, F_GETFL, 0) | O_NONBLOCK);
    (void)setsockopt(s_fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
    trace("ok", 0);
    return true;
}

static int tcp_read(void *ctx, uint8_t *buf, size_t capacity)
{
    ssize_t got;
    (void)ctx;
    if (s_fd < 0) return -1;
    got = recv(s_fd, buf, capacity, 0);
    if (got > 0) return (int)got;
    return got < 0 && (errno == EWOULDBLOCK || errno == EAGAIN) ? 0 : -1;
}

static int tcp_write(void *ctx, const uint8_t *buf, size_t size)
{
    ssize_t sent;
    (void)ctx;
    if (s_fd < 0) return -1;
    sent = send(s_fd, buf, size, 0);
    if (sent >= 0) return (int)sent;
    return errno == EWOULDBLOCK || errno == EAGAIN ? 0 : -1;
}

static uint32_t tcp_ms(void *ctx) { (void)ctx; return (uint32_t)osGetTime(); }
static void tcp_wait(void *ctx) { (void)ctx; svcSleepThread(5000000LL); }

static bool net_start(void)
{
    const NtOnlineIo io = {NULL, tcp_open, tcp_read, tcp_write, tcp_close, tcp_ms, tcp_wait};
    if (s_soc) return true;
    s_soc = (u32 *)memalign(0x1000, SOC_BYTES);
    if (!s_soc) { trace("memoria", 0); return false; }
    const Result started = socInit(s_soc, SOC_BYTES);
    if (R_FAILED(started)) {
        trace("socinit", (int)started);
        free(s_soc);
        s_soc = NULL;
        return false;
    }
    nt_online_init(&s_net, &io, (uint32_t)svcGetSystemTick() ^ (uint32_t)osGetTime());
    return true;
}

/* ---- the link ---- */
bool nt_link_select(bool online)
{
    nt_link_stop();
    s_online = online;
    return !online || net_start();
}

bool nt_link_online(void) { return s_online; }

bool nt_link_host(const char *name)
{
    return s_online ? s_soc && nt_online_host(&s_net, name) : nt3ds_uds_host(name);
}

size_t nt_link_scan(NtUdsRoom *rooms, size_t max)
{
    size_t i, n;
    if (!s_online) return nt3ds_uds_scan(rooms, max);
    if (!s_soc) return 0u;
    n = nt_online_list(&s_net);
    if (n > max) n = max;
    for (i = 0u; i < n; ++i) (void)snprintf(rooms[i].name, sizeof(rooms[i].name), "%s", s_net.rooms[i].name);
    return n;
}

bool nt_link_join_room(size_t index)
{
    char code[NT_ONLINE_CODE_LEN + 1u];
    if (!s_online) return nt3ds_uds_join_room(index);
    if (!s_soc || index >= s_net.room_count) return false;
    memcpy(code, s_net.rooms[index].code, sizeof(code));
    return nt_online_join(&s_net, code);
}

bool nt_link_join_code(const char *typed) { return s_online && s_soc && nt_online_join(&s_net, typed); }

const char *nt_link_code(void)
{
    return s_online && (s_net.state == NT_ONLINE_WAITING || s_net.state == NT_ONLINE_PAIRED) ? s_net.code : "";
}

unsigned nt_link_ping(void) { return s_online ? s_net.rtt_ms : 0u; }

bool nt_link_away(void) { return s_online && s_net.state == NT_ONLINE_PAIRED && s_net.away; }

const char *nt_link_problem(bool english)
{
    if (!s_online) return NULL;
    switch (s_net.error) {
    case NT_ONLINE_NO_NETWORK: return english ? "NO CONNECTION" : "SIN CONEXION";
    case NT_ONLINE_NO_ROOM: return english ? "ROOM NOT FOUND" : "LA SALA NO EXISTE";
    case NT_ONLINE_ROOM_FULL: return english ? "THE ROOM IS FULL" : "LA SALA ESTA LLENA";
    case NT_ONLINE_BUSY: return english ? "SERVER BUSY, TRY LATER" : "SERVIDOR OCUPADO";
    case NT_ONLINE_PEER_LEFT: return english ? "THE OTHER PLAYER LEFT" : "EL OTRO JUGADOR SE FUE";
    case NT_ONLINE_LOST: return english ? "CONNECTION LOST" : "SE PERDIO LA CONEXION";
    default: return NULL;
    }
}

NtUdsState nt_link_poll(void)
{
    if (!s_online) return nt3ds_uds_poll();
    switch (nt_online_poll(&s_net)) {
    case NT_ONLINE_WAITING: return NT_UDS_HOSTING;
    case NT_ONLINE_PAIRED: return NT_UDS_CONNECTED;
    case NT_ONLINE_FAILED: return NT_UDS_ERROR;
    default: return NT_UDS_IDLE;
    }
}

size_t nt_link_recv(uint8_t *buf, size_t capacity)
{
    if (!s_online) return nt3ds_uds_recv(buf, capacity);
    if (!s_net.queue_count) (void)nt_online_poll(&s_net); /* the screens read without polling */
    return nt_online_recv(&s_net, buf, capacity);
}

bool nt_link_send(const uint8_t *buf, size_t size)
{
    return s_online ? nt_online_send(&s_net, buf, size) : nt3ds_uds_send(buf, size);
}

void nt_link_stop(void)
{
    if (s_online) {
        if (s_soc) nt_online_stop(&s_net);
    } else {
        nt3ds_uds_stop();
    }
}

const char *nt_link_trace(void) { return s_trace; }

void nt_link_exit(void)
{
    nt_link_stop();
    tcp_close(NULL);
    if (s_soc) {
        socExit();
        free(s_soc);
        s_soc = NULL;
    }
}
