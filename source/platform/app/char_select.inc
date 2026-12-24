/* Character select screens.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

/* Name and health bar colour of each co-op seat. */
static u32 seat_color(unsigned seat)
{
    const unsigned mine = g_coop_role == NT_COOP_ROLE_GUEST ? 1u : 0u;
    const uint32_t rgb = nt_coop_color(seat == mine ? g_settings.percent[NT_SETTING_COOP_COLOR]
        : g_coop_partner_color, seat);
    return C2D_Color32((rgb >> 16) & 255u, (rgb >> 8) & 255u, rgb & 255u, 255);
}

/* The host is player 1 and the guest player 2, also before the run exists. */
static unsigned coop_seat_lobby(void) { return g_coop_role == NT_COOP_ROLE_GUEST ? 1u : 0u; }

static void render_char_select_top(void)
{
    const NtPlayableCharacter *ch = &nt_playable_characters[camp_shown_index()];
    const unsigned race = ch->race_id;
    const u64 since = osGetTime() - g_camp_pick_ms;
    /* Menu/Other_11: the portrait slides in from the left and overshoots by 2 px. */
    const float slide = since < 33u ? -180.0f : since < 66u ? -90.0f : since < 99u ? 2.0f : 0.0f;
    uint8_t r = 0u, g = 0u, b = 0u;
    nt_world_area_bg_color(0, &r, &g, &b);
    r = (uint8_t)((r & 0xF8u) | (r >> 5)); /* as the rgba5551 wall textures show it */
    g = (uint8_t)((g & 0xF8u) | (g >> 5));
    b = (uint8_t)((b & 0xF8u) | (b >> 5));
    C2D_TargetClear(g_top, C2D_Color32(r, g, b, 255));
    C2D_SceneBegin(g_top);
    draw_campfire_view(false);
    draw_corner_portrait(race, slide, 0.92f);
    /* scrCampfireMenuDraw: sprCharSplat at its own size, in the bottom left corner */
    draw_brush(SELECT_SPLAT, 0.0f, 240.0f - 64.0f, 1.0f, 1.0f, 0.94f);
    draw_big_text(12.0f + nt_bigfont_width(ch->name, NT_BIGFONT_SCALE) * 0.5f, 188.0f,
        ch->name, g_coop_pending ? seat_color(coop_seat_lobby()) : BIG_WHITE);
    if (race >= 1u && race <= 12u) {
        const float fit = g_coop_pending ? 188.0f : 384.0f; /* co-op: the other player's text takes the right half */
        draw_fit_line(12.0f, 210.0f, tr((NtStr)(NT_STR_PASSIVE_1 + race - 1u)), BIG_WHITE, fit);
        draw_fit_line(12.0f, 224.0f, tr((NtStr)(NT_STR_ACTIVE_1 + race - 1u)), BIG_WHITE, fit);
    }
    if (g_coop_pending) {
        const char *ready = g_language != NT_LANGUAGE_ES ? "READY" : "LISTO";
        if (g_coop_locked) draw_fit_line(12.0f, 172.0f, ready, BIG_WHITE, 120.0f);
        if (g_coop_partner_race >= 1u && g_coop_partner_race <= 12u) {
            const unsigned pr = g_coop_partner_race;
            const NtPlayableCharacter *pc = NULL;
            size_t k;
            for (k = 0u; k < nt_playable_character_count; ++k)
                if (nt_playable_characters[k].race_id == pr) pc = &nt_playable_characters[k];
            if (pc) {
                const char *passive = tr((NtStr)(NT_STR_PASSIVE_1 + pr - 1u));
                const char *active = tr((NtStr)(NT_STR_ACTIVE_1 + pr - 1u));
                const float pw = nt_font_measure_width(1.0f, passive), aw = nt_font_measure_width(1.0f, active);
                g_portrait_mirror = true;
                g_portrait_skin_override = (int)g_coop_partner_skin;
                /* the same slide-in as one's own, mirrored, each time the other player moves to another mutant */
                static unsigned shown;
                static u64 shown_ms;
                const u64 now = osGetTime();
                if (shown != pr) { shown = pr; shown_ms = now; }
                const u64 age = now - shown_ms;
                draw_corner_portrait(pr, age < 33u ? -180.0f : age < 66u ? -90.0f : age < 99u ? 2.0f : 0.0f, 0.92f);
                g_portrait_mirror = false;
                g_portrait_skin_override = -1;
                draw_brush(SELECT_SPLAT, 400.0f, 240.0f - 64.0f, -1.0f, 1.0f, 0.94f);
                draw_big_text(400.0f - 12.0f - nt_bigfont_width(pc->name, NT_BIGFONT_SCALE) * 0.5f, 188.0f, pc->name, seat_color(1u - coop_seat_lobby()));
                draw_fit_line(400.0f - 12.0f - (pw > 188.0f ? 188.0f : pw), 210.0f, passive, BIG_WHITE, 188.0f);
                draw_fit_line(400.0f - 12.0f - (aw > 188.0f ? 188.0f : aw), 224.0f, active, BIG_WHITE, 188.0f);
                if (g_coop_partner_locked) {
                    const float rw = nt_font_measure_width(1.0f, ready);
                    draw_fit_line(400.0f - 12.0f - rw, 172.0f, ready, BIG_WHITE, 120.0f);
                }
            }
        }
    }
    if (rank_weekly_locked()) draw_rank_weekly_top();
}

/* Golden weapons offered as the starting weapon, by position; 0 is the mutant's own. */
static uint16_t loadout_weapon_at(unsigned position)
{
    size_t i;
    for (i = 0u; position && i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].is_golden && !--position) return nt_arsenal_weapons[i].id;
    return 0u;
}

/* The menu plays the weapon's own swap sound; the golden ones share sndMenuGoldwep. */
static uint16_t own_weapon_swap_sound(void)
{
    const NtPlayableCharacter *who = &nt_playable_characters[g_selected_char_index % nt_playable_character_count];
    const NtWeaponSound *sound = nt_weapon_sound(who->starter_weapon_id);
    return sound ? sound->swap : NT_SND_sndSwapPistol;
}

static void loadout_step_weapon(int direction)
{
    unsigned count = 0u, position = 0u;
    size_t i;
    for (i = 0u; i < nt_arsenal_weapon_count; ++i) {
        if (!nt_arsenal_weapons[i].is_golden) continue;
        if (nt_arsenal_weapons[i].id == g_loadout_golden) position = count;
        ++count;
    }
    if (!count || !g_debug_run_mode) return; /* one stored golden weapon per mutant */
    position = (position + (direction > 0 ? 1u : count - 1u)) % count;
    g_loadout_golden = g_loadout_weapon = loadout_weapon_at(position + 1u);
    ui_sound(NT_SND_sndMenuGoldwep);
}

/* Debug Run has everything; otherwise the profile decides. */
static unsigned selected_race(void)
{
    return nt_playable_characters[g_selected_char_index % nt_playable_character_count].race_id;
}

static bool race_open(unsigned race)
{
    return g_debug_run_mode || nt_unlock_has_race(&g_profile, race);
}

/* CharSelect/Mouse_4: a locked slot only plays sndNoSelect, so the selected mutant, its portrait, its
   name and the camera stay on the last one that could be picked. */
static size_t camp_shown_index(void)
{
    static size_t shown;
    const size_t index = g_selected_char_index % nt_playable_character_count;
    /* The weekly hands you its mutant whether or not you own it. */
    if (rank_weekly_locked() || race_open(nt_playable_characters[index].race_id)) shown = index;
    return shown % nt_playable_character_count;
}

static bool skin_b_open(unsigned race)
{
    return g_debug_run_mode || nt_unlock_has_skin_b(&g_profile, race);
}

static bool crown_open(unsigned race, unsigned crown)
{
    return g_debug_run_mode || nt_unlock_has_crown(&g_profile, race, crown);
}

/* The loadout is per mutant: drop what this one does not own. */
static void apply_loadout(void)
{
    const unsigned race = selected_race();
    uint8_t *skin = &g_skin[g_selected_char_index % 12u];
    if (!g_debug_run_mode) {
        *skin = g_profile.skin_pick[race - 1u];
        g_loadout_golden = g_profile.gold[race - 1u];
        if (g_loadout_weapon) g_loadout_weapon = g_loadout_golden;
    } else if (!g_loadout_golden) g_loadout_golden = 39u;
    if (*skin && !skin_b_open(race)) *skin = 0u;
    if (!crown_open(race, g_loadout_crown)) g_loadout_crown = (uint8_t)NT_CROWN_NONE;
}

static void loadout_set_crown(unsigned id)
{
    if (id < NT_CROWN_NONE || id >= NT_CROWN_COUNT || id == g_loadout_crown ||
        !crown_open(selected_race(), id))
        return;
    g_loadout_crown = (uint8_t)id;
    ui_sound(NT_SND_sndMenuCrown);
}

/* Character select input. Returns true when the run must start. */
static bool char_select_input(u32 down, bool fire, const touchPosition *touch, bool *back)
{
    const float tx = (float)touch->px, ty = (float)touch->py;
    const bool tapped = (down & KEY_TOUCH) != 0;
    const unsigned before = (unsigned)g_selected_char_index;
    unsigned slot = before;
    bool play = false;
    const bool wk = rank_weekly_locked(); /* the weekly camp only shows what was assigned */
    *back = (down & KEY_B) != 0;
    const bool event = rank_event_camp(); /* daily and weekly: no crown or weapon menu */
    if (!event && ((down & KEY_X) || (tapped && tx >= CHAR_ARROW_X - 18.0f &&
        ty >= CHAR_ARROW_Y - 16.0f && ty < CHAR_BAR_Y))) {
        g_loadout_open = !g_loadout_open;
        g_loadout_open_ms = osGetTime();
        *back = false;
        ui_sound(NT_SND_sndClick);
        return false;
    }
    if (tapped && tx < 56.0f && ty < 52.0f) *back = true;
    if (g_loadout_open) {
        if (*back || (down & KEY_A)) { /* closes the panel, not the screen */
            *back = false;
            g_loadout_open = false;
            ui_sound(NT_SND_sndClick);
            return false;
        }
        if ((down & KEY_Y) || (tapped && tx >= SKIN_X - 19.0f && tx < SKIN_X + 19.0f &&
            ty >= SKIN_Y - 19.0f && ty < SKIN_Y + 57.0f)) {
            uint8_t *skin = &g_skin[g_selected_char_index % 12u];
            const uint8_t wanted = tapped ? (ty >= SKIN_Y + 19.0f) : !*skin;
            if (*skin != wanted && (!wanted || skin_b_open(selected_race()))) {
                if (!g_debug_run_mode) {
                    g_profile.skin_pick[selected_race() - 1u] = wanted;
                    g_profile_dirty = true;
                }
                *skin = wanted;
                ui_sound(wanted ? NT_SND_sndMenuBSkin : NT_SND_sndMenuASkin);
            }
        }
        if (g_coop_pending && g_coop_role == NT_COOP_ROLE_GUEST) return false; /* only the host picks crown and weapon */
        if (tapped && tx >= CROWN_COL_X - 20.0f && tx < CROWN_COL_X + 140.0f &&
            ty >= CROWN_ROW_Y - 19.0f && ty < CROWN_ROW_Y + 95.0f) {
            const unsigned col = (unsigned)((tx - CROWN_COL_X + 20.0f) / 40.0f);
            const unsigned row = (unsigned)((ty - CROWN_ROW_Y + 19.0f) / 38.0f);
            loadout_set_crown(2u + row * 4u + col);
        } else if (tapped && tx >= NONE_X - 20.0f && tx < NONE_X + 20.0f &&
            ty >= NONE_Y - 19.0f && ty < NONE_Y + 19.0f) {
            loadout_set_crown(NT_CROWN_NONE);
        } else if (tapped && ty >= WEAPON_Y - 18.0f && ty < WEAPON_Y + 18.0f &&
            tx >= WEAPON_X - 30.0f && tx < WEAPON_X + 100.0f) {
            if (tx < WEAPON_X + 25.0f) { /* the mutant's own */
                if (g_loadout_weapon) ui_sound(own_weapon_swap_sound());
                g_loadout_weapon = 0u;
            } else if (g_loadout_golden && g_loadout_weapon != g_loadout_golden) {
                g_loadout_weapon = g_loadout_golden;
                ui_sound(NT_SND_sndMenuGoldwep);
            } else {
                loadout_step_weapon(1); /* tap the golden one again for the next */
            }
        }
        if (down & KEY_DLEFT) loadout_set_crown(g_loadout_crown - 1u);
        else if (down & KEY_DRIGHT) loadout_set_crown(g_loadout_crown + 1u);
        else if (down & KEY_DUP) loadout_set_crown(g_loadout_crown <= 5u ?
            (unsigned)NT_CROWN_NONE : g_loadout_crown - 4u);
        else if (down & KEY_DDOWN) loadout_set_crown(g_loadout_crown == NT_CROWN_NONE ?
            2u : g_loadout_crown + 4u);
        if (down & KEY_L) loadout_step_weapon(-1);
        else if (down & KEY_R) loadout_step_weapon(1);
        return false;
    }
    if (*back) return false;
    /* D-pad or Circle Pad up/down: the other skin, without opening the panel. The weekly's skin is assigned. */
    if (!wk && (down & (KEY_DUP | KEY_DDOWN)) && race_open(selected_race())) {
        uint8_t *skin = &g_skin[g_selected_char_index % 12u];
        const uint8_t wanted = *skin ? 0u : 1u;
        if (!wanted || skin_b_open(selected_race())) {
            if (!g_debug_run_mode) {
                g_profile.skin_pick[selected_race() - 1u] = wanted;
                g_profile_dirty = true;
            }
            *skin = wanted;
            ui_sound(wanted ? NT_SND_sndMenuBSkin : NT_SND_sndMenuASkin);
        }
    }
    play = (fire && !tapped) || (down & KEY_A) != 0;
    if (tapped && ty >= CHAR_ROW_Y - 20.0f && tx < CHAR_SLOT_W * (float)CHAR_SLOTS) {
        slot = (unsigned)(tx / CHAR_SLOT_W);
        if (slot == before) play = true;
    }
    if (down & KEY_LEFT) slot = (slot + CHAR_SLOTS - 1u) % CHAR_SLOTS;
    else if (down & KEY_RIGHT) slot = (slot + 1u) % CHAR_SLOTS;
    if (wk) slot = before;
    if (slot != before && !play) {
        g_selected_char_index = slot;
        apply_loadout();
        ui_sound(NT_SND_sndHover);
        if (race_open(nt_playable_characters[slot % nt_playable_character_count].race_id))
            ui_sound(nt_game_mutant_sound(nt_playable_characters[
                slot % nt_playable_character_count].race_id, NT_MUTANT_SLCT));
        else
            ui_sound(NT_SND_sndNoSelect); /* the locked slot's own sound; the voice stays secret */
    }
    if (play && !wk && !race_open(selected_race())) { /* locked: the cause stays on screen */
        ui_sound(NT_SND_sndClick);
        play = false;
    }
    return play;
}

static void draw_brush(size_t frame, float x, float y, float sx, float sy, float depth)
{
    C2D_Sprite sprite;
    if (!g_select_sheet || frame >= C2D_SpriteSheetCount(g_select_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_select_sheet, frame);
    if (!sprite.image.subtex) return;
    if (sx < 0.0f) { /* mirrored: x is the right edge; flip about the centre, a negative width alone is culled */
        const float w = (float)sprite.image.subtex->width * -sx, h = (float)sprite.image.subtex->height * sy;
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, x - w * 0.5f, y + h * 0.5f);
    } else {
        C2D_SpriteSetPos(&sprite, x, y); /* top left corner */
    }
    C2D_SpriteSetScale(&sprite, sx, sy);
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

/* c_white for the chosen icon (raised one pixel), c_uigray for the rest. */
static void draw_pick(C2D_Sprite *sprite, float x, float y, float scale, bool chosen)
{
    C2D_ImageTint tint;
    if (!sprite->image.subtex) return;
    C2D_SpriteSetCenter(sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(sprite, x, y - (chosen ? 1.0f : 0.0f));
    C2D_SpriteSetScale(sprite, scale, scale);
    C2D_SpriteSetDepth(sprite, 0.93f);
    if (chosen) {
        C2D_DrawSprite(sprite);
    } else {
        C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), 0.55f);
        C2D_DrawSpriteTinted(sprite, &tint);
    }
}

static void draw_ui_pick(size_t frame, float x, float y, bool chosen)
{
    C2D_Sprite sprite;
    if (!g_ui_sheet || frame >= C2D_SpriteSheetCount(g_ui_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, frame);
    draw_pick(&sprite, x, y, 1.0f, chosen);
}

static const NtWeaponData *draw_weapon_pick(uint16_t id, float x, float y, bool chosen)
{
    const NtWeaponAtlasEntry *entry = nt_weapon_atlas_find_id(id);
    size_t i;
    for (i = 0u; i < sizeof(k_loadout_art); ++i)
        if (k_loadout_art[i] == id) break;
    if (i < sizeof(k_loadout_art)) {
        draw_ui_pick(UI_LOADOUT_WEAPONS + i, x, y, chosen);
    } else if (g_weapon_sheet && entry && entry->count &&
        entry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
        C2D_Sprite sprite; /* scrLoadoutDrawWeapon fallback: twice the size, tilted 30 deg */
        C2D_SpriteFromSheet(&sprite, g_weapon_sheet, entry->frame);
        if (sprite.image.subtex) C2D_SpriteSetRotationDegrees(&sprite, -30.0f);
        draw_pick(&sprite, x, y, 2.0f, chosen);
    }
    for (i = 0u; i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].id == id) return &nt_arsenal_weapons[i];
    return NULL;
}

/* The unlock text of a mutant (skin 0) or its B skin. */
static const NtUnlockText *unlock_text(unsigned race, unsigned skin)
{
    unsigned i;
    for (i = 0u; i < nt_unlock_text_count; ++i)
        if (nt_unlock_texts[i].race == race && nt_unlock_texts[i].skin == skin)
            return &nt_unlock_texts[i];
    return NULL;
}

static void draw_loadout_panel(void)
{
    const unsigned mutant = (unsigned)(g_selected_char_index % 12u);
    const uint16_t own = nt_playable_characters[g_selected_char_index %
        nt_playable_character_count].starter_weapon_id;
    const unsigned frame = (unsigned)((osGetTime() - g_loadout_open_ms) / 33u);
    const NtWeaponData *golden, *chosen;
    const NtCrownData *crown;
    unsigned id;
    /* scrCampfireMenuCreate: sprLoadoutOpen anchored bottom right, stretched over the panel */
    draw_brush(SELECT_OPEN + (frame < 4u ? frame : 4u), 320.0f - 256.0f * 1.22f,
        240.0f - 168.0f * 1.43f, 1.22f, 1.43f, 0.90f);
    if (frame < 2u) return;
    for (id = 0u; id < 2u; ++id) {
        if (id && !skin_b_open(selected_race()))
            draw_ui_pick(UI_LOCKED_SKINS + mutant, SKIN_X, SKIN_Y + 38.0f, false);
        else
            draw_ui_pick(UI_SKINS + mutant * 2u + id, SKIN_X, SKIN_Y + (float)id * 38.0f,
                id == g_skin[mutant]);
    }
    draw_ui_pick(UI_CROWNS + NT_CROWN_NONE, NONE_X, NONE_Y, g_loadout_crown == NT_CROWN_NONE);
    for (id = 2u; id < NT_CROWN_COUNT; ++id)
        draw_ui_pick(crown_open(selected_race(), id) ? UI_CROWNS + id : UI_LOCKED_CROWNS + id,
            CROWN_COL_X + (float)((id - 2u) % 4u) * 40.0f,
            CROWN_ROW_Y + (float)((id - 2u) / 4u) * 38.0f, id == g_loadout_crown);
    chosen = draw_weapon_pick(own, WEAPON_X, WEAPON_Y, g_loadout_weapon == 0u);
    golden = g_loadout_golden ?
        draw_weapon_pick(g_loadout_golden, WEAPON_X + 50.0f, WEAPON_Y, g_loadout_weapon != 0u) : NULL;
    if (g_loadout_weapon && golden) chosen = golden;
    if (chosen) {
        const char *name = nt_weapon_name(chosen->id, g_settings.percent[NT_SETTING_LANGUAGE]);
        draw_card_description(WEAPON_X + 25.0f, 227.0f, name ? name : chosen->name);
    }
    crown = nt_crown_by_id(g_loadout_crown);
    {
        const unsigned language = g_settings.percent[NT_SETTING_LANGUAGE];
        const char *title = nt_crown_text(g_loadout_crown, language, 0);
        const char *effect = nt_crown_text(g_loadout_crown, language, 1);
        if (!title && crown) title = crown->name_en;
        if (!effect && crown) effect = crown->desc_en;
        if (title) draw_card_description(210.0f, 4.0f, title);
        if (effect) draw_card_description(210.0f, 17.0f, effect);
    }
}

/* scrMenuDrawLoadout in an event run: no arrow and no panel, only the week's crown and weapon on their splat. */
static void draw_weekly_loadout(void)
{
    const float x = 322.0f - 60.0f, y = CHAR_BAR_Y + 2.0f - 15.0f;
    draw_brush(SELECT_LOADOUT_SPLAT, 322.0f - 109.0f, CHAR_BAR_Y + 2.0f - 69.0f, 1.0f, 1.0f, 0.90f);
    if (g_loadout_crown != NT_CROWN_NONE) draw_ui_pick(UI_CROWNS + g_loadout_crown, x, y - 25.0f, true);
    (void)draw_weapon_pick(rank_weekly_weapon(), x, y, true);
}

/* Back arrow, the continuation of the camp, and the icon bar (or the loadout panel). */
static void render_char_select_bottom(void)
{
    const unsigned picked = (unsigned)g_selected_char_index;
    uint8_t r = 0u, g = 0u, b = 0u;
    unsigned slot;
    nt_world_area_bg_color(0, &r, &g, &b);
    r = (uint8_t)((r & 0xF8u) | (r >> 5)); /* as the rgba5551 wall textures show it */
    g = (uint8_t)((g & 0xF8u) | (g >> 5));
    b = (uint8_t)((b & 0xF8u) | (b >> 5));
    C2D_TargetClear(g_bottom, C2D_Color32(r, g, b, 255));
    C2D_SceneBegin(g_bottom);
    draw_campfire_view(true);
    draw_ui_scaled(UI_BACK + (size_t)(osGetTime() / 100u % 6u), 26.0f, 24.0f, 0.95f, 1.5f);
    if (g_loadout_open) {
        draw_loadout_panel();
    } else {
        const bool weekly = rank_weekly_locked();
        if (weekly) draw_weekly_loadout();
        if (!weekly && !race_open(selected_race())) { /* why it is still locked */
            const NtUnlockText *why = unlock_text(selected_race(), 0u);
            C2D_DrawRectSolid(0.0f, CHAR_BAR_Y - 36.0f, 0.90f, 320.0f, 36.0f, C2D_Color32(0, 0, 0, 200));
            draw_card_description(160.0f, CHAR_BAR_Y - 32.0f, text_column() == 1u ? "BLOQUEADO" : "LOCKED");
            if (why) draw_card_description(160.0f, CHAR_BAR_Y - 17.0f, why->text[text_column()]);
        }
        C2D_DrawRectSolid(0.0f, CHAR_BAR_Y, 0.90f, 320.0f, 240.0f - CHAR_BAR_Y, C2D_Color32(0, 0, 0, 255));
        for (slot = 0u; slot < CHAR_SLOTS; ++slot) {
            C2D_Sprite icon;
            C2D_ImageTint tint;
            const bool selected = slot == picked;
            if (!g_charselect_sheet || slot >= nt_charselect_atlas.icon_count) continue;
            const float icon_x = CHAR_SLOT_W * (weekly ? 0.5f : (float)slot + 0.5f);
            if (weekly && !selected) continue; /* the weekly shows only the assigned mutant, in the first place */
            C2D_SpriteFromSheet(&icon, g_charselect_sheet, nt_charselect_atlas.icon_frame + slot);
            if (!icon.image.subtex) continue;
            C2D_SpriteSetCenter(&icon, 0.5f, 0.5f);
            C2D_SpriteSetPos(&icon, icon_x,
                CHAR_ROW_Y - (selected ? 4.0f : 0.0f));
            C2D_SpriteSetScale(&icon, 1.3f, 1.3f);
            C2D_SpriteSetDepth(&icon, 0.93f);
            if (!weekly && !race_open(nt_playable_characters[slot].race_id)) { /* CharSelect/Draw_0: can */
                draw_ui_pick(UI_LOCKED_CHARS + nt_playable_characters[slot].race_id - 1u,
                    icon_x, CHAR_ROW_Y, selected);
            } else if (selected) {
                C2D_DrawSprite(&icon);
            } else {
                C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), 0.5f);
                C2D_DrawSpriteTinted(&icon, &tint);
            }
        }
    }
    if (!rank_event_camp())
        draw_ui_scaled(UI_LOADOUT_ARROW + (g_loadout_open ? 1u : 0u), CHAR_ARROW_X, CHAR_ARROW_Y,
            0.95f, 1.0f);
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
