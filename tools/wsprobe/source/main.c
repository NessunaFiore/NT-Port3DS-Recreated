/* Disposable probe for Hito 14, stage A: WebSocket round trip through the relay, at 30 messages a second.
   Plain ws:// on port 80. A: start / restart. B: 30 or 15 messages a second. START: quit and save. */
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

#include "ws_frame.h"

#define HOST "nt3ds-relay-probe.merimerixan.workers.dev"
#define PATH "/echo/PROBE1"
#define SOC_BYTES 0x100000u
#define MSG_BYTES 64u          /* about the size of a lockstep packet */
#define BUCKETS 200u           /* 5 ms each, up to 1 s */

typedef struct Stats {
    unsigned sent, received, over133, drops, errors;
    double sum_ms, min_ms, max_ms, net_sum_ms, net_max_ms;
    unsigned net_frames;
    unsigned hist[BUCKETS];
    u64 started;
} Stats;

static int s_fd = -1;
static int s_nodelay; /* 1 if the socket accepted TCP_NODELAY */
static uint8_t s_in[2048];
static size_t s_len;
static Stats s;
static char s_status[64] = "Pulsa A para conectar";

static double ms_since(u64 tick) { return (double)(svcGetSystemTick() - tick) * 1000.0 / SYSCLOCK_ARM11; }

static void disconnect(const char *why)
{
    if (s_fd >= 0) { close(s_fd); s_fd = -1; ++s.drops; }
    snprintf(s_status, sizeof s_status, "%s (errno %d)", why, errno);
}

static bool connect_ws(void)
{
    static const char request[] =
        "GET " PATH " HTTP/1.1\r\nHost: " HOST "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
        "Sec-WebSocket-Key: bnQzZHMtcHJvYmUta2V5IQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
    struct addrinfo hints, *res = NULL;
    size_t got = 0u;
    char reply[1024];

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(HOST, "80", &hints, &res) != 0) { snprintf(s_status, sizeof s_status, "DNS fallo"); return false; }
    s_fd = socket(res->ai_family, res->ai_socktype, 0);
    if (s_fd < 0 || connect(s_fd, res->ai_addr, res->ai_addrlen) != 0) {
        freeaddrinfo(res);
        disconnect("No conecta");
        return false;
    }
    freeaddrinfo(res);
    {
        const int on = 1;
        s_nodelay = setsockopt(s_fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on) == 0;
    }
    if (send(s_fd, request, sizeof request - 1u, 0) != (ssize_t)(sizeof request - 1u)) { disconnect("No envia"); return false; }
    /* One byte at a time, so that no frame byte is eaten with the headers. Runs once. */
    while (got < sizeof reply - 1u) {
        if (recv(s_fd, reply + got, 1, 0) != 1) { disconnect("Sin respuesta"); return false; }
        ++got;
        if (got >= 4u && memcmp(reply + got - 4u, "\r\n\r\n", 4) == 0) break;
    }
    reply[got] = 0;
    if (strncmp(reply, "HTTP/1.1 101", 12) != 0) {
        reply[strcspn(reply, "\r\n")] = 0;
        snprintf(s_status, sizeof s_status, "Rechazado: %.40s", reply);
        close(s_fd);
        s_fd = -1;
        return false;
    }
    fcntl(s_fd, F_SETFL, fcntl(s_fd, F_GETFL, 0) | O_NONBLOCK);
    s_len = 0u;
    snprintf(s_status, sizeof s_status, "Conectado");
    return true;
}

static void send_frame(uint8_t opcode, const uint8_t *data, size_t n)
{
    uint8_t out[WS_PAYLOAD_MAX + 8u], mask[4];
    const u32 r = (u32)svcGetSystemTick();
    size_t size;
    memcpy(mask, &r, 4);
    size = ws_encode(out, opcode, data, n, mask);
    if (send(s_fd, out, size, 0) != (ssize_t)size) disconnect("Envio cortado");
}

static void receive(void)
{
    while (s_fd >= 0) {
        const ssize_t got = recv(s_fd, s_in + s_len, sizeof s_in - s_len, 0);
        if (got == 0) { disconnect("El servidor cerro"); return; }
        if (got < 0) {
            if (errno != EWOULDBLOCK && errno != EAGAIN) disconnect("Recepcion fallida");
            return;
        }
        s_len += (size_t)got;
        for (;;) {
            uint8_t op;
            const uint8_t *p;
            size_t n;
            const int used = ws_decode(s_in, s_len, &op, &p, &n);
            if (used == 0) break;
            if (used < 0) { disconnect("Trama invalida"); return; }
            if (op == WS_OP_CLOSE) { disconnect("Cierre del servidor"); return; }
            if (op == WS_OP_PING) send_frame(WS_OP_PONG, p, n);
            if (op == WS_OP_BINARY && n == MSG_BYTES) {
                u64 when;
                double ms;
                unsigned b;
                memcpy(&when, p, sizeof when);
                ms = ms_since(when);
                b = (unsigned)(ms / 5.0);
                ++s.received;
                s.sum_ms += ms;
                if (ms < s.min_ms) s.min_ms = ms;
                if (ms > s.max_ms) s.max_ms = ms;
                if (ms > 133.0) ++s.over133;
                ++s.hist[b < BUCKETS ? b : BUCKETS - 1u];
            }
            if (s_fd < 0) return;
            memmove(s_in, s_in + used, s_len - (size_t)used);
            s_len -= (size_t)used;
        }
    }
}

static unsigned percentile(unsigned pct)
{
    unsigned i, seen = 0u;
    const unsigned want = (s.received * pct + 99u) / 100u;
    for (i = 0u; i < BUCKETS; ++i) {
        seen += s.hist[i];
        if (seen >= want) break;
    }
    return (i + 1u) * 5u;
}

static void report(FILE *f, unsigned rate)
{
    const double secs = s.started ? ms_since(s.started) / 1000.0 : 0.0;
    fprintf(f, "%s\n%u msg/s  %.0f s  nodelay %d\n", s_status, rate, secs, s_nodelay);
    fprintf(f, "enviados %u  recibidos %u  cortes %u\n", s.sent, s.received, s.drops);
    if (s.received) {
        fprintf(f, "ida y vuelta ms: min %.0f media %.0f max %.0f\n", s.min_ms, s.sum_ms / s.received, s.max_ms);
        fprintf(f, "p50 %u  p95 %u  p99 %u\n", percentile(50u), percentile(95u), percentile(99u));
        fprintf(f, "por encima de 133 ms: %.1f%%\n", 100.0 * s.over133 / s.received);
    }
    if (s.net_frames)
        fprintf(f, "CPU de red por cuadro ms: media %.2f max %.2f\n", s.net_sum_ms / s.net_frames, s.net_max_ms);
}

int main(void)
{
    u32 *soc;
    unsigned rate = 30u, frame = 0u;
    uint8_t msg[MSG_BYTES] = {0};

    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);
    soc = (u32 *)memalign(0x1000, SOC_BYTES);
    if (!soc || R_FAILED(socInit(soc, SOC_BYTES))) snprintf(s_status, sizeof s_status, "socInit fallo");

    while (aptMainLoop()) {
        u32 down;
        u64 t0;
        hidScanInput();
        down = hidKeysDown();
        if (down & KEY_START) break;
        if (down & KEY_B) rate = rate == 30u ? 15u : 30u;
        if (down & KEY_A) {
            if (s_fd >= 0) { close(s_fd); s_fd = -1; }
            memset(&s, 0, sizeof s);
            s.min_ms = 1e9;
            if (connect_ws()) s.started = svcGetSystemTick();
        }
        t0 = svcGetSystemTick();
        if (s_fd >= 0) {
            if (rate == 30u || (frame & 1u) == 0u) {
                const u64 now = svcGetSystemTick();
                memcpy(msg, &now, sizeof now);
                send_frame(WS_OP_BINARY, msg, sizeof msg);
                ++s.sent;
            }
            if (s_fd >= 0) receive();
            {
                const double ms = ms_since(t0);
                s.net_sum_ms += ms;
                if (ms > s.net_max_ms) s.net_max_ms = ms;
                ++s.net_frames;
            }
        }
        if (frame % 15u == 0u) {
            consoleClear();
            printf("Sonda del relevo (ws, puerto 80)\nA conectar  B 30/15  START salir\n\n");
            report(stdout, rate);
        }
        ++frame;
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
        gspWaitForVBlank(); /* 30 frames a second, like the game */
    }
    {
        FILE *f = fopen("sdmc:/nt3ds_wsprobe.txt", "a");
        if (f) { report(f, rate); fputs("----\n", f); fclose(f); }
    }
    if (s_fd >= 0) close(s_fd);
    socExit();
    free(soc);
    gfxExit();
    return 0;
}
