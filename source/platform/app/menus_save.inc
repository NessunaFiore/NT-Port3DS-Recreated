/* Settings, achievements, stats and ranking screens.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

static void save_settings(void)
{
    char text[640];
    const size_t n = nt_settings_format(&g_settings, text, sizeof(text));
    FILE *file;
    if (!n) return;
    g_saved_ms = osGetTime();
    file = fopen(nt3ds_store_path("nt3ds_settings.cfg"), "w");
    if (!file) return;
    if (fwrite(text, 1, n, file) == n) g_settings_dirty = false;
    fclose(file);
    nt3ds_store_commit();
}

#define PROFILE_PATH nt3ds_store_path("nt3ds_profile.sav")
#define PROFILE_PATH_BAK nt3ds_store_path("nt3ds_profile.sav.bak")
#define PROFILE_PATH_TMP nt3ds_store_path("nt3ds_profile.sav.tmp")

static bool read_profile(const char *path)
{
    uint8_t data[NT_PROFILE_BYTES];
    size_t n;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    n = fread(data, 1, sizeof(data), file);
    fclose(file);
    return nt_profile_decode(&g_profile, data, n);
}

static void load_profile(void)
{
    nt_profile_default(&g_profile);
    if (!read_profile(PROFILE_PATH)) (void)read_profile(PROFILE_PATH_BAK);
}


/* A player with runs behind them from before the tutorial existed does not get it sprung on them. */
static void tutorial_skip_veterans(void)
{
    char text[640];
    size_t n = 0u, i;
    uint32_t runs = 0u;
    FILE *file = fopen(nt3ds_store_path("nt3ds_settings.cfg"), "r");
    if (file) {
        n = fread(text, 1, sizeof(text) - 1u, file);
        fclose(file);
    }
    text[n] = '\0';
    if (strstr(text, "tutorial=")) return;
    for (i = 0u; i < NT_PROFILE_RACES; ++i) runs += g_profile.race[i].runs;
    if (runs) g_settings.percent[NT_SETTING_TUTORIAL] = 0u;
}

/* Temporary file, then rename over the old one, which stays as the backup. */
static void save_profile(void)
{
    uint8_t data[NT_PROFILE_BYTES];
    const size_t n = nt_profile_encode(&g_profile, data, sizeof(data));
    FILE *file = n ? fopen(PROFILE_PATH_TMP, "wb") : NULL;
    bool ok;
    if (!file) return;
    ok = fwrite(data, 1, n, file) == n;
    ok = fclose(file) == 0 && ok;
    if (!ok) return;
    remove(PROFILE_PATH_BAK);
    (void)rename(PROFILE_PATH, PROFILE_PATH_BAK);
    if (rename(PROFILE_PATH_TMP, PROFILE_PATH) == 0) {
        g_saved_ms = osGetTime();
        g_profile_dirty = false;
    }
    nt3ds_store_commit();
}

/* Unlocks and the vault chest only change in real runs, never in the debug modes. */
/* The run being counted for the statistics. */

/* Popups waiting on screen (AchievementSplash), and whether the profile needs writing. */
/* AchievementSplash (queued), UberCont's corner unlock popup (the latest wins) and the
   UnlockScreen that shows a new mutant or skin once the run is over. */
static struct { uint8_t id[NT_POPUP_CAPACITY]; unsigned count; u64 ms; } g_splash;
static struct { NtPopup item; bool on; u64 ms; } g_corner;
static struct { uint8_t race[8], skin[8]; unsigned count; u64 ms; bool spoke; } g_reveal;
static bool g_profile_dirty; /* the profile needs writing */

static unsigned ui_language(void)
{
    return g_settings.percent[NT_SETTING_LANGUAGE] % 6u;
}

static unsigned text_column(void)
{
    return nt_unlock_text_column(ui_language());
}

/* The golden weapons in hand are stored for this mutant (scrPlayerTryUnlockGoldenWeapons). */
static void unlock_held_gold(NtPopups *out)
{
    const NtPlayableCharacter *ch = nt_playable_character_by_id(g_run.race);
    const NtWeaponData *held[2];
    unsigned i;
    held[0] = nt_game_current_weapon(&g_game);
    held[1] = g_game.secondary_weapon_id ? nt_weapon_by_id(g_game.secondary_weapon_id) : NULL;
    for (i = 0u; ch && i < 2u; ++i) {
        const NtWeaponData *w = held[i];
        if (!w || !w->name) continue;
        (void)nt_unlock_gold(&g_profile, g_run.race, w->id, ch->starter_weapon_id, w->is_golden,
            strstr(w->name, "NUKE") != NULL || strstr(w->name, "DISC") != NULL, out);
    }
}

static void unlock_flush(const NtPopups *got)
{
    unsigned i;
    if (!got->count) return;
    for (i = 0u; i < got->count; ++i) {
        const NtPopup *p = &got->items[i];
        if (p->kind == NT_POP_ACHIEVEMENT) {
            if (g_splash.count >= NT_POPUP_CAPACITY) continue;
            if (!g_splash.count) g_splash.ms = osGetTime();
            g_splash.id[g_splash.count++] = (uint8_t)p->id;
            continue;
        }
        g_corner.item = *p;
        g_corner.on = true;
        g_corner.ms = osGetTime();
        if (p->kind == NT_POP_GOLD)
            nt_sfx_push(&g_game.sfx, NT_SND_sndGoldUnlock, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        if ((p->kind == NT_POP_RACE || p->kind == NT_POP_SKIN) && g_reveal.count < 8u) {
            unsigned queued;
            bool again = false;
            for (queued = 0u; queued < g_reveal.count; ++queued) /* one screen per unlock */
                if (g_reveal.race[queued] == (uint8_t)p->id &&
                    g_reveal.skin[queued] == (p->kind == NT_POP_SKIN ? 1u : 0u)) again = true;
            if (again) continue;
            g_reveal.race[g_reveal.count] = (uint8_t)p->id;
            g_reveal.skin[g_reveal.count] = p->kind == NT_POP_SKIN ? 1u : 0u;
            if (!g_reveal.count) { g_reveal.ms = 0u; g_reveal.spoke = false; }
            ++g_reveal.count;
        }
    }
    g_profile_dirty = true;
}

/* Every frame of a real run: drain the game's event bus into the profile. */
static void unlock_tick(void)
{
    NtPopups got = {0};
    NtRaceStats *record;
    unsigned boss, race;
    if (!g_run.active) { memset(&g_game.events, 0, sizeof(g_game.events)); return; }
    /* Turning into Skeleton (or back) moves the counters to that mutant. */
    if (g_game.player_race_id >= 1u && g_game.player_race_id <= NT_PROFILE_RACES)
        g_run.race = g_game.player_race_id;
    race = g_run.race;
    record = &g_profile.race[race - 1u];
    record->uniq += g_game.events.uniq;
    if ((race == NT_RACE_REBEL || race == NT_RACE_SKELETON) && g_game.events.allies > record->uniq)
        record->uniq = g_game.events.allies; /* MOST ALLIES, LUCK STREAK */
    for (boss = 0u; boss < NT_BOSS_COUNT; ++boss) {
        if (!(g_game.events.bosses & (1u << boss))) continue;
        nt_unlock_boss(&g_profile, race, boss, &got);
        if (boss == NT_BOSS_NOTHING)
            nt_unlock_throne(&g_profile, race,
                nt_game_has_mutation(&g_game, NT_MUT_RHINO_SKIN),
                nt_game_has_mutation(&g_game, NT_MUT_STRONG_SPIRIT), g_game.play_ticks, &got);
        if (boss == NT_BOSS_NOTHING || boss == NT_BOSS_NOTHING2)
            nt_unlock_race(&g_profile, NT_RACE_ROGUE, &got); /* reached the Throne */
    }
    if (g_game.events.flags & NT_EV_ULTRA) nt_unlock_ultra(&g_profile, race, &got);
    if (g_game.events.flags & NT_EV_DISC_DEATH) nt_unlock_achievement(&g_profile, NT_ACH_SINCERE, &got);
    if (g_game.events.flags & NT_EV_HYPER_EATEN) nt_unlock_skin_b(&g_profile, NT_RACE_ROBOT, &got);
    memset(&g_game.events, 0, sizeof(g_game.events));
    nt_unlock_check_complete(&g_profile, &got);
    unlock_flush(&got);
}

/* A new room: scrUnlocksArea, the loop rules and the stored golden weapon. */
static void unlock_level_start(bool looped)
{
    NtPopups got = {0};
    if (!g_run.active) return;
    if (g_run.race == NT_RACE_FROG) nt_unlock_race(&g_profile, NT_RACE_FROG, &got);
    nt_unlock_area(&g_profile, g_run.race, (unsigned)current_area_id(), g_loops, g_run.hard, &got);
    if (looped) {
        nt_unlock_loop(&g_profile, g_loops, &got);
        nt_unlock_crown(&g_profile, g_run.race, g_game.players[0].crown_id, &got);
    }
    unlock_held_gold(&got);
    nt_unlock_check_complete(&g_profile, &got);
    unlock_flush(&got);
}

/* SitDown/Other_7 and Player/Destroy_0; the statistics are already updated. */
static void unlock_run_end(bool won, bool died)
{
    NtPopups got = {0};
    if (won) {
        nt_unlock_race(&g_profile, NT_RACE_ROGUE, &got);
        nt_unlock_crown(&g_profile, g_run.race, g_game.players[0].crown_id, &got);
        unlock_held_gold(&got);
        nt_unlock_sit(&g_profile, g_run.race,
            g_game.players[0].active && g_game.players[0].headless, 0u, &got);
    } else if (died) {
        nt_unlock_race(&g_profile, NT_RACE_MELTING, &got);
    }
    nt_unlock_check_complete(&g_profile, &got);
    unlock_flush(&got);
}

static void stats_end(bool won, bool died)
{
    NtRunEnd run;
    if (!g_run.active) return;
    g_run.active = false;
    run.kills = g_game.enemies_killed;
    run.ticks = g_game.play_ticks;
    run.area = (uint8_t)current_area_id();
    run.sub = (uint8_t)g_subarea;
    run.loop = g_loops;
    run.hard = g_run.hard;
    run.won = won;
    run.died = died;
    run.special = g_run.special;
    rank_record_run(won, died);
    nt_profile_run_end(&g_profile, g_run.race, &run);
    unlock_run_end(won, died);
    save_profile();
}

static void stats_begin(uint8_t race_id, bool hard)
{
    if (g_debug_run_mode || g_debug_map_mode || g_gallery_mode) return;
    if (g_coop_link) return; /* co-op counts for no stats, ranking, unlocks or records (the user's decision) */
    g_run.active = true;
    g_run.hard = hard;
    g_run.race = race_id;
    g_run.loops = g_loops;
    nt_profile_run_start(&g_profile, race_id, hard);
    g_run.special = !g_rank_run ? 0u : g_rank_kind == NT_RANK_WEEKLY ? 2u : 1u;
    nt_profile_run_special(&g_profile, race_id, g_run.special);
    save_profile();
}

static void sync_stats(void)
{
    if (!g_run.active) return;
    if (!g_start_mode_confirmed) { stats_end(false, false); return; } /* left to the menu */
    if (g_loops > g_run.loops) {
        nt_profile_add_loops(&g_profile, g_run.race, (unsigned)(g_loops - g_run.loops));
        g_run.loops = g_loops;
    }
    if (g_game.win_state >= NT_WIN_SIT) stats_end(true, false); /* SitDown/Other_7 */
    else if (g_game.game_over) stats_end(false, true);
}

static void sync_profile(void)
{
    bool changed = false;
    unlock_tick();
    sync_stats();
    if (!g_start_mode_confirmed || g_char_select_mode || g_debug_run_mode || g_debug_map_mode ||
        g_gallery_mode || g_coop_link) return;
    if (nt_profile_reach_loop(&g_profile, g_loops)) {
        g_unlock_banner_ms = osGetTime();
        changed = true;
    }
    if (!g_coop_link && g_game.proto_wep && (g_game.proto_wep != g_profile.proto_weapon ||
        g_game.proto_curse != g_profile.proto_cursed)) {
        g_profile.proto_weapon = g_game.proto_wep;
        g_profile.proto_cursed = g_game.proto_curse;
        changed = true;
    }
    if (changed) save_profile();
}

static const char *stats_race_name(unsigned race)
{
    size_t i;
    for (i = 0u; i < nt_playable_character_count; ++i)
        if (nt_playable_characters[i].race_id == race) return nt_playable_characters[i].name;
    return "?";
}

/* draw_stat: grey label ending at x, white value starting there. */
static void draw_stat(float x, float *y, const char *label, const char *value)
{
    draw_pause_line(x - 3.0f - nt_font_measure_width(1.0f, label), *y, label,
        C2D_Color32(125, 131, 141, 255));
    draw_pause_line(x + 3.0f, *y, value, BIG_WHITE);
    *y += 10.0f;
}

static void draw_stat_header(float x, float *y, const char *title)
{
    draw_pause_line(floorf(x - nt_font_measure_width(1.0f, title) * 0.5f), *y, title, BIG_WHITE);
    *y += 10.0f;
}

static void draw_stat_number(float x, float *y, const char *label, uint32_t value);

/* A special mode in three rows: title, mutant or area, and its kills with the number of runs. */
static void draw_stat_block(float x, float *y, const char *title, const char *label, const NtBestRun *run,
    bool hard, uint32_t runs)
{
    char text[32];
    draw_stat_header(x, y, title);
    nt_profile_map_name(text, sizeof(text), run, hard);
    draw_stat(x, y, label, text);
    snprintf(text, sizeof(text), "%lu   RUNS %lu", (unsigned long)run->kills, (unsigned long)runs);
    draw_stat(x, y, "KILLS", text);
    *y += 4.0f;
}

static void draw_stat_number(float x, float *y, const char *label, uint32_t value)
{
    char text[16];
    snprintf(text, sizeof(text), "%lu", (unsigned long)value);
    draw_stat(x, y, label, text);
}

static void draw_stat_run(float x, float *y, const char *label, const NtBestRun *run, bool hard)
{
    char text[24];
    nt_profile_map_name(text, sizeof(text), run, hard);
    draw_stat(x, y, label, text);
    draw_stat_number(x, y, "KILLS", run->kills);
}

/* scrDrawStats / scrDrawCharStats, plus a weekly block the original does not have. */
static unsigned g_achievement_row, g_achievement_top;
static uint8_t g_debug_armed; /* 1 unlock all, 2 reset: the button asks twice */
static C2D_SpriteSheet g_achievement_sheet;
static u64 g_achievement_open_ms;

#define ACH_ROWS 4u
#define ACH_ROW_Y 30.0f
#define ACH_ROW_H 52.0f

static const char *achievement_title(unsigned id)
{
    if (nt_unlock_achievement_hidden(&g_profile, id, nt_achievements[id].hidden != 0u))
        return text_column() == 1u ? "OCULTO" : "HIDDEN";
    return nt_achievements[id].name[text_column()];
}

static void render_achievements_top(void)
{
    draw_title_top(); /* the logo over the portal */
}

/* Words of `text` from x, at most `lines` lines of `width` pixels. */
static void draw_wrapped_left(float x, float y, const char *text, float width, unsigned lines,
    u32 color)
{
    char line[128];
    while (text && *text && lines--) {
        size_t used = 0u, fit = 0u;
        while (text[used] && text[used] != '\n' && used + 1u < sizeof(line)) {
            line[used] = text[used];
            ++used;
            if (text[used] == ' ' || text[used] == '\n' || !text[used]) {
                line[used] = '\0';
                if (fit && nt_font_measure_width(1.0f, line) > width) break;
                fit = used;
            }
        }
        if (!fit) fit = used;
        memcpy(line, text, fit);
        line[fit] = '\0';
        draw_pause_line(x, y, line, color);
        y += 10.0f;
        text += fit;
        while (*text == ' ' || *text == '\n') ++text;
    }
}

static void render_achievements_bottom(void)
{
    const unsigned ticks = (unsigned)((osGetTime() - g_achievement_open_ms) / 33u);
    const float grow = 1.0f - powf(0.6f, (float)(ticks < 20u ? ticks : 20u)); /* anim lerp 0.4 */
    unsigned i, count = 0u;
    char text[40];
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    for (i = 0u; i < NT_ACHIEVEMENT_COUNT; ++i)
        if (nt_unlock_has_achievement(&g_profile, i)) ++count;
    draw_ui_scaled(UI_BACK + (size_t)(osGetTime() / 100u % 6u), 20.0f, 14.0f, 0.95f, 0.9f);
    snprintf(text, sizeof(text), "%s %u/%u (%u%%)", text_column() == 1u ? "LOGROS" : "ACHIEVEMENTS",
        count, (unsigned)NT_ACHIEVEMENT_COUNT, count * 100u / NT_ACHIEVEMENT_COUNT);
    draw_pause_line(48.0f, 9.0f, text, BIG_WHITE);
    for (i = 0u; i < ACH_ROWS && g_achievement_top + i < NT_ACHIEVEMENT_COUNT; ++i) {
        const unsigned id = g_achievement_top + i;
        const float y = ACH_ROW_Y + (float)i * ACH_ROW_H;
        const bool got = nt_unlock_has_achievement(&g_profile, id);
        const bool hidden = nt_unlock_achievement_hidden(&g_profile, id,
            nt_achievements[id].hidden != 0u);
        C2D_DrawRectSolid(4.0f, y, 0.5f, 304.0f * grow, ACH_ROW_H - 3.0f,
            id == g_achievement_row ? C2D_Color32(60, 60, 72, 255) : C2D_Color32(24, 24, 30, 255));
        if (g_achievement_sheet && id * 2u + 1u < C2D_SpriteSheetCount(g_achievement_sheet)) {
            C2D_Sprite icon;
            C2D_ImageTint tint;
            C2D_SpriteFromSheet(&icon, g_achievement_sheet, id * 2u + (got ? 1u : 0u));
            if (icon.image.subtex) {
                C2D_SpriteSetCenter(&icon, 0.5f, 0.5f);
                C2D_SpriteSetPos(&icon, 30.0f, y + 24.0f);
                C2D_SpriteSetScale(&icon, 0.72f, 0.72f);
                C2D_SpriteSetDepth(&icon, 0.9f);
                if (hidden) {
                    C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), 0.9f);
                    C2D_DrawSpriteTinted(&icon, &tint);
                } else C2D_DrawSprite(&icon);
            }
        }
        draw_pause_line(58.0f, y + 4.0f, achievement_title(id),
            got ? C2D_Color32(255, 240, 130, 255) : BIG_GRAY);
        if (!hidden)
            draw_wrapped_left(58.0f, y + 16.0f, nt_achievements[id].text[text_column()], 246.0f,
                3u, C2D_Color32(200, 212, 225, 255));
    }
    C2D_DrawRectSolid(312.0f, ACH_ROW_Y, 0.5f, 4.0f, ACH_ROWS * ACH_ROW_H,
        C2D_Color32(40, 40, 48, 255));
    C2D_DrawRectSolid(312.0f, ACH_ROW_Y + (float)g_achievement_top * ACH_ROWS * ACH_ROW_H /
        NT_ACHIEVEMENT_COUNT, 0.6f, 4.0f, ACH_ROWS * ACH_ROWS * ACH_ROW_H / NT_ACHIEVEMENT_COUNT,
        BIG_WHITE);
}

static void close_achievements(void)
{
    if (g_achievement_sheet) C2D_SpriteSheetFree(g_achievement_sheet);
    g_achievement_sheet = NULL;
    g_achievements_open = false;
}

static void achievements_input(u32 down, const touchPosition *touch)
{
    unsigned row = g_achievement_row;
    if (down & KEY_TOUCH) {
        const float tx = (float)touch->px, ty = (float)touch->py;
        if (tx < 44.0f && ty < ACH_ROW_Y) down |= KEY_B;
        else if (ty >= ACH_ROW_Y && ty < ACH_ROW_Y + ACH_ROWS * ACH_ROW_H)
            row = g_achievement_top + (unsigned)((ty - ACH_ROW_Y) / ACH_ROW_H);
    }
    if (down & KEY_B) { close_achievements(); ui_sound(NT_SND_sndClick); return; }
    if (down & KEY_DUP && row) --row;
    if (down & KEY_DDOWN) ++row;
    if (down & (KEY_DLEFT | KEY_L)) row = row > ACH_ROWS ? row - ACH_ROWS : 0u;
    if (down & (KEY_DRIGHT | KEY_R)) row += ACH_ROWS;
    if (row >= NT_ACHIEVEMENT_COUNT) row = NT_ACHIEVEMENT_COUNT - 1u;
    if (row != g_achievement_row) ui_sound(NT_SND_sndHover);
    g_achievement_row = row;
    if (row < g_achievement_top) g_achievement_top = row;
    else if (row >= g_achievement_top + ACH_ROWS) g_achievement_top = row - ACH_ROWS + 1u;
}

/* Only the mutants already unlocked are shown; entry 0 is the total. */
static unsigned stats_roster(uint8_t races[13])
{
    unsigned i, n = 0u;
    races[n++] = 0u;
    for (i = 0u; i < nt_playable_character_count && n < 13u; ++i)
        if (nt_unlock_has_race(&g_profile, nt_playable_characters[i].race_id))
            races[n++] = nt_playable_characters[i].race_id;
    return n;
}

static void render_stats_top(void)
{
    const bool en = g_language != NT_LANGUAGE_ES;
    const float lx = 118.0f, rx = 310.0f;
    NtRaceStats sum = {0};
    unsigned i, streak_race = 1u, fast_race = 1u, best_race = 1u, hard_race = 1u;
    unsigned picked = 0u, got = 0u, max = 0u, day_race = 1u, week_race = 1u;
    char text[32];
    float y = 48.0f, ry = 44.0f;
    for (i = 0u; i < NT_PROFILE_RACES; ++i) {
        const NtRaceStats *s = &g_profile.race[i];
        sum.kills += s->kills; sum.loops += s->loops; sum.runs += s->runs;
        sum.deaths += s->deaths; sum.wins += s->wins; sum.time_ticks += s->time_ticks;
        sum.hard_runs += s->hard_runs;
        sum.days += s->days; sum.weeks += s->weeks;
        if (s->day_best.kills > sum.day_best.kills) { sum.day_best = s->day_best; day_race = i + 1u; }
        if (s->week_best.kills > sum.week_best.kills) { sum.week_best = s->week_best; week_race = i + 1u; }
        if (s->best.kills > sum.best.kills) { sum.best = s->best; best_race = i + 1u; }
        if (s->hard_best.kills > sum.hard_best.kills) { sum.hard_best = s->hard_best; hard_race = i + 1u; }
        if (s->best_streak > sum.best_streak) { sum.best_streak = s->best_streak; streak_race = i + 1u; }
        if (s->fast_ticks && (!sum.fast_ticks || s->fast_ticks < sum.fast_ticks)) {
            sum.fast_ticks = s->fast_ticks; fast_race = i + 1u;
        }
    }
    {
        uint8_t races[13];
        if (g_stats_pick < stats_roster(races)) picked = races[g_stats_pick];
    }
    if (picked) sum = g_profile.race[picked - 1u];
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    g_spiral_lite = true;
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    g_spiral_lite = false;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.5f, 400.0f, 40.0f, C2D_Color32(0, 0, 0, 255));
    draw_big_text(200.0f, 20.0f, en ? "STATS" : "ESTADÍSTICAS", BIG_GRAY);
    draw_stat_header(lx, &y, picked ? stats_race_name(picked) : "TOTAL");
    draw_stat_number(lx, &y, "KILLS", sum.kills);
    draw_stat_number(lx, &y, "LOOPS", sum.loops);
    draw_stat_number(lx, &y, "RUNS", sum.runs);
    draw_stat_number(lx, &y, "DEATHS", sum.deaths);
    draw_stat_number(lx, &y, "WINS", sum.wins);
    snprintf(text, sizeof(text), "%lu:%02lu:%02lu", (unsigned long)(sum.time_ticks / 108000u),
        (unsigned long)(sum.time_ticks / 1800u % 60u), (unsigned long)(sum.time_ticks / 30u % 60u));
    draw_stat(lx, &y, "TIME", text);
    nt_unlock_progress(&g_profile, picked, &got, &max);
    if (max) {
        snprintf(text, sizeof(text), "%02u%%", (got * 100u + max / 2u) / max);
        draw_stat(lx, &y, en ? "UNLOCKS" : "DESBLOQUEOS", text);
    }
    if (picked && sum.uniq) { /* scrDrawCharStats: the mutant's own counter */
        static const char *const labels[2][16] = {
            {0, "ROLLS", "DEFLECTS", "TELEKINESIS", "EXPLODED", "SNARE KILLS", 0, 0, "EATEN",
             "HEADLESS", "MOST ALLIES", "BEAM TIME", "IDPD KILLS", 0, "LUCK STREAK", "GAS VOLUMES"},
            {0, "RODADAS", "DESVÍOS", "TELEQUINESIS", "EXPLOTADOS", "MUERTES TRAMPA", 0, 0, "COMIDAS",
             "SIN CABEZA", "MÁX. ALIADOS", "TIEMPO DE RAYO", "BAJAS IDPD", 0, "RACHA DE SUERTE",
             "VOLUMEN DE GAS"}};
        const char *label = labels[en ? 0 : 1][picked < 16u ? picked : 0u];
        if (label) {
            if (picked == 3u || picked == 9u || picked == 11u) /* times */
                snprintf(text, sizeof(text), "%lu:%02lu", (unsigned long)(sum.uniq / 1800u),
                    (unsigned long)(sum.uniq / 30u % 60u));
            else
                snprintf(text, sizeof(text), "%lu",
                    (unsigned long)(picked == 15u ? sum.uniq / 1000000u : sum.uniq));
            draw_stat(lx, &y, label, text);
        }
    }
    y += 10.0f;
    if (sum.runs) {
        draw_stat_header(lx, &y, "BEST RUN");
        draw_stat_run(lx, &y, picked ? "AREA" : stats_race_name(best_race), &sum.best, false);
    }
    snprintf(text, sizeof(text), "%02lu:%02lu.%02lu", (unsigned long)(sum.fast_ticks / 1800u),
        (unsigned long)(sum.fast_ticks / 30u % 60u), (unsigned long)(sum.fast_ticks % 30u * 100u / 30u));
    if (picked) {
        if (sum.wins) { draw_stat(rx, &ry, "FASTEST", text); ry += 4.0f; }
        if (sum.best_streak) {
            draw_stat_header(rx, &ry, "STREAKS");
            draw_stat_number(rx, &ry, "CURRENT", sum.streak);
            draw_stat_number(rx, &ry, "BEST", sum.best_streak);
            ry += 4.0f;
        }
    } else if (sum.wins) {
        draw_stat_header(rx, &ry, "BEST STREAK");
        draw_stat_number(rx, &ry, stats_race_name(streak_race), sum.best_streak);
        ry += 4.0f;
        draw_stat_header(rx, &ry, "BEST TIME");
        draw_stat(rx, &ry, stats_race_name(fast_race), text);
        ry += 4.0f;
    }
    if (sum.days) /* scrDrawStats.gml: DAILY */
        draw_stat_block(rx, &ry, en ? "DAILY" : "DIARIA", picked ? "AREA" : stats_race_name(day_race),
            &sum.day_best, false, sum.days);
    if (sum.weeks)
        draw_stat_block(rx, &ry, en ? "WEEKLY" : "SEMANAL", picked ? "AREA" : stats_race_name(week_race),
            &sum.week_best, false, sum.weeks);
    if (g_profile.hard_unlocked && sum.hard_runs)
        draw_stat_block(rx, &ry, "HARD", picked ? "AREA" : stats_race_name(hard_race), &sum.hard_best, true,
            sum.hard_runs);
}

#define STATS_ICON_X 16.0f
#define STATS_ICON_STEP 24.0f
#define STATS_ICON_Y 216.0f
#define STATS_BUTTON_X 160.0f
#define STATS_BUTTON_Y 58.0f
#define STATS_BUTTON_H 40.0f

static uint8_t g_stats_button; /* 0 the portraits, 1 achievements, 2 reset */


/* DrawStats: the portraits (total first) and the back arrow over the portal. */
static void render_stats_bottom(void)
{
    const bool es = text_column() == 1u;
    const char *labels[2];
    uint8_t races[13];
    const unsigned count = stats_roster(races);
    unsigned i;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    g_spiral_lite = true;
    draw_spiral(&g_title_spiral, 1, 160.0f, 110.0f, false);
    g_spiral_lite = false;
    C2D_DrawRectSolid(0.0f, 190.0f, 0.5f, 320.0f, 50.0f, C2D_Color32(0, 0, 0, 255));
    labels[0] = es ? "LOGROS" : "ACHIEVEMENTS";
    labels[1] = g_debug_armed ? (es ? "¿SEGURO?" : "SURE?") : (es ? "REINICIAR" : "RESET");
    if (g_stats_button)
        draw_menu_splat(STATS_BUTTON_X,
            STATS_BUTTON_Y + (float)(g_stats_button - 1u) * STATS_BUTTON_H);
    for (i = 0u; i < 2u; ++i)
        draw_big_text(STATS_BUTTON_X,
            STATS_BUTTON_Y + (float)i * STATS_BUTTON_H - (g_stats_button == i + 1u ? 2.0f : 0.0f),
            labels[i], g_stats_button == i + 1u ? BIG_WHITE : BIG_GRAY);
    draw_ui_scaled(UI_BACK + (size_t)(osGetTime() / 100u % 6u), 24.0f, 19.0f, 0.95f, 1.2f);
    for (i = 0u; i < count; ++i) {
        const float x = STATS_ICON_X + (float)i * STATS_ICON_STEP;
        const bool chosen = i == g_stats_pick;
        const float y = STATS_ICON_Y - (chosen ? 2.0f : 0.0f);
        if (!i) { /* sprGeneralStats: three bars */
            const u32 ink = chosen ? BIG_WHITE : BIG_GRAY;
            C2D_DrawRectSolid(x - 7.0f, y - 8.0f, 0.9f, 3.0f, 16.0f, ink);
            C2D_DrawRectSolid(x - 2.0f, y, 0.9f, 3.0f, 8.0f, ink);
            C2D_DrawRectSolid(x + 3.0f, y - 3.0f, 0.9f, 3.0f, 11.0f, ink);
        } else if (g_charselect_sheet && races[i] - 1u < nt_charselect_atlas.icon_count) {
            C2D_Sprite icon;
            C2D_SpriteFromSheet(&icon, g_charselect_sheet,
                nt_charselect_atlas.icon_frame + races[i] - 1u);
            draw_pick(&icon, x, STATS_ICON_Y, 1.0f, chosen); /* above the black strip */
        }
    }
}

static void stats_input(u32 down, const touchPosition *touch)
{
    uint8_t races[13];
    const unsigned count = stats_roster(races);
    /* update_title() already steps the title spiral once a tick. */
    if (g_achievements_open) { achievements_input(down, touch); return; }
    {
        unsigned press = 0u; /* 1 achievements, 2 reset */
        if (down & KEY_DDOWN) g_stats_button = (uint8_t)((g_stats_button + 1u) % 3u);
        if (down & KEY_DUP) g_stats_button = (uint8_t)((g_stats_button + 2u) % 3u);
        if (down & (KEY_DUP | KEY_DDOWN)) { g_debug_armed = 0u; ui_sound(NT_SND_sndHover); }
        if ((down & KEY_A) && g_stats_button) press = g_stats_button;
        if (down & KEY_TOUCH) {
            const float tx = (float)touch->px, ty = (float)touch->py;
            const float first = STATS_BUTTON_Y - STATS_BUTTON_H * 0.5f;
            if (tx > 70.0f && tx < 250.0f && ty >= first && ty < first + STATS_BUTTON_H * 2.0f) {
                press = 1u + (unsigned)((ty - first) / STATS_BUTTON_H);
                if (press != g_stats_button) g_debug_armed = 0u;
                g_stats_button = (uint8_t)press;
            }
        }
        if (press == 1u) {
            g_achievements_open = true;
            g_achievement_open_ms = osGetTime();
            g_achievement_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_achievements.t3x");
            ui_sound(NT_SND_sndClick);
            return;
        }
        if (press == 2u) { /* asks twice */
            ui_sound(NT_SND_sndClick);
            if (!g_debug_armed) { g_debug_armed = 1u; return; }
            g_debug_armed = 0u;
            nt_unlock_reset(&g_profile);
            /* scrEraseProgress: the statistics go too, and the next new run is the tutorial again */
            memset(g_profile.race, 0, sizeof(g_profile.race));
            g_profile.bandit_kills = 0u;
            g_settings.percent[NT_SETTING_TUTORIAL] = 100u;
            save_settings();
            g_stats_pick = 0u;
            save_profile();
            return;
        }
        if (down & (KEY_TOUCH | KEY_B | KEY_DLEFT | KEY_DRIGHT | KEY_L | KEY_R)) g_debug_armed = 0u;
    }
    if (g_stats_pick >= count) g_stats_pick = 0u;
    if (!g_charselect_sheet)
        g_charselect_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.charselect_romfs_path);
    if (down & (KEY_DRIGHT | KEY_R)) { g_stats_pick = (g_stats_pick + 1u) % count; ui_sound(NT_SND_sndHover); }
    if (down & (KEY_DLEFT | KEY_L)) { g_stats_pick = (g_stats_pick + count - 1u) % count; ui_sound(NT_SND_sndHover); }
    if (down & KEY_TOUCH) {
        const float tx = (float)touch->px, ty = (float)touch->py;
        if (tx < 48.0f && ty < 40.0f) down |= KEY_B;
        else if (ty >= 196.0f) {
            const unsigned pick = (unsigned)((tx - STATS_ICON_X + STATS_ICON_STEP * 0.5f) / STATS_ICON_STEP);
            if (pick < count) { g_stats_pick = pick; ui_sound(NT_SND_sndClick); }
        }
    }
    if (down & KEY_B) { g_stats_open = false; ui_sound(NT_SND_sndClick); }
}

/* ---- Daily / weekly ranking (Hito 13). Server: server/worker.js. Plain HTTP: see nt3ds_net.h. ---- */
#define RANK_PATH nt3ds_store_path("nt3ds_rank.sav")
#define RANK_PATH_BAK nt3ds_store_path("nt3ds_rank.sav.bak")
#define RANK_PATH_TMP nt3ds_store_path("nt3ds_rank.sav.tmp")
#define RANK_TIMEOUT_MS 12000u
#define RANK_RETRY_MS 30000u

typedef enum { RK_OFF = 0, RK_FETCH_INFO, RK_ERROR, RK_FETCH_BOARD, RK_BOARD } RkPhase;

static struct {
    RkPhase phase;
    NtRankKind kind;
    NtRankInfo info;
    NtRankBoard board;
    unsigned offset, tab, cursor; /* tab 0 TOP, 1 GLOBAL (around the player) */
    bool issued, board_only; /* board_only: after a finished run, show the table, never start one */
    char path[112];
    u64 started_ms, info_ms;
    const char *error;
} g_rk;

static NtRankSave g_rank_save;
static char g_rank_name[NT_RANK_NAME_MAX + 1u];
static bool g_rank_loaded, g_rank_sending, g_rank_loadout_saved;
static u64 g_rank_next_try_ms;
/* g_rank_kind is declared in main.c */
static char g_rank_period[NT_RANK_PERIOD_MAX];
static uint32_t g_rank_seed;
static uint8_t g_rank_skin, g_rank_prev_crown;
static uint16_t g_rank_prev_weapon;
/* bool g_rank_run is declared with the other run flags above. */

static const char *rk_t(const char *en, const char *es)
{
    return g_language != NT_LANGUAGE_ES ? en : es;
}

static bool rank_read(const char *path)
{
    uint8_t data[NT_RANK_SAVE_BYTES];
    size_t n;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    n = fread(data, 1, sizeof(data), file);
    fclose(file);
    return nt_rank_save_decode(&g_rank_save, data, n);
}

static void rank_write(void)
{
    uint8_t data[NT_RANK_SAVE_BYTES];
    const size_t n = nt_rank_save_encode(&g_rank_save, data, sizeof(data));
    FILE *file = n ? fopen(RANK_PATH_TMP, "wb") : NULL;
    bool ok;
    if (!file) return;
    ok = fwrite(data, 1, n, file) == n;
    ok = fclose(file) == 0 && ok;
    if (!ok) return;
    remove(RANK_PATH_BAK);
    (void)rename(RANK_PATH, RANK_PATH_BAK);
    (void)rename(RANK_PATH_TMP, RANK_PATH);
    nt3ds_store_commit();
}

/* The nickname is the console's user name (CFG block 0xA0000), cleaned for the ranking. */
static void rank_read_console_name(void)
{
    u16 raw[0x1C / 2];
    memset(raw, 0, sizeof(raw));
    if (R_SUCCEEDED(cfguInit())) {
        if (R_FAILED(CFGU_GetConfigInfoBlk2(0x1C, 0x000A0000, raw))) memset(raw, 0, sizeof(raw));
        cfguExit();
    }
    nt_rank_clean_name(raw, 10u, g_rank_save.uid, g_rank_name);
}

static void rank_ensure_loaded(void)
{
    if (g_rank_loaded) return;
    g_rank_loaded = true;
    nt_rank_save_default(&g_rank_save);
    if (!rank_read(RANK_PATH)) (void)rank_read(RANK_PATH_BAK);
    if (!g_rank_save.uid[0]) {
        const u64 t = svcGetSystemTick();
        nt_rank_make_uid(g_rank_save.uid, (uint32_t)t, (uint32_t)(t >> 32) ^ (uint32_t)osGetTime());
        rank_write();
    }
    rank_read_console_name();
}

static void rank_restore_loadout(void)
{
    if (!g_rank_loadout_saved) return;
    g_loadout_crown = g_rank_prev_crown;
    g_loadout_weapon = g_rank_prev_weapon;
    g_rank_loadout_saved = false;
}

/* A finished daily/weekly run waits in the save file until the server has it. */
static void rank_record_run(bool won, bool died)
{
    NtRankResult r;
    if (!g_rank_run || g_debug_run_mode || !(won || died)) return;
    memset(&r, 0, sizeof(r));
    r.pending = 1u;
    r.kind = (uint8_t)g_rank_kind;
    r.race = g_run.race;
    r.skin = g_run_skin;
    r.area = (uint8_t)current_area_id();
    r.subarea = (uint8_t)g_subarea;
    r.loops = g_loops;
    r.kills = g_game.enemies_killed;
    snprintf(r.period, sizeof(r.period), "%s", g_rank_period);
    if (g_rank_kind == NT_RANK_WEEKLY) {
        if (r.kills <= g_rank_save.weekly_best && strcmp(g_rank_save.weekly_period, r.period) == 0) return;
        g_rank_save.weekly_best = r.kills;
    }
    g_rank_save.pending = r;
    g_rank_next_try_ms = 0u;
    rank_write();
}

static void rank_mark_started(void)
{
    if (!g_rank_run || g_debug_run_mode) return;
    if (g_rank_kind == NT_RANK_WEEKLY && strcmp(g_rank_save.weekly_period, g_rank_period) != 0)
        g_rank_save.weekly_best = 0u;
    nt_rank_mark_played(&g_rank_save, g_rank_kind, g_rank_period);
    rank_write();
}

static void rank_pump_send(void)
{
    const NtNetState st = nt3ds_net_state();
    if (g_rank_sending) {
        if (st == NT_NET_DONE) {
            g_rank_save.pending.pending = 0u;
            rank_write();
            nt3ds_net_release();
            g_rank_sending = false;
        } else if (st == NT_NET_FAILED) {
            const unsigned status = nt3ds_net_status();
            if (status >= 400u && status < 500u) { /* the server refused it for good (already sent, old period) */
                g_rank_save.pending.pending = 0u;
                rank_write();
            } else {
                g_rank_next_try_ms = osGetTime() + RANK_RETRY_MS;
            }
            nt3ds_net_release();
            g_rank_sending = false;
        }
        return;
    }
    if (g_rank_save.pending.pending && st == NT_NET_IDLE && osGetTime() >= g_rank_next_try_ms &&
        (g_rk.phase == RK_OFF || g_rk.phase == RK_ERROR || g_rk.phase == RK_BOARD)) {
        char body[320];
        if (!nt_rank_build_submit(body, sizeof(body), &g_rank_save, g_rank_name, &g_rank_save.pending) ||
            !nt3ds_net_init() || !nt3ds_net_post("/v1/submit", body))
            g_rank_next_try_ms = osGetTime() + RANK_RETRY_MS;
        else g_rank_sending = true;
    }
}

static void rank_fail(const char *message)
{
    g_rk.phase = RK_ERROR;
    g_rk.error = message;
}

static bool rank_screen_active(void)
{
    return g_rk.phase != RK_OFF;
}

static void rank_close(void)
{
    rank_restore_loadout();
    if (g_rk.phase == RK_FETCH_INFO || g_rk.phase == RK_FETCH_BOARD) nt3ds_net_cancel();
    g_rk.phase = RK_OFF;
    g_rk.issued = false;
    g_mode_menu = true;
}

static void rank_fetch_board(unsigned offset)
{
    g_rk.offset = offset;
    snprintf(g_rk.path, sizeof(g_rk.path), "/v1/board?kind=%s&offset=%u&limit=%u&uid=%s",
        g_rk.kind == NT_RANK_DAILY ? "daily" : "weekly", offset, (unsigned)NT_RANK_PAGE_ROWS, g_rank_save.uid);
    g_rk.phase = RK_FETCH_BOARD;
    g_rk.issued = false;
    g_rk.started_ms = osGetTime();
}

static void rank_begin(NtRankKind kind, bool board_only)
{
    rank_ensure_loaded();
    memset(&g_rk, 0, sizeof(g_rk));
    g_rk.kind = kind;
    g_rk.board_only = board_only;
    if (!nt3ds_net_init()) { rank_fail(rk_t("NO CONNECTION", "SIN CONEXION")); return; }
    snprintf(g_rk.path, sizeof(g_rk.path), "%s", kind == NT_RANK_DAILY ? "/v1/daily" : "/v1/weekly");
    g_rk.phase = RK_FETCH_INFO;
    g_rk.started_ms = osGetTime();
}

/* The server answered with the period's seed (and the weekly loadout). */
static void rank_info_ready(void)
{
    const NtRankInfo *info = &g_rk.info;
    if (g_rk.board_only || !nt_rank_can_play(&g_rank_save, g_rk.kind, info->period)) { /* played already, or a run just ended */
        g_rk.tab = 0u;
        rank_fetch_board(0u);
        return;
    }
    g_rank_run = true;
    g_rank_kind = g_rk.kind;
    g_rank_seed = info->seed;
    snprintf(g_rank_period, sizeof(g_rank_period), "%s", info->period);
    g_rk.phase = RK_OFF;
    g_rk.issued = false;
    if (g_rank_kind == NT_RANK_DAILY) {
        g_char_select_mode = true;
        enter_char_select();
        /* scrCampfireMenuCreate in a daily: the mutant's own weapon and no crown; only the skin is yours. */
        g_rank_prev_crown = g_loadout_crown;
        g_rank_prev_weapon = g_loadout_weapon;
        g_rank_loadout_saved = true;
        g_loadout_crown = (uint8_t)NT_CROWN_NONE;
        g_loadout_weapon = 0u;
        g_loadout_open = false;
        return;
    }
    { /* weekly: scrMenuPrepareWeeklyLoadout, the run starts with what the server assigned */
        unsigned race = info->race >= 1 && info->race <= 12 ? (unsigned)info->race : 1u, i;
        unsigned weapon = 0u;
        const unsigned crown = info->crown >= (int32_t)NT_CROWN_NONE && info->crown < (int32_t)NT_CROWN_COUNT ?
            (unsigned)info->crown : (unsigned)NT_CROWN_NONE;
        for (i = 0u; i < nt_playable_character_count; ++i)
            if (nt_playable_characters[i].race_id == race) g_selected_char_index = i;
        if (info->weapon > 0) {
            const NtWeaponData *w = nt_weapon_by_id((uint16_t)info->weapon);
            if (w && w->implemented && !w->is_golden) weapon = (unsigned)info->weapon;
        }
        if (!weapon) { /* scrWeeklyWeaponDecide: a seeded pick of an ordinary weapon */
            uint32_t s = info->seed;
            for (i = 0u; i < 1000u && !weapon; ++i) {
                const NtWeaponData *w;
                s = s * 1103515245u + 12345u;
                w = nt_weapon_by_id((uint16_t)(1u + (s >> 8) % 127u));
                if (w && w->implemented && !w->is_golden) weapon = w->id;
            }
            if (!weapon) weapon = 1u;
        }
        g_rank_prev_crown = g_loadout_crown;
        g_rank_prev_weapon = g_loadout_weapon;
        g_rank_loadout_saved = true;
        g_loadout_crown = (uint8_t)crown;
        g_loadout_weapon = 0u;
        g_rank_skin = info->skin == 1 ? 1u : 0u;
        g_rank_weekly_weapon = (uint16_t)weapon;
        { /* the campfire with the week's mutant: nothing to change, only to confirm */
            const unsigned index = g_selected_char_index;
            g_char_select_mode = true;
            enter_char_select(); /* apply_loadout() runs in there: the week's values go in after */
            g_selected_char_index = index;
            g_loadout_crown = (uint8_t)crown;
            g_loadout_weapon = 0u;
            g_skin[race - 1u] = (uint8_t)g_rank_skin;
            nt_camp_focus(&g_camp, index);
        }
    }
}

static void rank_step(void)
{
    NtNetState st;
    if (!g_rank_loaded) return;
    rank_pump_send();
    if (!g_rank_sending && !((g_rk.phase == RK_FETCH_INFO || g_rk.phase == RK_FETCH_BOARD) && g_rk.issued)) {
        st = nt3ds_net_state(); /* an abandoned request finishing: free the slot */
        if (st == NT_NET_DONE || st == NT_NET_FAILED) nt3ds_net_release();
    }
    if (g_rk.phase != RK_FETCH_INFO && g_rk.phase != RK_FETCH_BOARD) return;
    if (!g_rk.issued) {
        if (!g_rank_sending && nt3ds_net_state() == NT_NET_IDLE && nt3ds_net_get(g_rk.path)) {
            g_rk.issued = true;
            g_rk.started_ms = osGetTime();
        } else if (osGetTime() - g_rk.started_ms > RANK_TIMEOUT_MS) {
            rank_fail(rk_t("NO CONNECTION", "SIN CONEXION"));
        }
        return;
    }
    st = nt3ds_net_state();
    if (st == NT_NET_DONE) {
        bool ok;
        if (g_rk.phase == RK_FETCH_INFO) {
            ok = nt_rank_parse_info(nt3ds_net_body(), &g_rk.info);
            g_rk.info_ms = osGetTime();
        } else {
            ok = nt_rank_parse_board(nt3ds_net_body(), &g_rk.board);
        }
        nt3ds_net_release();
        g_rk.issued = false;
        if (!ok) rank_fail(rk_t("BAD REPLY", "RESPUESTA NO VALIDA"));
        else if (g_rk.phase == RK_FETCH_INFO) rank_info_ready();
        else g_rk.phase = RK_BOARD;
    } else if (st == NT_NET_FAILED) {
        nt3ds_net_release();
        g_rk.issued = false;
        rank_fail(rk_t("NO CONNECTION", "SIN CONEXION"));
    } else if (osGetTime() - g_rk.started_ms > RANK_TIMEOUT_MS) {
        nt3ds_net_cancel();
        g_rk.issued = false;
        rank_fail(rk_t("TIMED OUT", "TIEMPO AGOTADO"));
    }
}

static int32_t rank_seconds_left(void)
{
    const int32_t gone = (int32_t)((osGetTime() - g_rk.info_ms) / 1000u);
    return g_rk.info.seconds_left > gone ? g_rk.info.seconds_left - gone : 0;
}

static bool rank_weekly_locked(void)
{
    return g_rank_run && g_rank_kind == NT_RANK_WEEKLY && g_char_select_mode;
}

static bool rank_event_camp(void) { return g_rank_run && g_char_select_mode; }

static uint16_t rank_weekly_weapon(void) { return g_rank_weekly_weapon; }

/* Top screen of the weekly camp: the label and the time left, over the splash. */
static void draw_rank_weekly_top(void)
{
    char text[40], clock[16];
    const int32_t s = rank_seconds_left();
    draw_big_text(200.0f, 22.0f, rk_t("WEEKLY", "SEMANAL"), BIG_WHITE);
    snprintf(clock, sizeof(clock), "%02d:%02d:%02d", (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
    snprintf(text, sizeof(text), "%s %s", rk_t("TIME LEFT:", "TIEMPO RESTANTE:"), clock);
    draw_pause_line(floorf(396.0f - nt_font_measure_width(1.0f, text)), 4.0f, text, BIG_WHITE);
}

static void rank_input(u32 down, const touchPosition *touch)
{
    const float tx = (float)touch->px, ty = (float)touch->py;
    const bool tapped = (down & KEY_TOUCH) != 0;
    int action = -1; /* 0 previous, 1 next, 2 back, 3 tab left, 4 tab right */
    if (g_rk.phase == RK_FETCH_INFO || g_rk.phase == RK_FETCH_BOARD || g_rk.phase == RK_ERROR) {
        if (g_rk.phase == RK_FETCH_INFO) { /* cancel while waiting */
            if ((down & KEY_B) || tapped) { ui_sound(NT_SND_sndClick); rank_close(); }
        } else if ((down & (KEY_A | KEY_B)) || tapped) {
            ui_sound(NT_SND_sndClick);
            if (g_rk.phase == RK_ERROR && g_rk.board.count) g_rk.phase = RK_BOARD; /* stale page stays usable */
            else rank_close();
        }
        return;
    }
    if (g_rk.phase != RK_BOARD) return;
    if (down & KEY_B) action = 2;
    else if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) action = 3;
    else if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) action = 4;
    else if ((down & (KEY_DUP | KEY_CPAD_UP)) && g_rk.cursor > 0u) { --g_rk.cursor; ui_sound(NT_SND_sndHover); }
    else if ((down & (KEY_DDOWN | KEY_CPAD_DOWN)) && g_rk.cursor < 2u) { ++g_rk.cursor; ui_sound(NT_SND_sndHover); }
    else if (down & KEY_A) action = (int)g_rk.cursor;
    else if (tapped) {
        if (ty >= 116.0f && ty < 154.0f) action = 0;
        else if (ty >= 154.0f && ty < 192.0f) action = 1;
        else if (ty >= 192.0f) action = 2;
        else if (ty >= 48.0f && ty < 82.0f) action = tx < 160.0f ? 3 : 4;
    }
    if (action < 0) return;
    ui_sound(NT_SND_sndClick);
    if (action == 2) { rank_close(); return; }
    if (action == 0 && g_rk.board.offset >= NT_RANK_PAGE_ROWS) rank_fetch_board(g_rk.board.offset - NT_RANK_PAGE_ROWS);
    else if (action == 1 && g_rk.board.offset + g_rk.board.count < g_rk.board.total)
        rank_fetch_board(g_rk.board.offset + NT_RANK_PAGE_ROWS);
    else if (action == 3 || action == 4) {
        g_rk.tab ^= 1u;
        if (g_rk.tab == 0u) rank_fetch_board(0u);
        else if (g_rk.board.has_mine) rank_fetch_board(g_rk.board.my_rank > 5u ? g_rk.board.my_rank - 6u : 0u);
        else g_rk.tab = 0u;
    }
}

/* The list goes on the top screen; the title bars of the original go to the bottom one. */
static void render_rank_top(void)
{
    char text[64], zone[40];
    unsigned i;
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    if (g_rk.phase == RK_BOARD) { /* NEXT DAILY / TIME LEFT: the top right corner */
        char clock[16];
        const int32_t s = rank_seconds_left();
        snprintf(clock, sizeof(clock), "%02d:%02d:%02d", (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
        snprintf(text, sizeof(text), "%s %s", g_rk.kind == NT_RANK_DAILY ? rk_t("NEXT DAILY:", "PROXIMA DIARIA:") :
            rk_t("TIME LEFT:", "TIEMPO RESTANTE:"), clock);
        draw_pause_line(floorf(396.0f - nt_font_measure_width(1.0f, text)), 4.0f, text, BIG_GRAY);
    }
    if (g_rk.phase != RK_BOARD) {
        const char *msg = g_rk.phase == RK_ERROR ? g_rk.error : rk_t("CONNECTING...", "CONECTANDO...");
        draw_big_text(200.0f, 112.0f, msg ? msg : "", BIG_WHITE);
        return;
    }
    if (!g_rk.board.count) {
        draw_big_text(200.0f, 112.0f, rk_t("NO RUNS YET", "AUN NO HAY PARTIDAS"), BIG_WHITE);
        return;
    }
    for (i = 0u; i < g_rk.board.count; ++i) {
        const NtRankRow *row = &g_rk.board.rows[i];
        const unsigned rank = g_rk.board.offset + i + 1u;
        const bool mine = g_rk.board.has_mine && rank == g_rk.board.my_rank;
        const u32 ink = mine ? BIG_WHITE : BIG_GRAY;
        const float y = 26.0f + (float)i * 20.0f; /* below the countdown in the corner */
        if (mine) draw_ui_sprite(UI_SPLAT, 200.0f, y + 7.0f, 0.93f, 1.0f);
        snprintf(text, sizeof(text), "%u.", rank);
        draw_pause_line(46.0f - nt_font_measure_width(1.0f, text), y, text, ink);
        draw_pause_line(54.0f, y, row->name, ink);
        draw_ui_sprite(UI_KILLS, 206.0f, y + 6.0f, 0.95f, 1.0f);
        snprintf(text, sizeof(text), "%u", (unsigned)row->kills);
        draw_pause_line(218.0f, y, text, ink);
        if (row->race >= 1u && row->race <= 12u)
            draw_ui_sprite((row->skin ? UI_MAP_ICON_B : UI_MAP_ICON) + row->race - 1u, 286.0f, y + 6.0f, 0.95f, 1.0f);
        nt_area_map_name(row->area, row->subarea, row->loops, zone, sizeof(zone));
        draw_pause_line(302.0f, y, zone, ink);
    }
}

static void render_rank_bottom(void)
{
    const bool daily = g_rk.kind == NT_RANK_DAILY;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    if (g_rk.phase != RK_BOARD) {
        draw_big_text(160.0f, 200.0f, g_rk.phase == RK_FETCH_INFO ? rk_t("CANCEL", "CANCELAR") : rk_t("BACK", "VOLVER"),
            BIG_WHITE);
        return;
    }
    draw_big_text(160.0f, 24.0f, daily ? rk_t("DAILY", "DIARIA") : rk_t("WEEKLY", "SEMANAL"), BIG_WHITE);
    draw_pause_line(56.0f, 58.0f, "<", BIG_GRAY);
    draw_pause_line(258.0f, 58.0f, ">", BIG_GRAY);
    draw_big_text(160.0f, 66.0f, g_rk.tab ? "GLOBAL" : "TOP", BIG_WHITE);
    draw_big_text(160.0f, 135.0f, rk_t("PREVIOUS", "ANTERIOR"),
        g_rk.board.offset < NT_RANK_PAGE_ROWS ? BIG_DARK : g_rk.cursor == 0u ? BIG_WHITE : BIG_GRAY);
    draw_big_text(160.0f, 173.0f, rk_t("NEXT", "SIGUIENTE"),
        g_rk.board.offset + g_rk.board.count >= g_rk.board.total ? BIG_DARK : g_rk.cursor == 1u ? BIG_WHITE : BIG_GRAY);
    draw_big_text(160.0f, 211.0f, rk_t("BACK", "VOLVER"), g_rk.cursor == 2u ? BIG_WHITE : BIG_GRAY);
}

#define MODE_ROW_Y 54.0f
#define MODE_ROW_H 44.0f

static bool mode_available(unsigned row)
{
    /* Debug Run may always try Hard. Daily and weekly ask the ranking server (Hito 13). */
    if (row >= 2u) return !g_debug_run_mode; /* Debug Run has no daily or weekly */
    return row == 0u || (g_profile.hard_unlocked || g_debug_run_mode);
}

static void render_mode_bottom(void)
{
    const bool english = g_language != NT_LANGUAGE_ES;
    const char *names[4];
    unsigned i;
    names[0] = "NORMAL";
    names[1] = english ? "HARD" : "DIFÍCIL";
    names[2] = english ? "DAILY" : "DIARIA";
    names[3] = english ? "WEEKLY" : "SEMANAL";
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    draw_menu_splat(160.0f, MODE_ROW_Y + (float)g_mode_row * MODE_ROW_H);
    for (i = 0u; i < (g_debug_run_mode ? 2u : 4u); ++i)
        draw_big_text(160.0f, MODE_ROW_Y + (float)i * MODE_ROW_H - (i == g_mode_row ? 2.0f : 0.0f),
            names[i], !mode_available(i) ? BIG_DARK : i == g_mode_row ? BIG_WHITE : BIG_GRAY);
}

/* Returns when a mode was chosen (opens the character select) or B closed the menu. */
static void mode_menu_input(u32 down, const touchPosition *touch)
{
    int chosen = -1;
    if (down & KEY_B) {
        g_mode_menu = false;
        ui_sound(NT_SND_sndClick);
        return;
    }
    if ((down & (KEY_DUP | KEY_CPAD_UP)) && g_mode_row > 0u) --g_mode_row;
    if ((down & (KEY_DDOWN | KEY_CPAD_DOWN)) && g_mode_row < (g_debug_run_mode ? 1u : 3u)) ++g_mode_row;
    if (down & KEY_TOUCH) {
        const float top = MODE_ROW_Y - MODE_ROW_H * 0.5f, ty = (float)touch->py;
        if (ty >= top && ty < top + MODE_ROW_H * (g_debug_run_mode ? 2.0f : 4.0f)) chosen = (int)((ty - top) / MODE_ROW_H);
    } else if (down & KEY_A) {
        chosen = (int)g_mode_row;
    }
    if (chosen < 0 || !mode_available((unsigned)chosen)) return;
    g_mode_row = (unsigned)chosen;
    g_mode_menu = false;
    rank_restore_loadout();
    g_rank_run = false;
    g_hard_pick = chosen == 1;
    ui_sound(NT_SND_sndClick);
    if (chosen >= 2) { rank_begin(chosen == 2 ? NT_RANK_DAILY : NT_RANK_WEEKLY, false); return; }
    g_char_select_mode = true;
    enter_char_select();
}
