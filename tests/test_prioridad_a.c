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
    (void)nt_game_spawn_rads(&g_game, g_game.proto_statue_x, g_game.proto_statue_y, 30u);
    nt_game_step(&g_game, inp);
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
    nt_game_spawn_explosion_typed(&g_game, g_game.pizza_grate_x, g_game.pizza_grate_y, NT_EXPLO_NORMAL);
    assert(g_game.pizza_grate_open == 1u);
    assert(g_game.portal_active && g_game.secret_portal_area == 102);

    /* 3. CarVenus in 3-1: Screwdriver repairs -> interact (A) kills enemies & opens portal to 103 */
    nt_game_init(&g_game, 0xA006u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 3, 1u, 3u, 0u, 0xA006u));
    assert(g_game.venus_car_active == 1u && g_game.venus_car_repaired == 0u);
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

    /* 5. Vault (100): 1st visit (crown_visits==0) -> 0 CrownGuardians; 2nd visit (crown_visits==1) -> 2 CrownGuardians! */
    nt_game_init(&g_game, 0xA009u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 100, 1u, 1u, 0u, 0xA009u));
    {
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        pl->x = g_game.vault_pickup_x; pl->y = g_game.vault_pickup_y;
    }
    assert(nt_game_interact_secret_prop(&g_game));
    assert(nt_game_live_enemies(&g_game) == 0u);
    assert(g_game.crown_points == 1u && g_game.portal_active);
    nt_game_on_level_advance(&g_game, 3u, 3u);
    assert(g_game.crown_visits == 1u);
    /* 2nd visit */
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 100, 1u, 1u, 0u, 0xA00Au));
    {
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        pl->x = g_game.vault_pickup_x; pl->y = g_game.vault_pickup_y;
    }
    assert(nt_game_interact_secret_prop(&g_game));
    assert(nt_game_live_enemies(&g_game) == 2u);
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

static void test_prioridad_a_crowns_gold_and_death(void)
{
    char summary[128];
    unsigned i;
    make_open_room(24u, 24u);

    /* Etapa B: 13 crowns, L0 offers 6, L1+ offers 12, Death/Destiny/Luck effects */
    nt_game_init(&g_game, 0xC001u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 6u, 6u);
    assert(nt_game_begin_crown_screen(&g_game, 0u));
    assert(g_game.crown_offer_count == 6u);
    assert(nt_game_select_crown_offer(&g_game, 0u)); /* NT_CROWN_DEATH */
    assert(nt_game_has_crown(&g_game, NT_CROWN_DEATH));
    assert(g_game.player_max_hp == 7.0f);
    assert(nt_game_begin_crown_screen(&g_game, 1u));
    assert(g_game.crown_offer_count == 12u);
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

    /* Etapa E-F: Scrapyards 3-3 spawns normal enemies alongside Big Dog + Hardmode (+2 hard, Loop 1, WantVan) */
    nt_game_init(&g_game, 0x3300u);
    nt_game_set_level(&g_game, g_tiles, 24u, 24u, 4u, 4u);
    assert(nt_game_spawn_area_population(&g_game, g_flags, 24u * 24u, 24u, 3, 3u, 3u, 0u, 0x3300u));
    assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_SCRAP);
    assert(nt_game_live_enemies(&g_game) >= 1u);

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

int main(void)
{
    test_secret_structures_1to1();
    test_rev7_bosses_and_debug_hud();
    test_prioridad_a_crowns_gold_and_death();
    return 0;
}
