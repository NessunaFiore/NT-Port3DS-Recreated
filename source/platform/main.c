#include <3ds.h>
#include <citro2d.h>
#include <3ds/allocator/linear.h>
#include <malloc.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "nt3ds_input.h"
#include "nt_area_atlases.h"
#include "nt_area_params.h"
#include "nt_levelgen.h"
#include "nt_world_tiles.h"
#include "nt_world_props.h"
#include "nt_gameplay.h"
#include "nt_character_data.h"
#include "nt_ultra_data.h"
#include "nt_input.h"
#include "input_controls.h"
#include "language.h"
#include "nt_hud.h"

enum { MAP_W = 64, MAP_H = 128, MAP_CELLS = MAP_W * MAP_H, TILE_SIZE = 32 };
enum { MAKER_CAPACITY = 2048, LOADING_FRAMES = 6 };
static const float NT_WORLD_SCALE = 1.0f; /* 1 GameMaker room pixel -> 1 screen pixel. */

static uint8_t g_tiles[MAP_CELLS];
static uint8_t g_autoaim_percent = 0u; /* Hito 9: 0..100% (default 0% OFF) */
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
static C2D_SpriteSheet g_portal_sheet;
static C2D_SpriteSheet g_weapon_sheet;
static C2D_SpriteSheet g_mutation_sheet;
static C2D_SpriteSheet g_font_sheet;
static C2D_SpriteSheet g_charselect_sheet;
static C2D_SpriteSheet g_boss_sheet;
static C2D_SpriteSheet g_boss_throne_sheet;
static C2D_SpriteSheet g_boss_g1_sheet;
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
static unsigned g_gallery_enemy, g_gallery_state, g_gallery_section, g_gallery_char, g_gallery_prop, g_gallery_weapon, g_gallery_mutation;
static unsigned g_mutation_cursor;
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
static bool g_debug_weapons_mode;
static bool g_debug_bosses_mode;
static bool g_debug_events_mode;
static uint8_t g_debug_weapon_class;
static uint8_t g_debug_boss_cursor;
static uint8_t g_debug_event_cursor;
static uint8_t g_debug_secret_cursor;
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

static void on_world_wall_destroy(void *user, float x, float y, float radius, bool leave_scorch);

static bool begin_debug_weapon_room(void)
{
    bool ok;
    const int prev_area = current_area_id();
    g_area_index = 1; /* All 4 weapon rooms run in Desert (area 1) */
    g_subarea = 1;
    g_transition_pending = false;
    g_loading_frames = 0;
    if (prev_area != 1 || !g_sheet) {
        unload_area_atlas();
        load_area_atlas();
    }
    g_generation_ok = false;
    ok = nt_game_debug_weapon_room_start(&g_game, g_debug_weapon_class, g_seed);
    if (ok && g_game.tiles && g_game.map_width && g_game.map_height) {
        g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
            g_game.tiles, g_game.map_width, g_game.map_height,
            1, 1u, g_seed,
            g_floor_meta, sizeof(g_floor_meta),
            g_sub_kind, sizeof(g_sub_kind),
            g_sub_meta, sizeof(g_sub_meta));
    } else {
        g_world_tiles_ready = false;
    }
    nt_world_props_init(&g_world_props);
    nt_game_set_world_callbacks(&g_game, on_world_wall_destroy, NULL, NULL, NULL);
    return ok;
}

static void step_debug_weapon_class(int direction)
{
    g_debug_weapon_class = (uint8_t)((g_debug_weapon_class + NT_WEAPON_ROOM_COUNT +
        (direction < 0 ? (NT_WEAPON_ROOM_COUNT - 1u) : 1u)) % NT_WEAPON_ROOM_COUNT);
    (void)begin_debug_weapon_room();
}

static bool begin_debug_boss_room(void)
{
    bool ok;
    const int prev_area = current_area_id();
    g_area_index = 1; /* Desert arena for clean boss inspection */
    g_subarea = 1;
    g_transition_pending = false;
    g_loading_frames = 0;
    if (prev_area != 1 || !g_sheet) {
        unload_area_atlas();
        load_area_atlas();
    }
    g_generation_ok = false;
    ok = nt_game_debug_boss_room_start(&g_game, g_debug_boss_cursor, g_seed);
    if (ok && g_game.tiles && g_game.map_width && g_game.map_height) {
        g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
            g_game.tiles, g_game.map_width, g_game.map_height,
            1, 1u, g_seed,
            g_floor_meta, sizeof(g_floor_meta),
            g_sub_kind, sizeof(g_sub_kind),
            g_sub_meta, sizeof(g_sub_meta));
    } else {
        g_world_tiles_ready = false;
    }
    nt_world_props_init(&g_world_props);
    nt_game_set_world_callbacks(&g_game, on_world_wall_destroy, NULL, NULL, NULL);
    return ok;
}

static void step_debug_boss(int direction)
{
    g_debug_boss_cursor = (uint8_t)((g_debug_boss_cursor + (unsigned)NT_BOSS_COUNT +
        (direction < 0 ? ((unsigned)NT_BOSS_COUNT - 1u) : 1u)) % (unsigned)NT_BOSS_COUNT);
    (void)begin_debug_boss_room();
}

static bool begin_debug_event_room(void)
{
    bool ok;
    const int prev_area = current_area_id();
    g_area_index = 1;
    g_subarea = 1;
    g_transition_pending = false;
    g_loading_frames = 0;
    if (prev_area != 1 || !g_sheet) {
        unload_area_atlas();
        load_area_atlas();
    }
    g_generation_ok = false;
    ok = nt_game_debug_event_room_start(&g_game, g_debug_event_cursor, g_seed);
    if (ok && g_game.tiles && g_game.map_width && g_game.map_height) {
        g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
            g_game.tiles, g_game.map_width, g_game.map_height,
            1, 1u, g_seed,
            g_floor_meta, sizeof(g_floor_meta),
            g_sub_kind, sizeof(g_sub_kind),
            g_sub_meta, sizeof(g_sub_meta));
    } else {
        g_world_tiles_ready = false;
    }
    nt_world_props_init(&g_world_props);
    nt_game_set_world_callbacks(&g_game, on_world_wall_destroy, NULL, NULL, NULL);
    return ok;
}

static void step_debug_event(int direction)
{
    g_debug_event_cursor = (uint8_t)((g_debug_event_cursor + (unsigned)NT_SEVENT_COUNT +
        (direction < 0 ? ((unsigned)NT_SEVENT_COUNT - 1u) : 1u)) % (unsigned)NT_SEVENT_COUNT);
    (void)begin_debug_event_room();
}

static void enter_debug_secret_area(void)
{
    const NtSecretRouteDef *sr = nt_secret_route_by_index(g_debug_secret_cursor % nt_secret_route_count);
    const int from = current_area_id();
    size_t i;
    if (!sr) return;
    if (from < 100) {
        g_game.last_area_id = (int16_t)from;
        g_game.last_subarea = (uint8_t)(g_subarea > 0 ? g_subarea : 1);
    }
    g_debug_secret_cursor = (uint8_t)((g_debug_secret_cursor + 1u) % nt_secret_route_count);
    for (i = 0u; i < g_area_id_count; ++i)
        if (g_area_ids[i] == sr->area_id) { g_area_index = (int)i; break; }
    g_subarea = 1;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true;
    g_transition_load_atlas = (from != current_area_id());
    g_transition_stage = 0;
    g_transition_from = from;
    g_transition_to = current_area_id();
}

static const char *weapon_room_label(uint8_t room, bool english)
{
    static const char *const es[5] = {
        "SALA 1/5: BALAS",
        "SALA 2/5: CARTUCHOS Y VIROTES",
        "SALA 3/5: EXPLOSIVOS",
        "SALA 4/5: ENERGIA Y MELEE",
        "SALA 5/5: ARMAS DORADAS"
    };
    static const char *const en[5] = {
        "ROOM 1/5: BULLETS",
        "ROOM 2/5: SHELLS & BOLTS",
        "ROOM 3/5: EXPLOSIVES",
        "ROOM 4/5: ENERGY & MELEE",
        "ROOM 5/5: GOLDEN WEAPONS"
    };
    return english ? en[room % 5u] : es[room % 5u];
}

static const char *weapon_class_label(uint8_t cls, bool english)
{
    static const char *const es[6] = {
        "CUERPO A CUERPO", "BALAS", "CARTUCHOS", "VIROTES", "EXPLOSIVOS", "ENERGIA"
    };
    static const char *const en[6] = {
        "MELEE", "BULLETS", "SHELLS", "BOLTS", "EXPLOSIVES", "ENERGY"
    };
    return english ? en[cls % 6u] : es[cls % 6u];
}

static void on_world_wall_destroy(void *user, float x, float y, float radius, bool leave_scorch)
{
    (void)user;
    if (!g_world_tiles_ready || (g_debug_map_mode && !g_debug_weapons_mode && !g_debug_bosses_mode && !g_debug_events_mode)) return;
    if (nt_world_tiles_destroy_radius(&g_world_tiles, g_tiles, x, y, radius,
        g_level_seed ^ (uint32_t)x ^ ((uint32_t)y << 16)) > 0u) {
        nt_world_props_on_terrain_destroyed(&g_world_props, x, y, radius,
            g_level_seed ^ (uint32_t)x, leave_scorch);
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

static unsigned world_cb_explode_dead_props(void *user, float cx, float cy,
    float hw, float hh, void (*on_ex)(void *ctx, float x, float y), void *ctx)
{
    (void)user;
    return nt_world_props_explode_dead_in_rect(&g_world_props, cx, cy, hw, hh, on_ex, ctx);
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
        nt_world_tiles_add_small_walls(&g_world_tiles, g_tiles, start_px, start_py,
            max_sub, (uint16_t)g_loops, g_level_seed);
        nt_world_props_populate(&g_world_props, &g_world_tiles,
            g_tiles, MAP_W, MAP_H, start_px, start_py,
            (int16_t)current_area_id(), (uint8_t)g_subarea, max_sub, g_level_seed);
        nt_world_props_populate_fixed_structures(&g_world_props,
            (int16_t)current_area_id(), (uint8_t)g_subarea, max_sub,
            start_px, start_py,
            g_level.struct_x0, g_level.struct_y0,
            g_level.struct_x1, g_level.struct_y1, g_level_seed);
        if (current_area_id() == 100 && g_level.vault_statue_count > 0u) {
            nt_world_props_populate_vault_statues(&g_world_props,
                g_level.vault_statue_x, g_level.vault_statue_y,
                g_level.vault_statue_count, (float)g_level.struct_x0 * 32.0f + 16.0f);
        }
        if (current_area_id() == 6) {
            nt_world_props_populate_labs_servers(&g_world_props,
                g_candidate_flags, MAP_W, MAP_H, start_px, start_py, g_level_seed);
        }
        /* GenCont/Destroy_0.gml:68,105-110: arrival PortalClear (64x64, +/-32px walls + TopPot <=20px)
           runs identically on first game start and every area transition (does NOT destroy props). */
        if (nt_world_tiles_portal_clear(&g_world_tiles, g_tiles, start_px, start_py, 32.0f,
                g_level_seed ^ 0xA2210001u) > 0u) {
            nt_world_props_on_terrain_destroyed(&g_world_props, start_px, start_py, 32.0f,
                g_level_seed ^ 0xA2210002u, false);
        }
        nt_world_props_clear_top_decals_near(&g_world_props, start_px, start_py, 20.0f);
    }
    if (g_game_ready) {
        nt_game_set_level(&g_game, g_tiles, MAP_W, MAP_H,
            g_level.start_x, g_level.start_y);
        nt_game_set_area_id(&g_game, (int16_t)current_area_id());
        nt_game_set_world_callbacks(&g_game, on_world_wall_destroy,
            world_cb_is_walkable, world_cb_is_wall, NULL);
        nt_game_set_floor_friction_cb(&g_game, world_cb_floor_friction);
        nt_game_set_explode_props_cb(&g_game, world_cb_explode_dead_props);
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

static void unload_boss_sheets(void)
{
    if (g_boss_g1_sheet) { C2D_SpriteSheetFree(g_boss_g1_sheet); g_boss_g1_sheet = NULL; }
    if (g_boss_throne_sheet) { C2D_SpriteSheetFree(g_boss_throne_sheet); g_boss_throne_sheet = NULL; }
    if (g_boss_sheet) { C2D_SpriteSheetFree(g_boss_sheet); g_boss_sheet = NULL; }
}

static C2D_SpriteSheet ensure_boss_sheet(uint8_t sheet_idx)
{
    /* Lazy-load boss atlases on demand so Old 3DS linear RAM is not starved by 6 MiB of idle sheets. */
    C2D_SpriteSheet *slot = (sheet_idx == 2u) ? &g_boss_g1_sheet :
        ((sheet_idx == 1u) ? &g_boss_throne_sheet : &g_boss_sheet);
    const char *path = (sheet_idx == 2u) ? nt_boss_fx_atlas.g1_romfs_path :
        ((sheet_idx == 1u) ? nt_boss_throne_atlas_romfs_path : nt_boss_atlas_romfs_path);
    if (!*slot && path) {
        *slot = C2D_SpriteSheetLoad(path);
        if (*slot) {
            C2D_Image img = C2D_SpriteSheetGetImage(*slot, 0);
            if (img.tex) C3D_TexSetFilter(img.tex, GPU_NEAREST, GPU_NEAREST);
        }
    }
    return *slot;
}

static void unload_area_atlas(void)
{
    unsigned fi;
    unload_boss_sheets();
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
    /* Follows objects/GameCont/Other_5.gml:30-116 via core nt_game_resolve_next_stage(). */
    const int from = current_area_id();
    const NtAreaParams *p = nt_area_params_find(from, (unsigned)g_subarea);
    const int max_sub = p ? (int)p->max_subarea : 1;
    int target = 1, next_sub = 1;
    uint32_t next_loops = (uint32_t)g_loops;
    size_t i;
    nt_game_resolve_next_stage(&g_game, from, g_subarea, max_sub, next_loops,
        &target, &next_sub, &next_loops);
    nt_game_on_level_advance(&g_game, (uint16_t)target, (uint16_t)next_sub);
    g_loops = (unsigned)next_loops;
    for (i = 0; i < g_area_id_count; ++i)
        if (g_area_ids[i] == target) { g_area_index = (int)i; break; }
    if (i == g_area_id_count) g_area_index = 0;
    g_subarea = next_sub;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true;
    g_transition_load_atlas = (from != current_area_id());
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

typedef struct DeferredRavenDraw {
    const char *name;
    float sx, sy, angle, image_index;
} DeferredRavenDraw;
static DeferredRavenDraw g_deferred_ravens[8];
static size_t g_deferred_raven_count = 0u;

static void draw_player_back_weapon(float sx, float sy, float facing,
    const NtAreaAtlas *atlas)
{
    /* objects/Player/Draw_0.gml:54-57: draw secondary weapon on player's back (silver tint, 90 + 15*right). */
    const NtWeaponData *bwep = nt_game_secondary_weapon(&g_game);
    unsigned frame = atlas->revolver_frame;
    int16_t ox = atlas->revolver_origin_x, oy = atlas->revolver_origin_y;
    C2D_Sprite gun;
    C2D_ImageTint tint;
    if (!bwep || !atlas || !g_sheet || g_game.player_race_id == 7u) return; /* Steroids dual-wields */
    if (bwep->id == 4u) { frame = atlas->machinegun_frame; ox = atlas->machinegun_origin_x; oy = atlas->machinegun_origin_y; }
    else if (bwep->id == 5u) { frame = atlas->shotgun_frame; ox = atlas->shotgun_origin_x; oy = atlas->shotgun_origin_y; }
    else if (bwep->id == 6u) { frame = atlas->crossbow_frame; ox = atlas->crossbow_origin_x; oy = atlas->crossbow_origin_y; }
    else if (bwep->id == 7u) { frame = atlas->grenade_launcher_frame; ox = atlas->grenade_launcher_origin_x; oy = atlas->grenade_launcher_origin_y; }
    else if (bwep->id == 34u) { frame = atlas->plasma_gun_frame; ox = atlas->plasma_gun_origin_x; oy = atlas->plasma_gun_origin_y; }
    else if (bwep->id == 13u) { frame = atlas->shovel_frame; ox = atlas->shovel_origin_x; oy = atlas->shovel_origin_y; }
    C2D_SpriteFromSheet(&gun, g_sheet, frame);
    if (!gun.image.subtex) return;
    C2D_SpriteSetCenter(&gun, gun.image.subtex->width ?
        (float)ox / gun.image.subtex->width : 0.5f,
        gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
    C2D_SpriteSetPos(&gun, sx - facing * 2.0f * NT_WORLD_SCALE, sy);
    C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, facing < 0.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
    C2D_SpriteSetRotation(&gun, -(90.0f + 15.0f * facing) * 0.01745329252f);
    /* Player/Draw_0.gml:56: c_silver multiplicative tint (blend=0.0f preserves crisp black outlines). */
    C2D_PlainImageTint(&tint, C2D_Color32(192, 192, 192, 255), 0.0f);
    C2D_DrawSpriteTinted(&gun, &tint);
}

#define NT_WEP_CARD_X 76.0f
#define NT_WEP_CARD_Y 92.0f
#define NT_WEP_CARD_W 168.0f
#define NT_WEP_CARD_H 88.0f

static float nt_font_measure_width(float scale, const char *str)
{
    float w = 0.0f, max_w = 0.0f;
    const unsigned char *p = (const unsigned char *)str;
    if (!str) return 0.0f;
    while (*p) {
        uint16_t code;
        const NtFontGlyph *g;
        if (*p == '@' && p[1] != '\0') { p += 2; continue; }
        if (*p == '\n') { if (w > max_w) max_w = w; w = 0.0f; ++p; continue; }
        if ((*p & 0xE0u) == 0xC0u && p[1]) {
            code = (uint16_t)(((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu));
            p += 2;
        } else {
            code = *p++;
        }
        g = nt_font_glyph_find(code);
        w += (float)(g ? g->shift : 6u) * scale;
    }
    return w > max_w ? w : max_w;
}

static void draw_nt_font_text(float x, float y, float scale, const char *str, u32 default_col)
{
    /* Renders text using original GML fntM1 bitmap glyphs (nt3ds_font.t3x) with 1px black drop-shadow
       and GML @r/@g/@y/@w/@s/@b/@p color codes (draw_text_nt). */
    float cx = x, cy = y;
    u32 col = default_col;
    const unsigned char *p = (const unsigned char *)str;
    const size_t sheet_cnt = g_font_sheet ? C2D_SpriteSheetCount(g_font_sheet) : 0u;
    if (!str || !g_font_sheet || !sheet_cnt) return;
    while (*p) {
        uint16_t code;
        const NtFontGlyph *g;
        if (*p == '@' && p[1] != '\0') {
            unsigned char c = p[1];
            if (c == 'r') col = C2D_Color32(255, 80, 80, 255);
            else if (c == 'g') col = C2D_Color32(110, 245, 110, 255);
            else if (c == 'y') col = C2D_Color32(255, 235, 90, 255);
            else if (c == 'w') col = C2D_Color32(255, 255, 255, 255);
            else if (c == 's') col = C2D_Color32(195, 210, 225, 255);
            else if (c == 'b') col = C2D_Color32(110, 185, 255, 255);
            else if (c == 'p') col = C2D_Color32(210, 130, 255, 255);
            p += 2;
            continue;
        }
        if (*p == '\n') { cx = x; cy += 9.0f * scale; ++p; continue; }
        if ((*p & 0xE0u) == 0xC0u && p[1]) {
            code = (uint16_t)(((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu));
            p += 2;
        } else {
            code = *p++;
        }
        g = nt_font_glyph_find(code);
        if (!g && code >= 'a' && code <= 'z') g = nt_font_glyph_find((uint16_t)(code - 32u));
        if (g && g->code != 32u && g->frame < sheet_cnt) {
            C2D_Sprite sp;
            C2D_ImageTint sh_t, fg_t;
            C2D_SpriteFromSheet(&sp, g_font_sheet, g->frame);
            if (sp.image.subtex) {
                C2D_SpriteSetDepth(&sp, 0.96f);
                C2D_SpriteSetScale(&sp, scale, scale);
                C2D_PlainImageTint(&sh_t, C2D_Color32(0, 0, 0, 255), 1.0f);
                C2D_SpriteSetPos(&sp, cx + (float)g->offset * scale + scale, cy + scale);
                C2D_DrawSpriteTinted(&sp, &sh_t);
                C2D_PlainImageTint(&fg_t, col, 1.0f);
                C2D_SpriteSetPos(&sp, cx + (float)g->offset * scale, cy);
                C2D_DrawSpriteTinted(&sp, &fg_t);
            }
        }
        cx += (float)(g ? g->shift : 6u) * scale;
    }
}

static void draw_colored_gml_text(float x, float y, float z, float scale, const char *str, u32 default_col)
{
    (void)z;
    if (g_font_sheet) {
        draw_nt_font_text(x, y, scale * 2.5f, str, default_col);
        return;
    }
    /* Fallback to system font if nt3ds_font.t3x failed to load. */
    {
        float cx = x;
        u32 col = default_col;
        char seg[96];
        const char *p = str;
        if (!str) return;
        while (*p) {
            size_t len = 0u;
            if (*p == '@' && p[1] != '\0') {
                char c = p[1];
                if (c == 'r') col = C2D_Color32(255, 80, 80, 255);
                else if (c == 'g') col = C2D_Color32(110, 245, 110, 255);
                else if (c == 'y') col = C2D_Color32(255, 235, 90, 255);
                else if (c == 'w') col = C2D_Color32(255, 255, 255, 255);
                else if (c == 's') col = C2D_Color32(195, 210, 225, 255);
                else if (c == 'b') col = C2D_Color32(110, 185, 255, 255);
                else if (c == 'p') col = C2D_Color32(210, 130, 255, 255);
                p += 2;
                continue;
            }
            while (*p && *p != '@' && len + 1u < sizeof(seg)) seg[len++] = *p++;
            seg[len] = '\0';
            if (len > 0u) {
                C2D_Text t;
                float w = 0.0f, h = 0.0f;
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&t, g_text_buffer, seg);
                C2D_TextGetDimensions(&t, scale, scale, &w, &h);
                C2D_DrawText(&t, C2D_WithColor, cx, y, 0.2f, scale, scale, col);
                cx += w;
            }
        }
    }
}

static void draw_touch_weapon_card(void)
{
    const NtWeaponData *w = nt_game_nearest_weapon_pickup(&g_game);
    const NtWeaponAtlasEntry *wentry;
    const float cx = NT_WEP_CARD_X + NT_WEP_CARD_W * 0.5f;
    const float cy = NT_WEP_CARD_Y + NT_WEP_CARD_H * 0.5f - 4.0f;
    if (!w) return;
    /* Frameless centered large weapon sprite + name in original game font (fntM1), NO black box! */
    wentry = nt_weapon_atlas_find_id(w->id);
    if (g_weapon_sheet && wentry && wentry->count &&
        wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, g_weapon_sheet, wentry->frame);
        if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
            float sc = fminf(148.0f / (float)sp.image.subtex->width, 54.0f / (float)sp.image.subtex->height);
            if (sc > 3.2f) sc = 3.2f;
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, cx, cy);
            C2D_SpriteSetScale(&sp, sc, sc);
            C2D_DrawSprite(&sp);
        }
    }
    if (g_font_sheet) {
        const float tw = (float)strlen(w->name) * 6.0f;
        draw_nt_font_text(cx - tw * 0.5f, NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 1.0f, w->name,
            w->is_golden ? C2D_Color32(255, 230, 95, 255) : C2D_Color32(255, 245, 210, 255));
    } else {
        C2D_Text txt;
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&txt, g_text_buffer, w->name);
        C2D_DrawText(&txt, C2D_WithColor, NT_WEP_CARD_X + 8.0f, NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 0.3f,
            0.38f, 0.38f, w->is_golden ? C2D_Color32(255, 230, 95, 255) : C2D_Color32(255, 245, 210, 255));
    }
}

static void draw_player_weapon(float sx, float sy, float angle,
    const NtAreaAtlas *atlas)
{
    const NtWeaponData *weapon;
    const float recoil = g_game.weapon_recoil * NT_WORLD_SCALE;
    const NtWeaponAtlasEntry *wentry;
    C2D_SpriteSheet wsheet = g_sheet;
    unsigned frame = atlas->revolver_frame;
    if (g_game.players[0].active && g_game.players[0].unarmed) return;
    weapon = nt_game_current_weapon(&g_game);
    wentry = weapon ? nt_weapon_atlas_find_id(weapon->id) : NULL;
    int16_t ox = atlas->revolver_origin_x, oy = atlas->revolver_origin_y;
    C2D_Sprite gun;
    sx -= cosf(angle * 0.01745329252f) * recoil;
    sy += sinf(angle * 0.01745329252f) * recoil;
    if (g_weapon_sheet && wentry && wentry->count &&
        wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
        wsheet = g_weapon_sheet;
        frame = wentry->frame;
        ox = wentry->origin_x;
        oy = wentry->origin_y;
    } else if (weapon && weapon->id == 4u) {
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
    if (!wsheet || frame >= C2D_SpriteSheetCount(wsheet)) return;
    C2D_SpriteFromSheet(&gun, wsheet, frame);
    if (!gun.image.subtex) return;
    C2D_SpriteSetCenter(&gun, gun.image.subtex->width ?
        (float)ox / gun.image.subtex->width : 0.5f,
        gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
    /* C2D_SpriteSetCenter already aligns (ox, oy) to (sx, sy); do not double-subtract! */
    C2D_SpriteSetPos(&gun, sx, sy);
    if (weapon && weapon->is_melee) {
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
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return false;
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
        g_gallery_section == 2u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: PROPS (L/R: Seccion)" : "GALLERY: PROPS (L/R: Section)") :
        g_gallery_section == 3u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: ARMAS (L/R: Seccion)" : "GALLERY: WEAPONS (L/R: Section)") :
            (g_language == NT_LANGUAGE_ES ? "GALERIA: MUTACIONES Y RADS (L/R)" : "GALLERY: MUTATIONS & RADS (L/R)"));
    C2D_DrawText(&text, C2D_WithColor, 12, 12, 0.5f, 0.54f, 0.54f,
        C2D_Color32(255, 245, 210, 255));
    if (g_gallery_section == 4u) {
        const unsigned total_m = (unsigned)NT_MUTATION_COUNT + 3u;
        const unsigned idx = g_gallery_mutation % total_m;
        if (idx < NT_MUTATION_COUNT) {
            const NtMutationData *md = &nt_mutation_data[idx];
            if (g_mutation_sheet && nt_mutation_atlas.skill_icon_count > md->id &&
                (unsigned)(nt_mutation_atlas.skill_icon_frame + md->id) < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_Sprite sp;
                C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.skill_icon_frame + md->id);
                if (sp.image.subtex) {
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, 200.0f, 108.0f);
                    C2D_SpriteSetScale(&sp, 3.0f, 3.0f);
                    C2D_DrawSprite(&sp);
                }
            }
            snprintf(line, sizeof(line), "%u/%u %s", idx + 1u, total_m,
                g_language == NT_LANGUAGE_ES ? md->name_es : md->name_en);
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&text, g_text_buffer, line);
            C2D_DrawText(&text, C2D_WithColor, 10, 174, 0.5f, 0.44f, 0.44f,
                C2D_Color32(160, 245, 160, 255));
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&text, g_text_buffer,
                g_language == NT_LANGUAGE_ES ? md->desc_es : md->desc_en);
            C2D_DrawText(&text, C2D_WithColor, 10, 196, 0.5f, 0.40f, 0.40f,
                C2D_Color32(235, 242, 250, 255));
        } else {
            const unsigned ridx = idx - NT_MUTATION_COUNT;
            unsigned base = ridx == 0u ? nt_mutation_atlas.rad_frame :
                (ridx == 1u ? nt_mutation_atlas.big_rad_frame : nt_mutation_atlas.exp_bar_frame);
            unsigned cnt = ridx == 0u ? nt_mutation_atlas.rad_count :
                (ridx == 1u ? nt_mutation_atlas.big_rad_count : nt_mutation_atlas.exp_bar_count);
            if (g_mutation_sheet && cnt && base < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_Sprite sp;
                unsigned f = ((unsigned)(g_enemy_anim_accum * 0.5f)) % cnt;
                C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + f);
                if (sp.image.subtex) {
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, 200.0f, 108.0f);
                    C2D_SpriteSetScale(&sp, 3.5f, 3.5f);
                    C2D_DrawSprite(&sp);
                }
            }
            snprintf(line, sizeof(line), "%u/%u %s", idx + 1u, total_m,
                ridx == 0u ? "RAD (+1 XP)" : (ridx == 1u ? "BIG RAD (+10 XP)" : "EXP BAR (0..16)"));
            C2D_TextBufClear(g_text_buffer);
            C2D_TextParse(&text, g_text_buffer, line);
            C2D_DrawText(&text, C2D_WithColor, 10, 174, 0.5f, 0.44f, 0.44f,
                C2D_Color32(130, 255, 130, 255));
        }
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ? "L/R seccion | Izq/Der mutacion/rad" : "L/R section | Left/Right mutation/rad");
        C2D_DrawText(&text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
            C2D_Color32(175, 205, 225, 255));
    } else if (g_gallery_section == 3u && nt_arsenal_weapon_count) {
        const NtWeaponData *wd = &nt_arsenal_weapons[g_gallery_weapon % nt_arsenal_weapon_count];
        const NtWeaponAtlasEntry *wspr = nt_weapon_atlas_find_id(wd->id);
        if (g_weapon_sheet && wspr && wspr->count && wspr->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite sprite;
            const unsigned frame = (g_gallery_state & 1u) && wspr->count > 1u ? 1u : 0u;
            C2D_SpriteFromSheet(&sprite, g_weapon_sheet, wspr->frame + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sprite, 200.0f, 110.0f);
                C2D_SpriteSetScale(&sprite, 3.0f, 3.0f);
                C2D_DrawSprite(&sprite);
            }
        }
        snprintf(line, sizeof(line), "%u/%u %s (%s)",
            (unsigned)(g_gallery_weapon % nt_arsenal_weapon_count) + 1u,
            (unsigned)nt_arsenal_weapon_count, wd->name,
            weapon_class_label(wd->ammo_type, g_language == NT_LANGUAGE_EN));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 10, 174, 0.5f, 0.44f, 0.44f,
            C2D_Color32(235, 242, 250, 255));
        snprintf(line, sizeof(line), "%s | Ld:%u Sp:%.0f Co:%u | %s",
            wd->projectile_symbol, (unsigned)wd->reload_frames,
            (double)wd->spread_degrees, (unsigned)wd->ammo_cost,
            wd->implemented ? (g_language == NT_LANGUAGE_ES ? "ACTIVA" : "ACTIVE") :
                              (g_language == NT_LANGUAGE_ES ? "PENDIENTE" : "PENDING"));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, 10, 196, 0.5f, 0.42f, 0.42f,
            wd->implemented ? C2D_Color32(160, 235, 170, 255) : C2D_Color32(245, 195, 130, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ?
                "L/R seccion | Izq/Der arma | Arr/Abj brillo" :
                "L/R section | Left/Right weapon | Up/Down shine");
        C2D_DrawText(&text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
            C2D_Color32(175, 205, 225, 255));
    } else if (g_gallery_section == 2u && nt_prop_def_count) {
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
            const NtPortalAtlasEntry *pentry = nt_portal_atlas_find(name);
            unsigned base = 0u, count = 0u, frame = (unsigned)floorf(angle);
            C2D_Sprite portal;
            if (g_portal_sheet && pentry) {
                if (state == NT_GAME_STATE_FIRE) {
                    base = pentry->spawn_frame; count = pentry->spawn_count;
                } else if (state == NT_GAME_STATE_FADE) {
                    base = pentry->disappear_frame; count = pentry->disappear_count;
                } else {
                    base = pentry->idle_frame; count = pentry->idle_count;
                }
                if (count) {
                    if (frame >= count) frame = count - 1u;
                    C2D_SpriteFromSheet(&portal, g_portal_sheet, base + frame);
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
            {
                const NtAreaAtlas *atlas = current_atlas();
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
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 13.0f,
            state == NT_GAME_STATE_FADE ? C2D_Color32(245, 230, 255, 100) :
            C2D_Color32(180, 90, 255, 220));
        C2D_DrawCircleSolid(sx, sy, 0.3f, 8.0f, C2D_Color32(20, 10, 38, 255));
        return;
    case NT_GAME_DRAW_ENEMY:
    case NT_GAME_DRAW_CORPSE:
        if (kind == NT_GAME_DRAW_CORPSE && name && strcmp(name, "AllyDead") == 0 &&
            g_char_sheet && nt_ability_atlas.ally_dead_count) {
            unsigned df = (unsigned)floorf(image_index);
            if (df >= nt_ability_atlas.ally_dead_count) df = nt_ability_atlas.ally_dead_count - 1u;
            if (nt_ability_atlas.ally_dead_frame + df < C2D_SpriteSheetCount(g_char_sheet)) {
                C2D_Sprite ac;
                C2D_SpriteFromSheet(&ac, g_char_sheet, nt_ability_atlas.ally_dead_frame + df);
                if (ac.image.subtex) {
                    C2D_SpriteSetCenter(&ac, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&ac, sx, sy);
                    C2D_SpriteSetScale(&ac, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&ac);
                    return;
                }
            }
        }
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
            /* Sniper/Draw_0.gml:4-14: sprLaserSight beam from rifle muzzle to Wall. */
            const float rad = angle * 0.01745329252f;
            const float ca = cosf(rad), sa = sinf(rad);
            const float muzzle_off = 10.0f * NT_WORLD_SCALE;
            const float mx = sx + ca * muzzle_off;
            const float my = sy - sa * muzzle_off;
            const float ray_len = (image_index > 10.0f ? (image_index - 10.0f) : 2.0f) * NT_WORLD_SCALE;
            if (g_char_sheet && nt_charselect_atlas.laser_sight_count &&
                nt_charselect_atlas.laser_sight_frame < C2D_SpriteSheetCount(g_char_sheet)) {
                C2D_Sprite beam;
                C2D_SpriteFromSheet(&beam, g_char_sheet, nt_charselect_atlas.laser_sight_frame);
                if (beam.image.tex && beam.image.subtex && beam.image.subtex->width > 0) {
                    const float w = (float)beam.image.subtex->width;
                    C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                    C2D_SpriteSetPos(&beam, mx, my);
                    C2D_SpriteSetScale(&beam, ray_len / w, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&beam, -rad);
                    C2D_DrawSprite(&beam);
                    return;
                }
            }
            C2D_DrawLine(mx, my, C2D_Color32(255, 65, 70, 245),
                mx + ca * ray_len, my - sa * ray_len,
                C2D_Color32(255, 45, 50, 230), 1.5f, 0.45f);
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
            if (state == NT_GAME_STATE_DEAD && !(g_game.players[0].active && g_game.players[0].headless)) {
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
            if (atlas && g_sheet && !g_game.portal_sucking) {
                const float pfacing = (norm_aim > 90.0f && norm_aim < 270.0f) ? -1.0f : 1.0f;
                const NtWeaponData *cur_w = nt_game_current_weapon(&g_game);
                /* Player/Draw_0.gml:69-83: red laser sight for ALL Ammo.Bolts weapons except Disc Gun (26/100)! */
                if (cur_w && cur_w->ammo_type == 3u && cur_w->id != 26u && cur_w->id != 100u && player) {
                    const float lrad = angle * 0.01745329252f;
                    const float ldx = cosf(lrad), ldy = -sinf(lrad);
                    float dist = 0.0f;
                    while (dist < 260.0f) {
                        const float wx = player->x + ldx * dist;
                        const float wy = player->y + ldy * dist;
                        if (g_world_tiles_ready && !g_debug_map_mode &&
                            nt_world_sub_is_wall(&g_world_tiles, (int)floorf(wx / 16.0f), (int)floorf(wy / 16.0f)))
                            break;
                        dist += 4.0f;
                    }
                    C2D_DrawLine(sx, sy, C2D_Color32(255, 45, 45, 180),
                        sx + ldx * dist * NT_WORLD_SCALE, sy + ldy * dist * NT_WORLD_SCALE,
                        C2D_Color32(255, 45, 45, 180), 1.5f, 0.12f);
                }
                draw_player_back_weapon(sx, sy, pfacing, atlas);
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
            if (g_char_sheet && g_game.players[0].active && g_game.players[0].headless &&
                nt_ability_atlas.chicken_hl_idle_count) {
                unsigned f0 = nt_ability_atlas.chicken_hl_idle_frame;
                unsigned fc = nt_ability_atlas.chicken_hl_idle_count;
                unsigned fi = (unsigned)floorf(g_enemy_anim_accum) % fc;
                if (state == NT_GAME_STATE_HURT && nt_ability_atlas.chicken_hl_hurt_count) {
                    f0 = nt_ability_atlas.chicken_hl_hurt_frame;
                    fc = nt_ability_atlas.chicken_hl_hurt_count;
                    fi = (unsigned)floorf(image_index);
                    if (fi >= fc) fi = fc - 1u;
                } else if (walking && nt_ability_atlas.chicken_hl_walk_count) {
                    f0 = nt_ability_atlas.chicken_hl_walk_frame;
                    fc = nt_ability_atlas.chicken_hl_walk_count;
                    fi = g_player_walk_frame % fc;
                }
                if (f0 + fi < C2D_SpriteSheetCount(g_char_sheet)) {
                    C2D_SpriteFromSheet(&body, g_char_sheet, f0 + fi);
                    body_ready = body.image.subtex != NULL;
                }
            }
            if (body_ready) {
                C2D_SpriteSetCenter(&body, 0.5f, 0.5f);
                C2D_SpriteSetPos(&body, sx, sy);
                C2D_SpriteSetScale(&body, norm_aim > 90.0f && norm_aim < 270.0f ? -1.0f : 1.0f, 1.0f);
                if (g_game.portal_sucking)
                    C2D_SpriteSetRotation(&body, -g_game.portal_entry_rotation * 0.01745329252f);
                else if (g_game.players[0].active && g_game.players[0].roll_ticks > 0u)
                    C2D_SpriteSetRotation(&body, g_game.players[0].roll_angle * 0.01745329252f);
                C2D_DrawSprite(&body);
            } else {
                C2D_DrawCircleSolid(sx, sy, 0.2f, nt_base_character.body_radius,
                    C2D_Color32(70, 200, 255, 255));
            }
            if (atlas && g_sheet && !weapon_back && !g_game.portal_sucking)
                draw_player_weapon(sx, sy, angle, atlas);
            /* Player mutation sprites & FX (SubTopCont/Draw_0.gml:60-73, StrongSpiritRefill, HammerHead, GammaGuts, etc.) */
            if (g_mutation_sheet && !g_game.portal_sucking) {
                const size_t mcnt = C2D_SpriteSheetCount(g_mutation_sheet);
                size_t fi;
                /* Strong Spirit halo (SubTopCont/Draw_0.gml:61-68) */
                if (nt_game_has_mutation(&g_game, NT_MUT_STRONG_SPIRIT) &&
                    (g_game.strong_spirit_ready || g_game.strong_spirit_index < 8.0f) &&
                    nt_mutation_atlas.strong_spirit_count) {
                    unsigned sf = (unsigned)floorf(g_game.strong_spirit_index);
                    if (sf >= nt_mutation_atlas.strong_spirit_count) sf = nt_mutation_atlas.strong_spirit_count - 1u;
                    if ((unsigned)(nt_mutation_atlas.strong_spirit_frame + sf) < mcnt) {
                        C2D_Sprite sp;
                        C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.strong_spirit_frame + sf);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp, sx, sy + (-2.0f + sinf(g_game.strong_spirit_anim)) * NT_WORLD_SCALE);
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
                /* Hammerhead charging aura while pushing against a wall (SubTopCont/Draw_0.gml:70-72) */
                if (nt_game_has_mutation(&g_game, NT_MUT_HAMMERHEAD) &&
                    g_game.hammerhead_charges > 0u && g_game.hammerhead_hold > 0.0f &&
                    nt_mutation_atlas.hammer_head_near_count) {
                    unsigned hf = ((unsigned)(g_game.hammerhead_hold * 0.4f)) % nt_mutation_atlas.hammer_head_near_count;
                    if ((unsigned)(nt_mutation_atlas.hammer_head_near_frame + hf) < mcnt) {
                        C2D_Sprite sp;
                        C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.hammer_head_near_frame + hf);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp, sx, sy);
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
                /* Transient player/world mutation proc FX */
                for (fi = 0; fi < NT_GAME_PLAYER_FX_CAPACITY; ++fi) {
                    const NtPlayerFx *fx = &g_game.player_fx[fi];
                    unsigned base = 0u, cnt = 0u, fr;
                    float fxsx, fxsy;
                    if (fx->kind == NT_PFX_NONE) continue;
                    switch (fx->kind) {
                        case NT_PFX_STRONG_SPIRIT_REFILL: base = nt_mutation_atlas.strong_spirit_refill_frame; cnt = nt_mutation_atlas.strong_spirit_refill_count; break;
                        case NT_PFX_HAMMERHEAD:           base = nt_mutation_atlas.hammer_head_frame; cnt = nt_mutation_atlas.hammer_head_count; break;
                        case NT_PFX_GAMMA_GUTS:           base = nt_mutation_atlas.gamma_guts_frame; cnt = nt_mutation_atlas.gamma_guts_count; break;
                        case NT_PFX_BLOODLUST:            base = nt_mutation_atlas.blood_lust_frame; cnt = nt_mutation_atlas.blood_lust_count; break;
                        case NT_PFX_SHARP_TEETH:          base = nt_mutation_atlas.sharp_teeth_frame; cnt = nt_mutation_atlas.sharp_teeth_count; break;
                        case NT_PFX_RECYCLE_GLAND:        base = nt_mutation_atlas.recycle_gland_frame; cnt = nt_mutation_atlas.recycle_gland_count; break;
                        case NT_PFX_LUCKY_SHOT:           base = nt_mutation_atlas.lucky_shot_frame; cnt = nt_mutation_atlas.lucky_shot_count; break;
                        case NT_PFX_RABBIT_PAW:           base = nt_mutation_atlas.rabbit_paw_frame; cnt = nt_mutation_atlas.rabbit_paw_count; break;
                        case NT_PFX_IMPACT_WRISTS:        base = nt_mutation_atlas.impact_wrists_frame; cnt = nt_mutation_atlas.impact_wrists_count; break;
                        default: break;
                    }
                    if (!cnt) continue;
                    fr = (unsigned)floorf(fx->frame);
                    if (fr >= cnt) fr = cnt - 1u;
                    if (base + fr >= mcnt) continue;
                    fxsx = fx->follow_player ? sx : (fx->x * NT_WORLD_SCALE - context->camera_x);
                    fxsy = fx->follow_player ? sy : (fx->y * NT_WORLD_SCALE - context->camera_y);
                    {
                        C2D_Sprite sp;
                        C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + fr);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp, fxsx, fxsy);
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
            }
        }
        return;
    case NT_GAME_DRAW_PLAYER_PROJ:
        if (g_weapon_sheet && name) {
            size_t pi;
            const NtWeaponAtlasEntry *pe = NULL;
            for (pi = 0; pi < nt_proj_atlas_count; ++pi) {
                if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, name) == 0) {
                    pe = &nt_proj_atlas_entries[pi];
                    break;
                }
            }
            if (pe && pe->count && pe->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_Sprite pr;
                unsigned frame = (unsigned)floorf(image_index);
                if (frame >= pe->count) frame = frame % pe->count;
                C2D_SpriteFromSheet(&pr, g_weapon_sheet, pe->frame + frame);
                if (pr.image.subtex) {
                    C2D_SpriteSetCenter(&pr, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&pr, sx, sy);
                    C2D_SpriteSetScale(&pr, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&pr, -angle * 0.01745329252f);
                    C2D_DrawSprite(&pr);
                }
            }
        }
        return;
    case NT_GAME_DRAW_SMOKE:
    case NT_GAME_DRAW_BOLT_TRAIL:
    case NT_GAME_DRAW_PLASMA_TRAIL:
    case NT_GAME_DRAW_DUST:
    case NT_GAME_DRAW_MELEE_HIT_WALL:
    case NT_GAME_DRAW_DEFLECT:
        if (g_weapon_sheet) {
            unsigned base = 0u, count = 0u;
            if (kind == NT_GAME_DRAW_SMOKE) { base = nt_weapon_fx_atlas.smoke_frame; count = nt_weapon_fx_atlas.smoke_count; }
            else if (kind == NT_GAME_DRAW_BOLT_TRAIL) { base = nt_weapon_fx_atlas.bolt_trail_frame; count = nt_weapon_fx_atlas.bolt_trail_count; }
            else if (kind == NT_GAME_DRAW_PLASMA_TRAIL) { base = nt_weapon_fx_atlas.plasma_trail_frame; count = nt_weapon_fx_atlas.plasma_trail_count; }
            else if (kind == NT_GAME_DRAW_DUST) { base = nt_weapon_fx_atlas.dust_frame; count = nt_weapon_fx_atlas.dust_count; }
            else if (kind == NT_GAME_DRAW_MELEE_HIT_WALL) { base = nt_weapon_fx_atlas.melee_hit_wall_frame; count = nt_weapon_fx_atlas.melee_hit_wall_count; }
            else if (kind == NT_GAME_DRAW_DEFLECT) { base = nt_weapon_fx_atlas.deflect_frame; count = nt_weapon_fx_atlas.deflect_count; }
            if (count && base < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_Sprite fx;
                unsigned frame = (unsigned)floorf(image_index);
                if (frame >= count) frame = count - 1u;
                C2D_SpriteFromSheet(&fx, g_weapon_sheet, base + frame);
                if (fx.image.subtex) {
                    C2D_SpriteSetCenter(&fx, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&fx, sx, sy);
                    C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&fx, -angle * 0.01745329252f);
                    C2D_DrawSprite(&fx);
                }
            }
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
                else if (kind == NT_GAME_DRAW_PLASMA && count > 1u)
                    frame += ((unsigned)g_enemy_anim_accum & 1u); /* PlasmaBall/Create_0.gml:11 animate 0..1 */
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
                const NtWeaponAtlasEntry *wentry = name ? nt_weapon_atlas_find_sprite(name) : NULL;
                if (g_weapon_sheet && wentry && wentry->count &&
                    wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                    C2D_Sprite gun;
                    const unsigned anim = (unsigned)floorf(image_index) % wentry->count;
                    C2D_SpriteFromSheet(&gun, g_weapon_sheet, wentry->frame + anim);
                    if (gun.image.subtex) {
                        C2D_SpriteSetCenter(&gun,
                            gun.image.subtex->width ? (float)wentry->origin_x / gun.image.subtex->width : 0.5f,
                            gun.image.subtex->height ? (float)wentry->origin_y / gun.image.subtex->height : 0.5f);
                        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&gun, -angle * 0.01745329252f);
                        /* WepPickup/Draw_0.gml:12-17: 1px white outline during glint while ammo==true */
                        if (state == NT_GAME_STATE_FIRE && image_index > 1.0f && wentry->count > 1u) {
                            C2D_Sprite out_sp;
                            C2D_ImageTint wt;
                            C2D_SpriteFromSheet(&out_sp, g_weapon_sheet, wentry->frame + 1u);
                            if (out_sp.image.subtex) {
                                C2D_SpriteSetCenter(&out_sp,
                                    out_sp.image.subtex->width ? (float)wentry->origin_x / out_sp.image.subtex->width : 0.5f,
                                    out_sp.image.subtex->height ? (float)wentry->origin_y / out_sp.image.subtex->height : 0.5f);
                                C2D_SpriteSetScale(&out_sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                                C2D_SpriteSetRotation(&out_sp, -angle * 0.01745329252f);
                                C2D_PlainImageTint(&wt, C2D_Color32(255, 255, 255, 255), 1.0f);
                                C2D_SpriteSetPos(&out_sp, sx - 1.0f, sy); C2D_DrawSpriteTinted(&out_sp, &wt);
                                C2D_SpriteSetPos(&out_sp, sx + 1.0f, sy); C2D_DrawSpriteTinted(&out_sp, &wt);
                                C2D_SpriteSetPos(&out_sp, sx, sy - 1.0f); C2D_DrawSpriteTinted(&out_sp, &wt);
                                C2D_SpriteSetPos(&out_sp, sx, sy + 1.0f); C2D_DrawSpriteTinted(&out_sp, &wt);
                            }
                        }
                        C2D_SpriteSetPos(&gun, sx, sy);
                        C2D_DrawSprite(&gun);
                        return;
                    }
                }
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
            if (name && strcmp(name, "RogueChest") == 0 && g_char_sheet &&
                nt_ability_atlas.rogue_chest_count &&
                nt_ability_atlas.rogue_chest_frame < C2D_SpriteSheetCount(g_char_sheet)) {
                C2D_Sprite chest;
                C2D_SpriteFromSheet(&chest, g_char_sheet,
                    nt_ability_atlas.rogue_chest_frame +
                    ((unsigned)floorf(image_index) % nt_ability_atlas.rogue_chest_count));
                if (chest.image.subtex) {
                    C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&chest, sx, sy);
                    C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&chest);
                    return;
                }
            }
            if (name && strcmp(name, "GoldChest") == 0 && g_weapon_sheet &&
                nt_weapon_fx_atlas.gold_chest_count &&
                nt_weapon_fx_atlas.gold_chest_frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_Sprite chest;
                C2D_SpriteFromSheet(&chest, g_weapon_sheet,
                    nt_weapon_fx_atlas.gold_chest_frame +
                    ((unsigned)floorf(image_index) % nt_weapon_fx_atlas.gold_chest_count));
                if (chest.image.subtex) {
                    C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&chest, sx, sy);
                    C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&chest);
                    return;
                }
            }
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
            if (name && strcmp(name, "RogueChestOpen") == 0 && g_char_sheet &&
                nt_ability_atlas.rogue_chest_open_count &&
                nt_ability_atlas.rogue_chest_open_frame < C2D_SpriteSheetCount(g_char_sheet)) {
                C2D_Sprite chest;
                C2D_SpriteFromSheet(&chest, g_char_sheet, nt_ability_atlas.rogue_chest_open_frame);
                if (chest.image.subtex) {
                    C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&chest, sx, sy);
                    C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&chest);
                    return;
                }
            }
            if (name && strcmp(name, "GoldChestOpen") == 0 && g_weapon_sheet &&
                nt_weapon_fx_atlas.gold_chest_open_count &&
                nt_weapon_fx_atlas.gold_chest_open_frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_Sprite chest;
                C2D_SpriteFromSheet(&chest, g_weapon_sheet, nt_weapon_fx_atlas.gold_chest_open_frame);
                if (chest.image.subtex) {
                    C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&chest, sx, sy);
                    C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&chest);
                    return;
                }
            }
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
                    C2D_SpriteSetCenter(&rc, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&rc, sx, sy);
                    C2D_SpriteSetScale(&rc, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&rc);
                    return;
                }
            }
            /* Red Necromancer summoning circle fallback when outside Area 6. */
            C2D_DrawCircleSolid(sx, sy, 0.25f, 16.0f * NT_WORLD_SCALE, C2D_Color32(220, 15, 50, 125));
            C2D_DrawCircleSolid(sx, sy, 0.26f, 10.0f * NT_WORLD_SCALE, C2D_Color32(255, 60, 80, 180));
            return;
        }
    case NT_GAME_DRAW_RAD:
    case NT_GAME_DRAW_BIG_RAD:
    case NT_GAME_DRAW_RAD_EAT:
    case NT_GAME_DRAW_LEVEL_UP:
        if (g_mutation_sheet) {
            unsigned base = 0u, count = 0u;
            if (kind == NT_GAME_DRAW_RAD) { base = nt_mutation_atlas.rad_frame; count = nt_mutation_atlas.rad_count; }
            else if (kind == NT_GAME_DRAW_BIG_RAD) { base = nt_mutation_atlas.big_rad_frame; count = nt_mutation_atlas.big_rad_count; }
            else if (kind == NT_GAME_DRAW_LEVEL_UP) { base = nt_mutation_atlas.level_up_frame; count = nt_mutation_atlas.level_up_count; }
            else if (kind == NT_GAME_DRAW_RAD_EAT) {
                const bool big = name && strcmp(name, "BigRadEat") == 0;
                const bool plut = (state == NT_GAME_STATE_FIRE);
                if (big && plut) { base = nt_mutation_atlas.eat_big_rad_plut_frame; count = nt_mutation_atlas.eat_big_rad_plut_count; }
                else if (big) { base = nt_mutation_atlas.eat_big_rad_frame; count = nt_mutation_atlas.eat_big_rad_count; }
                else if (plut) { base = nt_mutation_atlas.eat_rad_plut_frame; count = nt_mutation_atlas.eat_rad_plut_count; }
                else { base = nt_mutation_atlas.eat_rad_frame; count = nt_mutation_atlas.eat_rad_count; }
            }
            if (count && base < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_Sprite sp;
                unsigned frame = (unsigned)floorf(image_index);
                if (kind == NT_GAME_DRAW_RAD || kind == NT_GAME_DRAW_BIG_RAD) frame %= count;
                else if (frame >= count) frame = count - 1u;
                C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + frame);
                if (sp.image.subtex) {
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, sx, sy);
                    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    if (kind == NT_GAME_DRAW_RAD || kind == NT_GAME_DRAW_BIG_RAD)
                        C2D_SpriteSetRotationDegrees(&sp, -angle);
                    C2D_DrawSprite(&sp);
                }
            }
        }
        return;
    case NT_GAME_DRAW_SMALL_EXPLOSION:
    case NT_GAME_DRAW_GREEN_EXPLOSION:
    case NT_GAME_DRAW_MEAT_EXPLOSION:
    case NT_GAME_DRAW_BLOOD_STREAK:
        if (g_weapon_sheet) {
            unsigned base = 0u, count = 0u, frame;
            if (kind == NT_GAME_DRAW_SMALL_EXPLOSION) { base = nt_weapon_fx_atlas.small_explosion_frame; count = nt_weapon_fx_atlas.small_explosion_count; }
            else if (kind == NT_GAME_DRAW_GREEN_EXPLOSION) { base = nt_weapon_fx_atlas.green_explosion_frame; count = nt_weapon_fx_atlas.green_explosion_count; }
            else if (kind == NT_GAME_DRAW_MEAT_EXPLOSION) { base = nt_weapon_fx_atlas.meat_explosion_frame; count = nt_weapon_fx_atlas.meat_explosion_count; }
            else { base = nt_weapon_fx_atlas.blood_streak_frame; count = nt_weapon_fx_atlas.blood_streak_count; }
            if (count && base < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_Sprite sp;
                frame = (unsigned)floorf(image_index);
                if (frame >= count) frame = count - 1u;
                if (base + frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                    C2D_SpriteFromSheet(&sp, g_weapon_sheet, base + frame);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx, sy);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        if (kind == NT_GAME_DRAW_BLOOD_STREAK)
                            C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
        }
        return;
    case NT_GAME_DRAW_BOSS:
        if (name) {
            const NtBossData *bd = nt_boss_by_gml_name(name);
            const NtBossAtlasEntry *ba = bd ? nt_boss_atlas_find(bd->id) : NULL;
            C2D_SpriteSheet bsheet = ba ? ensure_boss_sheet(ba->sheet) : NULL;
            if (ba && bsheet) {
                const unsigned slot = (unsigned)state;
                unsigned base = ba->idle_frame, count = ba->idle_count;
                int16_t ox = ba->idle_origin_x, oy = ba->idle_origin_y;
                if (slot == 3u && ba->dead_count) {
                    base = ba->dead_frame; count = ba->dead_count;
                    ox = ba->dead_origin_x; oy = ba->dead_origin_y;
                } else if (slot == 8u && nt_boss_fx_atlas.sleep_hurt_count) {
                    base = nt_boss_fx_atlas.sleep_hurt_frame; count = nt_boss_fx_atlas.sleep_hurt_count;
                } else if (slot == 2u && ba->hurt_count) {
                    base = ba->hurt_frame; count = ba->hurt_count;
                    ox = ba->hurt_origin_x; oy = ba->hurt_origin_y;
                } else if (slot == 4u && ba->fire_count) {
                    base = ba->fire_frame; count = ba->fire_count;
                } else if (slot == 5u && ba->sp1_count) {
                    base = ba->sp1_frame; count = ba->sp1_count;
                } else if (slot == 6u && ba->sp2_count) {
                    base = ba->sp2_frame; count = ba->sp2_count;
                } else if (slot == 7u && ba->sp3_count) {
                    base = ba->sp3_frame; count = ba->sp3_count;
                } else if (slot == 9u && ba->gun_count) {
                    base = ba->gun_frame; count = ba->gun_count;
                } else if (slot == 1u && ba->walk_count) {
                    base = ba->walk_frame; count = ba->walk_count;
                    ox = ba->walk_origin_x; oy = ba->walk_origin_y;
                }
                if (count > 0u) {
                    unsigned f = (unsigned)floorf(image_index);
                    if (slot == 3u) {
                        if (f >= count) f = count - 1u;
                    } else {
                        f = f % count;
                    }
                    if (base + f < C2D_SpriteSheetCount(bsheet)) {
                        C2D_Sprite bsp;
                        C2D_SpriteFromSheet(&bsp, bsheet, base + f);
                        if (bsp.image.subtex && bsp.image.subtex->width && bsp.image.subtex->height) {
                            const float flip_x = (angle >= 90.0f && angle <= 270.0f) ? -NT_WORLD_SCALE : NT_WORLD_SCALE;
                            C2D_SpriteSetCenter(&bsp,
                                (float)ox / (float)bsp.image.subtex->width,
                                (float)oy / (float)bsp.image.subtex->height);
                            C2D_SpriteSetPos(&bsp, sx, sy);
                            C2D_SpriteSetScale(&bsp, flip_x, NT_WORLD_SCALE);
                            C2D_DrawSprite(&bsp);
                            ++g_sprites_drawn_frame;
                        }
                    }
                }
            }
        }
        return;
    case NT_GAME_DRAW_BOSS_GUN:
        if (name) {
            C2D_SpriteSheet g1sheet = ensure_boss_sheet(2u);
            const NtBossData *bd = nt_boss_by_gml_name(name);
            const NtBossAtlasEntry *ba = bd ? nt_boss_atlas_find(bd->id) : NULL;
            if (g1sheet && ba && ba->gun_count && ba->gun_frame < C2D_SpriteSheetCount(g1sheet)) {
                C2D_Sprite gsp;
                C2D_SpriteFromSheet(&gsp, g1sheet, ba->gun_frame);
                if (gsp.image.subtex && gsp.image.subtex->width && gsp.image.subtex->height) {
                    C2D_SpriteSetCenter(&gsp,
                        (float)ba->gun_origin_x / (float)gsp.image.subtex->width,
                        (float)ba->gun_origin_y / (float)gsp.image.subtex->height);
                    C2D_SpriteSetPos(&gsp, sx, sy);
                    C2D_SpriteSetScale(&gsp, NT_WORLD_SCALE, image_index < 0.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&gsp, -angle * 0.01745329252f);
                    C2D_DrawSprite(&gsp);
                    ++g_sprites_drawn_frame;
                }
            }
        }
        return;
    case NT_GAME_DRAW_YUNG_CUZ:
        {
            C2D_SpriteSheet g1sheet = ensure_boss_sheet(2u);
            if (g1sheet) {
                const bool cry = (state == NT_GAME_STATE_HURT);
                const unsigned base = cry ? nt_boss_fx_atlas.cuz_cry_frame : nt_boss_fx_atlas.cuz_idle_frame;
                const unsigned cnt = cry ? nt_boss_fx_atlas.cuz_cry_count : nt_boss_fx_atlas.cuz_idle_count;
                if (cnt > 0u) {
                    const unsigned f = (unsigned)floorf(image_index) % cnt;
                    if (base + f < C2D_SpriteSheetCount(g1sheet)) {
                        C2D_Sprite csp;
                        C2D_SpriteFromSheet(&csp, g1sheet, base + f);
                        if (csp.image.subtex) {
                            C2D_SpriteSetCenter(&csp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&csp, sx, sy);
                            C2D_SpriteSetScale(&csp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_DrawSprite(&csp);
                            ++g_sprites_drawn_frame;
                        }
                    }
                }
            }
        }
        return;
    case NT_GAME_DRAW_BOSS_BLUE_FIRE:
    case NT_GAME_DRAW_BIGDOG_MISSILE:
        {
            C2D_SpriteSheet g1sheet = ensure_boss_sheet(2u);
            if (g1sheet) {
                const unsigned base = (kind == NT_GAME_DRAW_BOSS_BLUE_FIRE) ?
                    nt_boss_fx_atlas.blue_fire_frame : nt_boss_fx_atlas.bigdog_missile_frame;
                const unsigned cnt = (kind == NT_GAME_DRAW_BOSS_BLUE_FIRE) ?
                    nt_boss_fx_atlas.blue_fire_count : nt_boss_fx_atlas.bigdog_missile_count;
                if (cnt > 0u) {
                    const unsigned f = (unsigned)floorf(image_index) % cnt;
                    if (base + f < C2D_SpriteSheetCount(g1sheet)) {
                        C2D_Sprite fx;
                        C2D_SpriteFromSheet(&fx, g1sheet, base + f);
                        if (fx.image.subtex) {
                            C2D_SpriteSetCenter(&fx, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&fx, sx, sy);
                            C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&fx, -angle * 0.01745329252f);
                            C2D_DrawSprite(&fx);
                            ++g_sprites_drawn_frame;
                        }
                    }
                }
            }
        }
        return;
    case NT_GAME_DRAW_CRYSTAL_SHIELD:
    case NT_GAME_DRAW_MIND_POWER:
    case NT_GAME_DRAW_ROBOT_EAT:
    case NT_GAME_DRAW_MONEY_FX:
    case NT_GAME_DRAW_ROGUE_AMMO:
    case NT_GAME_DRAW_ROGUE_EXPLOSION:
    case NT_GAME_DRAW_TANGLE_SEED:
    case NT_GAME_DRAW_TANGLE:
    case NT_GAME_DRAW_ALLY:
    case NT_GAME_DRAW_ALLY_BULLET:
    case NT_GAME_DRAW_HORROR_BULLET:
    case NT_GAME_DRAW_ROGUE_STRIKE:
    case NT_GAME_DRAW_ALLY_GUN:
    case NT_GAME_DRAW_ALLY_DAMAGE:
        if (g_char_sheet) {
            const size_t ccnt = C2D_SpriteSheetCount(g_char_sheet);
            unsigned base = 0u, count = 0u;
            if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD) {
                if (state == NT_GAME_STATE_FADE) { base = nt_ability_atlas.shield_dis_frame; count = nt_ability_atlas.shield_dis_count; }
                else { base = nt_ability_atlas.shield_frame; count = nt_ability_atlas.shield_count; }
            } else if (kind == NT_GAME_DRAW_MIND_POWER) { base = nt_ability_atlas.mind_power_frame; count = nt_ability_atlas.mind_power_count; }
            else if (kind == NT_GAME_DRAW_ROBOT_EAT) { base = nt_ability_atlas.robot_eat_frame; count = nt_ability_atlas.robot_eat_count; }
            else if (kind == NT_GAME_DRAW_MONEY_FX) { base = nt_ability_atlas.money_frame; count = nt_ability_atlas.money_count; }
            else if (kind == NT_GAME_DRAW_ROGUE_AMMO) { base = nt_ability_atlas.rogue_ammo_frame; count = nt_ability_atlas.rogue_ammo_count; }
            else if (kind == NT_GAME_DRAW_ROGUE_EXPLOSION) { base = nt_ability_atlas.rogue_explo_frame; count = nt_ability_atlas.rogue_explo_count; }
            else if (kind == NT_GAME_DRAW_TANGLE_SEED) { base = nt_ability_atlas.tangle_seed_frame; count = nt_ability_atlas.tangle_seed_count; }
            else if (kind == NT_GAME_DRAW_TANGLE) { base = nt_ability_atlas.tangle_frame; count = nt_ability_atlas.tangle_count; }
            else if (kind == NT_GAME_DRAW_ALLY) {
                if (state == NT_GAME_STATE_TELL && nt_ability_atlas.ally_appear_count) {
                    base = nt_ability_atlas.ally_appear_frame; count = nt_ability_atlas.ally_appear_count;
                } else if (state == NT_GAME_STATE_HURT && nt_ability_atlas.ally_hurt_count) {
                    base = nt_ability_atlas.ally_hurt_frame; count = nt_ability_atlas.ally_hurt_count;
                } else if (state == NT_GAME_STATE_WALK && nt_ability_atlas.ally_walk_count) {
                    base = nt_ability_atlas.ally_walk_frame; count = nt_ability_atlas.ally_walk_count;
                } else {
                    base = nt_ability_atlas.ally_idle_frame; count = nt_ability_atlas.ally_idle_count;
                }
            }
            else if (kind == NT_GAME_DRAW_ALLY_GUN) { base = nt_ability_atlas.ally_gun_frame; count = nt_ability_atlas.ally_gun_count; }
            else if (kind == NT_GAME_DRAW_ALLY_DAMAGE) { base = nt_ability_atlas.ally_dmg_frame; count = nt_ability_atlas.ally_dmg_count; }
            else if (kind == NT_GAME_DRAW_ALLY_BULLET) { base = nt_ability_atlas.ally_bullet_frame; count = nt_ability_atlas.ally_bullet_count; }
            else if (kind == NT_GAME_DRAW_HORROR_BULLET) { base = nt_ability_atlas.horror_bullet_frame; count = nt_ability_atlas.horror_bullet_count; }
            else if (kind == NT_GAME_DRAW_ROGUE_STRIKE) { base = nt_ability_atlas.rogue_strike_frame; count = nt_ability_atlas.rogue_strike_count; }
            if (count > 0u) {
                unsigned f = (unsigned)floorf(image_index);
                /* Tangle/Other_7.gml:1-2: stops on last frame (no loop!). */
                if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD || kind == NT_GAME_DRAW_ROBOT_EAT ||
                    kind == NT_GAME_DRAW_ROGUE_EXPLOSION || kind == NT_GAME_DRAW_TANGLE ||
                    kind == NT_GAME_DRAW_ALLY_DAMAGE) {
                    if (f >= count) f = count - 1u;
                } else {
                    f = f % count;
                }
                if (base + f < ccnt) {
                    C2D_Sprite ab;
                    C2D_SpriteFromSheet(&ab, g_char_sheet, base + f);
                    if (ab.image.subtex) {
                        C2D_SpriteSetCenter(&ab, 0.5f, 0.5f);
                        {
                            float draw_x = sx;
                            /* CrystalShield/Draw_0.gml:38: shake horizontally when time >= 28 before expiring! */
                            if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD && state != NT_GAME_STATE_FADE &&
                                g_game.players[0].active && g_game.players[0].shield_active &&
                                g_game.players[0].shield_time >= 38.0f) {
                                const float amp = ((g_game.players[0].shield_time - 36.0f) / 14.0f) * NT_WORLD_SCALE;
                                const int phase = ((int)(g_enemy_anim_accum * 19.0f) % 3) - 1;
                                draw_x += (float)phase * amp;
                            }
                            C2D_SpriteSetPos(&ab, draw_x, sy);
                        }
                        if (kind == NT_GAME_DRAW_ALLY || kind == NT_GAME_DRAW_ALLY_GUN) {
                            float na = fmodf(angle, 360.0f);
                            if (na < 0.0f) na += 360.0f;
                            const bool flip = na > 90.0f && na < 270.0f;
                            C2D_SpriteSetScale(&ab, NT_WORLD_SCALE,
                                (kind == NT_GAME_DRAW_ALLY_GUN && flip) ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                            if (kind == NT_GAME_DRAW_ALLY && flip)
                                C2D_SpriteSetScale(&ab, -NT_WORLD_SCALE, NT_WORLD_SCALE);
                        } else if (kind == NT_GAME_DRAW_ROGUE_EXPLOSION) {
                            C2D_SpriteSetScale(&ab, NT_WORLD_SCALE * 1.35f, NT_WORLD_SCALE * 1.35f);
                        } else {
                            C2D_SpriteSetScale(&ab, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        }
                        if (kind == NT_GAME_DRAW_ALLY_BULLET || kind == NT_GAME_DRAW_HORROR_BULLET ||
                            kind == NT_GAME_DRAW_ROGUE_STRIKE || kind == NT_GAME_DRAW_ALLY_GUN) {
                            C2D_SpriteSetRotation(&ab, -angle * 0.01745329252f);
                        }
                        C2D_DrawSprite(&ab);
                    }
                }
            }
        }
        return;
    case NT_GAME_DRAW_PLAYER_LIGHTNING_BEAM:
        {
            /* scrLightningCreate.gml:6-91 + Lightning/Draw_0.gml:4-5: sprLightningSpawn + jagged sprLightning segments + sprLightningHit */
            const float len = image_index * NT_WORLD_SCALE;
            const float rad = angle * 0.01745329252f;
            const float ex = sx + cosf(rad) * len;
            const float ey = sy - sinf(rad) * len;
            if (g_weapon_sheet && len > 1.0f) {
                const size_t wcnt = C2D_SpriteSheetCount(g_weapon_sheet);
                const NtWeaponAtlasEntry *pe = NULL;
                size_t pi;
                for (pi = 0; pi < nt_proj_atlas_count; ++pi) {
                    if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprLightning") == 0) {
                        pe = &nt_proj_atlas_entries[pi];
                        break;
                    }
                }
                if (nt_weapon_fx_atlas.lightning_spawn_count && nt_weapon_fx_atlas.lightning_spawn_frame < wcnt) {
                    C2D_Sprite sp;
                    unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.lightning_spawn_count;
                    if (nt_weapon_fx_atlas.lightning_spawn_frame + f < wcnt) {
                        C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.lightning_spawn_frame + f);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp, sx, sy);
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&sp, -rad);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
                if (pe && pe->count && pe->frame < wcnt) {
                    const unsigned segs = (unsigned)(len / 12.0f) + 1u;
                    float cur_x = sx, cur_y = sy;
                    unsigned s;
                    for (s = 0; s < segs && s < 24u; ++s) {
                        const float t1 = (float)(s + 1u) / (float)segs;
                        const float jitter = (s + 1u < segs) ? (sinf((float)(s * 7u + (unsigned)state * 3u)) * 5.0f) : 0.0f;
                        const float nx = sx + cosf(rad) * (len * t1) - sinf(rad) * jitter;
                        const float ny = sy - sinf(rad) * (len * t1) - cosf(rad) * jitter;
                        const float slen = hypotf(nx - cur_x, ny - cur_y);
                        const float sang = atan2f(-(ny - cur_y), nx - cur_x);
                        C2D_Sprite seg;
                        C2D_SpriteFromSheet(&seg, g_weapon_sheet, pe->frame + ((s + (unsigned)state) % pe->count));
                        if (seg.image.subtex && seg.image.subtex->width) {
                            C2D_SpriteSetCenter(&seg, 0.0f, 0.5f);
                            C2D_SpriteSetPos(&seg, cur_x, cur_y);
                            C2D_SpriteSetScale(&seg, slen / (float)seg.image.subtex->width,
                                (0.75f + 0.35f * fabsf(cosf((float)(s + (unsigned)state)))) * NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&seg, -sang);
                            C2D_DrawSprite(&seg);
                        }
                        cur_x = nx; cur_y = ny;
                    }
                }
                if (nt_weapon_fx_atlas.lightning_hit_count && nt_weapon_fx_atlas.lightning_hit_frame < wcnt) {
                    C2D_Sprite sp;
                    unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.lightning_hit_count;
                    if (nt_weapon_fx_atlas.lightning_hit_frame + f < wcnt) {
                        C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.lightning_hit_frame + f);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp, ex, ey);
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
            }
        }
        return;
    case NT_GAME_DRAW_PLAYER_LASER_BEAM:
        {
            /* Laser/Create_0.gml:14-15 + Draw_0.gml:4-6: sprLaserStart + sprLaser (1.2x or 1.6x w/ Laser Brain) + sprLaserEnd */
            const float len = image_index * NT_WORLD_SCALE;
            const float rad = angle * 0.01745329252f;
            if (g_weapon_sheet && len > 1.0f) {
                const size_t wcnt = C2D_SpriteSheetCount(g_weapon_sheet);
                size_t pi;
                const NtWeaponAtlasEntry *pe = NULL;
                for (pi = 0; pi < nt_proj_atlas_count; ++pi) {
                    if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprLaser") == 0) {
                        pe = &nt_proj_atlas_entries[pi];
                        break;
                    }
                }
                if (pe && pe->count && pe->frame < wcnt) {
                    C2D_Sprite beam;
                    C2D_SpriteFromSheet(&beam, g_weapon_sheet, pe->frame);
                    if (beam.image.subtex && beam.image.subtex->width) {
                        const float lb = nt_game_has_mutation(&g_game, NT_MUT_LASER_BRAIN) ? 1.6f : 1.2f;
                        const float thick = fmaxf(0.45f, (float)state * 0.22f) * lb * NT_WORLD_SCALE;
                        C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                        C2D_SpriteSetPos(&beam, sx, sy);
                        C2D_SpriteSetScale(&beam, len / (float)beam.image.subtex->width, thick);
                        C2D_SpriteSetRotation(&beam, -rad);
                        C2D_DrawSprite(&beam);
                    }
                }
                if (nt_weapon_fx_atlas.laser_start_count && nt_weapon_fx_atlas.laser_start_frame < wcnt) {
                    C2D_Sprite sp;
                    unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.laser_start_count;
                    if (nt_weapon_fx_atlas.laser_start_frame + f < wcnt) {
                        C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.laser_start_frame + f);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp, sx, sy);
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&sp, -rad);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
                if (nt_weapon_fx_atlas.laser_end_count && nt_weapon_fx_atlas.laser_end_frame < wcnt) {
                    C2D_Sprite sp;
                    unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.laser_end_count;
                    if (nt_weapon_fx_atlas.laser_end_frame + f < wcnt) {
                        C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.laser_end_frame + f);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp, sx + cosf(rad) * len, sy - sinf(rad) * len);
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&sp, -rad);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
            }
        }
        return;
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
            /* Defer flying Ravens to Layer 4d (after WallTop) so they fly cleanly ABOVE walls. */
            if (g_deferred_raven_count < 8u && name) {
                DeferredRavenDraw *dr = &g_deferred_ravens[g_deferred_raven_count++];
                dr->name = name;
                dr->sx = sx;
                dr->sy = sy;
                dr->angle = angle;
                dr->image_index = image_index;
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
                    /* FloorExplo/Create_0.gml:12: sprFloor<area>Explo is 18x18 origin (1,1) -> draw native at -1,-1 */
                    draw_sheet_frame_native(frame,
                        floorf((float)(sx * 16 - 1) - camera_x),
                        floorf((float)(sy * 16 - 1) - camera_y));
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
        /* Layer 1e: TrapScorchMark (Trap/Create_0.gml:4, depth=8 floor layer, BEFORE WallBot!) */
        if (g_sheet) {
            const NtPropAtlasSprite *scorch = nt_area_prop_sprite_find(current_area_id(), "TrapScorchMark");
            if (scorch && scorch->idle_count) {
                C2D_SpriteSheet wsheet = active_world_sheet();
                size_t ti;
                for (ti = 0; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                    const NtWorldProp *tp = &g_world_props.prop_storage[ti];
                    if (!g_world_props.prop_used[ti] || !tp->def || tp->dead) continue;
                    if (strcmp(tp->def->name, "Trap") != 0) continue;
                    if (wsheet) {
                        C2D_Sprite sp;
                        C2D_SpriteFromSheet(&sp, wsheet, scorch->idle_frame);
                        if (sp.image.subtex) {
                            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                            C2D_SpriteSetPos(&sp,
                                floorf((tp->x + 8.0f) * NT_WORLD_SCALE - camera_x),
                                floorf((tp->y + 8.0f) * NT_WORLD_SCALE - camera_y));
                            C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_DrawSprite(&sp);
                        }
                    }
                }
            }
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
                if (strcmp(p->def->name, "StreetLight") == 0 && !p->dead) continue; /* SubTopCont/Draw_0.gml:50-51 */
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
            g_deferred_raven_count = 0u;
            nt_game_draw(&g_game, draw_game_entity, &context);
            if (g_debug_weapons_mode && g_game.debug_show_explo_overlay && g_game.debug_last_explo_ticks > 0u) {
                const float ex = g_game.debug_last_explo_x * NT_WORLD_SCALE - camera_x;
                const float ey = g_game.debug_last_explo_y * NT_WORLD_SCALE - camera_y;
                C2D_DrawCircleSolid(ex, ey, 0.45f, g_game.debug_last_explo_dmg_rad * NT_WORLD_SCALE,
                    C2D_Color32(255, 60, 60, 65));
                C2D_DrawCircleSolid(ex, ey, 0.46f, g_game.debug_last_explo_wall_rad * NT_WORLD_SCALE * 0.85f,
                    C2D_Color32(255, 225, 60, 50));
            }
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
            /* Exact GML SubTopCont/Draw_0.gml:22-24: draw sprWall*Trans ONLY on NT_SUB_TOP_SMALL.
               Beyond TopSmall, only scrAreaGetBackroundColor is shown (fixes Labs sprWall6Trans
               wire frames 3/7 from tiling across the empty exterior!). */
            for (sy = sy0; sy <= sy1; ++sy) {
                for (sx = sx0; sx <= sx1; ++sx) {
                    size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    unsigned frame;
                    if (g_world_tiles.sub_kind[sidx] != NT_SUB_TOP_SMALL) continue;
                    frame = atlas->wall_trans_frame +
                        ((unsigned)(g_world_tiles.sub_meta[sidx] & NT_SUB_META_FRAME_MASK) % atlas->wall_trans_count);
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
                    frame = atlas->wall_top_frame + nt_world_sub_top_frame(meta, atlas->wall_top_count);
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
        /* Layer 4d: Flying Ravens drawn ABOVE WallTop so they never clip behind walls! */
        if (g_deferred_raven_count > 0u && atlas && g_sheet) {
            size_t ri;
            for (ri = 0; ri < g_deferred_raven_count; ++ri) {
                const DeferredRavenDraw *dr = &g_deferred_ravens[ri];
                unsigned frame = 0u, count = 0u;
                if (strcmp(dr->name, "sprRavenLift") == 0) { frame = atlas->raven_lift_frame; count = atlas->raven_lift_count; }
                else if (strcmp(dr->name, "sprRavenFly") == 0) { frame = atlas->raven_fly_frame; count = atlas->raven_fly_count; }
                else if (strcmp(dr->name, "sprRavenLand") == 0) { frame = atlas->raven_land_frame; count = atlas->raven_land_count; }
                if (count) {
                    C2D_Sprite sprite;
                    C2D_SpriteFromSheet(&sprite, g_sheet, frame + ((unsigned)floorf(dr->image_index) % count));
                    if (sprite.image.subtex) {
                        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sprite, dr->sx, dr->sy);
                        C2D_SpriteSetScale(&sprite,
                            dr->angle > 90.0f && dr->angle < 270.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE,
                            NT_WORLD_SCALE);
                        C2D_DrawSprite(&sprite);
                    }
                }
            }
            g_deferred_raven_count = 0u;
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
        /* Layer 4f: StreetLight drawn above WallTop (SubTopCont/Draw_0.gml:50-51) */
        if (current_area_id() == 5) {
            C2D_SpriteSheet wsheet = active_world_sheet();
            const NtPropAtlasSprite *sl_spr = nt_area_prop_sprite_find(5, "StreetLight");
            if (wsheet && sl_spr && sl_spr->idle_count) {
                size_t si;
                for (si = 0; si < NT_WORLD_PROP_CAPACITY; ++si) {
                    const NtWorldProp *p = &g_world_props.prop_storage[si];
                    float px, py;
                    unsigned base, count, frame;
                    int ox, oy;
                    if (!g_world_props.prop_used[si] || !p->def || p->dead) continue;
                    if (strcmp(p->def->name, "StreetLight") != 0) continue;
                    px = floorf(p->x * NT_WORLD_SCALE - camera_x);
                    py = floorf(p->y * NT_WORLD_SCALE - camera_y);
                    if (px < -48.0f || py < -48.0f || px > 448.0f || py > 288.0f) continue;
                    if (p->hurt_timer > 0u && sl_spr->hurt_count) {
                        base = sl_spr->hurt_frame; count = sl_spr->hurt_count;
                        ox = sl_spr->hurt_origin_x; oy = sl_spr->hurt_origin_y;
                    } else {
                        base = sl_spr->idle_frame; count = sl_spr->idle_count;
                        ox = sl_spr->idle_origin_x; oy = sl_spr->idle_origin_y;
                    }
                    frame = count ? ((unsigned)p->anim_index % count) : 0u;
                    if (base + frame < C2D_SpriteSheetCount(wsheet)) {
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
            /* Layer 3b: TrapScorchMark (Trap/Create_0.gml:4) drawn on floor under every Trap! */
            if (g_sheet) {
                const NtPropAtlasSprite *scorch = nt_area_prop_sprite_find(current_area_id(), "TrapScorchMark");
                if (scorch && scorch->idle_count) {
                    C2D_SpriteSheet wsheet = active_world_sheet();
                    size_t ti;
                    for (ti = 0; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                        const NtWorldProp *tp = &g_world_props.prop_storage[ti];
                        if (!g_world_props.prop_used[ti] || !tp->def || tp->dead) continue;
                        if (strcmp(tp->def->name, "Trap") != 0) continue;
                        if (wsheet) {
                            C2D_Sprite sp;
                            C2D_SpriteFromSheet(&sp, wsheet, scorch->idle_frame);
                            if (sp.image.subtex) {
                                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                                C2D_SpriteSetPos(&sp,
                                    floorf((tp->x + 8.0f) * NT_WORLD_SCALE - camera_x),
                                    floorf((tp->y + 8.0f) * NT_WORLD_SCALE - camera_y));
                                C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                                C2D_DrawSprite(&sp);
                            }
                        }
                    }
                }
            }
            g_deferred_raven_count = 0u;
            nt_game_draw(&g_game, draw_game_entity, &context);
            if (g_debug_weapons_mode && g_game.debug_show_explo_overlay && g_game.debug_last_explo_ticks > 0u) {
                const float ex = g_game.debug_last_explo_x * NT_WORLD_SCALE - camera_x;
                const float ey = g_game.debug_last_explo_y * NT_WORLD_SCALE - camera_y;
                C2D_DrawCircleSolid(ex, ey, 0.45f, g_game.debug_last_explo_dmg_rad * NT_WORLD_SCALE,
                    C2D_Color32(255, 60, 60, 65));
                C2D_DrawCircleSolid(ex, ey, 0.46f, g_game.debug_last_explo_wall_rad * NT_WORLD_SCALE * 0.85f,
                    C2D_Color32(255, 225, 60, 50));
            }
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
        /* Draw Rogue Portal Strike aiming arrow ABOVE all terrain, walls, and tops! */
        if (g_char_sheet && nt_ability_atlas.rogue_strike_count) {
            size_t si;
            const size_t ccnt = C2D_SpriteSheetCount(g_char_sheet);
            for (si = 0; si < NT_GAME_STRIKE_CAPACITY; ++si) {
                const NtGameStrike *st = &g_game.strikes[si];
                unsigned f;
                if (!st->active || !st->aiming) continue;
                f = (unsigned)floorf(st->anim_index) % nt_ability_atlas.rogue_strike_count;
                if (nt_ability_atlas.rogue_strike_frame + f < ccnt) {
                    C2D_Sprite ab;
                    C2D_SpriteFromSheet(&ab, g_char_sheet, nt_ability_atlas.rogue_strike_frame + f);
                    if (ab.image.subtex) {
                        C2D_SpriteSetCenter(&ab, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&ab, st->x * NT_WORLD_SCALE - camera_x, st->y * NT_WORLD_SCALE - camera_y);
                        C2D_SpriteSetScale(&ab, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&ab, -st->dir_deg * 0.01745329252f);
                        C2D_DrawSprite(&ab);
                    }
                }
            }
        }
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
    /* Hito 9 Etapa B: optional Auto-Aim target indicator in Debug Run when Auto-Aim > 0% */
    if (g_debug_run_mode && g_game.players[0].active &&
        g_game.players[0].autoaim_percent > 0u && g_game.players[0].autoaim_has_target) {
        const float tx = floorf(g_game.players[0].autoaim_target_x * NT_WORLD_SCALE - camera_x);
        const float ty = floorf(g_game.players[0].autoaim_target_y * NT_WORLD_SCALE - camera_y);
        C2D_DrawRectSolid(tx - 5.0f, ty - 5.0f, 0.88f, 10.0f, 2.0f, C2D_Color32(255, 240, 80, 220));
        C2D_DrawRectSolid(tx - 5.0f, ty + 3.0f, 0.88f, 10.0f, 2.0f, C2D_Color32(255, 240, 80, 220));
        C2D_DrawRectSolid(tx - 5.0f, ty - 5.0f, 0.88f, 2.0f, 10.0f, C2D_Color32(255, 240, 80, 220));
        C2D_DrawRectSolid(tx + 3.0f, ty - 5.0f, 0.88f, 2.0f, 10.0f, C2D_Color32(255, 240, 80, 220));
    }
    /* Boss HP bar ONLY in Debug Map Boss Room (NEVER in Normal Run or Debug Run, per user request). */
    if (g_debug_map_mode && g_debug_bosses_mode) {
        const NtGameBoss *ab = nt_game_active_boss(&g_game);
        const NtBossData *bd = ab ? nt_boss_by_id(ab->boss_id) : NULL;
        if (ab && bd && ab->max_hp > 0 && !g_paused && g_start_mode_confirmed &&
            !g_gallery_mode && !g_char_select_mode) {
            const float bx = 90.0f, by = 8.0f, bw = 220.0f, bh = 10.0f;
            const float pct = (float)ab->hp / (float)ab->max_hp;
            const float fw = pct > 0.0f ? (pct < 1.0f ? bw * pct : bw) : 0.0f;
            const char *bname = (g_language == NT_LANGUAGE_EN) ? bd->name_en : bd->name_es;
            C2D_DrawRectSolid(bx - 2.0f, by - 2.0f, 0.85f, bw + 4.0f, bh + 4.0f, C2D_Color32(14, 10, 14, 230));
            C2D_DrawRectSolid(bx, by, 0.86f, bw, bh, C2D_Color32(55, 18, 22, 240));
            if (fw > 0.0f)
                C2D_DrawRectSolid(bx, by, 0.87f, fw, bh,
                    ab->hurt_ticks > 0u ? C2D_Color32(255, 255, 255, 255) : C2D_Color32(225, 42, 42, 255));
            if (g_font_sheet) {
                const float nw = nt_font_measure_width(1.0f, bname);
                draw_nt_font_text(200.0f - nw * 0.5f, by + bh + 3.0f, 1.0f, bname,
                    C2D_Color32(255, 236, 175, 255));
            }
        }
    }
    if (g_paused && g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
        /* Pause overlay on TOP screen showing controls for active mode (Normal vs Debug) + Auto-Aim 0..100% in fntM1! */
        const char *ctrl = nt_language_get(g_language,
            g_debug_run_mode ? NT_TEXT_CONTROLS_DEBUG : NT_TEXT_CONTROLS_NORMAL);
        const char *p = ctrl;
        float py = 18.0f;
        char aa_line[48];
        C2D_DrawRectSolid(28.0f, 8.0f, 0.90f, 344.0f, 224.0f, C2D_Color32(10, 14, 22, 236));
        while (*p && py < 176.0f) {
            char line[64];
            size_t len = 0u;
            while (*p && *p != '\n' && len + 1u < sizeof(line)) line[len++] = *p++;
            line[len] = '\0';
            if (*p == '\n') ++p;
            if (g_font_sheet) {
                const float lw = nt_font_measure_width(1.05f, line);
                const float lsc = lw > 324.0f ? (1.05f * 324.0f / lw) : 1.05f;
                draw_nt_font_text(40.0f, py, lsc, line,
                    py < 24.0f ? C2D_Color32(255, 240, 130, 255) : C2D_Color32(230, 240, 250, 255));
            } else {
                C2D_Text pause_txt;
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&pause_txt, g_text_buffer, line);
                C2D_DrawText(&pause_txt, C2D_WithColor, 40.0f, py, 0.95f, 0.38f, 0.38f,
                    C2D_Color32(230, 240, 250, 255));
            }
            py += 14.0f;
        }
        /* Hito 9: Auto-Aim 0..100% selector in Pause (D-Pad Left/Right, 10% steps) */
        if (nt_game_format_autoaim_label(&g_game, g_language == NT_LANGUAGE_EN, aa_line, sizeof(aa_line)) > 0u) {
            if (g_font_sheet) {
                draw_nt_font_text(40.0f, 180.0f, 1.15f, aa_line,
                    g_autoaim_percent > 0u ? C2D_Color32(110, 245, 255, 255) : C2D_Color32(180, 195, 210, 255));
            } else {
                C2D_Text aa_txt;
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&aa_txt, g_text_buffer, aa_line);
                C2D_DrawText(&aa_txt, C2D_WithColor, 40.0f, 180.0f, 0.95f, 0.44f, 0.44f,
                    C2D_Color32(110, 245, 255, 255));
            }
        }
        if (g_debug_run_mode && g_font_sheet) {
            char rad_l1[64], rad_l2[64];
            (void)nt_game_format_rad_debug_hud(&g_game, g_language == NT_LANGUAGE_EN,
                rad_l1, sizeof(rad_l1), rad_l2, sizeof(rad_l2));
            draw_nt_font_text(40.0f, 198.0f, 0.95f, rad_l1, C2D_Color32(140, 255, 160, 255));
            draw_nt_font_text(40.0f, 212.0f, 0.95f, rad_l2, C2D_Color32(180, 255, 210, 255));
        }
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
    C2D_TextParse(&text, g_text_buffer, message);
    C2D_DrawText(&text, C2D_WithColor, 12, 110, 0.5f, 0.7f, 0.7f,
        C2D_Color32(240, 230, 180, 255));
}

static void render_mutation_select_top(void)
{
    /* Top screen: clean sprLevelUpText / sprLevelUltraText banner; icons + explanation are on bottom screen! */
    const bool is_ultra = g_game.ultra_screen_active != 0u;
    const unsigned hdr_frame = is_ultra ? nt_mutation_atlas.level_ultra_text_frame : nt_mutation_atlas.level_up_text_frame;
    const unsigned hdr_count = is_ultra ? nt_mutation_atlas.level_ultra_text_count : nt_mutation_atlas.level_up_text_count;
    C2D_TargetClear(g_top, is_ultra ? C2D_Color32(14, 24, 14, 255) : C2D_Color32(10, 18, 22, 255));
    C2D_SceneBegin(g_top);
    if (g_mutation_sheet && hdr_count && hdr_frame < C2D_SpriteSheetCount(g_mutation_sheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, g_mutation_sheet, hdr_frame);
        if (sp.image.subtex) {
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, 200.0f, 112.0f);
            C2D_SpriteSetScale(&sp, 2.2f, 2.2f);
            C2D_DrawSprite(&sp);
        }
    }
}

static void render_mutation_select_bottom(void)
{
    /* Bottom screen: mutation/ultra icons row on upper half + centered name & explanation below in fntM1
       with smooth slide-in transition when navigating! */
    static unsigned s_last_sel = 999u;
    static float s_slide_y = 0.0f;
    unsigned i;
    const unsigned n = g_game.mutation_offer_count;
    const unsigned sel = n ? (g_mutation_cursor % n) : 0u;
    const bool is_ultra = g_game.ultra_screen_active != 0u;
    const char *sel_name = NULL, *sel_desc = NULL;
    if (sel != s_last_sel) {
        s_last_sel = sel;
        s_slide_y = 12.0f;
    } else if (s_slide_y > 0.2f) {
        s_slide_y *= 0.72f;
    } else {
        s_slide_y = 0.0f;
    }
    if (n) {
        if (is_ultra) {
            const NtUltraData *ud = nt_ultra_find(g_game.player_race_id, g_game.mutation_offers[sel]);
            if (ud) {
                sel_name = g_language == NT_LANGUAGE_ES ? ud->name_es : ud->name_en;
                sel_desc = g_language == NT_LANGUAGE_ES ? ud->desc_es : ud->desc_en;
            }
        } else {
            const NtMutationData *md = nt_mutation_by_id(g_game.mutation_offers[sel]);
            if (md) {
                sel_name = g_language == NT_LANGUAGE_ES ? md->name_es : md->name_en;
                sel_desc = g_language == NT_LANGUAGE_ES ? md->desc_es : md->desc_en;
            }
        }
    }
    C2D_TargetClear(g_bottom, is_ultra ? C2D_Color32(14, 24, 16, 255) : C2D_Color32(14, 22, 28, 255));
    C2D_SceneBegin(g_bottom);
    /* Mutation / Ultra icons row on bottom screen (touchable or D-Pad / Stick / L / R) */
    for (i = 0u; i < n; ++i) {
        const uint8_t offer_val = g_game.mutation_offers[i];
        const float step = (n >= 5u) ? 58.0f : (is_ultra ? 84.0f : 68.0f);
        const float cx = 160.0f + ((float)i - (float)(n - 1u) * 0.5f) * step;
        const float cy = (i == sel) ? 54.0f : 62.0f;
        unsigned frame_idx = 0u;
        bool has_icon = false;
        if (is_ultra) {
            const NtUltraData *ud = nt_ultra_find(g_game.player_race_id, offer_val);
            if (ud && g_mutation_sheet && ud->eg_icon_frame < nt_mutation_atlas.eg_skill_icon_count) {
                frame_idx = nt_mutation_atlas.eg_skill_icon_frame + ud->eg_icon_frame;
                has_icon = frame_idx < C2D_SpriteSheetCount(g_mutation_sheet);
            }
        } else if (g_mutation_sheet && offer_val < nt_mutation_atlas.skill_icon_count) {
            frame_idx = nt_mutation_atlas.skill_icon_frame + offer_val;
            has_icon = frame_idx < C2D_SpriteSheetCount(g_mutation_sheet);
        }
        if (has_icon) {
            C2D_Sprite sp;
            C2D_ImageTint tint;
            C2D_SpriteFromSheet(&sp, g_mutation_sheet, frame_idx);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, cx, cy);
                C2D_SpriteSetScale(&sp, i == sel ? 1.85f : 1.4f, i == sel ? 1.85f : 1.4f);
                if (i == sel) {
                    C2D_DrawSprite(&sp);
                } else {
                    C2D_PlainImageTint(&tint, C2D_Color32(130, 140, 150, 255), 0.45f);
                    C2D_DrawSpriteTinted(&sp, &tint);
                }
            }
        }
    }
    if (sel_name && sel_desc) {
        const u32 title_col = is_ultra ? C2D_Color32(140, 255, 110, 255) : C2D_Color32(255, 245, 130, 255);
        const float ty = 122.0f + s_slide_y;
        const float dy = 154.0f + s_slide_y;
        if (g_font_sheet) {
            float nw = nt_font_measure_width(1.5f, sel_name);
            float nsc = nw > 300.0f ? (1.5f * 300.0f / nw) : 1.5f;
            float dw, dsc = 1.1f;
            char clean_desc[96];
            size_t si = 0u, di = 0u;
            while (sel_desc[si] && di + 1u < sizeof(clean_desc)) {
                if (sel_desc[si] == '@' && sel_desc[si + 1u]) { si += 2u; continue; }
                clean_desc[di++] = sel_desc[si++];
            }
            clean_desc[di] = '\0';
            nw = nt_font_measure_width(nsc, sel_name);
            draw_nt_font_text(160.0f - nw * 0.5f, ty, nsc, sel_name, title_col);
            dw = nt_font_measure_width(dsc, clean_desc);
            if (dw > 300.0f) { dsc *= 300.0f / dw; dw = nt_font_measure_width(dsc, clean_desc); }
            draw_colored_gml_text(160.0f - dw * 0.5f, dy, 0.2f, dsc * 0.35f, sel_desc,
                C2D_Color32(235, 242, 250, 255));
        }
    }
    if (g_font_sheet) {
        const char *hint = g_language == NT_LANGUAGE_ES ? "< / > ELEGIR   A: CONFIRMAR" : "< / > SELECT   A: CONFIRM";
        const float hw = nt_font_measure_width(1.0f, hint);
        draw_nt_font_text(160.0f - hw * 0.5f, 214.0f, 1.0f, hint, C2D_Color32(150, 175, 195, 255));
    }
}

static void render_hud(unsigned fps)
{
    static char buffer[1024];
    C2D_Text text;
    const NtAreaParams *params = current_area_params();
    const NtWeaponData *weapon = nt_game_current_weapon(&g_game);
    const NtEntity *player = nt_game_player(&g_game);
    if (g_game.mutation_screen_active) {
        render_mutation_select_bottom();
        return;
    }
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
        static const char *const sec_es[4] = { "Enemigos", "Personajes", "Props", "Armas" };
        static const char *const sec_en[4] = { "Enemies", "Characters", "Props", "Weapons" };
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
            C2D_DrawText(&text, C2D_WithColor, 18.0f, 48.0f + (float)s * 26.0f, 0.1f, 0.54f, 0.54f,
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
        const NtBossData *dbg_bd = g_debug_bosses_mode ? nt_boss_by_id(g_debug_boss_cursor) : NULL;
        const NtSecretEventDef *dbg_ev = g_debug_events_mode ? nt_secret_event_by_kind(g_debug_event_cursor) : NULL;
        const char *name = g_debug_events_mode ?
            (dbg_ev ? (g_language == NT_LANGUAGE_EN ? dbg_ev->name_en : dbg_ev->name_es) : "EVENT") :
            g_debug_bosses_mode ?
            (dbg_bd ? (g_language == NT_LANGUAGE_EN ? dbg_bd->name_en : dbg_bd->name_es) : "BOSS") :
            g_debug_weapons_mode ?
            weapon_room_label(g_debug_weapon_class, g_language == NT_LANGUAGE_EN) :
            (g_debug_props_mode ?
                (params ? params->name : "PROPS") :
                (g_game.debug_enemy_name ? g_game.debug_enemy_name : "TODO(source)"));
        C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
        C2D_SceneBegin(g_bottom);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_debug_events_mode ?
                (g_language == NT_LANGUAGE_ES ? "MAPA DEBUG — SALA DE EVENTOS" : "DEBUG MAP — EVENT ROOM") :
            g_debug_bosses_mode ?
                (g_language == NT_LANGUAGE_ES ? "MAPA DEBUG — SALA DE JEFES" : "DEBUG MAP — BOSS ROOM") :
            g_debug_weapons_mode ?
                (g_language == NT_LANGUAGE_ES ? "MAPA DEBUG — SALA DE ARMAS" : "DEBUG MAP — WEAPON ROOM") :
            g_debug_props_mode ?
                (g_language == NT_LANGUAGE_ES ? "MAPA DEBUG — PROPS DESTRUCTIBLES" : "DEBUG MAP — DESTRUCTIBLE PROPS") :
                nt_language_get(g_language, NT_TEXT_DEBUG_TITLE));
        C2D_DrawText(&text, C2D_WithColor, 6, 6, 0.1f, 0.42f, 0.42f,
            C2D_Color32(255, 242, 190, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, name);
        C2D_DrawText(&text, C2D_WithColor, 6, 42, 0.1f, 0.55f, 0.55f,
            C2D_Color32(235, 242, 250, 255));
        if (g_debug_events_mode) {
            char ind[96];
            if (nt_game_format_event_debug_indicator(&g_game, g_language == NT_LANGUAGE_EN,
                    ind, sizeof(ind)) > 0u) {
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&text, g_text_buffer, ind);
                C2D_DrawText(&text, C2D_WithColor, 6, 66, 0.1f, 0.36f, 0.36f,
                    C2D_Color32(150, 255, 190, 255));
            }
        } else if (g_debug_bosses_mode) {
            char ind[80];
            if (nt_game_format_boss_debug_indicator(&g_game, g_language == NT_LANGUAGE_EN,
                    ind, sizeof(ind)) > 0u) {
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&text, g_text_buffer, ind);
                C2D_DrawText(&text, C2D_WithColor, 6, 66, 0.1f, 0.38f, 0.38f,
                    C2D_Color32(255, 165, 140, 255));
            }
        } else if (g_debug_weapons_mode) {
            char ind[80];
            if (nt_game_format_weapon_debug_indicator(&g_game, g_language == NT_LANGUAGE_EN,
                    ind, sizeof(ind)) > 0u) {
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&text, g_text_buffer, ind);
                C2D_DrawText(&text, C2D_WithColor, 6, 66, 0.1f, 0.38f, 0.38f,
                    C2D_Color32(140, 240, 255, 255));
            }
        } else if (!g_debug_props_mode) {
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
            g_debug_events_mode ?
                (g_language == NT_LANGUAGE_ES ? "L/R evento (1-8) | X dispara/reinicia" : "L/R event (1-8) | X trigger/reset") :
            g_debug_bosses_mode ?
                (g_language == NT_LANGUAGE_ES ? "L/R cambia jefe (1-10) | X reinicia" : "L/R switch boss (1-10) | X reset") :
            g_debug_weapons_mode ?
                (g_language == NT_LANGUAGE_ES ? "L/R sala (1-5 Desert) | Tocar arma abajo" : "L/R room (1-5 Desert) | Tap weapon below") :
            g_debug_props_mode ?
                (g_language == NT_LANGUAGE_ES ? "L/R cambia zona" : "L/R change area") :
                nt_language_get(g_language, NT_TEXT_DEBUG_CELL_HINT));
        C2D_DrawText(&text, C2D_WithColor, 6, 88, 0.1f, 0.42f, 0.42f,
            C2D_Color32(190, 220, 230, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            nt_language_get(g_language, NT_TEXT_DEBUG_RESET_HINT));
        C2D_DrawText(&text, C2D_WithColor, 6, 116, 0.1f, 0.44f, 0.44f,
            C2D_Color32(190, 220, 230, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ? "SEL: Enem/Prop/Arm/Jef/Ev | Y: Arma" : "SEL: Enem/Prop/Wep/Bos/Ev | Y: Wep");
        C2D_DrawText(&text, C2D_WithColor, 6, 144, 0.1f, 0.40f, 0.40f,
            C2D_Color32(170, 230, 185, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer,
            nt_language_get(g_language, NT_TEXT_DEBUG_FIRE_HINT));
        C2D_DrawText(&text, C2D_WithColor, 6, 196, 0.1f, 0.36f, 0.36f,
            C2D_Color32(190, 220, 230, 255));
        draw_touch_weapon_card();
        return;
    }
    (void)fps; (void)params; (void)buffer; (void)player; (void)text;
    C2D_TargetClear(g_bottom, C2D_Color32(18, 27, 38, 255));
    C2D_SceneBegin(g_bottom);
    /* 1. Top-left corner: Larger HP bar (text centered in fntM1) + Larger Rad Flask right next to it! */
    {
        const NtAreaAtlas *atlas = current_atlas();
        const size_t sheet_count = g_sheet ? C2D_SpriteSheetCount(g_sheet) : 0u;
        const NtEntity *pl = nt_game_player(&g_game);
        const int hp = (pl && pl->hp > 0) ? (int)pl->hp : 0;
        const int max_hp = g_game.player_max_hp > 0.0f ? (int)g_game.player_max_hp : 8;
        const float hs = 1.65f;
        const float hx = 6.0f, hy = 8.0f;
        const float fg_w = max_hp > 0 ? 84.0f * hs * ((float)hp / (float)max_hp) : 0.0f;
        const float bg_w = max_hp > 0 ? 84.0f * hs * (g_game.player_last_hp / (float)max_hp) : 0.0f;
        const bool hurt = g_game.player_invulnerability_ticks > 0u;
        char hp_str[24];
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
            snprintf(hp_str, sizeof(hp_str), "%d/%d", hp, max_hp);
            if (g_font_sheet) {
                const float tw = nt_font_measure_width(1.45f, hp_str);
                draw_nt_font_text(hx + 44.0f * hs - tw * 0.5f, hy + 3.5f * hs, 1.45f, hp_str,
                    C2D_Color32(255, 255, 255, 255));
            }
        }
        /* Larger Rad Flask (sprExpBar 0..16) right next to HP bar in top-left! */
        if (g_mutation_sheet && nt_mutation_atlas.exp_bar_count >= 17u) {
            const float rs = 1.55f;
            const float rx = hx + 88.0f * hs + 6.0f, ry = 4.0f;
            const uint8_t eframe = nt_game_exp_bar_frame(&g_game);
            C2D_Sprite esp;
            if ((g_game.skillpoints > 0u || g_game.ultrapoints > 0u) && nt_mutation_atlas.exp_bar_level_count &&
                nt_mutation_atlas.exp_bar_level_frame < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_SpriteFromSheet(&esp, g_mutation_sheet, nt_mutation_atlas.exp_bar_level_frame);
                if (esp.image.subtex) {
                    C2D_SpriteSetPos(&esp, rx, ry);
                    C2D_SpriteSetScale(&esp, rs, rs);
                    C2D_DrawSprite(&esp);
                }
            }
            if ((unsigned)(nt_mutation_atlas.exp_bar_frame + eframe) < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_SpriteFromSheet(&esp, g_mutation_sheet, nt_mutation_atlas.exp_bar_frame + eframe);
                if (esp.image.subtex) {
                    C2D_SpriteSetPos(&esp, rx, ry);
                    C2D_SpriteSetScale(&esp, rs, rs);
                    C2D_DrawSprite(&esp);
                }
            }
            if (g_game.level >= 10u && nt_mutation_atlas.ultra_level_count &&
                nt_mutation_atlas.ultra_level_frame < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_SpriteFromSheet(&esp, g_mutation_sheet, nt_mutation_atlas.ultra_level_frame);
                if (esp.image.subtex) {
                    C2D_SpriteSetCenter(&esp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&esp, rx + 8.0f * rs, ry + 12.0f * rs);
                    C2D_SpriteSetScale(&esp, rs, rs);
                    C2D_DrawSprite(&esp);
                }
            } else {
                char lv_str[8];
                snprintf(lv_str, sizeof(lv_str), "%u", (unsigned)g_game.level);
                if (g_font_sheet) {
                    const float lw = nt_font_measure_width(1.35f, lv_str);
                    draw_nt_font_text(rx + 8.0f * rs - lw * 0.5f, ry + 8.0f * rs, 1.35f, lv_str,
                        C2D_Color32(255, 255, 255, 255));
                }
            }
        }
    }
    /* 2. Directly below HP bar: GML 1:1 Weapon silhouettes + reload sweep inside silhouette! */
    if (g_weapon_sheet) {
        const NtWeaponData *slots[2] = { nt_game_current_weapon(&g_game), nt_game_secondary_weapon(&g_game) };
        const uint16_t reloads[2] = { g_game.reload_frames, g_game.secondary_reload_frames };
        int si;
        for (si = 0; si < 2; ++si) {
            const NtWeaponData *w = slots[si];
            const NtWeaponAtlasEntry *e = w ? nt_weapon_atlas_find_id(w->id) : NULL;
            const float sx = (si == 0) ? 26.0f : 96.0f;
            const float sy = 46.0f;
            if (!w || !e || !e->count || e->frame >= C2D_SpriteSheetCount(g_weapon_sheet)) continue;
            {
                C2D_Sprite sp;
                C2D_ImageTint out_t, blk_t;
                u32 out_col = (si == 0) ? C2D_Color32(255, 255, 255, 255) : C2D_Color32(90, 96, 106, 255);
                if (w->is_golden) out_col = C2D_Color32(255, 215, 65, 255);
                C2D_SpriteFromSheet(&sp, g_weapon_sheet, e->frame);
                if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
                    float sc = fminf(36.0f / (float)sp.image.subtex->width, 18.0f / (float)sp.image.subtex->height);
                    if (sc > 1.35f) sc = 1.35f;
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetScale(&sp, sc, sc);
                    C2D_PlainImageTint(&out_t, out_col, 1.0f);
                    C2D_SpriteSetPos(&sp, sx + 1.0f, sy); C2D_DrawSpriteTinted(&sp, &out_t);
                    C2D_SpriteSetPos(&sp, sx - 1.0f, sy); C2D_DrawSpriteTinted(&sp, &out_t);
                    C2D_SpriteSetPos(&sp, sx, sy + 1.0f); C2D_DrawSpriteTinted(&sp, &out_t);
                    C2D_SpriteSetPos(&sp, sx, sy - 1.0f); C2D_DrawSpriteTinted(&sp, &out_t);
                    C2D_PlainImageTint(&blk_t, C2D_Color32(0, 0, 0, 255), 1.0f);
                    C2D_SpriteSetPos(&sp, sx, sy); C2D_DrawSpriteTinted(&sp, &blk_t);
                    if (w->reload_frames > 0u && reloads[si] > 0u) {
                        float prog = (float)reloads[si] / (float)w->reload_frames;
                        Tex3DS_SubTexture sub = *sp.image.subtex;
                        C2D_Image img = sp.image;
                        C2D_ImageTint rel_t;
                        const float full_w = (float)sub.width * sc;
                        const float full_h = (float)sub.height * sc;
                        if (prog > 1.0f) prog = 1.0f;
                        sub.width = (u16)fmaxf(1.0f, floorf((float)sub.width * prog));
                        sub.right = sub.left + (sub.right - sub.left) * prog;
                        img.subtex = &sub;
                        C2D_PlainImageTint(&rel_t, C2D_Color32(255, 255, 255, 130), 1.0f);
                        C2D_DrawImageAt(img, sx - full_w * 0.5f, sy - full_h * 0.5f, 0.25f, &rel_t, sc, sc);
                    }
                }
            }
            if (w->ammo_type >= 1u && w->ammo_type <= 5u) {
                char astr[12];
                const uint16_t cur = g_game.ammo[w->ammo_type];
                const uint16_t low = nt_ammo_type_pickup_amount[w->ammo_type];
                u32 acol = (si == 0) ? C2D_Color32(255, 255, 255, 255) : C2D_Color32(180, 190, 200, 255);
                if (cur == 0u) acol = C2D_Color32(95, 100, 110, 255);
                else if (cur <= low) acol = (si == 0) ? C2D_Color32(255, 70, 70, 255) : C2D_Color32(140, 140, 140, 255);
                snprintf(astr, sizeof(astr), "%u", (unsigned)cur);
                if (g_font_sheet) draw_nt_font_text(sx + 20.0f, sy - 4.0f, 1.15f, astr, acol);
            }
        }
    }
    /* 3. Top-right corner: Acquired mutations (larger) + acquired Ultra icon! */
    if (g_mutation_sheet && nt_mutation_atlas.skill_icon_hud_count > 1u) {
        unsigned mi;
        const float icon_sc = 1.35f;
        const float step = 22.0f;
        unsigned col_idx = 0u;
        for (mi = 0u; mi < g_game.mutation_order_count && mi < 12u; ++mi) {
            const uint8_t mid = g_game.mutation_order[mi];
            if (mid > 0u && mid < nt_mutation_atlas.skill_icon_hud_count &&
                (unsigned)(nt_mutation_atlas.skill_icon_hud_frame + mid) < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_Sprite msp;
                const unsigned row = col_idx / 5u;
                const unsigned col = col_idx % 5u;
                C2D_SpriteFromSheet(&msp, g_mutation_sheet, nt_mutation_atlas.skill_icon_hud_frame + mid);
                if (msp.image.subtex) {
                    C2D_SpriteSetPos(&msp, 314.0f - (float)(col + 1u) * step, 6.0f + (float)row * step);
                    C2D_SpriteSetScale(&msp, icon_sc, icon_sc);
                    C2D_DrawSprite(&msp);
                }
                ++col_idx;
            }
        }
        if (g_game.players[0].active && g_game.players[0].ultra_id_hook > 0u) {
            const NtUltraData *ud = nt_ultra_find(g_game.player_race_id, g_game.players[0].ultra_id_hook);
            if (ud && ud->eg_icon_frame < nt_mutation_atlas.eg_skill_icon_count &&
                (unsigned)(nt_mutation_atlas.eg_skill_icon_frame + ud->eg_icon_frame) < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_Sprite usp;
                const unsigned row = col_idx / 5u;
                const unsigned col = col_idx % 5u;
                C2D_SpriteFromSheet(&usp, g_mutation_sheet, nt_mutation_atlas.eg_skill_icon_frame + ud->eg_icon_frame);
                if (usp.image.subtex) {
                    C2D_SpriteSetPos(&usp, 314.0f - (float)(col + 1u) * step, 6.0f + (float)row * step);
                    C2D_SpriteSetScale(&usp, 0.72f, 0.72f);
                    C2D_DrawSprite(&usp);
                }
            }
        }
    }
    /* 4. Bottom-center: Larger 5 ammo icons + counts in game font (fntM1) */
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
            const float x = 28.0f + (float)i * 58.0f;
            const unsigned cap = nt_game_ammo_cap(&g_game, (uint8_t)type);
            unsigned filled = 0u, icon_index = 0u, bg_index = 0u;
            char count_text[16];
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
                C2D_SpriteSetPos(&bg, x, 190.0f);
                C2D_SpriteSetScale(&bg, 1.95f, 1.95f);
                C2D_DrawSprite(&bg);
            }
            if (atlas && g_sheet && icon_counts[i]) {
                C2D_Sprite icon;
                if (icon_index >= icon_counts[i]) icon_index = icon_counts[i] - 1u;
                C2D_SpriteFromSheet(&icon, g_sheet, icon_frames[i] + icon_index);
                C2D_SpriteSetPos(&icon, x, 190.0f);
                C2D_SpriteSetScale(&icon, 1.95f, 1.95f);
                C2D_DrawSprite(&icon);
            }
            snprintf(count_text, sizeof(count_text), "%u", (unsigned)g_game.ammo[type]);
            if (g_font_sheet) {
                const float cw = nt_font_measure_width(1.1f, count_text);
                draw_nt_font_text(x + 12.0f - cw * 0.5f, 224.0f, 1.1f, count_text,
                    weapon && weapon->ammo_type == type ? C2D_Color32(255, 238, 120, 255) :
                    C2D_Color32(235, 242, 250, 255));
            }
        }
    }
    draw_touch_weapon_card();
    /* 5. Ability indicator (visual only, in fntM1) centered right above ammo icons */
    {
        char ab_text[48];
        const NtPlayerState *ps = nt_game_player_state(&g_game, 0u);
        u32 fg_col = C2D_Color32(140, 235, 165, 255);
        if (ps && ps->ability_state == NT_ABILITY_ACTIVE) fg_col = C2D_Color32(255, 236, 110, 255);
        else if (ps && ps->ability_state == NT_ABILITY_EMPTY) fg_col = C2D_Color32(255, 120, 120, 255);
        if (nt_game_format_ability_hud(&g_game, g_language == NT_LANGUAGE_EN,
            ab_text, sizeof(ab_text)) > 0u && g_font_sheet) {
            const float aw = nt_font_measure_width(1.0f, ab_text);
            draw_nt_font_text(160.0f - aw * 0.5f, 172.0f, 1.0f, ab_text, fg_col);
        }
    }
}

int main(void)
{
    bool running = true;
    bool pending_fire = false, pending_weapon = false, pending_pickup = false, pending_ability = false;
    bool select_was_held = false, select_combo_used = false;
    unsigned fps = 0, fps_frames = 0, vsync_index = 0;
    unsigned fps_min_5s = UINT_MAX, fps_max_5s = 0, fps_sum_5s = 0, fps_windows_5s = 0;
    unsigned log_cpu_sum = 0, log_cpu_max = 0, log_gpu_sum = 0, log_gpu_max = 0, log_samples = 0;
    unsigned peak_cpu_us = 0, peak_gpu_us = 0;
    char peak_cpu_cause[24] = "none", peak_gpu_cause[24] = "none";
    u64 fps_window = 0, previous_tick, log_window = 0;
    FILE *log_file;
    Result romfs_result;
    gfxInitDefault();
    nt3ds_input_init();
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
    g_portal_sheet = C2D_SpriteSheetLoad(nt_portal_atlas_romfs_path);
    g_weapon_sheet = C2D_SpriteSheetLoad(nt_weapon_fx_atlas.romfs_path);
    g_mutation_sheet = C2D_SpriteSheetLoad(nt_mutation_atlas.romfs_path);
    g_font_sheet = C2D_SpriteSheetLoad(nt_font_atlas_romfs_path);
    /* Boss sheets (g_boss_sheet, g_boss_throne_sheet, g_boss_g1_sheet) are lazy-loaded on demand via ensure_boss_sheet(). */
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
        nt3ds_input_poll(&down, &held, &circle, &cstick, &touch);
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
        /* Touch-to-pickup weapon card: ONLY triggers on a fresh tap (down & KEY_TOUCH),
           NEVER while already holding/dragging the touchscreen to aim! Works in Normal, Debug Run & Weapon Room. */
        {
            const bool fresh_tap = (down & KEY_TOUCH) != 0;
            const bool in_card = fresh_tap && g_start_mode_confirmed && !g_gallery_mode &&
                !g_char_select_mode && !g_paused &&
                (float)touch.px >= NT_WEP_CARD_X && (float)touch.px <= NT_WEP_CARD_X + NT_WEP_CARD_W &&
                (float)touch.py >= NT_WEP_CARD_Y && (float)touch.py <= NT_WEP_CARD_Y + NT_WEP_CARD_H &&
                nt_game_nearest_weapon_pickup(&g_game) != NULL;
            if (in_card) {
                raw_input.pickup_pressed = true;
                pending_pickup = true;
                raw_input.touch_active = false;
            } else {
                raw_input.touch_active = (held & KEY_TOUCH) != 0;
            }
        }
        raw_input.touch_x = (float)touch.px; raw_input.touch_y = (float)touch.py;
        if (in_normal_run) {
            const u32 FIRE_KEYS = KEY_R | KEY_ZR;
            const u32 ABILITY_KEYS = KEY_L | KEY_ZL;
            raw_input.fire_held = (held & FIRE_KEYS) != 0;
            if (down & FIRE_KEYS) { raw_input.fire_pressed = true; pending_fire = true; }
            raw_input.active_skill_held = (held & ABILITY_KEYS) != 0;
            if (down & ABILITY_KEYS) { raw_input.active_skill_pressed = true; pending_ability = true; }
            if (down & KEY_A) {
                raw_input.pickup_pressed = true; pending_pickup = true;
                if (g_game.game_over) pending_fire = true;
            }
            if (down & KEY_B) { raw_input.cycle_weapon = true; pending_weapon = true; }
            if (nt_input_select_pause_step((held & KEY_SELECT) != 0,
                (down & ~KEY_SELECT) != 0, &select_was_held, &select_combo_used)) {
                g_paused = !g_paused;
            }
            if (down & KEY_START) {
                raw_input.quit = true;
                g_paused = false;
                select_was_held = select_combo_used = false;
                g_start_mode_confirmed = false;
                g_debug_map_mode = false;
                g_debug_run_mode = false;
                g_gallery_mode = false;
                leave_sprite_gallery();
                g_start_mode_cursor = 0u;
                pending_fire = pending_weapon = pending_pickup = pending_ability = false;
                nt_game_clear_transients(&g_game);
            }
        } else {
            size_t binding;
            const u32 down_t = (down & KEY_ZR) ? (down | KEY_R) : down;
            const u32 ABILITY_KEYS = KEY_L | KEY_ZL;
            raw_input.fire_held = (held & KEY_A) != 0;
            if (g_debug_run_mode && !g_debug_map_mode && g_start_mode_confirmed && !(held & KEY_SELECT)) {
                raw_input.active_skill_held = (held & ABILITY_KEYS) != 0;
                if (down & ABILITY_KEYS) { raw_input.active_skill_pressed = true; pending_ability = true; }
            }
            if (g_debug_run_mode && !g_debug_map_mode && g_language_confirmed &&
                g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
                if (nt_input_select_pause_step((held & KEY_SELECT) != 0,
                    (down & ~KEY_SELECT) != 0, &select_was_held, &select_combo_used)) {
                    g_paused = !g_paused;
                }
            }
            for (binding = 0; binding < NT_CONTROL_TABLE_COUNT; ++binding) {
                if ((down_t & NT_CONTROL_TABLE[binding].key) != NT_CONTROL_TABLE[binding].key) continue;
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
                        if (g_debug_events_mode) step_debug_event(-1);
                        else if (g_debug_bosses_mode) step_debug_boss(-1);
                        else if (g_debug_weapons_mode) step_debug_weapon_class(-1);
                        else if (g_debug_props_mode) step_debug_props_area(-1);
                        else step_debug_enemy(-1);
                    } else raw_input.next_area = true;
                    break;
                case NT_CONTROL_NEXT_SUBAREA:
                    if (g_debug_map_mode && g_start_mode_confirmed) {
                        if (g_debug_events_mode) step_debug_event(1);
                        else if (g_debug_bosses_mode) step_debug_boss(1);
                        else if (g_debug_weapons_mode) step_debug_weapon_class(1);
                        else if (g_debug_props_mode) step_debug_props_area(1);
                        else step_debug_enemy(1);
                    } else raw_input.next_subarea = true;
                    break;
                case NT_CONTROL_REGENERATE:
                    if (g_debug_map_mode && g_start_mode_confirmed) {
                        if (g_debug_events_mode) {
                            if (g_game.debug_event_triggered) (void)begin_debug_event_room();
                            else (void)nt_game_debug_event_trigger(&g_game);
                        }
                        else if (g_debug_bosses_mode) (void)begin_debug_boss_room();
                        else if (g_debug_weapons_mode) {
                            if (held & KEY_SELECT) {
                                g_game.debug_show_explo_overlay = !g_game.debug_show_explo_overlay;
                            } else {
                                (void)begin_debug_weapon_room();
                            }
                        }
                        else if (g_debug_props_mode) (void)begin_debug_props_room();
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
                        g_debug_props_mode = false;
                        g_debug_weapons_mode = false;
                        g_debug_bosses_mode = false;
                        g_debug_events_mode = false;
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
                            if (!g_debug_props_mode && !g_debug_weapons_mode && !g_debug_bosses_mode && !g_debug_events_mode) {
                                g_debug_props_mode = true;
                                (void)begin_debug_props_room();
                            } else if (g_debug_props_mode) {
                                g_debug_props_mode = false;
                                g_debug_weapons_mode = true;
                                (void)begin_debug_weapon_room();
                            } else if (g_debug_weapons_mode) {
                                g_debug_weapons_mode = false;
                                g_debug_bosses_mode = true;
                                (void)begin_debug_boss_room();
                            } else if (g_debug_bosses_mode) {
                                g_debug_bosses_mode = false;
                                g_debug_events_mode = true;
                                (void)begin_debug_event_room();
                            } else {
                                g_debug_events_mode = false;
                                (void)begin_debug_enemy_cell();
                            }
                        } else {
                            /* Pause in Debug Run is handled on SELECT release via nt_input_select_pause_step. */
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
            if (g_gallery_section == 4u) {
                const unsigned total_m = (unsigned)NT_MUTATION_COUNT + 3u;
                if (down & KEY_LEFT) g_gallery_mutation = (g_gallery_mutation + total_m - 1u) % total_m;
                if (down & KEY_RIGHT) g_gallery_mutation = (g_gallery_mutation + 1u) % total_m;
            } else if (g_gallery_section == 3u) {
                if ((down & KEY_LEFT) && nt_arsenal_weapon_count)
                    g_gallery_weapon = (g_gallery_weapon + (unsigned)nt_arsenal_weapon_count - 1u) %
                        (unsigned)nt_arsenal_weapon_count;
                if ((down & KEY_RIGHT) && nt_arsenal_weapon_count)
                    g_gallery_weapon = (g_gallery_weapon + 1u) % (unsigned)nt_arsenal_weapon_count;
                if (down & (KEY_UP | KEY_DOWN)) g_gallery_state ^= 1u;
            } else if (g_gallery_section == 2u) {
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
            pending_ability = false;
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
            pending_ability = false;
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
        /* Hito 9: adjust Auto-Aim 0..100% (10% steps) via D-Pad Left/Right while paused! */
        if (g_paused && g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
            if (down & KEY_DLEFT) {
                g_autoaim_percent = g_autoaim_percent >= 10u ? (uint8_t)(g_autoaim_percent - 10u) : 0u;
                nt_game_set_autoaim_percent(&g_game, 0u, g_autoaim_percent);
            }
            if (down & KEY_DRIGHT) {
                g_autoaim_percent = g_autoaim_percent <= 90u ? (uint8_t)(g_autoaim_percent + 10u) : 100u;
                nt_game_set_autoaim_percent(&g_game, 0u, g_autoaim_percent);
            }
        }
        nt_game_set_autoaim_percent(&g_game, 0u, g_autoaim_percent);
        if (g_language_confirmed && g_start_mode_confirmed && !g_debug_map_mode && g_debug_run_mode && !g_paused && !g_game.mutation_screen_active) {
            if (held & KEY_SELECT) {
                /* Hito 8 Etapa B/F Debug Run combos:
                   SELECT+R = Area, SELECT+L = Subarea, SELECT+B = Next Character, SELECT+A = Level Up, SELECT+X = +Mutation. */
                if (down & KEY_R) begin_area_change(1);
                if (down & KEY_L) begin_subarea_change(1);
                if (down & KEY_B) {
                    const uint8_t next_r = (uint8_t)((g_game.player_race_id % (uint8_t)nt_playable_character_count) + 1u);
                    nt_game_set_character(&g_game, next_r);
                }
                if (down & KEY_A) { nt_game_debug_level_up(&g_game); g_mutation_cursor = 0u; }
                /* Hito 11 Etapa B: SELECT+X cycles secret zones (100..107); replaces prior +Mut (available via SELECT+A). */
                if (down & KEY_X) {
                    enter_debug_secret_area();
                }
                /* Revision 5 Etapa B: SELECT + D-Pad tools (0 conflict with existing combos) */
                if (down & KEY_DLEFT) (void)nt_game_debug_remove_last_mutation(&g_game);
                if (down & KEY_DRIGHT) {
                    const uint8_t cur_u = g_game.players[0].ultra_id_hook;
                    const uint8_t max_u = (g_game.player_race_id == NT_RACE_HORROR) ? 3u : 2u;
                    (void)nt_game_debug_set_ultra(&g_game, (uint8_t)((cur_u + 1u) % (max_u + 1u)));
                }
                if (down & KEY_DUP) {
                    (void)nt_game_debug_spawn_rad_source(&g_game, g_game.debug_rad_source_cursor);
                    g_game.debug_rad_source_cursor = (uint8_t)((g_game.debug_rad_source_cursor + 1u) % 6u);
                }
                if (down & KEY_DDOWN) {
                    nt_game_setup_trajectory_test_scene(&g_game);
                    g_game.world_is_walkable = NULL;
                    nt_world_props_init(&g_world_props);
                    g_world_tiles_ready = false;
                }
            } else {
                /* L/ZL = Active Skill (handled above); R = Cycle 121 arsenal weapons. */
                if (down & KEY_R) nt_game_cycle_arsenal_weapon(&g_game, 1);
            }
            if (!(held & KEY_SELECT) && intent.regenerate) {
                ++g_seed;
                begin_level_reload();
            }
        }
        /* Revisión 7 Etapa B: Boss Room debug tools (X=Freeze, Y=Force Attack, D-Down=Hitboxes) */
        if (g_debug_map_mode && g_debug_bosses_mode && !g_paused) {
            if (down & KEY_X) nt_game_debug_boss_toggle_freeze(&g_game);
            if (down & KEY_Y) nt_game_debug_boss_force_attack(&g_game, (uint8_t)(g_game.debug_boss_forced_attack + 1u));
            if (down & KEY_DDOWN) nt_game_debug_boss_toggle_hitboxes(&g_game);
        }
        /* Prioridad A Etapa B: Crown selection input at full 60 Hz */
        if (g_game.crown_screen_active && g_game.crown_offer_count > 0u) {
            const unsigned n = g_game.crown_offer_count;
            if (down & (KEY_LEFT | KEY_UP | KEY_L)) g_mutation_cursor = (g_mutation_cursor + n - 1u) % n;
            if (down & (KEY_RIGHT | KEY_DOWN | KEY_R)) g_mutation_cursor = (g_mutation_cursor + 1u) % n;
            if (down & KEY_A) {
                (void)nt_game_select_crown_offer(&g_game, (uint8_t)(g_mutation_cursor % n));
                g_mutation_cursor = 0u;
            }
            g_logic_accum_ticks = 0;
            pending_fire = false; pending_weapon = false; pending_ability = false; pending_pickup = false;
        }
        /* Mutation/Ultra selection input at full 60 Hz (BEFORE 30 FPS skip, matching Character Select!) */
        if (g_game.mutation_screen_active && g_game.mutation_offer_count > 0u) {
            const unsigned n = g_game.mutation_offer_count;
            const bool is_ultra = g_game.ultra_screen_active != 0u;
            if (down & (KEY_LEFT | KEY_UP | KEY_L)) g_mutation_cursor = (g_mutation_cursor + n - 1u) % n;
            if (down & (KEY_RIGHT | KEY_DOWN | KEY_R)) g_mutation_cursor = (g_mutation_cursor + 1u) % n;
            if (down & KEY_A) {
                (void)nt_game_select_mutation_offer(&g_game, (uint8_t)(g_mutation_cursor % n));
                g_mutation_cursor = 0u;
            }
            if (down & KEY_TOUCH) {
                touchPosition tp;
                hidTouchRead(&tp);
                if (tp.py >= 18 && tp.py <= 104) {
                    const float step = (n >= 5u) ? 58.0f : (is_ultra ? 84.0f : 68.0f);
                    unsigned bi;
                    for (bi = 0u; bi < n; ++bi) {
                        const float cx = 160.0f + ((float)bi - (float)(n - 1u) * 0.5f) * step;
                        if (fabsf((float)tp.px - cx) <= 28.0f) {
                            if (bi == g_mutation_cursor) {
                                (void)nt_game_select_mutation_offer(&g_game, (uint8_t)bi);
                                g_mutation_cursor = 0u;
                            } else {
                                g_mutation_cursor = bi;
                            }
                            break;
                        }
                    }
                }
            }
            g_logic_accum_ticks = 0;
            pending_fire = false; pending_weapon = false; pending_ability = false; pending_pickup = false;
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
            game_input.ability_pressed = pending_ability;
            game_input.ability_held = intent.active_skill_held;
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
            if (g_game.van_can_board && (down & KEY_A)) {
                (void)nt_game_try_board_van(&g_game);
            } else if (down & KEY_A) {
                /* Secret-route 1:1 interaction: CarVenusFixed (103), IceFlower (105), Vault CrownPickup (100) */
                (void)nt_game_interact_secret_prop(&g_game);
            }
            nt_game_step(&g_game, game_input);
            g_world_props.throne_generators_active = (g_game.throne_active != 0u);
            if (g_game.cuz_active && !g_game.cuz_crying) {
                size_t pti;
                for (pti = 0u; pti < NT_WORLD_PROP_CAPACITY; ++pti) {
                    const NtWorldProp *wp = &g_world_props.prop_storage[pti];
                    if (g_world_props.prop_used[pti] && wp->def && wp->dead &&
                        strcmp(wp->def->name, "VenuzTV") == 0) {
                        nt_game_trigger_secret_event(&g_game, NT_SEVENT_VENUZ_TV, wp->x, wp->y);
                        break;
                    }
                }
            }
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
                                    nt_game_spawn_trap_fire(&g_game, tp->x - 6.0f, tp->y + 5.0f, 180.0f);
                                if (!nt_world_sub_is_wall(&g_world_tiles, sx + 1, sy))
                                    nt_game_spawn_trap_fire(&g_game, tp->x + 22.0f, tp->y + 5.0f, 0.0f);
                            } else {
                                if (!nt_world_sub_is_wall(&g_world_tiles, sx, sy - 1))
                                    nt_game_spawn_trap_fire(&g_game, tp->x + 8.0f, tp->y - 6.0f, 90.0f);
                                if (!nt_world_sub_is_wall(&g_world_tiles, sx, sy + 1))
                                    nt_game_spawn_trap_fire(&g_game, tp->x + 8.0f, tp->y + 22.0f, 270.0f);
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
                    /* ProtoStatue (X-2): player projectiles open & destroy charged statue -> green ProtoPortal to 100 Vault! */
                    if (!pr->hostile && g_game.proto_statue_active) {
                        if (nt_game_damage_proto_statue(&g_game, pr->x, pr->y, rad, (float)dmg) &&
                            !pr->slash && !pr->area_effect && !pr->bolt) {
                            (void)nt_game_trigger_projectile_impact(&g_game, pi);
                        }
                    }
                    /* CarVenus/Collision_Shank.gml: Screwdriver melee hit repairs CarVenus -> CarVenusFixed (then press A -> 103 Mansion!) */
                    if (pr->slash && !pr->hostile && current_area_id() == 3 && !g_game.portal_active) {
                        const NtWeaponData *cw = nt_game_current_weapon(&g_game);
                        if (cw && cw->name && (strcmp(cw->name, "Screwdriver") == 0 || strcmp(cw->name, "Golden Screwdriver") == 0)) {
                            (void)nt_game_repair_venus_car(&g_game, pr->x, pr->y, rad);
                        }
                    }
                    hr = nt_world_props_damage_circle(&g_world_props, pr->x, pr->y, rad, dmg,
                        g_level_seed ^ (uint32_t)pi);
                    if (hr.hit) {
                        if (!pr->slash && !pr->area_effect && !pr->bolt) {
                            /* Rev 4 Etapa E: preserve full weapon Destroy_0 effect (explosion/split/meat) on prop hit! */
                            (void)nt_game_trigger_projectile_impact(&g_game, pi);
                        }
                        if (hr.destroyed) {
                            if (hr.raddrop > 0u) {
                                (void)nt_game_spawn_rads(&g_game, hr.x, hr.y, hr.raddrop);
                            }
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
            /* Rev 4 Etapa E: PortalShock destroys props in 44px radius (explosive props detonate!) */
            if (g_game.portal_shock_pending) {
                unsigned k;
                const float psx = g_game.portal_shock_x, psy = g_game.portal_shock_y;
                g_game.portal_shock_pending = 0u;
                for (k = 0; k < 6u; ++k) {
                    NtPropHitResult hr = nt_world_props_damage_circle(&g_world_props, psx, psy, 44.0f, 999,
                        g_level_seed ^ (0x540C0000u + k));
                    if (!hr.hit) break;
                    if (hr.destroyed) {
                        if (hr.fx == NT_PROP_FX_EXPLOSION) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 0u);
                        else if (hr.fx == NT_PROP_FX_GREEN_EXPLOSION) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 12.0f, 1u);
                        else if (hr.fx == NT_PROP_FX_TOXIC_GAS) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 3u);
                        else if (hr.fx == NT_PROP_FX_WATER_MINE) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 4u);
                    }
                }
            }
            /* Rev 4 Etapa E: explosions chain damage into nearby props (Barrels, Cars, etc.) */
            if (g_game.explo_prop_pending) {
                unsigned k;
                const float epx = g_game.explo_prop_x, epy = g_game.explo_prop_y;
                const float epr = g_game.explo_prop_rad;
                const int32_t epd = (int32_t)(g_game.explo_prop_dmg > 1.0f ? g_game.explo_prop_dmg : 5.0f);
                g_game.explo_prop_pending = 0u;
                for (k = 0; k < 4u; ++k) {
                    NtPropHitResult hr = nt_world_props_damage_circle(&g_world_props, epx, epy, epr, epd,
                        g_level_seed ^ (0xE0C40000u + k));
                    if (!hr.hit) break;
                    if (hr.destroyed) {
                        if (hr.fx == NT_PROP_FX_EXPLOSION) nt_game_spawn_explosion_typed(&g_game, hr.x, hr.y, NT_EXPLO_NORMAL);
                        else if (hr.fx == NT_PROP_FX_GREEN_EXPLOSION) nt_game_spawn_explosion_typed(&g_game, hr.x, hr.y, NT_EXPLO_GREEN);
                        else if (hr.fx == NT_PROP_FX_TOXIC_GAS) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 3u);
                        else if (hr.fx == NT_PROP_FX_WATER_MINE) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 4u);
                    }
                }
            }
            if (g_game.portal_transition_ready && !g_transition_pending) {
                if (g_game.crown_points > 0u && !g_game.crown_screen_active && !g_game.mutation_screen_active) {
                    /* Prioridad A Etapa B: open Crown selection screen on leaving Crown Vault! */
                    (void)nt_game_begin_crown_screen(&g_game, (uint32_t)g_loops);
                    g_mutation_cursor = 0u;
                } else if ((g_game.skillpoints > 0u || g_game.ultrapoints > 0u) && !g_game.mutation_screen_active && !g_game.crown_screen_active) {
                    /* Hito 7 / Rev 5: open LevCont mutation/ultra selection screen before next level! */
                    (void)nt_game_begin_mutation_screen(&g_game);
                    g_mutation_cursor = 0u;
                } else if (!g_game.mutation_screen_active && !g_game.crown_screen_active) {
                    /* Always route through advance_world_after_portal() -> nt_game_resolve_next_stage()
                       so secret portals (100..107), Vault/Crib return, Cursed Caves, and loops work in every subarea! */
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
            pending_ability = false;
            pending_pickup = false;
        }
        if (g_game.mutation_screen_active && g_game.mutation_offer_count > 0u) {
            g_logic_accum_ticks = 0; /* Input already handled at full 60 Hz above! */
            pending_fire = false;
            pending_weapon = false;
            pending_ability = false;
            pending_pickup = false;
        }
        if (g_loading_frames) {
            render_loading();
            --g_loading_frames;
        } else if (g_game.mutation_screen_active) {
            render_mutation_select_top();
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
    if (g_boss_g1_sheet) { C2D_SpriteSheetFree(g_boss_g1_sheet); g_boss_g1_sheet = NULL; }
    if (g_boss_throne_sheet) { C2D_SpriteSheetFree(g_boss_throne_sheet); g_boss_throne_sheet = NULL; }
    if (g_boss_sheet) { C2D_SpriteSheetFree(g_boss_sheet); g_boss_sheet = NULL; }
    if (g_weapon_sheet) { C2D_SpriteSheetFree(g_weapon_sheet); g_weapon_sheet = NULL; }
    if (g_mutation_sheet) { C2D_SpriteSheetFree(g_mutation_sheet); g_mutation_sheet = NULL; }
    if (g_font_sheet) { C2D_SpriteSheetFree(g_font_sheet); g_font_sheet = NULL; }
    if (g_portal_sheet) { C2D_SpriteSheetFree(g_portal_sheet); g_portal_sheet = NULL; }
    if (g_char_sheet) { C2D_SpriteSheetFree(g_char_sheet); g_char_sheet = NULL; }
    unload_area_atlas();
    if (g_text_buffer) C2D_TextBufDelete(g_text_buffer);
    C2D_Fini();
    C3D_Fini();
    if (R_SUCCEEDED(romfs_result)) romfsExit();
    nt3ds_input_exit();
    gfxExit();
    return 0;
}
