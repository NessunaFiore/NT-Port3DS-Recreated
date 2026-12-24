/* HUD.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

/* UberCont/Draw_64.gml: sprUnlockPopupSplat in the corner with the text over it. */
static void draw_corner_popup(void)
{
    const NtPopup *p = &g_corner.item;
    const unsigned column = text_column(), language = ui_language();
    char line[96], line2[96];
    const char *title = NULL, *text = NULL;
    unsigned ticks, frame, i;
    float y;
    if (!g_corner.on) return;
    if (g_splash.count) g_corner.ms = osGetTime(); /* waits for the achievement splash */
    ticks = (unsigned)((osGetTime() - g_corner.ms) / 33u);
    if (ticks >= 90u) { g_corner.on = false; return; }
    if (g_splash.count) return;
    if (p->kind == NT_POP_GOLD) {
        title = nt_weapon_name(p->value, language);
        text = language == 1u ? "ALMACENADO" : "STORED";
    } else if (p->kind == NT_POP_CROWN) {
        title = nt_crown_text(p->value, language, 0);
        snprintf(line2, sizeof(line2), "%s %s", language == 1u ? "PARA" : "FOR",
            stats_race_name(p->id));
        text = line2;
    } else {
        for (i = 0u; i < nt_unlock_text_count; ++i) {
            const NtUnlockText *u = &nt_unlock_texts[i];
            if (p->kind == NT_POP_HARD ? u->skin == 2u
                    : u->race == p->id && u->skin == (p->kind == NT_POP_SKIN ? 1u : 0u)) {
                title = u->title[column];
                text = u->text[column];
                break;
            }
        }
    }
    if (!title) { g_corner.on = false; return; }
    frame = ticks < 3u ? ticks : 3u;
    draw_ui_sprite(UI_UNLOCK_SPLAT + frame, 310.0f, 224.0f, 0.95f, 1.0f); /* bottom right */
    if (frame < 3u) return;
    snprintf(line, sizeof(line), "%s", title);
    y = 216.0f;
    if (text) {
        draw_pause_line(398.0f - nt_font_measure_width(1.0f, text), y + 10.0f, text,
            C2D_Color32(195, 210, 225, 255));
    }
    draw_pause_line(398.0f - nt_font_measure_width(1.0f, line), y, line, BIG_WHITE);
}

static void draw_unlock_popup(void)
{
    if (g_loading_frames) { /* the generation screen keeps them waiting */
        g_splash.ms = g_corner.ms = osGetTime();
        return;
    }
    if (!g_splash.count && !g_corner.on) return;
    C2D_SceneBegin(g_top); /* over the frame already drawn */
    draw_achievement_splash();
    draw_corner_popup();
}

static bool unlock_screen_pending(void) { return g_reveal.count != 0u; }

/* TopCont/Step_2.gml: only once there is no player: game over, or back at the menu. */
static bool unlock_screen_active(void)
{
    return g_reveal.count && !g_loading_frames && !g_char_select_mode &&
        (death_screen() || !g_start_mode_confirmed);
}

static unsigned unlock_screen_ticks(void)
{
    if (!g_reveal.ms) g_reveal.ms = osGetTime();
    return (unsigned)((osGetTime() - g_reveal.ms) / 33u);
}

static void unlock_screen_input(u32 down)
{
    if (unlock_screen_ticks() < 20u || !(down & (KEY_A | KEY_TOUCH))) return;
    --g_reveal.count;
    memmove(g_reveal.race, g_reveal.race + 1, g_reveal.count);
    memmove(g_reveal.skin, g_reveal.skin + 1, g_reveal.count);
    g_reveal.ms = 0u;
    g_reveal.spoke = false;
    ui_sound(NT_SND_sndClick);
}

/* UnlockScreen/Other_10.gml. */
static void render_unlock_screen(void)
{
    /* sprBigPortrait, odd subimages: blank columns on the left and rows below each B portrait. */
    static const uint8_t cut[12][2] = {{21u, 1u}, {20u, 0u}, {29u, 5u}, {35u, 3u}, {28u, 0u}, {6u, 16u}, {13u, 3u}, {24u, 0u}, {20u, 8u}, {30u, 4u}, {10u, 0u}, {16u, 0u}};
    const unsigned ticks = unlock_screen_ticks();
    const unsigned race = g_reveal.race[0], skin = g_reveal.skin[0];
    const float addy = ticks < 2u ? 0.0f : (ticks < 4u ? (float)(ticks - 1u) : 2.0f);
    const unsigned splat = ticks < 3u ? ticks : 3u;
    char name[48];
    C2D_Sprite sprite;
    if (!g_reveal.spoke) {
        g_reveal.spoke = true;
        nt_sfx_push(&g_game.sfx, NT_SND_sndCharUnlock, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        nt_sfx_push(&g_game.sfx, nt_game_mutant_sound((uint8_t)race, NT_MUTANT_CNFM),
            NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
    }
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    g_spiral_lite = true;
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    g_spiral_lite = false;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.5f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 153));
    if (splat > 1u && g_charselect_sheet) { /* sprBigPortrait at centre - 60, origin 40,243 */
        const size_t frame = race >= NT_RACE_SKELETON
            ? (size_t)nt_charselect_atlas.hidden_frame + race - NT_RACE_SKELETON
            : (skin && g_skin_sheet ? (size_t)race - 1u
                                    : (size_t)nt_charselect_atlas.portrait_frame + race - 1u);
        C2D_SpriteSheet sheet = skin && race < NT_RACE_SKELETON && g_skin_sheet
            ? g_skin_sheet : g_charselect_sheet;
        if (frame < C2D_SpriteSheetCount(sheet)) {
            C2D_SpriteFromSheet(&sprite, sheet, frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.0f, 1.0f);
                /* B portraits are packed trimmed: put back what was cut at the left and below. */
                const bool trimmed = sheet == g_skin_sheet && race >= 1u && race <= 12u;
                C2D_SpriteSetPos(&sprite, 100.0f + (trimmed ? (float)cut[race - 1u][0] : 0.0f),
                    187.0f + addy - (trimmed ? (float)cut[race - 1u][1] : 0.0f));
                C2D_SpriteSetDepth(&sprite, 0.6f);
                C2D_DrawSprite(&sprite);
            }
        }
    }
    C2D_DrawRectSolid(0.0f, 0.0f, 0.7f, 400.0f, 32.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 208.0f, 0.7f, 400.0f, 32.0f, C2D_Color32(0, 0, 0, 255));
    if (g_mutation_sheet && nt_mutation_atlas.mutation_splat_count > splat) {
        C2D_SpriteFromSheet(&sprite, g_mutation_sheet, nt_mutation_atlas.mutation_splat_frame + splat);
        if (sprite.image.subtex) {
            C2D_SpriteSetCenter(&sprite, 0.48f, 1.0f);
            C2D_SpriteSetPos(&sprite, 200.0f, 220.0f);
            C2D_SpriteSetDepth(&sprite, 0.75f);
            C2D_DrawSprite(&sprite);
        }
    }
    if (addy > 0.0f) {
        snprintf(name, sizeof(name), "%s%s", stats_race_name(race), skin ? " B" : "");
        if (race == NT_RACE_SKELETON) snprintf(name, sizeof(name), "SKELETON");
        if (race == NT_RACE_FROG) snprintf(name, sizeof(name), "FROG");
        draw_big_text(200.0f, 156.0f - addy, name, BIG_WHITE);
    }
    if (addy > 1.0f) draw_ui_sprite(UI_UNLOCKED_TEXT, 200.0f, 195.0f - addy, 0.97f, 1.0f);
}

/* The CONTINUE button goes on the touch screen, where it can be pressed. */
static void render_unlock_bottom(void)
{
    const unsigned ticks = unlock_screen_ticks();
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    if (ticks < 20u) return;
    draw_menu_splat(160.0f, 120.0f);
    draw_big_text(160.0f, 120.0f - (ticks < 22u ? 2.0f : 0.0f),
        text_column() == 1u ? "CONTINUAR" : "CONTINUE", BIG_WHITE);
}

/* Co-op: each player's bar in their own colour. */
static void draw_health_fill(const C2D_Sprite *fill, unsigned seat)
{
    const u32 color = seat_color(seat);
    if (color == C2D_Color32(252, 56, 0, 255)) { /* the original red bar, as drawn */
        C2D_DrawSprite(fill);
        return;
    }
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, color, 1.0f);
    C2D_DrawSpriteTinted(fill, &tint);
}

/* Co-op: the other player's health, top right of the bottom screen. The guest's HUD draws with the partner
   swapped in, so the other player is whoever is not in turn. */
static void draw_other_health(const NtAreaAtlas *atlas, size_t sheet_count, float x, float y, float s)
{
    const unsigned other = 1u - coop_seat();
    const bool swapped = g_game.partner_in_turn != 0u;
    const NtEntity *pl;
    int hp, max_hp;
    char text[24];
    nt_game_draw_swap_partner(&g_game, !swapped);
    pl = nt_game_player(&g_game);
    hp = (pl && pl->hp > 0) ? (int)pl->hp : 0;
    max_hp = g_game.player_max_hp > 0.0f ? (int)g_game.player_max_hp : 8;
    nt_game_draw_swap_partner(&g_game, swapped);
    if (nt_game_player_is_ghost(&g_game, other)) { /* down: the revive clock */
        draw_faint_bar(x, y, 88.0f * s, 14.0f * s, other);
        return;
    }
    if (atlas && g_sheet && atlas->health_bar_count && atlas->health_bar_frame < sheet_count) {
        C2D_Sprite bar;
        C2D_SpriteFromSheet(&bar, g_sheet, atlas->health_bar_frame);
        if (bar.image.subtex) {
            C2D_SpriteSetPos(&bar, x, y);
            C2D_SpriteSetScale(&bar, s, s);
            C2D_DrawSprite(&bar);
        }
    } else {
        C2D_DrawRectSolid(x, y, 0.1f, 88.0f * s, 14.0f * s, C2D_Color32(30, 15, 20, 255));
    }
    if (hp > 0 && atlas && g_sheet && atlas->health_fill_count >= 3u &&
        (size_t)atlas->health_fill_frame + 2u < sheet_count) {
        C2D_Sprite fill;
        C2D_SpriteFromSheet(&fill, g_sheet, atlas->health_fill_frame + 1u);
        if (fill.image.subtex && fill.image.subtex->width) {
            C2D_SpriteSetPos(&fill, x + 2.0f * s, y + 3.0f * s);
            C2D_SpriteSetScale(&fill, 84.0f * s * (float)(hp > max_hp ? max_hp : hp) /
                ((float)max_hp * (float)fill.image.subtex->width), s);
            draw_health_fill(&fill, other);
        }
    }
    if (g_font_sheet) {
        snprintf(text, sizeof(text), "P%u %d/%d", other + 1u, hp, max_hp);
        draw_nt_font_text(floorf(x + 44.0f * s - nt_font_measure_width(1.0f, text) * 0.5f), y + 3.5f * s, 1.0f,
            text, C2D_Color32(255, 255, 255, 255));
    }
}

static void render_hud_local(unsigned fps)
{
    static char buffer[1024];
    C2D_Text text;
    const NtAreaParams *params = current_area_params();
    const NtWeaponData *weapon = nt_game_current_weapon(&g_game);
    const NtEntity *player = nt_game_player(&g_game);
    if (unlock_screen_active()) {
        render_unlock_bottom();
        return;
    }
    if (g_start_mode_confirmed && (g_epilogue_loading || g_game.win_state == NT_WIN_DONE)) {
        C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(g_bottom);
        return;
    }
    if (g_game.win_state >= NT_WIN_CREDITS && g_game.win_state <= NT_WIN_EPILOGUE_LOAD &&
        g_start_mode_confirmed) {
        render_credits_bottom();
        return;
    }
    /* LevCont/Draw_64.gml keeps the HUD, without the weapons, over the level-up screen. */
    const bool levelup = g_game.mutation_screen_active || g_game.crown_screen_active;
    if (!levelup) {
    if (death_screen()) {
        render_death_bottom();
        return;
    }
    if (g_paused && g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
        render_pause_bottom();
        return;
    }
    if (g_rk.phase != RK_OFF && title_menu_active() && !g_title_settings) {
        render_rank_bottom();
        return;
    }
    if (g_coop_menu != COOP_OFF && title_menu_active() && !g_title_settings) {
        C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(g_bottom);
        render_coop_bottom();
        return;
    }
    if (g_mode_menu && title_menu_active() && !g_title_settings) {
        C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(g_bottom);
        render_mode_bottom();
        return;
    }
    if (g_stats_open && title_menu_active()) {
        if (g_achievements_open) render_achievements_bottom();
        else render_stats_bottom();
        return;
    }
    if (g_title_credits || (title_menu_active() && !g_title_settings)) {
        render_title_bottom();
        return;
    }
    if (title_menu_active()) {
        render_pause_bottom();
        return;
    }
    if (!g_language_confirmed) {
        C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(g_bottom);
        draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
        (void)draw_centered_text(160.0f, 30.0f,
            nt_language_get(g_language, NT_TEXT_PICK_LANGUAGE), 300.0f,
            C2D_Color32(255, 240, 130, 255));
        draw_big_text(160.0f, 90.0f, "ESPAÑOL",
            g_language == NT_LANGUAGE_ES ? BIG_WHITE : BIG_GRAY);
        draw_big_text(160.0f, 140.0f, "ENGLISH",
            g_language != NT_LANGUAGE_ES ? BIG_WHITE : BIG_GRAY);
        (void)draw_centered_text(160.0f, 200.0f,
            nt_language_get(g_language, NT_TEXT_SELECTOR_HINT), 300.0f,
            C2D_Color32(235, 242, 250, 255));
        return;
    }
    if (g_char_select_mode) {
        render_char_select_bottom();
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
    if (g_debug_map_mode) {
        const NtBossData *dbg_bd = g_debug_bosses_mode ? nt_boss_by_id(g_debug_boss_cursor) : NULL;
        const NtSecretEventDef *dbg_ev = g_debug_events_mode ? nt_secret_event_by_kind(g_debug_event_cursor) : NULL;
        const char *name = g_debug_events_mode ?
            (dbg_ev ? (g_language != NT_LANGUAGE_ES ? dbg_ev->name_en : dbg_ev->name_es) : "EVENT") :
            g_debug_bosses_mode ?
            (dbg_bd ? (g_language != NT_LANGUAGE_ES ? dbg_bd->name_en : dbg_bd->name_es) : "BOSS") :
            g_debug_weapons_mode ?
            weapon_room_label(g_debug_weapon_class, g_language != NT_LANGUAGE_ES) :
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
            if (nt_game_format_event_debug_indicator(&g_game, g_language != NT_LANGUAGE_ES,
                    ind, sizeof(ind)) > 0u) {
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&text, g_text_buffer, ind);
                C2D_DrawText(&text, C2D_WithColor, 6, 66, 0.1f, 0.36f, 0.36f,
                    C2D_Color32(150, 255, 190, 255));
            }
        } else if (g_debug_bosses_mode) {
            char ind[80];
            if (nt_game_format_boss_debug_indicator(&g_game, g_language != NT_LANGUAGE_ES,
                    ind, sizeof(ind)) > 0u) {
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&text, g_text_buffer, ind);
                C2D_DrawText(&text, C2D_WithColor, 6, 66, 0.1f, 0.38f, 0.38f,
                    C2D_Color32(255, 165, 140, 255));
            }
        } else if (g_debug_weapons_mode) {
            char ind[80];
            if (nt_game_format_weapon_debug_indicator(&g_game, g_language != NT_LANGUAGE_ES,
                    ind, sizeof(ind)) > 0u) {
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&text, g_text_buffer, ind);
                C2D_DrawText(&text, C2D_WithColor, 6, 66, 0.1f, 0.38f, 0.38f,
                    C2D_Color32(140, 240, 255, 255));
            }
        } else if (!g_debug_props_mode) {
            char ind[64];
            if (nt_game_format_debug_indicator(&g_game, g_language != NT_LANGUAGE_ES,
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
    }
    (void)fps; (void)params; (void)buffer; (void)player; (void)text;
    C2D_TargetClear(g_bottom, levelup ? C2D_Color32(0, 0, 0, 255) : C2D_Color32(18, 27, 38, 255));
    C2D_SceneBegin(g_bottom);
    if (levelup) draw_spiral(&g_levelup_spiral, current_area_id(), 160.0f, 120.0f, false);
    else draw_side_art();
    /* 1. Top-left corner: Larger HP bar (text centered in fntM1) + Larger Rad Flask right next to it! */
    {
        const NtAreaAtlas *atlas = g_sheet_area >= 0 ? nt_area_atlas_find(g_sheet_area) : NULL;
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
                    if (g_game.active_player_count > 1u && !hurt) draw_health_fill(&fill, coop_seat());
                    else C2D_DrawSprite(&fill);
                }
            }
        }
        {
            const NtPlayerState *bs = nt_game_player_state(&g_game, 0u);
            if (bs && bs->headless) { /* scrDrawPlayerHUD: sprBleedHUD in c_gray, emptying over the 150 ticks */
                const float left = bs->bleed_ticks < 150u ? 1.0f - (float)bs->bleed_ticks / 150.0f : 0.0f;
                C2D_DrawRectSolid(hx + 2.0f * hs, hy + 3.0f * hs, 0.0f, 84.0f * hs * left, 8.0f * hs,
                    C2D_Color32(112, 112, 112, 255));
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
        if (g_game.player_race_id == NT_RACE_ROGUE && g_ui_sheet) {
            const NtPlayerState *ps = nt_game_player_state(&g_game, 0u);
            if (ps && ps->rogue_ammo_max) {
                const bool super = nt_game_has_ultra(&g_game, NT_RACE_ROGUE, 1u);
                const unsigned last = super ? 6u : 3u;
                unsigned step = ps->rogue_ammo ? last * ps->rogue_ammo / ps->rogue_ammo_max : 0u;
                size_t frame;
                if (ps->rogue_ammo && !step) step = 1u;
                if (step > last) step = last;
                frame = (super ? UI_ROGUE_HUD_TB : UI_ROGUE_HUD) + step;
                if (frame < C2D_SpriteSheetCount(g_ui_sheet)) {
                    C2D_Sprite charges; /* right of the rad flask */
                    C2D_SpriteFromSheet(&charges, g_ui_sheet, frame);
                    if (charges.image.subtex) {
                        C2D_SpriteSetPos(&charges, hx + 88.0f * hs + 36.0f, hy);
                        C2D_SpriteSetScale(&charges, hs, hs);
                        C2D_DrawSprite(&charges);
                    }
                }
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
                    C2D_SpriteSetPos(&esp, rx - rs, ry - rs); /* 1 px rim around the flask */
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
                    C2D_SpriteSetPos(&esp, rx + 7.0f * rs, ry + 12.0f * rs);
                    C2D_SpriteSetScale(&esp, rs, rs);
                    C2D_DrawSprite(&esp);
                }
            } else {
                char lv_str[8];
                snprintf(lv_str, sizeof(lv_str), "%u", (unsigned)g_game.level);
                if (g_font_sheet) {
                    /* scrDrawPlayerHUD.gml: centred at (7, 12) of the flask, at its own pixel size. */
                    const float lw = nt_font_measure_width(rs, lv_str);
                    draw_nt_font_text(rx + 7.0f * rs - lw * 0.5f, ry + 8.5f * rs, rs, lv_str,
                        C2D_Color32(255, 255, 255, 255));
                }
            }
        }
    }
    const bool duo = g_game.active_player_count > 1u;
    const float mut_top = duo ? 30.0f : 6.0f; /* co-op: the other player's health sits above the mutations */
    if (duo) {
        const NtAreaAtlas *atlas = g_sheet_area >= 0 ? nt_area_atlas_find(g_sheet_area) : NULL;
        draw_other_health(atlas, g_sheet ? C2D_SpriteSheetCount(g_sheet) : 0u, 314.0f - 88.0f * 1.2f, 7.0f, 1.2f);
    }
    /* 2. Directly below HP bar: GML 1:1 Weapon silhouettes + reload sweep inside silhouette! */
    if (g_weapon_sheet && !levelup) {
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
            uint8_t mid = g_game.mutation_order[mi];
            bool patience_mark = false;
            /* scrDrawMiscHUD: Patience shows the skill picked with it, plus its small mark. */
            if (g_game.patience_skill) {
                if (mid == g_game.patience_skill) continue;
                if (mid == NT_MUT_PATIENCE) { mid = g_game.patience_skill; patience_mark = true; }
            }
            if (mid > 0u && mid < nt_mutation_atlas.skill_icon_hud_count &&
                (unsigned)(nt_mutation_atlas.skill_icon_hud_frame + mid) < C2D_SpriteSheetCount(g_mutation_sheet)) {
                C2D_Sprite msp;
                const unsigned row = col_idx / 5u;
                const unsigned col = col_idx % 5u;
                C2D_SpriteFromSheet(&msp, g_mutation_sheet, nt_mutation_atlas.skill_icon_hud_frame + mid);
                if (msp.image.subtex) {
                    C2D_SpriteSetPos(&msp, 314.0f - (float)(col + 1u) * step, mut_top + (float)row * step);
                    C2D_SpriteSetScale(&msp, icon_sc, icon_sc);
                    C2D_DrawSprite(&msp);
                    if (patience_mark && nt_mutation_atlas.patience_icon_hud_count &&
                        nt_mutation_atlas.patience_icon_hud_frame < C2D_SpriteSheetCount(g_mutation_sheet)) {
                        C2D_Sprite mark;
                        C2D_SpriteFromSheet(&mark, g_mutation_sheet,
                            nt_mutation_atlas.patience_icon_hud_frame);
                        if (mark.image.subtex) {
                            /* Skill icon origin 8,8; sprPatienceIconHUD origin -1,-1. */
                            C2D_SpriteSetPos(&mark, msp.params.pos.x + 9.0f * icon_sc,
                                msp.params.pos.y + 9.0f * icon_sc);
                            C2D_SpriteSetScale(&mark, icon_sc, icon_sc);
                            C2D_DrawSprite(&mark);
                        }
                    }
                }
                ++col_idx;
            }
        }
        if (g_game.players[0].active && g_game.players[0].ultra_id_hook > 0u) {
            const unsigned frame = nt_mutation_atlas.eg_icon_hud_frame +
                (unsigned)g_game.player_race_id * 3u + g_game.players[0].ultra_id_hook - 1u;
            if (g_mutation_sheet && frame < C2D_SpriteSheetCount(g_mutation_sheet) &&
                frame < (unsigned)nt_mutation_atlas.eg_icon_hud_frame + nt_mutation_atlas.eg_icon_hud_count) {
                C2D_Sprite usp;
                const unsigned row = col_idx / 5u;
                const unsigned col = col_idx % 5u;
                C2D_SpriteFromSheet(&usp, g_mutation_sheet, frame);
                if (usp.image.subtex) {
                    C2D_SpriteSetPos(&usp, 314.0f - (float)(col + 1u) * step, mut_top + (float)row * step);
                    C2D_SpriteSetScale(&usp, icon_sc, icon_sc);
                    C2D_DrawSprite(&usp);
                }
            }
        }
    }
    /* 4. Bottom-center: Larger 5 ammo icons + counts in game font (fntM1) */
    {
        const NtAreaAtlas *atlas = g_sheet_area >= 0 ? nt_area_atlas_find(g_sheet_area) : NULL;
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
    if (nt_game_player_is_ghost(&g_game, coop_seat())) /* down: the health bar becomes the revive clock */
        draw_faint_bar(6.0f, 8.0f, 88.0f * 1.65f, 14.0f * 1.65f, coop_seat());
    if (levelup) render_mutation_select_bottom();
    else draw_touch_weapon_card();
}

/* Co-op: each console shows its own player's HUD (health, weapons, ammo). The guest's player is the partner, so the
   partner's state is swapped in only while the HUD draws, like the GML's `scrDrawPlayerHUD(_player)` for the local index. */
static void render_hud(unsigned fps)
{
    const bool guest = g_coop_link && g_game.active_player_count > 1u && g_coop_role == NT_COOP_ROLE_GUEST;
    if (guest) nt_game_draw_swap_partner(&g_game, true);
    render_hud_local(fps);
    if (guest) nt_game_draw_swap_partner(&g_game, false);
    if (g_coop_link && nt_link_away()) { /* the run waits for the player who dropped */
        draw_banner(320.0f, 100.0f, g_language != NT_LANGUAGE_ES ? "RECONNECTING..." : "RECONECTANDO...");
    }
}

/* Ticks MusCont at 30 Hz (menus included) and drains the game's sound queue. */
static void update_audio(u64 elapsed)
{
    static bool was_menu = true, was_loading;
    NtMusicInput input;
    unsigned ticks = 0u;
    size_t i;
    memset(&input, 0, sizeof(input));
    if (!g_language_confirmed || !g_start_mode_confirmed || g_gallery_mode || g_char_select_mode)
        input.scene = NT_MUSIC_SCENE_MENU;
    else
        input.scene = g_game.win_state >= NT_WIN_CREDITS ? NT_MUSIC_SCENE_CREDITS :
            g_game.game_over ? NT_MUSIC_SCENE_GAMEOVER : NT_MUSIC_SCENE_GAME;
    input.area = (int16_t)current_area_id();
    input.rogue = g_game.player_race_id == NT_RACE_ROGUE ? 1u : 0u;
    input.ducked = (g_paused || (g_coop_link && g_coop.peer_paused) || g_loading_frames || g_game.mutation_screen_active) ? 1u : 0u;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *b = &g_game.boss_storage[i];
        if (!g_game.boss_used[i] || !b->active || b->dead || b->sleeping) continue;
        if (b->boss_id == NT_BOSS_VAN || (b->boss_id == NT_BOSS_NOTHING && !g_game.throne_active)) continue;
        input.boss_alive = 1u;
    }
    /* Menu confirm click, and the portal loop never survives a room change. */
    if (was_menu && input.scene == NT_MUSIC_SCENE_GAME)
        nt_sfx_push(&g_game.sfx, NT_SND_sndClick, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
    if (!was_menu && input.scene == NT_MUSIC_SCENE_MENU) nt3ds_audio_stop_sfx();
    if (g_loading_frames && !was_loading) {
        nt_sfx_push(&g_game.sfx, NT_SND_sndPortalLoop, NT_SFX_STOP, 0.0f, 1.0f, 0.0f);
        nt_sfx_push(&g_game.sfx, NT_SND_sndCarLoop, NT_SFX_STOP, 0.0f, 1.0f, 0.0f);
    }
    was_menu = input.scene == NT_MUSIC_SCENE_MENU;
    was_loading = g_loading_frames != 0u;
    g_audio_tick_accum += elapsed;
    while (g_audio_tick_accum >= LOGIC_TICK_TICKS && ticks < 5u) {
        nt_music_step(&g_music, &input, &g_game.sfx);
        g_audio_tick_accum -= LOGIC_TICK_TICKS;
        ++ticks;
    }
    if (ticks == 5u) g_audio_tick_accum = 0u; /* after a long stall do not replay missed ticks */
    nt3ds_audio_update(&g_game.sfx, &g_music, ticks);
}

static void ui_sound(uint16_t id)
{
    nt_sfx_push(&g_game.sfx, id, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
}

/* Hito 12 co-op. The partner's mutant for the run in progress (0: one player). Until the network layer feeds it,
   a debug file (sdmc:/3ds/NuclearThrone3DS/nt3ds_coop_debug.txt, one number: the partner's race) starts a scripted partner. */
static uint8_t g_coop_partner_race;

static uint8_t coop_debug_partner_race(void)
{
    unsigned race = 0u;
    FILE *fp = fopen(NT3DS_DIR "/nt3ds_coop_debug.txt", "r");
    if (!fp) return 0u;
    if (fscanf(fp, "%u", &race) != 1 || race < 1u || race > 12u) race = 0u;
    fclose(fp);
    return (uint8_t)race;
}

/* A new run with this character (character select and the pause RETRY corner). */
static void start_run(uint8_t race_id)
{
    stats_end(false, false); /* a run left behind (retry, menu) keeps its time and kills */
    g_seed = g_rank_run ? g_rank_seed : next_random_seed(); /* daily/weekly: the server's seed */
    if (g_coop_link) { g_seed = g_coop_hello.seed; race_id = g_coop_hello.host_race; } /* both consoles start the same run */
    nt_game_init(&g_game, g_seed);
    g_game.debug_run_godmode = g_debug_run_mode ? 1u : 0u;
    if (g_loadout_weapon == GOLDEN_FROG_PISTOL) race_id = NT_RACE_FROG; /* PlayerInstance.gml:278 */
    nt_game_set_character(&g_game, race_id);
    nt_game_set_loadout(&g_game, g_loadout_crown, g_loadout_weapon);
    if (g_rank_run && g_rank_kind == NT_RANK_WEEKLY && g_rank_weekly_weapon)
        nt_game_set_start_weapon(&g_game, g_rank_weekly_weapon);
    if (g_hard_pick) nt_game_set_hardmode(&g_game, true);
    g_coop_partner_race = g_rank_run ? 0u : coop_debug_partner_race(); /* co-op never runs a daily or weekly */
    if (g_coop_link) g_coop_partner_race = g_coop_hello.guest_race;
    if (g_coop_partner_race == g_game.player_race_id) g_coop_partner_race = (uint8_t)(g_coop_partner_race % 12u + 1u);
    if (g_coop_partner_race && !nt_game_enable_second_player(&g_game, g_coop_partner_race)) g_coop_partner_race = 0u;
    if (g_coop_link) nt_game_set_coop_ultra_mode(&g_game, g_coop_hello.ultra_mode); /* the room setting, same on both consoles */
    g_coop_partner_skin = g_coop_partner_race ? g_skin[g_coop_partner_race - 1u] : 0u;
    if (g_coop_link) g_coop_partner_skin = g_coop_hello.guest_skin;
    if (!g_debug_run_mode && !g_coop_link) { /* co-op: nothing from one console's profile enters the run */
        g_game.proto_wep = g_profile.proto_weapon;
        g_game.proto_curse = g_profile.proto_cursed;
    }
    g_run_skin = race_id >= 1u && race_id <= 12u ? g_skin[race_id - 1u] : 0u;
    if (g_rank_run && g_rank_kind == NT_RANK_WEEKLY) g_run_skin = g_rank_skin;
    if (g_coop_link) g_run_skin = g_coop_hello.host_skin;
    g_route.count = 0u;
    g_route.last_ticks = 0u;
    memset(&g_tutorial, 0, sizeof(g_tutorial));
    if (g_settings.percent[NT_SETTING_TUTORIAL] && !g_coop_link && !g_rank_run && !g_debug_run_mode && !g_hard_pick)
        nt_tutorial_start(&g_tutorial);
    reset_run_to_desert_l0();
    if (g_hard_pick) g_loops = 1u; /* GameCont/Create_0.gml: Hard Mode starts on loop 1 */
    if (!g_tutorial.active) stats_begin(race_id, g_hard_pick); /* the lesson is not a run */
    rank_mark_started();
    unlock_level_start(false);
    /* scrRunStart.gml:39; queued after nt_game_init so it is not wiped. */
    nt_sfx_push(&g_game.sfx, nt_game_mutant_sound(g_game.player_race_id, NT_MUTANT_CNFM),
        NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
}

static void on_apt_event(APT_HookType type, void *unused)
{
    (void)unused;
    if (type == APTHOOK_ONSLEEP || type == APTHOOK_ONSUSPEND) {
        g_was_suspended = true;
        nt3ds_cpp_suspend(); /* no-op without the Old 3DS driver running */
    } else if (type == APTHOOK_ONWAKEUP || type == APTHOOK_ONRESTORE) {
        nt3ds_cpp_resume();
    }
}
