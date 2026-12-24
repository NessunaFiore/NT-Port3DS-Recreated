#include <time.h>
#include <3ds.h>
#include <citro2d.h>
#include <3ds/allocator/linear.h>
#include <malloc.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nt_profile.h"
#include "nt_unlock.h"
#include "nt_sheet_cache.h"
#include "nt_achievement_data.h"

#include "nt3ds_input.h"
#include "nt3ds_cpp.h"
#include "nt3ds_audio.h"
#include "nt_settings.h"
#include "nt_spiral.h"
#include "nt_light.h"
#include "nt_camp.h"
#include "nt_weather.h"
#include "nt_boss_intro.h"
#include "nt_title.h"
#include "nt_replay_selftest.h"
#include "nt_coop.h"
#include "nt_bigfont.h"
#include "nt_tutorial.h"
#include "nt_route.h"
#include "nt_strings.h"
#include "nt_names.h"
#include "nt_tips.h"
#include "nt_area_atlases.h"
#include "nt_area_params.h"
#include "nt_levelgen.h"
#include "nt_world_tiles.h"
#include "nt_world_props.h"
#include "nt_gameplay.h"
#include "nt_credits_data.h"
#include "nt_character_data.h"
#include "nt_ultra_data.h"
#include "nt_input.h"
#include "input_controls.h"
#include "language.h"
#include "nt_hud.h"
#include "nt_ranking.h"
#include "nt3ds_net.h"
#include "nt3ds_store.h"
#include "nt3ds_link.h"

enum { MAP_W = 64, MAP_H = 128, MAP_CELLS = MAP_W * MAP_H, TILE_SIZE = 32 };
enum { MAKER_CAPACITY = 2048, LOADING_FRAMES = 24 }; /* long enough to see the spiral */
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
static bool g_epilogue_loading;
static size_t g_area_id_count;
static uint32_t g_seed = 1; /* GML scrRngStatesInit.gml:17 initial seed. */
static uint32_t g_level_seed;
static C2D_SpriteSheet g_sheet;
static C2D_SpriteSheet g_world_sheet;
static C2D_SpriteSheet g_fallback_sheets[NT_SHEET_SLOTS];
static int g_fallback_area_ids[NT_SHEET_SLOTS] = {-1, -1, -1, -1};
static unsigned g_fallback_used[NT_SHEET_SLOTS];
static unsigned g_render_frame = 2u;
static C2D_SpriteSheet g_char_sheet;
static C2D_SpriteSheet g_portal_sheet;
static C2D_SpriteSheet g_weapon_sheet;
static C2D_SpriteSheet g_mutation_sheet;
static C2D_SpriteSheet g_font_sheet;
static C2D_SpriteSheet g_charselect_sheet;
static C2D_SpriteSheet g_camp_sheet; /* character select only */
static C2D_SpriteSheet g_camp_area_sheet; /* area 0 tiles, character select only */
static NtCamp g_camp;
static u64 g_camp_step_ms;
static u64 g_camp_pick_ms;           /* when the selection last changed */
static size_t g_camp_picked, g_camp_previous;
static C2D_SpriteSheet g_boss_sheet;
static C2D_SpriteSheet g_boss_g2_sheet;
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
static NtSpiral g_spiral;
static bool g_spiral_ready, g_spiral_outro;
static NtLightList g_lights;
static C3D_RenderTarget *g_top, *g_bottom;
static C2D_TextBuf g_text_buffer;
static unsigned g_cpu_samples[120], g_gpu_samples[120], g_metric_next, g_metric_count;
static unsigned g_cpu_avg_us, g_cpu_max_us, g_gpu_avg_us, g_gpu_max_us;
static unsigned g_citro_cpu_us, g_cmd_buffer_percent;
static unsigned g_sprites_drawn_frame;
static unsigned g_projectile_outside_live;
static bool g_mode_60fps;
static bool g_fps_valid;
static bool g_language_confirmed = true; /* the language lives in the settings */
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
static NtMusicState g_music;
static bool g_audio_ready;
static u64 g_audio_tick_accum;
static bool g_cstick_crosshair_active;
static bool g_stylus_aiming; /* the stylus reticle is on screen: hide the auto-aim one */
static float g_cstick_aim_dist = 32.0f;
static float g_crosshair_world_x, g_crosshair_world_y, g_crosshair_alpha;
static bool g_crosshair_initialized;
static unsigned g_start_mode_cursor;
static NtSettings g_settings;
static bool g_settings_dirty;
static unsigned g_pause_row; /* 0 = controls page, 1..NT_SETTING_COUNT = option rows */
static void draw_pause_line(float x, float y, const char *line, u32 color);
/* Word-wrapped game-font text centred on center_x; returns the y below the last line. */
static float draw_centered_text(float center_x, float y, const char *text, float max_width, u32 color);
static NtWorldProp *find_world_prop(const char *name, NtHandle *handle);
static void draw_loading_spiral(void);
static bool g_spiral_lite; /* see draw_spiral_layer */
static void draw_spiral(const NtSpiral *spiral, int area, float ox, float oy, bool character);
static NtSpiral g_levelup_spiral; /* LevCont/Draw_0.gml: scrDrawSpiral behind both screens */
static void add_floor_lights(float camera_x, float camera_y);
#define CHAR_GRID_X 10.0f
#define CHAR_GRID_Y 98.0f
#define CHAR_GRID_W 50.0f
#define CHAR_GRID_H 58.0f
static void step_loading_spiral(void);
static void draw_weather(bool sky, float left, float top, float depth);
static void draw_fog(float left, float top);
static void update_weather(NtWeather *weather, int area, u64 *last_ms, float left, float top,
    NtWeatherFloorFn is_floor, bool running);
static bool game_floor(void *context, float x, float y);
static void render_pause_top(void);
#define PAUSE_ROW_Y 30.0f
#define PAUSE_ROW_H 24.0f
#define PAUSE_BAR_X 182.0f
#define PAUSE_BAR_W 102.0f /* sprOptionSlider width - 10 */
#define PAUSE_BUTTON_Y 204.0f
static void render_pause_bottom(void);
static void render_death_top(void);
static void render_death_bottom(void);
static void draw_fit_line(float x, float y, const char *text, u32 color, float max_w);
static float nt_font_measure_width(float scale, const char *str);
static const char *tr(NtStr id); /* menu text in the chosen language */
static void place_secret_structures(void); /* one entity per secret structure */
static void draw_big_fit(float center_x, float center_y, const char *text, u32 color, float max_w);
enum { MENU_MAIN, MENU_SOUND, MENU_VIDEO, MENU_GAME, MENU_CONTROLS, MENU_LANGUAGE, MENU_CREDITS };
#define MENU_CREDITS_ROW NT_SETTING_COUNT /* a row that opens a page */
#define MENU_CPP_ROW (NT_SETTING_COUNT + 1) /* Old 3DS: the Circle Pad Pro calibration screen */
static unsigned g_menu_page, g_menu_row;
static bool menu_input(u32 down, u32 held);
static int g_bind_id = -1; /* control waiting for its new button */
static int g_sheet_area = -1; /* area whose atlas g_sheet holds */
static C2D_SpriteSheet g_secret_sheet; /* secret structures, loaded on their levels */
static C2D_SpriteSheet g_extra_sheet; /* small shared FX and one-shot enemy animations */
/* Frame layout of nt3ds_secret.t3x (tools/prepare_area_assets.py). */
#define SECRET_STATUE_IDLE1 0u
#define SECRET_STATUE_HURT1 1u
#define SECRET_STATUE_IDLE2 4u
#define SECRET_STATUE_HURT2 5u
#define SECRET_STATUE_DEAD 8u
#define SECRET_STATUE_LIGHTS 11u
#define SECRET_STATUE_CHARGED 51u
#define SECRET_GRATE 59u
#define SECRET_FLOWER 61u
#define SECRET_FLOWER_HURT 62u
#define SECRET_CROWN 65u
#define SECRET_CAR_FIX 66u
#define SECRET_CAR_FIXED 73u
#define SECRET_EXPLO 77u /* 4 frames per destination: 100, 101, 102, 103, 105, 106 */
#define SECRET_LAST_BALL 101u
#define SECRET_FRAMES 105u
/* Walls standing when a secret portal started breaking the level (FloorExplo/Create_0.gml:12). */
static uint8_t g_foreign_floor[(MAP_CELLS * 4 + 7) / 8];
static int g_foreign_area;
static void draw_menu_splat(float x, float y);
static void draw_side_art(void);
static void blend_additive(void);
static void blend_normal(void);
static void draw_beam_glow(C2D_Sprite beam);
static void draw_saving_icon(float x, float y, unsigned frame);
static void draw_ui_scaled(size_t frame, float x, float y, float depth, float scale);
static bool g_save_notice = true; /* first boot screen */
static u64 g_saved_ms;
static volatile bool g_was_suspended;
static bool death_screen(void);
static bool unlock_screen_pending(void);
static bool unlock_screen_active(void);
static void unlock_screen_input(u32 down);
static void render_unlock_screen(void);
static unsigned g_death_ticks; /* logic ticks on the game over screen */
static unsigned g_death_cursor; /* 0 retry, 1 menu */
static void draw_boss_intro(void);
static C2D_SpriteSheet extra_sheet(void);
static void stop_boss_intro(void);
static void draw_title_top(void);
static C2D_SpriteSheet g_ui_sheet; /* big font, logo glow and pause icons */
#define UI_LOGO_GLOW 75u
#define UI_KILLS 76u
#define UI_MAP_DOT 77u
#define UI_MAP_CROWN 78u
#define UI_SPLAT 79u
#define UI_MAP_ICON 80u
#define UI_MAP_ICON_B 265u /* the B skins, after the Switch glyphs */
#define BIG_WHITE C2D_Color32(255, 255, 255, 255)
#define BIG_GRAY C2D_Color32(150, 150, 150, 255)
#define BIG_DARK C2D_Color32(75, 75, 75, 255)
static void draw_big_text(float center_x, float center_y, const char *text, u32 color);
static void draw_ui_sprite(size_t frame, float x, float y, float depth, float alpha);
static void collect_glow(NtGameDrawKind kind, float x, float y);
static void draw_glows(void);
static void draw_clock(void);
static void render_pause_corners(void);
static void draw_popups(float camera_x, float camera_y);
static void draw_roadmap(float center_x, float y);
static void draw_corner_portrait(unsigned race, float slide, float depth);
static float g_portrait_lift; /* px the pause raises the portrait above the splats */
static bool g_portrait_headless; /* the pause of a headless Chicken */
static float g_portrait_dim; /* 0..1 black mixed into the corner portrait (pause) */
static uint32_t g_pause_frame; /* 30 Hz frames since the pause opened */
static void ui_sound(uint16_t id);
static void draw_campfire_view(bool bottom);
static bool race_open(unsigned race);
static size_t camp_shown_index(void);
static void render_char_select_bottom(void);
static void draw_sheet_frame_at(unsigned frame_idx, float x, float y,
    float draw_w, float draw_h, u32 fallback);
static void draw_sheet_frame_native(unsigned frame_idx, float x, float y);
static void draw_wall_outline_cropped(unsigned frame_idx, NtWallOutlineRect rc, float x, float y);
static void draw_game_entity_real(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index);
static uint32_t area_shadow_color(int area);
static void draw_wall_shadows(const NtWorldTiles *wt, const NtAreaAtlas *atlas, float scale,
    float camera_x, float camera_y, float view_w, int area);
static C2D_SpriteSheet g_sheet_override; /* campfire draws with its own atlas */
static NtRoute g_route;
static bool g_loadout_open;              /* character select: crown and weapon panel */
static uint8_t g_loadout_crown = 1u;     /* NT_CROWN_NONE */
static uint16_t g_loadout_weapon;        /* golden weapon id; 0 = the mutant's own */
static NtWorldTiles g_camp_tiles;
static bool g_camp_tiles_ready;
static uint8_t g_camp_floor_meta[NT_CAMP_SIZE * NT_CAMP_SIZE];
static uint8_t g_camp_sub_kind[NT_CAMP_SIZE * NT_CAMP_SIZE * 4];
static uint8_t g_camp_sub_meta[NT_CAMP_SIZE * NT_CAMP_SIZE * 4];
static float g_camp_left, g_camp_top; /* top screen view; the bottom one continues it */
#define UI_RANDOM 92u
#define UI_BACK 93u
#define UI_GO 99u /* six frames */
#define UI_SLIDER 105u      /* sprOptionSlider: track */
#define UI_SLIDER_FILL 106u /* sprOptionSlider: filled part */
#define UI_SLIDER_END 107u
#define UI_CAUSE_EXPLOSION 108u /* then popo, toxic, disc, blood hammer */
#define UI_MENU_SPLAT 113u
#define UI_SAVING 114u /* 31 frames */
#define UI_CYRILLIC 145u /* 33 brush glyphs */
#define UI_CROSSHAIR 178u /* eight 16x16 */
#define UI_LOADOUT_ARROW 186u /* closed, open */
#define UI_CROWNS 188u    /* sprLoadoutCrown, by crown id */
#define UI_SKINS 202u     /* sprLoadoutSkin: (race - 1) * 2 + skin */
#define UI_LOCKED_CHARS 277u  /* sprCharSelectLocked, by race - 1 */
#define UI_LOCKED_CROWNS 289u /* sprLockedLoadoutCrown, by crown id */
#define UI_LOCKED_SKINS 303u  /* sprLoadoutSkinLocked B, by race - 1 */
#define UI_UNLOCK_SPLAT 315u  /* sprUnlockPopupSplat, 4 frames, origin 180,32 */
#define UI_TROPHY 319u        /* sprButtonAchievements */
#define UI_UNLOCKED_TEXT 320u /* sprTextUnlocked, origin 97,0 */
#define UI_ROGUE_HUD 226u     /* sprRogueAmmoHUD, four frames */
#define UI_ROGUE_HUD_TB 230u  /* seven frames, Super Portal Strike */
#define UI_LOADOUT_WEAPONS 237u
#define UI_SWITCH 257u /* sprSwitchBig: A, B, X, Y, L, R, ZL, ZR */
/* weapon ids with wep_lout art, in atlas order (prepare_area_assets.py) */
static const uint8_t k_loadout_art[] =
    {1, 39, 40, 41, 42, 43, 44, 45, 46, 56, 81, 98, 99, 100, 101, 102, 103, 122, 123, 127};
static C2D_SpriteSheet g_skin_sheet; /* B skins: portraits 0..11, then the animations */
static uint8_t g_skin[12];           /* chosen per mutant: 0 A, 1 B */
static uint8_t g_run_skin;           /* skin of the run in progress */
static uint8_t g_coop_partner_skin;  /* co-op: the partner's skin (each mutant keeps its own sprites) */
static void draw_card_description(float center_x, float y, const char *text);
#define SELECT_OPEN 0u   /* five frames of sprLoadoutOpen */
#define SELECT_SPLAT 5u  /* sprCharSplat, fully spread */
#define SELECT_LOADOUT_SPLAT 6u /* sprLoadoutSplat, origin bottom right (109, 69) */
static C2D_SpriteSheet g_select_sheet;
static u64 g_loadout_open_ms;
static uint16_t g_loadout_golden = 39u; /* the golden weapon shown beside the mutant's own */
static void draw_brush(size_t frame, float x, float y, float sx, float sy, float depth);
static C2D_SpriteSheet g_sideart_sheet;
#define CHAR_SLOTS 12u /* one per mutant */
#define CHAR_SLOT_W 24.0f
#define CHAR_ROW_Y 219.0f
#define CHAR_BAR_Y 192.0f /* the black bar; the picked icon rises and must stay inside */
#define CHAR_ARROW_X 306.0f
#define CHAR_ARROW_Y 178.0f /* above the bar: view_height - 50 (scrCampfireMenuCreate) */
#define SKIN_X 125.0f   /* loadout panel: skins left, crowns right, weapons below */
#define SKIN_Y 96.0f
#define NONE_X 240.0f
#define NONE_Y 48.0f
#define CROWN_COL_X 180.0f
#define CROWN_ROW_Y 86.0f
#define WEAPON_X 180.0f
#define WEAPON_Y 202.0f
static void start_run(uint8_t race_id);
static NtProfile g_profile;
static bool g_stats_open;
static unsigned g_stats_pick; /* 0 total, 1..12 a mutant */
static void render_stats_top(void);
static bool g_achievements_open;
static void render_achievements_top(void);
static void render_achievements_bottom(void);
static void stats_end(bool won, bool died);
static void rank_record_run(bool won, bool died);
static void rank_mark_started(void);
static void rank_restore_loadout(void);
static void rank_ensure_loaded(void);
static void rank_step(void);
static bool rank_screen_active(void);
static bool rank_weekly_locked(void);
static uint16_t rank_weekly_weapon(void);
static bool rank_event_camp(void); /* daily or weekly character select */
static void draw_rank_weekly_top(void);
static void render_rank_top(void);
static void render_rank_bottom(void);
static void stats_begin(uint8_t race_id, bool hard);
#define GOLDEN_FROG_PISTOL 127u /* starting with it plays the Frog */
static void unlock_level_start(bool looped);
static void save_profile(void);
static bool g_profile_dirty;
static struct { bool active, hard; uint8_t race, special; uint16_t loops; } g_run; /* counted run */
static bool g_mode_menu;           /* NORMAL / HARD / DAILY / WEEKLY after PLAY */
static bool g_rank_run;            /* a daily or weekly run is in progress */
static NtRankKind g_rank_kind;
static uint16_t g_rank_weekly_weapon; /* the weekly starting weapon */
static unsigned g_mode_row;
static bool g_hard_pick;           /* the run starts in Hard Mode */
/* Hito 12: local co-op over the 3DS's own wireless (UDS). Menu CO-OP -> LOCAL -> CREATE/JOIN -> campfire -> lobby. */
enum { COOP_OFF = 0, COOP_MODE, COOP_ROLE, COOP_CONFIG, COOP_ROOMS, COOP_LOBBY, COOP_PICKED };
static unsigned g_coop_menu, g_coop_row;
static bool g_coop_pending;     /* a room is being set up: the campfire pick leads to the waiting screen, not to a run */
static uint8_t g_coop_ultra = 1u;  /* 1 = shared co-op ultras (the host picks), 0 = each player picks their own */
static uint8_t g_coop_sel_serial, g_coop_sel_has, g_coop_sel_idx; /* the level-up choice sent by the other console */
/* The other player's crosshair as their console draws it: world position, shape, and when it was last heard. */
static uint8_t g_coop_aim_shown, g_coop_aim_shape;
static int16_t g_coop_aim_x, g_coop_aim_y;
static u64 g_coop_aim_ms;
static bool g_coop_locked;          /* this player pressed A: the mutant is fixed until the other one fixes theirs */
static bool g_coop_partner_locked, g_coop_scan_due;
static uint8_t g_coop_partner_race, g_coop_partner_skin; /* what the other player is looking at (or fixed) */
static uint8_t g_coop_partner_color; /* the other player's NT_SETTING_COOP_COLOR */
static NtTutorial g_tutorial;
static void draw_tutorial(void);
static void tutorial_room(void);
static void tutorial_targets(void);
static bool g_portrait_mirror;      /* draw the next corner portrait mirrored, against the right edge */
static int g_portrait_skin_override = -1;
static uint8_t g_coop_locked_race; /* the mutant the other player already holds: this one cannot take it */
static NtUdsRoom g_coop_rooms[NT_UDS_MAX_ROOMS];
static bool g_coop_online;      /* CO-OP -> ONLINE: the same co-op over the internet relay (hito 14) */
static size_t g_coop_room_count;
static bool g_coop_link;        /* a co-op run is on the wire */
static uint8_t g_coop_role;     /* NT_COOP_ROLE_HOST or NT_COOP_ROLE_GUEST */
static NtCoop g_coop;
static NtCoopHello g_coop_hello;
static uint8_t g_coop_my_race, g_coop_my_skin;
static unsigned g_coop_lobby_ticks;
static const char *g_coop_note;
static bool g_coop_bye;              /* the other player left the run on purpose */
static u64 g_coop_heard_ms;          /* last packet from the other console */
static unsigned g_coop_keepalive;
/* Co-op resync (INC-129): the host's snapshot, resent until the guest answers in the new epoch. */
#define COOP_MAX_RESYNCS 5u
static uint8_t g_coop_sync_packet[3u + NT_GAME_SYNC_USED];
static bool g_coop_sync_waiting;
static size_t g_coop_sync_size;
static bool g_coop_retry_asked;   /* the guest chose RETRY on the death screen */
static unsigned g_coop_resyncs, g_coop_sync_frames;
static u64 g_coop_resync_ms;
static unsigned g_coop_cursor_sent, g_coop_cursor_frames; /* the chooser's cursor, shown on the other console */
static const char *g_coop_alert;     /* why a co-op run ended, shown shown over the title until A */
static u64 g_unlock_banner_ms;
static bool g_title_open;      /* PULSA pressed: the menu options are showing */
/* Hito 12 stage B, test point 1: SELECT on the title menu runs the scripted run twice on this console and
   compares the hash with the one from the PC. Debug aid only; it never starts a run. */
static unsigned g_selftest_ticks;
static uint32_t g_selftest_a, g_selftest_b;

static void replay_selftest_start(void)
{
    FILE *fp;
    g_selftest_a = nt_replay_selftest_run(&g_game);
    g_selftest_b = nt_replay_selftest_run(&g_game);
    nt_game_init(&g_game, 1u); /* leave no half-run behind (godmode, test level): PLAY initialises it again */
    g_selftest_ticks = 900u;
    fp = fopen(NT3DS_LOG, "a");
    if (fp) {
        fprintf(fp, "replay-selftest run1=%08lX run2=%08lX host=%08lX %s\n", (unsigned long)g_selftest_a,
            (unsigned long)g_selftest_b, (unsigned long)NT_REPLAY_SELFTEST_HOST_HASH,
            g_selftest_a == g_selftest_b && g_selftest_a == NT_REPLAY_SELFTEST_HOST_HASH ? "OK" : "DIFFERENT");
        fflush(fp);
        fclose(fp);
    }
}
static bool g_pause_settings;  /* pause: sliders instead of the four corners */
static unsigned g_pause_corner; /* 0 menu, 1 settings, 2 retry, 3 resume */
static unsigned g_glow_count;
static struct { float x, y, radius; u32 rgb; } g_glows[64];
static void render_title_bottom(void);
static void update_title(void);
static bool title_menu_active(void);
static C2D_SpriteSheet g_title_sheet; /* opening screens and main menu only */
static NtSpiral g_title_spiral;
static bool g_title_credits = true;   /* opening screens before the language pick */
static bool g_title_made = true;      /* first of them: tools and port author */
static bool g_title_settings, g_quit_app;
static bool g_title_logo_shown; /* coming back to the menu skips the logo animation */
static uint32_t g_title_ticks;
static u64 g_title_ms;
static NtBossIntro g_intro;
static C2D_SpriteSheet g_intro_sheet; /* only while a boss is presented */
static uint32_t g_intro_seen[NT_GAME_BOSS_CAPACITY];
static NtWeather g_weather;
static u64 g_weather_ms;
static bool g_pause_controls; /* top screen shows the controls list */
static unsigned g_debug_enemy_cursor;
static NtLanguage g_language = NT_LANGUAGE_EN;
static bool g_transition_pending, g_transition_load_atlas;
static unsigned g_transition_stage;
static int g_transition_from, g_transition_to;
static u64 g_logic_accum_ticks;
static const u64 LOGIC_TICK_TICKS = SYSCLOCK_ARM11 / 30;

typedef struct DrawContext { float camera_x, camera_y; } DrawContext;
static void draw_shadows(const DrawContext *context, bool walls);

static void draw_portal_sparks(const DrawContext *context)
{
    static const char *const names[5] = {
        "PortalL1", "PortalL2", "PortalL3", "PortalL4", "PortalL5"
    };
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        const NtPortalSpark *s = &g_game.portal_sparks[i];
        const NtPortalAtlasEntry *entry;
        C2D_Sprite spark;
        unsigned frame;
        if (!s->active || s->variant == NT_PORTAL_SPARK_BEAM) continue;
        entry = nt_portal_atlas_find(s->variant == NT_PORTAL_SPARK_CHARGE ? "IDPDSpawn" :
            names[s->variant % 5u]);
        frame = s->variant == NT_PORTAL_SPARK_CHARGE ? (unsigned)s->frame_speed :
            (unsigned)s->frame;
        if (!entry || !entry->idle_count) continue;
        if (frame >= entry->idle_count) frame = entry->idle_count - 1u;
        C2D_SpriteFromSheet(&spark, g_portal_sheet, entry->idle_frame + frame);
        if (!spark.image.subtex) continue;
        C2D_SpriteSetCenter(&spark, 0.5f, 0.5f);
        C2D_SpriteSetPos(&spark, s->x * NT_WORLD_SCALE - context->camera_x,
            s->y * NT_WORLD_SCALE - context->camera_y);
        C2D_SpriteSetScale(&spark, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_DrawSprite(&spark);
    }
}

static void unload_area_atlas(void);
static void load_area_atlas(void);
static void build_camp_tiles(uint32_t seed);
static void apply_loadout(void);
static unsigned text_column(void);

static void enter_char_select(void)
{
    if (!g_charselect_sheet)
        g_charselect_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.charselect_romfs_path);
    if (!g_camp_sheet)
        g_camp_sheet = C2D_SpriteSheetLoad(nt_camp_atlas_romfs_path);
    g_camp_picked = g_camp_previous = (size_t)-1;
    if (!g_camp_area_sheet) {
        const NtAreaAtlas *area = nt_area_atlas_find(0);
        if (area && area->romfs_path) g_camp_area_sheet = C2D_SpriteSheetLoad(area->romfs_path);
        if (g_camp_area_sheet && C2D_SpriteSheetCount(g_camp_area_sheet)) {
            const C2D_Image image = C2D_SpriteSheetGetImage(g_camp_area_sheet, 0);
            if (image.tex) C3D_TexSetFilter(image.tex, GPU_NEAREST, GPU_NEAREST);
        }
    }
    nt_camp_generate(&g_camp, (uint32_t)svcGetSystemTick());
    build_camp_tiles((uint32_t)svcGetSystemTick());
    g_loadout_open = false;
    if (g_loadout_weapon) g_loadout_golden = g_loadout_weapon;
    apply_loadout();
    nt_camp_focus(&g_camp, (unsigned)g_selected_char_index);
    g_camp_step_ms = osGetTime();
}

static void leave_char_select(void)
{
    if (g_charselect_sheet) {
        C2D_SpriteSheetFree(g_charselect_sheet);
        g_charselect_sheet = NULL;
    }
    if (g_camp_sheet) {
        C2D_SpriteSheetFree(g_camp_sheet);
        g_camp_sheet = NULL;
    }
    if (g_camp_area_sheet) {
        C2D_SpriteSheetFree(g_camp_area_sheet);
        g_camp_area_sheet = NULL;
    }
}

static void draw_camp_frame(C2D_SpriteSheet sheet, unsigned frame, float x, float y,
    float depth, float center_x, float center_y, float scale_x)
{
    C2D_Sprite sprite;
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&sprite, sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, center_x, center_y);
    C2D_SpriteSetPos(&sprite, x, y);
    C2D_SpriteSetScale(&sprite, scale_x, 1.0f);
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

static bool camp_floor(void *context, float x, float y)
{
    (void)context;
    return nt_camp_is_floor(&g_camp, x, y);
}

static void build_camp_tiles(uint32_t seed)
{
    static uint8_t tiles[NT_CAMP_SIZE * NT_CAMP_SIZE];
    unsigned i;
    for (i = 0u; i < NT_CAMP_SIZE * NT_CAMP_SIZE; ++i)
        tiles[i] = g_camp.floor[i] ? NT_TILE_FLOOR : 0u;
    g_camp_tiles_ready = nt_world_tiles_build(&g_camp_tiles, tiles, NT_CAMP_SIZE, NT_CAMP_SIZE,
        0, 1u, seed, g_camp_floor_meta, sizeof(g_camp_floor_meta),
        g_camp_sub_kind, sizeof(g_camp_sub_kind), g_camp_sub_meta, sizeof(g_camp_sub_meta));
}

/* The layers of render_top (floor, wall faces, outlines, outer ring, wall tops). */
static void draw_camp_ground(const NtAreaAtlas *area, float left, float top, float view_w)
{
    int x, y, sx, sy, layer;
    int sx0 = (int)floorf(left / 16.0f) - 1, sy0 = (int)floorf(top / 16.0f) - 1;
    int sx1 = (int)floorf((left + view_w) / 16.0f) + 2, sy1 = (int)floorf((top + 240.0f) / 16.0f) + 2;
    if (!g_camp_tiles_ready || !g_camp_area_sheet) return;
    if (sx0 < 0) sx0 = 0;
    if (sy0 < 0) sy0 = 0;
    if (sx1 >= (int)g_camp_tiles.sub_width) sx1 = (int)g_camp_tiles.sub_width - 1;
    if (sy1 >= (int)g_camp_tiles.sub_height) sy1 = (int)g_camp_tiles.sub_height - 1;
    g_sheet_override = g_camp_area_sheet;
    for (y = sy0 / 2; y <= sy1 / 2; ++y) {
        for (x = sx0 / 2; x <= sx1 / 2; ++x) {
            const uint8_t meta = g_camp_tiles.floor_meta[y * NT_CAMP_SIZE + x];
            const bool styleb = (meta & NT_FLOOR_META_STYLEB_BIT) != 0u && area->floor_b_count;
            if (!g_camp.floor[y * NT_CAMP_SIZE + x]) continue;
            if (styleb)
                draw_sheet_frame_native(area->floor_b_frame +
                    (unsigned)(meta & NT_FLOOR_META_FRAME_MASK) % area->floor_b_count,
                    floorf((float)(x * 32 - area->floor_b_origin_x) - left),
                    floorf((float)(y * 32 - area->floor_b_origin_y) - top));
            else
                draw_sheet_frame_at(area->floor_frame + (area->floor_count ?
                    (unsigned)(meta & NT_FLOOR_META_FRAME_MASK) % area->floor_count : 0u),
                    floorf((float)(x * 32) - left), floorf((float)(y * 32) - top),
                    32.0f, 32.0f, C2D_Color32(104, 80, 52, 255));
        }
    }
    for (x = 0; x < (int)g_camp.bones_count && area->detail_count; ++x) {
        const NtCampProp *bone = &g_camp.bones[x];
        const float flip = bone->variant ? -1.0f : 1.0f;
        draw_camp_frame(g_camp_area_sheet, area->detail_frame,
            bone->x - left - flip * (float)area->detail_origin_x,
            bone->y - top - (float)area->detail_origin_y, 0.0f, 0.0f, 0.0f, flip);
    }
    for (layer = 0; layer < 4; ++layer) { /* faces, outlines, outer ring, tops */
        for (sy = sy0; sy <= sy1; ++sy) {
            for (sx = sx0; sx <= sx1; ++sx) {
                const size_t sidx = (size_t)sy * g_camp_tiles.sub_width + (size_t)sx;
                const uint8_t kind = g_camp_tiles.sub_kind[sidx];
                const uint8_t meta = g_camp_tiles.sub_meta[sidx];
                const float dx = floorf((float)(sx * 16) - left), dy = floorf((float)(sy * 16) - top);
                if (kind != (layer == 2 ? NT_SUB_TOP_SMALL : NT_SUB_WALL)) continue;
                if (layer == 0 && (meta & NT_SUB_META_BOT_VIS_BIT) && area->wall_count) {
                    draw_sheet_frame_at(area->wall_frame +
                        (unsigned)(meta & NT_SUB_META_FRAME_MASK) % area->wall_count,
                        dx, dy, 16.0f, 16.0f, C2D_Color32(43, 49, 59, 255));
                } else if (layer == 1 && area->wall_out_count) {
                    const NtWallOutlineRect rc = nt_world_wall_lrwh(&g_camp_tiles, sx, sy);
                    draw_wall_outline_cropped(area->wall_out_frame +
                        ((unsigned)(meta & NT_SUB_META_OUT_MASK) >> NT_SUB_META_OUT_SHIFT) %
                        area->wall_out_count, rc, dx - 4.0f + (float)rc.l, dy - 12.0f + (float)rc.r);
                } else if (layer == 2 && area->wall_trans_count) {
                    draw_sheet_frame_at(area->wall_trans_frame +
                        (unsigned)(meta & NT_SUB_META_FRAME_MASK) % area->wall_trans_count,
                        dx, dy - 8.0f, 16.0f, 16.0f, 0);
                } else if (layer == 3 && area->wall_top_count) {
                    draw_sheet_frame_at(area->wall_top_frame +
                        nt_world_sub_top_frame_at(sx, sy, area->wall_top_count),
                        dx, dy - 8.0f, 16.0f, 16.0f, 0);
                }
            }
        }
    }
    g_sheet_override = NULL;
}

typedef struct CampActor {
    C2D_SpriteSheet sheet;
    unsigned frame;
    float x, y, center_x, center_y;
} CampActor;

static void add_actor(CampActor *actors, unsigned *count, C2D_SpriteSheet sheet, unsigned frame,
    float x, float y, float center_x, float center_y)
{
    unsigned i = (*count)++;
    while (i && actors[i - 1u].y > y) { /* back to front */
        actors[i] = actors[i - 1u];
        --i;
    }
    actors[i].sheet = sheet;
    actors[i].frame = frame;
    actors[i].x = x;
    actors[i].y = y;
    actors[i].center_x = center_x;
    actors[i].center_y = center_y;
}

/* The campfire area. The picked mutant stands up and the previous one sits back down
   (MenuSelect / MenuSelected / MenuDeselect / Menu, 12 frames per second). */
/* scrCampfireMenuCreate spawns a mutant only if it can be played; the weekly camp has all of them. */
static bool camp_has_race(unsigned race) { return race_open(race) || rank_weekly_locked(); }

static void draw_campfire_view(bool bottom)
{
    static const char *const cacti[3] = {"NightCactus", "NightCactus2", "NightCactus3"};
    CampActor actors[NT_CAMP_CHARS + NT_CAMP_CACTI + 2u];
    const NtAreaAtlas *area = nt_area_atlas_find(0);
    const NtPortalAtlasEntry *fire = nt_camp_atlas_find("Campfire");
    const size_t picked = camp_shown_index();
    const unsigned picked_slot = (unsigned)(nt_playable_characters[picked].race_id - 1u);
    const u64 now = osGetTime();
    const unsigned total = (unsigned)(now * 12u / 1000u);
    static unsigned partner, partner_previous;
    static u64 partner_ms;
    unsigned theirs;
    unsigned count = 0u, since, i;
    float left, top;
    size_t n;
    if (picked != g_camp_picked) {
        g_camp_previous = g_camp_picked;
        g_camp_picked = picked;
        g_camp_pick_ms = now;
    }
    since = (unsigned)((now - g_camp_pick_ms) * 12u / 1000u);
    {
        const unsigned theirs_now = g_coop_pending ? g_coop_partner_race : 0u;
        if (theirs_now != partner) {
            partner_previous = partner;
            partner = theirs_now;
            partner_ms = now;
        }
    }
    theirs = (unsigned)((now - partner_ms) * 12u / 1000u);
    if (!bottom) {
        if (now - g_camp_step_ms > 200u) g_camp_step_ms = now - 200u;
        while (now - g_camp_step_ms >= 33u) {
            nt_camp_step(&g_camp, picked_slot);
            g_camp_step_ms += 33u;
        }
        g_camp_left = floorf(g_camp.cam_x - 200.0f + 0.5f);
        g_camp_top = floorf(g_camp.cam_y - 120.0f + 0.5f);
    }
    /* The bottom screen (320 wide, centred) shows the ground right below the top one. */
    left = g_camp_left + (bottom ? 40.0f : 0.0f);
    top = g_camp_top + (bottom ? 240.0f : 0.0f);
    if (area) draw_camp_ground(area, left, top, bottom ? 320.0f : 400.0f);
    if (!bottom) {
        update_weather(&g_weather, 0, &g_weather_ms, left, top, camp_floor, true);
        draw_weather(false, left, top, 0.07f);
    }
    for (i = 0u; area && i < g_camp.cactus_count; ++i) {
        const NtPropAtlasSprite *prop = nt_area_prop_sprite_find(0, cacti[g_camp.cactus[i].variant % 3u]);
        if (!prop || !prop->idle_count) continue;
        add_actor(actors, &count, g_camp_area_sheet, prop->idle_frame,
            g_camp.cactus[i].x - left - (float)prop->idle_origin_x,
            g_camp.cactus[i].y - top - (float)prop->idle_origin_y, 0.0f, 0.0f);
    }
    if (fire && fire->idle_count)
        add_actor(actors, &count, g_camp_sheet, fire->idle_frame + total % fire->idle_count,
            g_camp.fire_x - left, g_camp.fire_y - top, 0.5f, 0.5f);
    { /* scrCampfireMenuCreate: LogMenu under Fish, added first so Fish is drawn over it */
        const NtPortalAtlasEntry *log = nt_camp_atlas_find("Log");
        if (log && log->idle_count)
            add_actor(actors, &count, g_camp_sheet, log->idle_frame,
                g_camp.fire_x - left, g_camp.fire_y - 32.0f - top, 0.5f, 0.5f);
    }
    for (n = 0u; n < nt_playable_character_count; ++n) {
        const unsigned race = nt_playable_characters[n].race_id;
        const NtPortalAtlasEntry *stand, *sit;
        char name[12];
        unsigned frame;
        if (race < 1u || race > NT_CAMP_CHARS) continue;
        if (!camp_has_race(race)) continue; /* scrCampfireMenuCreateCharacter: a locked mutant never spawns */
        snprintf(name, sizeof(name), "Stand%u", race);
        stand = nt_camp_atlas_find(name);
        snprintf(name, sizeof(name), "Sit%u", race);
        sit = nt_camp_atlas_find(name);
        if (!stand || !sit || !stand->spawn_count || !stand->idle_count || !sit->idle_count) continue;
        if (n != picked && race == partner) { /* co-op: the other player's mutant stands up too */
            frame = theirs < stand->spawn_count ? stand->spawn_frame + theirs :
                stand->idle_frame + (theirs - stand->spawn_count) % stand->idle_count;
        } else if (n != picked && race == partner_previous && theirs < stand->disappear_count) {
            frame = stand->disappear_frame + theirs;
        } else if (n == picked) {
            frame = since < stand->spawn_count ? stand->spawn_frame + since :
                stand->idle_frame + (since - stand->spawn_count) % stand->idle_count;
        } else if (n == g_camp_previous && since < stand->disappear_count) {
            frame = stand->disappear_frame + since;
        } else {
            frame = sit->idle_frame + total % sit->idle_count;
        }
        add_actor(actors, &count, g_camp_sheet, frame,
            g_camp.x[race - 1u] - left, g_camp.y[race - 1u] - top, 0.5f, 0.5f);
    }
    {
        const NtPortalAtlasEntry *tv = nt_camp_atlas_find("TV");
        if (tv && tv->idle_count && camp_has_race(NT_CAMP_CHICKEN + 1u)) /* only Chicken's camp gets the TV */
            add_actor(actors, &count, g_camp_sheet, tv->idle_frame,
                g_camp.tv_x - left, g_camp.tv_y - top, 0.5f, 0.5f);
    }
    if (area && g_camp_tiles_ready && g_camp_area_sheet) { /* scrShadows: the walls' own shape */
        g_sheet_override = g_camp_area_sheet;
        draw_wall_shadows(&g_camp_tiles, area, 1.0f, left, top, bottom ? 320.0f : 400.0f, 0);
        g_sheet_override = NULL;
    }
    if (extra_sheet()) { /* scrShadows: CampChar and props throw a shd24 */
        C2D_Sprite sh;
        C2D_ImageTint tint;
        unsigned s;
        C2D_PlainImageTint(&tint, area_shadow_color(0), 1.0f);
        for (s = 0u; s < g_camp.cactus_count + NT_CAMP_CHARS; ++s) {
            const bool is_char = s >= g_camp.cactus_count;
            if (is_char && !camp_has_race(s - g_camp.cactus_count + 1u)) continue; /* no mutant, no shadow */
            const float sx = is_char ? g_camp.x[s - g_camp.cactus_count] : g_camp.cactus[s].x;
            const float sy = is_char ? g_camp.y[s - g_camp.cactus_count] : g_camp.cactus[s].y;
            C2D_SpriteFromSheet(&sh, extra_sheet(), NT_EXTRA_SHD24_FRAME);
            if (!sh.image.subtex) break;
            C2D_SpriteSetCenter(&sh, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sh, floorf(sx - left), floorf(sy - top));
            C2D_SpriteSetDepth(&sh, 0.12f);
            C2D_DrawSpriteTinted(&sh, &tint);
        }
    }
    for (i = 0u; i < count; ++i)
        draw_camp_frame(actors[i].sheet, actors[i].frame, actors[i].x, actors[i].y, 0.15f,
            actors[i].center_x, actors[i].center_y, 1.0f);
    { /* TV/Draw_0: the screen, plus the pause symbol while Chicken is picked */
        const NtPortalAtlasEntry *screen = nt_camp_atlas_find("TVScreen");
        const NtPortalAtlasEntry *paused = nt_camp_atlas_find("TVPause");
        const float x = g_camp.tv_x - left - 5.0f, y = g_camp.tv_y - top - 5.0f;
        if (screen && screen->idle_count && camp_has_race(NT_CAMP_CHICKEN + 1u))
            draw_camp_frame(g_camp_sheet, screen->idle_frame + total % screen->idle_count,
                x, y, 0.16f, 0.0f, 0.0f, 1.0f);
        if (paused && paused->idle_count && picked_slot == NT_CAMP_CHICKEN && camp_has_race(NT_CAMP_CHICKEN + 1u))
            draw_camp_frame(g_camp_sheet, paused->idle_frame + total % paused->idle_count,
                x, y, 0.17f, 0.0f, 0.0f, 1.0f);
    }
}

/* The rest of this unit, by domain. */
#include "app/char_select.inc"
#include "app/gallery.inc"
#include "app/draw_entity.inc"
#include "app/render_world.inc"
#include "app/menus_save.inc"
#include "app/coop_lobby.inc"
#include "app/screens.inc"
#include "app/tutorial.inc"
#include "app/hud.inc"
#include "app/frame.inc"
