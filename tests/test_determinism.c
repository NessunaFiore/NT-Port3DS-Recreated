#include "nt_fingerprint.h"
#include "nt_input_record.h"
#include "nt_player_slot.h"
#include "nt_replay_selftest.h"
#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_weapon_data.h"
#include "nt_boss_data.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Hito 12, stage B: the same seed and the same inputs give the same fingerprint, every time. */
#define TICKS 600u
#define SAMPLE_EVERY 10u

static NtGame g_game;
static uint32_t g_swap_at; /* 0: never; otherwise save, scramble and reload the player at that tick */

/* A scripted walk: circles, shooting in bursts, switching weapon and using the ability now and then. */
#define script_input nt_replay_script_input

static void start(uint32_t seed)
{
    static uint8_t tiles[48u * 48u];
    const NtEntity *pl;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, seed);
    nt_game_set_level(&g_game, tiles, 48u, 48u, 3u, 6u);
    g_game.debug_run_godmode = 1u; /* the run must go on for all the ticks */
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 90.0f, pl->y - 40.0f, seed ^ 1u));
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x - 90.0f, pl->y + 40.0f, seed ^ 2u));
    assert(nt_game_spawn_enemy(&g_game, "Guardian", pl->x, pl->y + 120.0f, seed ^ 3u));
}

/* Runs the script (or a recording) and stores a fingerprint every SAMPLE_EVERY ticks. */
static void run(uint32_t seed, const NtInputRecord *replay, NtInputRecord *record,
    uint32_t hashes[TICKS / SAMPLE_EVERY])
{
    uint32_t tick;
    start(seed);
    for (tick = 0u; tick < TICKS; ++tick) {
        NtGameInput in;
        if (replay) assert(nt_input_record_get(replay, tick, &in));
        else in = nt_input_quantize(script_input(tick));
        if (record) assert(nt_input_record_push(record, in));
        nt_game_step(&g_game, in);
        if ((tick + 1u) % SAMPLE_EVERY == 0u) hashes[tick / SAMPLE_EVERY] = nt_game_fingerprint(&g_game);
    }
}

static void test_same_inputs_same_fingerprint(void)
{
    static uint32_t first[TICKS / SAMPLE_EVERY], second[TICKS / SAMPLE_EVERY];
    unsigned i, runs;
    run(0xC00Du, NULL, NULL, first);
    for (runs = 0u; runs < 20u; ++runs) { /* a hundred runs would be the same: twenty keep the suite quick */
        run(0xC00Du, NULL, NULL, second);
        for (i = 0u; i < TICKS / SAMPLE_EVERY; ++i) assert(first[i] == second[i]);
    }
}

static void test_other_seed_or_input_changes_fingerprint(void)
{
    static uint32_t a[TICKS / SAMPLE_EVERY], b[TICKS / SAMPLE_EVERY];
    run(0xC00Du, NULL, NULL, a);
    run(0xC00Eu, NULL, NULL, b);
    assert(a[TICKS / SAMPLE_EVERY - 1u] != b[TICKS / SAMPLE_EVERY - 1u]);
    /* one different input in the middle must show up from there on */
    {
        static NtInputRecord rec;
        static uint32_t c[TICKS / SAMPLE_EVERY];
        unsigned i;
        nt_input_record_reset(&rec);
        run(0xC00Du, NULL, &rec, a);
        rec.data[305][4] |= 0x06u; /* a shot that was not there: fire_pressed and fire_held at tick 305 */
        run(0xC00Du, &rec, NULL, c);
        for (i = 0u; i < 300u / SAMPLE_EVERY; ++i) assert(a[i] == c[i]); /* nothing differs before it */
        assert(a[TICKS / SAMPLE_EVERY - 1u] != c[TICKS / SAMPLE_EVERY - 1u]);
    }
}

static void test_replay_matches_the_live_run(void)
{
    static NtInputRecord rec;
    static uint32_t live[TICKS / SAMPLE_EVERY], again[TICKS / SAMPLE_EVERY];
    unsigned i;
    nt_input_record_reset(&rec);
    run(0xBEEFu, NULL, &rec, live);
    assert(rec.count == TICKS);
    run(0xBEEFu, &rec, NULL, again);
    for (i = 0u; i < TICKS / SAMPLE_EVERY; ++i) assert(live[i] == again[i]);
}

static void test_packet_round_trip_and_rejection(void)
{
    NtGameInput in, q, back;
    uint8_t packet[NT_INPUT_PACKET_BYTES];
    unsigned i, j;
    memset(&in, 0, sizeof(in));
    in.move_x = 0.5f; in.move_y = -1.0f; in.aim_degrees = 271.4f; in.aim_valid = true;
    in.fire_held = true; in.ability_pressed = true;
    q = nt_input_quantize(in);
    nt_input_encode(q, packet);
    assert(nt_input_decode(packet, &back));
    assert(back.move_x == q.move_x && back.move_y == q.move_y && back.aim_degrees == q.aim_degrees);
    assert(back.fire_held && back.ability_pressed && !back.fire_pressed && back.aim_valid);
    assert(fabsf(q.aim_degrees - 271.4f) < 0.01f);
    /* quantising twice changes nothing */
    {
        const NtGameInput q2 = nt_input_quantize(q);
        assert(q2.move_x == q.move_x && q2.aim_degrees == q.aim_degrees);
    }
    /* malformed packets are refused and never crash */
    nt_input_encode(q, packet);
    packet[4] |= 0x80u; assert(!nt_input_decode(packet, &back)); packet[4] &= 0x3Fu;
    packet[6] = 1u; assert(!nt_input_decode(packet, &back)); packet[6] = 0u;
    packet[0] = 0x80u; assert(!nt_input_decode(packet, &back));
    /* NaN, infinity and huge angles still give a legal packet */
    memset(&in, 0, sizeof(in));
    in.move_x = NAN; in.move_y = INFINITY; in.aim_degrees = 1.0e30f;
    nt_input_encode(in, packet);
    assert(nt_input_decode(packet, &back));
    for (i = 0u; i < 256u; ++i) /* every first byte, with the rest as noise: no crash */
        for (j = 0u; j < 8u; ++j) {
            packet[j] = (uint8_t)(i * 31u + j * 17u);
            (void)nt_input_decode(packet, &back);
        }
    {
        NtInputRecord full;
        nt_input_record_reset(&full);
        for (i = 0u; i < NT_INPUT_RECORD_CAPACITY; ++i) assert(nt_input_record_push(&full, q));
        assert(!nt_input_record_push(&full, q));
        assert(!nt_input_record_get(&full, NT_INPUT_RECORD_CAPACITY, &back));
    }
}

/* Every mutant, every weapon and every boss: two runs, same fingerprints at every sample. */
static uint32_t sweep_once(uint32_t seed, unsigned race, size_t weapon, int boss)
{
    static uint8_t tiles[48u * 48u];
    uint32_t tick, acc = 2166136261u;
    const NtEntity *pl;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, seed);
    nt_game_set_level(&g_game, tiles, 48u, 48u, 3u, 6u);
    if (race) nt_game_set_character(&g_game, (uint8_t)race);
    if (weapon < nt_arsenal_weapon_count) g_game.weapon_index = weapon;
    g_game.ammo[1] = g_game.ammo[2] = g_game.ammo[3] = g_game.ammo[4] = g_game.ammo[5] = 200u;
    g_game.debug_run_godmode = 1u;
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 90.0f, pl->y - 40.0f, seed ^ 1u));
    if (boss >= 0) assert(nt_game_spawn_boss(&g_game, (uint8_t)boss, pl->x, pl->y - 150.0f, 0u).index != UINT16_MAX);
    for (tick = 0u; tick < 150u; ++tick) {
        if (g_swap_at && tick == g_swap_at) {
            static NtPlayerSlot slot;
            unsigned k;
            nt_player_slot_save(&g_game, &slot);
            memset(g_game.ammo, 0xFF, sizeof(g_game.ammo)); /* a different "player in turn" */
            g_game.weapon_index = 3u; g_game.aim_degrees = 123.0f; g_game.player_race_id = 99u;
            g_game.weapon_recoil = 9.0f; g_game.reload_frames = 777u; g_game.hammerhead_hold = 5.0f;
            g_game.player_max_hp = 1.0f; g_game.skeleton_streak = 42u; g_game.input.move_x = 1.0f;
            for (k = 0u; k < NT_GAME_PLAYER_FX_CAPACITY; ++k) memset(&g_game.player_fx[k], 0xA5, sizeof(g_game.player_fx[k]));
            nt_player_slot_load(&g_game, &slot);
        }
        nt_game_step(&g_game, nt_input_quantize(script_input(tick)));
        if (tick % 15u == 14u) acc = (acc ^ nt_game_fingerprint(&g_game)) * 16777619u;
    }
    return acc;
}

static void test_every_mutant_weapon_and_boss_is_deterministic(void)
{
    unsigned race;
    size_t weapon;
    int boss;
    for (race = 1u; race <= 12u; ++race)
        assert(sweep_once(0x1000u + race, race, (size_t)-1, -1) == sweep_once(0x1000u + race, race, (size_t)-1, -1));
    for (weapon = 0u; weapon < nt_arsenal_weapon_count; ++weapon)
        assert(sweep_once(0x2000u + (uint32_t)weapon, 1u, weapon, -1) == sweep_once(0x2000u + (uint32_t)weapon, 1u, weapon, -1));
    for (boss = 0; boss < (int)NT_BOSS_COUNT; ++boss)
        assert(sweep_once(0x3000u + (uint32_t)boss, 1u, (size_t)-1, boss) == sweep_once(0x3000u + (uint32_t)boss, 1u, (size_t)-1, boss));
}

/* Golden fingerprints of today's single-player core. The N-player refactor (Hito 12, stage C) must not change
   a single one of them: a different value means the single-player game behaves differently. Update them only
   for a deliberate gameplay change, saying which. Regenerate with: test_determinism --print */
typedef struct { uint32_t seed; unsigned race; int weapon; int boss; } GoldenCase;
static const GoldenCase k_cases[] = {
    {0xA001u, 1u, -1, -1}, {0xA002u, 2u, -1, -1}, {0xA003u, 3u, -1, -1}, {0xA004u, 4u, -1, -1},
    {0xA005u, 5u, -1, -1}, {0xA006u, 6u, -1, -1}, {0xA007u, 7u, -1, -1}, {0xA008u, 8u, -1, -1},
    {0xA009u, 9u, -1, -1}, {0xA00Au, 10u, -1, -1}, {0xA00Bu, 11u, -1, -1}, {0xA00Cu, 12u, -1, -1},
    {0xB001u, 1u, 5, -1}, {0xB002u, 1u, 20, -1}, {0xB003u, 1u, 40, -1}, {0xB004u, 1u, 60, -1},
    {0xC001u, 1u, -1, 0}, {0xC002u, 1u, -1, 3}, {0xC003u, 1u, -1, 6}, {0xC004u, 1u, -1, 9},
};
static const uint32_t k_golden[sizeof(k_cases) / sizeof(k_cases[0])] = {
    0x2DDBE9C8u,     0xBCFF7330u,     0xBD1A9E6Bu,     0x49ADFC7Cu,
    0x464A3FD2u,     0x69656D37u,     0x55D3433Du,     0xDDC389AFu,
    0xA2ADFD5Bu,     0x6D240359u,     0x7C7EF7C7u,     0xA1312452u,
    0xB1962E37u,     0x94385CA5u,     0xAFBDA4AFu,     0xAFABDB47u,
    0x71581DE6u,     0xF1ACC2C0u,     0xC1AEBEAAu,     0x7A0FAF5Bu,
};

static void test_single_player_golden(void)
{
    unsigned i;
    for (i = 0u; i < sizeof(k_cases) / sizeof(k_cases[0]); ++i) {
        const GoldenCase *c = &k_cases[i];
        assert(c->weapon < (int)nt_arsenal_weapon_count);
        assert(c->boss < (int)NT_BOSS_COUNT);
        assert(sweep_once(c->seed, c->race, c->weapon < 0 ? (size_t)-1 : (size_t)c->weapon, c->boss) == k_golden[i]);
    }
}

/* Saving the player, scrambling the "player in turn" and loading it back changes nothing: the slot holds
   every per-player field the game uses. */
/* The console self-test (DEBUG, SELECT on the title) runs this exact script and compares it with the constant
   in the header: keep the two equal. */
static void test_console_selftest_matches_the_host_constant(void)
{
    assert(nt_replay_selftest_run(&g_game) == NT_REPLAY_SELFTEST_HOST_HASH);
    assert(nt_replay_selftest_run(&g_game) == NT_REPLAY_SELFTEST_HOST_HASH);
}

static void test_player_slot_round_trip_is_lossless(void)
{
    unsigned i;
    for (i = 0u; i < sizeof(k_cases) / sizeof(k_cases[0]); ++i) {
        const GoldenCase *c = &k_cases[i];
        g_swap_at = 75u;
        assert(sweep_once(c->seed, c->race, c->weapon < 0 ? (size_t)-1 : (size_t)c->weapon, c->boss) == k_golden[i]);
        g_swap_at = 0u;
    }
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--print") == 0) {
        unsigned i;
        for (i = 0u; i < sizeof(k_cases) / sizeof(k_cases[0]); ++i)
            printf("    0x%08Xu,%s", sweep_once(k_cases[i].seed, k_cases[i].race,
                k_cases[i].weapon < 0 ? (size_t)-1 : (size_t)k_cases[i].weapon, k_cases[i].boss), i % 4u == 3u ? "\n" : " ");
        return 0;
    }

    test_packet_round_trip_and_rejection();
    test_same_inputs_same_fingerprint();
    test_other_seed_or_input_changes_fingerprint();
    test_replay_matches_the_live_run();
    test_every_mutant_weapon_and_boss_is_deterministic();
    test_single_player_golden();
    test_player_slot_round_trip_is_lossless();
    test_console_selftest_matches_the_host_constant();
    puts("test_determinism OK");
    return 0;
}
