/* Program entry and main loop.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

#include "app_phases.inc"

int main(void)
{
    static aptHookCookie apt_cookie;
    static NtApp app_state;
    NtApp *const app = &app_state;
    app->running = true;
    app->fps_min_5s = UINT_MAX;
    strcpy(app->peak_cpu_cause, "none");
    strcpy(app->peak_gpu_cause, "none");
    osSetSpeedupEnable(true); /* New 3DS: 804 MHz and L2 cache; no effect on Old 3DS */
    gfxInitDefault();
    nt3ds_input_init();
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) { gfxExit(); return 1; }
    if (!C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 3)) { C3D_Fini(); gfxExit(); return 1; }
    app->romfs_result = romfsInit();
    C2D_Prepare();
    /* Clear pixels must not write depth: otherwise a sprite's empty corners cut whatever is
       drawn behind it afterwards (splats under icons, buttons and the run timer). */
    C3D_AlphaTest(true, GPU_GREATER, 0);
    g_top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    g_bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    g_text_buffer = C2D_TextBufNew(1024);
    enumerate_areas();
    if (!g_top || !g_bottom || !g_text_buffer || !g_area_id_count) app->running = false;
    g_char_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.characters_romfs_path);
    g_portal_sheet = C2D_SpriteSheetLoad(nt_portal_atlas_romfs_path);
    g_weapon_sheet = C2D_SpriteSheetLoad(nt_weapon_fx_atlas.romfs_path);
    g_mutation_sheet = C2D_SpriteSheetLoad(nt_mutation_atlas.romfs_path);
    g_font_sheet = C2D_SpriteSheetLoad(nt_font_atlas_romfs_path);
    g_ui_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_ui.t3x");
    g_sideart_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_sideart.t3x");
    g_skin_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_skins.t3x");
    g_select_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_select.t3x");
    /* Boss sheets (g_boss_sheet, g_boss_throne_sheet, g_boss_g1_sheet) are lazy-loaded on demand via ensure_boss_sheet(). */
    g_seed = next_random_seed();
    nt_game_init(&g_game, g_seed);
    g_game_ready = true;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true; g_transition_load_atlas = true;
    g_transition_from = g_transition_to = current_area_id();
    nt_music_init(&g_music);
    g_audio_ready = nt3ds_audio_init();
    (void)nt3ds_store_init();
    load_settings();
    load_profile();
    tutorial_skip_veterans();
    rank_ensure_loaded();
    app->fps_window = svcGetSystemTick();
    app->previous_tick = app->fps_window;
    app->audio_previous_tick = app->fps_window;
    app->log_window = app->fps_window;
    app->log_file = fopen(NT3DS_LOG, "w");
    if (app->log_file) {
        fputs("NT3DS runtime log; time units us; GPU time from citro3d in ms converted to us\n", app->log_file);
        fflush(app->log_file);
        fclose(app->log_file);
    }
    diagnostic_checkpoint("startup");
    aptHook(&apt_cookie, on_apt_event, NULL);
    diagnostic_checkpoint(g_audio_ready ? "audio-on" : "audio-off-missing-dspfirm");
    while (app->running && !g_quit_app && aptMainLoop()) {
        app_begin_frame(app);
        app_win_and_pause_input(app);
        app_play_input(app);
        app_menu_input(app);
        app_overlay_input(app);
        app_selection_input(app);
        ++app->vsync_index;
        if (!g_mode_60fps && (app->vsync_index & 1u)) {
            gspWaitForVBlank();
            continue;
        }
        ++g_render_frame;
        if (!C3D_FrameBegin(C3D_FRAME_SYNCDRAW)) {
            app->previous_tick = app->loop_tick;
            continue;
        }
        app_simulate(app);
        app_render(app);
        app_statistics(app);
    }
    leave_char_select();
    leave_sprite_gallery();
    if (g_boss_g2_sheet) { C2D_SpriteSheetFree(g_boss_g2_sheet); g_boss_g2_sheet = NULL; }
    if (g_boss_g1_sheet) { C2D_SpriteSheetFree(g_boss_g1_sheet); g_boss_g1_sheet = NULL; }
    if (g_boss_throne_sheet) { C2D_SpriteSheetFree(g_boss_throne_sheet); g_boss_throne_sheet = NULL; }
    if (g_boss_sheet) { C2D_SpriteSheetFree(g_boss_sheet); g_boss_sheet = NULL; }
    if (g_weapon_sheet) { C2D_SpriteSheetFree(g_weapon_sheet); g_weapon_sheet = NULL; }
    if (g_sideart_sheet) { C2D_SpriteSheetFree(g_sideart_sheet); g_sideart_sheet = NULL; }
    if (g_skin_sheet) { C2D_SpriteSheetFree(g_skin_sheet); g_skin_sheet = NULL; }
    if (g_select_sheet) { C2D_SpriteSheetFree(g_select_sheet); g_select_sheet = NULL; }
    if (g_mutation_sheet) { C2D_SpriteSheetFree(g_mutation_sheet); g_mutation_sheet = NULL; }
    if (g_font_sheet) { C2D_SpriteSheetFree(g_font_sheet); g_font_sheet = NULL; }
    if (g_portal_sheet) { C2D_SpriteSheetFree(g_portal_sheet); g_portal_sheet = NULL; }
    if (g_char_sheet) { C2D_SpriteSheetFree(g_char_sheet); g_char_sheet = NULL; }
    unload_area_atlas();
    if (g_text_buffer) C2D_TextBufDelete(g_text_buffer);
    C2D_Fini();
    C3D_Fini();
    if (g_settings_dirty) save_settings();
    nt3ds_net_exit();
    nt_link_exit();
    nt3ds_audio_exit();
    if (R_SUCCEEDED(app->romfs_result)) romfsExit();
    nt3ds_store_exit();
    nt3ds_input_exit();
    gfxExit();
    return 0;
}
