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
#include "nt_spiral.h"
#include "nt_light.h"
#include "nt_camp.h"
#include "nt_weather.h"
#include "nt_boss_intro.h"
#include "nt_title.h"
#include "nt_bigfont.h"
#include "nt_route.h"
#include "nt_strings.h"
#include "nt_tips.h"
#include "nt_names.h"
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
    d = nt_portal_def_get(NT_PORTAL_IDPD_SPAWN); /* sprIDPDPortalStart has 2 frames */
    assert(d->spawn_frames == 2u && d->idle_frames == 4u && d->disappear_frames == 14u && d->active_in_normal_run);
    d = nt_portal_def_get(NT_PORTAL_VAN_SPAWN);
    assert(d->spawn_frames == 2u && d->idle_frames == 2u && d->disappear_frames == 14u && d->active_in_normal_run);
    assert(d->todo_note[0] == '\0');

    /* Universal portal atlas must cover all 6 visible portal types. */
    /* 6 portals + 5 PortalL sparks + lightning + 16 debris + dust + 8 ambience. */
    assert(nt_portal_atlas_count == 37u);
    assert(nt_portal_atlas_find("WindNight")->idle_count == 9u);
    assert(strcmp(nt_portal_atlas_find("PortalL5")->name, "PortalL5") == 0);
    assert(nt_portal_atlas_find("PortalLightning")->idle_count == 6u);
    assert(strcmp(nt_portal_atlas_find("Debris105")->name, "Debris105") == 0);
    /* Character select campfire: the fire plus stand/sit states of the 12 playable races. */
    assert(nt_camp_atlas_count == 29u); /* + LogMenu */
    assert(nt_camp_atlas_find("TV")->idle_count == 1u);
    assert(nt_camp_atlas_find("Campfire")->idle_count == 4u);
    assert(nt_camp_atlas_find("Stand1")->spawn_count == 16u && nt_camp_atlas_find("Stand1")->idle_count == 24u);
    assert(nt_camp_atlas_find("Sit12")->idle_count == 48u);
    assert(nt_camp_atlas_find("Sit13") == NULL);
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

    { /* PortalShock/Create_0: a +/-72 square; a prop at (65,65) is outside the old 44 px circle. */
        NtWorldProp *far_prop;
        void *slot2 = NULL;
        NtHandle h2 = nt_pool_alloc(&g_wp.prop_pool, &slot2);
        assert(h2.index != UINT16_MAX && slot2 != NULL);
        far_prop = (NtWorldProp *)slot2;
        far_prop->def = nt_prop_def_find("Cactus");
        far_prop->x = 400.0f + 65.0f;
        far_prop->y = 400.0f + 65.0f;
        far_prop->hp = 5;
        far_prop->dead = false;
        assert(nt_world_props_damage_box(&g_wp, 400.0f, 400.0f, 72.0f, 1u).destroyed);
        assert(far_prop->dead);
        assert(!nt_world_props_damage_box(&g_wp, 400.0f, 400.0f, 72.0f, 1u).hit);
        (void)nt_pool_release(&g_wp.prop_pool, h2);
        g_wp.prop_used[h2.index] = 0u;
    }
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
            memset(&cfg, 0, sizeof(cfg));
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
    g_game.debug_run_godmode = 1u; /* the Van now really arrives and would run the player over */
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

static void test_loading_spiral(void)
{
    static NtSpiral spiral;
    size_t i, live = 0u;
    nt_spiral_init(&spiral, 1);
    for (i = 0u; i < NT_SPIRAL_CAPACITY; ++i) {
        const NtSpiralLayer *l = &spiral.layers[i];
        if (!l->active) continue;
        ++live;
        /* a layer showing lightning outlives the 2.5 limit until it ends (Spiral/Step_0) */
        assert(l->scale > 0.0f && (l->scale <= 2.5f || (l->lanim >= 0.0f && l->lanim <= 6.0f)));
        assert(fabsf(l->x) <= 80.0f && fabsf(l->y) <= 50.0f);
        assert(nt_spiral_shade(l) >= 0.0f && nt_spiral_shade(l) <= 1.0f);
    }
    /* Spiral/Step_0.gml: a layer lives ~119 ticks, one every 4th tick here. */
    assert(live >= 25u && live < NT_SPIRAL_CAPACITY);
    {
        unsigned lightning = 0u, debris = 0u, tick;
        for (tick = 0u; tick < 600u; ++tick) {
            nt_spiral_step(&spiral);
            lightning += spiral.lightning_started ? 1u : 0u;
            for (i = 0u; i < NT_SPIRAL_DEBRIS_CAPACITY; ++i) debris += spiral.debris[i].active ? 1u : 0u;
        }
        assert(lightning > 0u && debris > 0u);
    }
    /* SpiralCont destroyed: no new layers and they leave the screen, opening the level. */
    nt_spiral_close(&spiral);
    for (i = 0u; i < 120u && nt_spiral_alive(&spiral); ++i) nt_spiral_step(&spiral);
    assert(!nt_spiral_alive(&spiral) && i > 5u && i < 120u);
    nt_spiral_init(&spiral, 106);
    for (i = 0u; i < NT_SPIRAL_CAPACITY; ++i)
        assert(spiral.layers[i].x == 0.0f && spiral.layers[i].y == 0.0f);
}

static void test_darkness(void)
{
    static NtLightList list;
    unsigned i;
    /* TopCont/Create_0.gml:8: campfire (0) and IDPD HQ (106) are not dark. */
    assert(!nt_area_is_dark(0) && !nt_area_is_dark(1) && !nt_area_is_dark(106));
    assert(nt_area_is_dark(2) && nt_area_is_dark(4) && nt_area_is_dark(100));
    nt_light_reset(&list, 1.0f);
    nt_light_add(&list, 0.0f, 0.0f, 45.0f, 130.0f);
    assert(nt_light_darkness(&list, 10.0f, 0.0f) == 0.0f);
    assert(nt_light_darkness(&list, 100.0f, 0.0f) == 0.5f);
    assert(nt_light_darkness(&list, 200.0f, 0.0f) == 1.0f);
    {
        NtLightSpan spans[NT_LIGHT_SPAN_CAPACITY];
        /* Row through the centre: black, half, lit (gap), half, black. */
        nt_light_reset(&list, 1.0f);
        nt_light_add(&list, 200.0f, 0.0f, 45.0f, 130.0f);
        assert(nt_light_row(&list, 0.0f, 400.0f, spans, NT_LIGHT_SPAN_CAPACITY) == 4u);
        assert(spans[0].x0 == 0.0f && spans[0].x1 == 70.0f && spans[0].darkness == 1.0f);
        assert(spans[1].x1 == 155.0f && spans[1].darkness == 0.5f);
        assert(spans[2].x0 == 245.0f && spans[2].x1 == 330.0f && spans[3].x1 == 400.0f);
    }
    for (i = 0u; i < NT_LIGHT_CAPACITY + 4u; ++i) nt_light_add(&list, 500.0f, 0.0f, 1.0f, 2.0f);
    assert(list.count == NT_LIGHT_CAPACITY);
}

static bool open_floor(void *context, float x, float y)
{
    (void)context; (void)x; (void)y;
    return true;
}

static void test_weather(void)
{
    static NtWeather w;
    static const int areas[6] = {0, 1, 2, 3, 4, 5};
    static const uint8_t first[6] = {NT_WEATHER_WIND_NIGHT, NT_WEATHER_WIND, NT_WEATHER_DRIP,
        NT_WEATHER_RAIN, NT_WEATHER_SPARKLE, NT_WEATHER_SNOW};
    unsigned a, i, tick, seen, splashes = 0u;
    for (a = 0u; a < 6u; ++a) {
        nt_weather_init(&w, areas[a], 7u);
        seen = 0u;
        for (tick = 0u; tick < 600u; ++tick) {
            nt_weather_step(&w, 0.0f, 0.0f, 400.0f, 240.0f, open_floor, NULL);
            for (i = 0u; i < NT_WEATHER_CAPACITY; ++i) {
                if (!w.particles[i].active) continue;
                if (w.particles[i].kind == first[a]) ++seen;
                if (w.particles[i].kind == NT_WEATHER_SPLASH) ++splashes;
            }
        }
        assert(seen > 0u);
    }
    assert(splashes > 0u);
    nt_weather_init(&w, 6, 7u); /* labs have no ambience */
    for (tick = 0u; tick < 200u; ++tick) nt_weather_step(&w, 0.0f, 0.0f, 400.0f, 240.0f, open_floor, NULL);
    for (i = 0u; i < NT_WEATHER_CAPACITY; ++i) assert(!w.particles[i].active);
}

static void test_bigfont(void)
{
    const char *text = "\xc3\x8d" "a";
    assert(nt_bigfont_next(&text) == 0xCDu && nt_bigfont_next(&text) == 'a');
    assert(nt_bigfont_next(&text) == 0u);
    assert(nt_bigfont_index(' ') == 0 && nt_bigfont_index('A') == 2);
    assert(nt_bigfont_index('a') == 2 && nt_bigfont_index('#') == -1);
    assert(nt_bigfont_index(0xFAu) == nt_bigfont_index(0xDAu) && nt_bigfont_index(0xDAu) > 0);
    assert(nt_bigfont_width("CONTINUAR", NT_BIGFONT_SCALE) < 164.0f); /* half the bottom screen */
    assert(nt_bigfont_width("ESTAD\xc3\x8dSTICAS", NT_BIGFONT_SCALE) < 320.0f);
}

/* Every menu text exists in the six languages and the brush font can write it. */
static void test_strings(void)
{
    unsigned id, language;
    for (id = 0u; id < NT_STR_COUNT; ++id) {
        for (language = 0u; language < NT_STRING_LANGUAGES; ++language) {
            const char *text = nt_str((NtStr)id, language);
            assert(text && *text);
            if (id <= NT_STR_CREDITS || id == NT_STR_KILLED_BY || id == NT_STR_RANDOM) {
                uint32_t code;
                while ((code = nt_bigfont_next(&text)) != 0u)
                    assert(code == '-' || code == '.' || nt_bigfont_index(code) >= 0);
            }
        }
    }
    assert(strcmp(nt_str(NT_STR_PLAY, 99u), "PLAY") == 0);
    for (language = 1u; language < NT_STRING_LANGUAGES; ++language) {
        assert(nt_weapon_name(1u, language) && nt_mutation_text(1u, language, 0));
        assert(nt_mutation_text(1u, language, 1) && nt_ultra_text(1u, 1u, language, 0));
    }
    assert(!nt_weapon_name(1u, 0u) && !nt_weapon_name(60000u, 2u));
    for (id = 1u; id <= 13u; ++id) /* every crown the selector offers */
        assert(nt_crown_text(id, 5u, 0) && nt_crown_text(id, 5u, 1));
    assert(!nt_crown_text(1u, 0u, 0) && !nt_crown_text(14u, 2u, 0));
    assert(nt_bigfont_index(0x430u) == nt_bigfont_index(0x410u) && nt_bigfont_index(0x410u) == 75);
}

static void test_route(void)
{
    static NtRoute route;
    assert(nt_route_x(1, 1, 0) == 0 && nt_route_x(1, 3, 0) == 18);
    assert(nt_route_x(2, 1, 0) == 27 && nt_route_x(3, 1, 0) == 36);
    assert(nt_route_x(7, 3, 0) == 14 * NT_ROUTE_SEGMENT);
    assert(nt_route_x(101, 1, 27) == 27); /* secret detour */
    nt_route_update(&route, 1, 1, 0u, 10u);
    nt_route_update(&route, 1, 1, 0u, 20u);
    nt_route_update(&route, 1, 2, 0u, 30u);
    assert(route.count == 2u);
    nt_route_update(&route, 1, 1, 0u, 1u); /* the clock went back: new run */
    assert(route.count == 1u);
}

static void test_title(void)
{
    uint32_t t;
    assert(nt_title_logo_frame(0u) == 0u && nt_title_logo_frame(29u) == 0u);
    assert(nt_title_logo_frame(30u) == 1u && nt_title_logo_frame(40u) == 6u);
    assert(nt_title_logo_frame(59u) == 6u && nt_title_logo_frame(NT_TITLE_LOGO_DONE) == 7u);
    for (t = 1u; t < 100u; ++t) assert(nt_title_logo_frame(t) >= nt_title_logo_frame(t - 1u));
    assert(nt_title_menu_move(NT_TITLE_PLAY, -1) == NT_TITLE_PLAY);
    assert(nt_title_menu_move(NT_TITLE_PLAY, 1) == NT_TITLE_COOP);
    assert(nt_title_menu_move(NT_TITLE_COOP, 1) == NT_TITLE_SETTINGS);
    assert(nt_title_menu_move(NT_TITLE_SETTINGS, 1) == NT_TITLE_STATS);
    assert(nt_title_menu_move(NT_TITLE_STATS, 1) == NT_TITLE_DEBUG_RUN); /* no QUIT on a 3DS */
    assert(nt_title_menu_move(NT_TITLE_DEBUG_RUN, 1) == NT_TITLE_DEBUG_RUN); /* MAP and GALLERY left the menu */
    assert(nt_title_menu_move(NT_TITLE_GALLERY, -1) == NT_TITLE_PLAY && nt_title_menu_move(NT_TITLE_DEBUG_MAP, 1) == NT_TITLE_PLAY);
}

static void test_boss_intro(void)
{
    static NtGame game;
    NtBossIntro intro;
    uint32_t seen[NT_GAME_BOSS_CAPACITY] = {0u};
    unsigned ticks = 0u;
    assert(nt_boss_intro_art(NT_BOSS_BANDIT) == 0 && nt_boss_intro_art(NT_BOSS_VAN) == -1);
    assert(nt_boss_intro_art(NT_BOSS_HYPER_CRYSTAL) == 6);
    nt_boss_intro_start(&intro, 0u);
    while (!nt_boss_intro_step(&intro)) {
        ++ticks;
        if (ticks == 6u) assert(intro.boss_x < 20.0f && intro.boss_x > 5.0f && intro.show_name);
        assert(ticks < 100u);
    }
    assert(ticks + 1u == NT_BOSS_INTRO_TICKS && !intro.active && intro.splat == 3u);
    nt_game_init(&game, 3u);
    assert(nt_game_next_boss_intro(&game, seen) == -1);
    game.boss_used[0] = 1u;
    game.boss_storage[0].active = 1u;
    game.boss_storage[0].boss_id = NT_BOSS_BANDIT;
    game.boss_storage[0].sleeping = 1u;
    assert(nt_game_next_boss_intro(&game, seen) == -1); /* still asleep */
    game.boss_storage[0].sleeping = 0u;
    assert(nt_game_next_boss_intro(&game, seen) == -1); /* before BanditBoss/Alarm_5 */
    game.boss_storage[0].intro_done = 1u;
    assert(nt_game_next_boss_intro(&game, seen) == NT_BOSS_BANDIT);
    assert(nt_game_next_boss_intro(&game, seen) == -1); /* only once */
    game.boss_used[0] = 0u;
    (void)nt_game_next_boss_intro(&game, seen);
    game.boss_used[0] = 1u; /* same slot and generation after a new run */
    assert(nt_game_next_boss_intro(&game, seen) == NT_BOSS_BANDIT);
}

static void test_camp(void)
{
    static NtCamp camp;
    uint32_t seed;
    unsigned i, j;
    float first_x = 0.0f, first_y = 0.0f;
    static const float four_x[4] = {0.0f, 0.0f, 40.0f, -40.0f}, four_y[4] = {-32.0f, 32.0f, 0.0f, 0.0f};
    unsigned moved = 0u;
    for (seed = 1u; seed <= 200u; ++seed) {
        nt_camp_generate(&camp, seed);
        for (i = 0u; i < 4u; ++i)
            assert(camp.x[i] == camp.fire_x + four_x[i] && camp.y[i] == camp.fire_y + four_y[i]);
        assert(camp.tv_y == camp.y[NT_CAMP_CHICKEN] - 32.0f);
        for (i = 0u; i < NT_CAMP_CHARS; ++i) {
            if (i != NT_CAMP_CHICKEN)
                assert(hypotf(camp.x[i] - camp.tv_x, camp.y[i] - camp.tv_y) >= 24.0f);
            assert(nt_camp_is_clear(&camp, camp.x[i], camp.y[i])); /* off walls */
            assert(hypotf(camp.x[i] - camp.fire_x, camp.y[i] - camp.fire_y) >= 32.0f);
            for (j = 0u; j < i; ++j)
                assert(hypotf(camp.x[i] - camp.x[j], camp.y[i] - camp.y[j]) >= 32.0f);
            for (j = 0u; j < camp.cactus_count; ++j)
                assert(hypotf(camp.x[i] - camp.cactus[j].x, camp.y[i] - camp.cactus[j].y) >= 32.0f);
        }
        if (seed == 1u) { first_x = camp.fire_x; first_y = camp.fire_y; }
        else if (camp.fire_x != first_x || camp.fire_y != first_y) ++moved;
    }
    assert(moved > 100u); /* the campfire changes place between visits */
    nt_camp_focus(&camp, 0u);
    for (i = 0u; i < 90u; ++i) nt_camp_step(&camp, 7u);
    assert(fabsf(camp.cam_x - camp.x[7]) < 1.0f && fabsf(camp.cam_y - camp.y[7]) < 1.0f);
}

/* Revision 2: an IDPDSpawn portal really brings the police (IDPDSpawn/Alarm_1.gml) and the
   PopupText lines follow PopupText/Create_0 and Alarm_1/2. */
static void test_idpd_units_and_popups(void)
{
    const uint16_t w = 24u, h = 24u;
    NtGameInput idle = {0};
    unsigned i, t, tips_per_kind[10] = {0};
    size_t before;
    memset(g_tiles, NT_TILE_FLOOR, (size_t)w * h);
    for (i = 0u; i < w; ++i) {
        g_tiles[i] = NT_TILE_WALL;
        g_tiles[(h - 1u) * w + i] = NT_TILE_WALL;
        g_tiles[i * w] = NT_TILE_WALL;
        g_tiles[i * w + (w - 1u)] = NT_TILE_WALL;
    }
    nt_game_init(&g_game, 0x1D9Du);
    nt_game_set_level(&g_game, g_tiles, w, h, 12u, 12u);
    g_game.debug_run_godmode = 1u;
    before = nt_game_live_enemies(&g_game) + nt_game_queued_enemies(&g_game);
    (void)nt_game_portal_spawn(&g_game, NT_PORTAL_IDPD_SPAWN, 12.0f * 32.0f, 12.0f * 32.0f, false);
    /* IDPDSpawn: alarm0 40 + 3n (n = 1) then alarm1 12: nothing before tick 55. */
    for (t = 0u; t < 50u; ++t) nt_game_step(&g_game, idle);
    assert(nt_game_live_enemies(&g_game) + nt_game_queued_enemies(&g_game) == before);
    for (t = 50u; t < 160u; ++t) nt_game_step(&g_game, idle);
    assert(nt_game_live_portals(&g_game) == 0u);
    assert(nt_game_live_enemies(&g_game) + nt_game_queued_enemies(&g_game) > before);

    { /* Corpse/Alarm_0.gml: no exit portal in the Crib; PopoFreak revives are level-local. */
        const int area = g_game.current_area_id;
        g_game.current_area_id = 107;
        g_game.portal_candidate_valid = true;
        g_game.portal_candidate_delay = 0u;
        for (t = 0u; t < 120u; ++t) nt_game_step(&g_game, idle);
        assert(!g_game.portal_active);
        g_game.current_area_id = area;
        g_game.portal_candidate_valid = false;
    }
    { /* PopoFreak/Destroy_0: after 800 + 15 ticks it gets up again from a nearby corpse. */
        size_t ei;
        unsigned alive = 0u;
        nt_game_set_level(&g_game, g_tiles, w, h, 12u, 12u);
        g_game.debug_run_godmode = 1u;
        assert(nt_game_spawn_maggot(&g_game, 3.0f * 32.0f, 3.0f * 32.0f, 5u));
        assert(nt_game_spawn_enemy(&g_game, "PopoFreak", 18.0f * 32.0f, 18.0f * 32.0f, 9u));
        nt_game_step(&g_game, idle);
        for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei)
            if (g_game.enemy_used[ei] && g_game.enemy_storage[ei].active &&
                strcmp(g_game.enemy_storage[ei].source->name, "PopoFreak") == 0) {
                assert(nt_game_damage_enemy(&g_game, g_game.enemy_storage[ei].entity, 999.0f, 0.0f, 0.0f));
                break;
            }
        assert(ei < NT_GAME_ENEMY_CAPACITY);
        for (t = 0u; t < 830u; ++t) nt_game_step(&g_game, idle);
        for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei)
            if (g_game.enemy_used[ei] && g_game.enemy_storage[ei].active &&
                strcmp(g_game.enemy_storage[ei].source->name, "PopoFreak") == 0) ++alive;
        assert(alive == 1u);
    }
    /* GenCont/Destroy_0.gml:85-87: half of the Palace arrivals open four IDPD portals. */
    g_game.current_area_id = 7;
    for (i = 0u; i < 64u && !nt_game_live_portals(&g_game); ++i) nt_game_level_arrival(&g_game, 1u);
    assert(nt_game_live_portals(&g_game) == 4u);
    for (t = 0u; t < 200u; ++t) nt_game_step(&g_game, idle);
    assert(nt_game_live_portals(&g_game) == 0u);
    g_game.current_area_id = 1;
    nt_game_popup(&g_game, NT_POPUP_AMMO, 1u, 32);
    assert(g_game.popups[0].active && nt_game_popup_visible(&g_game.popups[0]));
    for (t = 0u; t < 31u; ++t) nt_game_step(&g_game, idle);
    assert(g_game.popups[0].active && g_game.popups[0].age >= 30u);
    for (t = 0u; t < 25u; ++t) nt_game_step(&g_game, idle);
    assert(!g_game.popups[0].active);

    assert(nt_tip_count > 300u);
    for (i = 0u; i < nt_tip_count; ++i) {
        unsigned lang;
        for (lang = 0u; lang < 6u; ++lang) assert(nt_tips[i].text[lang] && nt_tips[i].text[lang][0]);
        ++tips_per_kind[nt_tips[i].kind];
    }
    for (i = 0u; i < 10u; ++i) assert(tips_per_kind[i] > 0u);
    assert(strstr(nt_generating_text(0u, 1u), "%") != NULL);
    { /* an entity left inside a wall block is moved onto the floor */
        NtEntity *pl = nt_entity_get(&g_game.entities, g_game.player);
        assert(pl != NULL);
        pl->x = 0.5f * 32.0f; /* inside the border wall */
        pl->y = 0.5f * 32.0f;
        assert(nt_game_unstick_entities(&g_game) >= 1u);
        assert(g_tiles[(unsigned)(pl->y / 32.0f) * w + (unsigned)(pl->x / 32.0f)] == NT_TILE_FLOOR);
    }
}

int main(void)
{
    test_portal_data_table();
    test_camp();
    test_weather();
    test_boss_intro();
    test_title();
    test_route();
    test_strings();
    test_bigfont();
    test_arrival_portal_clear_near_walls_and_edges();
    test_arrival_multi_seed_sweep_all_areas();
    test_portal_pool_state_machine();
    test_loading_spiral();
    test_darkness();
    test_idpd_units_and_popups();
    printf("test_portals: PASS (7 portal defs, 160-level arrival sweep, NtPool state machine)\n");
    return 0;
}
