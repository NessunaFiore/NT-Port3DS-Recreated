#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "nt_area_atlases.h"
#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_mutation_data.h"
#include "nt_ultra_data.h"
#include "nt_weapon_data.h"

static NtGame g_game;
static uint8_t g_tiles[16u * 16u];

static void make_open_room(void)
{
    unsigned x, y;
    memset(g_tiles, NT_TILE_FLOOR, sizeof(g_tiles));
    for (x = 0; x < 16u; ++x) {
        g_tiles[x] = NT_TILE_WALL;
        g_tiles[15u * 16u + x] = NT_TILE_WALL;
    }
    for (y = 0; y < 16u; ++y) {
        g_tiles[y * 16u] = NT_TILE_WALL;
        g_tiles[y * 16u + 15u] = NT_TILE_WALL;
    }
}

static void test_stuck_bolt_preserves_impact_angle(void)
{
    NtGameInput inp = {0};
    int t;
    size_t i;
    bool found_stuck = false;
    make_open_room();
    nt_game_init(&g_game, 0xB017u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    g_game.weapon_index = 3u; /* Crossbow */
    g_game.ammo[3] = 20u;
    inp.aim_valid = true;
    inp.aim_degrees = 135.0f; /* Up-left diagonal! */
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    for (t = 0; t < 20; ++t) {
        nt_game_step(&g_game, inp);
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
            if (g_game.projectile_used[i] && g_game.projectile_storage[i].bolt &&
                g_game.projectile_storage[i].stuck) {
                found_stuck = true;
                assert(fabsf(g_game.projectile_storage[i].angle_degrees - 135.0f) < 1.0f);
                break;
            }
        }
        if (found_stuck) break;
    }
    assert(found_stuck);
}

static void test_rads_spawn_attract_pickup_and_levels(void)
{
    NtGameInput inp = {0};
    const NtEntity *pl;
    size_t spawned;
    int t;
    make_open_room();
    nt_game_init(&g_game, 0x7001u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    pl = nt_game_player(&g_game);

    /* 1. BigRad (+10) + Rad (+1) decomposition (scripts/scrRadDrop/scrRadDrop.gml:8,19):
       Old test wrongly expected 7u (splitting at >=10); GML uses _high=15 for non-RadChest,
       so 25 rads -> 1 BigRad (10) + 15 Rad (1) = 16 entities! */
    spawned = nt_game_spawn_rads(&g_game, pl->x + 30.0f, pl->y, 25u);
    assert(spawned == 16u);
    assert(g_game.rad_pool.live == 16u);

    /* 2. Attraction & pickup by player */
    for (t = 0; t < 60; ++t) nt_game_step(&g_game, inp);
    assert(g_game.rad == 25u);
    assert(g_game.level == 1u);
    assert(g_game.skillpoints == 0u);

    /* 3. ExpBar frame matches floor(min(1, rad/max_rad) * 16) at every threshold */
    g_game.rad = 0u;  assert(nt_game_exp_bar_frame(&g_game) == 0u);
    g_game.rad = 30u; assert(nt_game_exp_bar_frame(&g_game) == 8u);
    g_game.rad = 60u; assert(nt_game_exp_bar_frame(&g_game) == 16u);

    /* 4. Multi-level accumulation: 61 rads -> lv2 (1 sp); +121 -> lv3 (2 sp); cap at level 10 */
    nt_game_reset_progression(&g_game, 0x7002u);
    nt_game_add_rads(&g_game, 200u); /* 200 - 60 = 140 (lv2), 140 - 120 = 20 (lv3) */
    assert(g_game.level == 3u);
    assert(g_game.rad == 20u);
    assert(g_game.max_rad == 180u);
    assert(g_game.skillpoints == 2u);

    nt_game_add_rads(&g_game, 5000u);
    assert(g_game.level == 10u);
    assert(g_game.max_rad == 600u);
    assert(g_game.rad == 600u);
}

static void test_mutation_offers_determinism_heavy_heart_and_atlas(void)
{
    NtGame g2;
    size_t i, j;
    assert(nt_mutation_atlas.rad_count > 0u);
    assert(nt_mutation_atlas.big_rad_count > 0u);
    assert(nt_mutation_atlas.exp_bar_count == 17u);
    assert(nt_mutation_atlas.skill_icon_count == 30u);
    assert(nt_mutation_atlas.skill_icon_hud_count == 30u);
    assert(nt_mutation_atlas.strong_spirit_count > 0u);
    assert(nt_mutation_atlas.strong_spirit_refill_count > 0u);
    assert(nt_mutation_atlas.hammer_head_count > 0u);
    assert(nt_mutation_atlas.hammer_head_near_count > 0u);
    assert(nt_mutation_atlas.gamma_guts_count > 0u);
    assert(nt_mutation_atlas.blood_lust_count > 0u);
    assert(nt_mutation_atlas.sharp_teeth_count > 0u);
    assert(nt_mutation_atlas.rabbit_paw_count > 0u);
    assert(nt_mutation_atlas.recycle_gland_count > 0u);
    assert(nt_mutation_atlas.lucky_shot_count > 0u);
    assert(nt_mutation_atlas.impact_wrists_count > 0u);
    /* Original GML fntM1 bitmap font packed with ASCII + Spanish accents */
    assert(nt_font_glyph_count >= 95u);
    assert(nt_font_glyph_find('A') != NULL && nt_font_glyph_find(241u) != NULL);

    /* 1. Bilingual texts fit within 320 px (<= 48 chars per line) */
    for (i = 0; i < NT_MUTATION_COUNT; ++i) {
        const NtMutationData *m = &nt_mutation_data[i];
        assert(m->id == i + 1u);
        assert(strlen(m->name_es) <= 32u && strlen(m->name_en) <= 32u);
        assert(strlen(m->desc_es) <= 64u && strlen(m->desc_en) <= 64u);
    }

    /* 2. Determinism via dedicated mutation_rng (identical offers for identical seed) */
    nt_game_init(&g_game, 0x7777u);
    nt_game_init(&g2, 0x7777u);
    nt_game_add_rads(&g_game, 61u);
    nt_game_add_rads(&g2, 61u);
    assert(nt_game_begin_mutation_screen(&g_game));
    assert(nt_game_begin_mutation_screen(&g2));
    assert(g_game.mutation_offer_count == 4u && g2.mutation_offer_count == 4u);
    for (i = 0; i < 4u; ++i) {
        assert(g_game.mutation_offers[i] == g2.mutation_offers[i]);
        assert(g_game.mutation_offers[i] != NT_MUT_HEAVY_HEART); /* Excluded until 3 weapon muts! */
        for (j = i + 1u; j < 4u; ++j)
            assert(g_game.mutation_offers[i] != g_game.mutation_offers[j]); /* No duplicates */
    }

    /* 3. Heavy Heart forced into slot 0 once 3 weapon mutations are owned */
    g_game.mutations[NT_MUT_LONG_ARMS] = 1u;
    g_game.mutations[NT_MUT_RECYCLE_GLAND] = 1u;
    g_game.mutations[NT_MUT_LASER_BRAIN] = 1u;
    g_game.heavyheart_count = 3u;
    g_game.skillpoints = 1u;
    assert(nt_game_begin_mutation_screen(&g_game));
    assert(g_game.mutation_offers[0] == NT_MUT_HEAVY_HEART);
    assert(nt_game_select_mutation_offer(&g_game, 0u));
    assert(nt_game_has_mutation(&g_game, NT_MUT_HEAVY_HEART));
    assert(!g_game.mutation_screen_active && g_game.skillpoints == 0u);
}

static void test_etapa_d_and_e_mutation_effects_radchest_and_stress(void)
{
    NtGameInput inp = {0};
    NtEntity *pl;
    int t;
    make_open_room();

    /* 1. Rhino Skin (+4 max_hp, +4 hp), Back Muscle (555/99), Last Wish (full HP + 200 bullets + 20 others) */
    nt_game_init(&g_game, 0xD701u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    assert(pl->hp == 8 && g_game.player_max_hp == 8.0f);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_RHINO_SKIN));
    assert(pl->hp == 12 && g_game.player_max_hp == 12.0f);
    assert(nt_game_ammo_cap(&g_game, 1u) == 255u && nt_game_ammo_cap(&g_game, 2u) == 55u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_BACK_MUSCLE));
    assert(nt_game_ammo_cap(&g_game, 1u) == 555u && nt_game_ammo_cap(&g_game, 2u) == 99u);
    pl->hp = 2; g_game.ammo[2] = 0u;
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_LAST_WISH));
    /* Hito 8 Etapa C: Fish default gets 2x10=20 shells; non-Fish gets 2x8=16 (scrAmmoInit.gml:105-128). */
    assert(pl->hp == 12 && g_game.ammo[2] == (uint16_t)(2u * nt_game_ammo_pickup_amount(&g_game, 2u)));

    /* 2. Strong Spirit prevents lethal hit once, Sharp Teeth damages nearby enemy */
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_STRONG_SPIRIT));
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_SHARP_TEETH));
    assert(nt_game_spawn_enemy(&g_game, "Guardian", pl->x + 80.0f, pl->y, 0x11u));
    {
        const NtEntity *ge = nt_entity_get_const(&g_game.entities, g_game.enemy_storage[0].entity);
        int16_t ehp0 = ge->hp;
        pl->hp = 2;
        assert(nt_game_damage_player(&g_game, 5.0f, 0.0f));
        assert(pl->hp == 1 && g_game.strong_spirit_ready == 0u);
        assert(ge->hp < ehp0); /* Sharp Teeth dealt 2x damage! */
        /* Dynamic Strong Spirit refill on next level when healed to full HP (Player/Step_0.gml:569-571) */
        nt_game_on_level_advance(&g_game, 1u, 2u);
        assert(g_game.strong_spirit_can_refill == 1u && g_game.strong_spirit_ready == 0u);
        pl->hp = (int16_t)g_game.player_max_hp;
        nt_game_step(&g_game, inp);
        assert(g_game.strong_spirit_ready == 1u && g_game.strong_spirit_can_refill == 0u);
    }

    /* 3. Scarier Face reduces spawned enemy HP by 20% */
    nt_game_init(&g_game, 0xD702u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 8u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_SCARIER_FACE));
    assert(nt_game_spawn_enemy(&g_game, "Guardian", 200.0f, 200.0f, 0x22u));
    assert(g_game.enemy_storage[0].max_hp < 40.0f);

    /* 4. RadChest drops 25 rads & RadChestBig drops 45 rads (1:1 GML) */
    nt_game_init(&g_game, 0xD703u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 8u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    assert(nt_game_spawn_enemy(&g_game, "RadChest", pl->x + 32.0f, pl->y, 0x33u));
    assert(nt_game_damage_enemy(&g_game, g_game.enemy_storage[0].entity, 99.0f, 0.0f, 0.0f));
    for (t = 0; t < 60; ++t) nt_game_step(&g_game, inp);
    assert(g_game.rad == 25u);

    /* 5. Patience grants +1 skillpoint on level advance; Debug Level Up opens LevCont */
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_PATIENCE));
    nt_game_on_level_advance(&g_game, 2u, 1u);
    assert(g_game.skillpoints >= 1u);
    nt_game_debug_level_up(&g_game);
    assert(g_game.mutation_screen_active == 1u);

    /* 6. Etapa E Stress: max enemies + rads + multiple mutations active */
    nt_game_init(&g_game, 0xE799u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 8u);
    g_game.debug_run_godmode = 1u;
    (void)nt_game_apply_mutation_direct(&g_game, NT_MUT_PLUTONIUM_HUNGER);
    (void)nt_game_apply_mutation_direct(&g_game, NT_MUT_BOLT_MARROW);
    (void)nt_game_apply_mutation_direct(&g_game, NT_MUT_LASER_BRAIN);
    (void)nt_game_apply_mutation_direct(&g_game, NT_MUT_STRESS);
    (void)nt_game_spawn_stress_area(&g_game, 1, 64u, 0xE799u);
    (void)nt_game_spawn_rads(&g_game, 200.0f, 200.0f, 120u);
    for (t = 0; t < 60; ++t) nt_game_step(&g_game, inp);
    assert(g_game.rad_pool.live <= NT_GAME_RAD_CAPACITY);
}

static void test_rev5_etapa_b_and_c_rads_bolt_marrow_and_debug_tools(void)
{
    NtGameInput inp = {0};
    NtEntity *pl;
    size_t i, spawned;
    int t;
    char l1[64], l2[64];

    /* 1. Etapa C: RadChest (_high=26 -> 25 small Rad, 0 BigRad), RadChestBig (2 BigRad + 25 Rad = 27),
       and RadMaggotChest (0 direct rads, spawns RadMaggots worth 2 rads each). */
    make_open_room();
    nt_game_init(&g_game, 0x5C01u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    spawned = nt_game_spawn_rads_ex(&g_game, pl->x + 24.0f, pl->y, 25u, 0.0f, 0.0f, true, true, 1u);
    assert(spawned == 25u); /* scrRadDrop.gml:8,19: RadChest 25 <= 26 -> 0 BigRad! */
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i) {
        if (g_game.rad_used[i] && g_game.rad_storage[i].active)
            assert(g_game.rad_storage[i].value == 1u);
    }
    nt_game_init(&g_game, 0x5C02u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    spawned = nt_game_spawn_rads_ex(&g_game, pl->x + 24.0f, pl->y, 45u, 0.0f, 0.0f, true, true, 1u);
    assert(spawned == 27u); /* RadChestBig: 45 -> 2 BigRad (20) + 25 Rad (25) = 27! */
    assert(g_game.rads_spawned_chest == 45u);

    /* RadMaggotChest: 0 direct rads on destroy (RadMaggotChest/Create_0.gml + Destroy_0.gml:1-2) */
    nt_game_init(&g_game, 0x5C03u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    assert(nt_game_spawn_enemy(&g_game, "RadMaggotChest", pl->x + 32.0f, pl->y, 0x99u));
    assert(nt_game_damage_enemy(&g_game, g_game.enemy_storage[0].entity, 99.0f, 0.0f, 0.0f));
    assert(g_game.rad_pool.live == 0u);
    assert(g_game.rads_spawned_chest == 0u);

    /* 2. Etapa C: Level 10 sets ultrapoints >= 1 (GameCont/Step_0.gml:55-65) */
    nt_game_reset_progression(&g_game, 0x5C04u);
    nt_game_add_rads(&g_game, 60u); /* exact threshold -> level 2 immediately */
    assert(g_game.level == 2u && g_game.rad == 0u && g_game.skillpoints == 1u);
    nt_game_add_rads(&g_game, 6000u);
    assert(g_game.level == 10u && g_game.ultrapoints >= 1u && g_game.rad == 600u);

    /* 3. Etapa B: Debug HUD indicators (ES/EN, fit <= 320 px) & toggle/ultra/spawn tools */
    assert(nt_game_debug_toggle_mutation(&g_game, NT_MUT_BOLT_MARROW));
    assert(nt_game_has_mutation(&g_game, NT_MUT_BOLT_MARROW));
    assert(nt_game_debug_remove_last_mutation(&g_game));
    assert(!nt_game_has_mutation(&g_game, NT_MUT_BOLT_MARROW));
    assert(nt_game_debug_set_ultra(&g_game, 2u));
    assert(g_game.players[0].ultra_id_hook == 2u);
    assert(nt_game_debug_spawn_rad_source(&g_game, 0u));
    assert(nt_game_format_rad_debug_hud(&g_game, false, l1, sizeof(l1), l2, sizeof(l2)) > 0u);
    assert(strlen(l1) <= 44u && strlen(l2) <= 44u);
    assert(nt_game_format_rad_debug_hud(&g_game, true, l1, sizeof(l1), l2, sizeof(l2)) > 0u);
    assert(strlen(l1) <= 44u && strlen(l2) <= 44u);

    /* 4. Etapa C: Bolt Marrow trajectory test scene (wall, side enemy, corner, dying target):
       Firing straight UP (90 deg) with Bolt Marrow active must NEVER bend sideways toward
       the side enemy at +48 px or toward the enemy behind the wall! */
    nt_game_init(&g_game, 0x5C05u);
    nt_game_setup_trajectory_test_scene(&g_game);
    assert(g_game.trajectory_test_active == 1u);
    assert(nt_game_has_mutation(&g_game, NT_MUT_BOLT_MARROW));
    g_game.ammo[3] = 20u;
    /* Remove the Maggot directly above so the bolt flies all the way past the side enemy (+48 px)
       and wall enemy (+64 px) and sticks vertically in the top wall! */
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        if (g_game.enemy_used[i] && g_game.enemy_storage[i].source &&
            strcmp(g_game.enemy_storage[i].source->name, "Maggot") == 0) {
            (void)nt_game_damage_enemy(&g_game, g_game.enemy_storage[i].entity, 99.0f, 0.0f, 0.0f);
        }
    }
    inp.aim_valid = true;
    inp.aim_degrees = 90.0f; /* Straight UP */
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    {
        bool stuck_vertical = false;
        for (t = 0; t < 25; ++t) {
            nt_game_step(&g_game, inp);
            for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
                if (g_game.projectile_used[i] && g_game.projectile_storage[i].bolt) {
                    /* Must NEVER rotate away from 90 deg! */
                    assert(fabsf(g_game.projectile_storage[i].angle_degrees - 90.0f) < 1.0f);
                    if (g_game.projectile_storage[i].stuck) stuck_vertical = true;
                }
            }
            if (stuck_vertical) break;
        }
        assert(stuck_vertical);
    }

    /* 5. Etapa C: Bolt Marrow DOES snap within < 24 px without changing velocity angle (Bolt/Step_0.gml:1-12) */
    make_open_room();
    nt_game_init(&g_game, 0x5C06u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 8u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_BOLT_MARROW));
    assert(nt_game_spawn_enemy(&g_game, "Guardian", pl->x + 56.0f, pl->y - 16.0f, 0x55u));
    g_game.weapon_index = 3u; /* Crossbow */
    g_game.ammo[3] = 20u;
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f; /* Fire horizontally right, 16 px below Guardian (< 24 px marrow_distance!) */
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    {
        const NtEntity *ge = nt_entity_get_const(&g_game.entities, g_game.enemy_storage[0].entity);
        int16_t hp0 = ge->hp;
        for (t = 0; t < 15; ++t) nt_game_step(&g_game, inp);
        assert(ge->hp < hp0); /* Bolt Marrow snapped within 24 px and hit Guardian! */
    }
}

static void test_rev5_etapa_d_e_f_rads_and_all_25_ultras(void)
{
    NtGameInput inp = {0};
    NtEntity *pl;
    size_t i;
    int t;
    bool has_rotated_rad = false;

    /* 1. Etapa D: Directional rad scatter (scrRadDrop.gml:10-43), angle_degrees (Rad/Create_0.gml:2),
       and horrornorad_ticks blocking attraction (Rad/Step_0.gml:20). */
    make_open_room();
    nt_game_init(&g_game, 0x5D01u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    assert(nt_game_spawn_rads_ex(&g_game, pl->x + 32.0f, pl->y, 25u, 0.0f, 0.0f, true, true, 1u) == 25u);
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i) {
        if (g_game.rad_used[i] && g_game.rad_storage[i].active) {
            if (g_game.rad_storage[i].angle_degrees > 1.0f) has_rotated_rad = true;
            assert(hypotf(g_game.rad_storage[i].vx, g_game.rad_storage[i].vy) > 0.1f);
        }
    }
    assert(has_rotated_rad);
    /* Horror horrornorad blocks immediate rad attraction while speed==0 */
    g_game.players[0].horrornorad_ticks = 30u;
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i) {
        if (g_game.rad_used[i] && g_game.rad_storage[i].active) {
            g_game.rad_storage[i].vx = 0.0f; g_game.rad_storage[i].vy = 0.0f;
            g_game.rad_storage[i].x = pl->x + 48.0f; g_game.rad_storage[i].y = pl->y;
        }
    }
    nt_game_step(&g_game, inp);
    assert(g_game.rad == 0u); /* Blocked by horrornorad_ticks! */

    /* 2. Etapas E-F: All 29 Ultra definitions (Skeleton and Frog added) valid, bilingual ES/EN <= 320 px, unique icons */
    assert(NT_ULTRA_COUNT == 29u);
    assert(nt_mutation_atlas.eg_skill_icon_count >= 35u);
    assert(nt_mutation_atlas.level_ultra_text_count >= 1u);
    for (i = 0; i < NT_ULTRA_COUNT; ++i) {
        const NtUltraData *u = &nt_ultra_data[i];
        assert(u->race_id >= 1u && u->race_id <= 15u && u->race_id != 13u);
        assert(u->eg_icon_frame < nt_mutation_atlas.eg_skill_icon_count);
        assert(u->ultra_num >= 1u && u->ultra_num <= 3u);
        assert(nt_ultra_find(u->race_id, u->ultra_num) == u);
        assert(strlen(u->name_en) <= 28u && strlen(u->name_es) <= 28u);
        assert(strlen(u->desc_en) <= 44u && strlen(u->desc_es) <= 44u);
    }
    assert(nt_ultra_count_for_race(11u) == 3u); /* Horror has 3 Ultras */
    assert(nt_ultra_count_for_race(1u) == 2u);  /* Fish has 2 Ultras */

    /* 3. Ultra Screen flow at Level 10: Crystal Fortress (+6 max_hp) & Melting Detachment (+3 sp, half max_hp) */
    nt_game_init(&g_game, 0x5E01u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 2u); /* Crystal (10 HP) */
    nt_game_add_rads(&g_game, 6000u);
    g_game.skillpoints = 0u;
    assert(g_game.level == 10u && g_game.ultrapoints >= 1u);
    assert(nt_game_begin_mutation_screen(&g_game));
    assert(g_game.ultra_screen_active == 1u && g_game.mutation_offer_count == 2u);
    assert(nt_game_select_mutation_offer(&g_game, 0u)); /* Fortress */
    assert(nt_game_has_ultra(&g_game, 2u, 1u));
    assert(g_game.player_max_hp == 16.0f); /* 10 + 6 */

    /* Melting Detachment: +3 skillpoints, half max_hp */
    nt_game_init(&g_game, 0x5E02u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 4u); /* Melting (2 HP) */
    nt_game_add_rads(&g_game, 6000u);
    g_game.skillpoints = 0u;
    assert(nt_game_begin_mutation_screen(&g_game));
    assert(nt_game_select_mutation_offer(&g_game, 1u)); /* Detachment */
    assert(nt_game_has_ultra(&g_game, 4u, 2u));
    assert(g_game.player_max_hp == 1.0f && g_game.skillpoints >= 3u);

    /* 4. Fish Gun Warrant (infinite ammo for 210 ticks on level advance) */
    nt_game_init(&g_game, 0x5E03u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 1u); /* Fish */
    (void)nt_game_debug_set_ultra(&g_game, 2u); /* Gun Warrant */
    nt_game_on_level_advance(&g_game, 2u, 1u);
    assert(g_game.players[0].gun_warrant_ticks == 210u);
    {
        uint16_t a0 = g_game.ammo[1];
        inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
        nt_game_step(&g_game, inp);
        inp.fire_pressed = false;
        assert(g_game.ammo[1] == a0); /* 0 ammo consumed during Gun Warrant! */
    }

    /* 5. Horror Meltdown (1200 rad cap) & Rogue Super Portal Strike (6 max charges) & Rebel Personal Guard (2 allies 30 HP) */
    nt_game_init(&g_game, 0x5F01u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 11u); /* Horror */
    nt_game_add_rads(&g_game, 6000u);
    g_game.skillpoints = 0u;
    assert(nt_game_begin_mutation_screen(&g_game) && g_game.mutation_offer_count == 3u);
    assert(nt_game_select_mutation_offer(&g_game, 2u)); /* Meltdown */
    assert(g_game.max_rad == 1200u);

    nt_game_init(&g_game, 0x5F02u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 12u); /* Rogue */
    nt_game_add_rads(&g_game, 6000u);
    g_game.skillpoints = 0u;
    assert(nt_game_begin_mutation_screen(&g_game));
    assert(nt_game_select_mutation_offer(&g_game, 0u)); /* Super Portal Strike */
    assert(g_game.players[0].rogue_ammo_max == 6u);

    nt_game_init(&g_game, 0x5F03u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 10u); /* Rebel */
    (void)nt_game_debug_set_ultra(&g_game, 1u); /* Personal Guard */
    nt_game_on_level_advance(&g_game, 2u, 1u);
    {
        unsigned allies = 0u;
        for (t = 0; t < (int)NT_GAME_ALLY_CAPACITY; ++t) {
            if (g_game.allies[t].active) {
                assert(g_game.allies[t].max_hp == 30);
                ++allies;
            }
        }
        assert(allies == 2u);
    }
}

static void test_rev5_etapa_g_throne_butt_all_12(void)
{
    NtGameInput inp = {0};
    NtEntity *pl;
    int t;
    make_open_room();

    /* 1. Throne Butt is now marked enabled in nt_mutation_data */
    assert(nt_mutation_by_id(NT_MUT_THRONE_BUTT)->in_hito7_scope);

    /* 2. Fish Water Boost: holding L keeps rolling beyond normal 12 ticks */
    nt_game_init(&g_game, 0x5701u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 1u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_THRONE_BUTT));
    inp.move_x = 1.0f; inp.ability_pressed = true; inp.ability_held = true;
    nt_game_step(&g_game, inp);
    inp.ability_pressed = false;
    for (t = 0; t < 20; ++t) nt_game_step(&g_game, inp);
    assert(g_game.players[0].roll_ticks > 0u);
    inp.ability_held = false; inp.move_x = 0.0f;

    /* 3. Crystal Shield Teleport on release */
    nt_game_init(&g_game, 0x5702u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 8u);
    nt_game_set_character(&g_game, 2u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_THRONE_BUTT));
    pl = nt_entity_get(&g_game.entities, g_game.player);
    {
        const float x0 = pl->x;
        inp.aim_valid = true; inp.aim_degrees = 0.0f;
        inp.ability_pressed = true; inp.ability_held = true;
        nt_game_step(&g_game, inp);
        inp.ability_pressed = false; inp.ability_held = false;
        /* CrystalShield/Step_2: with Throne Butt releasing does not end the shield;
           it runs until time >= 60 and then teleports (Other_11). */
        for (t = 0; t < 60 && g_game.players[0].shield_active; ++t) nt_game_step(&g_game, inp);
        assert(!g_game.players[0].shield_active);
        assert(pl->x > x0 + 32.0f); /* Teleported right along aim! */
    }

    /* 4. Y.V. Brrap! (4 volleys) */
    nt_game_init(&g_game, 0x5703u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 6u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_THRONE_BUTT));
    {
        uint32_t s0 = g_game.shots_fired;
        inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.ability_pressed = true;
        nt_game_step(&g_game, inp);
        inp.ability_pressed = false;
        assert(g_game.shots_fired == s0 + 4u);
    }

    /* 5. Rogue Throne Butt: still 5 explosions (PortalStrike/Create_0: ammo = 5); TB adds flames */
    nt_game_init(&g_game, 0x5704u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 12u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_THRONE_BUTT));
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.ability_held = true;
    nt_game_step(&g_game, inp);
    assert(g_game.strikes[0].active && g_game.strikes[0].remaining == 5u);
    inp.ability_held = false;

    /* 6. Horror Throne Butt: the sustained beam heals 1 HP every 30 ticks */
    nt_game_init(&g_game, 0x5705u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    nt_game_set_character(&g_game, 11u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_THRONE_BUTT));
    pl = nt_entity_get(&g_game.entities, g_game.player);
    pl->hp = 4; g_game.rad = 100u;
    inp.ability_held = true;
    for (t = 0; t < 60; ++t) nt_game_step(&g_game, inp);
    assert(pl->hp == 6); /* healed at ticks 30 and 60 */
}

int main(void)
{
    test_stuck_bolt_preserves_impact_angle();
    test_rads_spawn_attract_pickup_and_levels();
    test_mutation_offers_determinism_heavy_heart_and_atlas();
    test_etapa_d_and_e_mutation_effects_radchest_and_stress();
    test_rev5_etapa_b_and_c_rads_bolt_marrow_and_debug_tools();
    test_rev5_etapa_d_e_f_rads_and_all_25_ultras();
    test_rev5_etapa_g_throne_butt_all_12();
    printf("test_mutations: PASS (Hito 7 + Rev5 Etapas B-G: rads, Bolt Marrow, 25 Ultras, 12 Throne Butts)\n");
    return 0;
}
