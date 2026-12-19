#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "nt_area_atlases.h"
#include "nt_area_params.h"
#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_portal_data.h"
#include "nt_world_props.h"
#include "nt_world_tiles.h"

#define TEST_MAP_W 64u
#define TEST_MAP_H 64u
#define TEST_MAP_CELLS (TEST_MAP_W * TEST_MAP_H)
#define TEST_SUB_CELLS ((TEST_MAP_W * 2u) * (TEST_MAP_H * 2u))

static uint8_t g_tiles[TEST_MAP_CELLS];
static uint8_t g_flags[TEST_MAP_CELLS];
static uint8_t g_floor_meta[TEST_MAP_CELLS];
static uint8_t g_sub_kind[TEST_SUB_CELLS];
static uint8_t g_sub_meta[TEST_SUB_CELLS];
static NtLevelGenMaker g_makers[64u];
static NtWorldTiles g_wt;
static NtWorldProps g_wp;
static NtGame g_game;

static void test_portal_data_table(void)
{
    size_t i;
    const NtPortalDef *d;
    assert(nt_portal_def_count == NT_PORTAL_KIND_COUNT);
    assert(NT_PORTAL_KIND_COUNT == 7u);
    for (i = 0; i < nt_portal_def_count; ++i) {
        d = nt_portal_def_get((NtPortalKind)i);
        assert(d != NULL);
        assert(d->kind == (NtPortalKind)i);
        assert(nt_portal_def_find(d->name) == d);
        assert(d->source_ref != NULL && d->source_ref[0] != '\0');
    }
    /* Exact GML .yy frame counts verified in Revisión 3 Etapa A/C. */
    d = nt_portal_def_get(NT_PORTAL_CLEAR);
    assert(d->clear_half_extent == 32.0f && d->lifetime_ticks == 5u && !d->destroys_props && d->active_in_normal_run);
    d = nt_portal_def_get(NT_PORTAL_EXIT_NORMAL);
    assert(d->spawn_frames == 2u && d->idle_frames == 4u && d->disappear_frames == 9u && d->active_in_normal_run);
    d = nt_portal_def_get(NT_PORTAL_EXIT_IDPD);
    assert(d->spawn_frames == 2u && d->idle_frames == 5u && d->disappear_frames == 6u && d->active_in_normal_run);
    /* All 7 portal kinds are now active in Hito 11 Etapa B (ProtoPortal & VanSpawn activated). */
    d = nt_portal_def_get(NT_PORTAL_EXIT_PROTO);
    assert(d->spawn_frames == 2u && d->idle_frames == 4u && d->disappear_frames == 9u && d->active_in_normal_run);
    d = nt_portal_def_get(NT_PORTAL_BIG);
    assert(d->spawn_frames == 12u && d->idle_frames == 4u && d->disappear_frames == 12u && d->active_in_normal_run);
    assert(d->todo_note[0] == '\0');
    d = nt_portal_def_get(NT_PORTAL_IDPD_SPAWN);
    assert(d->spawn_frames == 4u && d->idle_frames == 4u && d->disappear_frames == 14u && d->active_in_normal_run);
    d = nt_portal_def_get(NT_PORTAL_VAN_SPAWN);
    assert(d->spawn_frames == 2u && d->idle_frames == 2u && d->disappear_frames == 14u && d->active_in_normal_run);
    assert(d->todo_note[0] == '\0');

    /* Universal portal atlas must cover all 6 visible portal types. */
    assert(nt_portal_atlas_count == 6u);
    for (i = 0; i < nt_portal_atlas_count; ++i) {
        const NtPortalAtlasEntry *e = &nt_portal_atlas_entries[i];
        assert(e->name != NULL && e->spawn_count > 0u && e->idle_count > 0u && e->disappear_count > 0u);
    }
}

static void test_arrival_portal_clear_near_walls_and_edges(void)
{
    const uint16_t w = 16u, h = 16u;
    size_t destroyed;
    int sx, sy;
    void *prop_slot = NULL;
    NtHandle ph;
    /* All walls except a single 1x1 floor at (1, 1) right against the outer border! */
    memset(g_tiles, NT_TILE_WALL, (size_t)w * h);
    g_tiles[1u * w + 1u] = NT_TILE_FLOOR;
    assert(nt_world_tiles_build(&g_wt, g_tiles, w, h, 1, 1u, 0x12345u,
        g_floor_meta, TEST_MAP_CELLS,
        g_sub_kind, TEST_SUB_CELLS,
        g_sub_meta, TEST_SUB_CELLS));
    nt_world_props_init(&g_wp);
    /* Place a TopDecal whose center (x+8, y+16) is inside 20 px and one outside 20 px, plus a prop inside 32 px. */
    g_wp.top_decals[0].x = 48.0f - 8.0f;
    g_wp.top_decals[0].y = 48.0f - 16.0f;
    g_wp.top_decals[0].frame = 0u;
    g_wp.top_decals[0].xscale = 1;
    g_wp.top_decals[1].x = 48.0f + 40.0f;
    g_wp.top_decals[1].y = 48.0f;
    g_wp.top_decals[1].frame = 0u;
    g_wp.top_decals[1].xscale = 1;
    g_wp.top_decal_count = 2u;

    ph = nt_pool_alloc(&g_wp.prop_pool, &prop_slot);
    assert(ph.index != UINT16_MAX && prop_slot != NULL);
    ((NtWorldProp *)prop_slot)->def = nt_prop_def_find("Cactus");
    ((NtWorldProp *)prop_slot)->x = 48.0f + 16.0f;
    ((NtWorldProp *)prop_slot)->y = 48.0f;
    ((NtWorldProp *)prop_slot)->hp = 5;
    ((NtWorldProp *)prop_slot)->dead = false;

    /* Arrival PortalClear at center of tile (1,1) = (48, 48), half_extent = 32 px (64x64). */
    destroyed = nt_world_tiles_portal_clear(&g_wt, g_tiles, 48.0f, 48.0f, 32.0f, 0xABCDEu);
    assert(destroyed > 0u);
    /* Outer 1-subcell border must stay sealed (no void leak). */
    for (sx = 0; sx < (int)g_wt.sub_width; ++sx) {
        assert(nt_world_sub_is_walkable(&g_wt, sx, 0) == false);
        assert(nt_world_sub_is_walkable(&g_wt, sx, (int)g_wt.sub_height - 1) == false);
    }
    for (sy = 0; sy < (int)g_wt.sub_height; ++sy) {
        assert(nt_world_sub_is_walkable(&g_wt, 0, sy) == false);
        assert(nt_world_sub_is_walkable(&g_wt, (int)g_wt.sub_width - 1, sy) == false);
    }
    /* Interior subcells within [16, 80) must have no NT_SUB_WALL left. */
    for (sy = 1; sy < 5; ++sy) {
        for (sx = 1; sx < 5; ++sx) {
            assert(!nt_world_sub_is_wall(&g_wt, sx, sy));
        }
    }
    /* TopDecal <= 20 px cleared, > 20 px kept; prop untouched (PortalClear does not destroy props). */
    nt_world_props_clear_top_decals_near(&g_wp, 48.0f, 48.0f, 20.0f);
    assert(g_wp.top_decal_count == 1u);
    assert(g_wp.top_decals[0].x == 48.0f + 40.0f);
    assert(g_wp.prop_pool.live == 1u);
}

static void test_arrival_multi_seed_sweep_all_areas(void)
{
    size_t ai;
    uint32_t s;
    for (ai = 0; ai < nt_area_params_count; ++ai) {
        const NtAreaParams *ap = &nt_area_params[ai];
        for (s = 1u; s <= 10u; ++s) {
            NtLevelGenConfig cfg;
            NtLevelGenResult res;
            const uint32_t seed = 0x50000000u ^ ((uint32_t)ap->area_id * 0x9E3779B9u) ^ (s * 0x85EBCA6Bu);
            float start_px, start_py;
            int sx0, sx1, sy0, sy1, sx, sy;
            cfg.width = TEST_MAP_W;
            cfg.height = TEST_MAP_H;
            cfg.area_id = ap->area_id;
            cfg.subarea = 1u;
            cfg.loops = 0u;
            cfg.seed = seed;
            assert(nt_levelgen_generate(&cfg, g_tiles, TEST_MAP_CELLS,
                g_flags, TEST_MAP_CELLS, g_makers, 64u, &res));
            assert(nt_world_tiles_build(&g_wt, g_tiles, TEST_MAP_W, TEST_MAP_H,
                ap->area_id, 1u, seed,
                g_floor_meta, TEST_MAP_CELLS,
                g_sub_kind, TEST_SUB_CELLS,
                g_sub_meta, TEST_SUB_CELLS));
            start_px = (float)res.start_x * 32.0f + 16.0f;
            start_py = (float)res.start_y * 32.0f + 16.0f;
            (void)nt_world_tiles_portal_clear(&g_wt, g_tiles, start_px, start_py, 32.0f, seed ^ 1u);
            /* Start subcell must be walkable. */
            assert(nt_world_sub_is_walkable(&g_wt, (int)(res.start_x * 2u), (int)(res.start_y * 2u)));
            /* No wall inside arrival 64x64 except outer border. */
            sx0 = (int)floorf((start_px - 32.0f) / 16.0f);
            sx1 = (int)floorf((start_px + 31.999f) / 16.0f);
            sy0 = (int)floorf((start_py - 32.0f) / 16.0f);
            sy1 = (int)floorf((start_py + 31.999f) / 16.0f);
            if (sx0 < 1) sx0 = 1;
            if (sy0 < 1) sy0 = 1;
            if (sx1 >= (int)g_wt.sub_width - 1) sx1 = (int)g_wt.sub_width - 2;
            if (sy1 >= (int)g_wt.sub_height - 1) sy1 = (int)g_wt.sub_height - 2;
            for (sy = sy0; sy <= sy1; ++sy)
                for (sx = sx0; sx <= sx1; ++sx)
                    assert(!nt_world_sub_is_wall(&g_wt, sx, sy));
        }
    }
}

typedef struct DrawSpy {
    int seen_portal;
    char last_portal_name[32];
} DrawSpy;

static void spy_draw(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    DrawSpy *spy = (DrawSpy *)user;
    (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    if (kind == NT_GAME_DRAW_PORTAL && name) {
        spy->seen_portal = 1;
        strncpy(spy->last_portal_name, name, sizeof(spy->last_portal_name) - 1u);
        spy->last_portal_name[sizeof(spy->last_portal_name) - 1u] = '\0';
    }
}

static void test_portal_pool_state_machine(void)
{
    const uint16_t w = 16u, h = 16u;
    NtGameInput idle = {0};
    NtHandle h_clear, h_rejected, h_van;
    const NtGamePortal *p;
    int t;
    DrawSpy spy;

    memset(g_tiles, NT_TILE_FLOOR, (size_t)w * h);
    for (t = 0; t < (int)w; ++t) {
        g_tiles[t] = NT_TILE_WALL;
        g_tiles[(h - 1u) * w + (uint16_t)t] = NT_TILE_WALL;
    }
    for (t = 0; t < (int)h; ++t) {
        g_tiles[(uint16_t)t * w] = NT_TILE_WALL;
        g_tiles[(uint16_t)t * w + (w - 1u)] = NT_TILE_WALL;
    }
    /* Put a wall right next to spawn at (5,5) for PortalClear test. */
    g_tiles[5u * w + 6u] = NT_TILE_WALL;

    nt_game_init(&g_game, 0xCAFEu);
    nt_game_set_level(&g_game, g_tiles, w, h, 5u, 5u);

    /* 1. PortalClear clears walls and self-releases after 5 ticks. */
    h_clear = nt_game_portal_spawn(&g_game, NT_PORTAL_CLEAR, 5.5f * 32.0f, 5.5f * 32.0f, false);
    assert(h_clear.index != UINT16_MAX);
    assert(nt_game_live_portals(&g_game) == 1u);
    assert(g_game.terrain_storage[5u * w + 6u] == NT_TILE_FLOOR);
    for (t = 0; t < 5; ++t) nt_game_step(&g_game, idle);
    assert(nt_game_portal_get(&g_game, h_clear) == NULL);
    assert(nt_game_live_portals(&g_game) == 0u);

    /* 2. Hito 11 Etapa B: ProtoPortal & VanSpawn are now active in normal runs as well as debug! */
    h_rejected = nt_game_portal_spawn(&g_game, NT_PORTAL_EXIT_PROTO, 200.0f, 200.0f, false);
    assert(h_rejected.index != UINT16_MAX);
    h_rejected = nt_game_portal_spawn(&g_game, NT_PORTAL_VAN_SPAWN, 200.0f, 200.0f, false);
    assert(h_rejected.index != UINT16_MAX);

    h_van = nt_game_portal_spawn(&g_game, NT_PORTAL_VAN_SPAWN, 200.0f, 200.0f, true);
    assert(h_van.index != UINT16_MAX);
    p = nt_game_portal_get(&g_game, h_van);
    assert(p != NULL && p->state == NT_PORTAL_STATE_SPAWNING);
    /* Advance enough ticks for VanSpawn (2f spawn + 40t idle + 14f/0.4=35t disappear) to finish. */
    for (t = 0; t < 120; ++t) nt_game_step(&g_game, idle);
    assert(nt_game_portal_get(&g_game, h_van) == NULL);

    /* 3. Exit portal in HQ (area 106) spawns NT_PORTAL_EXIT_IDPD ("PopoPortal") and runs full lifecycle. */
    nt_game_set_level(&g_game, g_tiles, w, h, 5u, 5u);
    nt_game_set_area_id(&g_game, 106);
    assert(nt_game_spawn_maggot(&g_game, 5.5f * 32.0f + 16.0f, 5.5f * 32.0f, 77u));
    nt_game_step(&g_game, idle);
    {
        size_t ei;
        NtEntityHandle target = { UINT16_MAX, 0u };
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            if (g_game.enemy_used[ei] && g_game.enemy_storage[ei].active) {
                target = g_game.enemy_storage[ei].entity;
                break;
            }
        }
        assert(target.index != UINT16_MAX);
        assert(nt_game_damage_enemy(&g_game, target, 999.0f, 0.0f, 0.0f));
    }
    for (t = 0; t < 100 && !g_game.portal_active; ++t) nt_game_step(&g_game, idle);
    assert(g_game.portal_active);
    p = nt_game_portal_first_exit(&g_game);
    assert(p != NULL && p->kind == NT_PORTAL_EXIT_IDPD);
    memset(&spy, 0, sizeof(spy));
    nt_game_draw(&g_game, spy_draw, &spy);
    assert(spy.seen_portal && strcmp(spy.last_portal_name, "PopoPortal") == 0);
    /* Step through absorption + disappear to transition_ready. */
    for (t = 0; t < 120; ++t) nt_game_step(&g_game, idle);
    assert(g_game.portal_transition_ready);
    p = nt_game_portal_first_exit(&g_game);
    assert(p != NULL && p->state == NT_PORTAL_STATE_DONE);
}

int main(void)
{
    test_portal_data_table();
    test_arrival_portal_clear_near_walls_and_edges();
    test_arrival_multi_seed_sweep_all_areas();
    test_portal_pool_state_machine();
    printf("test_portals: PASS (7 portal defs, 160-level arrival sweep, NtPool state machine)\n");
    return 0;
}
