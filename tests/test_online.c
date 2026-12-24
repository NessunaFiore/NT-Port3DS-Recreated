/* Hito 14: the online link against a fake relay: handshake, room list, delay, chopped and held back data,
   drops and reconnection, a full or missing room, the quota, and malformed data. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "nt_online.h"

typedef struct Fake {
    uint32_t now, delay;
    int refuse_open, status, chop;
    int alive, upgraded;
    char request[512];
    size_t request_len;
    uint8_t down[4096];
    size_t down_len, down_pos;
    uint32_t down_at;
    uint8_t up[4096];
    size_t up_len;
    const char *list;
    int opens;
} Fake;

static void feed(Fake *f, const void *data, size_t n)
{
    assert(f->down_len + n <= sizeof(f->down));
    memcpy(f->down + f->down_len, data, n);
    f->down_len += n;
    f->down_at = f->now + f->delay;
}

static void feed_frame(Fake *f, uint8_t op, const void *data, size_t n)
{
    const uint8_t head[2] = {(uint8_t)(0x80u | op), (uint8_t)n};
    feed(f, head, 2);
    feed(f, data, n);
}

static bool f_open(void *c)
{
    Fake *f = c;
    if (f->refuse_open) return false;
    ++f->opens;
    f->alive = 1;
    f->upgraded = 0;
    f->request_len = 0;
    f->down_len = f->down_pos = f->up_len = 0;
    return true;
}

static int f_write(void *c, const uint8_t *buf, size_t n)
{
    Fake *f = c;
    if (!f->alive) return -1;
    if (!f->upgraded) {
        char reply[128];
        assert(f->request_len + n < sizeof(f->request));
        memcpy(f->request + f->request_len, buf, n);
        f->request_len += n;
        f->request[f->request_len] = 0;
        if (!strstr(f->request, "\r\n\r\n")) return (int)n;
        f->upgraded = 1;
        (void)snprintf(reply, sizeof(reply), "HTTP/1.1 %d X\r\nA: b\r\n\r\n", f->status);
        feed(f, reply, strlen(reply));
        if (f->list) feed(f, f->list, strlen(f->list));
        return (int)n;
    }
    assert(f->up_len + n <= sizeof(f->up));
    memcpy(f->up + f->up_len, buf, n);
    f->up_len += n;
    return (int)n;
}

static int f_read(void *c, uint8_t *buf, size_t cap)
{
    Fake *f = c;
    size_t n = f->down_len - f->down_pos;
    if (!f->alive) return -1;
    if (f->now < f->down_at) return 0;
    if (!n) return f->list ? -1 : 0;
    if (n > cap) n = cap;
    if (f->chop && n > (size_t)f->chop) n = (size_t)f->chop;
    memcpy(buf, f->down + f->down_pos, n);
    f->down_pos += n;
    if (f->down_pos == f->down_len) f->down_pos = f->down_len = 0;
    return (int)n;
}

static void f_close(void *c) { ((Fake *)c)->alive = 0; }
static uint32_t f_ms(void *c) { return ((Fake *)c)->now; }
static void f_wait(void *c) { ((Fake *)c)->now += 5u; }

static NtOnline o;
static Fake f;

static void start(void)
{
    const NtOnlineIo io = {&f, f_open, f_read, f_write, f_close, f_ms, f_wait};
    memset(&f, 0, sizeof(f));
    f.status = 101;
    nt_online_init(&o, &io, 12345u);
}

static void pair(void)
{
    assert(nt_online_host(&o, "ANA B"));
    feed_frame(&f, 1, "peer", 4);
    f.now += f.delay;
    assert(nt_online_poll(&o) == NT_ONLINE_PAIRED);
}

/* the first unmasked client frame in `up` */
static size_t sent_frame(uint8_t *op, uint8_t *out)
{
    size_t n, i;
    if (f.up_len < 6u) return 0u;
    *op = f.up[0] & 0x0F;
    n = f.up[1] & 0x7F;
    assert((f.up[1] & 0x80) && n < 126u);
    for (i = 0; i < n; ++i) out[i] = f.up[6 + i] ^ f.up[2 + (i & 3)];
    memmove(f.up, f.up + 6 + n, f.up_len - 6 - n);
    f.up_len -= 6 + n;
    return n;
}

static void test_codes(void)
{
    char code[7];
    assert(nt_online_clean_code(" abc-d23 ", code) && !strcmp(code, "ABCD23"));
    assert(!nt_online_clean_code("ABCD2", code));
    assert(!nt_online_clean_code("ABCD234", code));
    assert(!nt_online_clean_code("ABCD01", code));
    assert(!nt_online_clean_code("ABC/?&", code));
}

static void test_host_pair_and_packets_over_a_slow_chopped_link(void)
{
    uint8_t buf[256], packet[200], op;
    unsigned i;
    start();
    f.delay = 250u;
    f.chop = 3;
    assert(nt_online_host(&o, "ANA B?&"));
    assert(o.state == NT_ONLINE_WAITING && strlen(o.code) == 6u);
    assert(strstr(f.request, "role=host") && strstr(f.request, "name=ANA%20B HTTP"));
    assert(!nt_online_send(&o, (const uint8_t *)"x", 1)); /* nobody to send to */
    feed_frame(&f, 1, "peer", 4);
    assert(nt_online_poll(&o) == NT_ONLINE_WAITING); /* still on its way */
    f.now += 250u;
    assert(nt_online_poll(&o) == NT_ONLINE_PAIRED);
    for (i = 0; i < 200; ++i) packet[i] = (uint8_t)i;
    assert(nt_online_send(&o, packet, 100));
    assert(sent_frame(&op, buf) == 100u && op == 2 && !memcmp(buf, packet, 100));
    feed_frame(&f, 2, packet, 120);
    feed_frame(&f, 2, packet, 7);
    f.now += 250u;
    for (i = 0; i < 40; ++i) (void)nt_online_poll(&o);
    assert(nt_online_recv(&o, buf, sizeof(buf)) == 120u && !memcmp(buf, packet, 120));
    assert(nt_online_recv(&o, buf, sizeof(buf)) == 7u);
    assert(nt_online_recv(&o, buf, sizeof(buf)) == 0u);
}

static void test_ping_measures_the_round_trip(void)
{
    uint8_t stamp[8], op;
    start();
    pair();
    f.up_len = 0;
    f.now += NT_ONLINE_PING_MS;
    (void)nt_online_poll(&o);
    assert(sent_frame(&op, stamp) == 4u && op == 9);
    f.now += 80u;
    feed_frame(&f, 10, stamp, 4);
    (void)nt_online_poll(&o);
    assert(o.rtt_ms == 80u);
}

static void test_drop_reconnects_and_the_grace_period_ends_it(void)
{
    uint32_t key;
    start();
    pair();
    key = o.key;
    f.alive = 0; /* our link drops */
    assert(nt_online_poll(&o) == NT_ONLINE_PAIRED && o.away);
    assert(nt_online_poll(&o) == NT_ONLINE_PAIRED && f.opens == 2);
    assert(o.key == key && strstr(f.request, "role=host"));
    feed_frame(&f, 1, "peer", 4);
    (void)nt_online_poll(&o);
    assert(!o.away);
    feed_frame(&f, 1, "gone", 4); /* theirs drops and never comes back */
    (void)nt_online_poll(&o);
    assert(o.away && o.state == NT_ONLINE_PAIRED);
    f.now += NT_ONLINE_GRACE_MS + 1u;
    assert(nt_online_poll(&o) == NT_ONLINE_FAILED && o.error == NT_ONLINE_LOST);
}

static void test_refusals_leaving_and_the_quota(void)
{
    start(); f.refuse_open = 1;
    assert(!nt_online_host(&o, "A") && o.error == NT_ONLINE_NO_NETWORK);
    start(); f.status = 404;
    assert(!nt_online_join(&o, "ABCDEF") && o.error == NT_ONLINE_NO_ROOM);
    start(); f.status = 409;
    assert(!nt_online_join(&o, "ABCDEF") && o.error == NT_ONLINE_ROOM_FULL);
    start(); f.status = 409;
    assert(!nt_online_host(&o, "A") && f.opens == 3); /* three codes, then give up */
    start(); f.status = 429;
    assert(!nt_online_host(&o, "A") && o.error == NT_ONLINE_BUSY && f.opens == 1);
    start(); f.status = 503;
    assert(!nt_online_join(&o, "ABCDEF") && o.error == NT_ONLINE_BUSY);
    start(); pair();
    feed_frame(&f, 1, "left", 4);
    assert(nt_online_poll(&o) == NT_ONLINE_FAILED && o.error == NT_ONLINE_PEER_LEFT);
    start(); pair(); f.up_len = 0;
    {
        uint8_t op, text[8];
        nt_online_stop(&o);
        assert(sent_frame(&op, text) == 3u && op == 1 && !memcmp(text, "bye", 3) && !f.alive);
    }
}

static void test_malformed_data_never_crashes(void)
{
    static const uint8_t bad[][4] = {{0x02, 1, 'x', 0}, {0xF2, 1, 'x', 0}, {0x82, 0x81, 0, 0},
                                     {0x82, 127, 0, 0}, {0x82, 126, 0xFF, 0xFF}};
    uint8_t junk[64], buf[256];
    unsigned i, round;
    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        start(); pair();
        feed(&f, bad[i], 4);
        assert(nt_online_poll(&o) == NT_ONLINE_FAILED);
    }
    start(); pair();
    for (round = 0; round < 2000; ++round) {
        uint32_t r = round * 2654435761u;
        for (i = 0; i < sizeof(junk); ++i) { r = r * 1103515245u + 12345u; junk[i] = (uint8_t)(r >> 16); }
        if (o.state != NT_ONLINE_PAIRED) pair();
        f.down_len = f.down_pos = 0;
        feed(&f, junk, sizeof(junk));
        (void)nt_online_poll(&o);
        while (nt_online_recv(&o, buf, sizeof(buf)) > 0u) {}
    }
}

static void test_room_list(void)
{
    start();
    f.status = 200;
    f.list = "ABCDEF ANA\nbad line\nGHJKLM BOB TWO\nZZZZZ0 X\nNPQRST CUT";
    assert(nt_online_list(&o) == 2u);
    assert(!strcmp(o.rooms[0].code, "ABCDEF") && !strcmp(o.rooms[0].name, "ANA"));
    assert(!strcmp(o.rooms[1].name, "BOB TWO"));
    assert(o.state == NT_ONLINE_IDLE && !f.alive);
}

int main(void)
{
    test_codes();
    test_host_pair_and_packets_over_a_slow_chopped_link();
    test_ping_measures_the_round_trip();
    test_drop_reconnects_and_the_grace_period_ends_it();
    test_refusals_leaving_and_the_quota();
    test_malformed_data_never_crashes();
    test_room_list();
    puts("test_online OK");
    return 0;
}
