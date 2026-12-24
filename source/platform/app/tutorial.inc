/* objects/TutCont: the first run of a new player. Text: datafiles/lang/lang.csv, Tutorial:Gamepad. */
static const char *const TUTORIAL_TEXT[][6] = {
    [NT_LANGUAGE_EN] = {
        "WALK USING %s",
        "PICK UP A NEW WEAPON WITH %s",
        "AIM USING %s, %s FIRES",
        "SWAP WEAPONS WITH %s#TRY IT A FEW TIMES!",
        "%s USES YOUR ABILITY#GIVE IT A GO!",
        "COOL, WE'RE DONE HERE!",
    },
    [NT_LANGUAGE_FR] = {
        "DÉPLACEZ-VOUS AVEC %s",
        "RAMASSEZ UNE NOUVELLE ARME#AVEC %s",
        "VISEZ AVEC %s, TIREZ AVEC %s",
        "CHANGEZ D'ARME AVEC %s#FAÎTES QUELQUES ESSAIS !",
        "UTILISEZ %s POUR LANCER#VOTRE CAPACITÉ#ALLEZ-Y !",
        "SUPER, VOUS AVEZ FINI !",
    },
    [NT_LANGUAGE_IT] = {
        "CAMMINA CON %s",
        "SCEGLI UNA NUOVA ARMA CON %s",
        "MIRA CON %s, %s PER SPARARE",
        "CAMBIA ARMA CON %s,#PROVA!",
        "%s PER USARE LA#TUA ABILITÀ: PROVA!",
        "BENE, QUI ABBIAMO FINITO!",
    },
    [NT_LANGUAGE_ES] = {
        "MUÉVETE CON %s",
        "RECOGE UN ARMA NUEVA CON %s",
        "APUNTA CON %s. DISPARA CON %s",
        "CAMBIA DE ARMA CON %s#¡PRUEBA UN PAR DE VECES!",
        "USA TU HABILIDAD CON %s#¡PRUEBA A VER!",
        "¡EA! ¡PUES YA ESTARÍA!",
    },
    [NT_LANGUAGE_PT] = {
        "USE %s PARA CAMINHAR",
        "PEGUE UMA ARMA NOVA COM %s",
        "MIRE COM %s E ATIRE COM %s",
        "USE %s PARA TROCAR DE ARMAS#EXPERIMENTE ALGUMAS VEZES!",
        "USE %s PARA ACIONAR A HABILIDADE#EXPERIMENTE!",
        "BELEZA, SEGUINDO EM FRENTE!",
    },
    [NT_LANGUAGE_RU] = {
        "ХОДИТЕ С ПОМОЩЬЮ %s",
        "ВОЗЬМИТЕ ОРУЖИЕ КНОПКОЙ %s",
        "ЦЕЛЬТЕСЬ С ПОМОЩЬЮ %s,#СТРЕЛЯЙТЕ КНОПКОЙ %s",
        "МЕНЯЙТЕ ОРУЖИЕ КНОПКОЙ %s#ПОПРОБУЙТЕ НЕСКОЛЬКО РАЗ!",
        "АКТИВИРУЙТЕ СПОСОБНОСТЬ#КНОПКОЙ %s#ПОПРОБУЙТЕ!",
        "КРУТО, МЫ ЗАКОНЧИЛИ!",
    },
};

static void tutorial_text(char *out, size_t size, unsigned step)
{
    const bool en = g_language != NT_LANGUAGE_ES;
    const char *format = TUTORIAL_TEXT[(unsigned)g_language][step - 1u];
    const char *first = "CIRCLE PAD", *second = "";
    if (step == NT_TUT_PICKUP) first = nt_button_name(g_settings.percent[NT_SETTING_KEY_PICKUP]);
    else if (step == NT_TUT_SHOOT) {
        /* both, so that an Old 3DS player knows the stylus aims too */
        first = g_language == NT_LANGUAGE_ES ? "C-STICK O PANTALLA TACTIL" :
            (en ? "C-STICK OR TOUCH SCREEN" : "C-STICK / TOUCH");
        second = nt_button_name(g_settings.percent[NT_SETTING_KEY_FIRE]);
    } else if (step == NT_TUT_SWAP) first = nt_button_name(g_settings.percent[NT_SETTING_KEY_SWAP]);
    else if (step == NT_TUT_POWER) first = nt_button_name(g_settings.percent[NT_SETTING_KEY_ACTIVE]);
    (void)snprintf(out, size, format, first, second);
}

/* TutCont/Draw_64: the black bar at the bottom with the current instruction ('#' breaks the line). */
static void draw_tutorial(void)
{
    char text[192], *line = text, *next;
    float y;
    unsigned lines = 1u, i;
    if (!g_tutorial.active || g_tutorial.portal || !g_start_mode_confirmed || g_paused) return;
    tutorial_text(text, sizeof(text), g_tutorial.step);
    for (i = 0u; text[i]; ++i) if (text[i] == '#') ++lines;
    y = 240.0f - 8.0f - 14.0f * (float)lines;
    C2D_Flush();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C2D_DrawRectSolid(0.0f, y - 6.0f, 0.99f, 400.0f, 246.0f - y, C2D_Color32(0, 0, 0, 255));
    while (line) {
        next = strchr(line, '#');
        if (next) *next++ = '\0';
        (void)draw_centered_text(200.0f, y, line, 390.0f, C2D_Color32(255, 255, 255, 255));
        y += 14.0f;
        line = next;
    }
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}

/* A new game frame: what the player just did, then the lesson's clock. */
static void tutorial_frame(const NtGameInput *input)
{
    static size_t weapon;
    static uint16_t secondary, reload;
    NtTutorialAction action;
    if (!g_tutorial.active) return;
    if (hypotf(input->move_x, input->move_y) > 0.2f) nt_tutorial_event(&g_tutorial, NT_TUT_WALK);
    if (g_game.run_ticks > 2u) {
        const bool changed = g_game.weapon_index != weapon || g_game.secondary_weapon_id != secondary;
        if (changed) nt_tutorial_event(&g_tutorial, input->change_weapon ? NT_TUT_SWAP : NT_TUT_PICKUP);
        if ((input->fire_pressed || input->fire_held) && g_game.reload_frames > reload)
            nt_tutorial_event(&g_tutorial, NT_TUT_SHOOT);
    }
    if (input->ability_pressed || input->ability_held) nt_tutorial_event(&g_tutorial, NT_TUT_POWER);
    weapon = g_game.weapon_index;
    secondary = g_game.secondary_weapon_id;
    reload = g_game.reload_frames;
    action = nt_tutorial_tick(&g_tutorial);
    if (action == NT_TUT_SPAWN_CHEST) {
        const NtEntity *player = nt_game_player(&g_game);
        unsigned k;
        for (k = 0u; player && k < 8u; ++k) {
            const float a = (float)k * 0.785398f;
            const float x = player->x + cosf(a) * 48.0f, y = player->y + sinf(a) * 48.0f;
            if (game_floor(NULL, x, y) || k == 7u) {
                (void)nt_game_add_pickup(&g_game, NT_PICKUP_WEAPON_CHEST, game_floor(NULL, x, y) ? x : player->x,
                    game_floor(NULL, x, y) ? y : player->y, 12.0f, 0u, 0);
                break;
            }
        }
    } else if (action == NT_TUT_OPEN_PORTAL) {
        g_game.portal_candidate_x = (float)g_level.start_x * 32.0f + 16.0f;
        g_game.portal_candidate_y = (float)g_level.start_y * 32.0f + 16.0f;
        g_game.portal_candidate_delay = 0u;
        g_game.portal_candidate_corpse_index = NT_GAME_CORPSE_CAPACITY;
        g_game.portal_candidate_valid = true;
        g_game.tutorial_hold = 0u;
    }
}

/* TutCont saves the option as done; entering its portal restarts the game (Portal/Alarm_1.gml). */
static void tutorial_finish(void)
{
    g_tutorial.active = false;
    g_settings.percent[NT_SETTING_TUTORIAL] = 0u;
    save_settings();
    g_paused = false;
    g_start_mode_confirmed = false;
    g_start_mode_cursor = 0u;
    nt_game_clear_transients(&g_game);
}

/* GenCont with TutCont: a small closed room with four practice targets and nothing else. */
static void tutorial_room(void)
{
    NtRng rng;
    int w, h, x, y;
    const int cx = MAP_W / 2, cy = MAP_H / 2;
    nt_rng_seed(&rng, g_seed ^ 0x70704141u);
    w = 3 + (int)nt_rng_bounded(&rng, 2u);
    h = 3 + (int)nt_rng_bounded(&rng, 2u);
    memset(g_tiles, 0, sizeof(g_tiles));
    memset(g_candidate_flags, 0, sizeof(g_candidate_flags));
    memset(&g_level, 0, sizeof(g_level));
    for (x = -w; x <= w; ++x)
        for (y = -h; y <= h; ++y) {
            if (abs(x) == w && abs(y) == h && nt_rng_bounded(&rng, 3u)) continue;
            g_tiles[(size_t)(cy + y) * MAP_W + (size_t)(cx + x)] = NT_TILE_FLOOR;
        }
    g_level.start_x = g_level.exit_x = (uint16_t)cx;
    g_level.start_y = g_level.exit_y = (uint16_t)cy;
    g_level.area_id = 1;
    g_level.subarea = 1u;
    g_generation_ok = true;
}

static void tutorial_targets(void)
{
    unsigned i;
    for (i = 0u; i < 4u; ++i) { /* the floor nearest to 196 px at 45, 135, 225 and 315 degrees */
        const float a = 0.785398f + (float)i * 1.570796f;
        const float wx = ((float)g_level.start_x * 32.0f) + cosf(a) * 196.0f;
        const float wy = ((float)g_level.start_y * 32.0f) - sinf(a) * 196.0f;
        float best = 1.0e9f, bx = 0.0f, by = 0.0f;
        size_t c;
        for (c = 0u; c < MAP_CELLS; ++c) {
            const float x = (float)(c % MAP_W) * 32.0f, y = (float)(c / MAP_W) * 32.0f;
            if (g_tiles[c] != NT_TILE_FLOOR || hypotf(x - wx, y - wy) >= best) continue;
            best = hypotf(x - wx, y - wy);
            bx = x + 16.0f;
            by = y + 16.0f;
        }
        if (best < 1.0e9f) (void)nt_game_spawn_enemy(&g_game, "TutorialTarget", bx, by, g_level_seed + i);
    }
}
