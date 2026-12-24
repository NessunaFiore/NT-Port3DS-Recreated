#include "nt_boss_data.h"
#include "nt_gameplay.h"
#include "nt_world_tiles.h"
#include "nt_levelgen.h"
#include "nt_prop_data.h"
#include "nt_weapon_data.h"
#include "nt_world_props.h"
#include <assert.h>
#include <math.h>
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
    /* NothingInactive/Step_0: the sleeping Throne takes no damage (Revision 7). */
    assert(nt_game_damage_boss(&g_game, bh.index, 500.0f));
    assert(nt_game_active_boss(&g_game)->hp == 1500);
    g_game.boss_storage[bh.index].phase = 3u; /* awake */
    assert(nt_game_damage_boss(&g_game, bh.index, 500.0f));
    assert(nt_game_active_boss(&g_game)->hp == 1000);
    assert(nt_game_damage_boss(&g_game, bh.index, 1200.0f));
    /* NothingDeath: still counted while it explodes. */
    assert(nt_game_live_bosses(&g_game) == 1u);
    g_game.boss_storage[bh.index].dead_ticks = 0u;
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
    assert(gen->max_hp == 230); /* BigGenerator/Create_0: max_hp = 230 (the old 200 was wrong) */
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
        /* WantLH/Create_0: he arrives 210 ticks after the level starts. */
        assert(nt_game_live_bosses(&g_game) == 0u);
        g_game.debug_run_godmode = 1u;
        for (t = 0u; t < 212u; ++t) nt_game_step(&g_game, inp);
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
        g_game.debug_run_godmode = 1u;
        for (t = 0u; t < 150u; ++t) nt_game_step(&g_game, inp);
        /* NothingInactive -> BecomeNothing -> Nothing: approach, one hit, until all 20 Activate frames played (437 ticks). */
        g_game.boss_storage[0].phase = 1u;
        assert(nt_game_damage_boss(&g_game, 0u, 10.0f));
        assert(g_game.boss_storage[0].phase == 2u && !g_game.throne_active);
        for (t = 0u; t < 425u; ++t) nt_game_step(&g_game, inp);
        assert(g_game.boss_storage[0].phase == 2u && !g_game.throne_active); /* frame ~10 of 20: was cut here */
        for (t = 0u; t < 20u; ++t) nt_game_step(&g_game, inp);
        assert(g_game.boss_storage[0].phase == 3u && g_game.throne_active);
        g_game.throne_generators_broken = 4u; /* NothingDeath: the loop needs all four destroyed */
        assert(nt_game_damage_boss(&g_game, 0u, 5000.0f));
        assert(nt_game_live_portals(&g_game) == 0u); /* the BigPortal waits for NothingDeath */
        for (t = 0u; t < 130u && nt_game_live_bosses(&g_game); ++t) nt_game_step(&g_game, inp);
        assert(nt_game_live_bosses(&g_game) == 0u);
        assert(nt_game_live_portals(&g_game) >= 1u); /* BigPortal spawned! */
        assert(g_game.win_state == NT_WIN_NONE);

        /* TechnoMancer/Alarm_1: no corpse -> turrets (1 + loops), never its own bullets. */
        nt_game_init(&g_game, 0x7EC0u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        {
            const NtHandle th = nt_game_spawn_boss(&g_game, NT_BOSS_TECHNOMANCER, 240.0f, 200.0f, 1u);
            size_t ei, turrets = 0u;
            assert(th.index != UINT16_MAX);
            g_game.debug_run_godmode = 1u;
            for (t = 0u; t < 340u; ++t) nt_game_step(&g_game, inp);
            for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei)
                if (g_game.enemy_used[ei] && strcmp(g_game.enemy_storage[ei].source->name, "Turret") == 0)
                    ++turrets;
            assert(turrets == 1u + g_game.boss_storage[th.index].loops);
        }

        /* LilHunterFly/Step_0: with enemies left it flies to the player, no IDPDSpawn;
           alone, it drops one and leaves. */
        {
            unsigned alone;
            for (alone = 0u; alone < 2u; ++alone) {
                NtHandle lh;
                nt_game_init(&g_game, 0x11F7u);
                nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
                g_game.debug_run_godmode = 1u;
                lh = nt_game_spawn_boss(&g_game, NT_BOSS_LIL_HUNTER, 240.0f, 200.0f, 0u);
                assert(lh.index != UINT16_MAX);
                if (!alone) assert(nt_game_spawn_enemy(&g_game, "Bandit", 400.0f, 300.0f, 1u));
                g_game.boss_storage[lh.index].phase = 1u;
                g_game.boss_storage[lh.index].z = -156.0f;
                nt_game_step(&g_game, inp);
                assert(nt_game_live_bosses(&g_game) == (alone ? 0u : 1u));
                assert((nt_game_live_portals(&g_game) != 0u) == (alone != 0u));
            }
        }

        nt_game_init(&g_game, 0xF001u);
        nt_game_set_level(&g_game, tiles, 16u, 12u, 2u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 0, 1u, 1u, 1u, 0xF001u));
        /* Corpse/Alarm_0: Throne II only rises after the campfire fight (27-frame appear). */
        assert(nt_game_active_boss(&g_game) == NULL && g_game.throne2_state == 1u);
        g_game.debug_run_godmode = 1u;
        for (t = 0u; t < 130u; ++t) nt_game_step(&g_game, inp);
        assert(g_game.throne2_state == 3u);
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_NOTHING2);
        for (t = 0u; t < 120u; ++t) nt_game_step(&g_game, inp);
        assert(nt_game_damage_boss(&g_game, 0u, 2000.0f));
        assert(nt_game_live_bosses(&g_game) == 1u); /* Nothing2Death: 80 ticks */
        for (t = 0u; t < 85u; ++t) nt_game_step(&g_game, inp);
        assert(nt_game_live_bosses(&g_game) == 0u);
        assert(nt_game_live_portals(&g_game) >= 1u); /* BigPortal spawned for Loop transition! */
    }
}

static unsigned count_named_enemies(const char *name)
{
    unsigned i, n = 0u;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &g_game.enemy_storage[i];
        if (g_game.enemy_used[i] && e->active && !e->dead && e->source &&
            strcmp(e->source->name, name) == 0) ++n;
    }
    return n;
}

/* GML: HyperCrystal cnumber = 3 + 2*loops, LaserCrystal/Alarm_4 explodes into
   5 + 2*loops EnemyLaser; FrogQueenDeath/Alarm_0 fires 80 EnemyBullet2. */
static void test_mom_and_hyper_crystal_follow_gml(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtHandle h;
    unsigned t, i, shots;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));

    nt_game_init(&g_game, 0xC125u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 2u, 6u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_HYPER_CRYSTAL, 300.0f, 300.0f, 0u);
    assert(h.index != UINT16_MAX);
    for (t = 0u; t < 100u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.boss_storage[h.index].orbit_count == 3u);
    assert(count_named_enemies("LaserCrystal") == 3u);
    g_game.boss_storage[h.index].alarm3 = 1u; /* charge finished */
    g_game.boss_storage[h.index].attack_mode = 0u;
    nt_game_step(&g_game, inp);
    for (t = 0u; t < 30u; ++t) nt_game_step(&g_game, inp);
    assert(count_named_enemies("LaserCrystal") == 2u);

    nt_game_init(&g_game, 0xC126u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 2u, 6u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_FROG_QUEEN, 300.0f, 300.0f, 0u);
    assert(h.index != UINT16_MAX);
    assert(nt_game_damage_boss(&g_game, h.index, 100000.0f));
    assert(count_named_enemies("Frog") == 0u); /* no invented brood on death */
    for (t = 0u; t < 76u; ++t) nt_game_step(&g_game, inp);
    for (shots = 0u, i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (g_game.projectile_used[i] && g_game.projectile_storage[i].hostile == 4u) ++shots;
    assert(shots == 80u);
}

/* GML: BanditBoss/Alarm_5 shows the intro after the first charge; ScrapBoss/Destroy_0
   leaves a weapon and BigDogExplo drops 6 ScrapBossCorpse pieces after 50 ticks. */
/* HostileHorror/Create_0 + Other_10: it exists, starts with 90 rads, spends them on its beam and
   drinks the resting rads around it. */
static void test_hostile_horror_follows_gml(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtGameEnemy *e = NULL;
    size_t i;
    unsigned t;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x40Bu);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 1u, 1u);
    g_game.debug_run_godmode = 1u;
    g_game.horror_spawned = 1u;
    assert(nt_game_spawn_enemy(&g_game, "HostileHorror", 300.0f, 300.0f, 1u));
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (g_game.enemy_used[i] && strcmp(g_game.enemy_storage[i].source->name, "HostileHorror") == 0)
            e = &g_game.enemy_storage[i];
    assert(e != NULL && e->max_hp == 60.0f && e->extra_raddrop == 90u);
    e->ammo = 30u;
    e->alarm_ticks = 500u;
    nt_game_step(&g_game, inp);
    assert(e->extra_raddrop == 89u && e->ammo == 29u);
    for (t = 0u; t < 29u; ++t) nt_game_step(&g_game, inp);
    assert(e->ammo == 0u && e->extra_raddrop < 40u);
}

/* Last/Destroy_0 -> LastDie -> LastExecute -> LastChair -> SitDown -> Credits -> Logo. */
static void test_captain_victory_follows_gml(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtEntity *pl;
    NtHandle h;
    unsigned t;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x1A57u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 4u, 4u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_LAST, 300.0f, 300.0f, 0u);
    assert(h.index != UINT16_MAX);
    assert(nt_game_damage_boss(&g_game, h.index, 5000.0f));
    assert(g_game.win_state == NT_WIN_LASTDIE && g_game.win_kind == NT_WIN_CAPTAIN);
    assert(!g_game.boss_storage[h.index].active); /* nothing left drawn over the sequence */
    assert(g_game.win_body_x == 300.0f && g_game.win_body_y == 300.0f);
    for (t = 0u; t < 18u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.win_state == NT_WIN_EXECUTE);
    for (t = 0u; t < 400u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.win_state == NT_WIN_CHAIR);
    for (t = 0u; t < 120u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.win_state == NT_WIN_SEAT && !g_game.portal_active);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    pl->x = g_game.win_x;
    pl->y = g_game.win_y;
    nt_game_step(&g_game, inp);
    assert(g_game.win_state == NT_WIN_GOSIT);
    for (t = 0u; t < 10u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.win_state == NT_WIN_SIT);
    for (t = 0u; t < 430u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.win_state == NT_WIN_CREDITS && g_game.win_page == 0u);
    for (t = 0u; t < 60u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.win_page == 1u); /* page 0 is skipped by show++ */
    for (t = 0u; t < 40u && g_game.win_state == NT_WIN_CREDITS; ++t) nt_game_win_advance(&g_game);
    assert(g_game.win_state == NT_WIN_LOGO);
    nt_game_win_advance(&g_game);
    assert(g_game.win_state == NT_WIN_DONE); /* only the Throne has the HQ epilogue */

    nt_game_start_epilogue(&g_game, 256.0f, 256.0f);
    for (t = 0u; t < 600u && g_game.win_state == NT_WIN_EPILOGUE; ++t) nt_game_step(&g_game, inp);
    assert(g_game.win_state == NT_WIN_DONE && t > NT_EPI_SIGH);
}

/* FloorMaker: both generator columns sit 160 px from the hall centre, mirrored about the origin. */
static void test_generators_are_symmetric(void)
{
    static NtWorldProps props;
    size_t i;
    unsigned seen = 0u;
    memset(&props, 0, sizeof(props));
    nt_world_props_init(&props);
    nt_world_props_populate_fixed_structures(&props, 7, 3u, 3u, 1000.0f, 2000.0f, 0u, 0u, 0u, 0u, 1u);
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        const NtWorldProp *p = &props.prop_storage[i];
        if (!props.prop_used[i] || strcmp(p->def->name, "BigGeneratorInactive") != 0) continue;
        assert(p->x == (p->xscale < 0 ? 984.0f + 160.0f : 984.0f - 160.0f));
        ++seen;
    }
    assert(seen == 4u);
}

/* 7-3 keeps its subarea and the Throne stands inside the hall, 1376 px above the start. */
static void test_throne_room_position(void)
{
    static uint8_t tiles[64u * 128u], flags[64u * 128u];
    const NtEntity *pl;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x73u);
    nt_game_set_level(&g_game, tiles, 64u, 128u, 32u, 64u);
    g_game.current_subarea = 2u;
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_area_population(&g_game, flags, 64u * 128u, 64u, 7, 3u, 3u, 0u, 1u));
    assert(g_game.current_subarea == 3u);
    assert(nt_game_active_boss(&g_game)->y == pl->y - 1376.0f);
}

/* The inactive Throne is solid (mskNothingInactive) and the 7-3 start sits on the carpet axis. */
static void test_throne_is_solid_and_centred(void)
{
    static uint8_t tiles[64u * 128u], flags[64u * 128u];
    NtEntity *pl;
    const NtGameBoss *b;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x74u);
    nt_game_set_level(&g_game, tiles, 64u, 128u, 32u, 64u);
    assert(nt_game_spawn_area_population(&g_game, flags, 64u * 128u, 64u, 7, 3u, 3u, 0u, 1u));
    b = nt_game_active_boss(&g_game);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    assert(fmodf(pl->x, 32.0f) == 0.0f && pl->x == b->x);
    pl->x = b->x; pl->y = b->y + 20.0f;
    nt_game_step(&g_game, (NtGameInput){0});
    assert(pl->y >= b->y + 79.0f || pl->y <= b->y - 30.0f);
}

/* BigGenerator/Destroy_0: each one is counted; the fourth opens the loop. */
static void test_throne_generators_are_counted(void)
{
    unsigned i;
    nt_game_init(&g_game, 0x75u);
    for (i = 0u; i < 4u; ++i) {
        assert(g_game.throne_generators_broken == i);
        nt_game_on_throne_generator_destroyed_at(&g_game, 100.0f, 100.0f);
    }
    assert(g_game.throne_generators_broken == 4u);
}

/* BigGuardianBullet/Destroy_0: four rings at speeds 2, 2.5, 3 and 3.5. */
static void test_big_guardian_ring_speeds(void)
{
    static uint8_t tiles[64u * 64u];
    NtHandle h;
    NtGameBoss *b;
    unsigned i, k, seen = 0u;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x2Bu);
    nt_game_set_level(&g_game, tiles, 64u, 64u, 32u, 48u);
    h = nt_game_spawn_boss(&g_game, NT_BOSS_NOTHING2, 1024.0f, 512.0f, 0u);
    b = &g_game.boss_storage[h.index];
    b->alarm1 = 1u;
    b->attack_mode = 1u;
    for (k = 0u; k < 400u && seen < 28u; ++k) {
        nt_game_step(&g_game, (NtGameInput){0});
        seen = 0u;
        for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
            const NtGameProjectile *p = &g_game.projectile_storage[i];
            float s;
            if (!g_game.projectile_used[i] || p->hostile != 14u) continue;
            s = hypotf(p->vx, p->vy);
            assert(s > 1.99f && s < 3.51f);
            ++seen;
        }
    }
    assert(seen >= 28u);
}

/* LilHunter/Destroy_0 + LilHunterDie: spins away, explodes and leaves a sprLilHunterDead corpse. */
static void test_lil_hunter_death_leaves_body(void)
{
    static uint8_t tiles[32u * 32u];
    NtHandle h;
    NtGameBoss *b;
    unsigned i, k, bodies = 0u, spinning = 0u;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x11u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 16u, 16u);
    h = nt_game_spawn_boss(&g_game, NT_BOSS_LIL_HUNTER, 300.0f, 300.0f, 0u);
    b = &g_game.boss_storage[h.index];
    b->intro_done = 1u;
    b->z = 0.0f;
    b->hp = 1;
    g_game.debug_run_godmode = 1u;
    assert(nt_game_damage_boss(&g_game, h.index, 10.0f));
    for (k = 0u; k < 700u && g_game.boss_storage[h.index].active; ++k) {
        nt_game_step(&g_game, (NtGameInput){0});
        if (g_game.boss_storage[h.index].anim_slot == 30u) ++spinning;
    }
    assert(spinning > 0u && !g_game.boss_storage[h.index].active);
    for (i = 0u; i < NT_GAME_CORPSE_CAPACITY; ++i)
        if (g_game.corpse_storage[i].active && g_game.corpse_storage[i].name &&
            strcmp(g_game.corpse_storage[i].name, "LilHunterDead") == 0) ++bodies;
    assert(bodies == 1u);
}

/* FrogQueenDeath/Other_7: once she has burst, only her grey corpse is left. */
static void test_frog_queen_leaves_corpse(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtHandle h;
    unsigned t, i, corpses = 0u;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0xF406u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 2u, 6u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_FROG_QUEEN, 300.0f, 300.0f, 1u);
    assert(h.index != UINT16_MAX);
    assert(nt_game_damage_boss(&g_game, h.index, 100000.0f));
    for (t = 0u; t < 700u && g_game.boss_storage[h.index].active; ++t) nt_game_step(&g_game, inp);
    assert(!g_game.boss_storage[h.index].active);
    for (i = 0u; i < NT_GAME_CORPSE_CAPACITY; ++i)
        if (g_game.corpse_storage[i].active && g_game.corpse_storage[i].name &&
            strcmp(g_game.corpse_storage[i].name, "FrogQueenDead") == 0) ++corpses;
    assert(corpses == 1u);
}

/* BecomeNothing/Create_0 + Step_0: the screen shakes while the Throne wakes. */
static void test_throne_wake_shakes_screen(void)
{
    static uint8_t tiles[64u * 64u];
    NtGameInput inp;
    NtHandle h;
    unsigned t;
    float peak = 0.0f;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x5AAEu);
    nt_game_set_level(&g_game, tiles, 64u, 64u, 7u, 8u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_NOTHING, 512.0f, 512.0f, 0u);
    assert(h.index != UINT16_MAX);
    g_game.boss_storage[h.index].phase = 2u;
    g_game.boss_storage[h.index].sleep_timer = 0u;
    for (t = 0u; t < 60u; ++t) {
        nt_game_step(&g_game, inp);
        if (g_game.shake > peak) peak = g_game.shake;
    }
    assert(peak >= 4.0f);
}

/* ThroneStatue/Step_1: waking breaks nothing far from the Throne. */
static void test_throne_statues_break_on_touch(void)
{
    static uint8_t tiles[64u * 64u];
    NtHandle h;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x57A7u);
    nt_game_set_level(&g_game, tiles, 64u, 64u, 7u, 8u);
    h = nt_game_spawn_boss(&g_game, NT_BOSS_NOTHING, 512.0f, 512.0f, 0u);
    assert(h.index != UINT16_MAX);
    assert(!nt_game_throne_touches(&g_game, 512.0f, 512.0f));
    g_game.throne_active = 1u;
    assert(nt_game_throne_touches(&g_game, 512.0f + 96.0f, 512.0f));
    assert(!nt_game_throne_touches(&g_game, 512.0f + 96.0f, 512.0f + 320.0f));
}

/* Bosses are hitme: a laser stops on them and hurts them. */
static void test_laser_hurts_bosses(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtHandle h;
    const NtEntity *pl;
    int hp;
    unsigned i, t;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x1A5Eu);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    g_game.debug_run_godmode = 1u;
    pl = nt_game_player(&g_game);
    h = nt_game_spawn_boss(&g_game, NT_BOSS_SCRAP, pl->x + 100.0f, pl->y, 0u);
    assert(h.index != UINT16_MAX);
    hp = g_game.boss_storage[h.index].hp;
    for (i = 0u; i < nt_arsenal_weapon_count; ++i)
        if (strcmp(nt_arsenal_weapons[i].symbol, "wep_laser_pistol") == 0) g_game.weapon_index = i;
    g_game.ammo[5] = 50u;
    inp.fire_pressed = true;
    inp.fire_held = true;
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f;
    for (t = 0u; t < 4u; ++t) { nt_game_step(&g_game, inp); inp.fire_pressed = false; }
    assert(g_game.boss_storage[h.index].hp < hp);
}

/* scr_can_hit(other, true): a slash that stays over a boss only lands once per 6 ticks (nexthurt). */
static void test_slash_respects_boss_inframes(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtHandle h;
    const NtEntity *pl;
    int hp, last_hit = -100, hits = 0;
    unsigned i, t;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x51A5u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    g_game.debug_run_godmode = 1u;
    pl = nt_game_player(&g_game);
    h = nt_game_spawn_boss(&g_game, NT_BOSS_SCRAP, pl->x + 24.0f, pl->y, 0u);
    assert(h.index != UINT16_MAX);
    for (i = 0u; i < nt_arsenal_weapon_count; ++i)
        if (strcmp(nt_arsenal_weapons[i].symbol, "wep_shovel") == 0) g_game.weapon_index = i;
    for (t = 0u; t < 3u; ++t) nt_game_step(&g_game, inp); /* let the boss settle its starting HP */
    hp = g_game.boss_storage[h.index].hp;
    inp.fire_pressed = true; inp.fire_held = true; inp.aim_valid = true; inp.aim_degrees = 0.0f;
    for (t = 0u; t < 24u; ++t) {
        nt_game_step(&g_game, inp);
        inp.fire_pressed = false; inp.fire_held = false;
        if (g_game.boss_storage[h.index].hp < hp) {
            assert((int)t - last_hit >= 6); /* never two hits inside the 6-tick window */
            last_hit = (int)t; ++hits;
            hp = g_game.boss_storage[h.index].hp;
        }
    }
    assert(hits >= 1 && hits <= 4);
}

/* Big bosses draw above the wall tops (second pass), the rest with the normal entities. */
static void test_big_bosses_draw_in_overlay_pass(void)
{
    static uint8_t tiles[32u * 32u];
    const NtEntity *pl;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x70F1u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_HYPER_CRYSTAL, pl->x + 80.0f, pl->y, 0u).index != UINT16_MAX);
    g_boss_draw_calls = 0u; nt_game_draw(&g_game, count_boss_draw, 0);
    assert(g_boss_draw_calls == 0u);
    g_boss_draw_calls = 0u; nt_game_draw_overlay(&g_game, count_boss_draw, 0);
    assert(g_boss_draw_calls == 1u);
    nt_game_init(&g_game, 0x70F2u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_BANDIT, pl->x + 80.0f, pl->y, 0u).index != UINT16_MAX);
    g_boss_draw_calls = 0u; nt_game_draw(&g_game, count_boss_draw, 0);
    assert(g_boss_draw_calls == 1u);
    g_boss_draw_calls = 0u; nt_game_draw_overlay(&g_game, count_boss_draw, 0);
    assert(g_boss_draw_calls == 0u);
}

/* Throne2Ball/Step_0.gml:22-34: the ball gathers sprNothingBeamParticle sparks 16..48 px away,
   moving toward it (not the generic IDPD spawn spark). */
static void test_throne2_ball_uses_beam_particles(void)
{
    static uint8_t tiles[40u * 40u];
    NtGameInput inp;
    unsigned t, found = 0u;
    size_t i;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x70F3u);
    nt_game_set_level(&g_game, tiles, 40u, 40u, 20u, 20u);
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_NOTHING2, 20.0f * 32.0f + 240.0f, 20.0f * 32.0f, 0u).index != UINT16_MAX);
    for (t = 0u; t < 3000u && !found; ++t) {
        nt_game_step(&g_game, inp);
        for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i)
            if (g_game.portal_sparks[i].active && g_game.portal_sparks[i].variant == NT_PORTAL_SPARK_BEAM) found = 1u;
    }
    assert(found);
}

/* ScrapBossMissile (GML): speed stays 2 and it only dies by a wall hit + alarm[1] = 50, or by damage;
   it must not fade away on its own (the port's Bullet2 friction/fade used to remove it in ~25 ticks). */
static unsigned count_bigdog_missiles(void)
{
    unsigned n = 0u;
    size_t i;
    for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (g_game.projectile_used[i] && g_game.projectile_storage[i].hostile == 26u) ++n;
    return n;
}

static void test_bigdog_missiles_do_not_fade(void)
{
    static uint8_t tiles[60u * 60u];
    NtGameInput inp;
    unsigned t, born = 0u, alive_after = 0u;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x1234u);
    nt_game_set_level(&g_game, tiles, 60u, 60u, 30u, 30u);
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_SCRAP, 30.0f * 32.0f + 200.0f, 30.0f * 32.0f, 0u).index != UINT16_MAX);
    assert(nt_game_damage_boss(&g_game, 0u, 30.0f)); /* wakes it */
    for (t = 0u; t < 400u; ++t) {
        nt_game_step(&g_game, inp);
        if (!born && count_bigdog_missiles()) born = t;
        if (born && t == born + 40u) alive_after = count_bigdog_missiles();
    }
    assert(born != 0u && alive_after >= 1u);
}

/* ScrapBossMissile is an enemy (22 HP): a slash hurts it, at most once per 6 ticks, and never bats it. */
static void test_melee_hurts_bigdog_missile(void)
{
    static uint8_t tiles[60u * 60u];
    NtGameInput inp;
    NtGameProjectile *missile = NULL;
    const NtEntity *pl;
    size_t i;
    unsigned t;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x2233u);
    nt_game_set_level(&g_game, tiles, 60u, 60u, 30u, 30u);
    g_game.debug_run_godmode = 1u;
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_SCRAP, 30.0f * 32.0f + 200.0f, 30.0f * 32.0f, 0u).index != UINT16_MAX);
    assert(nt_game_damage_boss(&g_game, 0u, 30.0f));
    for (t = 0u; t < 400u && !missile; ++t) {
        nt_game_step(&g_game, inp);
        for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (g_game.projectile_used[i] && g_game.projectile_storage[i].hostile == 26u)
                missile = &g_game.projectile_storage[i];
    }
    assert(missile);
    for (i = 0u; i < nt_arsenal_weapon_count; ++i)
        if (strcmp(nt_arsenal_weapons[i].symbol, "wep_chicken_sword") == 0) g_game.weapon_index = i;
    g_game.reload_frames = 0u;
    pl = nt_game_player(&g_game);
    inp.aim_valid = true;
    for (t = 0u; t < 10u; ++t) {
        missile->x = pl->x + 24.0f; missile->y = pl->y;
        missile->vx = -2.0f; missile->vy = 0.0f;
        inp.fire_pressed = t == 0u;
        nt_game_step(&g_game, inp);
        assert(missile->hostile == 26u); /* still a missile: not deflected */
    }
    assert(missile->knockback == 16.0f || missile->knockback == 10.0f); /* one or two 6-damage hits */
}

/* scrFire.gml:528-537: the Smart Gun turns toward the nearest enemy, aim or not. */
static void test_smart_gun_aims_at_nearest_enemy(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    const NtEntity *pl;
    unsigned i;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x5A27u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    g_game.debug_run_godmode = 1u;
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_SCRAP, pl->x, pl->y - 120.0f, 0u).index != UINT16_MAX);
    for (i = 0u; i < nt_arsenal_weapon_count; ++i)
        if (strcmp(nt_arsenal_weapons[i].symbol, "wep_smart_gun") == 0) g_game.weapon_index = i;
    g_game.ammo[1] = 50u;
    inp.fire_pressed = true;
    inp.fire_held = true;
    inp.aim_valid = true;
    inp.aim_degrees = 180.0f; /* aiming away from the enemy, which is above */
    nt_game_step(&g_game, inp);
    assert(g_game.aim_degrees > 80.0f && g_game.aim_degrees < 100.0f);
}

/* scr_check_enemies leaves the van out: the level can end with it alive. */
static void test_van_does_not_hold_the_level(void)
{
    static uint8_t tiles[32u * 32u];
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x7A17u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    assert(nt_game_logical_enemies(&g_game) == 0u);
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_VAN, 300.0f, 300.0f, 1u).index != UINT16_MAX);
    assert(nt_game_logical_enemies(&g_game) == 0u);
}

/* A group of Technomancers gets one intro, not one each. */
static void test_technomancers_share_one_intro(void)
{
    static uint8_t tiles[32u * 32u];
    uint32_t seen[NT_GAME_BOSS_CAPACITY];
    NtGameInput inp;
    unsigned t, shown = 0u, i;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    memset(seen, 0, sizeof(seen));
    nt_game_init(&g_game, 0x7EC0u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 6u, 6u);
    g_game.debug_run_godmode = 1u;
    for (i = 0u; i < 3u; ++i)
        assert(nt_game_spawn_boss(&g_game, NT_BOSS_TECHNOMANCER, 100.0f + 150.0f * (float)i,
            300.0f, 1u).index != UINT16_MAX);
    for (t = 0u; t < 400u; ++t) {
        nt_game_step(&g_game, inp);
        if (nt_game_next_boss_intro(&g_game, seen) == NT_BOSS_TECHNOMANCER) ++shown;
    }
    assert(shown == 1u);
}

static void test_bandit_and_bigdog_follow_gml(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtHandle h;
    uint32_t seen[NT_GAME_BOSS_CAPACITY];
    unsigned t, i, pieces = 0u;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    memset(seen, 0, sizeof(seen));

    nt_game_init(&g_game, 0xBA4Du);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_BANDIT, 300.0f, 300.0f, 0u);
    assert(h.index != UINT16_MAX);
    assert(nt_game_next_boss_intro(&g_game, seen) == -1);
    for (t = 0u; t < 90u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.boss_storage[h.index].intro_done);
    assert(nt_game_next_boss_intro(&g_game, seen) == NT_BOSS_BANDIT);

    nt_game_init(&g_game, 0xD06u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 3u, 6u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_SCRAP, 300.0f, 300.0f, 0u);
    assert(h.index != UINT16_MAX);
    assert(nt_game_damage_boss(&g_game, h.index, 30.0f));
    assert(g_game.boss_storage[h.index].sleeping == 2u);
    for (t = 0u; t < 20u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.boss_storage[h.index].sleeping == 0u);
    assert(nt_game_damage_boss(&g_game, h.index, 100000.0f));
    for (t = 0u; t < 50u; ++t) nt_game_step(&g_game, inp);
    for (i = 0u; i < NT_GAME_CORPSE_CAPACITY; ++i)
        if (g_game.corpse_storage[i].active && g_game.corpse_storage[i].still) ++pieces;
    assert(pieces == 6u);
    /* The portal waits: ScrapBossCorpse alarm[0] = 90 after the pieces appear. */
    for (t = 0u; t < 30u; ++t) nt_game_step(&g_game, inp);
    assert(!g_game.portal_active);
    for (t = 0u; t < 90u; ++t) nt_game_step(&g_game, inp);
    assert(g_game.portal_active);
}

/* Nothing/Alarm_2: the six HorrorBullets fan out around straight down (addangle sweep), never sideways, even when
   aim_deg points at a player standing at the side. */
static void test_throne_volley_goes_down(void)
{
    static uint8_t tiles[64u * 64u];
    NtGameInput inp;
    NtHandle h;
    unsigned i, t, found = 0u;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0x76A1u);
    nt_game_set_level(&g_game, tiles, 64u, 64u, 7u, 8u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_NOTHING, 512.0f, 512.0f, 0u);
    assert(h.index != UINT16_MAX);
    g_game.boss_storage[h.index].phase = 3u;
    g_game.boss_storage[h.index].alarm1 = 600u; /* no other attack in the window */
    g_game.boss_storage[h.index].aim_deg = 0.0f; /* what the generic update used to leave: the player at the side */
    g_game.boss_storage[h.index].addangle = 10.0f;
    g_game.boss_storage[h.index].ammo = 1u;
    g_game.boss_storage[h.index].alarm2 = 1u;
    for (t = 0u; t < 4u; ++t) {
        nt_game_step(&g_game, inp);
        for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
            const NtGameProjectile *pr = &g_game.projectile_storage[i];
            if (!g_game.projectile_used[i] || !pr->hostile || pr->vy <= 0.0f) continue;
            /* 270 +/- (10 +/- 20) is at most 40 degrees off vertical: vy = 6 cos(40) >= 4.5 */
            if (pr->vy >= 4.5f && fabsf(pr->vx) <= 4.0f) ++found;
        }
        if (found) break;
    }
    assert(found == 6u); /* three nozzles on each side, all heading down at speed 6 */
}

/* Player/Collision_Van.gml: inside the HQ (triedhq is set) a Van cannot be used to leave. */
static void test_hq_van_cannot_be_boarded(void)
{
    nt_game_init(&g_game, 0x4851u);
    assert(!g_game.tried_hq);
    nt_game_set_area_id(&g_game, 106);
    assert(g_game.tried_hq);
}

/* scr_explosion_generic_hit: each tick pushes the target out, so one blast does not burn all its ticks. */
static void test_blast_pushes_boss_out(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp;
    NtHandle h;
    int32_t before;
    unsigned t;
    memset(&inp, 0, sizeof(inp));
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, 0xB1A57u);
    nt_game_set_level(&g_game, tiles, 32u, 32u, 4u, 4u);
    g_game.debug_run_godmode = 1u;
    h = nt_game_spawn_boss(&g_game, NT_BOSS_LAST, 500.0f, 500.0f, 0u);
    assert(h.index != UINT16_MAX);
    for (t = 0u; t < 30u; ++t) nt_game_step(&g_game, inp);
    before = g_game.boss_storage[h.index].hp;
    assert(before == g_game.boss_storage[h.index].max_hp); /* his own arrival blast spares him */
    {
        const float bx = g_game.boss_storage[h.index].x - 10.0f, by = g_game.boss_storage[h.index].y;
        nt_game_spawn_explosion_typed(&g_game, bx, by, NT_EXPLO_NORMAL);
        for (t = 0u; t < 30u; ++t) nt_game_step(&g_game, inp);
        /* carried out of the blast: far fewer than its 23 ticks of 5 damage land */
        assert(hypotf(g_game.boss_storage[h.index].x - bx, g_game.boss_storage[h.index].y - by) > 30.0f);
        assert(before - g_game.boss_storage[h.index].hp < 80);
    }
}

/* ULTRA CROSSBOW goes through walls, ULTRA GRENADE breaks them at its own fuse and the FLARE leaves a
   trail of flames; touching explosions shove each other apart. */
static unsigned fire_in_room(unsigned weapon_id, unsigned *most_shots)
{
    static uint8_t tiles[64u * 64u];
    NtGameInput inp;
    unsigned t, i, before = 0u, after = 0u;
    size_t w;
    memset(&inp, 0, sizeof(inp));
    for (i = 0u; i < 64u * 64u; ++i) tiles[i] = NT_TILE_WALL;
    for (t = 30u; t < 35u; ++t) for (i = 26u; i < 35u; ++i) tiles[t * 64u + i] = NT_TILE_FLOOR;
    nt_game_init(&g_game, 7u);
    nt_game_set_level(&g_game, tiles, 64u, 64u, 28u, 32u);
    for (i = 0u; i < 64u * 64u; ++i) before += g_game.tiles[i] == NT_TILE_WALL;
    g_game.debug_run_godmode = 1u;
    g_game.rad = g_game.max_rad = 1000u;
    for (w = 0u; w < nt_arsenal_weapon_count && nt_arsenal_weapons[w].id != weapon_id; ++w) {}
    assert(w < nt_arsenal_weapon_count);
    g_game.weapon_index = w;
    for (i = 0u; i < 6u; ++i) g_game.ammo[i] = 999u;
    inp.aim_valid = true;
    *most_shots = 0u;
    for (t = 0u; t < 150u; ++t) {
        unsigned n = 0u;
        inp.fire_pressed = inp.fire_held = t == 1u;
        nt_game_step(&g_game, inp);
        for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i) n += g_game.projectile_used[i] != 0u;
        if (n > *most_shots) *most_shots = n;
    }
    for (i = 0u; i < 64u * 64u; ++i) after += g_game.tiles[i] == NT_TILE_WALL;
    return before - after;
}

static unsigned gas_in_room(unsigned weapon_id)
{
    unsigned shots, i, gas = 0u;
    (void)fire_in_room(weapon_id, &shots);
    for (i = 0u; i < NT_GAME_DECOR_CAPACITY; ++i) gas += g_game.decor_storage[i].bullet_hit == 10u;
    return gas;
}

static void test_ultra_weapons_and_flare(void)
{
    unsigned shots, w;
    for (w = 0u; w < nt_arsenal_weapon_count; ++w)
        if (strcmp(nt_arsenal_weapons[w].projectile_symbol, "ToxicGrenade") == 0)
            assert(gas_in_room(nt_arsenal_weapons[w].id) >= 20u); /* the fuse lets the gas out too */
    assert(fire_in_room(94u, &shots) >= 3u);  /* ultra crossbow */
    assert(fire_in_room(95u, &shots) >= 1u);  /* ultra grenade launcher */
    assert(fire_in_room(111u, &shots) >= 9u); /* super plasma: the shot and its children */
    (void)fire_in_room(52u, &shots);          /* flare gun: flare + trail, then 20 flames */
    assert(shots >= 30u);
    nt_game_init(&g_game, 5u);
    nt_game_spawn_explosion_typed(&g_game, 500.0f, 500.0f, NT_EXPLO_NORMAL);
    nt_game_spawn_explosion_typed(&g_game, 504.0f, 500.0f, NT_EXPLO_NORMAL);
    {
        NtGameInput inp;
        unsigned t;
        memset(&inp, 0, sizeof(inp));
        for (t = 0u; t < 5u; ++t) nt_game_step(&g_game, inp);
    }
    assert(hypotf(g_game.blasts[0].x - g_game.blasts[1].x, g_game.blasts[0].y - g_game.blasts[1].y) > 40.0f);
}

/* A splinter that hits stays pinned on the enemy (BoltStick) with its own sprite, never piercing. */
static void test_splinter_pins_on_enemy(void)
{
    static uint8_t tiles[64u * 64u];
    NtGameInput inp;
    unsigned t, i, pins = 0u;
    size_t w;
    memset(&inp, 0, sizeof(inp));
    for (i = 0u; i < 64u * 64u; ++i) tiles[i] = NT_TILE_FLOOR;
    nt_game_init(&g_game, 7u);
    nt_game_set_level(&g_game, tiles, 64u, 64u, 28u, 32u);
    g_game.debug_run_godmode = 1u;
    for (w = 0u; w < nt_arsenal_weapon_count && nt_arsenal_weapons[w].id != 62u; ++w) {}
    g_game.weapon_index = w;
    for (i = 0u; i < 6u; ++i) g_game.ammo[i] = 999u;
    {
        const NtEntity *p = nt_entity_get_const(&g_game.entities, g_game.player);
        assert(nt_game_spawn_enemy(&g_game, "Salamander", p->x + 120.0f, p->y, 1u));
    }
    inp.aim_valid = true;
    for (t = 0u; t < 12u; ++t) {
        inp.fire_pressed = inp.fire_held = t == 1u;
        nt_game_step(&g_game, inp);
    }
    for (i = 0u; i < NT_GAME_DECOR_CAPACITY; ++i)
        pins += g_game.decor_storage[i].bullet_hit == 63u && g_game.decor_storage[i].life_frames != 0u;
    assert(pins >= 1u);
}

/* The same shot in the game's own 16px walls (the app's callbacks), at several angles. */
static NtWorldTiles g_wt;
static uint8_t g_wt_floor[64u * 64u], g_wt_kind[128u * 128u], g_wt_meta[128u * 128u], g_wt_32[64u * 64u];
static bool wt_is_wall(void *u, int x, int y) { (void)u; return nt_world_sub_is_wall(&g_wt, x, y); }
static void wt_destroy(void *u, float x, float y, float r, bool scorch)
{
    (void)u; (void)scorch;
    (void)nt_world_tiles_destroy_radius(&g_wt, g_wt_32, x, y, r, 1u);
}

static unsigned wt_broken(float aim)
{
    NtGameInput inp;
    unsigned t, i, broken = 0u;
    size_t w;
    memset(&inp, 0, sizeof(inp));
    for (i = 0u; i < 64u * 64u; ++i) g_wt_32[i] = NT_TILE_WALL;
    for (t = 30u; t < 35u; ++t) for (i = 26u; i < 35u; ++i) g_wt_32[t * 64u + i] = NT_TILE_FLOOR;
    assert(nt_world_tiles_build(&g_wt, g_wt_32, 64u, 64u, 1, 1u, 3u, g_wt_floor, sizeof(g_wt_floor),
        g_wt_kind, sizeof(g_wt_kind), g_wt_meta, sizeof(g_wt_meta)));
    nt_game_init(&g_game, 7u);
    nt_game_set_level(&g_game, g_wt_32, 64u, 64u, 30u, 32u);
    nt_game_set_world_callbacks(&g_game, wt_destroy, NULL, wt_is_wall, NULL);
    g_game.debug_run_godmode = 1u;
    g_game.rad = g_game.max_rad = 1000u;
    for (w = 0u; w < nt_arsenal_weapon_count && nt_arsenal_weapons[w].id != 94u; ++w) {}
    g_game.weapon_index = w;
    for (i = 0u; i < 6u; ++i) g_game.ammo[i] = 999u;
    inp.aim_valid = true;
    inp.aim_degrees = aim;
    for (t = 0u; t < 60u; ++t) {
        inp.fire_pressed = inp.fire_held = t == 1u;
        nt_game_step(&g_game, inp);
    }
    for (i = 0u; i < 128u * 128u; ++i) broken += g_wt_kind[i] == NT_SUB_FLOOR_EXPLO;
    nt_game_set_world_callbacks(&g_game, NULL, NULL, NULL, NULL);
    return broken;
}

static void test_ultra_bolt_breaks_small_walls(void)
{
    static const float angles[] = {0.0f, 17.0f, 45.0f, 90.0f, 133.0f, 180.0f, 222.0f, 270.0f, 315.0f, 349.0f};
    unsigned k, bad = 0u;
    for (k = 0u; k < sizeof(angles) / sizeof(angles[0]); ++k) {
        const unsigned n = wt_broken(angles[k]);
        if (n < 3u) { fprintf(stderr, "angle %.0f broke %u\n", angles[k], n); ++bad; }
    }
    assert(bad == 0u);
}

int main(void)
{
    test_hq_van_cannot_be_boarded();
    test_ultra_weapons_and_flare();
    test_splinter_pins_on_enemy();
    test_ultra_bolt_breaks_small_walls();
    test_throne_volley_goes_down();
    test_boss_catalog_and_scaling();
    test_boss_lifecycle_always_drawn_and_reset();
    test_boss_debug_room_and_generators_destructible();
    test_group1_boss_ai_and_natural_spawns();
    test_mom_and_hyper_crystal_follow_gml();
    test_smart_gun_aims_at_nearest_enemy();
    test_throne_wake_shakes_screen();
    test_throne_statues_break_on_touch();
    test_slash_respects_boss_inframes();
    test_big_bosses_draw_in_overlay_pass();
    test_throne2_ball_uses_beam_particles();
    test_bigdog_missiles_do_not_fade();
    test_melee_hurts_bigdog_missile();
    test_frog_queen_leaves_corpse();
    test_laser_hurts_bosses();
    test_van_does_not_hold_the_level();
    test_technomancers_share_one_intro();
    test_bandit_and_bigdog_follow_gml();
    test_hostile_horror_follows_gml();
    test_captain_victory_follows_gml();
    test_generators_are_symmetric();
    test_throne_is_solid_and_centred();
    test_throne_generators_are_counted();
    test_throne_room_position();
    test_big_guardian_ring_speeds();
    test_lil_hunter_death_leaves_body();
    test_blast_pushes_boss_out();
    return 0;
}
