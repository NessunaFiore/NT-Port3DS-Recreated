#include <3ds.h>
#include <citro2d.h>
#include <3ds/allocator/linear.h>
#include <malloc.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "nt_area_atlases.h"
#include "nt_area_params.h"
#include "nt_levelgen.h"
#include "nt_world_tiles.h"
#include "nt_world_props.h"
#include "nt_gameplay.h"
#include "nt_character_data.h"
#include "nt_input.h"
#include "input_controls.h"
#include "language.h"
#include "nt_hud.h"

enum { MAP_W = 64, MAP_H = 128, MAP_CELLS = MAP_W * MAP_H, TILE_SIZE = 32 };
enum { MAKER_CAPACITY = 2048, LOADING_FRAMES = 6 };
static const float NT_WORLD_SCALE = 1.0f; /* 1 GameMaker room pixel -> 1 screen pixel. */

static uint8_t g_tiles[MAP_CELLS];
static uint8_t g_candidate_flags[MAP_CELLS];
static uint8_t g_floor_meta[MAP_CELLS];
static uint8_t g_sub_kind[MAP_CELLS * 4];
static uint8_t g_sub_meta[MAP_CELLS * 4];
static NtWorldTiles g_world_tiles;
static bool g_world_tiles_ready;
static NtWorldProps g_world_props;
static NtLevelGenMaker g_makers[MAKER_CAPACITY];
static NtLevelGenResult g_level;
static NtGame g_game;
static bool g_game_ready;
static int g_area_index, g_subarea = 1;
static uint16_t g_loops;
static int g_area_ids[16];
static size_t g_area_id_count;
static uint32_t g_seed = 1; /* GML scrRngStatesInit.gml:17 initial seed. */
static uint32_t g_level_seed;
static C2D_SpriteSheet g_sheet;
static C2D_SpriteSheet g_world_sheet;
static C2D_SpriteSheet g_fallback_sheets[2];
static int g_fallback_area_ids[2] = {-1, -1};
static unsigned g_fallback_next_slot;
static C2D_SpriteSheet g_char_sheet;
static C2D_SpriteSheet g_charselect_sheet;
static bool g_char_select_mode;
static unsigned g_selected_char_index;
static C2D_Sprite g_floor_sprite, g_wall_sprite;
static C2D_Sprite g_wall_top_sprite, g_player_sprite, g_bullet1_sprite, g_bullet2_sprite;
static unsigned g_player_walk_frame;
static float g_player_anim_accum;
static float g_enemy_anim_accum;
static bool g_gallery_mode;
static bool g_gallery_area_saved;
static int g_gallery_saved_area_index;
static unsigned g_gallery_enemy, g_gallery_state, g_gallery_section, g_gallery_char, g_gallery_prop;
static bool g_floor_ready, g_wall_ready, g_wall_top_ready, g_player_ready;
static bool g_bullet1_ready, g_bullet2_ready, g_generation_ok;
static unsigned g_loading_frames;
static C3D_RenderTarget *g_top, *g_bottom;
static C2D_TextBuf g_text_buffer;
static unsigned g_cpu_samples[120], g_gpu_samples[120], g_metric_next, g_metric_count;
static unsigned g_cpu_avg_us, g_cpu_max_us, g_gpu_avg_us, g_gpu_max_us;
static unsigned g_citro_cpu_us, g_cmd_buffer_percent;
static unsigned g_sprites_drawn_frame;
static unsigned g_projectile_outside_live;
static bool g_mode_60fps;
static bool g_fps_valid;
static bool g_language_confirmed;
static bool g_start_mode_confirmed;
static bool g_debug_map_mode;
static bool g_debug_props_mode;
static unsigned g_debug_props_area_cursor;
static bool g_debug_run_mode;
static bool g_paused;
static bool g_cstick_crosshair_active;
static float g_cstick_aim_dist = 32.0f;
static float g_crosshair_world_x, g_crosshair_world_y, g_crosshair_alpha;
static bool g_crosshair_initialized;
static unsigned g_start_mode_cursor;
static unsigned g_debug_enemy_cursor;
static NtLanguage g_language = NT_LANGUAGE_ES;
static bool g_transition_pending, g_transition_load_atlas;
static unsigned g_transition_stage;
static int g_transition_from, g_transition_to;
static u64 g_logic_accum_ticks;
static const u64 LOGIC_TICK_TICKS = SYSCLOCK_ARM11 / 30;

typedef struct DrawContext { float camera_x, camera_y; } DrawContext;

static void unload_area_atlas(void);
static void load_area_atlas(void);
static void enter_char_select(void)
{
    if (!g_charselect_sheet)
        g_charselect_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.charselect_romfs_path);
}

static void leave_char_select(void)
{
    if (g_charselect_sheet) {
        C2D_SpriteSheetFree(g_charselect_sheet);
        g_charselect_sheet = NULL;
    }
}

static void render_char_select_top(void)
{
    const NtPlayableCharacter *ch = &nt_playable_characters[
        g_selected_char_index % nt_playable_character_count];
    const NtCharacterAtlasSprite *cspr = nt_character_sprite_find(ch->race_id);
    C2D_Text text;
    char line[128];
    size_t i;
    C2D_TargetClear(g_top, C2D_Color32(16, 18, 28, 255));
    C2D_SceneBegin(g_top);
    /* Presentation splash portrait (sprBigPortrait) on right side. */
    if (g_charselect_sheet && g_selected_char_index < nt_charselect_atlas.portrait_count) {
        C2D_Sprite port;
        C2D_SpriteFromSheet(&port, g_charselect_sheet,
            nt_charselect_atlas.portrait_frame + g_selected_char_index);
        if (port.image.subtex) {
            C2D_SpriteSetPos(&port, 182.0f, 6.0f);
            C2D_SpriteSetScale(&port, 0.88f, 0.88f);
            C2D_DrawSprite(&port);
        }
    }
    /* Name splat banner (sprCharSplat) on top-left. */
    if (g_charselect_sheet) {
        C2D_Sprite splat;
        C2D_SpriteFromSheet(&splat, g_charselect_sheet, nt_charselect_atlas.splat_frame);
        if (splat.image.subtex) {
            C2D_SpriteSetPos(&splat, 10.0f, 10.0f);
            C2D_DrawSprite(&splat);
        }
    }
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer, ch->name);
    C2D_DrawText(&text, C2D_WithColor, 22.0f, 26.0f, 0.5f, 0.80f, 0.80f,
        C2D_Color32(255, 240, 120, 255));
    /* Animated idle sprite preview of the selected character. */
    if (g_char_sheet && cspr && cspr->idle_count) {
        C2D_Sprite preview;
        const unsigned frame = (unsigned)g_enemy_anim_accum % cspr->idle_count;
        C2D_SpriteFromSheet(&preview, g_char_sheet, cspr->idle_frame + frame);
        if (preview.image.subtex) {
            C2D_SpriteSetCenter(&preview, 0.5f, 0.5f);
            C2D_SpriteSetPos(&preview, 44.0f, 104.0f);
            C2D_SpriteSetScale(&preview, 2.0f, 2.0f);
            C2D_DrawSprite(&preview);
        }
    }
    /* Illustrative passive & active skills extracted from scrRaces.gml. */
    snprintf(line, sizeof(line), "%s: %s",
        g_language == NT_LANGUAGE_EN ? "PASSIVE" : "PASIVA", ch->passive_desc);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer, line);
    C2D_DrawText(&text, C2D_WithColor, 12.0f, 134.0f, 0.5f, 0.38f, 0.38f,
        C2D_Color32(190, 235, 255, 255));
    snprintf(line, sizeof(line), "%s: %s",
        g_language == NT_LANGUAGE_EN ? "ACTIVE" : "ACTIVA", ch->active_desc);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer, line);
    C2D_DrawText(&text, C2D_WithColor, 12.0f, 152.0f, 0.5f, 0.38f, 0.38f,
        C2D_Color32(255, 220, 145, 255));
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer,
        g_language == NT_LANGUAGE_EN ? "(Skills preview only)" : "(Habilidades ilustrativas)");
    C2D_DrawText(&text, C2D_WithColor, 12.0f, 170.0f, 0.5f, 0.34f, 0.34f,
        C2D_Color32(150, 165, 185, 255));
    /* Bottom character select bar (all 12 icons from sprCharSelect). */
    C2D_DrawRectSolid(0.0f, 194.0f, 0.10f, 400.0f, 46.0f, C2D_Color32(10, 12, 20, 230));
    for (i = 0; i < nt_playable_character_count; ++i) {
        const float ix = 22.0f + (float)i * 30.0f;
        const bool sel = (i == g_selected_char_index);
        const float iy = sel ? 200.0f : 206.0f;
        if (sel)
            C2D_DrawRectSolid(ix - 2.0f, iy - 2.0f, 0.20f, 20.0f, 28.0f,
                C2D_Color32(255, 220, 80, 255));
        if (g_charselect_sheet && i < nt_charselect_atlas.icon_count) {
            C2D_Sprite icon;
            C2D_SpriteFromSheet(&icon, g_charselect_sheet,
                nt_charselect_atlas.icon_frame + (unsigned)i);
            if (icon.image.subtex) {
                C2D_SpriteSetDepth(&icon, 0.45f);
                C2D_SpriteSetPos(&icon, ix, iy);
                C2D_DrawSprite(&icon);
            }
        }
    }
}

static void enter_sprite_gallery(void);
static void leave_sprite_gallery(void);

static uint32_t next_random_seed(void)
{
    uint32_t s = (uint32_t)svcGetSystemTick() ^ (uint32_t)osGetTime() ^
        (g_seed * 1664525u + 1013904223u);
    return s ? s : 0x5EED1234u;
}

static int current_area_id(void)
{
    return g_area_ids[g_area_index];
}

static const NtAreaParams *current_area_params(void)
{
    const NtAreaParams *params = nt_area_params_find(current_area_id(),
        (unsigned)g_subarea);
    if (!params) params = nt_area_params_find(current_area_id(), 1);
    return params;
}

static const NtAreaAtlas *current_atlas(void)
{
    return nt_area_atlas_find(current_area_id());
}

static void enumerate_areas(void)
{
    size_t i;
    int previous = INT_MIN;
    g_area_id_count = 0;
    for (i = 0; i < nt_area_params_count && g_area_id_count < 16; ++i) {
        if (nt_area_params[i].area_id != previous) {
            g_area_ids[g_area_id_count++] = nt_area_params[i].area_id;
            previous = nt_area_params[i].area_id;
        }
    }
}

static bool world_cb_is_walkable(void *user, int sx, int sy);
static bool world_cb_is_wall(void *user, int sx, int sy);

static bool begin_debug_enemy_cell(void)
{
    size_t i;
    bool atlas_change;
    const int area_before = current_area_id();
    const unsigned total = (unsigned)nt_area1_enemy_count + 3u; /* + SnowBandit + SnowBotRedCar + Trap */
    const char *enemy_name = NULL;
    int target_area = 1;
    if (!nt_area1_enemy_count) return false;
    g_debug_enemy_cursor %= total;
    if (g_debug_enemy_cursor == (unsigned)nt_area1_enemy_count) {
        target_area = 5;
        enemy_name = "SnowBandit";
    } else if (g_debug_enemy_cursor == (unsigned)nt_area1_enemy_count + 1u) {
        target_area = 3;
        enemy_name = "SnowBotRedCar";
    } else if (g_debug_enemy_cursor == (unsigned)nt_area1_enemy_count + 2u) {
        target_area = 3;
        enemy_name = "Trap";
    } else {
        target_area = nt_area1_enemy_data[g_debug_enemy_cursor].primary_area_id;
        enemy_name = nt_area1_enemy_data[g_debug_enemy_cursor].name;
    }
    for (i = 0; i < g_area_id_count; ++i) {
        if (g_area_ids[i] == target_area) { g_area_index = (int)i; break; }
    }
    if (i == g_area_id_count) {
        for (i = 0; i < g_area_id_count; ++i)
            if (g_area_ids[i] == 1) { g_area_index = (int)i; break; }
    }
    if (i == g_area_id_count) return false;
    atlas_change = area_before != current_area_id();
    g_subarea = 1;
    g_transition_pending = false;
    g_loading_frames = 0;
    if (atlas_change || !g_sheet) {
        unload_area_atlas();
        load_area_atlas();
    }
    g_generation_ok = false;
    {
        bool ok = nt_game_debug_cell_start(&g_game, enemy_name, g_seed);
        if (ok && g_game.tiles && g_game.map_width && g_game.map_height) {
            g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
                g_game.tiles, g_game.map_width, g_game.map_height,
                (int16_t)current_area_id(), 1u, g_seed,
                g_floor_meta, sizeof(g_floor_meta),
                g_sub_kind, sizeof(g_sub_kind),
                g_sub_meta, sizeof(g_sub_meta));
        } else {
            g_world_tiles_ready = false;
        }
        nt_world_props_init(&g_world_props);
        if (ok && strcmp(enemy_name, "Trap") == 0 && g_world_tiles_ready) {
            /* Place a central 16x16 Wall at (sx=12, sy=12) with Trap on top to test H/V jets & grenade bounce */
            const int sx = 12, sy = 12;
            const size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
            NtWorldProp *tp = NULL;
            NtHandle h = nt_pool_alloc(&g_world_props.prop_pool, (void **)&tp);
            g_world_tiles.sub_kind[sidx] = NT_SUB_WALL;
            g_world_tiles.sub_meta[sidx] = NT_SUB_META_BOT_VIS_BIT;
            if (h.index != UINT16_MAX && tp) {
                memset(tp, 0, sizeof(*tp));
                tp->def = nt_prop_def_find("Trap");
                tp->x = (float)(sx * 16);
                tp->y = (float)(sy * 16);
                tp->xscale = 1;
                tp->trap_side = 1u;
                tp->trap_alarm = 20u;
                tp->trap_fire = 0u;
            }
            nt_game_set_world_callbacks(&g_game, NULL, world_cb_is_walkable, world_cb_is_wall, NULL);
        } else {
            nt_game_set_world_callbacks(&g_game, NULL, NULL, NULL, NULL);
        }
        return ok;
    }
}

static void step_debug_enemy(int direction)
{
    const unsigned total = (unsigned)nt_area1_enemy_count + 3u;
    if (!nt_area1_enemy_count) return;
    g_debug_enemy_cursor = (g_debug_enemy_cursor +
        total + (direction < 0 ? total - 1u : 1u)) % total;
    (void)begin_debug_enemy_cell();
}

static const int16_t k_debug_prop_areas[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 100, 101, 102, 103, 105, 106, 107
};

static bool begin_debug_props_room(void)
{
    const size_t area_count = sizeof(k_debug_prop_areas) / sizeof(k_debug_prop_areas[0]);
    const int area_before = current_area_id();
    int16_t target_area;
    size_t i;
    bool atlas_change, ok;
    g_debug_props_area_cursor %= (unsigned)area_count;
    target_area = k_debug_prop_areas[g_debug_props_area_cursor];
    for (i = 0; i < g_area_id_count; ++i) {
        if (g_area_ids[i] == target_area) { g_area_index = (int)i; break; }
    }
    if (i == g_area_id_count) return false;
    atlas_change = area_before != current_area_id();
    g_subarea = 1;
    g_transition_pending = false;
    g_loading_frames = 0;
    if (atlas_change || !g_sheet) {
        unload_area_atlas();
        load_area_atlas();
    }
    g_generation_ok = false;
    ok = nt_game_debug_props_room_start(&g_game, g_seed);
    if (ok && g_game.tiles && g_game.map_width && g_game.map_height) {
        g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
            g_game.tiles, g_game.map_width, g_game.map_height,
            target_area, 1u, g_seed,
            g_floor_meta, sizeof(g_floor_meta),
            g_sub_kind, sizeof(g_sub_kind),
            g_sub_meta, sizeof(g_sub_meta));
        (void)nt_world_props_populate_debug_area(&g_world_props,
            target_area, 96.0f, 128.0f, 352.0f);
    } else {
        g_world_tiles_ready = false;
        nt_world_props_init(&g_world_props);
    }
    nt_game_set_world_callbacks(&g_game, NULL, NULL, NULL, NULL);
    return ok;
}

static void step_debug_props_area(int direction)
{
    const unsigned area_count = (unsigned)(sizeof(k_debug_prop_areas) / sizeof(k_debug_prop_areas[0]));
    g_debug_props_area_cursor = (g_debug_props_area_cursor + area_count +
        (direction < 0 ? area_count - 1u : 1u)) % area_count;
    (void)begin_debug_props_room();
}

static void on_world_wall_destroy(void *user, float x, float y, float radius)
{
    (void)user;
    if (!g_world_tiles_ready || g_debug_map_mode) return;
    if (nt_world_tiles_destroy_radius(&g_world_tiles, g_tiles, x, y, radius,
        g_level_seed ^ (uint32_t)x ^ ((uint32_t)y << 16)) > 0u) {
        nt_world_props_on_terrain_destroyed(&g_world_props, x, y, radius,
            g_level_seed ^ (uint32_t)x);
    }
}

static bool world_cb_is_walkable(void *user, int sx, int sy)
{
    (void)user;
    if (!g_world_tiles_ready) return false;
    return nt_world_sub_is_walkable(&g_world_tiles, sx, sy);
}

static bool world_cb_is_wall(void *user, int sx, int sy)
{
    (void)user;
    if (!g_world_tiles_ready) return false;
    return nt_world_sub_is_wall(&g_world_tiles, sx, sy);
}

static float world_cb_floor_friction(void *user, float x, float y)
{
    (void)user;
    if (!g_world_tiles_ready) return 0.45f;
    return nt_world_tiles_floor_friction(&g_world_tiles, x, y);
}

static void regenerate_level(void)
{
    NtLevelGenConfig config;
    g_level_seed = nt_level_seed(g_seed, (int16_t)current_area_id(),
        (uint8_t)g_subarea, g_loops);
    config.width = MAP_W;
    config.height = MAP_H;
    config.area_id = (int16_t)current_area_id();
    config.subarea = (uint8_t)g_subarea;
    config.loops = g_loops;
    config.seed = g_level_seed;
    {
        unsigned retry;
        g_generation_ok = false;
        for (retry = 0; retry < 8u && !g_generation_ok; ++retry) {
            config.seed = nt_level_seed(g_seed + retry, (int16_t)current_area_id(),
                (uint8_t)g_subarea, g_loops);
            g_level_seed = config.seed;
            g_generation_ok = nt_levelgen_generate(&config,
                g_tiles, MAP_CELLS, g_candidate_flags, MAP_CELLS,
                g_makers, MAKER_CAPACITY, &g_level);
        }
    }
    if (!g_generation_ok) {
        memset(g_tiles, 0, sizeof(g_tiles));
        memset(g_candidate_flags, 0, sizeof(g_candidate_flags));
        g_world_tiles_ready = false;
        return;
    }
    g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
        g_tiles, MAP_W, MAP_H,
        (int16_t)current_area_id(), (uint8_t)g_subarea, g_level_seed,
        g_floor_meta, sizeof(g_floor_meta),
        g_sub_kind, sizeof(g_sub_kind),
        g_sub_meta, sizeof(g_sub_meta));
    {
        const NtAreaParams *ap = current_area_params();
        const uint8_t max_sub = (uint8_t)(ap ? ap->max_subarea : 1u);
        const float start_px = (float)g_level.start_x * 32.0f + 16.0f;
        const float start_py = (float)g_level.start_y * 32.0f + 16.0f;
        nt_world_props_populate(&g_world_props, &g_world_tiles,
            g_tiles, MAP_W, MAP_H, start_px, start_py,
            (int16_t)current_area_id(), (uint8_t)g_subarea, max_sub, g_level_seed);
        nt_world_props_populate_fixed_structures(&g_world_props,
            (int16_t)current_area_id(), (uint8_t)g_subarea, max_sub,
            start_px, start_py,
            g_level.struct_x0, g_level.struct_y0,
            g_level.struct_x1, g_level.struct_y1, g_level_seed);
    }
    if (g_game_ready) {
        nt_game_set_level(&g_game, g_tiles, MAP_W, MAP_H,
            g_level.start_x, g_level.start_y);
        nt_game_set_world_callbacks(&g_game, on_world_wall_destroy,
            world_cb_is_walkable, world_cb_is_wall, NULL);
        nt_game_set_floor_friction_cb(&g_game, world_cb_floor_friction);
        nt_game_reseed(&g_game, g_level_seed);
        {
            const NtAreaParams *area_params = current_area_params();
            const uint16_t max_sub = area_params ? area_params->max_subarea : 1u;
            (void)nt_game_spawn_level_chests(&g_game, g_candidate_flags, MAP_CELLS,
                (uint16_t)current_area_id(), (uint16_t)g_subarea,
                max_sub, (uint16_t)g_loops, g_level_seed ^ 0xC4E57u);
            /* Never overlap any chest with a world prop! */
            {
                size_t ci;
                for (ci = 0; ci < NT_GAME_PICKUP_CAPACITY; ++ci) {
                    if (g_game.pickup_used[ci] && g_game.pickup_storage[ci].active) {
                        nt_world_props_clear_near(&g_world_props,
                            g_game.pickup_storage[ci].x, g_game.pickup_storage[ci].y, 28.0f);
                    }
                }
            }
            /* Place 16x16 Wall under every Scrapyards Trap (scrPopProps.gml:21,27). */
            if (g_world_tiles_ready && current_area_id() == 3) {
                size_t ti;
                for (ti = 0; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                    const NtWorldProp *tp = &g_world_props.prop_storage[ti];
                    int sx, sy;
                    size_t sidx;
                    if (!g_world_props.prop_used[ti] || !tp->def || tp->dead) continue;
                    if (strcmp(tp->def->name, "Trap") != 0) continue;
                    sx = (int)floorf(tp->x / 16.0f);
                    sy = (int)floorf(tp->y / 16.0f);
                    if (sx <= 0 || sy <= 0 || sx + 1 >= (int)g_world_tiles.sub_width ||
                        sy + 1 >= (int)g_world_tiles.sub_height) continue;
                    sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    g_world_tiles.sub_kind[sidx] = NT_SUB_WALL;
                    g_world_tiles.sub_meta[sidx] = NT_SUB_META_BOT_VIS_BIT;
                }
            }
            (void)nt_game_spawn_area_population(&g_game, g_candidate_flags,
                MAP_CELLS, MAP_W, (int16_t)current_area_id(),
                (uint16_t)g_subarea, max_sub, (uint16_t)g_loops, g_level_seed);
        }
    }
}

static void unload_area_atlas(void)
{
    unsigned fi;
    for (fi = 0u; fi < 2u; ++fi) {
        if (g_fallback_sheets[fi]) C2D_SpriteSheetFree(g_fallback_sheets[fi]);
        g_fallback_sheets[fi] = NULL;
        g_fallback_area_ids[fi] = -1;
    }
    if (g_world_sheet) C2D_SpriteSheetFree(g_world_sheet);
    g_world_sheet = NULL;
    if (g_sheet) C2D_SpriteSheetFree(g_sheet);
    g_sheet = NULL;
    g_floor_ready = false;
    g_wall_ready = false;
    g_wall_top_ready = g_player_ready = false;
    g_bullet1_ready = g_bullet2_ready = false;
}

static C2D_SpriteSheet get_fallback_enemy_sheet(int area_id)
{
    unsigned fi, slot;
    const NtAreaAtlas *atlas;
    if (area_id == current_area_id()) return g_sheet;
    for (fi = 0u; fi < 2u; ++fi) {
        if (g_fallback_area_ids[fi] == area_id && g_fallback_sheets[fi])
            return g_fallback_sheets[fi];
    }
    atlas = nt_area_atlas_find(area_id);
    if (!atlas || !atlas->romfs_path) return NULL;
    slot = g_fallback_next_slot & 1u;
    g_fallback_next_slot = (g_fallback_next_slot + 1u) & 1u;
    if (g_fallback_sheets[slot]) {
        C2D_SpriteSheetFree(g_fallback_sheets[slot]);
        g_fallback_sheets[slot] = NULL;
    }
    g_fallback_sheets[slot] = C2D_SpriteSheetLoad(atlas->romfs_path);
    g_fallback_area_ids[slot] = g_fallback_sheets[slot] ? area_id : -1;
    if (g_fallback_sheets[slot]) {
        C2D_Image img = C2D_SpriteSheetGetImage(g_fallback_sheets[slot], 0);
        if (img.tex) C3D_TexSetFilter(img.tex, GPU_NEAREST, GPU_NEAREST);
    }
    return g_fallback_sheets[slot];
}

static C2D_SpriteSheet active_world_sheet(void)
{
    return g_world_sheet ? g_world_sheet : g_sheet;
}

static void load_area_atlas(void)
{
    const NtAreaAtlas *atlas = current_atlas();
    C2D_SpriteSheet wsheet;
    if (!atlas) return;
    g_sheet = C2D_SpriteSheetLoad(atlas->romfs_path);
    if (!g_sheet) return;
    if (atlas->world_romfs_path) {
        g_world_sheet = C2D_SpriteSheetLoad(atlas->world_romfs_path);
    }
    wsheet = active_world_sheet();
    C2D_SpriteFromSheet(&g_floor_sprite, wsheet, atlas->floor_frame);
    /* Nearest-neighbor filtering eliminates linear atlas texel bleed (black tile seams). */
    if (g_floor_sprite.image.tex)
        C3D_TexSetFilter(g_floor_sprite.image.tex, GPU_NEAREST, GPU_NEAREST);
    C2D_SpriteFromSheet(&g_wall_sprite, wsheet, atlas->wall_frame);
    C2D_SpriteFromSheet(&g_wall_top_sprite, wsheet, atlas->wall_top_frame);
    C2D_SpriteFromSheet(&g_player_sprite, g_sheet, atlas->player_frame);
    if (g_player_sprite.image.tex)
        C3D_TexSetFilter(g_player_sprite.image.tex, GPU_NEAREST, GPU_NEAREST);
    C2D_SpriteFromSheet(&g_bullet1_sprite, g_sheet, atlas->bullet1_frame);
    C2D_SpriteFromSheet(&g_bullet2_sprite, g_sheet, atlas->bullet2_frame);
    g_floor_ready = g_floor_sprite.image.subtex != NULL;
    g_wall_ready = g_wall_sprite.image.subtex != NULL;
    g_wall_top_ready = g_wall_top_sprite.image.subtex != NULL;
    g_player_ready = g_player_sprite.image.subtex != NULL;
    g_bullet1_ready = g_bullet1_sprite.image.subtex != NULL;
    g_bullet2_ready = g_bullet2_sprite.image.subtex != NULL;
}

static unsigned gallery_enemy_total(void)
{
    return (unsigned)nt_area1_enemy_count + 2u; /* + SnowBandit (area 5) + SnowBotRedCar (area 3) */
}

static void sync_gallery_area_atlas(void)
{
    size_t i;
    int target_area = 1;
    const int before = current_area_id();
    if (!g_area_id_count) return;
    if (g_gallery_section == 2u) {
        if (!nt_prop_def_count) return;
        g_gallery_prop %= (unsigned)nt_prop_def_count;
        target_area = nt_prop_defs[g_gallery_prop].primary_area_id;
    } else {
        const unsigned total = gallery_enemy_total();
        if (!total) return;
        g_gallery_enemy %= total;
        if (g_gallery_enemy == (unsigned)nt_area1_enemy_count)
            target_area = 5; /* SnowBandit (Bandit in area 5) */
        else if (g_gallery_enemy == (unsigned)nt_area1_enemy_count + 1u)
            target_area = 3; /* SnowBotRedCar (area 3) */
        else
            target_area = nt_area1_enemy_data[g_gallery_enemy].primary_area_id;
    }
    for (i = 0; i < g_area_id_count; ++i)
        if (g_area_ids[i] == target_area) { g_area_index = (int)i; break; }
    if (!g_sheet || before != current_area_id()) {
        unload_area_atlas();
        load_area_atlas();
    }
}

static void enter_sprite_gallery(void)
{
    if (g_gallery_area_saved || !g_area_id_count) return;
    g_gallery_saved_area_index = g_area_index;
    g_gallery_area_saved = true;
    sync_gallery_area_atlas();
}

static void leave_sprite_gallery(void)
{
    if (!g_gallery_area_saved) return;
    g_area_index = g_gallery_saved_area_index;
    g_gallery_area_saved = false;
    unload_area_atlas();
    load_area_atlas();
}

static void begin_area_change(int delta)
{
    const int from = current_area_id();
    g_area_index = (g_area_index + delta + (int)g_area_id_count) %
        (int)g_area_id_count;
    g_subarea = 1;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true; g_transition_load_atlas = true;
    g_transition_stage = 0; g_transition_from = from; g_transition_to = current_area_id();
}

static void reset_run_to_desert_l0(void)
{
    const int from = current_area_id();
    size_t i;
    g_loops = 0u;
    g_subarea = 1;
    for (i = 0; i < g_area_id_count; ++i)
        if (g_area_ids[i] == 1) { g_area_index = (int)i; break; }
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true;
    g_transition_load_atlas = (from != current_area_id());
    g_transition_stage = 0;
    g_transition_from = from;
    g_transition_to = current_area_id();
}

static void advance_world_after_portal(void)
{
    /* Follows objects/GameCont/Other_5.gml:56-135 (main + secret area routes + loop increment). */
    const int from = current_area_id();
    int target = 1;
    int next_sub = 1;
    size_t i;
    if (from == 0) { target = 1; next_sub = 1; }
    else if (from >= 1 && from < 7) { target = from + 1; next_sub = 1; }
    else if (from == 7) { target = 0; next_sub = 1; ++g_loops; }
    else if (from == 101 || from == 103) { target = 3; next_sub = 3; } /* Oasis/Mansion -> 3-3 */
    else if (from == 102) { target = 3; next_sub = 1; } /* Pizza Sewers -> 3-1 */
    else if (from == 104) { target = 5; next_sub = 1; } /* Cursed Caves -> 5-1 */
    else if (from == 105) { target = 5; next_sub = 3; } /* Jungle -> 5-3 */
    else if (from == 106) { target = 0; next_sub = 1; ++g_loops; }
    else { target = 1; next_sub = 1; }
    for (i = 0; i < g_area_id_count; ++i)
        if (g_area_ids[i] == target) { g_area_index = (int)i; break; }
    if (i == g_area_id_count) g_area_index = 0;
    g_subarea = next_sub;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true; g_transition_load_atlas = true;
    g_transition_stage = 0; g_transition_from = from;
    g_transition_to = current_area_id();
}

static void begin_level_reload(void)
{
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true; g_transition_load_atlas = false;
    g_transition_stage = 0; g_transition_from = current_area_id();
    g_transition_to = current_area_id();
}

static void transition_phase_log(const char *phase, u64 start)
{
    FILE *fp = fopen("sdmc:/nt3ds_log.txt", "a");
    if (fp) {
        const unsigned long us = (unsigned long)((svcGetSystemTick() - start) / CPU_TICKS_PER_USEC);
        fprintf(fp, "transition %d->%d phase=%s us=%lu\n",
            g_transition_from, g_transition_to, phase, us);
        fflush(fp);
        fclose(fp);
    }
}

static void diagnostic_checkpoint(const char *name)
{
    FILE *fp = fopen("sdmc:/nt3ds_log.txt", "a");
    if (fp) {
        fprintf(fp, "checkpoint=%s area=%d subarea=%d seed=%08lX\n",
            name, current_area_id(), g_subarea, (unsigned long)g_seed);
        fflush(fp);
        fclose(fp);
    }
}

static void advance_transition(void)
{
    u64 t;
    if (!g_transition_pending) return;
    if (g_transition_stage == 0u) {
        t = svcGetSystemTick(); nt_game_clear_transients(&g_game);
        transition_phase_log("clear-pools", t); ++g_transition_stage; return;
    }
    if (g_transition_stage == 1u) {
        if (g_transition_load_atlas) {
            t = svcGetSystemTick(); unload_area_atlas();
            transition_phase_log("unload-atlas", t);
        }
        ++g_transition_stage; return;
    }
    if (g_transition_stage == 2u) {
        if (g_transition_load_atlas) {
            t = svcGetSystemTick(); load_area_atlas();
            transition_phase_log("load-atlas", t);
        }
        ++g_transition_stage; return;
    }
    t = svcGetSystemTick(); regenerate_level();
    transition_phase_log("generate-level", t);
    g_transition_pending = false;
}

static void begin_subarea_change(int delta)
{
    const NtAreaParams *params = current_area_params();
    int next = g_subarea + delta;
    if (!params) return;
    if (next < 1) next = params->max_subarea;
    if (next > params->max_subarea) next = 1;
    if (next == g_subarea) return;
    g_subarea = next;
    begin_level_reload();
}

static void draw_tile_sprite(const C2D_Sprite *template, bool ready,
    float x, float y, u32 fallback)
{
    const float tile_pixels = TILE_SIZE * NT_WORLD_SCALE;
    if (ready && template->image.subtex) {
        C2D_Sprite sprite = *template;
        float sw = (float)sprite.image.subtex->width;
        float sh = (float)sprite.image.subtex->height;
        C2D_SpriteSetPos(&sprite, x, y);
        C2D_SpriteSetScale(&sprite, tile_pixels / sw, tile_pixels / sh);
        C2D_DrawSprite(&sprite);
    } else {
        C2D_DrawRectSolid(x, y, 0.1f, tile_pixels, tile_pixels, fallback);
    }
}

static void draw_sheet_frame_at(unsigned frame_idx, float x, float y,
    float draw_w, float draw_h, u32 fallback)
{
    C2D_SpriteSheet wsheet = active_world_sheet();
    if (wsheet && frame_idx < C2D_SpriteSheetCount(wsheet)) {
        C2D_Sprite sprite;
        C2D_SpriteFromSheet(&sprite, wsheet, frame_idx);
        if (sprite.image.subtex && sprite.image.subtex->width && sprite.image.subtex->height) {
            C2D_SpriteSetPos(&sprite, x, y);
            C2D_SpriteSetScale(&sprite,
                draw_w / (float)sprite.image.subtex->width,
                draw_h / (float)sprite.image.subtex->height);
            C2D_DrawSprite(&sprite);
            ++g_sprites_drawn_frame;
            return;
        }
    }
    if (fallback) {
        C2D_DrawRectSolid(x, y, 0.1f, draw_w, draw_h, fallback);
    }
}

static void draw_sheet_frame_native(unsigned frame_idx, float x, float y)
{
    C2D_SpriteSheet wsheet = active_world_sheet();
    if (wsheet && frame_idx < C2D_SpriteSheetCount(wsheet)) {
        C2D_Sprite sprite;
        C2D_SpriteFromSheet(&sprite, wsheet, frame_idx);
        if (sprite.image.subtex && sprite.image.subtex->width && sprite.image.subtex->height) {
            C2D_SpriteSetPos(&sprite, x, y);
            C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
            C2D_DrawSprite(&sprite);
            ++g_sprites_drawn_frame;
        }
    }
}

static void draw_wall_outline_cropped(unsigned frame_idx, NtWallOutlineRect rc,
    float x, float y)
{
    C2D_SpriteSheet wsheet = active_world_sheet();
    C2D_Image img;
    Tex3DS_SubTexture crop;
    const Tex3DS_SubTexture *base;
    float fx0, fx1, fy0, fy1;
    if (!wsheet || frame_idx >= C2D_SpriteSheetCount(wsheet)) return;
    img = C2D_SpriteSheetGetImage(wsheet, frame_idx);
    base = img.subtex;
    if (!img.tex || !base || !base->width || !base->height) return;
    fx0 = (float)rc.l / (float)base->width;
    fx1 = (float)(rc.l + rc.w) / (float)base->width;
    fy0 = (float)rc.r / (float)base->height;
    fy1 = (float)(rc.r + rc.h) / (float)base->height;
    crop.width = rc.w;
    crop.height = rc.h;
    crop.left = base->left + (base->right - base->left) * fx0;
    crop.right = base->left + (base->right - base->left) * fx1;
    crop.top = base->top + (base->bottom - base->top) * fy0;
    crop.bottom = base->top + (base->bottom - base->top) * fy1;
    img.subtex = &crop;
    /* Depth 0.0f matches C2D_DrawSprite so TopSmall & WallTop mask WallOut in strict GML painter's order! */
    C2D_DrawImageAt(img, x, y, 0.0f, NULL, NT_WORLD_SCALE, NT_WORLD_SCALE);
    ++g_sprites_drawn_frame;
}

static void draw_player_weapon(float sx, float sy, float angle,
    const NtAreaAtlas *atlas)
{
    const NtWeaponData *weapon = nt_game_current_weapon(&g_game);
    const float recoil = g_game.weapon_recoil * NT_WORLD_SCALE;
    unsigned frame = atlas->revolver_frame;
    int16_t ox = atlas->revolver_origin_x, oy = atlas->revolver_origin_y;
    C2D_Sprite gun;
    sx -= cosf(angle * 0.01745329252f) * recoil;
    sy += sinf(angle * 0.01745329252f) * recoil;
    if (weapon && weapon->id == 4u) {
        frame = atlas->machinegun_frame;
        ox = atlas->machinegun_origin_x; oy = atlas->machinegun_origin_y;
    } else if (weapon && weapon->id == 5u) {
        frame = atlas->shotgun_frame;
        ox = atlas->shotgun_origin_x; oy = atlas->shotgun_origin_y;
    } else if (weapon && weapon->id == 6u) {
        frame = atlas->crossbow_frame; ox = atlas->crossbow_origin_x; oy = atlas->crossbow_origin_y;
    } else if (weapon && weapon->id == 7u) {
        frame = atlas->grenade_launcher_frame; ox = atlas->grenade_launcher_origin_x; oy = atlas->grenade_launcher_origin_y;
    } else if (weapon && weapon->id == 34u) {
        frame = atlas->plasma_gun_frame; ox = atlas->plasma_gun_origin_x; oy = atlas->plasma_gun_origin_y;
    } else if (weapon && weapon->id == 13u) {
        frame = atlas->shovel_frame; ox = atlas->shovel_origin_x; oy = atlas->shovel_origin_y;
    }
    float norm = fmodf(angle, 360.0f);
    if (norm < 0.0f) norm += 360.0f;
    C2D_SpriteFromSheet(&gun, g_sheet, frame);
    C2D_SpriteSetCenter(&gun, gun.image.subtex->width ?
        (float)ox / gun.image.subtex->width : 0.5f,
        gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
    /* C2D_SpriteSetCenter already aligns (ox, oy) to (sx, sy); do not double-subtract! */
    C2D_SpriteSetPos(&gun, sx, sy);
    if (weapon && weapon->id == 13u) {
        /* Player/Draw_0.gml:29-31,108-111: melee uses wepflip & +-120 deg wepangle! */
        const float melee_ang = norm + (g_game.player_melee_flip < 0 ? -120.0f : 120.0f);
        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE,
            g_game.player_melee_flip < 0 ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&gun, -melee_ang * 0.01745329252f);
    } else {
        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE,
            norm > 90.0f && norm < 270.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&gun, -norm * 0.01745329252f);
    }
    C2D_DrawSprite(&gun);
}

static bool draw_enemy_sprite(const char *name, NtGameDrawState state,
    float sx, float sy, float angle, float image_index)
{
    C2D_SpriteSheet sheet = g_sheet;
    const NtEnemyAtlasSprite *entry = nt_area_enemy_sprite_find(current_area_id(), name);
    unsigned frame = 0, count = 0;
    int origin_x = 0, origin_y = 0;
    C2D_Sprite sprite;
    if (!entry) entry = nt_area_mimic_sprite_find(current_area_id(), name);
    if (!entry && name) {
        /* Universal cross-area enemy sprite fallback (e.g. Cocoon->Gator, SnowBotRedCar, Loop spawns):
           load primary area's atlas into the 2-slot cache so NO enemy ever draws as a circle! */
        if (strcmp(name, "SnowBotRedCar") == 0) {
            entry = nt_area_enemy_sprite_find(3, name);
            if (entry) sheet = get_fallback_enemy_sheet(3);
        } else {
            size_t ei;
            for (ei = 0; ei < nt_area1_enemy_count; ++ei) {
                if (strcmp(nt_area1_enemy_data[ei].name, name) == 0) {
                    const int pa = nt_area1_enemy_data[ei].primary_area_id;
                    entry = nt_area_enemy_sprite_find(pa, name);
                    if (entry) sheet = get_fallback_enemy_sheet(pa);
                    break;
                }
            }
        }
    }
    if (!entry || !sheet) return false;
    switch (state) {
    case NT_GAME_STATE_WALK: frame = entry->walk_frame; count = entry->walk_count; origin_x = entry->walk_origin_x; origin_y = entry->walk_origin_y; break;
    case NT_GAME_STATE_HURT: frame = entry->hurt_frame; count = entry->hurt_count; origin_x = entry->hurt_origin_x; origin_y = entry->hurt_origin_y; break;
    case NT_GAME_STATE_DEAD: frame = entry->dead_frame; count = entry->dead_count; origin_x = entry->dead_origin_x; origin_y = entry->dead_origin_y; break;
    case NT_GAME_STATE_FIRE: frame = entry->fire_frame; count = entry->fire_count; origin_x = entry->fire_origin_x; origin_y = entry->fire_origin_y; break;
    case NT_GAME_STATE_TELL: frame = entry->tell_frame; count = entry->tell_count; origin_x = entry->tell_origin_x; origin_y = entry->tell_origin_y; break;
    default: frame = entry->idle_frame; count = entry->idle_count; origin_x = entry->idle_origin_x; origin_y = entry->idle_origin_y; break;
    }
    /* Several GML enemies and props (SnowMan, WaterMine, Bandit, MeleeBandit) omit
       walk/fire/tell frames and keep idle/walk instead. Never fall back to a circle dot! */
    if (!count) {
        if (state == NT_GAME_STATE_FIRE && entry->walk_count) {
            frame = entry->walk_frame; count = entry->walk_count;
            origin_x = entry->walk_origin_x; origin_y = entry->walk_origin_y;
        } else {
            frame = entry->idle_frame; count = entry->idle_count;
            origin_x = entry->idle_origin_x; origin_y = entry->idle_origin_y;
        }
    }
    if (!count) return false;
    if (state == NT_GAME_STATE_DEAD) {
        unsigned dead_frame = (unsigned)image_index;
        if (dead_frame >= count) dead_frame = count - 1u;
        frame += dead_frame; /* Corpse/Other_7.gml:1-3 freezes on the last frame. */
    } else {
        frame += (unsigned)image_index % count; /* objects/enemy/Create_0.gml:3 */
    }
    C2D_SpriteFromSheet(&sprite, sheet, frame);
    if (!sprite.image.subtex) return false;
    if (angle >= 500.0f) {
        /* Grunt / EliteGrunt combat roll rotation (encoded as 1000.0f + body_angle). */
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, sx, sy);
        C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sprite, -(angle - 1000.0f) * 0.01745329252f);
    } else {
        C2D_SpriteSetCenter(&sprite,
            sprite.image.subtex->width ? (float)origin_x / sprite.image.subtex->width : 0.5f,
            sprite.image.subtex->height ? (float)origin_y / sprite.image.subtex->height : 0.5f);
        C2D_SpriteSetPos(&sprite, sx, sy);
        C2D_SpriteSetScale(&sprite,
            angle > 90.0f && angle < 270.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE,
            NT_WORLD_SCALE);
    }
    C2D_DrawSprite(&sprite);
    return true;
}

static void render_animation_gallery(void)
{
    static const char *enemy_states[] = {"idle", "walk", "hurt", "dead", "fire", "tell"};
    static const char *char_states[] = {"idle", "walk", "hurt", "dead"};
    static const char *prop_states_es[] = {"normal", "golpeado", "destruido"};
    static const char *prop_states_en[] = {"normal", "hurt", "destroyed"};
    C2D_Text text;
    char line[128];
    C2D_TargetClear(g_top, C2D_Color32(13, 20, 30, 255));
    C2D_SceneBegin(g_top);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer,
        g_gallery_section == 0u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: ENEMIGOS (L/R: Seccion)" : "GALLERY: ENEMIES (L/R: Section)") :
        g_gallery_section == 1u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: PERSONAJES (L/R: Seccion)" : "GALLERY: CHARACTERS (L/R: Section)") :
            (g_language == NT_LANGUAGE_ES ? "GALERIA: PROPS (L/R: Seccion)" : "GALLERY: PROPS (L/R: Section)"));
    C2D_DrawText(&text, C2D_WithColor, 12, 12, 0.5f, 0.54f, 0.54f,
        C2D_Color32(255, 245, 210, 255));
    if (g_gallery_section == 2u && nt_prop_def_count) {
        const NtPropDef *pd = &nt_prop_defs[g_gallery_prop % nt_prop_def_count];
        const NtPropAtlasSprite *pspr = nt_area_prop_sprite_find(current_area_id(), pd->name);
        C2D_SpriteSheet wsheet = active_world_sheet();
        unsigned atlas_start = 0u, count = 0u, frame = 0u;
        int origin_x = 0, origin_y = 0;
        const unsigned st = g_gallery_state % 3u;
        const char *st_label = (g_language == NT_LANGUAGE_ES) ? prop_states_es[st] : prop_states_en[st];
        if (pspr) {
            if (st == 1u) { atlas_start = pspr->hurt_frame; count = pspr->hurt_count; origin_x = pspr->hurt_origin_x; origin_y = pspr->hurt_origin_y; }
            else if (st == 2u) { atlas_start = pspr->dead_frame; count = pspr->dead_count; origin_x = pspr->dead_origin_x; origin_y = pspr->dead_origin_y; }
            else { atlas_start = pspr->idle_frame; count = pspr->idle_count; origin_x = pspr->idle_origin_x; origin_y = pspr->idle_origin_y; }
        }
        if (wsheet && count && atlas_start < C2D_SpriteSheetCount(wsheet)) {
            C2D_Sprite sprite;
            frame = (unsigned)g_enemy_anim_accum % count;
            C2D_SpriteFromSheet(&sprite, wsheet, atlas_start + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetPos(&sprite, 200.0f - origin_x * 2.0f, 116.0f - origin_y * 2.0f);
                C2D_SpriteSetScale(&sprite, 2.0f, 2.0f);
                C2D_DrawSprite(&sprite);
            }
        }
        snprintf(line, sizeof(line), "%u/%u %s (%s %u/%u)",
            (unsigned)(g_gallery_prop % nt_prop_def_count) + 1u,
            (unsigned)nt_prop_def_count, pd->name, st_label,
            count ? frame + 1u : 0u, count);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 10, 178, 0.5f, 0.46f, 0.46f,
            C2D_Color32(235, 242, 250, 255));
        if (pd->destructible) {
            snprintf(line, sizeof(line), "%s (HP %ld)",
                g_language == NT_LANGUAGE_ES ? "Destructible" : "Destructible",
                (long)pd->max_hp);
        } else {
            snprintf(line, sizeof(line), "%s",
                g_language == NT_LANGUAGE_ES ? "No destructible" : "Indestructible");
        }
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 10, 198, 0.5f, 0.46f, 0.46f,
            pd->destructible ? C2D_Color32(160, 235, 170, 255) : C2D_Color32(245, 185, 130, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ?
                "L/R seccion | Izq/Der prop | Arr/Abj estado" :
                "L/R section | Left/Right prop | Up/Down state");
        C2D_DrawText(&text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
            C2D_Color32(175, 205, 225, 255));
    } else if (g_gallery_section == 1u) {
        const NtPlayableCharacter *ch = &nt_playable_characters[
            g_gallery_char % nt_playable_character_count];
        const NtCharacterAtlasSprite *cspr = nt_character_sprite_find(ch->race_id);
        unsigned atlas_start = 0u, count = 0u, frame = 0u;
        int origin_x = 0, origin_y = 0;
        const unsigned st = g_gallery_state % 4u;
        if (cspr) {
            switch (st) {
            case 1u: atlas_start = cspr->walk_frame; count = cspr->walk_count; origin_x = cspr->walk_origin_x; origin_y = cspr->walk_origin_y; break;
            case 2u: atlas_start = cspr->hurt_frame; count = cspr->hurt_count; origin_x = cspr->hurt_origin_x; origin_y = cspr->hurt_origin_y; break;
            case 3u: atlas_start = cspr->dead_frame; count = cspr->dead_count; origin_x = cspr->dead_origin_x; origin_y = cspr->dead_origin_y; break;
            default: atlas_start = cspr->idle_frame; count = cspr->idle_count; origin_x = cspr->idle_origin_x; origin_y = cspr->idle_origin_y; break;
            }
        }
        if (g_char_sheet && count) {
            C2D_Sprite sprite;
            frame = (unsigned)g_enemy_anim_accum % count;
            C2D_SpriteFromSheet(&sprite, g_char_sheet, atlas_start + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetPos(&sprite, 200.0f - origin_x * 2.0f,
                    116.0f - origin_y * 2.0f);
                C2D_SpriteSetScale(&sprite, 2.0f, 2.0f);
                C2D_DrawSprite(&sprite);
            }
        }
        snprintf(line, sizeof(line), "%u/%u %s  %s  frame %u/%u",
            (unsigned)(g_gallery_char % nt_playable_character_count) + 1u,
            (unsigned)nt_playable_character_count, ch->name, char_states[st],
            count ? frame + 1u : 0u, count);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 10, 196, 0.5f, 0.48f, 0.48f,
            C2D_Color32(235, 242, 250, 255));
        C2D_TextBufClear(g_text_buffer);
        snprintf(line, sizeof(line), "Origin %d,%d  |  L/R section  Left/Right char  Up/Down state",
            origin_x, origin_y);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
            C2D_Color32(175, 205, 225, 255));
    } else {
        const NtEnemyAtlasSprite *entry = NULL;
        const char *display_name = NULL;
        unsigned frame = 0, count = 0, atlas_start = 0;
        int origin_x = 0, origin_y = 0;
        const char *state_name = enemy_states[g_gallery_state % 6u];
        if (g_sheet && nt_area1_enemy_count) {
            const unsigned idx = g_gallery_enemy % gallery_enemy_total();
            if (idx == (unsigned)nt_area1_enemy_count) {
                entry = nt_area_enemy_sprite_find(5, "Bandit");
                display_name = "SnowBandit";
            } else if (idx == (unsigned)nt_area1_enemy_count + 1u) {
                entry = nt_area_enemy_sprite_find(3, "SnowBotRedCar");
                display_name = "SnowBotRedCar";
            } else {
                const NtEnemyData *ed = &nt_area1_enemy_data[idx];
                entry = nt_area_enemy_sprite_find(current_area_id(), ed->name);
                if (!entry) entry = nt_area_mimic_sprite_find(current_area_id(), ed->name);
                display_name = ed->name;
            }
        }
        if (!entry) {
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&text, g_text_buffer, "No enemy atlas loaded");
            C2D_DrawText(&text, C2D_WithColor, 20, 100, 0.5f, 0.55f, 0.55f,
                C2D_Color32(235, 242, 250, 255));
        } else {
            switch (g_gallery_state % 6u) {
            case 1: atlas_start = entry->walk_frame; count = entry->walk_count; origin_x = entry->walk_origin_x; origin_y = entry->walk_origin_y; break;
            case 2: atlas_start = entry->hurt_frame; count = entry->hurt_count; origin_x = entry->hurt_origin_x; origin_y = entry->hurt_origin_y; break;
            case 3: atlas_start = entry->dead_frame; count = entry->dead_count; origin_x = entry->dead_origin_x; origin_y = entry->dead_origin_y; break;
            case 4: atlas_start = entry->fire_frame; count = entry->fire_count; origin_x = entry->fire_origin_x; origin_y = entry->fire_origin_y; break;
            case 5: atlas_start = entry->tell_frame; count = entry->tell_count; origin_x = entry->tell_origin_x; origin_y = entry->tell_origin_y; break;
            default: atlas_start = entry->idle_frame; count = entry->idle_count; origin_x = entry->idle_origin_x; origin_y = entry->idle_origin_y; break;
            }
            if (count) {
                frame = (unsigned)g_enemy_anim_accum % count;
                C2D_Sprite sprite;
                C2D_SpriteFromSheet(&sprite, g_sheet, atlas_start + frame);
                if (sprite.image.subtex) {
                    C2D_SpriteSetPos(&sprite, 200.0f - origin_x * 2.0f,
                        116.0f - origin_y * 2.0f);
                    C2D_SpriteSetScale(&sprite, 2.0f, 2.0f);
                    C2D_DrawSprite(&sprite);
                }
            }
            snprintf(line, sizeof(line), "%s  %s  frame %u/%u  atlas %u  speed 0.4/tick",
                display_name ? display_name : entry->name, state_name, count ? frame + 1u : 0u, count, atlas_start);
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&text, g_text_buffer, line);
            C2D_DrawText(&text, C2D_WithColor, 10, 196, 0.5f, 0.48f, 0.48f,
                C2D_Color32(235, 242, 250, 255));
            C2D_TextBufClear(g_text_buffer);
            snprintf(line, sizeof(line), "Origin %d,%d  |  L/R section  Left/Right enemy  Up/Down state",
                origin_x, origin_y);
            C2D_TextParse(&text, g_text_buffer, line);
            C2D_DrawText(&text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
                C2D_Color32(175, 205, 225, 255));
        }
    }
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer,
        g_language == NT_LANGUAGE_ES ? "B volver al menu" : "B back to menu");
    C2D_DrawText(&text, C2D_WithColor, 12, 34, 0.5f, 0.48f, 0.48f,
        C2D_Color32(170, 220, 180, 255));
}

static void draw_game_entity(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    const DrawContext *context = (const DrawContext *)user;
    float sx = x * NT_WORLD_SCALE - context->camera_x;
    float sy = y * NT_WORLD_SCALE - context->camera_y;
    const C2D_Sprite *source = NULL;
    bool ready = false;
    switch (kind) {
    case NT_GAME_DRAW_DEBUG_DUMMY:
        C2D_DrawCircleSolid(sx, sy, 0.2f, 12.0f * NT_WORLD_SCALE,
            C2D_Color32(195, 54, 55, 255));
        C2D_DrawCircleSolid(sx, sy, 0.3f, 7.0f * NT_WORLD_SCALE,
            C2D_Color32(238, 220, 182, 255));
        C2D_DrawCircleSolid(sx, sy, 0.4f, 2.5f * NT_WORLD_SCALE,
            C2D_Color32(195, 54, 55, 255));
        return;
    case NT_GAME_DRAW_PORTAL:
        {
            const NtAreaAtlas *atlas = current_atlas();
            unsigned base = 0u, count = 0u, frame = (unsigned)floorf(angle);
            C2D_Sprite portal;
            if (atlas && state == NT_GAME_STATE_FIRE) {
                base = atlas->portal_spawn_frame; count = atlas->portal_spawn_count;
            } else if (atlas && state == NT_GAME_STATE_FADE) {
                base = atlas->portal_disappear_frame; count = atlas->portal_disappear_count;
            } else if (atlas) {
                base = atlas->portal_idle_frame; count = atlas->portal_idle_count;
            }
            if (atlas && g_sheet && count) {
                if (frame >= count) frame = count - 1u;
                C2D_SpriteFromSheet(&portal, g_sheet, base + frame);
                if (portal.image.subtex) {
                    C2D_SpriteSetPos(&portal,
                        sx - portal.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                        sy - portal.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                    C2D_SpriteSetScale(&portal, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&portal);
                    return;
                }
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 13.0f,
            state == NT_GAME_STATE_FADE ? C2D_Color32(245, 230, 255, 100) :
            C2D_Color32(180, 90, 255, 220));
        C2D_DrawCircleSolid(sx, sy, 0.3f, 8.0f, C2D_Color32(20, 10, 38, 255));
        return;
    case NT_GAME_DRAW_ENEMY:
    case NT_GAME_DRAW_CORPSE:
        if (!draw_enemy_sprite(name, state, sx, sy, angle, image_index)) {
            const NtAreaAtlas *atlas = current_atlas();
            unsigned frame = 0u, count = 0u;
            if (atlas && name && strcmp(name, "Mimic") == 0) { frame = atlas->mimic_frame; count = atlas->mimic_count; }
            else if (atlas && name && strcmp(name, "WepMimic") == 0) { frame = atlas->wep_mimic_frame; count = atlas->wep_mimic_count; }
            else if (atlas && name && strcmp(name, "SuperMimic") == 0) { frame = atlas->super_mimic_frame; count = atlas->super_mimic_count; }
            if (atlas && g_sheet && count) {
                C2D_Sprite sprite;
                C2D_SpriteFromSheet(&sprite, g_sheet, frame + (unsigned)floorf(image_index) % count);
                if (sprite.image.subtex) {
                    C2D_SpriteSetPos(&sprite, sx - sprite.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                        sy - sprite.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                    C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&sprite);
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 5.0f, C2D_Color32(190, 160, 80, 255));
        }
        return;
    case NT_GAME_DRAW_ENEMY_WEAPON:
        {
            const NtAreaAtlas *atlas = current_atlas();
            unsigned frame = 0u, count = 0u;
            int origin_x = 0, origin_y = 0;
            C2D_Sprite sprite;
            if (atlas && g_sheet && name) {
                if (strcmp(name, "sprBanditGun") == 0) { frame = atlas->bandit_gun_frame; count = atlas->bandit_gun_count; origin_x = atlas->bandit_gun_origin_x; origin_y = atlas->bandit_gun_origin_y; }
                else if (strcmp(name, "sprSniperGun") == 0) { frame = atlas->sniper_gun_frame; count = atlas->sniper_gun_count; origin_x = atlas->sniper_gun_origin_x; origin_y = atlas->sniper_gun_origin_y; }
                else if (strcmp(name, "sprPipe") == 0) { frame = atlas->melee_weapon_frame; count = atlas->melee_weapon_count; origin_x = atlas->melee_weapon_origin_x; origin_y = atlas->melee_weapon_origin_y; }
                else if (strcmp(name, "sprAssassinNotice") == 0) { frame = atlas->melee_warning_frame; count = atlas->melee_warning_count; }
                else if (strcmp(name, "sprShotgun") == 0) { frame = atlas->shotgun_frame; count = atlas->shotgun_count; origin_x = atlas->shotgun_origin_x; origin_y = atlas->shotgun_origin_y; }
                else if (strcmp(name, "sprBuffGatorFlakCannon") == 0) { frame = atlas->flak_cannon_frame; count = atlas->flak_cannon_count; origin_x = atlas->flak_cannon_origin_x; origin_y = atlas->flak_cannon_origin_y; }
                else if (strcmp(name, "sprRavenGun") == 0) { frame = atlas->raven_gun_frame; count = atlas->raven_gun_count; origin_x = atlas->raven_gun_origin_x; origin_y = atlas->raven_gun_origin_y; }
                else if (strcmp(name, "sprPopoGun") == 0) { frame = atlas->popo_gun_frame; count = atlas->popo_gun_count; origin_x = atlas->popo_gun_origin_x; origin_y = atlas->popo_gun_origin_y; }
                else if (strcmp(name, "sprElitePopoGun") == 0) { frame = atlas->elite_popo_gun_frame; count = atlas->elite_popo_gun_count; origin_x = atlas->elite_popo_gun_origin_x; origin_y = atlas->elite_popo_gun_origin_y; }
                else if (strcmp(name, "sprPopoSlugger") == 0) { frame = atlas->popo_slugger_frame; count = atlas->popo_slugger_count; origin_x = atlas->popo_slugger_origin_x; origin_y = atlas->popo_slugger_origin_y; }
                else if (strcmp(name, "sprEnergyBaton") == 0) { frame = atlas->energy_baton_frame; count = atlas->energy_baton_count; origin_x = atlas->energy_baton_origin_x; origin_y = atlas->energy_baton_origin_y; }
                else if (strcmp(name, "sprPopoHeavyGun") == 0) { frame = atlas->popo_heavy_gun_frame; count = atlas->popo_heavy_gun_count; origin_x = atlas->popo_heavy_gun_origin_x; origin_y = atlas->popo_heavy_gun_origin_y; }
                else if (strcmp(name, "sprPopoPlasmaMinigun") == 0) { frame = atlas->popo_plasma_minigun_frame; count = atlas->popo_plasma_minigun_count; origin_x = atlas->popo_plasma_minigun_origin_x; origin_y = atlas->popo_plasma_minigun_origin_y; }
                else if (strcmp(name, "sprJungleBanditGun") == 0) { frame = atlas->jungle_bandit_gun_frame; count = atlas->jungle_bandit_gun_count; origin_x = atlas->jungle_bandit_gun_origin_x; origin_y = atlas->jungle_bandit_gun_origin_y; }
                else if (strcmp(name, "sprMolefishGun") == 0) { frame = atlas->molefish_gun_frame; count = atlas->molefish_gun_count; origin_x = atlas->molefish_gun_origin_x; origin_y = atlas->molefish_gun_origin_y; }
                else if (strcmp(name, "sprMolesargeGun") == 0) { frame = atlas->molesarge_gun_frame; count = atlas->molesarge_gun_count; origin_x = atlas->molesarge_gun_origin_x; origin_y = atlas->molesarge_gun_origin_y; }
                else if (strcmp(name, "sprNecrogun") == 0) { frame = atlas->necro_gun_frame; count = atlas->necro_gun_count; origin_x = atlas->necro_gun_origin_x; origin_y = atlas->necro_gun_origin_y; }
                else if (strcmp(name, "sprPopoFreakGun") == 0) { frame = atlas->popo_freak_gun_frame; count = atlas->popo_freak_gun_count; origin_x = atlas->popo_freak_gun_origin_x; origin_y = atlas->popo_freak_gun_origin_y; }
                if (count) {
                    C2D_SpriteFromSheet(&sprite, g_sheet,
                        frame + (strcmp(name, "sprAssassinNotice") == 0 ?
                            (unsigned)floorf((10.0f - fminf(image_index, 10.0f)) * 0.4f) % count : 0u));
                    if (sprite.image.subtex) {
                        C2D_SpriteSetCenter(&sprite,
                            sprite.image.subtex->width ? (float)origin_x / sprite.image.subtex->width : 0.5f,
                            sprite.image.subtex->height ? (float)origin_y / sprite.image.subtex->height : 0.5f);
                        C2D_SpriteSetPos(&sprite, sx, sy);
                        {
                            const bool is_melee_wep = strcmp(name, "sprPipe") == 0 ||
                                strcmp(name, "sprEnergyBaton") == 0;
                            float norm = fmodf(angle, 360.0f);
                            bool flip_y;
                            if (norm < 0.0f) norm += 360.0f;
                            flip_y = is_melee_wep ? (image_index < 0.0f) :
                                (norm > 90.0f && norm < 270.0f);
                            C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE,
                                flip_y ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                        }
                        if (strcmp(name, "sprAssassinNotice") != 0)
                            C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
                        C2D_DrawSprite(&sprite);
                        return;
                    }
                }
            }
            const float dx = cosf(angle * 0.01745329252f) * 15.0f;
            const float dy = -sinf(angle * 0.01745329252f) * 15.0f;
            /* Visible fallback if the atlas entry is unavailable. */
            C2D_DrawLine(sx, sy, C2D_Color32(225, 215, 190, 255), sx + dx, sy + dy,
                image_index > 0.0f ? C2D_Color32(255, 90, 70, 255) : C2D_Color32(130, 130, 145, 255),
                3.0f, 0.45f);
            return;
        }
    case NT_GAME_DRAW_ENEMY_SIGHT:
        {
            const float dx = cosf(angle * 0.01745329252f) * image_index * NT_WORLD_SCALE;
            const float dy = -sinf(angle * 0.01745329252f) * image_index * NT_WORLD_SCALE;
            C2D_DrawLine(sx, sy, C2D_Color32(245, 45, 45, 210), sx + dx, sy + dy,
                C2D_Color32(245, 45, 45, 30), 1.5f, 0.44f);
            return;
        }
    case NT_GAME_DRAW_ENEMY_EXPLOSION:
        {
            const NtAreaAtlas *atlas = current_atlas();
            C2D_Sprite sprite;
            if (atlas && g_sheet && atlas->sniper_explosion_count) {
                unsigned frame = (unsigned)floorf(angle * 9.2f);
                if (frame >= atlas->sniper_explosion_count) frame = atlas->sniper_explosion_count - 1u;
                C2D_SpriteFromSheet(&sprite, g_sheet, atlas->sniper_explosion_frame + frame);
                if (sprite.image.subtex) {
                    C2D_SpriteSetPos(&sprite, sx - sprite.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                        sy - sprite.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                    C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&sprite);
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.3f, (4.0f + image_index * 12.0f) * NT_WORLD_SCALE,
                C2D_Color32(255, 150, 45, 180));
            C2D_DrawCircleSolid(sx, sy, 0.4f, (2.0f + image_index * 5.0f) * NT_WORLD_SCALE,
                C2D_Color32(255, 235, 170, 230));
        }
        return;
    case NT_GAME_DRAW_PLASMA_IMPACT:
        {
            const NtAreaAtlas *atlas = current_atlas();
            C2D_Sprite sprite;
            if (atlas && g_sheet && atlas->plasma_impact_count) {
                unsigned frame = (unsigned)floorf(image_index);
                if (frame >= atlas->plasma_impact_count) frame = atlas->plasma_impact_count - 1u;
                C2D_SpriteFromSheet(&sprite, g_sheet, atlas->plasma_impact_frame + frame);
                if (sprite.image.subtex) {
                    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sprite, sx, sy);
                    C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&sprite);
                    return;
                }
            }
            /* The visible fallback is also recorded by the asset pipeline. */
            C2D_DrawCircleSolid(sx, sy, 0.35f, 10.0f * NT_WORLD_SCALE,
                C2D_Color32(90, 235, 230, 200));
        }
        return;
    case NT_GAME_DRAW_ENEMY_SLASH:
        {
            const NtAreaAtlas *atlas = current_atlas();
            C2D_Sprite slash;
            if (atlas && g_sheet) {
                const unsigned frame = atlas->slash_projectile_count ?
                    (unsigned)floorf(image_index) % atlas->slash_projectile_count : 0u;
                C2D_SpriteFromSheet(&slash, g_sheet, atlas->slash_projectile_frame + frame);
                if (slash.image.subtex) {
                    C2D_SpriteSetCenter(&slash, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&slash, sx, sy);
                    C2D_SpriteSetScale(&slash, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&slash, -angle * 0.01745329252f);
                    C2D_DrawSprite(&slash);
                    return;
                }
            }
            C2D_DrawLine(sx - 5.0f, sy - 5.0f, C2D_Color32(255, 235, 205, 230),
                sx + 5.0f, sy + 5.0f, C2D_Color32(255, 120, 80, 60), 4.0f, 0.42f);
        }
        return;
    case NT_GAME_DRAW_FLOOR_EXPLOSION:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->exploder_explo_count) {
                C2D_Sprite ex;
                unsigned frame = (unsigned)floorf(angle * (float)atlas->exploder_explo_count);
                if (frame >= atlas->exploder_explo_count) frame = atlas->exploder_explo_count - 1u;
                C2D_SpriteFromSheet(&ex, g_sheet, atlas->exploder_explo_frame + frame);
                if (ex.image.subtex) {
                    C2D_SpriteSetCenter(&ex, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&ex, sx, sy);
                    C2D_SpriteSetScale(&ex, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&ex);
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.35f, 3.0f + angle * 8.0f,
                C2D_Color32(110, 230, 120, 175));
            return;
        }
    case NT_GAME_DRAW_ENEMY_BULLET1:
    case NT_GAME_DRAW_ENEMY_BULLET2:
    case NT_GAME_DRAW_ENEMY_BULLET3:
    case NT_GAME_DRAW_ENEMY_BULLET4:
    case NT_GAME_DRAW_FIRED_MAGGOT:
    case NT_GAME_DRAW_IDPD_BULLET:
    case NT_GAME_DRAW_POPO_SLUG:
    case NT_GAME_DRAW_POPO_PLASMA:
    case NT_GAME_DRAW_JOCK_ROCKET:
    case NT_GAME_DRAW_GOLD_ROCKET:
    case NT_GAME_DRAW_POPO_ROCKET:
    case NT_GAME_DRAW_FIREBALL:
    case NT_GAME_DRAW_GUARDIAN_BULLET:
    case NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET:
    case NT_GAME_DRAW_ENEMY_LASER:
    case NT_GAME_DRAW_CAR_THROW:
    case NT_GAME_DRAW_RED_CAR_THROW:
    case NT_GAME_DRAW_POPO_SLASH:
    case NT_GAME_DRAW_POPO_SHIELD:
    case NT_GAME_DRAW_ELITE_SHIELD:
    case NT_GAME_DRAW_POPO_NADE:
    case NT_GAME_DRAW_ENEMY_FLAK:
    case NT_GAME_DRAW_BIG_GUARDIAN_BULLET:
    case NT_GAME_DRAW_INSPECTOR_CONTROL:
    case NT_GAME_DRAW_TRAP_FIRE:
        {
            const NtAreaAtlas *atlas = current_atlas();
            unsigned frame = 0u, count = 0u;
            C2D_Sprite sprite;
            if (atlas) {
                switch (kind) {
                case NT_GAME_DRAW_ENEMY_BULLET2: frame = atlas->enemy_projectile2_frame; count = atlas->enemy_projectile2_count; break;
                case NT_GAME_DRAW_ENEMY_BULLET3: frame = atlas->enemy_projectile3_frame; count = atlas->enemy_projectile3_count; break;
                case NT_GAME_DRAW_ENEMY_BULLET4: frame = atlas->enemy_projectile4_frame; count = atlas->enemy_projectile4_count; break;
                case NT_GAME_DRAW_FIRED_MAGGOT: frame = atlas->enemy_fired_maggot_frame; count = atlas->enemy_fired_maggot_count; break;
                case NT_GAME_DRAW_IDPD_BULLET: frame = atlas->enemy_idpd_bullet_frame; count = atlas->enemy_idpd_bullet_count; break;
                case NT_GAME_DRAW_POPO_SLUG: frame = atlas->enemy_popo_slug_frame; count = atlas->enemy_popo_slug_count; break;
                case NT_GAME_DRAW_POPO_PLASMA: frame = atlas->enemy_popo_plasma_frame; count = atlas->enemy_popo_plasma_count; break;
                case NT_GAME_DRAW_JOCK_ROCKET: frame = atlas->enemy_jock_rocket_frame; count = atlas->enemy_jock_rocket_count; break;
                case NT_GAME_DRAW_GOLD_ROCKET: frame = atlas->enemy_gold_rocket_frame; count = atlas->enemy_gold_rocket_count; break;
                case NT_GAME_DRAW_POPO_ROCKET: frame = atlas->enemy_popo_rocket_frame; count = atlas->enemy_popo_rocket_count; break;
                case NT_GAME_DRAW_FIREBALL: frame = atlas->enemy_fireball_frame; count = atlas->enemy_fireball_count; break;
                case NT_GAME_DRAW_GUARDIAN_BULLET: frame = atlas->enemy_guardian_bullet_frame; count = atlas->enemy_guardian_bullet_count; break;
                case NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET: frame = atlas->enemy_explo_guardian_bullet_frame; count = atlas->enemy_explo_guardian_bullet_count; break;
                case NT_GAME_DRAW_ENEMY_LASER: frame = atlas->enemy_laser_frame; count = atlas->enemy_laser_count; break;
                case NT_GAME_DRAW_CAR_THROW: frame = atlas->enemy_car_throw_frame; count = atlas->enemy_car_throw_count; break;
                case NT_GAME_DRAW_RED_CAR_THROW:
                    if (atlas->enemy_red_car_throw_count) {
                        frame = atlas->enemy_red_car_throw_frame;
                        count = atlas->enemy_red_car_throw_count;
                    } else {
                        frame = atlas->enemy_car_throw_frame;
                        count = atlas->enemy_car_throw_count;
                    }
                    break;
                case NT_GAME_DRAW_POPO_SLASH: frame = atlas->enemy_popo_slash_frame; count = atlas->enemy_popo_slash_count; break;
                case NT_GAME_DRAW_POPO_SHIELD: frame = atlas->enemy_popo_shield_frame; count = atlas->enemy_popo_shield_count; break;
                case NT_GAME_DRAW_ELITE_SHIELD: frame = atlas->enemy_elite_shield_frame; count = atlas->enemy_elite_shield_count; break;
                case NT_GAME_DRAW_POPO_NADE: frame = atlas->popo_nade_frame; count = atlas->popo_nade_count; break;
                case NT_GAME_DRAW_ENEMY_FLAK: frame = atlas->flak_bullet_frame; count = atlas->flak_bullet_count; break;
                case NT_GAME_DRAW_BIG_GUARDIAN_BULLET: frame = atlas->big_guardian_bullet_frame; count = atlas->big_guardian_bullet_count; break;
                case NT_GAME_DRAW_INSPECTOR_CONTROL: frame = atlas->inspector_control_frame; count = atlas->inspector_control_count; break;
                case NT_GAME_DRAW_TRAP_FIRE: frame = atlas->trap_fire_frame; count = atlas->trap_fire_count; break;
                default: frame = atlas->enemy_projectile1_frame; count = atlas->enemy_projectile1_count; break;
                }
            }
            if (atlas && g_sheet && count) {
                /* PopoShield/Other_7.gml:9-10: shield appear plays ONCE and holds on last frame (never loops!).
                   2-frame bullets: frame 0 is spawn flash; frame 1 is the actual flying bullet! */
                const unsigned anim = (kind == NT_GAME_DRAW_POPO_NADE) ? 0u :
                    ((kind == NT_GAME_DRAW_POPO_SHIELD || kind == NT_GAME_DRAW_ELITE_SHIELD ||
                      kind == NT_GAME_DRAW_TRAP_FIRE) ?
                        ((unsigned)floorf(image_index) < count ? (unsigned)floorf(image_index) : count - 1u) :
                    (count == 2u ? (image_index >= 1.0f ? 1u : 0u) :
                        ((unsigned)floorf(image_index) % count)));
                if (kind == NT_GAME_DRAW_POPO_NADE && image_index > 0.0f && image_index <= 30.0f &&
                    atlas->idpd_portal_count) {
                    /* PopoNade/Step_0.gml:1-6: surrounding blue IDPD warning ring before detonation! */
                    C2D_Sprite ring;
                    const unsigned rf = (unsigned)floorf(30.0f - image_index) % atlas->idpd_portal_count;
                    C2D_SpriteFromSheet(&ring, g_sheet, atlas->idpd_portal_frame + rf);
                    if (ring.image.subtex) {
                        C2D_SpriteSetCenter(&ring, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&ring, sx, sy);
                        C2D_SpriteSetScale(&ring, 0.75f * NT_WORLD_SCALE, 0.75f * NT_WORLD_SCALE);
                        C2D_DrawSprite(&ring);
                    }
                }
                C2D_SpriteFromSheet(&sprite, g_sheet, frame + anim);
                if (sprite.image.subtex) {
                    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sprite, sx, sy);
                    C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    if (kind != NT_GAME_DRAW_POPO_SHIELD && kind != NT_GAME_DRAW_ELITE_SHIELD &&
                        kind != NT_GAME_DRAW_INSPECTOR_CONTROL && kind != NT_GAME_DRAW_POPO_NADE)
                        C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
                    if (kind == NT_GAME_DRAW_POPO_NADE && image_index > 0.0f && image_index <= 20.0f) {
                        /* PopoNade/Create_0.gml:6 flash_at=20 + Grenade/Draw_0.gml:4-11 */
                        C2D_ImageTint tint;
                        const u32 c = (((unsigned)image_index % 5u) > 2u) ?
                            C2D_Color32(15, 25, 45, 255) : C2D_Color32(255, 255, 255, 255);
                        C2D_PlainImageTint(&tint, c, 1.0f);
                        C2D_DrawSpriteTinted(&sprite, &tint);
                    } else {
                        C2D_DrawSprite(&sprite);
                    }
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 3.0f, C2D_Color32(255, 170, 80, 255));
            return;
        }
    case NT_GAME_DRAW_BULLET_HIT:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->bullet_hit_count) {
                C2D_Sprite impact;
                unsigned frame = (unsigned)floorf(angle);
                const float rotation = (angle - floorf(angle)) * 360.0f;
                if (frame >= atlas->bullet_hit_count) frame = atlas->bullet_hit_count - 1u;
                C2D_SpriteFromSheet(&impact, g_sheet, atlas->bullet_hit_frame + frame);
                if (impact.image.subtex) {
                    C2D_SpriteSetPos(&impact,
                        sx - atlas->bullet_hit_origin_x * NT_WORLD_SCALE,
                        sy - atlas->bullet_hit_origin_y * NT_WORLD_SCALE);
                    C2D_SpriteSetScale(&impact, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&impact, -rotation * 0.01745329252f);
                    C2D_DrawSprite(&impact);
                }
            }
            return;
        }
    case NT_GAME_DRAW_PLAYER:
        {
            const NtEntity *player = nt_game_player(&g_game);
            const NtAreaAtlas *atlas = current_atlas();
            const NtCharacterAtlasSprite *cspr = nt_character_sprite_find(g_game.player_race_id);
            const bool walking = player && fabsf(player->vx) + fabsf(player->vy) > 0.05f;
            C2D_Sprite body;
            bool body_ready = false;
            float norm_aim = fmodf(angle, 360.0f);
            if (norm_aim < 0.0f) norm_aim += 360.0f;
            const bool weapon_back = norm_aim > 0.0f && norm_aim < 180.0f;
            if (state == NT_GAME_STATE_DEAD) {
                const unsigned elapsed = nt_base_character.death_animation_ticks -
                    g_game.player_death_animation_ticks;
                unsigned frame = (unsigned)((float)elapsed * 0.4f);
                if (g_char_sheet && cspr && cspr->dead_count) {
                    if (frame >= cspr->dead_count) frame = cspr->dead_count - 1u;
                    C2D_SpriteFromSheet(&body, g_char_sheet, cspr->dead_frame + frame);
                    body_ready = body.image.subtex != NULL;
                } else if (atlas && g_sheet && atlas->player_dead_count) {
                    if (frame >= atlas->player_dead_count) frame = atlas->player_dead_count - 1u;
                    C2D_SpriteFromSheet(&body, g_sheet, atlas->player_dead_frame + frame);
                    body_ready = body.image.subtex != NULL;
                }
                if (body_ready) {
                    C2D_SpriteSetCenter(&body, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&body, sx, sy);
                    C2D_SpriteSetScale(&body, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&body);
                    return;
                }
            }
            if (atlas && g_sheet && weapon_back) draw_player_weapon(sx, sy, angle, atlas);
            if (g_char_sheet && cspr) {
                if (state == NT_GAME_STATE_HURT && cspr->hurt_count) {
                    unsigned frame = (unsigned)image_index;
                    if (frame >= cspr->hurt_count) frame = cspr->hurt_count - 1u;
                    C2D_SpriteFromSheet(&body, g_char_sheet, cspr->hurt_frame + frame);
                    body_ready = body.image.subtex != NULL;
                } else if (walking && cspr->walk_count) {
                    C2D_SpriteFromSheet(&body, g_char_sheet,
                        cspr->walk_frame + (g_player_walk_frame % cspr->walk_count));
                    body_ready = body.image.subtex != NULL;
                } else if (cspr->idle_count) {
                    C2D_SpriteFromSheet(&body, g_char_sheet,
                        cspr->idle_frame + ((unsigned)floorf(image_index) % cspr->idle_count));
                    body_ready = body.image.subtex != NULL;
                }
            }
            if (!body_ready) {
                if (state == NT_GAME_STATE_HURT && atlas && g_sheet && atlas->player_hurt_count) {
                    unsigned frame = (unsigned)image_index;
                    if (frame >= atlas->player_hurt_count) frame = atlas->player_hurt_count - 1u;
                    C2D_SpriteFromSheet(&body, g_sheet, atlas->player_hurt_frame + frame);
                    body_ready = true;
                } else if (walking && atlas && atlas->player_walk_count) {
                    const unsigned frame = atlas->player_walk_frame +
                        g_player_walk_frame % atlas->player_walk_count;
                    C2D_SpriteFromSheet(&body, g_sheet, frame);
                    body_ready = true;
                } else if (g_player_ready) {
                    body = g_player_sprite;
                    body_ready = true;
                }
            }
            if (body_ready) {
                C2D_SpriteSetCenter(&body, 0.5f, 0.5f);
                C2D_SpriteSetPos(&body, sx, sy);
                C2D_SpriteSetScale(&body, norm_aim > 90.0f && norm_aim < 270.0f ? -1.0f : 1.0f, 1.0f);
                if (g_game.portal_sucking)
                    C2D_SpriteSetRotation(&body, -g_game.portal_entry_rotation * 0.01745329252f);
                C2D_DrawSprite(&body);
            } else {
                C2D_DrawCircleSolid(sx, sy, 0.2f, nt_base_character.body_radius,
                    C2D_Color32(70, 200, 255, 255));
            }
            if (atlas && g_sheet && !weapon_back && !g_game.portal_sucking)
                draw_player_weapon(sx, sy, angle, atlas);
        }
        return;
    case NT_GAME_DRAW_PICKUP_FADE:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->pickup_fade_count) {
                C2D_Sprite fade;
                unsigned frame = (unsigned)floorf(image_index);
                if (frame >= atlas->pickup_fade_count) frame = atlas->pickup_fade_count - 1u;
                C2D_SpriteFromSheet(&fade, g_sheet, atlas->pickup_fade_frame + frame);
                if (fade.image.subtex) {
                    C2D_SpriteSetPos(&fade, sx - 8.0f * NT_WORLD_SCALE,
                        sy - 8.0f * NT_WORLD_SCALE);
                    C2D_SpriteSetScale(&fade, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&fade);
                }
            }
            return;
        }
    case NT_GAME_DRAW_BULLET:
        source = &g_bullet1_sprite; ready = g_bullet1_ready;
        break;
    case NT_GAME_DRAW_PELLET:
        if (state == NT_GAME_STATE_FADE) {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->bullet2_disappear_count) {
                C2D_Sprite fade;
                unsigned frame = (unsigned)angle;
                if (frame >= atlas->bullet2_disappear_count)
                    frame = atlas->bullet2_disappear_count - 1u;
                C2D_SpriteFromSheet(&fade, g_sheet, atlas->bullet2_disappear_frame + frame);
                if (fade.image.subtex) {
                    C2D_SpriteSetPos(&fade, sx - fade.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                        sy - fade.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                    C2D_SpriteSetScale(&fade, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&fade);
                    return;
                }
            }
        }
        source = &g_bullet2_sprite; ready = g_bullet2_ready;
        break;
    case NT_GAME_DRAW_SHELL:
        {
            const NtAreaAtlas *atlas = current_atlas();
            C2D_Sprite casing;
            if (atlas && g_sheet && atlas->shell_casing_count) {
                C2D_SpriteFromSheet(&casing, g_sheet, atlas->shell_casing_frame);
                if (casing.image.subtex) {
                    C2D_SpriteSetPos(&casing,
                        sx - atlas->shell_casing_origin_x,
                        sy - atlas->shell_casing_origin_y);
                    C2D_SpriteSetRotation(&casing, angle * 0.01745329252f);
                    C2D_DrawSprite(&casing);
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 1.5f, C2D_Color32(225, 110, 60, 255));
        }
        return;
    case NT_GAME_DRAW_BOLT:
    case NT_GAME_DRAW_GRENADE:
    case NT_GAME_DRAW_PLASMA:
    case NT_GAME_DRAW_SLASH:
    case NT_GAME_DRAW_HEAVY_SLASH:
        {
            const NtAreaAtlas *atlas = current_atlas();
            C2D_Sprite projectile;
            unsigned frame = !atlas ? 0u :
                (kind == NT_GAME_DRAW_BOLT ? atlas->bolt_projectile_frame :
                kind == NT_GAME_DRAW_GRENADE ? atlas->grenade_projectile_frame :
                kind == NT_GAME_DRAW_PLASMA ? atlas->plasma_projectile_frame :
                kind == NT_GAME_DRAW_HEAVY_SLASH ? atlas->heavy_slash_projectile_frame : atlas->slash_projectile_frame);
            const unsigned count = !atlas ? 0u :
                (kind == NT_GAME_DRAW_BOLT ? atlas->bolt_projectile_count :
                kind == NT_GAME_DRAW_GRENADE ? atlas->grenade_projectile_count :
                kind == NT_GAME_DRAW_PLASMA ? atlas->plasma_projectile_count :
                kind == NT_GAME_DRAW_HEAVY_SLASH ? atlas->heavy_slash_projectile_count : atlas->slash_projectile_count);
            if (atlas && g_sheet) {
                const float pscale = (kind == NT_GAME_DRAW_PLASMA && image_index > 0.2f) ?
                    image_index * NT_WORLD_SCALE : NT_WORLD_SCALE;
                if (count > 1u && kind != NT_GAME_DRAW_GRENADE && kind != NT_GAME_DRAW_PLASMA)
                    frame += (unsigned)floorf(image_index) % count;
                C2D_SpriteFromSheet(&projectile, g_sheet, frame);
                if (projectile.image.subtex) {
                    C2D_SpriteSetCenter(&projectile, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&projectile, sx, sy);
                    C2D_SpriteSetScale(&projectile, pscale, pscale);
                    C2D_SpriteSetRotation(&projectile, -angle * 0.01745329252f);
                    if (kind == NT_GAME_DRAW_GRENADE && image_index > 0.0f && image_index <= 10.0f) {
                        /* Grenade/Create_0.gml:12 flash_at=10 + Grenade/Draw_0.gml:4-11 */
                        C2D_ImageTint tint;
                        const u32 c = (((unsigned)image_index % 5u) > 2u) ?
                            C2D_Color32(15, 15, 15, 255) : C2D_Color32(255, 255, 255, 255);
                        C2D_PlainImageTint(&tint, c, 1.0f);
                        C2D_DrawSpriteTinted(&projectile, &tint);
                    } else {
                        C2D_DrawSprite(&projectile);
                    }
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 3.0f * NT_WORLD_SCALE,
                kind == NT_GAME_DRAW_GRENADE ? C2D_Color32(240, 125, 60, 255) :
                kind == NT_GAME_DRAW_PLASMA ? C2D_Color32(70, 235, 230, 255) :
                kind == NT_GAME_DRAW_SLASH ? C2D_Color32(245, 245, 245, 255) :
                C2D_Color32(225, 205, 140, 255));
            return;
        }
    case NT_GAME_DRAW_PICKUP:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (name && strcmp(name, "Health") == 0) {
                if (atlas && g_sheet && atlas->pickup_health_count) {
                    C2D_Sprite pickup;
                    unsigned frame = atlas->pickup_health_count ?
                        (unsigned)floorf(image_index) % atlas->pickup_health_count : 0u;
                    C2D_SpriteFromSheet(&pickup, g_sheet, atlas->pickup_health_frame + frame);
                    if (pickup.image.subtex) {
                        C2D_SpriteSetPos(&pickup, sx - atlas->pickup_health_origin_x,
                            sy - atlas->pickup_health_origin_y);
                        C2D_DrawSprite(&pickup);
                        return;
                    }
                }
                C2D_DrawCircleSolid(sx, sy, 0.2f, 6.0f, C2D_Color32(90, 235, 125, 255));
                return;
            }
            if (name && strcmp(name, "Ammo") == 0) {
                if (atlas && g_sheet && atlas->pickup_ammo_count) {
                    C2D_Sprite pickup;
                    unsigned frame = atlas->pickup_ammo_count ?
                        (unsigned)floorf(image_index) % atlas->pickup_ammo_count : 0u;
                    C2D_SpriteFromSheet(&pickup, g_sheet, atlas->pickup_ammo_frame + frame);
                    if (pickup.image.subtex) {
                        C2D_SpriteSetPos(&pickup, sx - atlas->pickup_ammo_origin_x,
                            sy - atlas->pickup_ammo_origin_y);
                        C2D_DrawSprite(&pickup);
                        return;
                    }
                }
                C2D_DrawCircleSolid(sx, sy, 0.2f, 6.0f, C2D_Color32(255, 210, 70, 255));
                return;
            }
            {
                unsigned frame = atlas ? atlas->revolver_frame : 0u;
                unsigned count = atlas ? atlas->revolver_count : 0u;
                int16_t ox = atlas ? atlas->revolver_origin_x : 0;
                int16_t oy = atlas ? atlas->revolver_origin_y : 0;
                if (atlas && name) {
                    if (strcmp(name, "sprMachinegun") == 0) { frame = atlas->machinegun_frame; count = atlas->machinegun_count; ox = atlas->machinegun_origin_x; oy = atlas->machinegun_origin_y; }
                    else if (strcmp(name, "sprShotgun") == 0) { frame = atlas->shotgun_frame; count = atlas->shotgun_count; ox = atlas->shotgun_origin_x; oy = atlas->shotgun_origin_y; }
                    else if (strcmp(name, "sprCrossbow") == 0) { frame = atlas->crossbow_frame; count = atlas->crossbow_count; ox = atlas->crossbow_origin_x; oy = atlas->crossbow_origin_y; }
                    else if (strcmp(name, "sprNader") == 0) { frame = atlas->grenade_launcher_frame; count = atlas->grenade_launcher_count; ox = atlas->grenade_launcher_origin_x; oy = atlas->grenade_launcher_origin_y; }
                    else if (strcmp(name, "sprPlasmaGun") == 0) { frame = atlas->plasma_gun_frame; count = atlas->plasma_gun_count; ox = atlas->plasma_gun_origin_x; oy = atlas->plasma_gun_origin_y; }
                    else if (strcmp(name, "sprShovel") == 0) { frame = atlas->shovel_frame; count = atlas->shovel_count; ox = atlas->shovel_origin_x; oy = atlas->shovel_origin_y; }
                }
                if (atlas && g_sheet && count) {
                    C2D_Sprite gun;
                    const unsigned anim = (unsigned)floorf(image_index) % count;
                    C2D_SpriteFromSheet(&gun, g_sheet, frame + anim);
                    if (gun.image.subtex) {
                        C2D_SpriteSetCenter(&gun,
                            gun.image.subtex->width ? (float)ox / gun.image.subtex->width : 0.5f,
                            gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
                        C2D_SpriteSetPos(&gun, sx, sy);
                        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&gun, -angle * 0.01745329252f);
                        C2D_DrawSprite(&gun);
                        return;
                    }
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 7.0f, C2D_Color32(255, 220, 120, 255));
        }
        return;
    case NT_GAME_DRAW_CHEST:
        {
            const NtAreaAtlas *atlas = current_atlas();
            unsigned frame = 0u, count = 0u;
            int16_t ox = 8, oy = 8;
            if (atlas && name) {
                if (strcmp(name, "WeaponChest") == 0) { frame = atlas->chest_weapon_frame; count = atlas->chest_weapon_count; ox = atlas->chest_weapon_origin_x; oy = atlas->chest_weapon_origin_y; }
                else if (strcmp(name, "BigWeaponChest") == 0) { frame = atlas->chest_weapon_big_frame; count = atlas->chest_weapon_big_count; ox = atlas->chest_weapon_big_origin_x; oy = atlas->chest_weapon_big_origin_y; }
                else if (strcmp(name, "CursedChest") == 0) { frame = atlas->chest_cursed_frame; count = atlas->chest_cursed_count; ox = atlas->chest_cursed_origin_x; oy = atlas->chest_cursed_origin_y; }
                else if (strcmp(name, "CursedBigChest") == 0) { frame = atlas->chest_cursed_big_frame; count = atlas->chest_cursed_big_count; ox = atlas->chest_cursed_big_origin_x; oy = atlas->chest_cursed_big_origin_y; }
                else if (strcmp(name, "AmmoChest") == 0) { frame = atlas->chest_ammo_frame; count = atlas->chest_ammo_count; ox = atlas->chest_ammo_origin_x; oy = atlas->chest_ammo_origin_y; }
                else if (strcmp(name, "AmmoChestMystery") == 0) { frame = atlas->chest_ammo_mystery_frame; count = atlas->chest_ammo_mystery_count; ox = atlas->chest_ammo_mystery_origin_x; oy = atlas->chest_ammo_mystery_origin_y; }
                else if (strcmp(name, "HealthChest") == 0) { frame = atlas->chest_health_frame; count = atlas->chest_health_count; ox = atlas->chest_health_origin_x; oy = atlas->chest_health_origin_y; }
                else if (strcmp(name, "GiantWeaponChest") == 0) { frame = atlas->chest_giant_weapon_frame; count = atlas->chest_giant_weapon_count; ox = atlas->chest_giant_weapon_origin_x; oy = atlas->chest_giant_weapon_origin_y; }
            }
            if (atlas && g_sheet && count) {
                C2D_Sprite chest;
                C2D_SpriteFromSheet(&chest, g_sheet, frame + ((unsigned)floorf(image_index) % count));
                if (chest.image.subtex) {
                    C2D_SpriteSetPos(&chest, sx - ox * NT_WORLD_SCALE,
                        sy - oy * NT_WORLD_SCALE);
                    C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&chest);
                    return;
                }
            }
            C2D_DrawRectSolid(sx - 8.0f, sy - 6.0f, 0.2f, 16.0f, 12.0f,
                name && strstr(name, "Weapon") ? C2D_Color32(185, 130, 65, 255) :
                (name && strstr(name, "Ammo") ? C2D_Color32(210, 185, 70, 255) :
                    C2D_Color32(190, 70, 80, 255)));
        }
        return;
    case NT_GAME_DRAW_CHEST_OPEN:
        {
            const NtAreaAtlas *atlas = current_atlas();
            unsigned frame = 0u, count = 0u;
            int16_t ox = 8, oy = 8;
            if (atlas && name) {
                if (strcmp(name, "WeaponChestOpen") == 0) { frame = atlas->chest_weapon_open_frame; count = atlas->chest_weapon_open_count; ox = atlas->chest_weapon_origin_x; oy = atlas->chest_weapon_origin_y; }
                else if (strcmp(name, "BigWeaponChestOpen") == 0) { frame = atlas->chest_weapon_big_open_frame; count = atlas->chest_weapon_big_open_count; ox = atlas->chest_weapon_big_origin_x; oy = atlas->chest_weapon_big_origin_y; }
                else if (strcmp(name, "CursedChestOpen") == 0) { frame = atlas->chest_cursed_open_frame; count = atlas->chest_cursed_open_count; ox = atlas->chest_cursed_origin_x; oy = atlas->chest_cursed_origin_y; }
                else if (strcmp(name, "CursedBigChestOpen") == 0) { frame = atlas->chest_cursed_big_open_frame; count = atlas->chest_cursed_big_open_count; ox = atlas->chest_cursed_big_origin_x; oy = atlas->chest_cursed_big_origin_y; }
                else if (strcmp(name, "AmmoChestOpen") == 0) { frame = atlas->chest_ammo_open_frame; count = atlas->chest_ammo_open_count; ox = atlas->chest_ammo_origin_x; oy = atlas->chest_ammo_origin_y; }
                else if (strcmp(name, "AmmoChestMysteryOpen") == 0) { frame = atlas->chest_ammo_mystery_open_frame; count = atlas->chest_ammo_mystery_open_count; ox = atlas->chest_ammo_mystery_origin_x; oy = atlas->chest_ammo_mystery_origin_y; }
                else if (strcmp(name, "HealthChestOpen") == 0) { frame = atlas->chest_health_open_frame; count = atlas->chest_health_open_count; ox = atlas->chest_health_origin_x; oy = atlas->chest_health_origin_y; }
                else if (strcmp(name, "GiantWeaponChestOpen") == 0) { frame = atlas->chest_giant_weapon_open_frame; count = atlas->chest_giant_weapon_open_count; ox = atlas->chest_giant_weapon_origin_x; oy = atlas->chest_giant_weapon_origin_y; }
            }
            if (atlas && g_sheet && count) {
                C2D_Sprite chest;
                C2D_SpriteFromSheet(&chest, g_sheet,
                    frame + ((unsigned)floorf(image_index) < count ? (unsigned)floorf(image_index) : count - 1u));
                if (chest.image.subtex) {
                    C2D_SpriteSetPos(&chest, sx - ox * NT_WORLD_SCALE,
                        sy - oy * NT_WORLD_SCALE);
                    C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&chest);
                    return;
                }
            }
            C2D_DrawRectSolid(sx - 8.0f, sy - 6.0f, 0.2f, 16.0f, 12.0f,
                C2D_Color32(235, 210, 150, 220));
        }
        return;
    case NT_GAME_DRAW_CHEST_FX_OPEN:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->chest_fx_open_count) {
                C2D_Sprite fx;
                unsigned f = (unsigned)floorf(image_index);
                if (f >= atlas->chest_fx_open_count) f = atlas->chest_fx_open_count - 1u;
                C2D_SpriteFromSheet(&fx, g_sheet, atlas->chest_fx_open_frame + f);
                if (fx.image.subtex) {
                    C2D_SpriteSetPos(&fx, sx - atlas->chest_fx_open_origin_x * NT_WORLD_SCALE,
                        sy - atlas->chest_fx_open_origin_y * NT_WORLD_SCALE);
                    C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&fx);
                    return;
                }
            }
        }
        return;
    case NT_GAME_DRAW_REVIVE_CIRCLE:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->revive_circle_count) {
                C2D_Sprite rc;
                unsigned f = (unsigned)floorf(image_index) % atlas->revive_circle_count;
                C2D_SpriteFromSheet(&rc, g_sheet, atlas->revive_circle_frame + f);
                if (rc.image.subtex) {
                    C2D_SpriteSetPos(&rc, sx - atlas->revive_circle_origin_x * NT_WORLD_SCALE,
                        sy - atlas->revive_circle_origin_y * NT_WORLD_SCALE);
                    C2D_SpriteSetScale(&rc, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&rc);
                }
            }
            return;
        }
    case NT_GAME_DRAW_ENEMY_LASER_BEAM:
        {
            /* Laser/Step_0.gml:4-8: sprEnemyLaser stretched along raycast length! */
            const NtAreaAtlas *atlas = current_atlas();
            const float len = image_index * NT_WORLD_SCALE;
            if (atlas && g_sheet && atlas->enemy_laser_count && len > 1.0f) {
                C2D_Sprite beam;
                C2D_SpriteFromSheet(&beam, g_sheet, atlas->enemy_laser_frame);
                if (beam.image.subtex && beam.image.subtex->width) {
                    const float thick = fmaxf(0.35f, (float)state * 0.22f) * NT_WORLD_SCALE;
                    C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                    C2D_SpriteSetPos(&beam, sx, sy);
                    C2D_SpriteSetScale(&beam, len / (float)beam.image.subtex->width, thick);
                    C2D_SpriteSetRotation(&beam, -angle * 0.01745329252f);
                    C2D_DrawSprite(&beam);
                    return;
                }
            }
            {
                const float rad = angle * 0.01745329252f;
                const float ex = sx + cosf(rad) * len;
                const float ey = sy - sinf(rad) * len;
                const float w = fmaxf(1.2f, (float)state * 1.1f);
                C2D_DrawLine(sx, sy, C2D_Color32(255, 50, 90, 235),
                    ex, ey, C2D_Color32(255, 50, 90, 235), w + 2.0f, 0.46f);
                C2D_DrawLine(sx, sy, C2D_Color32(255, 235, 245, 255),
                    ex, ey, C2D_Color32(255, 235, 245, 255), fmaxf(1.0f, w * 0.45f), 0.47f);
            }
            return;
        }
    case NT_GAME_DRAW_ENEMY_LIGHTNING:
        {
            /* LightningCrystal/Alarm_2.gml: jagged multi-segment sprLightning chain! */
            const NtAreaAtlas *atlas = current_atlas();
            const float rad = angle * 0.01745329252f;
            const float dx = cosf(rad), dy = -sinf(rad);
            const float px = -dy, py = dx;
            const int segs = 10;
            const float step_len = (image_index * NT_WORLD_SCALE) / (float)segs;
            float cx = sx, cy = sy;
            int s;
            for (s = 1; s <= segs; ++s) {
                const float hash = sinf((float)(s * 37 + (int)state * 13) + angle);
                const float jitter = (s == segs) ? 0.0f : hash * 10.0f;
                const float nx = sx + dx * step_len * (float)s + px * jitter;
                const float ny = sy + dy * step_len * (float)s + py * jitter;
                if (atlas && g_sheet && atlas->enemy_lightning_count) {
                    C2D_Sprite bolt;
                    const float seg_d = hypotf(nx - cx, ny - cy);
                    const float seg_a = atan2f(ny - cy, nx - cx);
                    C2D_SpriteFromSheet(&bolt, g_sheet, atlas->enemy_lightning_frame +
                        ((unsigned)(s + (int)state) % atlas->enemy_lightning_count));
                    if (bolt.image.subtex && bolt.image.subtex->width) {
                        C2D_SpriteSetCenter(&bolt, 0.0f, 0.5f);
                        C2D_SpriteSetPos(&bolt, cx, cy);
                        C2D_SpriteSetScale(&bolt, seg_d / (float)bolt.image.subtex->width, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&bolt, seg_a);
                        C2D_DrawSprite(&bolt);
                    }
                } else {
                    C2D_DrawLine(cx, cy, C2D_Color32(80, 195, 255, 240),
                        nx, ny, C2D_Color32(80, 195, 255, 240), 3.6f, 0.46f);
                    C2D_DrawLine(cx, cy, C2D_Color32(240, 252, 255, 255),
                        nx, ny, C2D_Color32(240, 252, 255, 255), 1.6f, 0.47f);
                }
                cx = nx; cy = ny;
            }
            return;
        }
    case NT_GAME_DRAW_RAVEN_FLIGHT:
        {
            const NtAreaAtlas *atlas = current_atlas();
            unsigned frame = 0u, count = 0u;
            if (atlas && g_sheet && name) {
                if (strcmp(name, "sprRavenLift") == 0) { frame = atlas->raven_lift_frame; count = atlas->raven_lift_count; }
                else if (strcmp(name, "sprRavenFly") == 0) { frame = atlas->raven_fly_frame; count = atlas->raven_fly_count; }
                else if (strcmp(name, "sprRavenLand") == 0) { frame = atlas->raven_land_frame; count = atlas->raven_land_count; }
            }
            if (atlas && g_sheet && count) {
                C2D_Sprite sprite;
                C2D_SpriteFromSheet(&sprite, g_sheet, frame + ((unsigned)floorf(image_index) % count));
                if (sprite.image.subtex) {
                    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sprite, sx, sy);
                    C2D_SpriteSetScale(&sprite,
                        angle > 90.0f && angle < 270.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE,
                        NT_WORLD_SCALE);
                    C2D_DrawSprite(&sprite);
                }
            }
            return;
        }
    case NT_GAME_DRAW_TOXIC_GAS:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->toxic_gas_count) {
                C2D_Sprite gas;
                C2D_SpriteFromSheet(&gas, g_sheet, atlas->toxic_gas_frame +
                    ((unsigned)floorf(image_index) % atlas->toxic_gas_count));
                if (gas.image.subtex) {
                    C2D_SpriteSetCenter(&gas, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&gas, sx, sy);
                    C2D_SpriteSetScale(&gas, 0.85f * NT_WORLD_SCALE, 0.85f * NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&gas, angle * 0.01745329252f);
                    C2D_DrawSprite(&gas);
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.25f, 7.0f * NT_WORLD_SCALE, C2D_Color32(95, 220, 75, 165));
            return;
        }
    case NT_GAME_DRAW_POPO_EXPLOSION:
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && g_sheet && atlas->popo_explo_count) {
                C2D_Sprite ex;
                unsigned f = (unsigned)floorf(angle * (float)atlas->popo_explo_count);
                if (f >= atlas->popo_explo_count) f = atlas->popo_explo_count - 1u;
                C2D_SpriteFromSheet(&ex, g_sheet, atlas->popo_explo_frame + f);
                if (ex.image.subtex) {
                    C2D_SpriteSetCenter(&ex, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&ex, sx, sy);
                    C2D_SpriteSetScale(&ex, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&ex);
                    return;
                }
            }
            /* Blue IDPD pre-explosion / explosion fallback if atlas is outside HQ/Palace. */
            C2D_DrawCircleSolid(sx, sy, 0.42f, (10.0f + angle * 22.0f) * NT_WORLD_SCALE,
                C2D_Color32(70, 175, 255, 200));
            return;
        }
    case NT_GAME_DRAW_IDPD_PORTAL:
        {
            const NtAreaAtlas *atlas = current_atlas();
            const bool closing = name && strcmp(name, "IDPDPortalClose") == 0;
            const unsigned frame = atlas ? (closing ? atlas->idpd_portal_close_frame : atlas->idpd_portal_frame) : 0u;
            const unsigned count = atlas ? (closing ? atlas->idpd_portal_close_count : atlas->idpd_portal_count) : 0u;
            if (atlas && g_sheet && count) {
                C2D_Sprite ip;
                C2D_SpriteFromSheet(&ip, g_sheet, frame + ((unsigned)floorf(image_index) % count));
                if (ip.image.subtex) {
                    C2D_SpriteSetCenter(&ip, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&ip, sx, sy);
                    C2D_SpriteSetScale(&ip, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&ip);
                    return;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.40f, 14.0f * NT_WORLD_SCALE, C2D_Color32(60, 150, 255, 220));
            return;
        }
    default: break;
    }
    if (source && ready && source->image.subtex) {
        C2D_Sprite sprite = *source;
        /* Draw Bullet1 / Bullet2 at native 1:1 GML pixel dimensions (not stretched 16x16). */
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, sx, sy);
        C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
        C2D_DrawSprite(&sprite);
    } else if (kind == NT_GAME_DRAW_PLAYER) {
        C2D_DrawCircleSolid(sx, sy, 0.2f, nt_base_character.body_radius,
            C2D_Color32(70, 200, 255, 255));
    } else if (kind == NT_GAME_DRAW_BULLET || kind == NT_GAME_DRAW_PELLET) {
        C2D_DrawCircleSolid(sx, sy, 0.2f, 2.0f, C2D_Color32(255, 220, 120, 255));
    }
}

static void render_top(void)
{
    int x, y;
    const NtEntity *player = nt_game_player(&g_game);
    const NtAreaAtlas *atlas = current_atlas();
    float player_x = player ? player->x : 0.0f;
    float player_y = player ? player->y : 0.0f;
    float camera_x = player_x * NT_WORLD_SCALE - 200.0f;
    float camera_y = player_y * NT_WORLD_SCALE - 120.0f;
    float screen_tile = TILE_SIZE * NT_WORLD_SCALE;
    const int map_width = g_game.map_width;
    const int map_height = g_game.map_height;
    uint8_t bg_r = 0u, bg_g = 0u, bg_b = 0u;
    g_sprites_drawn_frame = 0u;
    nt_world_area_bg_color((int16_t)current_area_id(), &bg_r, &bg_g, &bg_b);
    C2D_TargetClear(g_top, C2D_Color32(bg_r, bg_g, bg_b, 255));
    C2D_SceneBegin(g_top);
    if (!g_game.tiles || !map_width || !map_height) return;
    if (g_world_tiles_ready) {
        nt_world_clamp_camera(&g_world_tiles, 400.0f, 240.0f, &camera_x, &camera_y);
    } else {
        float max_x = map_width * screen_tile - 400.0f;
        float max_y = map_height * screen_tile - 240.0f;
        if (max_x < 0.0f) max_x = 0.0f;
        if (max_y < 0.0f) max_y = 0.0f;
        if (camera_x < 0) camera_x = 0;
        if (camera_x > max_x) camera_x = max_x;
        if (camera_y < 0) camera_y = 0;
        if (camera_y > max_y) camera_y = max_y;
    }
    /* Snap camera to integer screen pixels to prevent vertical/horizontal sub-pixel seams. */
    camera_x = floorf(camera_x + 0.5f);
    camera_y = floorf(camera_y + 0.5f);
    if (g_world_tiles_ready && atlas && g_sheet) {
        int fx0 = (int)floorf(camera_x / screen_tile) - 1;
        int fy0 = (int)floorf(camera_y / screen_tile) - 1;
        int fx1 = (int)floorf((camera_x + 400.0f) / screen_tile) + 1;
        int fy1 = (int)floorf((camera_y + 240.0f) / screen_tile) + 1;
        int sx0 = (int)floorf(camera_x / 16.0f) - 1;
        int sy0 = (int)floorf(camera_y / 16.0f) - 1;
        int sx1 = (int)floorf((camera_x + 400.0f) / 16.0f) + 2;
        int sy1 = (int)floorf((camera_y + 240.0f) / 16.0f) + 2;
        int sx, sy;
        if (fx0 < 0) fx0 = 0;
        if (fy0 < 0) fy0 = 0;
        if (fx1 >= map_width) fx1 = map_width - 1;
        if (fy1 >= map_height) fy1 = map_height - 1;
        if (sx0 < 0) sx0 = 0;
        if (sy0 < 0) sy0 = 0;
        if (sx1 >= (int)g_world_tiles.sub_width) sx1 = (int)g_world_tiles.sub_width - 1;
        if (sy1 >= (int)g_world_tiles.sub_height) sy1 = (int)g_world_tiles.sub_height - 1;

        /* Layer 1a: 32x32 Floor (depth 9, styleb == 0) + SnowFloor under City styleb (Floor/Create_0.gml:34-39) */
        for (y = fy0; y <= fy1; ++y) {
            for (x = fx0; x <= fx1; ++x) {
                size_t idx = (size_t)y * (size_t)map_width + (size_t)x;
                uint8_t meta;
                unsigned frame;
                if (g_game.tiles[idx] != NT_TILE_FLOOR) continue;
                meta = g_world_tiles.floor_meta[idx];
                if (meta & NT_FLOOR_META_STYLEB_BIT) {
                    if (atlas->snow_floor_count) {
                        frame = atlas->snow_floor_frame +
                            ((unsigned)(meta & NT_FLOOR_META_FRAME_MASK) % atlas->snow_floor_count);
                        draw_sheet_frame_native(frame,
                            floorf((float)x * screen_tile - (float)atlas->snow_floor_origin_x * NT_WORLD_SCALE - camera_x),
                            floorf((float)y * screen_tile - 1.0f * NT_WORLD_SCALE - (float)atlas->snow_floor_origin_y * NT_WORLD_SCALE - camera_y));
                    }
                    continue;
                }
                frame = atlas->floor_count ?
                    atlas->floor_frame + ((unsigned)(meta & NT_FLOOR_META_FRAME_MASK) % atlas->floor_count) :
                    atlas->floor_frame;
                draw_sheet_frame_at(frame,
                    floorf((float)x * screen_tile - camera_x),
                    floorf((float)y * screen_tile - camera_y),
                    screen_tile, screen_tile, C2D_Color32(104, 80, 52, 255));
            }
        }
        /* Layer 1b: Floor styleb (depth 8, native 1:1 size with origin offset: 36x36(2,2) / 64x64(16,16)) */
        for (y = fy0; y <= fy1; ++y) {
            for (x = fx0; x <= fx1; ++x) {
                size_t idx = (size_t)y * (size_t)map_width + (size_t)x;
                uint8_t meta;
                unsigned frame;
                if (g_game.tiles[idx] != NT_TILE_FLOOR) continue;
                meta = g_world_tiles.floor_meta[idx];
                if (!(meta & NT_FLOOR_META_STYLEB_BIT)) continue;
                frame = atlas->floor_b_count ?
                    atlas->floor_b_frame + ((unsigned)(meta & NT_FLOOR_META_FRAME_MASK) % atlas->floor_b_count) :
                    atlas->floor_frame;
                draw_sheet_frame_native(frame,
                    floorf((float)x * screen_tile - (float)atlas->floor_b_origin_x * NT_WORLD_SCALE - camera_x),
                    floorf((float)y * screen_tile - (float)atlas->floor_b_origin_y * NT_WORLD_SCALE - camera_y));
            }
        }
        /* Layer 1c: FloorExplo 16x16 destroyed-wall tiles (FloorExplo/Create_0.gml:15) */
        if (atlas->floor_explo_count) {
            for (sy = sy0; sy <= sy1; ++sy) {
                for (sx = sx0; sx <= sx1; ++sx) {
                    size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    unsigned frame;
                    if (g_world_tiles.sub_kind[sidx] != NT_SUB_FLOOR_EXPLO) continue;
                    frame = atlas->floor_explo_frame +
                        ((unsigned)(g_world_tiles.sub_meta[sidx] & NT_SUB_META_FRAME_MASK) % atlas->floor_explo_count);
                    draw_sheet_frame_at(frame,
                        floorf((float)(sx * 16) - camera_x),
                        floorf((float)(sy * 16) - camera_y),
                        16.0f * NT_WORLD_SCALE, 16.0f * NT_WORLD_SCALE, 0);
                }
            }
        }
        /* Layer 1d: Floor Detail decals (scrPopulate.gml:26-30) + Scorch decals (BackCont/Draw_0.gml:5-7) */
        if (atlas->detail_count) {
            uint16_t di;
            for (di = 0; di < g_world_props.detail_count; ++di) {
                const NtWorldDecal *d = &g_world_props.details[di];
                float dx = floorf(d->x * NT_WORLD_SCALE - (float)atlas->detail_origin_x - camera_x);
                float dy = floorf(d->y * NT_WORLD_SCALE - (float)atlas->detail_origin_y - camera_y);
                if (dx < -32.0f || dy < -32.0f || dx > 416.0f || dy > 256.0f) continue;
                draw_sheet_frame_native(atlas->detail_frame + (d->frame % atlas->detail_count), dx, dy);
            }
        }
        if (atlas->scorch_count) {
            size_t si;
            for (si = 0; si < g_world_props.scorch_ring.count; ++si) {
                const NtWorldDecal *sc = &g_world_props.scorch_storage[si];
                float sx_p = floorf(sc->x * NT_WORLD_SCALE - (float)atlas->scorch_origin_x - camera_x);
                float sy_p = floorf(sc->y * NT_WORLD_SCALE - (float)atlas->scorch_origin_y - camera_y);
                if (sx_p < -48.0f || sy_p < -48.0f || sx_p > 448.0f || sy_p > 288.0f) continue;
                draw_sheet_frame_native(atlas->scorch_frame, sx_p, sy_p);
            }
        }
        /* Palace 7-3 Carpet & Crib VenuzCarpet (GenCont/Destroy_0.gml:146, Alarm_2.gml:53) */
        if (g_world_props.has_carpet && atlas->carpet_count) {
            float cx_p = floorf(g_world_props.carpet_x * NT_WORLD_SCALE - (float)atlas->carpet_origin_x - camera_x);
            float cy_p = floorf(g_world_props.carpet_y * NT_WORLD_SCALE - (float)atlas->carpet_origin_y - camera_y);
            draw_sheet_frame_native(atlas->carpet_frame, cx_p, cy_p);
        }
        /* Layer 2: 16x16 Wall front faces (sprWall<area>Bot, ONLY where bot_visible == 1) */
        for (sy = sy0; sy <= sy1; ++sy) {
            for (sx = sx0; sx <= sx1; ++sx) {
                size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                uint8_t meta;
                unsigned frame;
                if (g_world_tiles.sub_kind[sidx] != NT_SUB_WALL) continue;
                meta = g_world_tiles.sub_meta[sidx];
                if (!(meta & NT_SUB_META_BOT_VIS_BIT)) continue;
                frame = atlas->wall_count ?
                    atlas->wall_frame + ((unsigned)(meta & NT_SUB_META_FRAME_MASK) % atlas->wall_count) :
                    atlas->wall_frame;
                draw_sheet_frame_at(frame,
                    floorf((float)(sx * 16) - camera_x),
                    floorf((float)(sy * 16) - camera_y),
                    16.0f * NT_WORLD_SCALE, 16.0f * NT_WORLD_SCALE,
                    C2D_Color32(43, 49, 59, 255));
            }
        }
        /* Layer 2b: World destructible & static props + NtRing ephemeral debris */
        {
            C2D_SpriteSheet wsheet = active_world_sheet();
            size_t pi;
            for (pi = 0; pi < NT_WORLD_PROP_CAPACITY; ++pi) {
                const NtWorldProp *p;
                const NtPropAtlasSprite *pspr;
                unsigned base = 0u, count = 0u, frame = 0u;
                int ox = 0, oy = 0;
                float px, py;
                if (!g_world_props.prop_used[pi]) continue;
                p = &g_world_props.prop_storage[pi];
                if (!p->def) continue;
                if (strcmp(p->def->name, "Trap") == 0) continue; /* Drawn in Layer 4c2 on top of WallTop */
                px = floorf(p->x * NT_WORLD_SCALE - camera_x);
                py = floorf(p->y * NT_WORLD_SCALE - camera_y);
                /* Never cull colossal props (VenuzTV 240x96, BigGeneratorInactive 96x96, VenuzCouch,
                   or future Throne/Throne2-scale structures) so they never pop out when walking away. */
                if (!(strcmp(p->def->name, "VenuzTV") == 0 ||
                      strcmp(p->def->name, "BigGeneratorInactive") == 0 ||
                      strcmp(p->def->name, "VenuzCouch") == 0 ||
                      p->def->radius >= 14.0f)) {
                    if (px < -64.0f || py < -64.0f || px > 464.0f || py > 304.0f) continue;
                }
                pspr = nt_area_prop_sprite_find(current_area_id(), p->def->name);
                if (!pspr || !wsheet) continue;
                if (p->dead) {
                    base = pspr->dead_frame; count = pspr->dead_count;
                    ox = pspr->dead_origin_x; oy = pspr->dead_origin_y;
                    frame = count ? ((unsigned)p->anim_index < count ? (unsigned)p->anim_index : count - 1u) : 0u;
                } else if (p->hurt_timer > 0u && pspr->hurt_count) {
                    base = pspr->hurt_frame; count = pspr->hurt_count;
                    ox = pspr->hurt_origin_x; oy = pspr->hurt_origin_y;
                    frame = (unsigned)p->anim_index % count;
                } else {
                    base = pspr->idle_frame; count = pspr->idle_count;
                    ox = pspr->idle_origin_x; oy = pspr->idle_origin_y;
                    frame = count ? ((unsigned)p->anim_index % count) : 0u;
                }
                if (count && base + frame < C2D_SpriteSheetCount(wsheet)) {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, wsheet, base + frame);
                    if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
                        C2D_SpriteSetCenter(&sp,
                            (float)ox / (float)sp.image.subtex->width,
                            (float)oy / (float)sp.image.subtex->height);
                        C2D_SpriteSetPos(&sp, px, py);
                        C2D_SpriteSetScale(&sp, (float)p->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
            for (pi = 0; pi < g_world_props.debris_ring.count; ++pi) {
                const NtWorldDebris *d = &g_world_props.debris_storage[pi];
                u32 col;
                float dx, dy;
                if (d->life == 0u) continue;
                dx = floorf(d->x * NT_WORLD_SCALE - camera_x);
                dy = floorf(d->y * NT_WORLD_SCALE - camera_y);
                if (dx < -16.0f || dy < -16.0f || dx > 416.0f || dy > 256.0f) continue;
                if (d->kind == 1u && atlas->soda_can_count) {
                    draw_sheet_frame_native(atlas->soda_can_frame + ((unsigned)pi % atlas->soda_can_count),
                        dx - (float)atlas->soda_can_origin_x, dy - (float)atlas->soda_can_origin_y);
                    continue;
                }
                if (d->kind == 4u && atlas->debris_count) {
                    draw_sheet_frame_native(atlas->debris_frame + ((unsigned)pi % atlas->debris_count),
                        dx - 4.0f, dy - 4.0f);
                    continue;
                }
                col = (d->kind == 1u) ? C2D_Color32(220, 65, 65, 255) :
                      (d->kind == 2u) ? C2D_Color32(115, 225, 115, 255) :
                      (d->kind == 3u) ? C2D_Color32(60, 175, 55, 255) :
                                        C2D_Color32(195, 185, 165, 255);
                C2D_DrawRectSolid(dx - 1.0f, dy - 1.0f, 0.0f, 3.0f, 3.0f, col);
            }
        }
        /* Layer 3: Gameplay entities */
        {
            DrawContext context = { camera_x, camera_y };
            nt_game_draw(&g_game, draw_game_entity, &context);
        }
        /* Layer 4 (SubTopCont/Draw_0.gml:15-40): WallOut -> TopSmall (+exterior fill) -> WallTop -> TopDecal -> Bones */
        if (atlas->wall_out_count) {
            for (sy = sy0; sy <= sy1; ++sy) {
                for (sx = sx0; sx <= sx1; ++sx) {
                    size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    uint8_t meta;
                    unsigned out_idx;
                    NtWallOutlineRect rc;
                    if (g_world_tiles.sub_kind[sidx] != NT_SUB_WALL) continue;
                    meta = g_world_tiles.sub_meta[sidx];
                    out_idx = ((unsigned)(meta & NT_SUB_META_OUT_MASK) >> NT_SUB_META_OUT_SHIFT) % atlas->wall_out_count;
                    rc = nt_world_wall_lrwh(&g_world_tiles, sx, sy);
                    draw_wall_outline_cropped(atlas->wall_out_frame + out_idx, rc,
                        floorf((float)(sx * 16 - 4 + (int)rc.l) - camera_x),
                        floorf((float)(sy * 16 - 12 + (int)rc.r) - camera_y));
                }
            }
        }
        if (atlas->wall_trans_count) {
            /* Adapted from macros_general.gml:64-73 per user request: fill visible exterior
               (NT_SUB_TOP_SMALL and NT_SUB_EMPTY) with sprWall*Trans so no empty void appears on 400x240. */
            for (sy = sy0; sy <= sy1; ++sy) {
                for (sx = sx0; sx <= sx1; ++sx) {
                    size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    uint8_t kind = g_world_tiles.sub_kind[sidx];
                    unsigned frame;
                    if (kind != NT_SUB_TOP_SMALL && kind != NT_SUB_EMPTY) continue;
                    if (kind == NT_SUB_TOP_SMALL) {
                        frame = atlas->wall_trans_frame +
                            ((unsigned)(g_world_tiles.sub_meta[sidx] & NT_SUB_META_FRAME_MASK) % atlas->wall_trans_count);
                    } else {
                        uint32_t h = ((uint32_t)sx * 73856093u) ^ ((uint32_t)sy * 19349663u);
                        frame = atlas->wall_trans_frame + (h % atlas->wall_trans_count);
                    }
                    draw_sheet_frame_at(frame,
                        floorf((float)(sx * 16) - camera_x),
                        floorf((float)(sy * 16 - 8) - camera_y),
                        16.0f * NT_WORLD_SCALE, 16.0f * NT_WORLD_SCALE, 0);
                }
            }
        }
        if (atlas->wall_top_count) {
            for (sy = sy0; sy <= sy1; ++sy) {
                for (sx = sx0; sx <= sx1; ++sx) {
                    size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    uint8_t meta;
                    unsigned frame;
                    if (g_world_tiles.sub_kind[sidx] != NT_SUB_WALL) continue;
                    meta = g_world_tiles.sub_meta[sidx];
                    frame = atlas->wall_top_frame + ((unsigned)(meta & NT_SUB_META_FRAME_MASK) % atlas->wall_top_count);
                    draw_sheet_frame_at(frame,
                        floorf((float)(sx * 16) - camera_x),
                        floorf((float)(sy * 16 - 8) - camera_y),
                        16.0f * NT_WORLD_SCALE, 16.0f * NT_WORLD_SCALE, 0);
                }
            }
        }
        /* Layer 4c2: Area 3 Trap flamethrower blocks drawn ON TOP of their 16x16 WallTop */
        {
            C2D_SpriteSheet wsheet = active_world_sheet();
            size_t ti;
            for (ti = 0; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                const NtWorldProp *tp = &g_world_props.prop_storage[ti];
                const NtPropAtlasSprite *pspr;
                float px, py;
                if (!g_world_props.prop_used[ti] || !tp->def || tp->dead) continue;
                if (strcmp(tp->def->name, "Trap") != 0) continue;
                pspr = nt_area_prop_sprite_find(current_area_id(), "Trap");
                if (!pspr || !wsheet || !pspr->idle_count) continue;
                px = floorf((tp->x + 8.0f) * NT_WORLD_SCALE - camera_x);
                py = floorf(tp->y * NT_WORLD_SCALE - camera_y);
                if (px < -32.0f || py < -32.0f || px > 432.0f || py > 272.0f) continue;
                {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, wsheet, pspr->idle_frame);
                    if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
                        /* Center sprTrap (32x24) directly onto the 16x16 WallTop [tp->x..+16, tp->y-8..+8] */
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, px, py);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
        }
        /* Layer 4d: TopPot / TopDecal* (SubTopCont/Draw_0.gml:30-32) */
        if (atlas->top_decal_count) {
            uint16_t ti;
            for (ti = 0; ti < g_world_props.top_decal_count; ++ti) {
                const NtWorldDecal *d = &g_world_props.top_decals[ti];
                float dx = floorf(d->x * NT_WORLD_SCALE - (float)atlas->top_decal_origin_x - camera_x);
                float dy = floorf(d->y * NT_WORLD_SCALE - (float)atlas->top_decal_origin_y - camera_y);
                if (dx < -32.0f || dy < -32.0f || dx > 416.0f || dy > 256.0f) continue;
                draw_sheet_frame_native(atlas->top_decal_frame + (d->frame % atlas->top_decal_count), dx, dy);
            }
        }
        /* Layer 4e: Corridor Bones / Decals (SubTopCont/Draw_0.gml:34-40) */
        if (atlas->corridor_decal_count) {
            C2D_SpriteSheet wsheet = active_world_sheet();
            uint16_t bi;
            for (bi = 0; bi < g_world_props.bones_count; ++bi) {
                const NtWorldDecal *b = &g_world_props.bones[bi];
                unsigned frame = atlas->corridor_decal_frame + (b->frame % atlas->corridor_decal_count);
                float bx = floorf(b->x * NT_WORLD_SCALE - camera_x);
                float by = floorf(b->y * NT_WORLD_SCALE - camera_y);
                if (bx < -32.0f || by < -32.0f || bx > 416.0f || by > 256.0f) continue;
                if (wsheet && frame < C2D_SpriteSheetCount(wsheet)) {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, wsheet, frame);
                    if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
                        C2D_SpriteSetCenter(&sp,
                            (float)atlas->corridor_decal_origin_x / (float)sp.image.subtex->width,
                            (float)atlas->corridor_decal_origin_y / (float)sp.image.subtex->height);
                        C2D_SpriteSetPos(&sp, bx, by);
                        C2D_SpriteSetScale(&sp, (float)b->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
        }
    } else {
        for (y = 0; y < map_height; ++y) for (x = 0; x < map_width; ++x) {
            uint8_t tile = g_game.tiles[(size_t)y * (size_t)map_width + (size_t)x];
            float sx, sy;
            if (tile == NT_TILE_VOID) continue;
            sx = floorf((float)x * screen_tile - camera_x);
            sy = floorf((float)y * screen_tile - camera_y);
            if (sx < -screen_tile || sy < -screen_tile || sx > 400 || sy > 240) continue;
            if (tile == NT_TILE_FLOOR)
                draw_tile_sprite(&g_floor_sprite, g_floor_ready, sx, sy,
                    C2D_Color32(104, 80, 52, 255));
            else
                draw_tile_sprite(&g_wall_sprite, g_wall_ready, sx, sy,
                    C2D_Color32(43, 49, 59, 255));
        }
        {
            DrawContext context = { camera_x, camera_y };
            nt_game_draw(&g_game, draw_game_entity, &context);
        }
        if (g_wall_top_ready) {
            for (y = 0; y < map_height; ++y) for (x = 0; x < map_width; ++x) {
                float sx, sy;
                if (g_game.tiles[(size_t)y * (size_t)map_width + (size_t)x] != NT_TILE_WALL) continue;
                sx = floorf((float)x * screen_tile - camera_x);
                sy = floorf((float)y * screen_tile - camera_y);
                if (sx < -screen_tile || sy < -screen_tile || sx > 400 || sy > 240) continue;
                draw_tile_sprite(&g_wall_top_sprite, true, sx, floorf(sy - 8.0f * NT_WORLD_SCALE), 0);
            }
        }
    }
    {
        C2D_Text label;
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&label, g_text_buffer, "runtime C99");
        C2D_DrawText(&label, C2D_WithColor, 6, 5, 0.5f, 0.55f, 0.55f,
            C2D_Color32(255, 255, 255, 255));
    }
    /* Top-screen GML crosshair (objects/TopCont/Draw_0.gml:48-67):
       ONLY active when C-Stick (New 3DS) or Circle Pad Pro (Old 3DS) is moved;
       smoothly lerps world position (0.8 active / 0.1 idle) and fades alpha (0.4 lerp) using sprCrosshair. */
    if (g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode &&
        player && player->hp > 0 && !g_game.portal_player_hidden) {
        const float rad = g_game.aim_degrees * 0.0174532925f;
        const float target_wx = player_x + cosf(rad) * (16.0f + g_cstick_aim_dist);
        const float target_wy = player_y - sinf(rad) * (16.0f + g_cstick_aim_dist);
        if (!g_crosshair_initialized) {
            g_crosshair_world_x = target_wx;
            g_crosshair_world_y = target_wy;
            g_crosshair_initialized = true;
        }
        g_crosshair_alpha += ((g_cstick_crosshair_active ? 5.0f : 0.0f) - g_crosshair_alpha) * 0.4f;
        if (g_crosshair_alpha < 0.01f) g_crosshair_alpha = 0.0f;
        g_crosshair_world_x += (target_wx - g_crosshair_world_x) * (g_cstick_crosshair_active ? 0.8f : 0.1f);
        g_crosshair_world_y += (target_wy - g_crosshair_world_y) * (g_cstick_crosshair_active ? 0.8f : 0.1f);
        if (g_crosshair_alpha > 0.02f) {
            const float alpha_f = g_crosshair_alpha > 1.0f ? 1.0f : g_crosshair_alpha;
            const u8 alpha_u8 = (u8)(alpha_f * 255.0f);
            const float sx = floorf(g_crosshair_world_x * NT_WORLD_SCALE - camera_x);
            const float sy = floorf(g_crosshair_world_y * NT_WORLD_SCALE - camera_y);
            if (g_char_sheet && nt_charselect_atlas.crosshair_count &&
                nt_charselect_atlas.crosshair_frame < C2D_SpriteSheetCount(g_char_sheet)) {
                C2D_Sprite ch;
                C2D_ImageTint tint;
                memset(&ch, 0, sizeof(ch));
                C2D_SpriteFromSheet(&ch, g_char_sheet, nt_charselect_atlas.crosshair_frame);
                if (ch.image.tex && ch.image.subtex) {
                    C2D_PlainImageTint(&tint, C2D_Color32(255, 255, 255, alpha_u8), 0.0f);
                    C2D_SpriteSetPos(&ch,
                        sx - (float)nt_charselect_atlas.crosshair_origin_x * NT_WORLD_SCALE,
                        sy - (float)nt_charselect_atlas.crosshair_origin_y * NT_WORLD_SCALE);
                    C2D_SpriteSetScale(&ch, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSpriteTinted(&ch, &tint);
                }
            }
        }
    } else {
        g_crosshair_alpha = 0.0f;
        g_crosshair_initialized = false;
    }
    if (g_paused && g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
        C2D_Text pause_txt;
        float pw = 0.0f, ph = 0.0f;
        C2D_DrawRectSolid(80.0f, 70.0f, 0.9f, 240.0f, 100.0f, C2D_Color32(10, 14, 22, 215));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&pause_txt, g_text_buffer, nt_language_get(g_language, NT_TEXT_PAUSED));
        C2D_TextGetDimensions(&pause_txt, 0.55f, 0.55f, &pw, &ph);
        C2D_DrawText(&pause_txt, C2D_WithColor, 200.0f - pw * 0.5f, 120.0f - ph * 0.5f, 0.95f,
            0.55f, 0.55f, C2D_Color32(255, 240, 170, 255));
    }
}

static void render_loading(void)
{
    C2D_Text text;
    char message[96];
    const NtAreaParams *params = current_area_params();
    snprintf(message, sizeof(message), "Cargando area %s...",
        params ? params->name : "TODO(source)");
    C2D_TargetClear(g_top, C2D_Color32(13, 20, 30, 255));
    C2D_SceneBegin(g_top);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer, "runtime C99");
    C2D_DrawText(&text, C2D_WithColor, 12, 12, 0.5f, 0.8f, 0.8f,
        C2D_Color32(255, 255, 255, 255));
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer, message);
    C2D_DrawText(&text, C2D_WithColor, 12, 110, 0.5f, 0.7f, 0.7f,
        C2D_Color32(240, 230, 180, 255));
}

static void render_hud(unsigned fps)
{
    static char buffer[1024];
    C2D_Text text;
    const NtAreaParams *params = current_area_params();
    const NtWeaponData *weapon = nt_game_current_weapon(&g_game);
    const NtEntity *player = nt_game_player(&g_game);
    if (!g_language_confirmed) {
        const char *title = nt_language_get(g_language, NT_TEXT_PICK_LANGUAGE);
        const char *spanish = nt_language_get(g_language, NT_TEXT_SPANISH);
        const char *english = nt_language_get(g_language, NT_TEXT_ENGLISH);
        char selector[128];
        snprintf(selector, sizeof(selector), "%s", title);
        C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
        C2D_SceneBegin(g_bottom);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, selector);
        C2D_DrawText(&text, C2D_WithColor, 12, 28, 0.1f, 0.65f, 0.65f,
            C2D_Color32(235, 242, 250, 255));
        C2D_TextBufClear(g_text_buffer);
        snprintf(selector, sizeof(selector), "%s %s", g_language == NT_LANGUAGE_ES ? ">" : " ", spanish);
        C2D_TextParse(&text, g_text_buffer, selector);
        C2D_DrawText(&text, C2D_WithColor, 20, 68, 0.1f, 0.65f, 0.65f,
            C2D_Color32(235, 242, 250, 255));
        C2D_TextBufClear(g_text_buffer);
        snprintf(selector, sizeof(selector), "%s %s", g_language == NT_LANGUAGE_EN ? ">" : " ", english);
        C2D_TextParse(&text, g_text_buffer, selector);
        C2D_DrawText(&text, C2D_WithColor, 20, 100, 0.1f, 0.65f, 0.65f,
            C2D_Color32(235, 242, 250, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, nt_language_get(g_language, NT_TEXT_SELECTOR_HINT));
        C2D_DrawText(&text, C2D_WithColor, 12, 170, 0.1f, 0.55f, 0.55f,
            C2D_Color32(235, 242, 250, 255));
        return;
    }
    if (g_char_select_mode) {
        const NtPlayableCharacter *ch = &nt_playable_characters[
            g_selected_char_index % nt_playable_character_count];
        char line[128];
        C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
        C2D_SceneBegin(g_bottom);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_EN ? "SELECT CHARACTER" : "SELECCIONAR PERSONAJE");
        C2D_DrawText(&text, C2D_WithColor, 12.0f, 16.0f, 0.1f, 0.60f, 0.60f,
            C2D_Color32(255, 240, 140, 255));
        snprintf(line, sizeof(line), "%u/%u  %s",
            (unsigned)(g_selected_char_index + 1u), (unsigned)nt_playable_character_count, ch->name);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 12.0f, 52.0f, 0.1f, 0.65f, 0.65f,
            C2D_Color32(235, 242, 250, 255));
        snprintf(line, sizeof(line), "%s: %s",
            g_language == NT_LANGUAGE_EN ? "Passive" : "Pasiva", ch->passive_desc);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 12.0f, 96.0f, 0.1f, 0.44f, 0.44f,
            C2D_Color32(190, 235, 255, 255));
        snprintf(line, sizeof(line), "%s: %s",
            g_language == NT_LANGUAGE_EN ? "Active" : "Activa", ch->active_desc);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 12.0f, 126.0f, 0.1f, 0.44f, 0.44f,
            C2D_Color32(255, 220, 145, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_EN ? "Left/Right choose  |  A play  |  B back" :
                "Izq/Der elegir  |  A jugar  |  B volver");
        C2D_DrawText(&text, C2D_WithColor, 12.0f, 196.0f, 0.1f, 0.42f, 0.42f,
            C2D_Color32(180, 220, 190, 255));
        return;
    }
    if (g_gallery_mode) {
        static const char *const sec_es[3] = { "Enemigos", "Personajes", "Props" };
        static const char *const sec_en[3] = { "Enemies", "Characters", "Props" };
        char line[64];
        unsigned s;
        C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
        C2D_SceneBegin(g_bottom);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ? "GALERIA DE SPRITES" : "SPRITE GALLERY");
        C2D_DrawText(&text, C2D_WithColor, 12.0f, 14.0f, 0.1f, 0.62f, 0.62f,
            C2D_Color32(255, 240, 140, 255));
        for (s = 0u; s < 3u; ++s) {
            const char *lbl = (g_language == NT_LANGUAGE_ES) ? sec_es[s] : sec_en[s];
            const unsigned total = (s == 0u) ? gallery_enemy_total() :
                (s == 1u ? (unsigned)nt_playable_character_count : (unsigned)nt_prop_def_count);
            snprintf(line, sizeof(line), "%s %s (%u)",
                (g_gallery_section == s) ? ">" : " ", lbl, total);
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&text, g_text_buffer, line);
            C2D_DrawText(&text, C2D_WithColor, 18.0f, 54.0f + (float)s * 30.0f, 0.1f, 0.56f, 0.56f,
                (g_gallery_section == s) ? C2D_Color32(255, 245, 170, 255) : C2D_Color32(200, 220, 235, 255));
        }
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ?
                "L/R: cambiar seccion | Izq/Der: elemento\nArr/Abj: estado | B: volver al menu" :
                "L/R: switch section | Left/Right: item\nUp/Down: state | B: back to menu");
        C2D_DrawText(&text, C2D_WithColor, 12.0f, 170.0f, 0.1f, 0.42f, 0.42f,
            C2D_Color32(175, 215, 225, 255));
        return;
    }
    if (!g_start_mode_confirmed) {
        const char *title = nt_language_get(g_language, NT_TEXT_START_MODE_TITLE);
        const char *regular = nt_language_get(g_language, NT_TEXT_START_GAME);
        const char *debug_run = nt_language_get(g_language, NT_TEXT_DEBUG_RUN);
        const char *debug = nt_language_get(g_language, NT_TEXT_DEBUG_MAP);
        const char *gallery = nt_language_get(g_language, NT_TEXT_SPRITE_GALLERY);
        char line[64];
        C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
        C2D_SceneBegin(g_bottom);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, title);
        C2D_DrawText(&text, C2D_WithColor, 12, 24, 0.1f, 0.65f, 0.65f,
            C2D_Color32(235, 242, 250, 255));
        snprintf(line, sizeof(line), "%s %s", g_start_mode_cursor == 0u ? ">" : " ", regular);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 20, 64, 0.1f, 0.58f, 0.58f,
            C2D_Color32(235, 242, 250, 255));
        snprintf(line, sizeof(line), "%s %s", g_start_mode_cursor == 1u ? ">" : " ", debug_run);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 20, 92, 0.1f, 0.58f, 0.58f,
            C2D_Color32(255, 235, 160, 255));
        snprintf(line, sizeof(line), "%s %s", g_start_mode_cursor == 2u ? ">" : " ", debug);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 20, 120, 0.1f, 0.58f, 0.58f,
            C2D_Color32(235, 242, 250, 255));
        snprintf(line, sizeof(line), "%s %s", g_start_mode_cursor == 3u ? ">" : " ", gallery);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 20, 148, 0.1f, 0.58f, 0.58f,
            C2D_Color32(235, 242, 250, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            nt_language_get(g_language, NT_TEXT_SELECTOR_HINT));
        C2D_DrawText(&text, C2D_WithColor, 12, 186, 0.1f, 0.5f, 0.5f,
            C2D_Color32(190, 215, 225, 255));
        return;
    }
    if (g_debug_map_mode) {
        const char *name = g_debug_props_mode ?
            (params ? params->name : "PROPS") :
            (g_game.debug_enemy_name ? g_game.debug_enemy_name : "TODO(source)");
        C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
        C2D_SceneBegin(g_bottom);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_debug_props_mode ?
                (g_language == NT_LANGUAGE_ES ? "MAPA DEBUG — PROPS DESTRUCTIBLES" : "DEBUG MAP — DESTRUCTIBLE PROPS") :
                nt_language_get(g_language, NT_TEXT_DEBUG_TITLE));
        C2D_DrawText(&text, C2D_WithColor, 6, 6, 0.1f, 0.42f, 0.42f,
            C2D_Color32(255, 242, 190, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, name);
        C2D_DrawText(&text, C2D_WithColor, 6, 42, 0.1f, 0.55f, 0.55f,
            C2D_Color32(235, 242, 250, 255));
        if (!g_debug_props_mode) {
            char ind[64];
            if (nt_game_format_debug_indicator(&g_game, g_language == NT_LANGUAGE_EN,
                    ind, sizeof(ind)) > 0u) {
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&text, g_text_buffer, ind);
                C2D_DrawText(&text, C2D_WithColor, 6, 66, 0.1f, 0.40f, 0.40f,
                    C2D_Color32(140, 240, 255, 255));
            }
        }
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_debug_props_mode ?
                (g_language == NT_LANGUAGE_ES ? "L/R cambia zona" : "L/R change area") :
                nt_language_get(g_language, NT_TEXT_DEBUG_CELL_HINT));
        C2D_DrawText(&text, C2D_WithColor, 6, 88, 0.1f, 0.44f, 0.44f,
            C2D_Color32(190, 220, 230, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            nt_language_get(g_language, NT_TEXT_DEBUG_RESET_HINT));
        C2D_DrawText(&text, C2D_WithColor, 6, 116, 0.1f, 0.44f, 0.44f,
            C2D_Color32(190, 220, 230, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ? "SELECT: Enemigos / Props  |  Y: Arma" : "SELECT: Enemies / Props  |  Y: Weapon");
        C2D_DrawText(&text, C2D_WithColor, 6, 144, 0.1f, 0.42f, 0.42f,
            C2D_Color32(170, 230, 185, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            nt_language_get(g_language, NT_TEXT_DEBUG_FIRE_HINT));
        C2D_DrawText(&text, C2D_WithColor, 6, 196, 0.1f, 0.36f, 0.36f,
            C2D_Color32(190, 220, 230, 255));
        return;
    }
    {
        NtHudData hud;
        const NtWeaponData *secondary = nt_game_secondary_weapon(&g_game);
        memset(&hud, 0, sizeof(hud));
        hud.state = g_game.game_over ? NT_HUD_DEAD :
            (g_game.portal_active ? NT_HUD_PORTAL : NT_HUD_PLAYING);
        hud.area = params ? params->name : "TODO(source)";
        hud.weapon = weapon ? weapon->name : "TODO(source)";
        hud.secondary_weapon = secondary ? secondary->name : NULL;
        hud.ammo = weapon ? nt_language_ammo_label(g_language, weapon->ammo_type) : "";
        hud.subarea = (unsigned)g_subarea;
        hud.max_subarea = params ? (unsigned)params->max_subarea : 0u;
        hud.loops = (unsigned)g_loops;
        hud.hp = player && player->hp > 0 ? (unsigned)player->hp : 0u;
        hud.max_hp = g_game.player_max_hp;
        hud.seed = (unsigned long)g_level_seed;
        hud.floor_count = (unsigned)g_level.floor_count;
        hud.floor_goal = (unsigned)g_level.goal;
        hud.fps = fps; hud.fps_valid = g_fps_valid;
        hud.mode_60fps = g_mode_60fps;
        hud.cpu_avg_us = g_cpu_avg_us; hud.cpu_max_us = g_cpu_max_us;
        hud.gpu_avg_us = g_gpu_avg_us; hud.gpu_max_us = g_gpu_max_us;
        hud.enemies_live = (unsigned)nt_game_live_enemies(&g_game);
        hud.enemies_queued = (unsigned)nt_game_queued_enemies(&g_game);
        hud.enemies_logical = (unsigned)nt_game_logical_enemies(&g_game);
        hud.projectiles_live = (unsigned)g_game.projectile_pool.live;
        hud.projectiles_capacity = (unsigned)g_game.projectile_pool.capacity;
        hud.destroyed_wall = (unsigned long)g_game.projectiles_destroyed_wall;
        hud.destroyed_outside = (unsigned long)g_game.projectiles_destroyed_outside;
        hud.destroyed_life = (unsigned long)g_game.projectiles_destroyed_lifetime;
        hud.destroyed_level = (unsigned long)g_game.projectiles_cleared_on_level;
        hud.kills = (unsigned)g_game.enemies_killed;
        hud.deaths = (unsigned)g_game.player_deaths;
        hud.ammo_count = weapon && weapon->ammo_type < 6u ?
            (unsigned)g_game.ammo[weapon->ammo_type] : 0u;
        if (!nt_hud_format(buffer, sizeof(buffer), g_language, &hud))
            strcpy(buffer, "runtime C99\nHUD error");
    }
    C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
    C2D_SceneBegin(g_bottom);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer, buffer);
    {
        float width = 0.0f, height = 0.0f, scale = 0.34f;
        C2D_TextGetDimensions(&text, scale, scale, &width, &height);
        if (width > 194.0f) scale *= 194.0f / width;
        if (height * scale / 0.34f > 188.0f) scale *= 188.0f / (height * scale / 0.34f);
        C2D_DrawText(&text, C2D_WithColor, 5, 4, 0.1f, scale, scale,
        C2D_Color32(235, 242, 250, 255));
    }
    /* Bottom-screen right-side GML Player HP HUD (1.25x scale, bounds-checked against g_sheet). */
    {
        const NtAreaAtlas *atlas = current_atlas();
        const size_t sheet_count = g_sheet ? C2D_SpriteSheetCount(g_sheet) : 0u;
        const NtEntity *pl = nt_game_player(&g_game);
        const int hp = (pl && pl->hp > 0) ? (int)pl->hp : 0;
        const int max_hp = g_game.player_max_hp > 0.0f ? (int)g_game.player_max_hp : 8;
        const float hs = 1.25f;
        const float hx = 202.0f, hy = 8.0f;
        const float fg_w = max_hp > 0 ? 84.0f * hs * ((float)hp / (float)max_hp) : 0.0f;
        const float bg_w = max_hp > 0 ? 84.0f * hs * (g_game.player_last_hp / (float)max_hp) : 0.0f;
        const bool hurt = g_game.player_invulnerability_ticks > 0u;
        char hp_str[24];
        C2D_Text hp_txt;
        if (atlas && g_sheet && atlas->health_bar_count && atlas->health_bar_frame < sheet_count) {
            C2D_Sprite bar;
            memset(&bar, 0, sizeof(bar));
            C2D_SpriteFromSheet(&bar, g_sheet, atlas->health_bar_frame);
            if (bar.image.tex && bar.image.subtex) {
                C2D_SpriteSetPos(&bar, hx, hy);
                C2D_SpriteSetScale(&bar, hs, hs);
                C2D_DrawSprite(&bar);
            }
        } else {
            C2D_DrawRectSolid(hx, hy, 0.1f, 88.0f * hs, 14.0f * hs, C2D_Color32(30, 15, 20, 255));
        }
        if (atlas && g_sheet && atlas->health_fill_count >= 3u &&
            (size_t)atlas->health_fill_frame + 2u < sheet_count) {
            C2D_Sprite fill;
            if (bg_w > 0.0f) {
                memset(&fill, 0, sizeof(fill));
                C2D_SpriteFromSheet(&fill, g_sheet, atlas->health_fill_frame + 2u);
                if (fill.image.tex && fill.image.subtex && fill.image.subtex->width) {
                    C2D_SpriteSetPos(&fill, hx + 2.0f * hs, hy + 3.0f * hs);
                    C2D_SpriteSetScale(&fill, bg_w / (float)fill.image.subtex->width, hs);
                    C2D_DrawSprite(&fill);
                }
            }
            if (fg_w > 0.0f) {
                memset(&fill, 0, sizeof(fill));
                C2D_SpriteFromSheet(&fill, g_sheet, atlas->health_fill_frame + (hurt ? 0u : 1u));
                if (fill.image.tex && fill.image.subtex && fill.image.subtex->width) {
                    C2D_SpriteSetPos(&fill, hx + 2.0f * hs, hy + 3.0f * hs);
                    C2D_SpriteSetScale(&fill, fg_w / (float)fill.image.subtex->width, hs);
                    C2D_DrawSprite(&fill);
                }
            }
        }
        if (!hurt || (g_game.player_invulnerability_ticks & 1u)) {
            float tw = 0.0f, th = 0.0f;
            snprintf(hp_str, sizeof(hp_str), "%d/%d", hp, max_hp);
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&hp_txt, g_text_buffer, hp_str);
            C2D_TextGetDimensions(&hp_txt, 0.46f, 0.46f, &tw, &th);
            C2D_DrawText(&hp_txt, C2D_WithColor, hx + 44.0f * hs - tw * 0.5f, hy + 2.0f * hs, 0.2f,
                0.46f, 0.46f, C2D_Color32(255, 255, 255, 255));
        }
    }
    /* Right-side controls guide directly below the HP bar (Normal Run vs Debug Run). */
    {
        const char *ctrl = nt_language_get(g_language,
            g_debug_run_mode ? NT_TEXT_CONTROLS_DEBUG : NT_TEXT_CONTROLS_NORMAL);
        C2D_Text ctrl_txt;
        float cw = 0.0f, ch = 0.0f, cscale = 0.34f;
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&ctrl_txt, g_text_buffer, ctrl);
        C2D_TextGetDimensions(&ctrl_txt, cscale, cscale, &cw, &ch);
        if (cw > 118.0f) cscale *= 118.0f / cw;
        if (ch * (cscale / 0.34f) > 152.0f) cscale *= 152.0f / (ch * (cscale / 0.34f));
        C2D_DrawText(&ctrl_txt, C2D_WithColor, 198.0f, 34.0f, 0.15f, cscale, cscale,
            g_debug_run_mode ? C2D_Color32(255, 235, 165, 255) : C2D_Color32(205, 225, 240, 255));
        if (g_debug_run_mode) {
            char spr_line[32];
            C2D_Text spr_txt;
            snprintf(spr_line, sizeof(spr_line), "Sprites: %u", g_sprites_drawn_frame);
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&spr_txt, g_text_buffer, spr_line);
            C2D_DrawText(&spr_txt, C2D_WithColor, 198.0f, 148.0f, 0.15f, 0.36f, 0.36f,
                C2D_Color32(170, 235, 190, 255));
        }
    }
    {
        const NtAreaAtlas *atlas = current_atlas();
        const unsigned types[5] = {1u, 2u, 3u, 4u, 5u};
        const unsigned icon_frames[5] = {atlas ? atlas->ammo_bullet_frame : 0u,
            atlas ? atlas->ammo_shell_frame : 0u, atlas ? atlas->ammo_bolt_frame : 0u,
            atlas ? atlas->ammo_explosive_frame : 0u, atlas ? atlas->ammo_energy_frame : 0u};
        const unsigned icon_counts[5] = {atlas ? atlas->ammo_bullet_count : 0u,
            atlas ? atlas->ammo_shell_count : 0u, atlas ? atlas->ammo_bolt_count : 0u,
            atlas ? atlas->ammo_explosive_count : 0u, atlas ? atlas->ammo_energy_count : 0u};
        const unsigned bg_frames[5] = {atlas ? atlas->ammo_bullet_bg_frame : 0u,
            atlas ? atlas->ammo_shell_bg_frame : 0u, atlas ? atlas->ammo_bolt_bg_frame : 0u,
            atlas ? atlas->ammo_explosive_bg_frame : 0u, atlas ? atlas->ammo_energy_bg_frame : 0u};
        const unsigned bg_counts[5] = {atlas ? atlas->ammo_bullet_bg_count : 0u,
            atlas ? atlas->ammo_shell_bg_count : 0u, atlas ? atlas->ammo_bolt_bg_count : 0u,
            atlas ? atlas->ammo_explosive_bg_count : 0u, atlas ? atlas->ammo_energy_bg_count : 0u};
        unsigned i;
        for (i = 0; i < 5u; ++i) {
            const unsigned type = types[i];
            const float x = 20.0f + (float)i * 56.0f;
            const unsigned cap = nt_ammo_type_capacity[type];
            unsigned filled = 0u, icon_index = 0u, bg_index = 0u;
            char count_text[24];
            C2D_Text label;
            /* scripts/scrDrawPlayerHUD/scrDrawPlayerHUD.gml:217-229:
               frame 0 = full, frame (count-1) = empty -> draw (_frames - ceil(pct * _frames)). */
            if (icon_counts[i] > 1u) {
                const unsigned max_f = icon_counts[i] - 1u;
                if (cap && g_game.ammo[type] > 0u) {
                    const uint32_t clamped = g_game.ammo[type] > cap ? cap : g_game.ammo[type];
                    filled = (unsigned)((clamped * max_f + cap - 1u) / cap);
                    if (filled > max_f) filled = max_f;
                }
                icon_index = max_f - filled;
            }
            if (weapon && weapon->ammo_type == type) bg_index = 2u;
            else {
                const NtWeaponData *sec = nt_game_secondary_weapon(&g_game);
                if (sec && sec->ammo_type == type) bg_index = 1u;
            }
            if (atlas && g_sheet && bg_counts[i]) {
                C2D_Sprite bg;
                if (bg_index >= bg_counts[i]) bg_index = bg_counts[i] - 1u;
                C2D_SpriteFromSheet(&bg, g_sheet, bg_frames[i] + bg_index);
                C2D_SpriteSetPos(&bg, x + 8.0f, 196.0f);
                C2D_SpriteSetScale(&bg, 2.0f, 2.0f);
                C2D_DrawSprite(&bg);
            }
            if (atlas && g_sheet && icon_counts[i]) {
                C2D_Sprite icon;
                if (icon_index >= icon_counts[i]) icon_index = icon_counts[i] - 1u;
                C2D_SpriteFromSheet(&icon, g_sheet, icon_frames[i] + icon_index);
                C2D_SpriteSetPos(&icon, x + 8.0f, 196.0f);
                C2D_SpriteSetScale(&icon, 2.0f, 2.0f);
                C2D_DrawSprite(&icon);
            }
            snprintf(count_text, sizeof(count_text), "%u/%u",
                (unsigned)g_game.ammo[type], cap);
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&label, g_text_buffer, count_text);
            C2D_DrawText(&label, C2D_WithColor, x + 2.0f, 224.0f, 0.1f, 0.32f, 0.32f,
                weapon && weapon->ammo_type == type ? C2D_Color32(255, 238, 120, 255) :
                C2D_Color32(235, 242, 250, 255));
        }
    }
}

int main(void)
{
    bool running = true;
    bool pending_fire = false, pending_weapon = false, pending_pickup = false;
    unsigned fps = 0, fps_frames = 0, vsync_index = 0;
    unsigned fps_min_5s = UINT_MAX, fps_max_5s = 0, fps_sum_5s = 0, fps_windows_5s = 0;
    unsigned log_cpu_sum = 0, log_cpu_max = 0, log_gpu_sum = 0, log_gpu_max = 0, log_samples = 0;
    unsigned peak_cpu_us = 0, peak_gpu_us = 0;
    char peak_cpu_cause[24] = "none", peak_gpu_cause[24] = "none";
    u64 fps_window = 0, previous_tick, log_window = 0;
    FILE *log_file;
    Result romfs_result, irrst_result;
    gfxInitDefault();
    irrst_result = irrstInit();
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) { gfxExit(); return 1; }
    if (!C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 2)) { C3D_Fini(); gfxExit(); return 1; }
    romfs_result = romfsInit();
    C2D_Prepare();
    g_top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    g_bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    g_text_buffer = C2D_TextBufNew(1024);
    enumerate_areas();
    if (!g_top || !g_bottom || !g_text_buffer || !g_area_id_count) running = false;
    g_char_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.characters_romfs_path);
    g_seed = next_random_seed();
    nt_game_init(&g_game, g_seed);
    g_game_ready = true;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true; g_transition_load_atlas = true;
    g_transition_from = g_transition_to = current_area_id();
    fps_window = svcGetSystemTick();
    previous_tick = fps_window;
    log_window = fps_window;
    log_file = fopen("sdmc:/nt3ds_log.txt", "w");
    if (log_file) {
        fputs("NT3DS runtime log; time units us; GPU time from citro3d in ms converted to us\n", log_file);
        fflush(log_file);
        fclose(log_file);
    }
    diagnostic_checkpoint("startup");
    while (running && aptMainLoop()) {
        u64 loop_tick = svcGetSystemTick();
        u32 down, held;
        circlePosition circle, cstick;
        touchPosition touch;
        NtRawInput raw_input;
        NtInputIntent intent;
        NtGameInput game_input;
        unsigned frame_cpu_us = 0;
        const char *frame_cause = "normal";
        const bool in_normal_run = g_language_confirmed && g_start_mode_confirmed &&
            !g_debug_map_mode && !g_gallery_mode && !g_char_select_mode && !g_debug_run_mode;
        hidScanInput();
        down = hidKeysDown();
        held = hidKeysHeld();
        hidCircleRead(&circle);
        memset(&cstick, 0, sizeof(cstick));
        hidCstickRead(&cstick);
        hidTouchRead(&touch);
        memset(&raw_input, 0, sizeof(raw_input));
        raw_input.circle_x = (float)circle.dx / 156.0f;
        raw_input.circle_y = -(float)circle.dy / 156.0f;
        raw_input.cstick_x = (float)cstick.dx / 156.0f;
        raw_input.cstick_y = -(float)cstick.dy / 156.0f;
        {
            const float csmag2 = raw_input.cstick_x * raw_input.cstick_x +
                raw_input.cstick_y * raw_input.cstick_y;
            if (csmag2 >= 0.18f * 0.18f) {
                float mag = sqrtf(csmag2);
                if (mag > 1.0f) mag = 1.0f;
                g_cstick_crosshair_active = true;
                g_cstick_aim_dist = mag * 48.0f;
            } else {
                g_cstick_crosshair_active = false;
                if (held & KEY_TOUCH) g_crosshair_alpha = 0.0f;
            }
        }
        raw_input.up = (held & KEY_UP) != 0; raw_input.down = (held & KEY_DOWN) != 0;
        raw_input.left = (held & KEY_LEFT) != 0; raw_input.right = (held & KEY_RIGHT) != 0;
        raw_input.touch_active = (held & KEY_TOUCH) != 0;
        raw_input.touch_x = (float)touch.px; raw_input.touch_y = (float)touch.py;
        if (in_normal_run) {
            /* Normal Run remapping: R=Fire, A=Pickup, B=Swap weapon, SELECT=Pause, START=Menu. */
            raw_input.fire_held = (held & KEY_R) != 0;
            if (down & KEY_R) { raw_input.fire_pressed = true; pending_fire = true; }
            if (down & KEY_A) {
                raw_input.pickup_pressed = true; pending_pickup = true;
                if (g_game.game_over) pending_fire = true;
            }
            if (down & KEY_B) { raw_input.cycle_weapon = true; pending_weapon = true; }
            if (down & KEY_SELECT) { g_paused = !g_paused; }
            if (down & KEY_START) {
                raw_input.quit = true;
                g_paused = false;
                g_start_mode_confirmed = false;
                g_debug_map_mode = false;
                g_debug_run_mode = false;
                g_gallery_mode = false;
                leave_sprite_gallery();
                g_start_mode_cursor = 0u;
                pending_fire = pending_weapon = pending_pickup = false;
                nt_game_clear_transients(&g_game);
            }
        } else {
            size_t binding;
            raw_input.fire_held = (held & KEY_A) != 0;
            for (binding = 0; binding < NT_CONTROL_TABLE_COUNT; ++binding) {
                if ((down & NT_CONTROL_TABLE[binding].key) != NT_CONTROL_TABLE[binding].key) continue;
                switch (NT_CONTROL_TABLE[binding].action) {
                case NT_CONTROL_FIRE: raw_input.fire_pressed = true; pending_fire = true; break;
                case NT_CONTROL_PICKUP:
                    if (g_debug_map_mode && g_start_mode_confirmed) {
                        g_game.debug_map_active = 0u;
                        g_debug_map_mode = false;
                        g_paused = false;
                        g_start_mode_confirmed = false;
                        begin_level_reload();
                    } else { raw_input.pickup_pressed = true; pending_pickup = true; }
                    break;
                case NT_CONTROL_NEXT_AREA:
                    if (g_debug_map_mode && g_start_mode_confirmed) {
                        if (g_debug_props_mode) step_debug_props_area(-1);
                        else step_debug_enemy(-1);
                    } else raw_input.next_area = true;
                    break;
                case NT_CONTROL_NEXT_SUBAREA:
                    if (g_debug_map_mode && g_start_mode_confirmed) {
                        if (g_debug_props_mode) step_debug_props_area(1);
                        else step_debug_enemy(1);
                    } else raw_input.next_subarea = true;
                    break;
                case NT_CONTROL_REGENERATE:
                    if (g_debug_map_mode && g_start_mode_confirmed) {
                        if (g_debug_props_mode) (void)begin_debug_props_room();
                        else (void)begin_debug_enemy_cell();
                    } else raw_input.regenerate = true;
                    break;
                case NT_CONTROL_CYCLE: raw_input.cycle_weapon = true; pending_weapon = true; break;
                case NT_CONTROL_QUIT:
                    raw_input.quit = true;
                    g_paused = false;
                    if (g_char_select_mode) {
                        g_char_select_mode = false;
                        leave_char_select();
                        g_start_mode_cursor = g_debug_run_mode ? 1u : 0u;
                    }
                    if (g_start_mode_confirmed) {
                        g_start_mode_confirmed = false;
                        g_debug_map_mode = false;
                        g_debug_run_mode = false;
                        g_gallery_mode = false;
                        leave_sprite_gallery();
                        g_start_mode_cursor = 0u;
                        pending_fire = pending_weapon = pending_pickup = false;
                        nt_game_clear_transients(&g_game);
                    }
                    break;
                case NT_CONTROL_SELECT_MODE:
                    if (g_language_confirmed && g_start_mode_confirmed && !g_gallery_mode &&
                        !g_char_select_mode && !(held & KEY_Y)) {
                        if (g_debug_map_mode) {
                            g_debug_props_mode = !g_debug_props_mode;
                            if (g_debug_props_mode) (void)begin_debug_props_room();
                            else (void)begin_debug_enemy_cell();
                        } else {
                            g_paused = !g_paused;
                        }
                    }
                    break;
                }
            }
        }
        if (g_gallery_mode) {
            if (down & KEY_B) {
                g_gallery_mode = false;
                leave_sprite_gallery();
                g_start_mode_confirmed = false;
                g_start_mode_cursor = 2u;
            }
            if (down & KEY_R) {
                g_gallery_section = (g_gallery_section + 1u) % 3u;
                g_gallery_state = 0u;
                if (g_gallery_section == 0u || g_gallery_section == 2u) sync_gallery_area_atlas();
            }
            if (down & KEY_L) {
                g_gallery_section = (g_gallery_section + 2u) % 3u;
                g_gallery_state = 0u;
                if (g_gallery_section == 0u || g_gallery_section == 2u) sync_gallery_area_atlas();
            }
            if (g_gallery_section == 2u) {
                if ((down & KEY_LEFT) && nt_prop_def_count) {
                    g_gallery_prop = (g_gallery_prop + (unsigned)nt_prop_def_count - 1u) %
                        (unsigned)nt_prop_def_count;
                    sync_gallery_area_atlas();
                }
                if ((down & KEY_RIGHT) && nt_prop_def_count) {
                    g_gallery_prop = (g_gallery_prop + 1u) % (unsigned)nt_prop_def_count;
                    sync_gallery_area_atlas();
                }
                if (down & KEY_UP) g_gallery_state = (g_gallery_state + 2u) % 3u;
                if (down & KEY_DOWN) g_gallery_state = (g_gallery_state + 1u) % 3u;
            } else if (g_gallery_section == 1u) {
                if ((down & KEY_LEFT) && nt_playable_character_count)
                    g_gallery_char = (g_gallery_char + (unsigned)nt_playable_character_count - 1u) %
                        (unsigned)nt_playable_character_count;
                if ((down & KEY_RIGHT) && nt_playable_character_count)
                    g_gallery_char = (g_gallery_char + 1u) % (unsigned)nt_playable_character_count;
                if (down & KEY_UP) g_gallery_state = (g_gallery_state + 3u) % 4u;
                if (down & KEY_DOWN) g_gallery_state = (g_gallery_state + 1u) % 4u;
            } else {
                if ((down & KEY_LEFT) && gallery_enemy_total()) {
                    const unsigned total = gallery_enemy_total();
                    g_gallery_enemy = (g_gallery_enemy + total - 1u) % total;
                    sync_gallery_area_atlas();
                }
                if ((down & KEY_RIGHT) && gallery_enemy_total()) {
                    g_gallery_enemy = (g_gallery_enemy + 1u) % gallery_enemy_total();
                    sync_gallery_area_atlas();
                }
                if (down & KEY_UP) g_gallery_state = (g_gallery_state + 5u) % 6u;
                if (down & KEY_DOWN) g_gallery_state = (g_gallery_state + 1u) % 6u;
            }
            memset(&raw_input, 0, sizeof(raw_input));
        }
        intent = nt_input_resolve(&raw_input, g_game.aim_degrees);
        if (!g_language_confirmed) {
            int direction = 0;
            if ((held & KEY_UP) || circle.dy > 60) direction = -1;
            else if ((held & KEY_DOWN) || circle.dy < -60) direction = 1;
            g_language = nt_language_move(g_language, direction);
            if (intent.fire_pressed) {
                g_language_confirmed = true;
                diagnostic_checkpoint(g_language == NT_LANGUAGE_EN ? "language-en" : "language-es");
            }
        } else if (g_char_select_mode) {
            if ((down & KEY_LEFT) && nt_playable_character_count)
                g_selected_char_index = (g_selected_char_index +
                    (unsigned)nt_playable_character_count - 1u) %
                    (unsigned)nt_playable_character_count;
            else if ((down & KEY_RIGHT) && nt_playable_character_count)
                g_selected_char_index = (g_selected_char_index + 1u) %
                    (unsigned)nt_playable_character_count;
            if (down & KEY_B) {
                g_char_select_mode = false;
                leave_char_select();
                g_start_mode_cursor = 0u;
            } else if (intent.fire_pressed) {
                g_char_select_mode = false;
                leave_char_select();
                g_start_mode_confirmed = true;
                g_paused = false;
                g_seed = next_random_seed();
                nt_game_init(&g_game, g_seed);
                g_game.debug_run_godmode = g_debug_run_mode ? 1u : 0u;
                nt_game_set_character(&g_game,
                    nt_playable_characters[g_selected_char_index % nt_playable_character_count].race_id);
                reset_run_to_desert_l0();
            }
            pending_fire = false;
            pending_weapon = false;
            pending_pickup = false;
        } else if (!g_start_mode_confirmed) {
            if ((down & KEY_UP) || circle.dy > 60)
                g_start_mode_cursor = g_start_mode_cursor ? g_start_mode_cursor - 1u : 0u;
            else if ((down & KEY_DOWN) || circle.dy < -60)
                g_start_mode_cursor = g_start_mode_cursor < 3u ? g_start_mode_cursor + 1u : 3u;
            if (intent.fire_pressed) {
                g_debug_run_mode = g_start_mode_cursor == 1u;
                g_debug_map_mode = g_start_mode_cursor == 2u;
                g_gallery_mode = g_start_mode_cursor == 3u;
                g_paused = false;
                if (g_gallery_mode) {
                    enter_sprite_gallery();
                    g_start_mode_confirmed = false;
                } else if (g_debug_map_mode) {
                    g_start_mode_confirmed = true;
                    if (!begin_debug_enemy_cell()) {
                        g_debug_map_mode = false;
                        g_start_mode_confirmed = false;
                    }
                } else {
                    /* Start game (0=Normal Run, 1=Debug Run) -> open Character Select screen! */
                    g_char_select_mode = true;
                    enter_char_select();
                }
            }
            pending_fire = false;
            pending_weapon = false;
            pending_pickup = false;
        }
        if (g_language_confirmed && g_start_mode_confirmed && !g_gallery_mode &&
            g_debug_run_mode && (held & KEY_SELECT) && (held & KEY_Y) &&
            (down & KEY_Y)) {
            const size_t added = nt_game_spawn_stress_area(&g_game,
                (int16_t)current_area_id(), 96u, g_seed ^ (uint32_t)svcGetSystemTick());
            FILE *stress_log = fopen("sdmc:/nt3ds_log.txt", "a");
            if (stress_log) {
                fprintf(stress_log, "stress-spawn requested=96 accepted=%lu live=%lu queued=%lu logical=%lu\n",
                    (unsigned long)added, (unsigned long)nt_game_live_enemies(&g_game),
                    (unsigned long)nt_game_queued_enemies(&g_game),
                    (unsigned long)nt_game_logical_enemies(&g_game));
                fclose(stress_log);
            }
        }
        if (g_language_confirmed && g_start_mode_confirmed && !g_debug_map_mode && g_debug_run_mode && !g_paused) {
            if (intent.next_area) begin_area_change(1);
            if (intent.next_subarea) begin_subarea_change(1);
            if (intent.regenerate) {
                ++g_seed;
                begin_level_reload();
            }
        }
        ++vsync_index;
        if (!g_mode_60fps && (vsync_index & 1u)) {
            gspWaitForVBlank();
            continue;
        }
        if (!C3D_FrameBegin(C3D_FRAME_SYNCDRAW)) {
            previous_tick = loop_tick;
            continue;
        }
        {
            static bool first_gameplay_frame_logged;
            const u64 cpu_start_tick = svcGetSystemTick();
            if (g_language_confirmed && !g_loading_frames && !first_gameplay_frame_logged) {
                diagnostic_checkpoint("first-gameplay-frame");
                first_gameplay_frame_logged = true;
            }
            if (intent.next_area || intent.next_subarea) frame_cause = "area-change";
            if (down & KEY_X) frame_cause = "regenerate";
            if (down & KEY_B) frame_cause = "fire";
            advance_transition();
        memset(&game_input, 0, sizeof(game_input));
        if (g_language_confirmed && g_start_mode_confirmed && !g_loading_frames) {
            game_input.move_x = intent.move_x;
            game_input.move_y = intent.move_y;
            game_input.fire_pressed = pending_fire;
            game_input.fire_held = intent.fire_held;
            game_input.change_weapon = pending_weapon;
            game_input.aim_valid = intent.aim_valid;
            game_input.aim_degrees = intent.aim_degrees;
        }
        if (loop_tick >= previous_tick) g_logic_accum_ticks += loop_tick - previous_tick;
        previous_tick = loop_tick;
        if (g_loading_frames || !g_language_confirmed || g_paused) g_logic_accum_ticks = 0;
        else if (g_gallery_mode || g_char_select_mode) {
            while (g_logic_accum_ticks >= LOGIC_TICK_TICKS) {
                g_enemy_anim_accum += 0.4f; /* objects/enemy/Create_0.gml:3 */
                g_logic_accum_ticks -= LOGIC_TICK_TICKS;
            }
        } else if (!g_start_mode_confirmed) g_logic_accum_ticks = 0;
        else while (g_logic_accum_ticks >= LOGIC_TICK_TICKS) {
            if (g_game.game_over && game_input.fire_pressed && !g_debug_map_mode) {
                /* On death restart, generate a fresh random seed and preserve character. */
                const uint8_t race = g_game.player_race_id;
                g_seed = next_random_seed();
                nt_game_init(&g_game, g_seed);
                g_game.debug_run_godmode = g_debug_run_mode ? 1u : 0u;
                nt_game_set_character(&g_game, race);
                reset_run_to_desert_l0();
                g_logic_accum_ticks = 0;
                pending_fire = false;
                break;
            }
            if (pending_pickup) {
                (void)nt_game_pickup_nearest(&g_game);
                pending_pickup = false;
            }
            nt_game_step(&g_game, game_input);
            nt_world_props_step(&g_world_props);
            /* Trap/Alarm_0.gml + Step_0.gml: Scrapyards flamethrower block alternates Left/Right & Up/Down */
            if ((!g_debug_map_mode || (!g_debug_props_mode && g_game.debug_enemy_name &&
                strcmp(g_game.debug_enemy_name, "Trap") == 0)) &&
                g_world_tiles_ready && !g_game.portal_active) {
                size_t ti;
                for (ti = 0; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                    NtWorldProp *tp = &g_world_props.prop_storage[ti];
                    int sx, sy;
                    if (!g_world_props.prop_used[ti] || !tp->def || tp->dead) continue;
                    if (strcmp(tp->def->name, "Trap") != 0) continue;
                    sx = (int)floorf(tp->x / 16.0f);
                    sy = (int)floorf(tp->y / 16.0f);
                    if (!nt_world_sub_is_wall(&g_world_tiles, sx, sy)) {
                        /* Trap/Step_0.gml:27: destroy Trap if its 16x16 wall was blown up! */
                        NtHandle h = { (uint16_t)ti, g_world_props.prop_generations[ti] };
                        (void)nt_pool_release(&g_world_props.prop_pool, h);
                        continue;
                    }
                    if (tp->trap_alarm > 0u) {
                        --tp->trap_alarm;
                    } else {
                        tp->trap_side = (uint8_t)(!tp->trap_side);
                        tp->trap_alarm = 90u; /* Trap/Alarm_0.gml:3 */
                        tp->trap_fire = 45u;  /* Trap/Alarm_0.gml:4 */
                    }
                    if (tp->trap_fire > 0u) {
                        /* Trap/Step_0.gml:4-22: fire TrapFire from exact GML nozzle offsets */
                        if ((tp->trap_fire & 1u) == 0u) {
                            if (tp->trap_side) {
                                if (!nt_world_sub_is_wall(&g_world_tiles, sx - 1, sy))
                                    nt_game_spawn_trap_fire(&g_game, tp->x - 4.0f, tp->y + 2.0f, 180.0f);
                                if (!nt_world_sub_is_wall(&g_world_tiles, sx + 1, sy))
                                    nt_game_spawn_trap_fire(&g_game, tp->x + 20.0f, tp->y + 2.0f, 0.0f);
                            } else {
                                if (!nt_world_sub_is_wall(&g_world_tiles, sx, sy - 1))
                                    nt_game_spawn_trap_fire(&g_game, tp->x + 8.0f, tp->y - 8.0f, 90.0f);
                                if (!nt_world_sub_is_wall(&g_world_tiles, sx, sy + 1))
                                    nt_game_spawn_trap_fire(&g_game, tp->x + 8.0f, tp->y + 16.0f, 270.0f);
                            }
                        }
                        --tp->trap_fire;
                    }
                }
            }
            /* SnowBot/Collision_Car.gml:1-33: SnowBot picks up live Car/FrozenCar -> becomes SnowBotCar */
            {
                size_t ci;
                for (ci = 0; ci < NT_WORLD_PROP_CAPACITY; ++ci) {
                    NtWorldProp *cp;
                    if (!g_world_props.prop_used[ci]) continue;
                    cp = &g_world_props.prop_storage[ci];
                    if (!cp->def || cp->dead) continue;
                    if (strcmp(cp->def->name, "Car") != 0 &&
                        strcmp(cp->def->name, "FrozenCar") != 0) continue;
                    if (nt_game_try_snowbot_pickup_car(&g_game, cp->x, cp->y, 18.0f,
                            strcmp(cp->def->name, "Car") == 0)) {
                        NtHandle h;
                        h.index = (uint16_t)ci;
                        h.generation = g_world_props.prop_generations[ci];
                        (void)nt_pool_release(&g_world_props.prop_pool, h);
                    }
                }
            }
            {
                size_t pi;
                for (pi = 0; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
                    NtGameProjectile *pr;
                    float rad;
                    int32_t dmg;
                    NtPropHitResult hr;
                    if (!g_game.projectile_used[pi]) continue;
                    pr = &g_game.projectile_storage[pi];
                    if (pr->fading) continue;
                    rad = pr->area_effect ? pr->effect_radius : (pr->slash ? 14.0f : 5.0f);
                    dmg = (int32_t)(pr->damage > 1.0f ? pr->damage : 1.0f);
                    hr = nt_world_props_damage_circle(&g_world_props, pr->x, pr->y, rad, dmg,
                        g_level_seed ^ (uint32_t)pi);
                    if (hr.hit) {
                        if (!pr->slash && !pr->area_effect && !pr->bolt) {
                            /* Properly release allied & enemy projectiles from NtPool so no sprite freezes! */
                            nt_game_destroy_projectile(&g_game, pi);
                        }
                        if (hr.destroyed) {
                            if (hr.fx == NT_PROP_FX_DROP_PIZZA_HP) {
                                if (((g_level_seed ^ (uint32_t)hr.x) % 5u) == 0u)
                                    (void)nt_game_add_pickup(&g_game, NT_PICKUP_HEALTH, hr.x, hr.y, 12.0f, 0u, 2);
                            } else if (hr.fx == NT_PROP_FX_DROP_COCOON) {
                                /* Cocoon/Destroy_0.gml:1-2: 1/3 Gator, else scrDrop(30, 0) (30% drop, 70% nothing) */
                                uint32_t roll = (g_level_seed ^ (uint32_t)hr.x ^ ((uint32_t)pi << 8));
                                if ((roll % 3u) == 0u) {
                                    (void)nt_game_spawn_enemy(&g_game, "Gator", hr.x, hr.y, g_level_seed ^ (uint32_t)pi);
                                } else if (((roll / 3u) % 10u) < 3u) {
                                    (void)nt_game_add_pickup(&g_game, NT_PICKUP_AMMO, hr.x, hr.y, 12.0f, 0u, 8);
                                }
                            } else if (hr.fx == NT_PROP_FX_SPAWN_FREAKS) {
                                unsigned fi;
                                for (fi = 0; fi < 3u; ++fi)
                                    (void)nt_game_spawn_enemy(&g_game, "Freak",
                                        hr.x + (float)((int)fi - 1) * 10.0f, hr.y, g_level_seed + fi);
                            } else if (hr.fx == NT_PROP_FX_EXPLOSION) {
                                nt_game_spawn_explosion(&g_game, hr.x, hr.y, 32.0f, 10.0f, 0u);
                            } else if (hr.fx == NT_PROP_FX_GREEN_EXPLOSION) {
                                nt_game_spawn_explosion(&g_game, hr.x, hr.y, 32.0f, 10.0f, 1u);
                            } else if (hr.fx == NT_PROP_FX_TOXIC_GAS) {
                                nt_game_spawn_explosion(&g_game, hr.x, hr.y, 28.0f, 8.0f, 3u);
                            } else if (hr.fx == NT_PROP_FX_WATER_MINE) {
                                nt_game_spawn_explosion(&g_game, hr.x, hr.y, 28.0f, 8.0f, 4u);
                            } else if (hr.fx == NT_PROP_FX_SPAWN_SNOWBANDITS) {
                                unsigned bi;
                                for (bi = 0; bi < 3u; ++bi)
                                    (void)nt_game_spawn_enemy(&g_game, "Bandit",
                                        hr.x + (float)((int)bi - 1) * 12.0f, hr.y, g_level_seed + bi);
                            }
                        }
                    }
                }
            }
            if (g_game.portal_transition_ready && !g_transition_pending) {
                const NtAreaParams *area_params = current_area_params();
                if (area_params && g_subarea < area_params->max_subarea) {
                    nt_game_on_level_advance(&g_game, (uint16_t)current_area_id(),
                        (uint16_t)(g_subarea + 1));
                    begin_subarea_change(1);
                } else {
                    const int from = current_area_id();
                    const uint16_t next_area = (from >= 0 && from < 7) ? (uint16_t)(from + 1) : 0u;
                    nt_game_on_level_advance(&g_game, next_area, 1u);
                    advance_world_after_portal();
                }
            }
            g_enemy_anim_accum += 0.4f; /* objects/enemy/Create_0.gml:3 */
            {
                const NtEntity *player = nt_game_player(&g_game);
                const NtAreaAtlas *atlas = current_atlas();
                if (player && (fabsf(player->vx) + fabsf(player->vy) > 0.05f) &&
                    atlas && atlas->player_walk_count) {
                    g_player_anim_accum += 0.4f; /* objects/Player/Create_0.gml:131 */
                    while (g_player_anim_accum >= 1.0f) {
                        g_player_anim_accum -= 1.0f;
                        g_player_walk_frame = (g_player_walk_frame + 1u) % atlas->player_walk_count;
                    }
                } else {
                    g_player_walk_frame = 0;
                    g_player_anim_accum = 0.0f;
                }
            }
            g_logic_accum_ticks -= LOGIC_TICK_TICKS;
            game_input.fire_pressed = false;
            game_input.change_weapon = false;
            pending_fire = false;
            pending_weapon = false;
            pending_pickup = false;
        }
        if (g_loading_frames) {
            render_loading();
            --g_loading_frames;
        } else if (g_char_select_mode) {
            render_char_select_top();
        } else if (g_gallery_mode) {
            render_animation_gallery();
        } else {
            render_top();
        }
        render_hud(fps);
        {
            static bool first_hud_logged;
            if (!first_hud_logged) {
                diagnostic_checkpoint("first-hud");
                first_hud_logged = true;
            }
        }
        {
            const u64 cpu_end_tick = svcGetSystemTick();
            frame_cpu_us = (unsigned)((cpu_end_tick - cpu_start_tick) / CPU_TICKS_PER_USEC);
        }
        C3D_FrameEnd(0);
        {
            const float gpu_ms = C3D_GetDrawingTime();
            const float citro_cpu_ms = C3D_GetProcessingTime();
            const float cmd_usage = C3D_GetCmdBufUsage();
            const unsigned gpu_us = gpu_ms > 0.0f ? (unsigned)(gpu_ms * 1000.0f) : 0;
            unsigned i, cpu_sum = 0, cpu_max = 0, gpu_sum = 0, gpu_max = 0;
            g_citro_cpu_us = citro_cpu_ms > 0.0f ? (unsigned)(citro_cpu_ms * 1000.0f) : 0;
            g_cmd_buffer_percent = cmd_usage > 0.0f ? (unsigned)(cmd_usage * 100.0f) : 0;
            g_cpu_samples[g_metric_next] = frame_cpu_us;
            g_gpu_samples[g_metric_next] = gpu_us;
            g_metric_next = (g_metric_next + 1u) % 120u;
            if (g_metric_count < 120u) ++g_metric_count;
            for (i = 0; i < g_metric_count; ++i) {
                cpu_sum += g_cpu_samples[i]; gpu_sum += g_gpu_samples[i];
                if (g_cpu_samples[i] > cpu_max) cpu_max = g_cpu_samples[i];
                if (g_gpu_samples[i] > gpu_max) gpu_max = g_gpu_samples[i];
            }
            g_cpu_avg_us = g_metric_count ? cpu_sum / g_metric_count : 0;
            g_cpu_max_us = cpu_max;
            g_gpu_avg_us = g_metric_count ? gpu_sum / g_metric_count : 0;
            g_gpu_max_us = gpu_max;
            g_projectile_outside_live = (unsigned)nt_game_live_projectiles_outside_level(&g_game);
            log_cpu_sum += frame_cpu_us; log_gpu_sum += gpu_us; ++log_samples;
            if (frame_cpu_us > log_cpu_max) log_cpu_max = frame_cpu_us;
            if (gpu_us > log_gpu_max) log_gpu_max = gpu_us;
            if (frame_cpu_us > 20000u && frame_cpu_us > peak_cpu_us) {
                peak_cpu_us = frame_cpu_us;
                strncpy(peak_cpu_cause, frame_cause, sizeof(peak_cpu_cause) - 1u);
                peak_cpu_cause[sizeof(peak_cpu_cause) - 1u] = '\0';
            }
            if (gpu_us > 20000u && gpu_us > peak_gpu_us) {
                peak_gpu_us = gpu_us;
                strncpy(peak_gpu_cause, frame_cause, sizeof(peak_gpu_cause) - 1u);
                peak_gpu_cause[sizeof(peak_gpu_cause) - 1u] = '\0';
            }
        }
        {
            u64 end_tick = svcGetSystemTick();
            ++fps_frames;
            if (end_tick - fps_window >= SYSCLOCK_ARM11) {
                fps = fps_frames;
                g_fps_valid = true;
                if (fps < fps_min_5s) fps_min_5s = fps;
                if (fps > fps_max_5s) fps_max_5s = fps;
                fps_sum_5s += fps; ++fps_windows_5s;
                fps_frames = 0;
                fps_window = end_tick;
            }
            if (end_tick - log_window >= (u64)SYSCLOCK_ARM11 * 5u) {
                log_file = fopen("sdmc:/nt3ds_log.txt", "a");
                if (log_file) {
                    fprintf(log_file,
                        "FPS min/avg/max=%u/%u/%u CPU avg/max=%u/%u us GPU avg/max=%u/%u us projectiles=%u enemies live/queued/logical=%lu/%lu/%lu peakCPU>20ms=%u us cause=%s peakGPU>20ms=%u us cause=%s destroy(wall/out/life/reset)=%lu/%lu/%lu/%lu\n",
                        fps_min_5s == UINT_MAX ? 0 : fps_min_5s,
                        fps_windows_5s ? fps_sum_5s / fps_windows_5s : 0,
                        fps_max_5s, log_samples ? log_cpu_sum / log_samples : 0,
                        log_cpu_max, log_samples ? log_gpu_sum / log_samples : 0,
                        log_gpu_max, (unsigned)g_game.projectile_pool.live,
                        (unsigned long)nt_game_live_enemies(&g_game),
                        (unsigned long)nt_game_queued_enemies(&g_game),
                        (unsigned long)nt_game_logical_enemies(&g_game),
                        peak_cpu_us, peak_cpu_cause, peak_gpu_us, peak_gpu_cause,
                        (unsigned long)g_game.projectiles_destroyed_wall,
                        (unsigned long)g_game.projectiles_destroyed_outside,
                        (unsigned long)g_game.projectiles_destroyed_lifetime,
                        (unsigned long)g_game.projectiles_cleared_on_level);
                    fclose(log_file);
                }
                fps_min_5s = UINT_MAX; fps_max_5s = fps_sum_5s = fps_windows_5s = 0;
                log_cpu_sum = log_cpu_max = log_gpu_sum = log_gpu_max = log_samples = 0;
                peak_cpu_us = peak_gpu_us = 0;
                strcpy(peak_cpu_cause, "none"); strcpy(peak_gpu_cause, "none");
                log_window = end_tick;
            }
        }
        }
    }
    leave_char_select();
    leave_sprite_gallery();
    if (g_char_sheet) { C2D_SpriteSheetFree(g_char_sheet); g_char_sheet = NULL; }
    unload_area_atlas();
    if (g_text_buffer) C2D_TextBufDelete(g_text_buffer);
    C2D_Fini();
    C3D_Fini();
    if (R_SUCCEEDED(romfs_result)) romfsExit();
    if (R_SUCCEEDED(irrst_result)) irrstExit();
    gfxExit();
    return 0;
}
