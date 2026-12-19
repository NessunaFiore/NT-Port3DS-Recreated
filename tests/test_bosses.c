#include "nt_boss_data.h"
#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_prop_data.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static NtGame g_game;
static unsigned g_boss_draw_calls;

static void count_boss_draw(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    (void)user; (void)name; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    if (kind == NT_GAME_DRAW_BOSS) ++g_boss_draw_calls;
}

static void test_boss_catalog_and_scaling(void)
{
    uint8_t i;
    for (i = 0u; i < (uint8_t)NT_BOSS_COUNT; ++i) {
        const NtBossData *b = nt_boss_by_id(i);
        assert(b != NULL);
        assert(b->id == i);
        assert(nt_boss_by_gml_name(b->gml_name) == b);
        assert(b->base_hp > 0u);
    }
    assert(nt_boss_scaled_hp(NT_BOSS_BANDIT, 0u) == 100u);
    assert(nt_boss_scaled_hp(NT_BOSS_BANDIT, 1u) == 134u);
    assert(nt_boss_scaled_hp(NT_BOSS_SCRAP, 0u) == 300u);
    assert(nt_boss_scaled_hp(NT_BOSS_SCRAP, 1u) == 550u);
    assert(nt_boss_scaled_hp(NT_BOSS_NOTHING, 0u) == 1500u);
    assert(nt_boss_scaled_hp(NT_BOSS_NOTHING, 3u) == 3000u);
    assert(nt_boss_scaled_hp(NT_BOSS_VAN, 2u) == 250u);
    assert(nt_boss_scaled_hp(NT_BOSS_HOSTILE_HORROR, 2u) == 60u);
}

static void test_boss_lifecycle_always_drawn_and_reset(void)
{
    static uint8_t tiles[16u * 12u];
    unsigned x, y;
    NtHandle bh;
    const NtGameBoss *ab;
    memset(tiles, NT_TILE_WALL, sizeof(tiles));
    for (y = 1u; y < 11u; ++y)
        for (x = 1u; x < 15u; ++x)
            tiles[y * 16u + x] = NT_TILE_FLOOR;
    nt_game_init(&g_game, 101u);
    nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
    assert(nt_game_live_bosses(&g_game) == 0u);
    assert(nt_game_logical_enemies(&g_game) == 0u);
    /* Place boss far away (1200, 1200) to prove it is NEVER distance-culled */
    bh = nt_game_spawn_boss(&g_game, NT_BOSS_NOTHING, 1200.0f, 1200.0f, 0u);
    assert(bh.index != UINT16_MAX);
    assert(nt_game_live_bosses(&g_game) == 1u);
    assert(nt_game_logical_enemies(&g_game) == 1u);
    ab = nt_game_active_boss(&g_game);
    assert(ab != NULL && ab->hp == 1500 && ab->max_hp == 1500);
    g_boss_draw_calls = 0u;
    nt_game_draw(&g_game, count_boss_draw, NULL);
    assert(g_boss_draw_calls == 1u);
    /* Damage and kill boss */
    assert(nt_game_damage_boss(&g_game, bh.index, 500.0f));
    assert(nt_game_active_boss(&g_game)->hp == 1000);
    assert(nt_game_damage_boss(&g_game, bh.index, 1200.0f));
    assert(nt_game_live_bosses(&g_game) == 0u);
    assert(nt_game_logical_enemies(&g_game) == 0u);
    assert(g_game.portal_candidate_valid);
    assert(g_game.enemies_killed >= 1u);
    /* Clean reset */
    nt_game_clear_transients(&g_game);
    assert(nt_game_live_bosses(&g_game) == 0u);
    assert(g_game.boss_pool.live == 0u);
}

static void test_boss_debug_room_and_generators_destructible(void)
{
    uint8_t i;
    char buf[80];
    const NtPropDef *gen = nt_prop_def_find("BigGeneratorInactive");
    assert(gen != NULL);
    assert(gen->destructible);
    assert(gen->max_hp == 200);
    nt_game_init(&g_game, 202u);
    for (i = 0u; i < (uint8_t)NT_BOSS_COUNT; ++i) {
        assert(nt_game_debug_boss_room_start(&g_game, i, 303u + i));
        assert(g_game.debug_boss_room_active == 1u);
        assert(nt_game_live_bosses(&g_game) == 1u);
        assert(nt_game_active_boss(&g_game)->boss_id == i);
        assert(nt_game_format_boss_debug_indicator(&g_game, false, buf, sizeof(buf)) > 0u);
        assert(nt_game_format_boss_debug_indicator(&g_game, true, buf, sizeof(buf)) > 0u);
    }
}

static void test_group1_boss_ai_and_natural_spawns(void)
{
    NtGameInput inp = {0};
    unsigned t;
    bool saw_proj = false, saw_intro = false;
    /* 1. Big Bandit: intro dash -> burst fire */
    nt_game_init(&g_game, 0xD001u);
    assert(nt_game_debug_boss_room_start(&g_game, NT_BOSS_BANDIT, 0xD001u));
    for (t = 0u; t < 200u; ++t) {
        const NtGameBoss *ab;
        nt_game_step(&g_game, inp);
        ab = nt_game_active_boss(&g_game);
        if (ab && ab->intro_done) saw_intro = true;
        if (nt_game_live_projectiles(&g_game) > 0u) saw_proj = true;
    }
    assert(saw_intro);
    assert(saw_proj);

    /* 2. Big Dog: starts sleeping (30 HP), wakes on 30 dmg -> intro -> awake 300 HP -> spin/missiles */
    saw_proj = false;
    nt_game_init(&g_game, 0xD002u);
    assert(nt_game_debug_boss_room_start(&g_game, NT_BOSS_SCRAP, 0xD002u));
    assert(nt_game_active_boss(&g_game)->sleeping == 1u);
    assert(nt_game_active_boss(&g_game)->hp == 30);
    assert(nt_game_damage_boss(&g_game, 0u, 30.0f));
    assert(nt_game_active_boss(&g_game)->sleeping == 2u);
    assert(nt_game_active_boss(&g_game)->hp == 300);
    for (t = 0u; t < 200u; ++t) {
        nt_game_step(&g_game, inp);
        if (nt_game_live_projectiles(&g_game) > 0u) saw_proj = true;
    }
    assert(nt_game_active_boss(&g_game)->sleeping == 0u);
    assert(saw_proj);

    /* 3. Lil' Hunter: bouncer/burst/fly + blue fire death burst */
    saw_proj = false;
    nt_game_init(&g_game, 0xD003u);
    assert(nt_game_debug_boss_room_start(&g_game, NT_BOSS_LIL_HUNTER, 0xD003u));
    for (t = 0u; t < 200u; ++t) {
        nt_game_step(&g_game, inp);
        if (nt_game_live_projectiles(&g_game) > 0u) saw_proj = true;
    }
    assert(saw_proj);
    assert(nt_game_damage_boss(&g_game, 0u, 999.0f));
    assert(nt_game_live_bosses(&g_game) == 0u);

    /* 4. Natural spawns: 1-3 WantBoss (delayed), 3-3 BecomeScrapBoss, 5-3 LilHunter, L1+ 2-1/4-1/6-1 */
    {
        static uint8_t tiles[16u * 12u];
        static uint8_t flags[16u * 12u];
        unsigned x, y;
        memset(tiles, NT_TILE_WALL, sizeof(tiles));
        memset(flags, 0u, sizeof(flags));
        for (y = 1u; y < 11u; ++y)
            for (x = 1u; x < 15u; ++x) {
                tiles[y * 16u + x] = NT_TILE_FLOOR;
                flags[y * 16u + x] = 0xFFu;
            }
        /* 1-3: WantBoss waits until enemies are killed, does NOT spawn Big Bandit immediately */
        nt_game_init(&g_game, 0xD013u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 1, 3u, 3u, 0u, 0xD013u));
        assert(g_game.want_boss_active == 1u);
        assert(nt_game_live_bosses(&g_game) == 0u);

        nt_game_init(&g_game, 0xD033u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 3, 3u, 3u, 0u, 0xD033u));
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_SCRAP);
        assert(nt_game_active_boss(&g_game)->sleeping == 1u);

        nt_game_init(&g_game, 0xD053u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 5, 3u, 3u, 0u, 0xD053u));
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_LIL_HUNTER);

        /* Etapa E: Loop L1+ Group 2 bosses (Mom 2-1, Hyper Crystal 4-1, Technomancer 6-1) */
        nt_game_init(&g_game, 0xE021u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 2, 1u, 1u, 1u, 0xE021u));
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_FROG_QUEEN);

        nt_game_init(&g_game, 0xE041u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 4, 1u, 1u, 1u, 0xE041u));
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_HYPER_CRYSTAL);

        nt_game_init(&g_game, 0xE061u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 6, 1u, 1u, 1u, 0xE061u));
        assert(nt_game_live_bosses(&g_game) == 3u);
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_TECHNOMANCER);

        /* Etapa F: Throne I (7-3) & Throne II (0-1 Loop) + BigPortal on death */
        nt_game_init(&g_game, 0xF073u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 7, 3u, 3u, 0u, 0xF073u));
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_NOTHING);
        for (t = 0u; t < 150u; ++t) nt_game_step(&g_game, inp);
        assert(nt_game_damage_boss(&g_game, 0u, 2000.0f));
        assert(nt_game_live_bosses(&g_game) == 0u);
        assert(nt_game_live_portals(&g_game) >= 1u); /* BigPortal spawned! */

        nt_game_init(&g_game, 0xF001u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 0, 1u, 1u, 1u, 0xF001u));
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_NOTHING2);
        for (t = 0u; t < 120u; ++t) nt_game_step(&g_game, inp);
        assert(nt_game_damage_boss(&g_game, 0u, 2000.0f));
        assert(nt_game_live_bosses(&g_game) == 0u);
        assert(nt_game_live_portals(&g_game) >= 1u); /* BigPortal spawned for Loop transition! */
    }
}

int main(void)
{
    test_boss_catalog_and_scaling();
    test_boss_lifecycle_always_drawn_and_reset();
    test_boss_debug_room_and_generators_destructible();
    test_group1_boss_ai_and_natural_spawns();
    return 0;
}
