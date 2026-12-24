/* Hito 12, stage D: the lockstep layer over a bad link. Two games, one per "console", exchange only inputs
   through packets that get lost, delayed, duplicated and reordered; they must stay identical. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "nt_coop.h"
#include "nt_fingerprint.h"
#include "nt_gameplay.h"
#include "nt_replay_selftest.h"

#define LINK_CAP 256u

typedef struct LinkPacket {
    uint8_t data[NT_COOP_PACKET_MAX];
    size_t size;
    uint32_t due;
    uint8_t used;
} LinkPacket;

typedef struct Link {
    LinkPacket q[LINK_CAP];
    uint32_t rng;
    unsigned loss_pct, max_delay, dup_pct;
} Link;

static uint32_t link_rand(Link *l)
{
    l->rng = l->rng * 1664525u + 1013904223u;
    return l->rng >> 8;
}

static void link_send(Link *l, const uint8_t *data, size_t size, uint32_t now)
{
    unsigned copies = 1u + (link_rand(l) % 100u < l->dup_pct ? 1u : 0u), c;
    if (link_rand(l) % 100u < l->loss_pct) return;
    for (c = 0u; c < copies; ++c) {
        unsigned i;
        for (i = 0u; i < LINK_CAP; ++i) if (!l->q[i].used) break;
        if (i == LINK_CAP) return;
        memcpy(l->q[i].data, data, size);
        l->q[i].size = size;
        l->q[i].due = now + link_rand(l) % (l->max_delay + 1u);
        l->q[i].used = 1u;
    }
}

static void link_deliver(Link *l, NtCoop *to, uint32_t now)
{
    unsigned i;
    for (i = 0u; i < LINK_CAP; ++i)
        if (l->q[i].used && l->q[i].due <= now) {
            (void)nt_coop_receive(to, l->q[i].data, l->q[i].size);
            l->q[i].used = 0u;
        }
}

static NtGameInput idle_input(void)
{
    NtGameInput in;
    memset(&in, 0, sizeof(in));
    in.aim_valid = true;
    return in;
}

/* what each console's player does at the n-th input it records */
static NtGameInput host_script(uint32_t n) { return nt_input_quantize(nt_replay_script_input(n)); }

static NtGameInput guest_script(uint32_t n)
{
    NtGameInput in = idle_input();
    switch ((n / 40u) % 4u) {
    case 0u: in.move_x = 1.0f; break;
    case 1u: in.move_y = 1.0f; break;
    case 2u: in.move_x = -1.0f; break;
    default: in.move_y = -1.0f; break;
    }
    in.aim_degrees = 180.0f;
    in.fire_held = (n / 25u) % 2u == 0u;
    in.fire_pressed = in.fire_held && n % 25u == 0u;
    return nt_input_quantize(in);
}

static void start_game(NtGame *g, uint32_t seed)
{
    static uint8_t tiles[48u * 48u];
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(g, seed);
    nt_game_set_level(g, tiles, 48u, 48u, 20u, 20u);
    nt_game_set_character(g, 1u);
    g->ammo[1] = g->ammo[2] = g->ammo[3] = 200u;
    g->debug_run_godmode = 1u;
    assert(nt_game_enable_second_player(g, 2u));
}

static NtGame g_a, g_b, g_ref;

static uint32_t reference(uint32_t seed, uint32_t ticks)
{
    uint32_t t;
    start_game(&g_ref, seed);
    for (t = 0u; t < ticks; ++t) {
        NtGameInput p0 = idle_input(), p1 = idle_input();
        if (t >= NT_COOP_DELAY_TICKS) { p0 = host_script(t); p1 = guest_script(t); }
        nt_game_step2(&g_ref, nt_input_quantize(p0), nt_input_quantize(p1));
    }
    return nt_game_fingerprint(&g_ref);
}

static void run_link(unsigned loss, unsigned max_delay, unsigned dup, uint32_t seed, uint32_t ticks, uint32_t *stalls)
{
    static Link ab, ba;
    static NtCoop ca, cb;
    uint32_t frame;
    uint8_t pkt[NT_COOP_PACKET_MAX];
    size_t n;
    memset(&ab, 0, sizeof(ab)); memset(&ba, 0, sizeof(ba));
    ab.rng = 0x1234u + seed; ba.rng = 0x9876u + seed;
    ab.loss_pct = ba.loss_pct = loss; ab.max_delay = ba.max_delay = max_delay; ab.dup_pct = ba.dup_pct = dup;
    start_game(&g_a, seed); start_game(&g_b, seed);
    nt_coop_init(&ca, NT_COOP_ROLE_HOST); nt_coop_init(&cb, NT_COOP_ROLE_GUEST);
    for (frame = 0u; frame < ticks * 40u && (ca.tick < ticks || cb.tick < ticks); ++frame) {
        n = nt_coop_make_packet(&ca, pkt); if (n) link_send(&ab, pkt, n, frame);
        n = nt_coop_make_packet(&cb, pkt); if (n) link_send(&ba, pkt, n, frame);
        link_deliver(&ab, &cb, frame);
        link_deliver(&ba, &ca, frame);
        if (ca.tick < ticks) (void)nt_coop_try_step(&ca, &g_a, host_script(ca.next_local));
        if (cb.tick < ticks) (void)nt_coop_try_step(&cb, &g_b, guest_script(cb.next_local));
    }
    assert(ca.tick == ticks && cb.tick == ticks);
    assert(!ca.desynced && !cb.desynced);
    assert(nt_game_fingerprint(&g_a) == nt_game_fingerprint(&g_b));
    if (stalls) *stalls = ca.stall_ticks + cb.stall_ticks;
}

static void test_a_clean_link_matches_a_single_run(void)
{
    run_link(0u, 0u, 0u, 0x7001u, 450u, NULL);
    assert(nt_game_fingerprint(&g_a) == reference(0x7001u, 450u));
}

static void test_a_bad_link_still_matches_a_single_run(void)
{
    uint32_t stalls = 0u;
    run_link(25u, 6u, 15u, 0x7002u, 450u, &stalls);
    assert(nt_game_fingerprint(&g_a) == reference(0x7002u, 450u)); /* lost, late and doubled packets change nothing */
    assert(stalls > 0u); /* the bad link did make the game wait */
}

static void test_many_seeds_over_a_bad_link(void)
{
    uint32_t seed;
    for (seed = 0u; seed < 6u; ++seed) {
        run_link(30u, 8u, 20u, 0x7100u + seed, 300u, NULL);
        assert(nt_game_fingerprint(&g_a) == reference(0x7100u + seed, 300u));
    }
}

static void test_a_wrong_game_is_caught_as_a_desync(void)
{
    static NtCoop ca, cb;
    uint8_t pkt[NT_COOP_PACKET_MAX];
    uint32_t frame;
    size_t n;
    start_game(&g_a, 0x7200u); start_game(&g_b, 0x7201u); /* two different seeds: the consoles disagree */
    nt_coop_init(&ca, NT_COOP_ROLE_HOST); nt_coop_init(&cb, NT_COOP_ROLE_GUEST);
    for (frame = 0u; frame < 200u; ++frame) {
        n = nt_coop_make_packet(&ca, pkt); if (n) (void)nt_coop_receive(&cb, pkt, n);
        n = nt_coop_make_packet(&cb, pkt); if (n) (void)nt_coop_receive(&ca, pkt, n);
        (void)nt_coop_try_step(&ca, &g_a, host_script(ca.next_local));
        (void)nt_coop_try_step(&cb, &g_b, guest_script(cb.next_local));
    }
    assert(ca.desynced && cb.desynced);
}

/* The platform latches a press until the lockstep records it: none may be lost, however long the waits are. */
static void test_presses_survive_the_waits(void)
{
    static NtCoop ca, cb;
    static Link ab, ba;
    uint32_t frame, pressed = 0u, sent = 0u, waits = 0u;
    bool latched = false;
    memset(&ab, 0, sizeof(ab)); memset(&ba, 0, sizeof(ba));
    start_game(&g_a, 0x7300u); start_game(&g_b, 0x7300u);
    nt_coop_init(&ca, NT_COOP_ROLE_HOST); nt_coop_init(&cb, NT_COOP_ROLE_GUEST);
    for (frame = 0u; frame < 900u; ++frame) {
        uint8_t pkt[NT_COOP_PACKET_MAX];
        NtGameInput in = idle_input();
        const bool takes = nt_coop_takes_input(&ca);
        const uint32_t before = ca.next_local;
        size_t n;
        if (frame % 3u == 0u && !latched && pressed < 60u) { latched = true; ++pressed; }
        if (frame % 7u == 0u) { /* the other console answers late: the host has to wait */
            n = nt_coop_make_packet(&ca, pkt); if (n) (void)nt_coop_receive(&cb, pkt, n);
            n = nt_coop_make_packet(&cb, pkt); if (n) (void)nt_coop_receive(&ca, pkt, n);
        }
        in.fire_pressed = latched;
        if (!nt_coop_try_step(&ca, &g_a, in)) ++waits;
        (void)nt_coop_try_step(&cb, &g_b, idle_input());
        assert((ca.next_local != before) == takes);
        if (takes) {
            NtGameInput out;
            assert(nt_input_decode(ca.local[before % NT_COOP_RING], &out));
            sent += out.fire_pressed ? 1u : 0u;
            latched = false;
        }
    }
    assert(waits > 0u && pressed == 60u && sent == pressed);
}

static void test_a_pause_reaches_the_other_console(void)
{
    static NtCoop ca, cb;
    uint8_t pkt[NT_COOP_PACKET_MAX];
    size_t n;
    nt_coop_init(&ca, NT_COOP_ROLE_HOST); nt_coop_init(&cb, NT_COOP_ROLE_GUEST);
    ca.local_paused = 1u;
    n = nt_coop_make_packet(&ca, pkt);
    assert(n && nt_coop_receive(&cb, pkt, n));
    assert(cb.peer_paused == 1u && cb.local_paused == 0u);
    ca.local_paused = 0u;
    n = nt_coop_make_packet(&ca, pkt);
    assert(n && nt_coop_receive(&cb, pkt, n));
    assert(cb.peer_paused == 0u);
}

static void test_bad_packets_are_refused(void)
{
    static NtCoop c;
    uint8_t pkt[NT_COOP_PACKET_MAX];
    uint32_t i;
    size_t n;
    nt_coop_init(&c, NT_COOP_ROLE_HOST);
    n = nt_coop_make_packet(&c, pkt);
    assert(n > 0u && nt_coop_receive(&c, pkt, n));
    assert(!nt_coop_receive(&c, pkt, n - 1u));       /* truncated */
    assert(!nt_coop_receive(&c, pkt, 3u));
    assert(!nt_coop_receive(&c, NULL, 24u));
    pkt[0] ^= 0xFFu; assert(!nt_coop_receive(&c, pkt, n)); pkt[0] ^= 0xFFu; /* not our protocol */
    pkt[4] = 200u; assert(!nt_coop_receive(&c, pkt, n));                    /* too many inputs */
    for (i = 0u; i < 24u; ++i) { memset(pkt, (int)(i * 11u), sizeof(pkt)); (void)nt_coop_receive(&c, pkt, 24u + i * 8u); } /* noise never crashes */
}

static void test_hello_round_trip_and_checks(void)
{
    NtCoopHello h, back;
    uint8_t pkt[NT_COOP_PACKET_MAX];
    size_t n;
    memset(&h, 0, sizeof(h));
    h.seed = 0xDEADBEEFu; h.host_race = 3u; h.guest_race = 9u; h.host_skin = 1u; h.guest_skin = 0u;
    h.hard_mode = 1u; h.ultra_mode = 1u; h.loadout_crown = 4u; h.loadout_weapon = 301u;
    n = nt_coop_hello_encode(&h, pkt);
    assert(nt_coop_hello_decode(pkt, n, &back));
    assert(back.seed == h.seed && back.host_race == 3u && back.guest_race == 9u && back.hard_mode == 1u &&
           back.ultra_mode == 1u && back.loadout_crown == 4u && back.loadout_weapon == 301u);
    h.guest_race = 3u; /* two players never share a mutant */
    n = nt_coop_hello_encode(&h, pkt);
    assert(!nt_coop_hello_decode(pkt, n, &back));
    h.guest_race = 13u;
    n = nt_coop_hello_encode(&h, pkt);
    assert(!nt_coop_hello_decode(pkt, n, &back));
}

/* The platform runs secret routes for whoever pressed pick up, on both consoles: the step says who it was. */
static void test_the_step_reports_who_pressed_pick_up(void)
{
    static NtCoop ca, cb;
    static NtGame ga, gb;
    uint8_t pkt[NT_COOP_PACKET_MAX];
    NtGameInput idle = idle_input(), press = idle_input();
    unsigned i;
    size_t n;
    press.pickup_pressed = true;
    start_game(&ga, 0x71u); start_game(&gb, 0x71u);
    nt_coop_init(&ca, NT_COOP_ROLE_HOST); nt_coop_init(&cb, NT_COOP_ROLE_GUEST);
    for (i = 0u; i < 40u; ++i) {
        const NtGameInput host_in = ca.next_local == 6u ? press : idle; /* the host presses for tick 6 (ticks 0-3 are the delay) */
        const NtGameInput guest_in = cb.next_local == 9u ? press : idle; /* the guest presses for tick 9 */
        n = nt_coop_make_packet(&ca, pkt); if (n) assert(nt_coop_receive(&cb, pkt, n));
        n = nt_coop_make_packet(&cb, pkt); if (n) assert(nt_coop_receive(&ca, pkt, n));
        if (nt_coop_try_step(&ca, &ga, host_in)) {
            assert(ca.step_pickup[1] == 0u || ca.tick - 1u == 9u);
            if (ca.tick - 1u == 6u) assert(ca.step_pickup[0] == 1u && ca.step_pickup[1] == 0u);
        }
        if (nt_coop_try_step(&cb, &gb, guest_in)) {
            if (cb.tick - 1u == 9u) assert(cb.step_pickup[1] == 1u && cb.step_pickup[0] == 0u);
        }
    }
    assert(ca.tick > 10u && cb.tick > 10u);
}

int main(void)
{
    test_a_pause_reaches_the_other_console();
    test_presses_survive_the_waits();
    test_a_clean_link_matches_a_single_run();
    test_the_step_reports_who_pressed_pick_up();
    test_a_bad_link_still_matches_a_single_run();
    test_many_seeds_over_a_bad_link();
    test_a_wrong_game_is_caught_as_a_desync();
    test_bad_packets_are_refused();
    test_hello_round_trip_and_checks();
    printf("test_coop_net OK\n");
    return 0;
}
