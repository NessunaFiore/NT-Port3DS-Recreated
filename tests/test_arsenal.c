#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "nt_area_atlases.h"
#include "nt_gameplay.h"
#include "nt_levelgen.h"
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

static void equip_slice_by_id(NtGame *game, uint16_t id)
{
    size_t i;
    for (i = 0; i < nt_slice_weapon_count; ++i) {
        if (nt_slice_weapons[i].id == id) {
            game->weapon_index = i;
            game->reload_frames = 0u;
            game->ammo[nt_slice_weapons[i].ammo_type] = 55u;
            return;
        }
    }
    assert(0 && "weapon id not in slice");
}

static void test_arsenal_table_and_weapon_room(void)
{
    size_t i, total_by_class = 0u;
    uint8_t cls;
    assert(nt_arsenal_weapon_count == 123u); /* 121 + Rusty Revolver and Frog Pistol (ProtoChest) */
    assert(nt_slice_weapon_count == 7u);
    assert(NT_GAME_PROJECTILE_CAPACITY >= 256u);
    assert(NT_GAME_DECOR_CAPACITY >= 96u);
    assert(NT_GAME_PICKUP_CAPACITY >= 40u);

    for (i = 0; i < nt_arsenal_weapon_count; ++i) {
        const NtWeaponData *w = &nt_arsenal_weapons[i];
        assert(w->id > 0u && w->name && w->name[0] != '\0');
        assert(w->sprite_symbol && w->projectile_symbol && w->projectile_sprite);
        assert(w->proj_sprite_id > 0u && w->proj_sprite_id <= NT_PROJ_SPRITE_COUNT);
        assert(nt_proj_atlas_find_id(w->proj_sprite_id) != NULL);
        assert(w->weapon_source && w->fire_source && w->projectile_source);
        assert(nt_arsenal_weapon_by_id(w->id) == w);
        assert(nt_weapon_atlas_find_id(w->id) != NULL);
    }
    /* All 7 weapon-bound FX sprites packed in nt3ds_weapons.t3x */
    assert(nt_weapon_fx_atlas.bolt_trail_count > 0u);
    assert(nt_weapon_fx_atlas.plasma_trail_count > 0u);
    assert(nt_weapon_fx_atlas.laser_sight_player_count > 0u);
    assert(nt_weapon_fx_atlas.melee_hit_wall_count > 0u);
    assert(nt_weapon_fx_atlas.deflect_count > 0u);
    assert(nt_weapon_fx_atlas.smoke_count > 0u);
    assert(nt_weapon_fx_atlas.dust_count > 0u);
    assert(nt_weapon_fx_atlas.small_explosion_count > 0u);
    assert(nt_weapon_fx_atlas.green_explosion_count > 0u);
    assert(nt_weapon_fx_atlas.meat_explosion_count > 0u);
    assert(nt_weapon_fx_atlas.blood_streak_count > 0u);
    assert(nt_weapon_fx_atlas.laser_start_count > 0u);
    assert(nt_weapon_fx_atlas.laser_end_count > 0u);
    assert(nt_weapon_fx_atlas.lightning_spawn_count > 0u);
    assert(nt_weapon_fx_atlas.lightning_hit_count > 0u);

    nt_game_init(&g_game, 0x6001u);
    for (cls = 0u; cls < NT_WEAPON_ROOM_COUNT; ++cls) {
        const size_t expected = nt_arsenal_count_by_room(cls);
        size_t found = 0u, pi;
        char ind_es[80], ind_en[80];
        assert(expected > 0u && expected <= NT_GAME_PICKUP_CAPACITY);
        total_by_class += expected;
        assert(nt_game_debug_weapon_room_start(&g_game, cls, 0x6001u + cls));
        assert(g_game.debug_map_active == 2u);
        assert(g_game.debug_weapon_class == cls);
        /* Solid interior test walls exist inside Weapon Room */
        assert(g_game.debug_tiles[5u * NT_GAME_DEBUG_CELL_W + 10u] == NT_TILE_WALL);
        assert(g_game.debug_tiles[3u * NT_GAME_DEBUG_CELL_W + 12u] == NT_TILE_WALL);
        for (pi = 0; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
            if (g_game.pickup_used[pi] && g_game.pickup_storage[pi].type == NT_PICKUP_WEAPON)
                ++found;
        }
        assert(found == expected);
        assert(nt_game_format_weapon_debug_indicator(&g_game, false, ind_es, sizeof(ind_es)) > 0u);
        assert(nt_game_format_weapon_debug_indicator(&g_game, true, ind_en, sizeof(ind_en)) > 0u);
        assert(strlen(ind_es) < 52u && strlen(ind_en) < 52u);
    }
    assert(total_by_class == nt_arsenal_weapon_count);
}

static void test_etapa_c_crossbow_zero_spread_and_trail(void)
{
    NtGameInput inp = {0};
    size_t i;
    bool found_bolt = false, found_trail = false;
    make_open_room();
    nt_game_init(&g_game, 0xC105u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    equip_slice_by_id(&g_game, 6u); /* Crossbow */
    assert(nt_weapon_by_id(6u)->spread_degrees == 0.0f);
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f;
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    nt_game_step(&g_game, inp);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (g_game.projectile_used[i] && g_game.projectile_storage[i].bolt) {
            assert(fabsf(g_game.projectile_storage[i].vy) < 0.001f);
            assert(g_game.projectile_storage[i].vx > 23.9f);
            found_bolt = true;
        }
    }
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        if (g_game.decor_storage[i].life_frames && g_game.decor_storage[i].bullet_hit == 17u)
            found_trail = true;
    }
    assert(found_bolt && found_trail);
}

static void test_etapa_c_plasma_accel_knockback_and_multitick(void)
{
    NtGameInput inp = {0};
    size_t i;
    int t;
    float spd_before = 0.0f, spd_after = 0.0f;
    const NtEntity *pl;
    make_open_room();
    nt_game_init(&g_game, 0x91A5u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 8u);
    equip_slice_by_id(&g_game, 34u); /* Plasma Gun */
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f;
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    pl = nt_game_player(&g_game);
    /* Player pushed backward (vx < 0 when firing at 0 deg) */
    assert(pl && pl->vx < -1.0f);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (g_game.projectile_used[i] && g_game.projectile_storage[i].plasma) {
            spd_before = hypotf(g_game.projectile_storage[i].vx, g_game.projectile_storage[i].vy);
        }
    }
    assert(fabsf(spd_before - 2.0f) < 0.1f);
    inp.fire_pressed = false;
    for (t = 0; t < 5; ++t) nt_game_step(&g_game, inp);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (g_game.projectile_used[i] && g_game.projectile_storage[i].plasma) {
            spd_after = hypotf(g_game.projectile_storage[i].vx, g_game.projectile_storage[i].vy);
        }
    }
    /* PlasmaBall/Other_7.gml:3: speed jumps from 2 to 7 after 4 ticks! */
    assert(fabsf(spd_after - 7.0f) < 0.1f);
}

static void test_etapa_c_shotgun_pointblank_bonus_and_shovel_lunge(void)
{
    NtGameInput inp = {0};
    const NtEntity *pl;
    make_open_room();
    /* 1. Shovel forward lunge (-6 player_knockback) */
    nt_game_init(&g_game, 0x5407u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    equip_slice_by_id(&g_game, 13u); /* Shovel */
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f;
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    pl = nt_game_player(&g_game);
    assert(pl && pl->vx > 3.0f); /* Lunges forward! */

    /* 2. Revolver lateral shell ejection (aim=0 deg -> shell goes ~+100 deg, vy < 0, NOT straight +x) */
    nt_game_init(&g_game, 0x1234u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    equip_slice_by_id(&g_game, 1u); /* Revolver */
    inp.aim_degrees = 0.0f;
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    {
        size_t i;
        bool found_lateral_shell = false;
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
            const NtGameShell *sh = &g_game.decor_storage[i];
            if (sh->life_frames && sh->bullet_hit == 0u) {
                /* Lateral ~100 deg means |vy| > |vx|! */
                if (fabsf(sh->vy) > fabsf(sh->vx)) found_lateral_shell = true;
            }
        }
        assert(found_lateral_shell);
    }

    /* 3. Shotgun point-blank +1 bonus damage (Bullet2/Create_0.gml:12-13, scr_hit.gml:123) */
    nt_game_init(&g_game, 0x5407u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    equip_slice_by_id(&g_game, 5u); /* Shotgun */
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_enemy(&g_game, "Guardian", pl->x + 12.0f, pl->y, 11u));
    inp.fire_pressed = false;
    nt_game_step(&g_game, inp); /* Spawn Guardian */
    {
        int16_t hp_before = 0, hp_after = 0;
        const NtEntity *ge = nt_entity_get_const(&g_game.entities, g_game.enemy_storage[0].entity);
        assert(ge != NULL);
        hp_before = ge->hp;
        inp.aim_degrees = 0.0f;
        inp.fire_pressed = true;
        nt_game_step(&g_game, inp);
        inp.fire_pressed = false;
        nt_game_step(&g_game, inp);
        hp_after = ge->hp;
        /* With 7 pellets at point-blank (3 dmg each = 21 max), damage must exceed old cap of 14! */
        assert(hp_before - hp_after > 14);
    }
}

static const NtWeaponData *equip_arsenal_by_symbol(NtGame *game, const char *symbol)
{
    size_t i;
    for (i = 0; i < nt_arsenal_weapon_count; ++i) {
        if (strcmp(nt_arsenal_weapons[i].symbol, symbol) == 0) {
            game->weapon_index = i;
            game->reload_frames = 0u;
            game->ammo[nt_arsenal_weapons[i].ammo_type] = 255u;
            return &nt_arsenal_weapons[i];
        }
    }
    assert(0 && "weapon symbol not in arsenal");
    return NULL;
}

static void test_etapa_d_direct_bullets_shells_and_hq_variation(void)
{
    NtGameInput inp = {0};
    int t;
    const NtWeaponData *w;
    make_open_room();

    /* 1. Triple Machinegun: 3 Bullet1 pellets per shot */
    nt_game_init(&g_game, 0xD001u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    w = equip_arsenal_by_symbol(&g_game, "wep_triple_machinegun");
    assert(strcmp(w->projectile_symbol, "Bullet1") == 0);
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    assert(nt_game_live_projectiles(&g_game) == 3u);

    /* 2. Assault Rifle (id=17): 3-round Bullet1 burst; Hyper Rifle (id=26): 6-round Bullet1 burst */
    nt_game_init(&g_game, 0xD002u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    w = equip_arsenal_by_symbol(&g_game, "wep_assault_rifle");
    assert(w->id == 17u && strcmp(w->projectile_symbol, "Bullet1") == 0 && w->burst_count == 3u);
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    assert(g_game.shots_fired == 1u);
    inp.fire_pressed = false;
    for (t = 0; t < 10; ++t) nt_game_step(&g_game, inp);
    assert(g_game.shots_fired == 3u);

    nt_game_init(&g_game, 0xD026u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    w = equip_arsenal_by_symbol(&g_game, "wep_hyper_rifle");
    assert(w->id == 26u && strcmp(w->projectile_symbol, "Bullet1") == 0 && w->burst_count == 6u);
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    for (t = 0; t < 16; ++t) nt_game_step(&g_game, inp);
    assert(g_game.shots_fired == 6u);

    /* 2b. Regression: Quadruple MG, Smart Gun, Pop Gun, Pop Rifle exact GML projectiles */
    w = equip_arsenal_by_symbol(&g_game, "wep_quadruple_machinegun");
    assert(w->id == 49u && strcmp(w->projectile_symbol, "Bullet1") == 0 && w->pellets == 4u);
    w = equip_arsenal_by_symbol(&g_game, "wep_smart_gun");
    assert(w->id == 65u && strcmp(w->projectile_symbol, "Bullet1") == 0);
    w = equip_arsenal_by_symbol(&g_game, "wep_pop_gun");
    assert(w->id == 69u && strcmp(w->projectile_symbol, "Bullet2") == 0);
    w = equip_arsenal_by_symbol(&g_game, "wep_pop_rifle");
    assert(w->id == 71u && strcmp(w->projectile_symbol, "Bullet2") == 0 && w->burst_count == 3u);

    /* 3. Double Shotgun (id=8): 14 Bullet2 pellets */
    nt_game_init(&g_game, 0xD003u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    w = equip_arsenal_by_symbol(&g_game, "wep_double_shotgun");
    assert(w->id == 8u && strcmp(w->projectile_symbol, "Bullet2") == 0);
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    assert(nt_game_live_projectiles(&g_game) == 14u);

    /* 4. Flak Cannon (id=38): FlakBullet splits into 12 Bullet2 upon wall/stop */
    nt_game_init(&g_game, 0xD004u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    w = equip_arsenal_by_symbol(&g_game, "wep_flak_cannon");
    assert(w->id == 38u && strcmp(w->projectile_symbol, "FlakBullet") == 0);
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    assert(nt_game_live_projectiles(&g_game) == 1u);
    inp.fire_pressed = false;
    {
        size_t peak = 1u;
        for (t = 0; t < 40; ++t) {
            nt_game_step(&g_game, inp);
            if (nt_game_live_projectiles(&g_game) > peak) peak = nt_game_live_projectiles(&g_game);
        }
        assert(peak >= 12u);
    }

    /* 5. HQ 1-3 (106-1) varies across different seeds (user-requested adaptation) */
    {
        static uint8_t t1[64u * 64u], t2[64u * 64u], f1[64u * 64u], f2[64u * 64u];
        static NtLevelGenMaker m1[64u], m2[64u];
        NtLevelGenConfig c1 = {64u, 64u, 106, 1u, 0u, 0x111111u, 0u};
        NtLevelGenConfig c2 = {64u, 64u, 106, 1u, 0u, 0x999999u, 0u};
        NtLevelGenResult r1, r2;
        assert(nt_levelgen_generate(&c1, t1, sizeof(t1), f1, sizeof(f1), m1, 64u, &r1));
        assert(nt_levelgen_generate(&c2, t2, sizeof(t2), f2, sizeof(f2), m2, 64u, &r2));
        assert(memcmp(t1, t2, sizeof(t1)) != 0);
    }
}

static void test_etapa_efg_golden_nuke_and_etapa_h(void)
{
    NtGameInput inp = {0};
    size_t i;
    int t;
    const NtEntity *pl;
    const NtWeaponData *w;
    make_open_room();

    /* 0. All 117 in-scope weapons (101 base + 16 Golden) are implemented */
    for (i = 0; i < nt_arsenal_weapon_count; ++i)
        assert(nt_arsenal_weapons[i].implemented);

    /* 1. Touch weapon card helper: NULL far away, exact weapon when standing over it, equips on pickup */
    nt_game_init(&g_game, 0xE000u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    pl = nt_game_player(&g_game);
    assert(nt_game_nearest_weapon_pickup(&g_game) == NULL);
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_WEAPON, pl->x + 60.0f, pl->y, 18.0f, 14u, 0));
    assert(nt_game_nearest_weapon_pickup(&g_game) == NULL);
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_WEAPON, pl->x + 4.0f, pl->y, 18.0f, 19u, 0));
    assert(nt_game_nearest_weapon_pickup(&g_game) != NULL &&
           nt_game_nearest_weapon_pickup(&g_game)->id == 19u);
    assert(nt_game_pickup_nearest(&g_game));
    assert(nt_game_current_weapon(&g_game)->id == 19u);

    /* 2. Etapa E: Super Crossbow (5 bolts) & Bazooka (Rocket accelerates 2 -> >=6) */
    nt_game_init(&g_game, 0xE001u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    w = equip_arsenal_by_symbol(&g_game, "wep_super_crossbow");
    assert(w->id == 12u);
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    assert(nt_game_live_projectiles(&g_game) == 5u);

    nt_game_init(&g_game, 0xE002u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 3u, 8u);
    equip_arsenal_by_symbol(&g_game, "wep_bazooka");
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    for (t = 0; t < 5; ++t) nt_game_step(&g_game, inp);
    {
        bool accel_ok = false;
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (g_game.projectile_used[i] && g_game.projectile_storage[i].special_kind == 1u &&
                hypotf(g_game.projectile_storage[i].vx, g_game.projectile_storage[i].vy) >= 6.0f)
                accel_ok = true;
        assert(accel_ok);
    }

    /* 2b. Guided Nuke & Golden Nuke steering (Nuke/Step_0.gml:11-17) */
    nt_game_init(&g_game, 0xE047u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 10u);
    w = equip_arsenal_by_symbol(&g_game, "wep_golden_nuke_launcher");
    assert(w->id == 122u && w->is_golden && strcmp(w->projectile_sprite, "sprGoldNuke") == 0);
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    inp.aim_degrees = 90.0f; /* Steer straight UP via live aim (Touch / C-Stick / CPP) */
    for (t = 0; t < 10; ++t) nt_game_step(&g_game, inp);
    {
        bool steered_up = false;
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (g_game.projectile_used[i] && g_game.projectile_storage[i].special_kind == 16u &&
                g_game.projectile_storage[i].vy < -2.0f)
                steered_up = true;
        assert(steered_up);
    }

    /* 3. Etapa F: Laser Pistol instant hitscan damages enemy + emits beam FX */
    nt_game_init(&g_game, 0xF001u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 4u, 8u);
    equip_arsenal_by_symbol(&g_game, "wep_laser_pistol");
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_enemy(&g_game, "Guardian", pl->x + 80.0f, pl->y, 21u));
    inp.fire_pressed = false;
    nt_game_step(&g_game, inp);
    {
        const NtEntity *ge = nt_entity_get_const(&g_game.entities, g_game.enemy_storage[0].entity);
        int16_t hp0 = ge->hp;
        inp.aim_degrees = 0.0f; inp.fire_pressed = true;
        nt_game_step(&g_game, inp);
        assert(ge->hp < hp0);
    }

    /* 4. Etapa F: Flamethrower runs 12-tick FlameBurst and expires cleanly after burst + lifetime (12+26=38 ticks) */
    nt_game_init(&g_game, 0xF002u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    equip_arsenal_by_symbol(&g_game, "wep_flamethrower");
    inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    assert(nt_game_live_projectiles(&g_game) >= 2u);
    inp.fire_pressed = false;
    for (t = 0; t < 50; ++t) nt_game_step(&g_game, inp);
    assert(nt_game_live_projectiles(&g_game) == 0u);

    /* 4b. Regression: Jackhammer (12-tick burst), Super Plasma Cannon (1 PlasmaHuge -> 4 PlasmaBig), Weapon Room solid wall */
    w = equip_arsenal_by_symbol(&g_game, "wep_jackhammer");
    assert(w->fire_pattern == NT_WEP_PAT_BURST && w->burst_count == 12u);
    w = equip_arsenal_by_symbol(&g_game, "wep_super_plasma_cannon");
    assert(w->pellets == 1u && strcmp(w->projectile_symbol, "PlasmaHuge") == 0);
    assert(nt_game_debug_weapon_room_start(&g_game, 4u, 0x6099u)); /* Room 5/5 Golden + GoldChest + solid walls */
    equip_arsenal_by_symbol(&g_game, "wep_revolver");
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    for (t = 0; t < 40; ++t) nt_game_step(&g_game, inp);
    assert(g_game.projectiles_destroyed_wall >= 1u); /* Solid Weapon Room walls block player bullets! */

    /* 5. Etapa G: Screwdriver (Shank) destroys incoming enemy bullet instead of deflecting */
    nt_game_init(&g_game, 0x6027u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    equip_arsenal_by_symbol(&g_game, "wep_screwdriver");
    pl = nt_game_player(&g_game);
    {
        void *slot = NULL;
        NtHandle bh = nt_pool_alloc(&g_game.projectile_pool, &slot);
        NtGameProjectile *eb = (NtGameProjectile *)slot;
        assert(bh.index != UINT16_MAX && eb);
        memset(eb, 0, sizeof(*eb));
        eb->x = pl->x + 16.0f; eb->y = pl->y; eb->vx = -1.0f; eb->hostile = 3u;
        inp.aim_degrees = 0.0f; inp.fire_pressed = true;
        nt_game_step(&g_game, inp);
        inp.fire_pressed = false;
        nt_game_step(&g_game, inp);
        assert(!g_game.projectile_used[bh.index]); /* Destroyed by Shank, NOT deflected! */
    }

    /* 6. Etapa H: scrDecideWep spawn tables (tier filter, Mansion Golden, Debug cycle, Stress) */
    nt_game_init(&g_game, 0x8001u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    g_game.current_area_id = 1;
    g_game.level_hard = 0u;
    for (t = 0; t < 25; ++t) {
        uint16_t wid = nt_game_decide_weapon(&g_game, 0, false);
        const NtWeaponData *dw = nt_arsenal_weapon_by_id(wid);
        assert(dw != NULL && !dw->is_golden && dw->drop_area == 0);
    }
    /* scrDecideWep.gml: golden weapons drop by their own tier, in any area (the old
       version of this test expected an area whitelist the original does not have). */
    g_game.current_area_id = 103;
    g_game.level_hard = 6u;
    for (t = 0; t < 120; ++t)
        assert(!nt_arsenal_weapon_by_id(nt_game_decide_weapon(&g_game, 0, false))->is_golden);
    g_game.current_area_id = 1;
    for (t = 0; t < 400; ++t) {
        g_game.level_hard = 30u; /* a looped run */
        { const uint16_t id = nt_game_decide_weapon(&g_game, 0, false);
          assert(id != 122u && id != 123u); } /* golden nuke/disc: Hard Mode only */
    }
    {
        bool saw_golden = false;
        for (t = 0; t < 600; ++t) {
            const NtWeaponData *dw = nt_arsenal_weapon_by_id(nt_game_decide_weapon(&g_game, 0, false));
            if (dw && dw->is_golden) { saw_golden = true; break; }
        }
        assert(saw_golden);
    }
    /* Debug Run weapon cycling across all 117 weapons */
    g_game.weapon_index = 0u;
    nt_game_cycle_arsenal_weapon(&g_game, 1);
    assert(g_game.weapon_index == 1u);
    nt_game_cycle_arsenal_weapon(&g_game, -2);
    assert(g_game.weapon_index == nt_arsenal_weapon_count - 1u);

    /* Etapa H Stress Test: rapid fire (Minigun + Super Plasma Cannon) with max enemies active */
    {
        size_t peak_proj = 0u;
        nt_game_init(&g_game, 0x8099u);
        nt_game_set_level(&g_game, g_tiles, 16u, 16u, 3u, 8u);
        g_game.debug_run_godmode = 1u;
        (void)nt_game_spawn_stress_area(&g_game, 1, 64u, 0x8099u);
        equip_arsenal_by_symbol(&g_game, "wep_super_plasma_cannon");
        inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_held = true;
        for (t = 0; t < 90; ++t) {
            inp.fire_pressed = (t % 10 == 0);
            if (t == 45) equip_arsenal_by_symbol(&g_game, "wep_minigun");
            nt_game_step(&g_game, inp);
            if (nt_game_live_projectiles(&g_game) > peak_proj)
                peak_proj = nt_game_live_projectiles(&g_game);
        }
        assert(peak_proj > 0u && peak_proj <= NT_GAME_PROJECTILE_CAPACITY);
        printf("  [Etapa H stress] peak_proj=%lu / %u, live_enemies=%lu\n",
            (unsigned long)peak_proj, (unsigned)NT_GAME_PROJECTILE_CAPACITY,
            (unsigned long)nt_game_live_enemies(&g_game));
    }
}

static size_t g_test_enemies_drawn;
static void count_enemy_draws(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    (void)user; (void)name; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    if (kind == NT_GAME_DRAW_ENEMY) ++g_test_enemies_drawn;
}

static void test_rev4_etapa_b_and_c(void)
{
    NtGameInput inp = {0};
    const NtEntity *pl;
    char ind_es[80], ind_en[80];
    size_t pi;
    /* 1. 2 newly added weapons + 7 critical projectile counts match GML scrFire.gml 1:1 */
    assert(nt_arsenal_weapon_by_id(126u) != NULL); /* wep_eggplant */
    assert(nt_arsenal_weapon_by_id(128u) != NULL); /* wep_electric_guitar */
    assert(nt_arsenal_weapon_by_id(59u)->pellets == 8u);   /* wep_lightning_shotgun */
    assert(nt_arsenal_weapon_by_id(62u)->pellets == 4u);   /* wep_splinter_pistol */
    assert(nt_arsenal_weapon_by_id(76u)->pellets == 14u);  /* wep_double_flame_shotgun */
    assert(nt_arsenal_weapon_by_id(93u)->pellets == 9u);   /* wep_ultra_shotgun */
    assert(nt_arsenal_weapon_by_id(113u)->pellets == 6u);  /* wep_seeker_shotgun */
    assert(nt_arsenal_weapon_by_id(114u)->pellets == 17u); /* wep_eraser */
    assert(nt_arsenal_weapon_by_id(127u)->pellets == 3u);  /* wep_golden_frog_pistol */

    /* 2. 5 Desert rooms + live weapon debug indicator ES/EN <= 48 chars */
    nt_game_init(&g_game, 0x4006u);
    assert(nt_game_debug_weapon_room_start(&g_game, 4u, 0x4006u));
    assert(g_game.debug_map_active == 2u && g_game.debug_weapon_class == 4u);
    assert(nt_game_format_weapon_debug_indicator(&g_game, false, ind_es, sizeof(ind_es)) > 0u);
    assert(nt_game_format_weapon_debug_indicator(&g_game, true, ind_en, sizeof(ind_en)) > 0u);
    assert(strlen(ind_es) <= 48u && strlen(ind_en) <= 48u);

    /* 3. First-touch ammo on WepPickup without pressing equip (Player/Collision_WepPickup.gml:90-105) */
    make_open_room();
    nt_game_init(&g_game, 0x4007u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    pl = nt_game_player(&g_game);
    g_game.ammo[2] = 0u; /* Shells */
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_WEAPON, pl->x, pl->y, 18.0f, 5u, 0)); /* Shotgun */
    for (pi = 0; pi < NT_GAME_PICKUP_CAPACITY; ++pi)
        if (g_game.pickup_used[pi] && g_game.pickup_storage[pi].type == NT_PICKUP_WEAPON)
            g_game.pickup_storage[pi].has_ammo = 1u;
    nt_game_step(&g_game, inp); /* Walk-over ONLY (no pickup_pressed) */
    /* Hito 8 Etapa C: use nt_game_ammo_pickup_amount (Fish=10 -> 20, non-Fish=8 -> 16; scrAmmoInit.gml:105-128). */
    assert(g_game.ammo[2] == (uint16_t)(2u * nt_game_ammo_pickup_amount(&g_game, 2u)));
    assert(g_game.debug_last_ammo_gained == (uint16_t)(2u * nt_game_ammo_pickup_amount(&g_game, 2u)));
    /* Walking over again grants 0 (has_ammo cleared) */
    nt_game_step(&g_game, inp);
    assert(g_game.ammo[2] == (uint16_t)(2u * nt_game_ammo_pickup_amount(&g_game, 2u)));

    /* 4. Enemy draw culling: enemies at 300 px (NT_CULL_NEAR_UPDATE) are drawn (no edge pop-up!) */
    nt_game_init(&g_game, 0x4008u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 2u, 8u);
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 300.0f, pl->y, 0x88u));
    nt_game_step(&g_game, inp);
    g_test_enemies_drawn = 0u;
    nt_game_draw(&g_game, count_enemy_draws, NULL);
    assert(g_test_enemies_drawn == 1u);
}

static void test_rev4_etapa_d_and_e(void)
{
    NtGameInput inp = {0};
    NtEntity *pl;
    size_t i, slot;
    /* 1. Unified explosion table matches GML values */
    /* Radius is half the GML collision mask (mskExplosion 64x64 -> 32, mskPopoExplo 96x96 -> 48);
       an earlier version of this test used the 48 px sprite (24), which is not the hitbox. */
    assert(nt_explosion_data[NT_EXPLO_POPO].radius == 48.0f && nt_explosion_data[NT_EXPLO_GREEN].radius == 32.0f);
    assert(nt_explosion_data[NT_EXPLO_NORMAL].radius == 32.0f && nt_explosion_data[NT_EXPLO_NORMAL].damage == 5.0f && nt_explosion_data[NT_EXPLO_NORMAL].leaves_scorch == 1u);
    assert(nt_explosion_data[NT_EXPLO_SMALL].radius == 12.0f && nt_explosion_data[NT_EXPLO_SMALL].leaves_scorch == 0u);
    assert(nt_explosion_data[NT_EXPLO_GREEN].damage == 12.0f && nt_explosion_data[NT_EXPLO_GREEN].leaves_scorch == 1u);
    assert(nt_explosion_data[NT_EXPLO_POPO].damage == 8.0f && nt_explosion_data[NT_EXPLO_POPO].leaves_scorch == 0u && nt_explosion_data[NT_EXPLO_POPO].clears_enemy_proj == 1u);
    assert(nt_explosion_data[NT_EXPLO_MEAT].radius == 16.0f && nt_explosion_data[NT_EXPLO_MEAT].damage == 4.0f && nt_explosion_data[NT_EXPLO_MEAT].clears_enemy_proj == 1u);

    /* 2. Prop impact preserves full Destroy_0 split (PlasmaBig -> 10 PlasmaBall, Cluster -> 8, Flak -> 16, Nuke -> 8) */
    make_open_room();
    nt_game_init(&g_game, 0x40DEu);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    equip_arsenal_by_symbol(&g_game, "wep_cluster_launcher");
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    slot = NT_GAME_PROJECTILE_CAPACITY;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (g_game.projectile_used[i] && g_game.projectile_storage[i].special_kind == 2u) { slot = i; break; }
    assert(slot < NT_GAME_PROJECTILE_CAPACITY);
    assert(nt_game_trigger_projectile_impact(&g_game, slot));
    assert(g_game.debug_last_shot_children == 8u);

    /* 3. Blood Hammer missing costs 1 HP (BloodSlash/Other_7.gml:2) */
    nt_game_init(&g_game, 0x40B1u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    equip_arsenal_by_symbol(&g_game, "wep_blood_hammer");
    assert(pl->hp == 8);
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    for (i = 0; i < 12u; ++i) nt_game_step(&g_game, inp);
    assert(pl->hp == 7);

    /* 4. Slash destroys mature ToxicGas (age >= 10) and Flame (special_kind == 7) */
    nt_game_init(&g_game, 0x40F1u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    pl = nt_entity_get(&g_game.entities, g_game.player);
    {
        NtGameShell *tg = (NtGameShell *)nt_ring_push(&g_game.decor_ring);
        memset(tg, 0, sizeof(*tg));
        tg->x = pl->x + 12.0f; tg->y = pl->y;
        tg->bullet_hit = 10u; tg->life_frames = 90u; tg->age_frames = 15u;
    }
    equip_arsenal_by_symbol(&g_game, "wep_shovel");
    inp.aim_valid = true; inp.aim_degrees = 0.0f; inp.fire_pressed = true;
    nt_game_step(&g_game, inp);
    inp.fire_pressed = false;
    nt_game_step(&g_game, inp);
    {
        size_t live_gas = 0u;
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
            if (g_game.decor_storage[i].bullet_hit == 10u && g_game.decor_storage[i].life_frames > 0u) ++live_gas;
        assert(live_gas == 0u);
    }
}

/* Slugs rub to a stop and fade; in a one-tile gap they must neither hang nor enter the wall. */
static void test_slug_bounces_and_dies_in_tight_walls(void)
{
    static const float angles[] = {0.0f, 30.0f, 45.0f, 60.0f, 90.0f, 135.0f, 225.0f, 315.0f};
    size_t a, i;
    unsigned x, y;
    for (a = 0u; a < sizeof(angles) / sizeof(angles[0]); ++a) {
        NtGameInput inp = {0};
        int t;
        memset(g_tiles, NT_TILE_WALL, sizeof(g_tiles));
        for (x = 3u; x < 7u; ++x) g_tiles[5u * 16u + x] = NT_TILE_FLOOR;
        for (y = 4u; y < 7u; ++y) g_tiles[y * 16u + 5u] = NT_TILE_FLOOR;
        nt_game_init(&g_game, 0x51A6u + (unsigned)a);
        nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
        (void)equip_arsenal_by_symbol(&g_game, "wep_slugger");
        inp.aim_valid = true;
        inp.aim_degrees = angles[a];
        inp.fire_pressed = true;
        nt_game_step(&g_game, inp);
        inp.fire_pressed = false;
        assert(nt_game_live_projectiles(&g_game) > 0u);
        for (t = 0; t < 90; ++t) {
            nt_game_step(&g_game, inp);
            for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
                const NtGameProjectile *p = &g_game.projectile_storage[i];
                if (!g_game.projectile_used[i]) continue;
                assert(g_tiles[(unsigned)(p->y / NT_GAME_TILE_SIZE) * 16u +
                    (unsigned)(p->x / NT_GAME_TILE_SIZE)] != NT_TILE_WALL);
            }
        }
        assert(nt_game_live_projectiles(&g_game) == 0u);
    }
}

/* Dying to the blast your own grenade or rocket leaves behind: the game over screen reads
   the killer's name, which was left as an uninitialized pointer and crashed the console. */
static void test_own_blast_death_names_the_killer(void)
{
    NtGameInput inp;
    NtGameProjectile *blast;
    NtEntity *pl;
    void *slot = NULL;
    NtHandle h;
    int t;
    memset(&inp, 0, sizeof(inp));
    nt_game_init(&g_game, 0x6031u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 5u);
    pl = (NtEntity *)nt_game_player(&g_game);
    h = nt_pool_alloc(&g_game.projectile_pool, &slot);
    blast = (NtGameProjectile *)slot;
    assert(h.index != UINT16_MAX && blast);
    memset(blast, 0, sizeof(*blast));
    blast->x = pl->x; blast->y = pl->y; blast->area_effect = 1u;
    blast->damage = 5.0f; blast->lifetime_ticks = 20u;
    g_game.projectile_used[h.index] = 1u;
    g_game.projectile_generations[h.index] = h.generation;
    pl->hp = 1;
    for (t = 0; t < 40 && !g_game.death_source; ++t) nt_game_step(&g_game, inp);
    assert(g_game.death_source && strcmp(g_game.death_source, "Explosion") == 0);
}

int main(void)
{
    test_arsenal_table_and_weapon_room();
    test_etapa_c_crossbow_zero_spread_and_trail();
    test_etapa_c_plasma_accel_knockback_and_multitick();
    test_etapa_c_shotgun_pointblank_bonus_and_shovel_lunge();
    test_etapa_d_direct_bullets_shells_and_hq_variation();
    test_etapa_efg_golden_nuke_and_etapa_h();
    test_rev4_etapa_b_and_c();
    test_rev4_etapa_d_and_e();
    test_slug_bounces_and_dies_in_tight_walls();
    test_own_blast_death_names_the_killer();
    printf("test_arsenal: PASS (all 119 weapons, 5 Desert rooms, Rev 4 Etapas B-E)\n");
    return 0;
}
