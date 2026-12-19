#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "nt_levelgen.h"
#include "nt_world_tiles.h"
#include "nt_world_props.h"
#include "nt_area_atlases.h"
#include "nt_gameplay.h"

static uint8_t s_tiles[64 * 128];
static uint8_t s_cand[64 * 128];
static NtLevelGenMaker s_makers[64];
static uint8_t s_floor_meta[64 * 128];
static uint8_t s_sub_kind[128 * 256];
static uint8_t s_sub_meta[128 * 256];
static NtWorldProps s_wp;
static NtGame s_game;

static void test_gallery_lists_all_props_and_atlases(void) {
    size_t i;
    assert(nt_prop_def_count >= 35u);
    for (i = 0; i < nt_prop_def_count; ++i) {
        const NtPropDef *pd = &nt_prop_defs[i];
        const NtPropAtlasSprite *pspr = nt_area_prop_sprite_find(pd->primary_area_id, pd->name);
        assert(pd->name != NULL && pd->name[0] != '\0');
        assert(nt_prop_def_find(pd->name) == pd);
        assert(pspr != NULL);
        assert(pspr->idle_count > 0u);
        assert(pspr->hurt_count > 0u);
        assert(pspr->dead_count > 0u);
    }
}

static void test_spawn_rules_destructible_and_debris(void) {
    const int16_t areas[6] = {0, 1, 3, 5, 102, 105};
    int a;
    for (a = 0; a < 6; ++a) {
        NtLevelGenConfig cfg;
        NtLevelGenResult res;
        NtWorldTiles wt;
        size_t i, prop_count = 0u;
        memset(&cfg, 0, sizeof(cfg));
        cfg.width = 64;
        cfg.height = 128;
        cfg.area_id = areas[a];
        cfg.subarea = 1;
        cfg.loops = 0;
        cfg.seed = 0x5555u + (uint32_t)a * 111u;
        assert(nt_levelgen_generate(&cfg, s_tiles, sizeof(s_tiles),
            s_cand, sizeof(s_cand), s_makers, 64, &res));
        assert(nt_world_tiles_build(&wt, s_tiles, cfg.width, cfg.height,
            cfg.area_id, cfg.subarea, cfg.seed,
            s_floor_meta, sizeof(s_floor_meta),
            s_sub_kind, sizeof(s_sub_kind),
            s_sub_meta, sizeof(s_sub_meta)));
        nt_world_props_populate(&s_wp, &wt, s_tiles, cfg.width, cfg.height,
            (float)res.start_x * 32.0f + 16.0f,
            (float)res.start_y * 32.0f + 16.0f,
            cfg.area_id, cfg.subarea, 3u, cfg.seed);

        for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
            if (s_wp.prop_used[i]) ++prop_count;
        }
        assert(prop_count > 0u);
        /* Scrapyards 3-1 must spawn CarVenus */
        if (areas[a] == 3) {
            bool found_venus = false;
            for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
                if (s_wp.prop_used[i] && strcmp(s_wp.prop_storage[i].def->name, "CarVenus") == 0)
                    found_venus = true;
            }
            assert(found_venus);
        }
        /* Desert (1) and Campfire (0) must populate floor Detail decals */
        if (areas[a] == 0 || areas[a] == 1) {
            assert(s_wp.detail_count > 0u);
        }

        /* Damage and destroy the first destructible prop, verify dead + NtRing debris */
        for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
            NtWorldProp *p = &s_wp.prop_storage[i];
            NtPropHitResult hr;
            if (!s_wp.prop_used[i] || !p->def->destructible) continue;
            hr = nt_world_props_damage_circle(&s_wp, p->x, p->y, 6.0f, p->hp + 10, 77u);
            assert(hr.hit && hr.destroyed);
            assert(p->dead);
            assert(s_wp.debris_ring.count > 0u);
            break;
        }
        nt_world_props_step(&s_wp);
    }
}

static void test_3ds_population_ceiling_and_spacing(void) {
    const int16_t areas[4] = {1, 4, 6, 105};
    int a;
    for (a = 0; a < 4; ++a) {
        NtLevelGenConfig cfg;
        NtLevelGenResult res;
        memset(&cfg, 0, sizeof(cfg));
        cfg.width = 64;
        cfg.height = 128;
        cfg.area_id = areas[a];
        cfg.subarea = 1;
        cfg.loops = 0;
        cfg.seed = 0x7777u + (uint32_t)a * 313u;
        assert(nt_levelgen_generate(&cfg, s_tiles, sizeof(s_tiles),
            s_cand, sizeof(s_cand), s_makers, 64, &res));
        nt_game_init(&s_game, cfg.seed);
        nt_game_set_level(&s_game, s_tiles, cfg.width, cfg.height, res.start_x, res.start_y);
        assert(nt_game_spawn_area_population(&s_game, s_cand, sizeof(s_cand),
            cfg.width, cfg.area_id, 1u, 3u, 0u, cfg.seed));
        /* Must stay comfortably under NT_GAME_ENEMY_CAPACITY with 0 queued pop-up */
        assert(nt_game_queued_enemies(&s_game) == 0u);
        assert(nt_game_logical_enemies(&s_game) <= 28u);
        assert(nt_game_logical_enemies(&s_game) >= 3u);
    }
}

static void test_scorch_debris_and_projectile_release(void) {
    NtGameInput inp;
    size_t i;
    nt_world_props_init(&s_wp);
    s_wp.bones_count = 1u;
    s_wp.bones[0].x = 100.0f;
    s_wp.bones[0].y = 100.0f;
    /* Non-explosive wall destruction (Hammerhead/PortalClear) leaves Debris but NO Scorch! */
    nt_world_props_on_terrain_destroyed(&s_wp, 100.0f, 100.0f, 24.0f, 41u, false);
    assert(s_wp.scorch_ring.count == 0u);
    assert(s_wp.debris_ring.count >= 4u);
    assert(s_wp.bones_count == 0u);
    /* Real Explosion leaves Scorch (Explosion/Create_0.gml:35-37) */
    nt_world_props_on_terrain_destroyed(&s_wp, 100.0f, 100.0f, 24.0f, 42u, true);
    assert(s_wp.scorch_ring.count == 1u);

    /* Fire a shot and verify nt_game_destroy_projectile releases it cleanly (no frozen bullet) */
    memset(s_tiles, NT_TILE_FLOOR, sizeof(s_tiles));
    nt_game_init(&s_game, 1234u);
    nt_game_set_level(&s_game, s_tiles, 16, 16, 8, 8);
    memset(&inp, 0, sizeof(inp));
    inp.fire_pressed = true;
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f;
    nt_game_step(&s_game, inp);
    assert(nt_game_live_projectiles(&s_game) >= 1u);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (s_game.projectile_used[i]) nt_game_destroy_projectile(&s_game, i);
    }
    assert(nt_game_live_projectiles(&s_game) == 0u);
}

int main(void) {
    test_gallery_lists_all_props_and_atlases();
    test_spawn_rules_destructible_and_debris();
    test_3ds_population_ceiling_and_spacing();
    test_scorch_debris_and_projectile_release();
    printf("test_world_props: all checks passed\n");
    return 0;
}
