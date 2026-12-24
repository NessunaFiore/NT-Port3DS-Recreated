/* The application as an object: NtApp holds what lives across the frame and each phase of a frame is a
   method, called in order by main().
   Part of main.c: it is included from there and is not compiled on its own. */

typedef struct NtApp {
    bool running;
    bool pending_fire;
    bool pending_weapon;
    bool pending_pickup;
    bool pending_ability;
    bool select_was_held;
    bool select_combo_used;
    bool quit_to_menu;
    unsigned fps;
    unsigned fps_frames;
    unsigned vsync_index;
    unsigned fps_min_5s;
    unsigned fps_max_5s;
    unsigned fps_sum_5s;
    unsigned fps_windows_5s;
    unsigned log_cpu_sum;
    unsigned log_cpu_max;
    unsigned log_gpu_sum;
    unsigned log_gpu_max;
    unsigned log_samples;
    unsigned peak_cpu_us;
    unsigned peak_gpu_us;
    char peak_cpu_cause[24];
    char peak_gpu_cause[24];
    u64 fps_window;
    u64 previous_tick;
    u64 log_window;
    u64 audio_previous_tick;
    FILE *log_file;
    Result romfs_result;
    u64 loop_tick, cpu_start_tick;
    u32 down;
    u32 held;
    circlePosition circle;
    circlePosition cstick;
    touchPosition touch;
    NtRawInput raw_input;
    NtInputIntent intent;
    NtGameInput game_input;
    unsigned frame_cpu_us;
    const char *frame_cause;
    bool in_normal_run;
} NtApp;

static void app_begin_frame(NtApp *app)
{
    rank_step();
    sync_profile();
    if (g_game.proto_chest_active) { /* the prop draws sprProtoChestOpen when "dead" */
        NtWorldProp *chest = find_world_prop("ProtoChest", NULL);
        if (chest) chest->dead = g_game.proto_chest_open != 0u;
    }
    update_title();
    app->loop_tick = svcGetSystemTick();
    app->frame_cpu_us = 0;
    app->frame_cause = "normal";
    app->in_normal_run = g_language_confirmed && g_start_mode_confirmed &&
        !g_debug_map_mode && !g_gallery_mode && !g_char_select_mode && !g_debug_run_mode;
    nt3ds_input_poll(&app->down, &app->held, &app->circle, &app->cstick, &app->touch);
    app->quit_to_menu = false;
    if (g_paused || g_title_settings || g_stats_open) { /* menus: the Circle Pad moves like the D-Pad */
        if (app->down & KEY_CPAD_UP) app->down |= KEY_DUP;
        if (app->down & KEY_CPAD_DOWN) app->down |= KEY_DDOWN;
        if (app->down & KEY_CPAD_LEFT) app->down |= KEY_DLEFT;
        if (app->down & KEY_CPAD_RIGHT) app->down |= KEY_DRIGHT;
    }
    if (g_coop_link && !g_start_mode_confirmed) coop_end(); /* left the run: close the link */
    if (g_coop_alert && !g_coop_link) { /* the disconnect screen takes every input until A */
        if (app->down & (KEY_A | KEY_TOUCH)) g_coop_alert = NULL;
        app->down = app->held = 0u;
    }
    if (g_was_suspended) { /* the lid was closed or HOME pressed */
        g_was_suspended = false;
        if (g_settings.percent[NT_SETTING_AUTOPAUSE] && g_start_mode_confirmed &&
            !g_game.game_over && !g_gallery_mode && !g_char_select_mode && !g_debug_map_mode &&
            !(g_coop_link && g_coop.peer_paused))
            g_paused = true;
    }
}

static void app_win_and_pause_input(NtApp *app)
{
    if (g_game.win_state >= NT_WIN_CREDITS && g_start_mode_confirmed) {
        if (app->down & (KEY_A | KEY_TOUCH)) nt_game_win_advance(&g_game);
        app->down = app->held = 0u;
        if (g_game.win_state == NT_WIN_EPILOGUE_LOAD && !g_epilogue_loading && !g_transition_pending) {
            size_t ai; /* Logo/Mouse_53: room_restart into the last HQ room */
            for (ai = 0u; ai < g_area_id_count; ++ai)
                if (g_area_ids[ai] == 106) {
                    const int from = current_area_id();
                    const NtAreaParams *ap;
                    g_area_index = (int)ai;
                    g_subarea = 1;
                    ap = current_area_params();
                    g_subarea = ap ? ap->max_subarea : 3;
                    g_loading_frames = LOADING_FRAMES;
                    g_transition_pending = true; g_transition_load_atlas = true;
                    g_transition_stage = 0; g_transition_from = from; g_transition_to = 106;
                    g_epilogue_loading = true;
                }
            if (!g_epilogue_loading) g_game.win_state = NT_WIN_DONE;
        } else if (g_game.win_state == NT_WIN_EPILOGUE_LOAD && g_epilogue_loading &&
                   !g_transition_pending && !g_loading_frames) {
            const NtWorldProp *desk = find_world_prop("LastIntro", NULL);
            g_epilogue_loading = false;
            if (desk) nt_game_start_epilogue(&g_game, desk->x, desk->y);
            else g_game.win_state = NT_WIN_DONE;
        }
        if (g_game.win_state == NT_WIN_DONE) {
            g_game.win_state = NT_WIN_NONE;
            app->down = KEY_START;
            app->quit_to_menu = true;
            g_paused = false;
        }
    }
    /* TopCont/Step_2: while the UnlockScreen is up the death screen's RETRY and MENU do nothing, and
       the press that dismisses it must not reach them. */
    if (death_screen() && !unlock_screen_active()) {
        int pick = -1;
        g_paused = false;
        if (g_death_ticks < 30u) {
            ++g_death_ticks;
        } else {
            const bool daily_over = g_rank_run && g_rank_kind == NT_RANK_DAILY; /* one attempt: MENU only */
            if (daily_over) g_death_cursor = 1u;
            else if (app->down & (KEY_DUP | KEY_DDOWN)) { g_death_cursor ^= 1u; ui_sound(NT_SND_sndHover); }
            if ((app->down & KEY_TOUCH) && app->touch.px >= 60u && app->touch.px < 260u) {
                if (app->touch.py >= 55u && app->touch.py < 105u) pick = 0;
                else if (app->touch.py >= 135u && app->touch.py < 185u) pick = 1;
            } else if (app->down & KEY_A) pick = (int)g_death_cursor;
            else if (app->down & KEY_START) pick = 1;
            if (pick == 0 && daily_over) pick = -1;
        }
        app->down = app->held = 0u;
        if (pick >= 0) {
            ui_sound(NT_SND_sndClick);
            g_death_ticks = 0u;
            g_death_cursor = 0u;
            if (pick == 0 && !g_coop_link) start_run(g_game.player_race_id);
            else if (pick == 0 && g_coop_role == NT_COOP_ROLE_HOST) coop_host_new_run();
            else if (pick == 0) { /* the guest asks; the host starts the run for both */
                const uint8_t ask[3] = {'N', 'T', g_coop.epoch};
                (void)nt_link_send(ask, sizeof(ask));
            }
            else { app->down = KEY_START; app->quit_to_menu = true; }
        }
    } else if (!death_screen()) {
        g_death_ticks = 0u;
    }
    if (g_paused && g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
        if (!g_pause_settings) { /* four corners: menu, settings, retry, resume */
            int pick = -1;
            if (app->down & (KEY_DLEFT | KEY_DRIGHT)) g_pause_corner ^= 1u;
            if (app->down & (KEY_DUP | KEY_DDOWN)) g_pause_corner ^= 2u;
            if (app->down & (KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT)) ui_sound(NT_SND_sndHover);
            if (app->down & KEY_TOUCH) pick = (app->touch.px >= 160u ? 1 : 0) + (app->touch.py >= 120u ? 2 : 0);
            else if (app->down & KEY_A) pick = (int)g_pause_corner;
            else if (app->down & KEY_B) pick = 3;
            app->down &= ~(u32)(KEY_A | KEY_B | KEY_TOUCH | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT);
            if (pick >= 0) {
                g_pause_corner = (unsigned)pick;
                nt_sfx_push(&g_game.sfx, NT_SND_sndClick, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
            if (pick == 0) { app->down |= KEY_START; app->quit_to_menu = true; }
            else if (pick == 1) { g_pause_settings = true; g_menu_page = MENU_MAIN; g_menu_row = 0u; }
            else if (pick == 2) {
                if (!(g_rank_run && g_rank_kind == NT_RANK_DAILY) && !g_coop_link) { g_paused = false; start_run(g_game.player_race_id); }
            }
            else if (pick == 3) g_paused = false;
        } else {
            const bool binding = g_bind_id >= 0;
            if (menu_input(app->down, app->held)) g_pause_settings = false;
            app->down &= ~(u32)(KEY_A | KEY_B | KEY_TOUCH | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT);
            if (binding) app->down = 0u; /* the captured press must not act in the game */
        }
    }
    if (!g_title_settings && !(g_paused && g_pause_settings)) g_bind_id = -1;
    memset(&app->raw_input, 0, sizeof(app->raw_input));
    app->raw_input.circle_x = (float)app->circle.dx / 156.0f;
    app->raw_input.circle_y = -(float)app->circle.dy / 156.0f;
    app->raw_input.cstick_x = (float)app->cstick.dx / 156.0f;
    app->raw_input.cstick_y = -(float)app->cstick.dy / 156.0f;
    {
        const float csmag2 = app->raw_input.cstick_x * app->raw_input.cstick_x +
            app->raw_input.cstick_y * app->raw_input.cstick_y;
        if (csmag2 >= 0.18f * 0.18f) {
            float mag = sqrtf(csmag2);
            if (mag > 1.0f) mag = 1.0f;
            g_cstick_crosshair_active = true;
            g_cstick_aim_dist = mag * 48.0f;
        } else {
            g_cstick_crosshair_active = false;
        }
    }
    app->raw_input.up = (app->held & KEY_UP) != 0; app->raw_input.down = (app->held & KEY_DOWN) != 0;
    app->raw_input.left = (app->held & KEY_LEFT) != 0; app->raw_input.right = (app->held & KEY_RIGHT) != 0;
    /* Touch-to-pickup weapon card: ONLY triggers on a fresh tap (down & KEY_TOUCH),
       NEVER while already holding/dragging the touchscreen to aim! Works in Normal, Debug Run & Weapon Room. */
    {
        const bool fresh_tap = (app->down & KEY_TOUCH) != 0;
        const bool in_card = fresh_tap && g_settings.percent[NT_SETTING_TOUCH_CARD] && /* off: the card only aims */
            g_start_mode_confirmed && !g_gallery_mode &&
            !g_char_select_mode && !g_paused && !g_debug_map_mode && !g_game.game_over &&
            !g_game.mutation_screen_active && !g_game.crown_screen_active &&
            (float)app->touch.px >= NT_WEP_CARD_X && (float)app->touch.px <= NT_WEP_CARD_X + NT_WEP_CARD_W &&
            (float)app->touch.py >= NT_WEP_CARD_Y && (float)app->touch.py <= NT_WEP_CARD_Y + NT_WEP_CARD_H;
        static bool card_touch; /* this finger tapped the card: it does not aim until lifted */
        /* Swapping needs a short, still tap: a stylus put down to aim no longer changes weapon. */
        static unsigned swap_ticks; /* frames the finger has been down on the card, 0 = not a candidate */
        static int swap_x, swap_y;
        bool swap_now = false;
        if (swap_ticks) {
            if (!(app->held & KEY_TOUCH)) { swap_now = swap_ticks <= 14u; swap_ticks = 0u; }
            else if (++swap_ticks > 14u || abs((int)app->touch.px - swap_x) > 8 ||
                     abs((int)app->touch.py - swap_y) > 8) swap_ticks = 0u;
        }
        if (!(app->held & KEY_TOUCH)) card_touch = false;
        /* co-op guest: what is at hand is judged from the guest's own player, as the card is drawn */
        const bool guest = in_card && g_coop_link && g_game.active_player_count > 1u &&
            g_coop_role == NT_COOP_ROLE_GUEST;
        bool can_take = false, can_swap = false;
        if (in_card) {
            if (guest) nt_game_draw_swap_partner(&g_game, true);
            can_take = nearby_crib_car() < NT_WORLD_PROP_CAPACITY || near_fixed_car() || near_ice_flower() || g_game.van_can_board ||
                nt_game_nearest_weapon_pickup(&g_game) != NULL;
            can_swap = nt_game_secondary_weapon(&g_game) != NULL;
            if (guest) nt_game_draw_swap_partner(&g_game, false);
        }
        if (can_take) {
            app->raw_input.pickup_pressed = true;
            app->pending_pickup = true;
            card_touch = true;
        } else if (can_swap) {
            swap_ticks = 1u;
            swap_x = app->touch.px;
            swap_y = app->touch.py;
        }
        if (swap_now) {
            app->raw_input.cycle_weapon = true;
            app->pending_weapon = true;
        }
        app->raw_input.touch_active = (app->held & KEY_TOUCH) != 0 && !card_touch;
    }
    app->raw_input.touch_x = (float)app->touch.px; app->raw_input.touch_y = (float)app->touch.py;
    g_stylus_aiming = app->raw_input.touch_active;
    if (app->raw_input.touch_active) { /* stylus aim shows the crosshair too, as far out as the stylus is from the centre */
        const float dx = app->raw_input.touch_x - 160.0f, dy = app->raw_input.touch_y - 120.0f;
        const float dist = sqrtf(dx * dx + dy * dy) / NT_WORLD_SCALE - 16.0f; /* the draw adds 16 */
        g_cstick_crosshair_active = true;
        g_cstick_aim_dist = dist < 0.0f ? 0.0f : dist;
    }
}

static void app_play_input(NtApp *app)
{
    if (app->in_normal_run) {
        static const u32 buttons[NT_BUTTON_COUNT] =
            {KEY_R, KEY_L, KEY_ZR, KEY_ZL, KEY_A, KEY_B, KEY_X, KEY_Y};
        u32 FIRE_KEYS = buttons[g_settings.percent[NT_SETTING_KEY_FIRE] % NT_BUTTON_COUNT];
        u32 ABILITY_KEYS = buttons[g_settings.percent[NT_SETTING_KEY_ACTIVE] % NT_BUTTON_COUNT];
        const u32 SWAP_KEY = buttons[g_settings.percent[NT_SETTING_KEY_SWAP] % NT_BUTTON_COUNT];
        const u32 PICKUP_KEY = buttons[g_settings.percent[NT_SETTING_KEY_PICKUP] % NT_BUTTON_COUNT];
        const u32 HORN_KEY = buttons[g_settings.percent[NT_SETTING_KEY_HORN] % NT_BUTTON_COUNT];
        /* ZR/ZL stay as second triggers while nothing else uses them. */
        if (!((FIRE_KEYS | ABILITY_KEYS | SWAP_KEY | PICKUP_KEY | HORN_KEY) & KEY_ZR)) FIRE_KEYS |= KEY_ZR;
        if (!((FIRE_KEYS | ABILITY_KEYS | SWAP_KEY | PICKUP_KEY | HORN_KEY) & KEY_ZL)) ABILITY_KEYS |= KEY_ZL;
        app->raw_input.fire_held = (app->held & FIRE_KEYS) != 0;
        if (app->down & FIRE_KEYS) { app->raw_input.fire_pressed = true; app->pending_fire = true; }
        app->raw_input.active_skill_held = (app->held & ABILITY_KEYS) != 0;
        if (app->down & ABILITY_KEYS) { app->raw_input.active_skill_pressed = true; app->pending_ability = true; }
        if (app->down & PICKUP_KEY) {
            app->raw_input.pickup_pressed = true; app->pending_pickup = true;
        }
        if (app->down & HORN_KEY)
            nt_game_yv_horn(&g_game); /* Player/Step_0.gml:755: only Y.V answers */
        if (app->down & SWAP_KEY) { app->raw_input.cycle_weapon = true; app->pending_weapon = true; }
        if (nt_input_select_pause_step((app->held & KEY_SELECT) != 0,
            (app->down & ~KEY_SELECT) != 0, &app->select_was_held, &app->select_combo_used)) {
            g_paused = !g_paused;
        }
        if ((app->down & KEY_START) && !app->quit_to_menu) g_paused = !g_paused;
        else if (app->down & KEY_START) {
            const bool ranked_end = g_rank_run && !g_debug_run_mode && g_game.game_over;
            app->raw_input.quit = true;
            g_tutorial.active = false; /* left halfway: the next new run teaches it again */
            g_paused = false;
            app->select_was_held = app->select_combo_used = false;
            g_start_mode_confirmed = false;
            g_debug_map_mode = false;
            g_debug_run_mode = false;
            g_gallery_mode = false;
            leave_sprite_gallery();
            g_start_mode_cursor = 0u;
            app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
            nt_game_clear_transients(&g_game);
            if (ranked_end) rank_begin(g_rank_kind, true); /* MENU leads to the standings */
        }
    } else {
        size_t binding;
        const u32 down_t = (app->down & KEY_ZR) ? (app->down | KEY_R) : app->down;
        const u32 ABILITY_KEYS = KEY_L | KEY_ZL;
        app->raw_input.fire_held = (app->held & KEY_A) != 0;
        if (g_debug_run_mode && !g_debug_map_mode && g_start_mode_confirmed && !(app->held & KEY_SELECT)) {
            app->raw_input.active_skill_held = (app->held & ABILITY_KEYS) != 0;
            if (app->down & ABILITY_KEYS) { app->raw_input.active_skill_pressed = true; app->pending_ability = true; }
        }
        if (g_debug_run_mode && !g_debug_map_mode && g_language_confirmed &&
            g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
            if (nt_input_select_pause_step((app->held & KEY_SELECT) != 0,
                (app->down & ~KEY_SELECT) != 0, &app->select_was_held, &app->select_combo_used)) {
                g_paused = !g_paused;
            }
        }
        for (binding = 0; binding < NT_CONTROL_TABLE_COUNT; ++binding) {
            if ((down_t & NT_CONTROL_TABLE[binding].key) != NT_CONTROL_TABLE[binding].key) continue;
            switch (NT_CONTROL_TABLE[binding].action) {
            case NT_CONTROL_FIRE: app->raw_input.fire_pressed = true; app->pending_fire = true; break;
            case NT_CONTROL_PICKUP:
                if (g_debug_map_mode && g_start_mode_confirmed) {
                    g_game.debug_map_active = 0u;
                    g_debug_map_mode = false;
                    g_paused = false;
                    g_start_mode_confirmed = false;
                    begin_level_reload();
                } else { app->raw_input.pickup_pressed = true; app->pending_pickup = true; }
                break;
            case NT_CONTROL_NEXT_AREA:
                if (g_debug_map_mode && g_start_mode_confirmed) {
                    if (g_debug_events_mode) step_debug_event(-1);
                    else if (g_debug_bosses_mode) step_debug_boss(-1);
                    else if (g_debug_weapons_mode) step_debug_weapon_class(-1);
                    else if (g_debug_props_mode) step_debug_props_area(-1);
                    else step_debug_enemy(-1);
                } else app->raw_input.next_area = true;
                break;
            case NT_CONTROL_NEXT_SUBAREA:
                if (g_debug_map_mode && g_start_mode_confirmed) {
                    if (g_debug_events_mode) step_debug_event(1);
                    else if (g_debug_bosses_mode) step_debug_boss(1);
                    else if (g_debug_weapons_mode) step_debug_weapon_class(1);
                    else if (g_debug_props_mode) step_debug_props_area(1);
                    else step_debug_enemy(1);
                } else app->raw_input.next_subarea = true;
                break;
            case NT_CONTROL_REGENERATE:
                if (g_debug_map_mode && g_start_mode_confirmed) {
                    if (g_debug_events_mode) {
                        if (g_game.debug_event_triggered) (void)begin_debug_event_room();
                        else (void)nt_game_debug_event_trigger(&g_game);
                    }
                    else if (g_debug_bosses_mode) (void)begin_debug_boss_room();
                    else if (g_debug_weapons_mode) {
                        if (app->held & KEY_SELECT) {
                            g_game.debug_show_explo_overlay = !g_game.debug_show_explo_overlay;
                        } else {
                            (void)begin_debug_weapon_room();
                        }
                    }
                    else if (g_debug_props_mode) (void)begin_debug_props_room();
                    else (void)begin_debug_enemy_cell();
                } else if (!g_debug_run_mode || current_area_id() == 107) {
                    nt_game_press_horn(&g_game); /* Y.V. airhorn */
                } else app->raw_input.regenerate = true;
                break;
            case NT_CONTROL_CYCLE: app->raw_input.cycle_weapon = true; app->pending_weapon = true; break;
            case NT_CONTROL_QUIT:
                if (!app->quit_to_menu && g_start_mode_confirmed && !g_debug_map_mode &&
                    !g_gallery_mode && !g_char_select_mode) {
                    if (g_coop_link && g_coop.peer_paused && !g_paused) break; /* the other player's pause */
                    g_paused = !g_paused;
                    break;
                }
                app->raw_input.quit = true;
                g_paused = false;
                if (g_char_select_mode) {
                    g_char_select_mode = false;
                    leave_char_select();
                    g_start_mode_cursor = g_debug_run_mode ? 1u : 0u;
                }
                if (g_start_mode_confirmed) {
                    const bool ranked_end = g_rank_run && !g_debug_run_mode && g_game.game_over;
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
                    app->pending_fire = app->pending_weapon = app->pending_pickup = false;
                    nt_game_clear_transients(&g_game);
                    if (ranked_end) rank_begin(g_rank_kind, true); /* MENU leads to the standings */
                }
                break;
            case NT_CONTROL_SELECT_MODE:
                if (g_language_confirmed && g_start_mode_confirmed && !g_gallery_mode &&
                    !g_char_select_mode && !(app->held & KEY_Y)) {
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
}

static void app_menu_input(NtApp *app)
{
    if (g_gallery_mode) {
        if (app->down & KEY_B) {
            g_gallery_mode = false;
            leave_sprite_gallery();
            g_start_mode_confirmed = false;
            g_start_mode_cursor = 2u;
        }
        if (app->down & KEY_R) {
            g_gallery_section = (g_gallery_section + 1u) % 3u;
            g_gallery_state = 0u;
            if (g_gallery_section == 0u || g_gallery_section == 2u) sync_gallery_area_atlas();
        }
        if (app->down & KEY_L) {
            g_gallery_section = (g_gallery_section + 2u) % 3u;
            g_gallery_state = 0u;
            if (g_gallery_section == 0u || g_gallery_section == 2u) sync_gallery_area_atlas();
        }
        if (g_gallery_section == 4u) {
            const unsigned total_m = (unsigned)NT_MUTATION_COUNT + 3u;
            if (app->down & KEY_LEFT) g_gallery_mutation = (g_gallery_mutation + total_m - 1u) % total_m;
            if (app->down & KEY_RIGHT) g_gallery_mutation = (g_gallery_mutation + 1u) % total_m;
        } else if (g_gallery_section == 3u) {
            if ((app->down & KEY_LEFT) && nt_arsenal_weapon_count)
                g_gallery_weapon = (g_gallery_weapon + (unsigned)nt_arsenal_weapon_count - 1u) %
                    (unsigned)nt_arsenal_weapon_count;
            if ((app->down & KEY_RIGHT) && nt_arsenal_weapon_count)
                g_gallery_weapon = (g_gallery_weapon + 1u) % (unsigned)nt_arsenal_weapon_count;
            if (app->down & (KEY_UP | KEY_DOWN)) g_gallery_state ^= 1u;
        } else if (g_gallery_section == 2u) {
            if ((app->down & KEY_LEFT) && nt_prop_def_count) {
                g_gallery_prop = (g_gallery_prop + (unsigned)nt_prop_def_count - 1u) %
                    (unsigned)nt_prop_def_count;
                sync_gallery_area_atlas();
            }
            if ((app->down & KEY_RIGHT) && nt_prop_def_count) {
                g_gallery_prop = (g_gallery_prop + 1u) % (unsigned)nt_prop_def_count;
                sync_gallery_area_atlas();
            }
            if (app->down & KEY_UP) g_gallery_state = (g_gallery_state + 2u) % 3u;
            if (app->down & KEY_DOWN) g_gallery_state = (g_gallery_state + 1u) % 3u;
        } else if (g_gallery_section == 1u) {
            if ((app->down & KEY_LEFT) && nt_playable_character_count)
                g_gallery_char = (g_gallery_char + (unsigned)nt_playable_character_count - 1u) %
                    (unsigned)nt_playable_character_count;
            if ((app->down & KEY_RIGHT) && nt_playable_character_count)
                g_gallery_char = (g_gallery_char + 1u) % (unsigned)nt_playable_character_count;
            if (app->down & KEY_UP) g_gallery_state = (g_gallery_state + 3u) % 4u;
            if (app->down & KEY_DOWN) g_gallery_state = (g_gallery_state + 1u) % 4u;
        } else {
            if ((app->down & KEY_LEFT) && gallery_enemy_total()) {
                const unsigned total = gallery_enemy_total();
                g_gallery_enemy = (g_gallery_enemy + total - 1u) % total;
                sync_gallery_area_atlas();
            }
            if ((app->down & KEY_RIGHT) && gallery_enemy_total()) {
                g_gallery_enemy = (g_gallery_enemy + 1u) % gallery_enemy_total();
                sync_gallery_area_atlas();
            }
            if (app->down & KEY_UP) g_gallery_state = (g_gallery_state + 5u) % 6u;
            if (app->down & KEY_DOWN) g_gallery_state = (g_gallery_state + 1u) % 6u;
        }
        memset(&app->raw_input, 0, sizeof(app->raw_input));
    }
    app->intent = nt_input_resolve(&app->raw_input, local_aim_degrees());
    if (g_coop_pending && g_char_select_mode) coop_pump(); /* the other console's packets arrive while this one is choosing */
    if (g_title_credits) { /* any button or touch skips, like the original */
        if (app->down) { /* one press per screen */
            if (g_save_notice) g_save_notice = false;
            else if (g_title_made) g_title_made = false;
            else g_title_credits = false;
            g_title_ticks = 0u;
            nt_sfx_push(&g_game.sfx, NT_SND_sndRestart, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        }
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    } else if (unlock_screen_active()) {
        unlock_screen_input(app->down);
        app->down = 0u;
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    } else if (!g_language_confirmed) {
        int direction = 0;
        if ((app->held & KEY_UP) || app->circle.dy > 60) direction = -1;
        else if ((app->held & KEY_DOWN) || app->circle.dy < -60) direction = 1;
        {
            const NtLanguage before_language = g_language;
            g_language = nt_language_move(g_language, direction);
            if (g_language != before_language) ui_sound(NT_SND_sndHover);
        }
        if (app->down & KEY_TOUCH) /* tap an option */
            g_language = app->touch.py < 116u ? NT_LANGUAGE_ES : NT_LANGUAGE_EN;
        if (app->intent.fire_pressed || ((app->down & KEY_TOUCH) && app->touch.py >= 66u && app->touch.py < 166u)) {
            g_language_confirmed = true;
            ui_sound(NT_SND_sndClick);
            diagnostic_checkpoint(g_language != NT_LANGUAGE_ES ? "language-en" : "language-es");
        }
    } else if (g_char_select_mode) {
        bool back = false;
        bool play = false;
        if (g_coop_pending && g_coop_locked) { /* fixed: B takes it back, A waits for the other player */
            if (app->down & KEY_B) { g_coop_locked = false; ui_sound(NT_SND_sndClick); coop_send_selection(); }
            else if ((app->down & KEY_A) || app->intent.fire_pressed) ui_sound(NT_SND_sndNoSelect);
        } else {
            play = char_select_input(app->down, app->intent.fire_pressed, &app->touch, &back);
        }
        if (back) {
            ui_sound(NT_SND_sndClick);
            g_char_select_mode = false;
            leave_char_select();
            rank_restore_loadout();
            g_start_mode_cursor = 0u;
            if (g_coop_pending) coop_cancel(NULL);
        } else if (play && g_coop_pending) {
            const uint8_t race = nt_playable_characters[g_selected_char_index % nt_playable_character_count].race_id;
            if (g_coop_partner_locked && g_coop_partner_race == race) {
                ui_sound(NT_SND_sndNoSelect); /* the other player already fixed this mutant */
            } else {
                g_coop_my_race = race;
                g_coop_my_skin = g_skin[race - 1u] & 1u;
                g_coop_locked = true; /* the first A fixes it; the run starts when both have */
                ui_sound(NT_SND_sndClick);
                coop_send_selection();
                if (g_coop_role == NT_COOP_ROLE_HOST) coop_host_try_start();
            }
        } else if (play) {
            g_char_select_mode = false;
            leave_char_select();
            g_start_mode_confirmed = true;
            g_paused = false;
            start_run(nt_playable_characters[g_selected_char_index %
                nt_playable_character_count].race_id);
        }
        app->pending_fire = false;
        app->pending_weapon = false;
        app->pending_ability = false;
        app->pending_pickup = false;
    } else if (!g_start_mode_confirmed && g_title_settings) {
        const bool binding = g_bind_id >= 0;
        if (menu_input(app->down, app->held)) g_title_settings = false;
        if (binding) app->down = 0u;
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    } else if (!g_start_mode_confirmed && g_stats_open) {
        stats_input(app->down, &app->touch);
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    } else if (!g_start_mode_confirmed && g_rk.phase != RK_OFF) {
        rank_input(app->down, &app->touch);
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    } else if (!g_start_mode_confirmed && g_coop_menu != COOP_OFF) {
        coop_menu_input(app->down, &app->touch);
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    } else if (!g_start_mode_confirmed && g_mode_menu) {
        mode_menu_input(app->down, &app->touch);
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    } else if (!g_start_mode_confirmed) {
        static bool stick_held;
        const bool stick = app->circle.dy > 60 || app->circle.dy < -60;
        int move = 0, chosen = -1;
        if (g_selftest_ticks) {
            --g_selftest_ticks;
            if (app->down & (KEY_B | KEY_A)) g_selftest_ticks = 0u;
        } else if (g_title_open && (app->down & KEY_SELECT)) replay_selftest_start();
        if ((app->down & KEY_DUP) || (stick && !stick_held && app->circle.dy > 60)) move = -1;
        else if ((app->down & KEY_DDOWN) || (stick && !stick_held && app->circle.dy < -60)) move = 1;
        stick_held = stick;
        if (move) {
            g_start_mode_cursor = (unsigned)nt_title_menu_move((NtTitleItem)g_start_mode_cursor, move);
            if (g_title_open) ui_sound(NT_SND_sndHover);
        }
        if (app->down & KEY_TOUCH) {
            const float tx = (float)app->touch.px, ty = (float)app->touch.py;
            const float first = TITLE_ROW_Y - TITLE_ROW_H * 0.5f;
            if (ty >= TITLE_DEBUG_Y - 10.0f) {
                if (tx >= 107.0f && tx < 213.0f) chosen = NT_TITLE_DEBUG_RUN;
            } else if (tx >= 40.0f && tx < 280.0f && ty >= first && ty < first + TITLE_ROW_H * 4.0f) {
                const unsigned row = (unsigned)((ty - first) / TITLE_ROW_H);
                if (row == 0u) chosen = NT_TITLE_PLAY;
                else if (row == 1u) chosen = NT_TITLE_COOP;
                else if (row == 2u) chosen = NT_TITLE_SETTINGS;
                else if (row == 3u) chosen = NT_TITLE_STATS;
            }
            if (chosen >= 0 && g_title_open) g_start_mode_cursor = (unsigned)chosen;
        } else if (app->intent.fire_pressed && !(app->held & KEY_TOUCH)) {
            chosen = (int)g_start_mode_cursor;
        }
        if (!g_title_open) { /* PULSA: any button or touch opens the menu */
            if (app->down) {
                if (g_title_ticks < NT_TITLE_LOGO_DONE) g_title_ticks = NT_TITLE_LOGO_DONE;
                else g_title_open = true;
                nt_sfx_push(&g_game.sfx, NT_SND_sndClick, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
            chosen = -1;
        }
        if (chosen >= 0)
            nt_sfx_push(&g_game.sfx, NT_SND_sndClick, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        if (chosen == NT_TITLE_SETTINGS) {
            g_title_settings = true;
            g_menu_page = MENU_MAIN;
            g_menu_row = 0u;
        } else if (chosen == NT_TITLE_COOP) {
            g_debug_run_mode = g_debug_map_mode = false; /* left over from a Debug Run backed out of */
            g_coop_menu = COOP_MODE;
            g_coop_row = 0u;
            g_coop_note = NULL;
        } else if (chosen == NT_TITLE_STATS) {
            g_stats_open = true;
            g_stats_pick = 0u;
        } else if (chosen >= 0) {
            g_debug_run_mode = chosen == NT_TITLE_DEBUG_RUN;
            g_debug_map_mode = chosen == NT_TITLE_DEBUG_MAP;
            g_gallery_mode = chosen == NT_TITLE_GALLERY;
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
                /* Start game (normal or debug run) -> mode, then character select. */
                g_mode_menu = true;
                rank_restore_loadout();
                g_mode_row = 0u;
            }
        }
        app->pending_fire = false;
        app->pending_weapon = false;
        app->pending_ability = false;
        app->pending_pickup = false;
    }
}

static void app_overlay_input(NtApp *app)
{
    if (g_language_confirmed && g_start_mode_confirmed && !g_gallery_mode &&
        g_debug_run_mode && (app->held & KEY_SELECT) && (app->held & KEY_Y) &&
        (app->down & KEY_Y)) {
        const size_t added = nt_game_spawn_stress_area(&g_game,
            (int16_t)current_area_id(), 96u, g_seed ^ (uint32_t)svcGetSystemTick());
        FILE *stress_log = fopen(NT3DS_LOG, "a");
        if (stress_log) {
            fprintf(stress_log, "stress-spawn requested=96 accepted=%lu live=%lu queued=%lu logical=%lu\n",
                (unsigned long)added, (unsigned long)nt_game_live_enemies(&g_game),
                (unsigned long)nt_game_queued_enemies(&g_game),
                (unsigned long)nt_game_logical_enemies(&g_game));
            fclose(stress_log);
        }
    }
    /* Hito 9: adjust Auto-Aim 0..100% (10% steps) via D-Pad Left/Right while paused!
       D-Pad Up/Down opens the option rows (volumes, screenshake). */
    if (!g_paused) {
        g_pause_settings = false;
        g_pause_corner = 3u;
    }
    if (!g_paused && !g_title_settings) {
        g_pause_row = 0u;
        g_pause_controls = false;
        if (g_settings_dirty) save_settings();
    }
    /* Portraits for the pause screen; character select loads and frees its own. */
    if (!g_char_select_mode) {
        const bool portraits = g_paused || g_stats_open || unlock_screen_pending() ||
            /* Skeleton's and Frog's road map markers live in the portrait sheet. */
            (g_loading_frames && (g_game.player_race_id == NT_RACE_SKELETON ||
                                  g_game.player_race_id == NT_RACE_FROG));
        if (portraits && !g_charselect_sheet)
            g_charselect_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.charselect_romfs_path);
        else if (!portraits && g_charselect_sheet) {
            C2D_SpriteSheetFree(g_charselect_sheet);
            g_charselect_sheet = NULL;
        }
    }
    nt_game_set_autoaim_percent(&g_game, 0u, g_coop_link ? 0u : g_autoaim_percent);
    if (g_language_confirmed && g_start_mode_confirmed && !g_debug_map_mode && g_debug_run_mode && !g_paused && !g_game.mutation_screen_active) {
        if (app->held & KEY_SELECT) {
            /* Hito 8 Etapa B/F Debug Run combos:
               SELECT+R = Area, SELECT+L = Subarea, SELECT+B = Next Character, SELECT+A = Level Up, SELECT+X = +Mutation. */
            if (app->down & KEY_R) begin_area_change(1);
            if (app->down & KEY_L) begin_subarea_change(1);
            if (app->down & KEY_B) {
                const uint8_t next_r = (uint8_t)((g_game.player_race_id % (uint8_t)nt_playable_character_count) + 1u);
                nt_game_set_character(&g_game, next_r);
            }
            if (app->down & KEY_A) { nt_game_debug_level_up(&g_game); g_mutation_cursor = 0u; }
            /* Hito 11 Etapa B: SELECT+X cycles secret zones (100..107); replaces prior +Mut (available via SELECT+A). */
            if (app->down & KEY_X) {
                enter_debug_secret_area();
            }
            /* Revision 5 Etapa B: SELECT + D-Pad tools (0 conflict with existing combos) */
            if (app->down & KEY_DLEFT) (void)nt_game_debug_remove_last_mutation(&g_game);
            if (app->down & KEY_DRIGHT) {
                const uint8_t cur_u = g_game.players[0].ultra_id_hook;
                const uint8_t max_u = (g_game.player_race_id == NT_RACE_HORROR) ? 3u : 2u;
                (void)nt_game_debug_set_ultra(&g_game, (uint8_t)((cur_u + 1u) % (max_u + 1u)));
            }
            if (app->down & KEY_DUP) {
                (void)nt_game_debug_spawn_rad_source(&g_game, g_game.debug_rad_source_cursor);
                g_game.debug_rad_source_cursor = (uint8_t)((g_game.debug_rad_source_cursor + 1u) % 6u);
            }
            if (app->down & KEY_DDOWN) {
                /* Revision 6: ability room first, then the trajectory scene. */
                if (g_game.ability_test_active) nt_game_setup_trajectory_test_scene(&g_game);
                else nt_game_setup_ability_test_scene(&g_game);
                g_game.world_is_walkable = NULL;
                nt_world_props_init(&g_world_props);
                g_world_tiles_ready = false;
            }
        } else {
            /* L/ZL = Active Skill (handled above); R = Cycle 121 arsenal weapons. */
            if (app->down & KEY_R) nt_game_cycle_arsenal_weapon(&g_game, 1);
        }
        if (!(app->held & KEY_SELECT) && app->intent.regenerate) {
            ++g_seed;
            begin_level_reload();
        }
    }
}

static void app_selection_input(NtApp *app)
{
    /* Revisión 7 Etapa B: Boss Room debug tools (X=Freeze, Y=Force Attack, D-Down=Hitboxes) */
    if (g_debug_map_mode && g_debug_bosses_mode && !g_paused) {
        if (app->down & KEY_X) nt_game_debug_boss_toggle_freeze(&g_game);
        if (app->down & KEY_Y) nt_game_debug_boss_force_attack(&g_game, (uint8_t)(g_game.debug_boss_forced_attack + 1u));
        if (app->down & KEY_DDOWN) nt_game_debug_boss_toggle_hitboxes(&g_game);
    }
    if (g_coop_link) { coop_pump_run(); coop_apply_received_choice(); } /* the other player's pick */
    if (g_coop_link && (g_game.mutation_screen_active || g_game.crown_screen_active) && !coop_may_choose())
        app->down &= ~(u32)(KEY_LEFT | KEY_UP | KEY_L | KEY_RIGHT | KEY_DOWN | KEY_R | KEY_A | KEY_TOUCH); /* only watches */
    /* Prioridad A Etapa B: Crown selection input at full 60 Hz */
    if (g_game.crown_screen_active && g_game.crown_offer_count > 0u) {
        const unsigned n = g_game.crown_offer_count;
        if (app->down & (KEY_LEFT | KEY_UP | KEY_L)) g_mutation_cursor = (g_mutation_cursor + n - 1u) % n;
        if (app->down & (KEY_RIGHT | KEY_DOWN | KEY_R)) g_mutation_cursor = (g_mutation_cursor + 1u) % n;
        if (app->down & KEY_A) {
            coop_choose(true, (uint8_t)(g_mutation_cursor % n));
            g_mutation_cursor = 0u;
        } else if (app->down & KEY_TOUCH) { /* first tap points, second tap takes it */
            touchPosition tp;
            unsigned ci;
            hidTouchRead(&tp);
            for (ci = 0u; ci < n; ++ci) {
                float x, y;
                crown_offer_position(ci, n, &x, &y);
                if (fabsf((float)tp.px - x) > 22.0f || fabsf((float)tp.py - y) > 22.0f) continue;
                if (ci == g_mutation_cursor % n) {
                    coop_choose(true, (uint8_t)ci);
                    g_mutation_cursor = 0u;
                } else {
                    g_mutation_cursor = ci;
                }
                break;
            }
        }
        g_logic_accum_ticks = 0;
        app->pending_fire = false; app->pending_weapon = false; app->pending_ability = false; app->pending_pickup = false;
    }
    /* Mutation/Ultra selection input at full 60 Hz (BEFORE 30 FPS skip, matching Character Select!) */
    if (g_game.mutation_screen_active && g_game.mutation_offer_count > 0u) {
        const unsigned n = g_game.mutation_offer_count;
        const bool is_ultra = g_game.ultra_screen_active != 0u;
        if (app->down & (KEY_LEFT | KEY_UP | KEY_L)) g_mutation_cursor = (g_mutation_cursor + n - 1u) % n;
        if (app->down & (KEY_RIGHT | KEY_DOWN | KEY_R)) g_mutation_cursor = (g_mutation_cursor + 1u) % n;
        if (app->down & KEY_A) {
            coop_choose(false, (uint8_t)(g_mutation_cursor % n));
            g_mutation_cursor = 0u;
        }
        if (app->down & KEY_TOUCH) {
            touchPosition tp;
            hidTouchRead(&tp);
            if (tp.py >= 42 && tp.py <= 100) {
                const float step = (n >= 5u) ? 58.0f : (is_ultra ? 84.0f : 68.0f);
                unsigned bi;
                for (bi = 0u; bi < n; ++bi) {
                    const float cx = 160.0f + ((float)bi - (float)(n - 1u) * 0.5f) * step;
                    if (fabsf((float)tp.px - cx) <= 28.0f) {
                        if (bi == g_mutation_cursor) {
                            coop_choose(false, (uint8_t)bi);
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
        app->pending_fire = false; app->pending_weapon = false; app->pending_ability = false; app->pending_pickup = false;
    }
}

static void app_simulate(NtApp *app)
{
        static bool first_gameplay_frame_logged;
        app->cpu_start_tick = svcGetSystemTick();
        if (g_language_confirmed && !g_loading_frames && !first_gameplay_frame_logged) {
            diagnostic_checkpoint("first-gameplay-frame");
            first_gameplay_frame_logged = true;
        }
        if (app->intent.next_area || app->intent.next_subarea) app->frame_cause = "area-change";
        if (app->down & KEY_X) app->frame_cause = "regenerate";
        if (app->down & KEY_B) app->frame_cause = "fire";
        advance_transition();
    memset(&app->game_input, 0, sizeof(app->game_input));
    if (g_language_confirmed && g_start_mode_confirmed && !g_loading_frames) {
        app->game_input.move_x = app->intent.move_x;
        app->game_input.move_y = app->intent.move_y;
        app->game_input.fire_pressed = app->pending_fire;
        app->game_input.fire_held = app->intent.fire_held;
        app->game_input.change_weapon = app->pending_weapon;
        app->game_input.ability_pressed = app->pending_ability;
        app->game_input.ability_held = app->intent.active_skill_held;
        app->game_input.aim_valid = app->intent.aim_valid;
        app->game_input.aim_degrees = app->intent.aim_degrees;
        if (g_coop_link) coop_local_autoaim(&app->game_input);
    }
    coop_watch();
    if (app->loop_tick >= app->previous_tick) g_logic_accum_ticks += app->loop_tick - app->previous_tick;
    app->previous_tick = app->loop_tick;
    if (g_loading_frames || !g_language_confirmed || g_paused || (g_coop_link && g_coop.peer_paused))
        g_logic_accum_ticks = 0; /* co-op: a pause on either console stops both */
    else if (g_gallery_mode || g_char_select_mode) {
        while (g_logic_accum_ticks >= LOGIC_TICK_TICKS) {
            g_enemy_anim_accum += 0.4f; /* objects/enemy/Create_0.gml:3 */
            g_logic_accum_ticks -= LOGIC_TICK_TICKS;
        }
    } else if (!g_start_mode_confirmed) {
        g_logic_accum_ticks = 0;
        stop_boss_intro();
    } else if (g_intro.active) { /* the game is frozen while the boss is presented */
        while (g_logic_accum_ticks >= LOGIC_TICK_TICKS && g_intro.active) {
            if (nt_boss_intro_step(&g_intro)) {
                stop_boss_intro();
                nt_sfx_push(&g_game.sfx, NT_SND_sndBossIntroOut, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
            g_logic_accum_ticks -= LOGIC_TICK_TICKS;
        }
        app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
    }
    else while (g_logic_accum_ticks >= LOGIC_TICK_TICKS && !g_intro.active) {
        if (!g_settings.percent[NT_SETTING_FREEZE]) g_game.freeze_ms = 0u;
        else if (nt_game_take_freeze_tick(&g_game, 33u)) { /* hit pause: the frame holds */
            g_logic_accum_ticks -= LOGIC_TICK_TICKS;
            continue;
        }
        const bool takes_input = !g_coop_link || nt_coop_takes_input(&g_coop); /* else the presses stay latched */
        if (app->pending_pickup) {
            if (g_coop_link) {
                app->game_input.pickup_pressed = true; /* the button travels with the input; the routes run below, on both consoles */
            } else {
                run_pickup_routes();
                (void)nt_game_pickup_nearest(&g_game);
                app->pending_pickup = false;
            }
        }
        if (g_coop_link) {
            uint8_t pk[NT_COOP_PACKET_MAX];
            size_t pn;
            bool stepped;
            coop_pump_run();
            if (g_coop.desynced || g_loading_frames) { /* wait for the resync (coop_watch) or its level */
                g_logic_accum_ticks = 0;
                break;
            }
            stepped = nt_coop_try_step(&g_coop, &g_game, app->game_input); /* waits when the peer's input is late */
            if (stepped) {
                unsigned who;
                for (who = 0u; who < 2u; ++who) { /* the routes act for the player who pressed, on both consoles */
                    if (!g_coop.step_pickup[who]) continue;
                    if (who == 1u) nt_game_partner_enter(&g_game);
                    run_pickup_routes();
                    if (who == 1u) nt_game_partner_leave(&g_game);
                }
            }
            pn = nt_coop_make_packet(&g_coop, pk);
            if (pn) (void)nt_link_send(pk, pn);
            if (g_coop.desynced) { /* coop_watch resyncs the two runs */
                diagnostic_checkpoint("coop-desync");
                {
                    FILE *log = fopen(NT3DS_LOG, "a"); /* when it happened, to find the cause */
                    if (log) {
                        fprintf(log, "coop: role=%u tick=%lu waits=%lu %s\n", (unsigned)g_coop.role,
                            (unsigned long)g_coop.tick, (unsigned long)g_coop.stall_ticks,
                            g_coop_online ? nt_link_trace() : "local");
                        fclose(log);
                    }
                }
                g_logic_accum_ticks = 0;
                break;
            }
            /* No tick was simulated, so nothing else may move either: props, statues and generators live here and
               each console waits at different moments (this is what made the two runs drift apart). */
            if (!stepped) {
                if (takes_input) /* the presses are already on their way */
                    app->pending_fire = app->pending_weapon = app->pending_pickup = app->pending_ability = false;
                if (g_logic_accum_ticks > 3u * LOGIC_TICK_TICKS) g_logic_accum_ticks = 3u * LOGIC_TICK_TICKS;
                break;
            }
        } else if (g_game.active_player_count > 1u) /* scripted partner (debug file) */
            nt_game_step2(&g_game, app->game_input, nt_replay_script_input((uint32_t)g_game.run_ticks));
        else nt_game_step(&g_game, app->game_input);
        tutorial_frame(&app->game_input);
        start_boss_intro_if_any();
        if (g_game.throne_active && g_game.want_boss_loops && !g_world_props.throne_generators_active) {
            size_t gi;
            for (gi = 0u; gi < NT_WORLD_PROP_CAPACITY; ++gi) {
                NtWorldProp *gp = &g_world_props.prop_storage[gi];
                if (g_world_props.prop_used[gi] && gp->def && gp->hp > 50 &&
                    strcmp(gp->def->name, "BigGeneratorInactive") == 0) gp->hp = 50;
            }
        }
        g_world_props.throne_generators_active = (g_game.throne_active != 0u);
        while (g_game.statue_break_count) { /* nearest ThroneStatue in range */
            const unsigned rq = --g_game.statue_break_count;
            float best = g_game.statue_break[rq].r;
            size_t si, found = NT_WORLD_PROP_CAPACITY;
            for (si = 0u; si < NT_WORLD_PROP_CAPACITY; ++si) {
                const NtWorldProp *sp = &g_world_props.prop_storage[si];
                float d;
                if (!g_world_props.prop_used[si] || !sp->def || sp->dead ||
                    strcmp(sp->def->name, "ThroneStatue") != 0) continue;
                d = hypotf(sp->x - g_game.statue_break[rq].x, sp->y - g_game.statue_break[rq].y);
                if (d <= best) { best = d; found = si; }
            }
            if (found < NT_WORLD_PROP_CAPACITY) {
                NtWorldProp *sp = &g_world_props.prop_storage[found];
                sp->dead = true;
                sp->hp = 0;
                sp->anim_index = 0.0f;
                nt_game_on_throne_statue_destroyed(&g_game, sp->x, sp->y);
            }
        }
        if (g_game.current_area_id == 7 && g_game.throne_active) {
            size_t gi;
            unsigned broken = 0u;
            for (gi = 0u; gi < NT_WORLD_PROP_CAPACITY; ++gi) {
                const NtWorldProp *gp = &g_world_props.prop_storage[gi];
                if (!g_world_props.prop_used[gi] || !gp->def || !gp->dead ||
                    strcmp(gp->def->name, "BigGeneratorInactive") != 0) continue;
                if (++broken > g_game.throne_generators_broken)
                    nt_game_on_throne_generator_destroyed_at(&g_game, gp->x, gp->y);
            }
        }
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
        sync_ice_flower();
        {
            unsigned who;
            for (who = 0u; who < (g_game.active_player_count > 1u ? 2u : 1u); ++who) { /* the partner is pushed by props too */
                const NtEntity *pp;
                float touching[8][2];
                if (who == 1u) nt_game_partner_enter(&g_game);
                pp = nt_game_player(&g_game);
                if (pp) {
                    const size_t n = nt_world_props_touching_box(&g_world_props,
                        pp->x - nt_player_mask_extents[0], pp->y - nt_player_mask_extents[2],
                        pp->x + nt_player_mask_extents[1], pp->y + nt_player_mask_extents[3], touching, 8u);
                    if (n) nt_game_push_player_from_props(&g_game, (const float (*)[2])touching, n);
                }
                if (who == 1u) nt_game_partner_leave(&g_game);
            }
        }
        {
            const NtWorldProp *seen = find_world_prop("LastIntro", NULL);
            const NtEntity *viewer = nt_game_player(&g_game);
            if (g_game.win_state == NT_WIN_EPILOGUE)
                g_desk_seen = g_game.win_ticks < NT_EPI_DESK_TURN ? 0u :
                    (uint16_t)(30u + g_game.win_ticks - NT_EPI_DESK_TURN);
            else if (!seen || seen->dead) g_desk_seen = 0u;
            else if (viewer && g_desk_seen < 60000u && fabsf(seen->x - viewer->x) < 180.0f &&
                fabsf(seen->y - viewer->y) < 100.0f) {
                if (++g_desk_seen == 38u) /* LastIntro/Alarm_3 */
                    nt_sfx_push(&g_game.sfx, NT_SND_sndPutDownPad, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
        }
        if (g_game.desk_pending) {
            const NtWorldProp *desk = find_world_prop("LastIntro", NULL);
            if (!desk || desk->dead) nt_game_break_desk(&g_game);
        }
        if (g_game.venus_car_active && !g_game.venus_car_repaired) {
            const NtWorldProp *car = find_world_prop("CarVenus", NULL);
            if (!car || car->dead) g_game.venus_car_active = 0u; /* it blew up */
        }
        if (g_game.throne_debris_pending) {
            g_game.throne_debris_pending = 0u;
            nt_world_props_burst(&g_world_props, g_game.throne_debris_x,
                g_game.throne_debris_y, 20u, g_level_seed);
        }
        if (g_game.throne_active) { /* ThroneStatue/Step_1.gml: only the ones it touches */
            size_t ti;
            for (ti = 0u; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                NtWorldProp *st = &g_world_props.prop_storage[ti];
                if (!g_world_props.prop_used[ti] || !st->def || st->dead ||
                    strcmp(st->def->name, "ThroneStatue") != 0 ||
                    !nt_game_throne_touches(&g_game, st->x, st->y)) continue;
                st->hp = 0;
                st->dead = true;
                st->anim_index = 0.0f;
                nt_game_trigger_secret_event(&g_game, NT_SEVENT_THRONE_STATUE, st->x, st->y);
            }
        }
        if (g_game.current_area_id == 100) {
            /* VaultStatue/Destroy_0.gml: one broken (or the crown taken) brings them all down,
               each with its CrownGuardian, and the pickup is gone. hp -1 marks a released one. */
            size_t vi;
            bool broken = !g_game.vault_pickup_active;
            for (vi = 0u; vi < NT_WORLD_PROP_CAPACITY; ++vi) {
                const NtWorldProp *st = &g_world_props.prop_storage[vi];
                if (g_world_props.prop_used[vi] && st->def && st->dead &&
                    strcmp(st->def->name, "VaultStatue") == 0) broken = true;
            }
            for (vi = 0u; broken && vi < NT_WORLD_PROP_CAPACITY; ++vi) {
                NtWorldProp *st = &g_world_props.prop_storage[vi];
                if (!g_world_props.prop_used[vi] || !st->def || st->hp == -1 ||
                    strcmp(st->def->name, "VaultStatue") != 0) continue;
                if (!st->dead) st->anim_index = 0.0f;
                st->dead = true;
                st->hp = -1;
                nt_game_release_vault_guardian(&g_game, st->x, st->y);
                g_game.vault_pickup_active = 0u;
            }
        }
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
                    nt_sfx_push(&g_game.sfx, NT_SND_sndFiretrap, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f); /* :3 */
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
                if (!pr->hostile && g_game.proto_statue_active &&
                    !((pr->slash || pr->area_effect || pr->bolt) && g_game.proto_statue_hurt)) {
                    if (nt_game_damage_proto_statue(&g_game, pr->x, pr->y, rad, (float)dmg) &&
                        !pr->slash && !pr->area_effect && !pr->bolt) {
                        (void)nt_game_trigger_projectile_impact(&g_game, pi);
                    }
                }
                /* CarVenus/Collision_Shank.gml: a screwdriver hit turns the car into CarVenusFixed. */
                if (pr->slash && !pr->hostile && g_game.venus_car_active && !g_game.venus_car_repaired &&
                    nt_game_current_weapon_can_fix(&g_game) &&
                    nt_game_repair_venus_car(&g_game, pr->x, pr->y, rad)) {
                    NtHandle car;
                    if (find_world_prop("CarVenus", &car))
                        (void)nt_pool_release(&g_world_props.prop_pool, car);
                }
                /* Bullets are spent on the hit; what stays alive waits out the i-frames. */
                g_world_props.respect_inframes = pr->slash || pr->area_effect || pr->bolt;
                g_world_props.hostile_source = pr->hostile;
                hr = nt_world_props_damage_circle(&g_world_props, pr->x, pr->y, rad, dmg,
                    g_level_seed ^ (uint32_t)pi);
                g_world_props.respect_inframes = false;
                g_world_props.hostile_source = false;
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
                            if (hr.raddrop == 5u) nt_game_spawn_generator_flames(&g_game, hr.x, hr.y);
                        } else if (hr.fx == NT_PROP_FX_TOXIC_GAS) {
                            nt_game_spawn_explosion(&g_game, hr.x, hr.y, 28.0f, 8.0f, 3u);
                        } else if (hr.fx == NT_PROP_FX_WATER_MINE) {
                            nt_game_water_mine(&g_game, hr.x, hr.y);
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
            for (k = 0; k < NT_WORLD_PROP_CAPACITY; ++k) {
                NtPropHitResult hr = nt_world_props_damage_box(&g_world_props, psx, psy, 72.0f,
                    g_level_seed ^ (0x540C0000u + k));
                if (!hr.hit) break;
                if (hr.destroyed) {
                    if (hr.fx == NT_PROP_FX_EXPLOSION) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 0u);
                    else if (hr.fx == NT_PROP_FX_GREEN_EXPLOSION) {
                        nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 12.0f, 1u);
                        if (hr.raddrop == 5u) nt_game_spawn_generator_flames(&g_game, hr.x, hr.y);
                    }
                    else if (hr.fx == NT_PROP_FX_TOXIC_GAS) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 3u);
                    else if (hr.fx == NT_PROP_FX_WATER_MINE) nt_game_water_mine(&g_game, hr.x, hr.y);
                }
            }
        }
        /* Laser/Lightning/LaserCannon Collision_hitme: a beam hurts every prop on its line (generators too). */
        if (g_game.beam_prop_count) {
            unsigned b;
            for (b = 0u; b < g_game.beam_prop_count; ++b) {
                float hit[6][2];
                size_t h;
                const size_t n = nt_world_props_beam_targets(&g_world_props, g_game.beam_props[b].x0,
                    g_game.beam_props[b].y0, g_game.beam_props[b].x1, g_game.beam_props[b].y1,
                    g_game.beam_props[b].r, hit, 6u);
                for (h = 0u; h < n; ++h) {
                    NtPropHitResult hr;
                    g_world_props.respect_inframes = true; /* scr_can_hit: nexthurt of the prop */
                    hr = nt_world_props_damage_circle(&g_world_props, hit[h][0], hit[h][1], 0.5f,
                        g_game.beam_props[b].dmg, g_level_seed ^ (0xBEA40000u + b * 8u + (unsigned)h));
                    g_world_props.respect_inframes = false;
                    if (!hr.hit || !hr.destroyed) continue;
                    if (hr.raddrop > 0u) (void)nt_game_spawn_rads(&g_game, hr.x, hr.y, hr.raddrop);
                    if (hr.fx == NT_PROP_FX_EXPLOSION) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 32.0f, 10.0f, 0u);
                    else if (hr.fx == NT_PROP_FX_GREEN_EXPLOSION) {
                        nt_game_spawn_explosion(&g_game, hr.x, hr.y, 32.0f, 10.0f, 1u);
                        if (hr.raddrop == 5u) nt_game_spawn_generator_flames(&g_game, hr.x, hr.y);
                    } else if (hr.fx == NT_PROP_FX_TOXIC_GAS) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 28.0f, 8.0f, 3u);
                    else if (hr.fx == NT_PROP_FX_WATER_MINE) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 28.0f, 8.0f, 4u);
                    else if (hr.fx == NT_PROP_FX_DROP_PIZZA_HP && ((g_level_seed ^ (uint32_t)hr.x) % 5u) == 0u)
                        (void)nt_game_add_pickup(&g_game, NT_PICKUP_HEALTH, hr.x, hr.y, 12.0f, 0u, 2);
                }
            }
            g_game.beam_prop_count = 0u;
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
                    else if (hr.fx == NT_PROP_FX_GREEN_EXPLOSION) {
                        nt_game_spawn_explosion_typed(&g_game, hr.x, hr.y, NT_EXPLO_GREEN);
                        if (hr.raddrop == 5u) nt_game_spawn_generator_flames(&g_game, hr.x, hr.y);
                    }
                    else if (hr.fx == NT_PROP_FX_TOXIC_GAS) nt_game_spawn_explosion(&g_game, hr.x, hr.y, 24.0f, 5.0f, 3u);
                    else if (hr.fx == NT_PROP_FX_WATER_MINE) nt_game_water_mine(&g_game, hr.x, hr.y);
                }
            }
        }
        if (g_game.portal_transition_ready && !g_transition_pending && g_tutorial.active) {
            tutorial_finish();
        } else if (g_game.portal_transition_ready && !g_transition_pending) {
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
        if (takes_input) {
            app->game_input.fire_pressed = false;
            app->game_input.change_weapon = false;
            app->pending_fire = false;
            app->pending_weapon = false;
            app->pending_ability = false;
            app->pending_pickup = false;
        }
        /* co-op: a new level or a selection screen starts after the same tick on both consoles; without this a
           frame that owed two ticks ran one more here than on the other console and the runs drifted apart. */
        if (g_coop_link && (g_transition_pending || g_game.mutation_screen_active || g_game.crown_screen_active)) {
            g_logic_accum_ticks = 0;
            break;
        }
    }
}

static void app_render(NtApp *app)
{
    if (g_game.mutation_screen_active && g_game.mutation_offer_count > 0u) {
        g_logic_accum_ticks = 0; /* Input already handled at full 60 Hz above! */
        app->pending_fire = false;
        app->pending_weapon = false;
        app->pending_ability = false;
        app->pending_pickup = false;
    }
    if (g_start_mode_confirmed)
        nt_route_update(&g_route, current_area_id(), g_subarea,
            g_loops, g_game.run_ticks);
    update_audio(app->loop_tick - app->audio_previous_tick);
    app->audio_previous_tick = app->loop_tick;
    if (!g_loading_frames && g_spiral_ready) {
        /* GenCont/Alarm_1.gml:40-48: the mutant speaks when a new area starts. */
        if (g_game.current_area_id == 100 || g_game.current_subarea == 1u)
            nt_sfx_push(&g_game.sfx, nt_game_mutant_sound(g_game.player_race_id,
                g_game.current_area_id == 100 ? NT_MUTANT_VALT : NT_MUTANT_WRLD),
                NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        nt_spiral_close(&g_spiral);
        g_spiral_ready = false;
        g_spiral_outro = true;
    }
    if (g_loading_frames && (g_title_credits || !g_language_confirmed || title_menu_active())) {
        --g_loading_frames; /* boot: the level loads behind the title */
        render_top();
    } else if (g_loading_frames) {
        render_loading();
        --g_loading_frames;
    } else if (g_game.crown_screen_active) {
        render_mutation_select_top();
    } else if (g_game.mutation_screen_active) {
        render_mutation_select_top();
    } else if (g_char_select_mode) {
        render_char_select_top();
    } else if (g_gallery_mode) {
        render_animation_gallery();
    } else {
        render_top();
    }
    draw_unlock_popup();
    draw_coop_alert();
    if (unlock_screen_active()) render_unlock_screen();
    render_hud(app->fps);
    {
        static bool first_hud_logged;
        if (!first_hud_logged) {
            diagnostic_checkpoint("first-hud");
            first_hud_logged = true;
        }
    }
    {
        const u64 cpu_end_tick = svcGetSystemTick();
        app->frame_cpu_us = (unsigned)((cpu_end_tick - app->cpu_start_tick) / CPU_TICKS_PER_USEC);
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
        g_cpu_samples[g_metric_next] = app->frame_cpu_us;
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
        app->log_cpu_sum += app->frame_cpu_us; app->log_gpu_sum += gpu_us; ++app->log_samples;
        if (app->frame_cpu_us > app->log_cpu_max) app->log_cpu_max = app->frame_cpu_us;
        if (gpu_us > app->log_gpu_max) app->log_gpu_max = gpu_us;
        if (app->frame_cpu_us > 20000u && app->frame_cpu_us > app->peak_cpu_us) {
            app->peak_cpu_us = app->frame_cpu_us;
            strncpy(app->peak_cpu_cause, app->frame_cause, sizeof(app->peak_cpu_cause) - 1u);
            app->peak_cpu_cause[sizeof(app->peak_cpu_cause) - 1u] = '\0';
        }
        if (gpu_us > 20000u && gpu_us > app->peak_gpu_us) {
            app->peak_gpu_us = gpu_us;
            strncpy(app->peak_gpu_cause, app->frame_cause, sizeof(app->peak_gpu_cause) - 1u);
            app->peak_gpu_cause[sizeof(app->peak_gpu_cause) - 1u] = '\0';
        }
    }
}

static void app_statistics(NtApp *app)
{
    {
        u64 end_tick = svcGetSystemTick();
        ++app->fps_frames;
        if (end_tick - app->fps_window >= SYSCLOCK_ARM11) {
            app->fps = app->fps_frames;
            g_fps_valid = true;
            if (app->fps < app->fps_min_5s) app->fps_min_5s = app->fps;
            if (app->fps > app->fps_max_5s) app->fps_max_5s = app->fps;
            app->fps_sum_5s += app->fps; ++app->fps_windows_5s;
            app->fps_frames = 0;
            app->fps_window = end_tick;
        }
        if (end_tick - app->log_window >= (u64)SYSCLOCK_ARM11 * 5u) {
            app->log_file = fopen(NT3DS_LOG, "a");
            if (app->log_file) {
                fprintf(app->log_file,
                    "FPS min/avg/max=%u/%u/%u CPU avg/max=%u/%u us GPU avg/max=%u/%u us projectiles=%u enemies live/queued/logical=%lu/%lu/%lu peakCPU>20ms=%u us cause=%s peakGPU>20ms=%u us cause=%s destroy(wall/out/life/reset)=%lu/%lu/%lu/%lu\n",
                    app->fps_min_5s == UINT_MAX ? 0 : app->fps_min_5s,
                    app->fps_windows_5s ? app->fps_sum_5s / app->fps_windows_5s : 0,
                    app->fps_max_5s, app->log_samples ? app->log_cpu_sum / app->log_samples : 0,
                    app->log_cpu_max, app->log_samples ? app->log_gpu_sum / app->log_samples : 0,
                    app->log_gpu_max, (unsigned)g_game.projectile_pool.live,
                    (unsigned long)nt_game_live_enemies(&g_game),
                    (unsigned long)nt_game_queued_enemies(&g_game),
                    (unsigned long)nt_game_logical_enemies(&g_game),
                    app->peak_cpu_us, app->peak_cpu_cause, app->peak_gpu_us, app->peak_gpu_cause,
                    (unsigned long)g_game.projectiles_destroyed_wall,
                    (unsigned long)g_game.projectiles_destroyed_outside,
                    (unsigned long)g_game.projectiles_destroyed_lifetime,
                    (unsigned long)g_game.projectiles_cleared_on_level);
                {
                    Nt3dsAudioStats audio;
                    nt3ds_audio_stats(&audio);
                    fprintf(app->log_file, "audio voices=%u cache=%lu fail=%lu peak=%lu us\n",
                        (unsigned)audio.voices, (unsigned long)audio.cache_bytes,
                        (unsigned long)audio.load_failures, (unsigned long)audio.peak_update_us);
                }
                fclose(app->log_file);
            }
            app->fps_min_5s = UINT_MAX; app->fps_max_5s = app->fps_sum_5s = app->fps_windows_5s = 0;
            app->log_cpu_sum = app->log_cpu_max = app->log_gpu_sum = app->log_gpu_max = app->log_samples = 0;
            app->peak_cpu_us = app->peak_gpu_us = 0;
            strcpy(app->peak_cpu_cause, "none"); strcpy(app->peak_gpu_cause, "none");
            app->log_window = end_tick;
        }
    }
}
