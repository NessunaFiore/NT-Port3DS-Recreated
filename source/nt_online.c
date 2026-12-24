#include "nt_online.h"

#include <stdio.h>
#include <string.h>

#define OP_TEXT 0x1u
#define OP_BINARY 0x2u
#define OP_CLOSE 0x8u
#define OP_PING 0x9u
#define OP_PONG 0xAu
static const char k_alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; /* no I, O, 0, 1 */

static uint32_t next_random(NtOnline *o)
{
    o->rng ^= o->rng << 13;
    o->rng ^= o->rng >> 17;
    o->rng ^= o->rng << 5;
    return o->rng;
}

void nt_online_init(NtOnline *o, const NtOnlineIo *io, uint32_t seed)
{
    memset(o, 0, sizeof(*o));
    o->io = *io;
    o->rng = seed ? seed : 0x3D5u;
    o->key = next_random(o);
}

bool nt_online_clean_code(const char *typed, char *out)
{
    size_t n = 0u;
    for (; typed && *typed; ++typed) {
        char c = *typed;
        if (c == ' ' || c == '-') continue;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (n >= NT_ONLINE_CODE_LEN || !strchr(k_alphabet, c)) return false;
        out[n++] = c;
    }
    out[n] = '\0';
    return n == NT_ONLINE_CODE_LEN;
}

static void shut(NtOnline *o)
{
    if (o->open) o->io.close(o->io.ctx);
    o->open = 0u;
    o->in_len = o->out_len = 0u;
}

static void fail(NtOnline *o, NtOnlineError error)
{
    shut(o);
    o->state = NT_ONLINE_FAILED;
    o->error = error;
}

static bool flush_out(NtOnline *o)
{
    while (o->open && o->out_len) {
        const int sent = o->io.write(o->io.ctx, o->out, o->out_len);
        if (sent < 0) return false;
        if (sent == 0) break;
        o->out_len -= (size_t)sent;
        memmove(o->out, o->out + sent, o->out_len);
    }
    return true;
}

/* One masked client frame. False if it does not fit: the link is too far behind to be any use. */
static bool queue_frame(NtOnline *o, uint8_t opcode, const uint8_t *data, size_t n)
{
    uint8_t *p = o->out + o->out_len;
    const uint32_t r = next_random(o);
    uint8_t mask[4];
    size_t i, head = n < 126u ? 2u : 4u;
    if (n > NT_ONLINE_PACKET_MAX || o->out_len + head + 4u + n > sizeof(o->out)) return false;
    memcpy(mask, &r, 4u);
    p[0] = (uint8_t)(0x80u | opcode);
    if (n < 126u) p[1] = (uint8_t)(0x80u | n);
    else { p[1] = 0x80u | 126u; p[2] = (uint8_t)(n >> 8); p[3] = (uint8_t)n; }
    for (i = 0u; i < 4u; ++i) p[head + i] = mask[i];
    for (i = 0u; i < n; ++i) p[head + 4u + i] = (uint8_t)(data[i] ^ mask[i & 3u]);
    o->out_len += head + 4u + n;
    return true;
}

/* Sends a request and reads the reply's headers, a byte at a time so no frame byte is eaten. */
static int http_ask(NtOnline *o, const char *request)
{
    char head[768];
    size_t got = 0u, left = strlen(request);
    const uint8_t *from = (const uint8_t *)request;
    const uint32_t start = o->io.ms(o->io.ctx);
    int status = 0;
    if (!o->io.open(o->io.ctx)) return 0;
    o->open = 1u;
    while (left) {
        const int sent = o->io.write(o->io.ctx, from, left);
        if (sent < 0 || o->io.ms(o->io.ctx) - start > NT_ONLINE_HELLO_MS) return 0;
        if (sent == 0) o->io.wait(o->io.ctx);
        from += sent;
        left -= (size_t)sent;
    }
    while (got < sizeof(head) - 1u) {
        uint8_t c;
        const int r = o->io.read(o->io.ctx, &c, 1u);
        if (r < 0 || o->io.ms(o->io.ctx) - start > NT_ONLINE_HELLO_MS) return 0;
        if (r == 0) { o->io.wait(o->io.ctx); continue; }
        head[got++] = (char)c;
        if (got >= 4u && memcmp(head + got - 4u, "\r\n\r\n", 4u) == 0) {
            head[got] = '\0';
            if (sscanf(head, "HTTP/1.%*d %d", &status) != 1) return 0;
            return status;
        }
    }
    return 0;
}

static NtOnlineError error_for(int status)
{
    if (status == 404) return NT_ONLINE_NO_ROOM;
    if (status == 409) return NT_ONLINE_ROOM_FULL;
    if (status == 429 || status >= 500) return NT_ONLINE_BUSY;
    return NT_ONLINE_NO_NETWORK;
}

/* Opens the room's WebSocket. Returns the HTTP status (101 on success, 0 if the network failed). */
static int open_room(NtOnline *o)
{
    char request[384], name[NT_ONLINE_NAME_MAX * 3u];
    size_t i, n = 0u;
    int status;
    for (i = 0u; o->name[i]; ++i) {
        if (o->name[i] == ' ') { memcpy(name + n, "%20", 3u); n += 3u; }
        else name[n++] = o->name[i];
    }
    name[n] = '\0';
    (void)snprintf(request, sizeof(request),
        "GET /room/%s?role=%s&key=%08lx&name=%s HTTP/1.1\r\nHost: nt3ds-relay.merimerixan.workers.dev\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Key: bnQzZHMtcmVsYXkta2V5IQ==\r\nSec-WebSocket-Version: 13\r\n\r\n",
        o->code, o->host ? "host" : "guest", (unsigned long)o->key, name);
    shut(o);
    status = http_ask(o, request);
    if (status != 101) shut(o);
    return status;
}

static void reset_room(NtOnline *o)
{
    shut(o);
    o->state = NT_ONLINE_IDLE;
    o->error = NT_ONLINE_OK;
    o->away = 0u;
    o->rtt_ms = 0u;
    o->queue_head = o->queue_count = 0u;
}

static bool enter(NtOnline *o)
{
    const int status = open_room(o);
    if (status != 101) { fail(o, error_for(status)); return false; }
    o->state = NT_ONLINE_WAITING;
    o->ping_ms = o->io.ms(o->io.ctx);
    return true;
}

bool nt_online_host(NtOnline *o, const char *name)
{
    unsigned tries, i;
    size_t n = 0u;
    reset_room(o);
    o->host = 1u;
    for (; name && *name && n + 1u < sizeof(o->name); ++name) {
        const char c = *name;
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '-') o->name[n++] = c;
    }
    o->name[n] = '\0';
    for (tries = 0u; tries < 3u; ++tries) { /* a taken code: try another */
        for (i = 0u; i < NT_ONLINE_CODE_LEN; ++i) o->code[i] = k_alphabet[next_random(o) % (sizeof(k_alphabet) - 1u)];
        o->code[NT_ONLINE_CODE_LEN] = '\0';
        if (enter(o)) return true;
        if (o->error != NT_ONLINE_ROOM_FULL) break;
        o->state = NT_ONLINE_IDLE;
    }
    return false;
}

bool nt_online_join(NtOnline *o, const char *code)
{
    reset_room(o);
    o->host = 0u;
    o->name[0] = '\0';
    if (!nt_online_clean_code(code, o->code)) { fail(o, NT_ONLINE_NO_ROOM); return false; }
    return enter(o);
}

size_t nt_online_list(NtOnline *o)
{
    static const char request[] = "GET /list HTTP/1.0\r\nHost: nt3ds-relay.merimerixan.workers.dev\r\nConnection: close\r\n\r\n";
    char body[512];
    size_t got = 0u;
    uint32_t start;
    char *line;
    int status;
    reset_room(o);
    o->room_count = 0u;
    status = http_ask(o, request);
    if (status != 200) { fail(o, error_for(status)); return 0u; }
    start = o->io.ms(o->io.ctx);
    while (got < sizeof(body) - 1u && o->io.ms(o->io.ctx) - start <= NT_ONLINE_HELLO_MS) {
        const int r = o->io.read(o->io.ctx, (uint8_t *)body + got, sizeof(body) - 1u - got);
        if (r < 0) break;
        if (r == 0) o->io.wait(o->io.ctx);
        got += (size_t)r;
    }
    body[got] = '\0';
    shut(o);
    for (line = body; *line && o->room_count < NT_ONLINE_ROOMS_MAX;) {
        char *end = strchr(line, '\n');
        NtOnlineRoom *room = &o->rooms[o->room_count];
        if (!end) break; /* a cut line is not a room */
        *end = '\0';
        if (strlen(line) > NT_ONLINE_CODE_LEN + 1u && line[NT_ONLINE_CODE_LEN] == ' ') {
            char code[NT_ONLINE_CODE_LEN + 1u];
            memcpy(code, line, NT_ONLINE_CODE_LEN);
            code[NT_ONLINE_CODE_LEN] = '\0';
            if (nt_online_clean_code(code, room->code)) {
                (void)snprintf(room->name, sizeof(room->name), "%s", line + NT_ONLINE_CODE_LEN + 1u);
                ++o->room_count;
            }
        }
        line = end + 1;
    }
    return o->room_count;
}

/* The socket died. Try to come back to a room that was already paired; anything else is over. */
static void dropped(NtOnline *o, uint32_t now)
{
    shut(o);
    if (o->state != NT_ONLINE_PAIRED) { fail(o, NT_ONLINE_LOST); return; }
    if (!o->away) { o->away = 1u; o->away_ms = now; }
    o->retry_ms = now;
}

static void take_frame(NtOnline *o, uint8_t opcode, const uint8_t *data, size_t n, uint32_t now)
{
    if (opcode == OP_BINARY && n) {
        const unsigned slot = (o->queue_head + o->queue_count) % 16u;
        if (o->queue_count == 16u) o->queue_head = (o->queue_head + 1u) % 16u; /* oldest goes: lockstep resends */
        else ++o->queue_count;
        memcpy(o->queue[slot], data, n);
        o->queue_size[slot] = (uint16_t)n;
    } else if (opcode == OP_TEXT && n == 4u && memcmp(data, "peer", 4u) == 0) {
        o->state = NT_ONLINE_PAIRED;
        o->away = 0u;
    } else if (opcode == OP_TEXT && n == 4u && memcmp(data, "gone", 4u) == 0) {
        if (o->state == NT_ONLINE_PAIRED && !o->away) { o->away = 1u; o->away_ms = now; }
    } else if (opcode == OP_TEXT && n == 4u && memcmp(data, "left", 4u) == 0) {
        fail(o, NT_ONLINE_PEER_LEFT);
    } else if (opcode == OP_PING) {
        (void)queue_frame(o, OP_PONG, data, n);
    } else if (opcode == OP_PONG && n == 4u) {
        uint32_t sent;
        memcpy(&sent, data, 4u);
        o->rtt_ms = now - sent ? now - sent : 1u;
    } else if (opcode == OP_CLOSE) {
        dropped(o, now);
    }
}

static void pump_in(NtOnline *o, uint32_t now)
{
    unsigned reads;
    for (reads = 0u; o->open && reads < 8u; ++reads) {
        const int r = o->io.read(o->io.ctx, o->in + o->in_len, sizeof(o->in) - o->in_len);
        if (r < 0) { dropped(o, now); return; }
        if (r == 0) return;
        o->in_len += (size_t)r;
        while (o->open && o->in_len >= 2u) {
            size_t size = o->in[1] & 0x7Fu, head = 2u;
            /* the relay sends whole, unmasked, short frames: anything else is not the relay */
            if (!(o->in[0] & 0x80u) || (o->in[0] & 0x70u) || (o->in[1] & 0x80u) || size == 127u) {
                fail(o, NT_ONLINE_LOST);
                return;
            }
            if (size == 126u) {
                if (o->in_len < 4u) break;
                size = ((size_t)o->in[2] << 8) | o->in[3];
                head = 4u;
            }
            if (size > NT_ONLINE_PACKET_MAX) { fail(o, NT_ONLINE_LOST); return; }
            if (o->in_len < head + size) break;
            take_frame(o, (uint8_t)(o->in[0] & 0x0Fu), o->in + head, size, now);
            if (!o->open) return;
            o->in_len -= head + size;
            memmove(o->in, o->in + head + size, o->in_len);
        }
    }
}

NtOnlineState nt_online_poll(NtOnline *o)
{
    uint32_t now;
    if (o->state != NT_ONLINE_WAITING && o->state != NT_ONLINE_PAIRED) return o->state;
    now = o->io.ms(o->io.ctx);
    if (o->away && now - o->away_ms > NT_ONLINE_GRACE_MS) { fail(o, NT_ONLINE_LOST); return o->state; }
    if (!o->open) {
        if ((int32_t)(now - o->retry_ms) >= 0) {
            const int status = open_room(o);
            now = o->io.ms(o->io.ctx);
            if (status == 101) o->ping_ms = now; /* "peer" clears the wait */
            else if (status == 404 || status == 409) fail(o, error_for(status));
            else o->retry_ms = now + NT_ONLINE_RETRY_MS;
        }
        return o->state;
    }
    if (now - o->ping_ms >= NT_ONLINE_PING_MS) {
        uint8_t stamp[4];
        memcpy(stamp, &now, 4u);
        (void)queue_frame(o, OP_PING, stamp, 4u);
        o->ping_ms = now;
    }
    if (!flush_out(o)) { dropped(o, now); return o->state; }
    pump_in(o, now);
    return o->state;
}

size_t nt_online_recv(NtOnline *o, uint8_t *buf, size_t capacity)
{
    size_t n;
    if (!o->queue_count) return 0u;
    n = o->queue_size[o->queue_head];
    if (n > capacity) n = 0u;
    else memcpy(buf, o->queue[o->queue_head], n);
    o->queue_head = (o->queue_head + 1u) % 16u;
    --o->queue_count;
    return n;
}

bool nt_online_send(NtOnline *o, const uint8_t *buf, size_t size)
{
    if (o->state != NT_ONLINE_PAIRED || !o->open || !size) return false;
    if (!queue_frame(o, OP_BINARY, buf, size)) return false;
    if (!flush_out(o)) { dropped(o, o->io.ms(o->io.ctx)); return false; }
    return true;
}

void nt_online_stop(NtOnline *o)
{
    if (o->open && queue_frame(o, OP_TEXT, (const uint8_t *)"bye", 3u)) (void)flush_out(o);
    reset_room(o);
}
