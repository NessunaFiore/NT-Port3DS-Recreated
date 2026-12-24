#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "nt_gameplay.h"
#include "nt_levelgen.h"

static NtGame g_game;
static uint8_t g_tiles[64u * 64u];
static uint8_t g_flags[64u * 64u];

static void make_open_room(uint16_t w, uint16_t h)
{
    uint16_t x, y;
    for (y = 0u; y < h; ++y) {
        for (x = 0u; x < w; ++x) {
            const bool border = (x == 0u || y == 0u || x + 1u == w || y + 1u == h);
            g_tiles[(size_t)y * w + x] = border ? NT_TILE_WALL : NT_TILE_FLOOR;
            g_flags[(size_t)y * w + x] = border ? 0u : NT_CANDIDATE_ENEMY;
        }
    }
}

static void test_secret_structures_1to1(void)
{
    NtGameInput inp = {0};
    make_open_room(24u, 24u);

    /* 1. ProtoStatue: in L0 does NOT spawn in 1-2 or 7-2; DOES spawn in 3-2 & 5-2; in L1+ spawns in 1-2 & 7-2! */
    nt_game_init(&g_game, 0xA001u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 1, 2u, 3u, 0u, 0xA001u));
    assert(g_game.proto_statue_active == 0u);
    nt_game_init(&g_game, 0xA002u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 7, 2u, 3u, 0u, 0xA002u));
    assert(g_game.proto_statue_active == 0u);
    nt_game_init(&g_game, 0xA003u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 3, 2u, 3u, 0u, 0xA003u));
    assert(g_game.proto_statue_active == 1u);
    /* Damage below 70% opens statue -> spawns 2 IDPD portals -> absorbs rads (>24) -> charged -> destroy opens green ProtoPortal (100)! */
    assert(nt_game_damage_proto_statue(&g_game, g_game.proto_statue_x, g_game.proto_statue_y, 8.0f, 50.0f));
    assert(g_game.proto_statue_opened == 1u);
    /* Only resting rads are pulled in (Rad/Collision_ProtoStatue.gml), one point each. */
    {
        unsigned k;
        g_game.debug_run_godmode = 1u;
        for (k = 0u; k < 5u; ++k)
            (void)nt_game_spawn_rads(&g_game, g_game.proto_statue_x, g_game.proto_statue_y, 8u);
        for (k = 0u; k < 90u && !g_game.proto_statue_charged; ++k) nt_game_step(&g_game, inp);
    }
    assert(g_game.proto_statue_charged == 1u);
    assert(nt_game_damage_proto_statue(&g_game, g_game.proto_statue_x, g_game.proto_statue_y, 8.0f, 200.0f));
    assert(g_game.proto_statue_active == 0u);
    assert(g_game.portal_active && g_game.secret_portal_area == 100);

    /* In L1+, ProtoStatue DOES spawn in 1-2! */
    nt_game_init(&g_game, 0xA004u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 1, 2u, 3u, 1u, 0xA004u));
    assert(g_game.proto_statue_active == 1u);

    /* 2. PizzaEntrance in 2-1: explosion kills all enemies & opens portal to 102 */
    nt_game_init(&g_game, 0xA005u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 2, 1u, 1u, 0u, 0xA005u));
    assert(g_game.pizza_grate_active == 1u);
    {
        /* Only a floor showing frame 1 or 5 can hold it. */
        static uint8_t meta[24u * 24u];
        const size_t cell = 7u * 24u + 9u;
        memset(meta, 0, sizeof(meta));
        meta[cell] = 5u;
        nt_game_place_pizza_grate(&g_game, meta, 24u * 24u, 0xA005u);
        assert(g_game.pizza_grate_x == 9.0f * NT_GAME_TILE_SIZE + 16.0f);
        assert(g_game.pizza_grate_y == 7.0f * NT_GAME_TILE_SIZE + 16.0f);
    }
    nt_game_spawn_explosion_typed(&g_game, g_game.pizza_grate_x, g_game.pizza_grate_y, NT_EXPLO_NORMAL);
    assert(g_game.pizza_grate_open == 1u);
    assert(g_game.portal_active && g_game.secret_portal_area == 102);

    /* Regression: a player grenade's own fuse explosion must open the grate too. */
    nt_game_init(&g_game, 0xA005u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 2, 1u, 1u, 0u, 0xA005u));
    {
        NtGameInput input;
        NtGameProjectile *nade;
        NtHandle handle;
        void *slot = NULL;
        unsigned t;
        memset(&input, 0, sizeof(input));
        handle = nt_pool_alloc(&g_game.projectile_pool, &slot);
        nade = (NtGameProjectile *)slot;
        assert(handle.index != UINT16_MAX && nade);
        g_game.projectile_generations[handle.index] = handle.generation;
        memset(nade, 0, sizeof(*nade));
        nade->x = g_game.pizza_grate_x;
        nade->y = g_game.pizza_grate_y;
        nade->grenade = 1u;
        nade->lifetime_ticks = 90u;
        nade->age_frames = 59u;
        for (t = 0; t < 4u; ++t) nt_game_step(&g_game, input);
        assert(g_game.pizza_grate_open == 1u);
    }

    /* Regression: the sewer grate must not follow the player into another level. */
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 100, 1u, 1u, 0u, 0xA0F0u));
    assert(g_game.pizza_grate_active == 0u && g_game.pizza_grate_open == 0u);

    /* 3. CarVenus in 3-1: Screwdriver repairs -> interact (A) kills enemies & opens portal to 103 */
    nt_game_init(&g_game, 0xA006u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 3, 1u, 3u, 0u, 0xA006u));
    assert(g_game.venus_car_active == 1u && g_game.venus_car_repaired == 0u);
    /* The three screwdrivers repair it; the Jackhammer (canfix = false) does not. */
    {
        const size_t prev = g_game.weapon_index;
        size_t w;
        unsigned fixers = 0u;
        for (w = 0u; w < nt_arsenal_weapon_count; ++w) {
            g_game.weapon_index = w;
            if (!nt_game_current_weapon_can_fix(&g_game)) continue;
            assert(nt_arsenal_weapons[w].id == 27u || nt_arsenal_weapons[w].id == 53u ||
                   nt_arsenal_weapons[w].id == 101u);
            ++fixers;
        }
        assert(fixers == 3u);
        g_game.weapon_index = prev;
    }
    assert(nt_game_repair_venus_car(&g_game, g_game.venus_car_x, g_game.venus_car_y, 12.0f));
    assert(g_game.venus_car_repaired == 1u);
    {
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        pl->x = g_game.venus_car_x; pl->y = g_game.venus_car_y;
    }
    assert(nt_game_interact_secret_prop(&g_game));
    assert(g_game.portal_active && g_game.secret_portal_area == 103);

    /* 4. IceFlower in 5-1: spawns ONLY with Last Wish; 4 feeds -> removes Last Wish, +1 skillpoint, portal 105 */
    nt_game_init(&g_game, 0xA007u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 5, 1u, 3u, 0u, 0xA007u));
    assert(g_game.ice_flower_active == 0u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_LAST_WISH));
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 5, 1u, 3u, 0u, 0xA008u));
    assert(g_game.ice_flower_active == 1u);
    {
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        unsigned f;
        pl->x = g_game.ice_flower_x; pl->y = g_game.ice_flower_y;
        for (f = 0u; f < 4u; ++f) assert(nt_game_interact_secret_prop(&g_game));
    }
    assert(!nt_game_has_mutation(&g_game, NT_MUT_LAST_WISH));
    assert(g_game.skillpoints == 1u);
    assert(g_game.portal_active && g_game.secret_portal_area == 105);
    /* Feeding costs 1 hp even right after a hit, and at 1 hp it kills (scr_hit_self). */
    {
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        g_game.ice_flower_active = 1u; g_game.ice_flower_feed = 0u;
        g_game.strong_spirit_ready = 0u; g_game.player_invulnerability_ticks = 5u;
        g_game.portal_active = false; g_game.portal_entering = false;
        pl->x = g_game.ice_flower_x; pl->y = g_game.ice_flower_y; pl->hp = 2;
        assert(nt_game_interact_secret_prop(&g_game) && pl->hp == 1);
        assert(nt_game_interact_secret_prop(&g_game) && pl->hp <= 0);
        assert(strcmp(g_game.death_source, "IceFlower") == 0);
    }

    /* 5. Vault (100): 1st visit (crown_visits==0) -> 0 CrownGuardians; 2nd visit (crown_visits==1) -> 2 CrownGuardians! */
    nt_game_init(&g_game, 0xA009u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 100, 1u, 1u, 0u, 0xA009u));
    {
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        pl->x = g_game.vault_pickup_x; pl->y = g_game.vault_pickup_y;
    }
    nt_game_step(&g_game, inp); /* touching the crown takes it */
    assert(!g_game.vault_pickup_active);
    assert(nt_game_live_enemies(&g_game) == 0u);
    assert(g_game.crown_points == 1u && g_game.portal_active);
    nt_game_on_level_advance(&g_game, 3u, 3u);
    assert(g_game.crown_visits == 1u);
    /* 2nd visit: a new level, so the first exit portal is gone */
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 100, 1u, 1u, 0u, 0xA00Au));
    {
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        pl->x = g_game.vault_pickup_x; pl->y = g_game.vault_pickup_y;
    }
    nt_game_step(&g_game, inp); /* touching the crown takes it */
    assert(!g_game.vault_pickup_active);
    /* The guardians come out of the statues, and the exit waits for them. */
    assert(g_game.vault_statues == 2u && !g_game.portal_active);
    assert(nt_game_live_enemies(&g_game) == 0u);
    nt_game_release_vault_guardian(&g_game, 100.0f, 100.0f);
    nt_game_release_vault_guardian(&g_game, 140.0f, 100.0f);
    assert(nt_game_live_enemies(&g_game) == 2u);
    g_game.crown_visits = 2u;
    assert(nt_game_vault_statue_count(&g_game) == 4u);
}

static void test_rev7_bosses_and_debug_hud(void)
{
    char hud[128];
    make_open_room(24u, 24u);

    /* Boss table 1:1 fixes: BanditBoss contact=0, HyperCrystal contact=200, Nothing2 contact=10, Van speed=8 */
    assert(nt_boss_by_id(NT_BOSS_BANDIT)->contact_damage == 0u);
    assert(nt_boss_by_id(NT_BOSS_HYPER_CRYSTAL)->contact_damage == 200u);
    assert(nt_boss_by_id(NT_BOSS_NOTHING2)->contact_damage == 10u);
    assert(fabsf(nt_boss_by_id(NT_BOSS_VAN)->move_speed - 8.0f) < 0.01f);

    /* Nothing: 4 generators halve HP + inactive Throne excluded from auto-aim */
    nt_game_init(&g_game, 0xB001u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 12u, 12u);
    assert(nt_game_spawn_boss(&g_game, NT_BOSS_NOTHING, 12.0f * 32.0f, 10.0f * 32.0f, 0u).index != UINT16_MAX);
    nt_game_set_autoaim_percent(&g_game, 0u, 100u);
    (void)nt_game_compute_autoaim(&g_game, 0u, 0.0f, false);
    assert(g_game.players[0].autoaim_has_target == 0u); /* inactive Throne ignored! */
    {
        const int32_t hp0 = nt_game_active_boss(&g_game)->hp;
        nt_game_on_throne_generator_destroyed(&g_game);
        nt_game_on_throne_generator_destroyed(&g_game);
        nt_game_on_throne_generator_destroyed(&g_game);
        nt_game_on_throne_generator_destroyed(&g_game);
        assert(nt_game_active_boss(&g_game)->hp == hp0 / 2);
    }

    /* Boss Room Etapa B debug HUD (ES/EN <= 320 px), freeze, force attack, hitboxes */
    assert(nt_game_debug_boss_room_start(&g_game, NT_BOSS_BANDIT, 0xB002u));
    assert(nt_game_format_boss_debug_hud(&g_game, true, hud, sizeof(hud)) > 0u);
    assert(strlen(hud) * 8u <= 320u);
    assert(nt_game_format_boss_debug_hud(&g_game, false, hud, sizeof(hud)) > 0u);
    assert(strlen(hud) * 8u <= 320u);
    nt_game_debug_boss_toggle_freeze(&g_game);
    assert(g_game.debug_boss_frozen == 1u);
    nt_game_debug_boss_force_attack(&g_game, 2u);
    assert(g_game.debug_boss_forced_attack == 2u);
    nt_game_debug_boss_toggle_hitboxes(&g_game);
    assert(g_game.debug_boss_show_hitboxes == 1u);
}

/* Last/Alarm_1..5: warping in throws a LastBall, which bursts into bullets on a wall. */
static void test_last_ball_bursts(void)
{
    NtGameInput inp;
    unsigned t;
    memset(&inp, 0, sizeof(inp));
    make_open_room(24u, 24u);
    nt_game_init(&g_game, 0xB1A5u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    g_game.debug_run_godmode = 1u;
    g_game.last_ball_active = 1u;
    g_game.last_ball_x = 8.0f * NT_GAME_TILE_SIZE;
    g_game.last_ball_y = 12.0f * NT_GAME_TILE_SIZE;
    g_game.last_ball_vx = 6.0f;
    g_game.last_ball_vy = 0.0f;
    for (t = 0u; t < 120u && g_game.last_ball_active; ++t) nt_game_step(&g_game, inp);
    assert(!g_game.last_ball_active);
    nt_game_step(&g_game, inp);
    assert(nt_game_live_projectiles(&g_game) > 20u);
}

/* No floor far from the start: the ProtoStatue and its guards must not land on the player. */
static void test_proto_statue_needs_far_floor(void)
{
    make_open_room(7u, 7u);
    nt_game_init(&g_game, 0xB2A5u);
    nt_game_set_level(&g_game, g_tiles, 7u, 7u, 3u, 3u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 7u * 7u, 7u, 3, 2u, 3u, 0u, 0xB2A5u));
    assert(!g_game.proto_statue_active);
}

/* Headless Chicken: the black sword swings the mega slash (80 damage) and a head gives 12 again. */
static void test_headless_mega_slash(void)
{
    static const int hp[2] = {0, 5};
    size_t run, i, t, sword;
    for (run = 0u; run < 2u; ++run) {
        NtGameInput inp = {0};
        NtEntity *player;
        float damage = 0.0f;
        make_open_room(24u, 24u);
        nt_game_init(&g_game, 0x5AB1u);
        nt_game_set_level(&g_game, g_tiles, 24u, 24u, 6u, 6u);
        nt_game_set_character(&g_game, 9u); /* Chicken */
        for (sword = 0u; sword < nt_arsenal_weapon_count && nt_arsenal_weapons[sword].id != 121u; ++sword) {}
        assert(sword < nt_arsenal_weapon_count);
        g_game.weapon_index = sword;
        g_game.reload_frames = 0u;
        player = nt_entity_get(&g_game.entities, g_game.player);
        assert(player);
        player->hp = hp[run];
        if (!hp[run]) { g_game.players[0].headless = 1u; g_game.players[0].bleed_ticks = 1u; }
        inp.aim_valid = true;
        inp.fire_pressed = true;
        for (t = 0u; t < 3u && damage == 0.0f; ++t) {
            nt_game_step(&g_game, inp);
            for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
                if (g_game.projectile_pool.used[i] && g_game.projectile_storage[i].slash)
                    damage = (float)g_game.projectile_storage[i].damage;
        }
        printf("black sword hp %d: slash damage %d\n", hp[run], (int)damage);
        assert((int)damage == (hp[run] ? 12 : 80));
    }
}

/* Ally/Step_0.gml: allies die as soon as the portal opens. */
static void test_allies_die_with_portal(void)
{
    NtGameInput inp = {0};
    unsigned t;
    make_open_room(24u, 24u);
    nt_game_init(&g_game, 0xA117u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 6u, 6u);
    g_game.allies[0].active = 1u;
    g_game.allies[0].hp = g_game.allies[0].max_hp = 30;
    g_game.allies[0].decay_ticks = 160u;
    g_game.allies[0].x = g_game.allies[0].y = 96.0f;
    g_game.debug_run_godmode = 1u;
    nt_game_water_mine(&g_game, 40.0f, 40.0f);
    for (t = 0u; t < 90u; ++t) {
        g_game.portal_active = true;
        nt_game_step(&g_game, inp);
    }
    assert(!g_game.allies[0].active);
    assert(!g_game.mines[0].ticks);
}

/* Explosions reach allies as they reach the player. */
static void test_allies_take_explosions(void)
{
    make_open_room(24u, 24u);
    nt_game_init(&g_game, 0xA118u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 6u, 6u);
    g_game.allies[0].active = 1u;
    g_game.allies[0].hp = g_game.allies[0].max_hp = 30;
    g_game.allies[0].x = g_game.allies[0].y = 64.0f;
    nt_game_spawn_explosion_typed(&g_game, 66.0f, 64.0f, NT_EXPLO_NORMAL);
    assert(g_game.allies[0].hp < 30);
}

static void test_prioridad_a_crowns_gold_and_death(void)
{
    char summary[128];
    unsigned i;
    make_open_room(24u, 24u);

    /* Etapa B: 13 crowns, L0 offers 6, L1+ offers 12, Death/Destiny/Luck effects */
    nt_game_init(&g_game, 0xC001u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 6u, 6u);
    assert(nt_game_begin_crown_screen(&g_game, 0u));
    /* LevCont/Create_0.gml:37-52: "no crown" plus six; Death is only offered once looping. */
    assert(g_game.crown_offer_count == 7u);
    assert(g_game.crown_offers[0] == NT_CROWN_NONE);
    assert(nt_game_select_crown_offer(&g_game, 0u));
    nt_game_set_crown(&g_game, 0u, NT_CROWN_DEATH);
    assert(nt_game_has_crown(&g_game, NT_CROWN_DEATH));
    assert(g_game.player_max_hp == 7.0f);
    assert(nt_game_begin_crown_screen(&g_game, 1u));
    assert(g_game.crown_offer_count == 7u);
    assert(g_game.crown_offers[1] == NT_CROWN_DEATH);
    nt_game_set_crown(&g_game, 0u, NT_CROWN_DESTINY);
    assert(g_game.skillpoints == 1u);
    assert(nt_game_begin_mutation_screen(&g_game));
    assert(g_game.mutation_offer_count == 1u);
    nt_game_set_crown(&g_game, 0u, NT_CROWN_LUCK);
    nt_game_on_level_advance(&g_game, 2u, 1u);
    assert(nt_game_player(&g_game)->hp == 1);

    /* Etapa C: scrDecideWepGold L0 (40..45) vs L1+ (98..103) */
    for (i = 0u; i < 16u; ++i) {
        const uint16_t w0 = nt_game_decide_wep_gold(&g_game, 0u);
        const uint16_t w1 = nt_game_decide_wep_gold(&g_game, 1u);
        assert(w0 >= 40u && w0 <= 45u && nt_weapon_is_gold(w0));
        assert(w1 >= 98u && w1 <= 103u && nt_weapon_is_gold(w1));
    }

    /* Etapa D: Enhanced Death Screen summary & waypoints */
    nt_game_set_death_cause(&g_game, "BIG BANDIT");
    assert(g_game.waypoint_count >= 1u);
    assert(nt_game_format_death_summary(&g_game, true, summary, sizeof(summary)) > 0u);
    assert(strlen(summary) * 8u <= 320u);
    assert(strstr(summary, "BIG BANDIT") != NULL);
    assert(nt_game_format_death_summary(&g_game, false, summary, sizeof(summary)) > 0u);
    assert(strlen(summary) * 8u <= 320u);
    /* Regresion: causa larga y contador grande tambien caben (antes POR: ... CORONA DE SUERTE = 43). */
    {
        const uint32_t kills = g_game.enemies_killed;
        g_game.enemies_killed = 99999u;
        nt_game_set_death_cause(&g_game, "HYPER CRYSTAL GUARDIAN");
        assert(nt_game_format_death_summary(&g_game, false, summary, sizeof(summary)) > 0u);
        assert(strlen(summary) <= 40u && strstr(summary, "HYPER CRYSTAL") != NULL);
        g_game.enemies_killed = kills;
    }

    /* Etapa E-F: Scrapyards 3-3 spawns normal enemies alongside Big Dog + Hardmode (+2 hard, Loop 1, WantVan) */
    nt_game_init(&g_game, 0x3300u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 3, 3u, 3u, 0u, 0x3300u));
    assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_SCRAP);
    assert(nt_game_live_enemies(&g_game) >= 1u);

    /* Regresion: GameCont/Other_5.gml:136 sube hard una sola vez por nivel (antes +2 en modo normal). */
    nt_game_init(&g_game, 0x4300u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    {
        const uint16_t h0 = g_game.level_hard;
        nt_game_on_level_advance(&g_game, 1u, 2u);
        assert(g_game.level_hard == (uint16_t)(h0 + 1u));
    }

    nt_game_init(&g_game, 0x4400u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    nt_game_set_hardmode(&g_game, true);
    assert(nt_game_is_hardmode(&g_game));
    assert(g_game.want_boss_loops == 1u);
    {
        const uint16_t h0 = g_game.level_hard;
        nt_game_on_level_advance(&g_game, 1u, 2u);
        assert(g_game.level_hard == (uint16_t)(h0 + 2u));
    }
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 1, 1u, 3u, 2u, 0x4401u));
    assert(g_game.want_van_active == 1u && g_game.want_van_remaining == 1u); /* loops(2) - hardmode(1) = 1 */
}

/* scr_hit.gml:20 nexthurt = current_frame + 6: one 8-tick slash lands at most twice. */
static void test_slash_respects_inframes(void)
{
    NtGameInput inp = {0};
    NtGameEnemy *enemy = NULL;
    NtEntity *body = NULL;
    size_t i, t, sword;
    make_open_room(24u, 24u);
    nt_game_init(&g_game, 0xB001u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    g_game.debug_run_godmode = 1u;
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 1, 2u, 3u, 0u, 0xB001u));
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *e = &g_game.enemy_storage[i];
        if (!g_game.enemy_used[i]) continue;
        if (!body && e->source && strcmp(e->source->name, "Bandit") == 0) {
            enemy = e;
            body = nt_entity_get(&g_game.entities, e->entity);
        } else (void)nt_entity_destroy(&g_game.entities, e->entity, &g_game);
    }
    assert(body);
    for (sword = 0u; sword < nt_arsenal_weapon_count && nt_arsenal_weapons[sword].id != 46u; ++sword) {}
    assert(sword < nt_arsenal_weapon_count);
    g_game.weapon_index = sword; /* Chicken sword: damage 6 */
    g_game.reload_frames = 0u;
    body->hp = 1000;
    inp.aim_valid = true;
    for (t = 0u; t < 12u; ++t) {
        const NtEntity *player = nt_game_player(&g_game);
        body->x = player->x + 24.0f;
        body->y = player->y;
        body->vx = body->vy = 0.0f;
        inp.fire_pressed = t == 0u;
        nt_game_step(&g_game, inp);
    }
    (void)enemy;
    printf("inframes: one slash took %d\n", 1000 - body->hp);
    assert(1000 - body->hp >= 6 && 1000 - body->hp <= 12);
}

static unsigned count_floor_weapon(uint16_t id)
{
    size_t i;
    unsigned n = 0u;
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i)
        if (g_game.pickup_used[i] && g_game.pickup_storage[i].type == NT_PICKUP_WEAPON &&
            g_game.pickup_storage[i].weapon_id == id) ++n;
    return n;
}

/* GenCont/Destroy_0.gml:169-184 and Portal/Alarm_1.gml:6-12. */
static void test_loop_gifts(void)
{
    make_open_room(24u, 24u);
    nt_game_init(&g_game, 0xC001u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    nt_game_set_character(&g_game, 1u); /* Fish */
    g_game.current_area_id = 0;
    g_game.want_boss_loops = 1u;
    nt_game_level_arrival(&g_game, 1u);
    assert(count_floor_weapon(115u) == 1u);

    nt_game_init(&g_game, 0xC002u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    g_game.current_area_id = 1;
    g_game.current_subarea = 1u;
    g_game.black_swords = 1u;
    nt_game_level_arrival(&g_game, 1u);
    assert(count_floor_weapon(121u) == 0u); /* first loop only remembers it */
    g_game.want_boss_loops = 1u;
    nt_game_level_arrival(&g_game, 1u);
    assert(count_floor_weapon(121u) == 1u && g_game.black_swords == 0u);
}

int main(void)
{
    test_slash_respects_inframes();
    test_loop_gifts();
    test_headless_mega_slash();
    test_allies_die_with_portal();
    test_allies_take_explosions();
    test_secret_structures_1to1();
    test_rev7_bosses_and_debug_hud();
    test_last_ball_bursts();
    test_proto_statue_needs_far_floor();
    test_prioridad_a_crowns_gold_and_death();
    return 0;
}
