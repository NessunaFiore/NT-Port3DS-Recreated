/* Weather, loading, level-up and menu screens.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

static void update_weather(NtWeather *weather, int area, u64 *last_ms, float left, float top,
    NtWeatherFloorFn is_floor, bool running)
{
    const u64 now = osGetTime();
    if (weather->area != area || !weather->rng) {
        nt_weather_init(weather, area, (uint32_t)svcGetSystemTick() | 1u);
        *last_ms = now;
    }
    if (!running || now - *last_ms > 200u) *last_ms = running ? now - 200u : now;
    while (running && now - *last_ms >= 33u) {
        nt_weather_step(weather, left, top, 400.0f, 240.0f, is_floor, NULL);
        *last_ms += 33u;
        if (weather->drip_sound)
            nt_sfx_push(&g_game.sfx, NT_SND_sndSewerDrip, NT_SFX_PLAY, 0.1f, 1.0f, 0.0f);
    }
}

static void draw_weather(bool sky, float left, float top, float depth)
{
    static const struct { const char *name; float cx, cy; } styles[NT_WEATHER_KIND_COUNT] = {
        {"Wind", 0.5f, 0.5f}, {"WindNight", 0.5f, 0.5f}, {"SnowFlake", 0.5f, 0.5f},
        {"RainDrop", 0.0f, 1.0f}, {"RainSplash", 0.5f, 0.5f}, {"Drip", 0.5f, 0.875f},
        {"CheeseDrip", 0.5f, 0.875f}, {"CaveSparkle", 0.5f, 0.5f}
    };
    unsigned i;
    for (i = 0u; i < NT_WEATHER_CAPACITY; ++i) {
        const NtWeatherParticle *p = &g_weather.particles[i];
        const NtPortalAtlasEntry *entry;
        C2D_Sprite sprite;
        C2D_ImageTint tint;
        float x, y;
        if (!p->active || nt_weather_is_sky(p->kind) != sky) continue;
        x = floorf(p->x + p->dx - left + 0.5f);
        y = floorf(p->y - p->dy - top + 0.5f);
        if (x < -32.0f || y < -32.0f || x > 432.0f || y > 272.0f) continue;
        entry = nt_portal_atlas_find(styles[p->kind].name);
        if (!entry || !entry->idle_count || !g_portal_sheet) continue;
        C2D_SpriteFromSheet(&sprite, g_portal_sheet,
            entry->idle_frame + (unsigned)p->frame % entry->idle_count);
        if (!sprite.image.subtex) continue;
        C2D_SpriteSetCenter(&sprite, styles[p->kind].cx, styles[p->kind].cy);
        C2D_SpriteSetPos(&sprite, x, y);
        C2D_SpriteSetDepth(&sprite, depth);
        C2D_AlphaImageTint(&tint, p->alpha);
        C2D_DrawSpriteTinted(&sprite, &tint);
    }
}

/* TopCont/Draw_0.gml:1-37: a 480x360 haze over the sewers, drifting left, at FOG_ALPHA 0.1. */
static void draw_fog(float left, float top)
{
    static C2D_SpriteSheet sheet;
    const int area = g_game.current_area_id;
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    float x0, y0;
    int i, j;
    if (area != 2 && area != 102) return;
    if (!sheet) sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_fog.t3x");
    if (!sheet || C2D_SpriteSheetCount(sheet) < 2u) return;
    C2D_SpriteFromSheet(&sprite, sheet, area == 102 ? 1u : 0u);
    if (!sprite.image.subtex) return;
    C2D_AlphaImageTint(&tint, 0.1f);
    x0 = floorf(left / 480.0f) * 480.0f + 480.0f - floorf(fmodf((float)g_game.run_ticks * 0.5f, 480.0f)) - left;
    y0 = floorf(top / 360.0f) * 360.0f - top;
    for (i = -1; i <= 1; ++i)
        for (j = -1; j <= 1; ++j) {
            const float x = floorf(x0 + (float)i * 480.0f), y = floorf(y0 + (float)j * 360.0f);
            if (x >= 400.0f || y >= 240.0f || x + 480.0f <= 0.0f || y + 360.0f <= 0.0f) continue;
            C2D_SpriteSetPos(&sprite, x, y);
            C2D_SpriteSetDepth(&sprite, 0.0f);
            C2D_DrawSpriteTinted(&sprite, &tint);
        }
}

static void stop_boss_intro(void)
{
    g_intro.active = false;
    if (g_intro_sheet) {
        C2D_SpriteSheetFree(g_intro_sheet);
        g_intro_sheet = NULL;
    }
}

static void start_boss_intro_if_any(void)
{
    if (!g_settings.percent[NT_SETTING_BOSS_INTRO]) return;
    const int boss = nt_game_next_boss_intro(&g_game, g_intro_seen);
    const int art = boss < 0 ? -1 : nt_boss_intro_art((uint8_t)boss);
    char path[40];
    if (art < 0 || g_debug_map_mode) return;
    stop_boss_intro();
    snprintf(path, sizeof(path), "romfs:/gfx/nt3ds_intro_%d.t3x", art);
    g_intro_sheet = C2D_SpriteSheetLoad(path);
    if (!g_intro_sheet) return;
    nt_boss_intro_start(&g_intro, (uint8_t)art);
    nt_sfx_push(&g_game.sfx, NT_SND_sndBossIntroIn, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
}

static void draw_intro_frame(size_t frame, float x, float y, float center_x, float center_y,
    float depth)
{
    C2D_Sprite sprite;
    if (!g_intro_sheet || frame >= C2D_SpriteSheetCount(g_intro_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_intro_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, center_x, center_y);
    C2D_SpriteSetPos(&sprite, floorf(x + 0.5f), y);
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

/* objects/UberCont/Draw_0.gml:1-64 on the 400x240 screen. */
static void draw_boss_intro(void)
{
    const uint8_t art = g_intro.art;
    /* Lil Hunter's successors draw their second layer in front, slower. */
    const bool front_layer = art == 4u || art >= 6u;
    if (!g_intro.active) return;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 178));
    if (!front_layer)
        draw_intro_frame(0u, 200.0f + g_intro.boss_x * 1.6f, 0.0f, 0.5f, 0.0f, 0.91f);
    draw_intro_frame(1u, 200.0f + g_intro.boss_x, 0.0f, 0.5f, 0.0f, 0.92f);
    if (front_layer)
        draw_intro_frame(0u, 200.0f + g_intro.boss_x * 0.5f, 0.0f, 0.5f, 0.0f, 0.93f);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.94f, 400.0f, 28.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 212.0f, 0.94f, 400.0f, 28.0f, C2D_Color32(0, 0, 0, 255));
    if (g_intro.show_name) {
        draw_intro_frame(3u + g_intro.splat, 200.0f, 120.0f, 30.0f / 196.0f, 60.0f / 96.0f, 0.95f);
        draw_intro_frame(2u, 200.0f + g_intro.name_x, 120.0f, 40.0f / 181.0f, 37.0f / 75.0f, 0.96f);
    }
}

/* Vertex of a spiral layer, rotated like GML image_angle (counter-clockwise on screen). */
static void spiral_point(float cx, float cy, float c, float sn, float x, float y, float *ox, float *oy)
{
    *ox = cx + x * c + y * sn;
    *oy = cy - x * sn + y * c;
}

/* sprSpiral drawn as geometry (same colours and hole as the sprite), so its diagonal
   edges stay straight at 25x instead of turning into saw teeth. */
/* The stats page draws the tunnel on both screens: without the edge fades, which are two
   thirds of its triangles, it keeps the frame rate on an Old 3DS. */
static void draw_spiral_layer(const NtSpiralLayer *layer, int area, float ox, float oy)
{
    const bool idpd = area == 106;
    const float scale = layer->scale * 10.0f;
    const float outer = (idpd ? 64.0f : 32.0f) * scale;
    const float inner = (idpd ? 30.5f : 11.0f) * scale;
    /* The purple tunnel is drawn like the IDPD one: round hole and one colour per ring (the two shades
       of sprSpiral made a row of saw teeth where they met). Vault (100) keeps its two greens. */
    const bool smooth = !idpd && area != 100;
    const bool round = idpd || smooth || layer->round_hole;
    /* citro2d keeps ~16k triangles per frame for both screens. 24 segments plus fringes was ~15k for the
       tunnel alone: the top screen ate the budget and the bottom one lost every ring born after the
       first, leaving a black hole. Segments now follow the size of the hole (about 3k per screen). */
    const unsigned segments = !round ? 4u : (inner < 30.0f ? 8u : inner < 80.0f ? 12u : inner < 150.0f ? 16u : 24u);
    const bool fringe = !g_spiral_lite && (!round || idpd);
    const float keep = 1.0f - nt_spiral_shade(layer);
    const float radians = (layer->angle + 45.0f) * 0.01745329252f;
    const float c = cosf(radians), sn = sinf(radians);
    const float cx = ox + layer->x, cy = oy + layer->y;
    u32 flat, side;
    unsigned i;
    if (inner > 340.0f || outer < 0.5f) return; /* the hole already covers the screen */
    if (g_spiral_lite && (inner > 260.0f || outer < 6.0f)) return; /* off screen, or a dot */
    {   /* the hole already swallows the farthest corner of the screen: nothing of this ring shows */
        const float fx = cx > 200.0f ? cx : 400.0f - cx, fy = cy > 120.0f ? cy : 240.0f - cy;
        if (inner > sqrtf(fx * fx + fy * fy)) return;
    }
    if (idpd) {
        flat = side = C2D_Color32((u8)(14.0f * keep), (u8)(19.0f * keep), (u8)(134.0f * keep), 255);
    } else if (area == 100) {
        flat = C2D_Color32((u8)(75.0f * keep), (u8)(99.0f * keep), (u8)(3.0f * keep), 255);
        side = C2D_Color32((u8)(136.0f * keep), (u8)(182.0f * keep), (u8)(2.0f * keep), 255);
    } else if (smooth) {
        flat = side = C2D_Color32((u8)(58.5f * keep), (u8)(24.5f * keep), (u8)(80.5f * keep), 255);
    } else {
        flat = C2D_Color32((u8)(49.0f * keep), (u8)(20.0f * keep), (u8)(67.0f * keep), 255);
        side = C2D_Color32((u8)(68.0f * keep), (u8)(29.0f * keep), (u8)(94.0f * keep), 255);
    }
    for (i = 0u; i < segments; ++i) {
        const float a0 = (45.0f + 360.0f * (float)i / (float)segments) * 0.01745329252f;
        const float a1 = (45.0f + 360.0f * (float)(i + 1u) / (float)segments) * 0.01745329252f;
        const float am = (a0 + a1) * 0.5f;
        const u32 color = fabsf(sinf(am)) > fabsf(cosf(am)) ? flat : side;
        float px[4], py[4];
        unsigned k;
        for (k = 0u; k < 2u; ++k) {
            const float ang = k ? a1 : a0;
            const float ux = cosf(ang), uy = sinf(ang);
            const float m = fmaxf(fabsf(ux), fabsf(uy)); /* point on the square border */
            const float r = round ? inner : inner / m;
            spiral_point(cx, cy, c, sn, ux * outer / m, uy * outer / m, &px[k], &py[k]);
            spiral_point(cx, cy, c, sn, ux * r, uy * r, &px[k + 2u], &py[k + 2u]);
        }
        C2D_DrawTriangle(px[0], py[0], color, px[1], py[1], color, px[2], py[2], color, 0.0f);
        C2D_DrawTriangle(px[1], py[1], color, px[3], py[3], color, px[2], py[2], color, 0.0f);
        if (!fringe) continue;
        /* The 3DS does not antialias: fade a 1.5 px fringe over the hole, the rim and
           the seam between the two shades. */
        {
            const u32 clear = color & 0x00FFFFFFu;
            const float ux0 = cosf(a0), uy0 = sinf(a0), ux1 = cosf(a1), uy1 = sinf(a1);
            const float m0 = fmaxf(fabsf(ux0), fabsf(uy0)), m1 = fmaxf(fabsf(ux1), fabsf(uy1));
            const float r0 = round ? inner : inner / m0, r1 = round ? inner : inner / m1;
            float qx0, qy0, qx1, qy1;
            if (r0 > 2.0f) {
                spiral_point(cx, cy, c, sn, ux0 * (r0 - 1.5f), uy0 * (r0 - 1.5f), &qx0, &qy0);
                spiral_point(cx, cy, c, sn, ux1 * (r1 - 1.5f), uy1 * (r1 - 1.5f), &qx1, &qy1);
                C2D_DrawTriangle(px[2], py[2], color, px[3], py[3], color, qx0, qy0, clear, 0.0f);
                C2D_DrawTriangle(px[3], py[3], color, qx1, qy1, clear, qx0, qy0, clear, 0.0f);
            }
            if (outer < 300.0f) {
                spiral_point(cx, cy, c, sn, ux0 * (outer / m0 + 1.5f), uy0 * (outer / m0 + 1.5f), &qx0, &qy0);
                spiral_point(cx, cy, c, sn, ux1 * (outer / m1 + 1.5f), uy1 * (outer / m1 + 1.5f), &qx1, &qy1);
                C2D_DrawTriangle(px[0], py[0], color, px[1], py[1], color, qx0, qy0, clear, 0.0f);
                C2D_DrawTriangle(px[1], py[1], color, qx1, qy1, clear, qx0, qy0, clear, 0.0f);
            }
            if (!round && flat != side) {
                const u32 other = color == flat ? side : flat;
                const u32 half = (other & 0x00FFFFFFu) | 0x80000000u;
                const float ox = -uy0 * 1.5f, oy = ux0 * 1.5f; /* into this trapezoid */
                spiral_point(cx, cy, c, sn, ux0 * outer / m0 + ox, uy0 * outer / m0 + oy, &qx0, &qy0);
                spiral_point(cx, cy, c, sn, ux0 * r0 + ox, uy0 * r0 + oy, &qx1, &qy1);
                C2D_DrawTriangle(px[0], py[0], half, px[2], py[2], half, qx0, qy0, other & 0x00FFFFFFu, 0.0f);
                C2D_DrawTriangle(px[2], py[2], half, qx1, qy1, other & 0x00FFFFFFu,
                    qx0, qy0, other & 0x00FFFFFFu, 0.0f);
            }
        }
    }
}

static void draw_spiral_sprite(C2D_SpriteSheet sheet, unsigned frame, float x, float y,
    float center_x, float scale, float degrees, float black)
{
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&sprite, sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, center_x, 0.5f);
    C2D_SpriteSetPos(&sprite, x, y);
    C2D_SpriteSetScale(&sprite, scale, scale);
    C2D_SpriteSetRotation(&sprite, -degrees * 0.01745329252f);
    C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255),
        black < 0.0f ? 0.0f : (black > 1.0f ? 1.0f : black));
    C2D_DrawSpriteTinted(&sprite, &tint);
}

/* scripts/scrDrawSpiral: tunnel, lightning, area debris and the spinning character. */
/* scrDrawSpiral: the run's crown circles the mutant inside the portal. */
static void draw_spiral_crown(float angle, float ox, float oy)
{
    static const unsigned idle[12] = {
#define NT_CROWN_IDLE(n) NT_EXTRA_CROWN##n##_IDLE_FRAME
        NT_CROWN_IDLE(2), NT_CROWN_IDLE(3), NT_CROWN_IDLE(4), NT_CROWN_IDLE(5), NT_CROWN_IDLE(6),
        NT_CROWN_IDLE(7), NT_CROWN_IDLE(8), NT_CROWN_IDLE(9), NT_CROWN_IDLE(10),
        NT_CROWN_IDLE(11), NT_CROWN_IDLE(12), NT_CROWN_IDLE(13)
#undef NT_CROWN_IDLE
    };
    const unsigned id = g_game.players[0].crown_id;
    const float radius = 15.0f + sinf(angle / 60.0f) * 4.0f;
    const float heading = (-angle / 5.3f) * 0.01745329252f; /* lengthdir: degrees, y up */
    if (id < 2u || id > 13u) return;
    draw_spiral_sprite(extra_sheet(), idle[id - 2u], ox + cosf(heading) * radius,
        oy - sinf(heading) * radius, 0.5f, 0.6f + sinf(angle / 200.0f) / 4.0f, -angle * 2.2f, 0.0f);
}

static void draw_spiral(const NtSpiral *spiral, int area, float ox, float oy, bool character)
{
    const NtPortalAtlasEntry *lightning = nt_portal_atlas_find("PortalLightning");
    const NtCharacterAtlasSprite *cspr = nt_character_sprite_find(g_game.player_race_id);
    const NtPortalAtlasEntry *bits, *dust;
    char name[16];
    size_t n;
    for (n = 0u; n < NT_SPIRAL_CAPACITY; ++n) { /* oldest (largest) first */
        const NtSpiralLayer *layer = &spiral->layers[(spiral->next + n) % NT_SPIRAL_CAPACITY];
        if (!layer->active) continue;
        draw_spiral_layer(layer, area, ox, oy);
    }
    /* scrDrawSpiral draws each bolt just under its own ring, where every smaller ring born later
       hides it: only a sliver at the very centre stayed visible. They go over the tunnel here. */
    for (n = 0u; lightning && lightning->idle_count && n < NT_SPIRAL_CAPACITY; ++n) {
        const NtSpiralLayer *layer = &spiral->layers[(spiral->next + n) % NT_SPIRAL_CAPACITY];
        if (!layer->active || layer->lanim <= 0.0f || layer->lanim >= 6.0f) continue;
        draw_spiral_sprite(g_portal_sheet,
            lightning->idle_frame + (unsigned)layer->lanim % lightning->idle_count,
            ox + layer->x, oy + layer->y, 180.0f / 176.0f, layer->scale,
            layer->angle + layer->langle, 0.4f - layer->scale * 0.5f);
    }
    snprintf(name, sizeof(name), "Debris%d", area);
    bits = nt_portal_atlas_find(name);
    if (bits && strcmp(bits->name, name) != 0) bits = NULL; /* find() falls back to entry 0 */
    dust = nt_portal_atlas_find("Dust");
    for (n = 0u; n < NT_SPIRAL_DEBRIS_CAPACITY; ++n) {
        const NtSpiralDebris *d = &spiral->debris[n];
        const NtPortalAtlasEntry *entry = d->dust ? dust : bits;
        if (!d->active || !entry || !entry->idle_count) continue;
        draw_spiral_sprite(g_portal_sheet,
            entry->idle_frame + (unsigned)d->frame % entry->idle_count,
            ox + d->x, oy + d->y, 0.5f, d->scale * 1.5f, d->rotation,
            (1.0f - d->scale) * 0.6f);
    }
    if (!character || spiral->closing) return;
    draw_spiral_crown(spiral->angle, ox, oy);
    if (cspr && cspr->hurt_count)
        draw_spiral_sprite(g_char_sheet, cspr->hurt_frame + (cspr->hurt_count > 1u ? 1u : 0u),
            ox, oy, 0.5f, 0.8f + sinf(spiral->angle / 200.0f) / 5.0f,
            -spiral->angle * 2.0f, 0.0f);
    /* The partner spins beside: 8, 6 pixels off and 50 degrees ahead (scrDrawSpiral). */
    if (g_game.active_player_count > 1u) {
        const bool swapped = g_game.partner_in_turn != 0u;
        const NtCharacterAtlasSprite *other;
        nt_game_draw_swap_partner(&g_game, !swapped);
        other = nt_character_sprite_find(g_game.player_race_id);
        nt_game_draw_swap_partner(&g_game, swapped);
        if (other && other->hurt_count)
            draw_spiral_sprite(g_char_sheet, other->hurt_frame + (other->hurt_count > 1u ? 1u : 0u),
                ox + 8.0f, oy + 6.0f, 0.5f, 0.8f + sinf((spiral->angle + 50.0f) / 200.0f) / 5.0f,
                -(spiral->angle + 50.0f) * 2.0f, 0.0f);
    }
}

static void draw_loading_spiral(void)
{
    draw_spiral(&g_spiral, current_area_id(), 200.0f, 120.0f, true);
}

static bool title_menu_active(void)
{
    return g_language_confirmed && !g_start_mode_confirmed && !g_gallery_mode &&
        !g_char_select_mode;
}

/* Loads the title atlas while it is on screen and runs its 30 Hz clock. */
static void update_title(void)
{
    const bool wanted = g_title_credits || !g_language_confirmed || title_menu_active();
    const u64 now = osGetTime();
    if (!wanted) {
        if (g_title_sheet) {
            C2D_SpriteSheetFree(g_title_sheet);
            g_title_sheet = NULL;
            g_title_settings = false;
        }
        return;
    }
    if (!g_title_sheet) {
        g_title_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_title.t3x");
        nt_spiral_init(&g_title_spiral, 1);
        g_title_ticks = g_title_logo_shown && !g_title_credits ? NT_TITLE_LOGO_DONE : 0u;
        g_title_ms = now;
        if (g_title_credits)
            nt_sfx_push(&g_game.sfx, NT_SND_sndVlambeer, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
    }
    if (now - g_title_ms > 200u) g_title_ms = now - 200u;
    while (now - g_title_ms >= 33u) {
        unsigned before, after;
        g_title_ms += 33u;
        before = nt_title_logo_frame(g_title_ticks);
        ++g_title_ticks;
        after = nt_title_logo_frame(g_title_ticks);
        nt_spiral_step(&g_title_spiral);
        if (!g_title_credits && g_title_ticks >= NT_TITLE_LOGO_DONE) g_title_logo_shown = true;
        if (g_save_notice) {
            if (g_title_ticks >= NT_TITLE_CREDITS_TICKS / 2u) {
                g_save_notice = false;
                g_title_ticks = 0u;
            }
        } else if (g_title_made) {
            if (g_title_ticks >= NT_TITLE_CREDITS_TICKS / 2u) {
                g_title_made = false;
                g_title_ticks = 0u;
                nt_sfx_push(&g_game.sfx, NT_SND_sndRestart, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
        } else if (g_title_credits) {
            if (g_title_ticks >= NT_TITLE_CREDITS_TICKS) {
                g_title_credits = false;
                g_title_ticks = 0u;
                nt_sfx_push(&g_game.sfx, NT_SND_sndRestart, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
        } else if (after != before) {
            if (after >= 7u) {
                nt_sfx_push(&g_game.sfx, NT_SND_sndShovel, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
                nt_sfx_push(&g_game.sfx, NT_SND_sndMeatExplo, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
                nt_sfx_push(&g_game.sfx, NT_SND_sndExplosion, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            } else {
                nt_sfx_push(&g_game.sfx, NT_SND_sndMachinegun, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
        }
    }
}

static void blend_additive(void)
{
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE,
        GPU_SRC_ALPHA, GPU_ONE);
}

static void blend_normal(void)
{
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
        GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

static void draw_ui_sprite(size_t frame, float x, float y, float depth, float alpha)
{
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    if (!g_ui_sheet || frame >= C2D_SpriteSheetCount(g_ui_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, floorf(x), floorf(y));
    C2D_SpriteSetDepth(&sprite, depth);
    if (alpha >= 1.0f) {
        C2D_DrawSprite(&sprite);
        return;
    }
    C2D_AlphaImageTint(&tint, alpha);
    C2D_DrawSpriteTinted(&sprite, &tint);
}

/* draw_text_bigname: brush font with a black outline, centred on (center_x, center_y). */
static const char *tr(NtStr id)
{
    return nt_str(id, g_settings.percent[NT_SETTING_LANGUAGE]);
}

static void draw_big_text(float center_x, float center_y, const char *text, u32 color)
{
    draw_big_fit(center_x, center_y, text, color, 312.0f);
}

static void draw_big_fit(float center_x, float center_y, const char *text, u32 color, float max_w)
{
    static const float outline[4][2] = {{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {2.0f, 2.0f}};
    const float full = nt_bigfont_width(text, NT_BIGFONT_SCALE);
    const float scale = full > max_w ? NT_BIGFONT_SCALE * max_w / full : NT_BIGFONT_SCALE;
    float x = floorf(center_x - nt_bigfont_width(text, scale) * 0.5f);
    const float y = floorf(center_y - 20.0f * scale);
    uint32_t code;
    if (!g_ui_sheet) return;
    while (text && (code = nt_bigfont_next(&text)) != 0u) {
        const int index = nt_bigfont_index(code);
        const NtBigGlyph *glyph = nt_bigfont_glyph(index);
        /* The atlas holds the 75 Latin frames first and the Cyrillic ones at its end. */
        const size_t frame = index < 75 ? (size_t)index : UI_CYRILLIC + (size_t)index - 75u;
        if (glyph && code != ' ' && frame < C2D_SpriteSheetCount(g_ui_sheet)) {
            C2D_Sprite sprite;
            C2D_ImageTint tint;
            unsigned i;
            C2D_SpriteFromSheet(&sprite, g_ui_sheet, frame);
            if (sprite.image.subtex) {
                const float left = x - (float)glyph->left * scale;
                C3D_TexSetFilter(sprite.image.tex, GPU_LINEAR, GPU_NEAREST);
                C2D_SpriteSetScale(&sprite, scale, scale);
                C2D_SpriteSetDepth(&sprite, 0.96f);
                C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), 1.0f);
                for (i = 0u; i < 4u; ++i) {
                    C2D_SpriteSetPos(&sprite, left + outline[i][0], y + outline[i][1]);
                    C2D_DrawSpriteTinted(&sprite, &tint);
                }
                C2D_PlainImageTint(&tint, color, 1.0f);
                C2D_SpriteSetPos(&sprite, left, y);
                C2D_DrawSpriteTinted(&sprite, &tint);
            }
        }
        x += (float)(glyph ? glyph->width + 2u : 12u) * scale;
    }
}

/* Bloom of the GML Draw events (bm_add), as soft discs over the finished frame. */
static void collect_glow(NtGameDrawKind kind, float x, float y)
{
    float radius;
    u32 rgb;
    switch (kind) {
    case NT_GAME_DRAW_BULLET:
    case NT_GAME_DRAW_PELLET: radius = 11.0f; rgb = C2D_Color32(255, 210, 90, 0); break;
    case NT_GAME_DRAW_PLAYER_PROJ:
    case NT_GAME_DRAW_ALLY_BULLET: radius = 11.0f; rgb = C2D_Color32(255, 235, 180, 0); break;
    case NT_GAME_DRAW_PLASMA:
    case NT_GAME_DRAW_PLASMA_IMPACT: radius = 20.0f; rgb = C2D_Color32(90, 255, 90, 0); break;
    case NT_GAME_DRAW_ENEMY_BULLET1:
    case NT_GAME_DRAW_ENEMY_BULLET2:
    case NT_GAME_DRAW_ENEMY_BULLET3:
    case NT_GAME_DRAW_ENEMY_BULLET4:
    case NT_GAME_DRAW_ENEMY_FLAK: radius = 12.0f; rgb = C2D_Color32(255, 110, 70, 0); break;
    case NT_GAME_DRAW_IDPD_BULLET:
    case NT_GAME_DRAW_POPO_PLASMA:
    case NT_GAME_DRAW_POPO_SLUG: radius = 14.0f; rgb = C2D_Color32(80, 160, 255, 0); break;
    case NT_GAME_DRAW_GUARDIAN_BULLET:
    case NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET:
    case NT_GAME_DRAW_BIG_GUARDIAN_BULLET: radius = 16.0f; rgb = C2D_Color32(230, 230, 90, 0); break;
    case NT_GAME_DRAW_HORROR_BULLET: radius = 14.0f; rgb = C2D_Color32(200, 90, 255, 0); break;
    case NT_GAME_DRAW_FIREBALL: radius = 14.0f; rgb = C2D_Color32(255, 140, 40, 0); break;
    case NT_GAME_DRAW_SMALL_EXPLOSION: radius = 26.0f; rgb = C2D_Color32(255, 170, 60, 0); break;
    case NT_GAME_DRAW_ENEMY_EXPLOSION:
    case NT_GAME_DRAW_FLOOR_EXPLOSION:
    case NT_GAME_DRAW_ROGUE_EXPLOSION: radius = 44.0f; rgb = C2D_Color32(255, 160, 50, 0); break;
    case NT_GAME_DRAW_GREEN_EXPLOSION: radius = 44.0f; rgb = C2D_Color32(90, 255, 90, 0); break;
    case NT_GAME_DRAW_PORTAL: radius = 40.0f; rgb = C2D_Color32(150, 90, 255, 0); break;
    case NT_GAME_DRAW_RAD: radius = 5.0f; rgb = C2D_Color32(110, 255, 80, 0); break;
    case NT_GAME_DRAW_BIG_RAD: radius = 9.0f; rgb = C2D_Color32(110, 255, 80, 0); break;
    case NT_GAME_DRAW_BULLET_HIT:
    case NT_GAME_DRAW_DEFLECT: radius = 10.0f; rgb = C2D_Color32(255, 220, 140, 0); break;
    case NT_GAME_DRAW_TRAP_FIRE:
    case NT_GAME_DRAW_BOSS_BLUE_FIRE: radius = 10.0f; rgb = C2D_Color32(255, 150, 60, 0); break;
    case NT_GAME_DRAW_TOXIC_GAS: radius = 14.0f; rgb = C2D_Color32(90, 220, 60, 0); break;
    case NT_GAME_DRAW_PLASMA_TRAIL: radius = 7.0f; rgb = C2D_Color32(90, 255, 90, 0); break;
    case NT_GAME_DRAW_MEAT_EXPLOSION: radius = 24.0f; rgb = C2D_Color32(255, 90, 70, 0); break;
    case NT_GAME_DRAW_POPO_EXPLOSION: radius = 44.0f; rgb = C2D_Color32(80, 160, 255, 0); break;
    case NT_GAME_DRAW_IDPD_PORTAL: radius = 32.0f; rgb = C2D_Color32(80, 160, 255, 0); break;
    default: return;
    }
    if (g_glow_count >= 64u || x < -radius || y < -radius ||
        x > 400.0f + radius || y > 240.0f + radius) return;
    g_glows[g_glow_count].x = x;
    g_glows[g_glow_count].y = y;
    g_glows[g_glow_count].radius = radius;
    /* Core alpha, carried in the colour. Rads pile up, so they stay at the GML 0.1. */
    g_glows[g_glow_count].rgb = rgb | C2D_Color32(0, 0, 0,
        kind == NT_GAME_DRAW_RAD || kind == NT_GAME_DRAW_BIG_RAD ? 24 : 34);
    ++g_glow_count;
}

static void draw_glows(void)
{
    static const float ring[11][2] = {{1.0f, 0.0f}, {0.809f, 0.588f}, {0.309f, 0.951f},
        {-0.309f, 0.951f}, {-0.809f, 0.588f}, {-1.0f, 0.0f}, {-0.809f, -0.588f},
        {-0.309f, -0.951f}, {0.309f, -0.951f}, {0.809f, -0.588f}, {1.0f, 0.0f}};
    unsigned i, k;
    if (!g_glow_count) return;
    blend_additive();
    for (i = 0u; i < g_glow_count; ++i) {
        const float x = g_glows[i].x, y = g_glows[i].y, r = g_glows[i].radius;
        const u32 core = g_glows[i].rgb, edge = core & C2D_Color32(255, 255, 255, 0);
        for (k = 0u; k < 10u; ++k)
            C2D_DrawTriangle(x, y, core, x + ring[k][0] * r, y + ring[k][1] * r, edge,
                x + ring[k + 1u][0] * r, y + ring[k + 1u][1] * r, edge, 0.0f);
    }
    blend_normal();
    g_glow_count = 0u;
}

/* Laser/Lightning Draw: the same sprite again, twice as thick, additive and faint. */
static void draw_beam_glow(C2D_Sprite beam)
{
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, C2D_Color32(255, 255, 255, 60), 0.0f);
    C2D_SpriteScale(&beam, 1.0f, 2.4f);
    blend_additive();
    C2D_DrawSpriteTinted(&beam, &tint);
    blend_normal();
}

/* Run time and zone, bottom right of the top screen like the original. */
static void draw_clock(void)
{
    const uint32_t ticks = g_game.play_ticks;
    const unsigned seconds = (unsigned)(ticks / 30u);
    float y = 228.0f;
    char line[24];
    if (g_settings.percent[NT_SETTING_CLOCK]) {
        snprintf(line, sizeof(line), "%02u:%02u.%02u", seconds / 60u, seconds % 60u,
            (unsigned)(ticks % 30u) * 100u / 30u);
        draw_pause_line(396.0f - nt_font_measure_width(1.0f, line), y, line, BIG_WHITE);
        y -= 11.0f;
    }
    if (!g_settings.percent[NT_SETTING_AREA]) return;
    nt_area_map_name(g_game.current_area_id, g_game.current_subarea, (unsigned)g_loops,
        line, sizeof(line));
    draw_pause_line(396.0f - nt_font_measure_width(1.0f, line), y, line, BIG_WHITE);
}

static void draw_title_frame(size_t frame, float x, float y, float depth)
{
    C2D_Sprite sprite;
    if (!g_title_sheet || frame >= C2D_SpriteSheetCount(g_title_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_title_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, floorf(x), floorf(y));
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

/* Vlambeer/Draw_0.gml mode 2: ten additive copies, alpha 0.1, jittered by orandom(4). */
static void draw_vlambeer_jitter(float x, float y)
{
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    NtRng rng;
    unsigned i;
    if (!g_title_sheet || !C2D_SpriteSheetCount(g_title_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_title_sheet, 0u);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_AlphaImageTint(&tint, 0.1f);
    nt_rng_seed(&rng, g_title_ticks + 1u);
    blend_additive();
    for (i = 0u; i < 10u; ++i) {
        const float dx = (float)nt_rng_bounded(&rng, 9u) - 4.0f;
        const float dy = (float)nt_rng_bounded(&rng, 9u) - 4.0f;
        C2D_SpriteSetPos(&sprite, floorf(x + dx), floorf(y + dy));
        C2D_DrawSpriteTinted(&sprite, &tint);
    }
    blend_normal();
}

static void draw_title_centered(float center_x, float y, const char *line)
{
    draw_pause_line(floorf(center_x - nt_font_measure_width(1.0f, line) * 0.5f), y, line,
        C2D_Color32(230, 240, 250, 255));
}

static void draw_title_top(void)
{
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    if (g_save_notice) { /* Vlambeer/Draw_0 mode 0 */
        draw_saving_icon(200.0f, 92.0f, g_title_ticks / 2u);
        (void)draw_centered_text(200.0f, 124.0f, tr(NT_STR_SAVE_NOTE), 380.0f, BIG_WHITE);
        return;
    }
    if (g_title_made) {
        draw_title_centered(200.0f, 112.0f, "DEVELOPED WITH DEVKITPRO");
        return;
    }
    if (g_title_credits) {
        draw_title_frame(0u, 200.0f, 120.0f, 0.0f);
        draw_vlambeer_jitter(200.0f, 120.0f);
        return;
    }
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    {
        const unsigned frame = nt_title_logo_frame(g_title_ticks);
        /* Logo/Draw_0: a short shake when the last frame slams in. */
        const float shake = frame >= 7u && g_title_ticks < NT_TITLE_LOGO_DONE + 6u ?
            (float)(g_title_ticks & 1u) * 4.0f - 2.0f : 0.0f;
        draw_title_frame(1u + frame, 200.0f + shake, 120.0f - shake, 0.5f);
        if (frame >= 7u) { /* Logo/Draw_0: eight faint copies, breathing */
            const float reach = 4.0f + sinf((float)g_title_ticks * 0.075f) * 2.5f;
            unsigned i;
            blend_additive();
            for (i = 0u; i < 8u; ++i) {
                const float a = (float)i * 0.785398f;
                draw_ui_sprite(UI_LOGO_GLOW, 200.0f + cosf(a) * reach,
                    120.0f - sinf(a) * reach, 0.55f, 0.07f);
            }
            blend_normal();
        }
    }
}

#define TITLE_ROW_Y 51.0f
#define TITLE_ROW_H 34.0f
#define TITLE_DEBUG_Y 222.0f

static void render_title_bottom(void)
{
    static const NtTitleItem rows[4] = {NT_TITLE_PLAY, NT_TITLE_COOP, NT_TITLE_SETTINGS,
        NT_TITLE_STATS};
    static const NtStr names[4] = {NT_STR_PLAY, NT_STR_COOP, NT_STR_SETTINGS, NT_STR_STATS};
    const bool english = g_language != NT_LANGUAGE_ES;
    const char *debug_names[3];
    unsigned i;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    if (g_save_notice) return;
    if (g_title_made) {
        draw_title_centered(160.0f, 112.0f, "BY NESSUNAFIORE");
        return;
    }
    if (g_title_credits) {
        static const char *const team[7] = {"VLAMBEER", "PAUL VEER", "JUKIO KALLIO",
            "JOONAS TURNER", "JUSTIN CHAN", "YELLOWAFTERLIFE", "PRESENT"};
        for (i = 0u; i < 7u; ++i)
            (void)draw_centered_text(160.0f, 40.0f + (float)i * 24.0f + (i == 6u ? 12.0f : 0.0f),
                team[i], 300.0f, i == 0u ? C2D_Color32(255, 240, 130, 255) : C2D_Color32(230, 240, 250, 255));
        return;
    }
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    if (!g_title_open) {
        if (g_title_ticks >= NT_TITLE_LOGO_DONE && (g_title_ticks / 15u) % 2u == 0u)
            draw_big_text(160.0f, 120.0f, tr(NT_STR_PRESS), BIG_WHITE);
        return;
    }
    if (osGetTime() - g_saved_ms < 1000u)
        draw_saving_icon(304.0f, 224.0f, (unsigned)(osGetTime() / 66u));
    for (i = 0u; i < 4u; ++i) /* behind every row (see render_pause_corners) */
        if (rows[i] != NT_TITLE_ITEM_COUNT && g_start_mode_cursor == (unsigned)rows[i])
            draw_menu_splat(160.0f, TITLE_ROW_Y + (float)i * TITLE_ROW_H);
    for (i = 0u; i < 4u; ++i) {
        const bool available = rows[i] != NT_TITLE_ITEM_COUNT;
        const bool selected = available && g_start_mode_cursor == (unsigned)rows[i];
        draw_big_text(160.0f, TITLE_ROW_Y + (float)i * TITLE_ROW_H - (selected ? 2.0f : 0.0f),
            tr(names[i]), !available ? BIG_DARK : selected ? BIG_WHITE : BIG_GRAY);
    }
    debug_names[0] = "DEBUG";
    draw_title_centered(160.0f, TITLE_DEBUG_Y, debug_names[0]);
    if (g_selftest_ticks) {
        char line[48];
        const bool same = g_selftest_a == g_selftest_b;
        const bool host = g_selftest_a == NT_REPLAY_SELFTEST_HOST_HASH && same;
        C2D_DrawRectSolid(8.0f, 18.0f, 0.93f, 304.0f, 62.0f, C2D_Color32(0, 0, 0, 220));
        snprintf(line, sizeof(line), "RUN 1: %08lX", (unsigned long)g_selftest_a);
        draw_pause_line(14.0f, 22.0f, line, C2D_Color32(255, 255, 255, 255));
        snprintf(line, sizeof(line), "RUN 2: %08lX", (unsigned long)g_selftest_b);
        draw_pause_line(14.0f, 34.0f, line, C2D_Color32(255, 255, 255, 255));
        snprintf(line, sizeof(line), "PC:    %08lX", (unsigned long)NT_REPLAY_SELFTEST_HOST_HASH);
        draw_pause_line(14.0f, 46.0f, line, C2D_Color32(255, 255, 255, 255));
        draw_pause_line(14.0f, 60.0f, !same ? "RUN 1 AND 2 DIFFER" : host ? "OK: SAME AS PC" : "SAME TWICE, DIFFERENT FROM PC",
            !same ? C2D_Color32(255, 120, 120, 255) : host ? C2D_Color32(140, 255, 140, 255) : C2D_Color32(255, 220, 120, 255));
    }
    if (g_start_mode_cursor == (unsigned)NT_TITLE_DEBUG_RUN)
        C2D_DrawRectSolid(130.0f,
            TITLE_DEBUG_Y + 11.0f, 0.95f, 60.0f, 2.0f, C2D_Color32(255, 240, 130, 255));
    if (!g_audio_ready)
        draw_pause_line(8.0f, 4.0f, english ? "No audio: dspfirm.cdc" : "Sin audio: dspfirm.cdc",
            C2D_Color32(255, 150, 120, 255));
}

/* One tick of the spiral plus the sounds it asks for. */
static void step_loading_spiral(void)
{
    nt_spiral_step(&g_spiral);
    if (g_spiral.lightning_started)
        nt_sfx_push(&g_game.sfx, (uint16_t)(NT_SND_sndPortalLightning1 + g_spiral.time % 8u),
            NT_SFX_PLAY, 0.1f, 1.0f, 0.0f);
    if (g_spiral.debris_flyby)
        nt_sfx_push(&g_game.sfx, (uint16_t)(NT_SND_sndPortalFlyby1 + g_spiral.time % 4u),
            NT_SFX_PLAY, 0.1f, 1.0f, 0.0f);
}

/* GenCont/Create_0.gml: scrTips() picks one line for the whole loading screen. */
static char g_load_tip[200];
static unsigned g_load_total;

static unsigned load_rand(unsigned n)
{
    static uint32_t s;
    if (!s) s = (uint32_t)osGetTime() | 1u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return n ? s % n : 0u;
}

static const char *tip_text(NtTipKind kind, unsigned arg, bool any_arg, unsigned language)
{
    unsigned i, count = 0u, pick;
    for (i = 0u; i < nt_tip_count; ++i)
        if (nt_tips[i].kind == kind && (any_arg || nt_tips[i].arg == arg)) ++count;
    if (!count) return NULL;
    pick = load_rand(count);
    for (i = 0u; i < nt_tip_count; ++i)
        if (nt_tips[i].kind == kind && (any_arg || nt_tips[i].arg == arg) && pick-- == 0u)
            return nt_tips[i].text[language < 6u ? language : 0u];
    return NULL;
}

static void choose_loading_tip(void)
{
    /* scrTips.gml: choose(0 x7, 1 x4, 2 x2, 3, 4, 5, 6, 7), retried while the line stays empty. */
    static const uint8_t types[18] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 4, 5, 6, 7};
    const unsigned language = g_settings.percent[NT_SETTING_LANGUAGE];
    const NtEntity *pl = nt_game_player(&g_game);
    const char *text = NULL;
    unsigned attempt;
    for (attempt = 0u; attempt < 24u && (!text || !*text); ++attempt) {
        const unsigned type = g_start_mode_confirmed ? types[load_rand(18u)] : 0u;
        text = NULL;
        switch (type) {
        case 0: text = tip_text(NT_TIP_GENERAL, 0u, true, language); break;
        case 1: text = tip_text(NT_TIP_AREA, (unsigned)current_area_id(), false, language); break;
        case 2:
            if (g_game.level >= 10u && load_rand(5u) < 1u)
                text = tip_text(NT_TIP_ULTRA, g_game.player_race_id, false, language);
            else
                text = tip_text(NT_TIP_RACE, g_game.player_race_id, false, language);
            break;
        case 3:
            if (g_game.primary_cursed && load_rand(10u) < 1u) {
                text = tip_text(NT_TIP_CURSE, 0u, true, language);
            } else {
                const NtWeaponData *w = nt_game_current_weapon(&g_game);
                if (w) text = tip_text(NT_TIP_WEAPON, w->id, false, language);
            }
            break;
        case 4:
            if (g_game.level > 1u && g_game.mutation_order_count)
                text = tip_text(NT_TIP_SKILL, g_game.mutation_order[load_rand(g_game.mutation_order_count)],
                    false, language);
            break;
        case 5: {
            unsigned c;
            for (c = 1u; c < 16u; ++c)
                if (nt_game_has_crown(&g_game, (uint8_t)c)) { text = tip_text(NT_TIP_CROWN, c, false, language); break; }
            break;
        }
        case 6:
            if (pl && pl->hp < 4) text = tip_text(NT_TIP_LOW, 0u, true, language);
            break;
        default:
            if (g_loops > 0u) text = tip_text(NT_TIP_LOOP, 0u, true, language);
            break;
        }
    }
    if (!text) text = "";
    {
        size_t o = 0u;
        while (*text && o + 1u < sizeof(g_load_tip)) {
            if (text[0] == '@' && text[1] == 'q') { g_load_tip[o++] = '@'; g_load_tip[o++] = 'p'; text += 2; continue; }
            g_load_tip[o++] = *text++;
        }
        g_load_tip[o] = '\0';
    }
}

/* GenCont/Draw_0.gml:22-34: GENERATING... %, the tip and the run roadmap, in #7d838d. */
static void draw_loading_texts(void)
{
    const u32 grey = C2D_Color32(125, 131, 141, 255);
    const unsigned language = g_settings.percent[NT_SETTING_LANGUAGE];
    const bool venuz = g_game.level >= 10u && g_game.player_race_id == NT_RACE_VENUZ;
    const unsigned total = g_load_total ? g_load_total : 1u;
    const unsigned done = total > g_loading_frames ? total - g_loading_frames : 0u;
    const unsigned percent = done * 100u / total;
    char head[64], line[200], shown[32];
    const char *p;
    float y;
    const char *pct = strchr(nt_generating_text(venuz, language), '%');
    size_t n = pct ? (size_t)(pct - nt_generating_text(venuz, language)) : 0u;
    if (n > 40u) n = 40u;
    memcpy(head, nt_generating_text(venuz, language), n);
    head[n] = '\0';
    snprintf(shown, sizeof(shown), "%02u%%", percent > 99u ? 99u : percent);
    snprintf(line, sizeof(line), "%s%s%s", head, shown, pct ? pct + 1 : "");
    draw_nt_font_text(floorf(200.0f - nt_font_measure_width(1.0f, line) * 0.5f), 66.0f - 4.0f, 1.0f, line, grey);
    p = g_load_tip;
    y = 144.0f - 4.0f;
    while (*p) {
        size_t len = 0u;
        char row[160];
        while (p[len] && p[len] != '\n' && len + 1u < sizeof(row)) { row[len] = p[len]; ++len; }
        row[len] = '\0';
        draw_nt_font_text(floorf(200.0f - nt_font_measure_width(1.0f, row) * 0.5f), y, 1.0f, row, grey);
        y += 10.0f;
        p += len;
        if (*p == '\n') ++p;
    }
    /* scrDrawRoadmap: area name + kills above the map, like the pause screen. */
    {
        char area_line[48];
        nt_area_map_name(current_area_id(), g_game.current_subarea, (unsigned)g_loops, area_line, sizeof(area_line));
        draw_ui_sprite(UI_SPLAT, 156.0f, 88.0f, 0.93f, 1.0f);
        draw_ui_sprite(UI_SPLAT, 252.0f, 88.0f, 0.93f, 1.0f);
        draw_pause_line(134.0f, 87.0f, area_line, BIG_WHITE);
        draw_ui_sprite(UI_KILLS, 228.0f, 91.0f, 0.95f, 1.0f);
        snprintf(area_line, sizeof(area_line), "%u", (unsigned)g_game.enemies_killed);
        draw_pause_line(237.0f, 87.0f, area_line, BIG_WHITE);
    }
    draw_roadmap(200.0f, 120.0f);
}

static void render_loading(void)
{
    C2D_Text text;
    char message[96];
    const NtAreaParams *params = current_area_params();
    if (g_language != NT_LANGUAGE_ES)
        snprintf(message, sizeof(message), "Loading area %s...",
            params ? params->name : "TODO(source)");
    else
        snprintf(message, sizeof(message), "Cargando area %s...",
            params ? params->name : "TODO(source)");
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    g_spiral_outro = false;
    if (g_epilogue_loading) return; /* straight into the throne cinematic: black, no portal */
    if (!g_spiral_ready) {
        nt_spiral_init(&g_spiral, current_area_id());
        g_spiral_ready = true;
        g_load_total = g_loading_frames;
        choose_loading_tip();
    }
    step_loading_spiral();
    draw_loading_spiral();
    /* scrDrawLetterbox: 36 px bars (LETTERBOX_SIZE). */
    C2D_DrawRectSolid(0.0f, 0.0f, 0.4f, 400.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 204.0f, 0.4f, 400.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
    if (g_start_mode_confirmed && g_language_confirmed) draw_loading_texts();
    /* Debug modes also name the area. */
    if (g_debug_run_mode || g_debug_map_mode || g_debug_props_mode || g_debug_weapons_mode ||
        g_debug_bosses_mode || g_debug_events_mode) {
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, message);
        C2D_DrawText(&text, C2D_WithColor, 12, 212, 0.5f, 0.6f, 0.6f,
            C2D_Color32(240, 230, 180, 255));
    }
}

/* The seven offers in one row; shared by the drawing and the touch hit test. */
static void crown_offer_position(unsigned index, unsigned count, float *x, float *y)
{
    *x = 160.0f + ((float)index - (float)(count - 1u) * 0.5f) * 44.0f;
    *y = 72.0f;
}

/* Co-op level-up screens. The simulation is paused while one is open, so the choice cannot travel with the inputs:
   whoever may choose (the host for mutations and crowns, the owner of the screen for ultras) applies it and sends
   'N','P',serial,index; the other console applies it to the same paused state. Every applied choice counts one serial,
   so a repeated packet is ignored. */
static bool coop_may_choose(void)
{
    if (!g_coop_link) return true;
    if (g_game.ultra_screen_active)
        return nt_game_selection_owner(&g_game) == (g_coop_role == NT_COOP_ROLE_HOST ? 0u : 1u);
    return g_coop_role == NT_COOP_ROLE_HOST;
}

/* Both consoles go to the level the snapshot names, with the lockstep started over. */
static void coop_reload(const NtSyncPlace *place, uint8_t epoch)
{
    const int from = current_area_id();
    size_t i;
    for (i = 0u; i < g_area_id_count; ++i)
        if (g_area_ids[i] == (int)place->area) { g_area_index = (int)i; break; }
    g_subarea = place->subarea;
    g_loops = place->loops;
    g_seed = place->seed;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true;
    g_transition_load_atlas = from != current_area_id();
    g_transition_stage = 0u;
    g_transition_from = from;
    g_transition_to = current_area_id();
    stop_boss_intro();
    nt_coop_restart(&g_coop, epoch);
    g_coop_sel_serial = g_coop_sel_has = 0u;
    g_mutation_cursor = 0u;
    g_logic_accum_ticks = 0;
    ++g_coop_resyncs;
    g_coop_resync_ms = osGetTime();
    {
        FILE *log = fopen(NT3DS_LOG, "a");
        if (log) {
            fprintf(log, "coop-resync: %u role=%u area=%u subarea=%u\n", g_coop_resyncs, (unsigned)g_coop.role,
                (unsigned)place->area, (unsigned)place->subarea);
            fclose(log);
        }
    }
}

/* Host only: photographs its run, rebuilds it from the photograph and sends it to the guest. */
static bool coop_host_resync(void)
{
    static uint8_t snap[NT_GAME_SYNC_BYTES];
    const uint8_t epoch = (uint8_t)(g_coop.epoch + 1u);
    NtSyncPlace place;
    place.seed = next_random_seed();
    place.area = (uint16_t)current_area_id();
    place.subarea = (uint8_t)g_subarea;
    place.loops = (uint16_t)g_loops;
    if (nt_game_sync_capture(&g_game, &place, snap) != NT_GAME_SYNC_USED) return false;
    g_coop_sync_packet[0] = 'N';
    g_coop_sync_packet[1] = 'Y';
    g_coop_sync_packet[2] = epoch;
    memcpy(g_coop_sync_packet + 3, snap, NT_GAME_SYNC_USED);
    if (!nt_game_sync_apply(&g_game, snap, NT_GAME_SYNC_USED, &place)) return false;
    coop_reload(&place, epoch);
    g_coop_sync_size = sizeof(g_coop_sync_packet);
    g_coop_sync_waiting = true;
    (void)nt_link_send(g_coop_sync_packet, g_coop_sync_size);
    return true;
}

/* RETRY in co-op: the same two players and room settings, a new seed, the lockstep started over. */
static void coop_new_run(uint32_t seed, uint8_t epoch)
{
    g_coop_hello.seed = seed;
    nt_coop_restart(&g_coop, epoch);
    g_coop_sel_serial = g_coop_sel_has = 0u;
    g_mutation_cursor = 0u;
    g_logic_accum_ticks = 0;
    g_coop_resyncs = 0u;
    g_coop_retry_asked = false;
    g_death_ticks = 0u;
    g_death_cursor = 0u;
    g_paused = false;
    stop_boss_intro();
    start_run(g_coop_hello.host_race);
}

/* Host only: it picks the seed and tells the guest until the guest answers. */
static void coop_host_new_run(void)
{
    const uint32_t seed = next_random_seed();
    const uint8_t epoch = (uint8_t)(g_coop.epoch + 1u);
    uint8_t *p = g_coop_sync_packet;
    unsigned i;
    p[0] = 'N';
    p[1] = 'G';
    p[2] = epoch;
    for (i = 0u; i < 4u; ++i) p[3u + i] = (uint8_t)(seed >> (8u * i));
    g_coop_sync_size = 7u;
    g_coop_sync_waiting = true;
    (void)nt_link_send(p, g_coop_sync_size);
    coop_new_run(seed, epoch);
}

static void coop_pump_run(void)
{
    uint8_t pk[NT_COOP_PACKET_MAX];
    size_t pn;
    while ((pn = nt_link_recv(pk, sizeof(pk))) > 0u) {
        g_coop_heard_ms = osGetTime();
        if (pn == 2u && pk[0] == 'N' && pk[1] == 'B') { g_coop_bye = true; continue; }
        if (pn == 3u && pk[0] == 'N' && pk[1] == 'K') { g_coop_partner_color = pk[2]; continue; }
        if (pn == 8u && pk[0] == 'N' && pk[1] == 'X') {
            g_coop_aim_shown = pk[2];
            g_coop_aim_shape = pk[3];
            g_coop_aim_x = (int16_t)(uint16_t)(pk[4] | ((unsigned)pk[5] << 8));
            g_coop_aim_y = (int16_t)(uint16_t)(pk[6] | ((unsigned)pk[7] << 8));
            g_coop_aim_ms = osGetTime();
            continue;
        }
        if (pn == 4u && pk[0] == 'N' && pk[1] == 'P') {
            if (pk[2] == g_coop_sel_serial) { g_coop_sel_has = 1u; g_coop_sel_idx = pk[3]; }
            continue;
        }
        if (pn == 3u && pk[0] == 'N' && pk[1] == 'R') { /* the guest saw the runs differ */
            if (g_coop_role == NT_COOP_ROLE_HOST && pk[2] == g_coop.epoch) g_coop.desynced = 1u;
            continue;
        }
        if (pn == 3u + NT_GAME_SYNC_USED && pk[0] == 'N' && pk[1] == 'Y') {
            NtSyncPlace place;
            if (g_coop_role == NT_COOP_ROLE_GUEST && pk[2] == (uint8_t)(g_coop.epoch + 1u) &&
                nt_game_sync_apply(&g_game, pk + 3, NT_GAME_SYNC_USED, &place))
                coop_reload(&place, pk[2]);
            continue;
        }
        if (pn == 3u && pk[0] == 'N' && pk[1] == 'T') { /* the guest wants to retry */
            if (g_coop_role == NT_COOP_ROLE_HOST && pk[2] == g_coop.epoch) g_coop_retry_asked = true;
            continue;
        }
        if (pn == 7u && pk[0] == 'N' && pk[1] == 'G') {
            if (g_coop_role == NT_COOP_ROLE_GUEST && pk[2] == (uint8_t)(g_coop.epoch + 1u))
                coop_new_run((uint32_t)pk[3] | ((uint32_t)pk[4] << 8) | ((uint32_t)pk[5] << 16) |
                    ((uint32_t)pk[6] << 24), pk[2]);
            continue;
        }
        if (pn == 4u && pk[0] == 'N' && pk[1] == 'M') { /* where the chooser's cursor is */
            if (!coop_may_choose() && pk[2] == g_coop_sel_serial) g_mutation_cursor = pk[3];
            continue;
        }
        if (nt_coop_receive(&g_coop, pk, pn)) g_coop_sync_waiting = false;
    }
}

#define COOP_LOST_MS 25000u /* longer than the relay's 20 s to reconnect */

/* Every frame of a co-op run, paused or not: keeps the link alive and ends the run, saying why, when the other
   player is gone. */
static void coop_watch(void)
{
    const bool en = g_language != NT_LANGUAGE_ES;
    const char *why = NULL;
    NtUdsState state;
    if (!g_coop_link || !g_start_mode_confirmed) return;
    coop_pump_run();
    /* both pressed pause on the same frame: the host's stays */
    if (g_paused && g_coop.peer_paused && g_coop_role == NT_COOP_ROLE_GUEST) g_paused = false;
    g_coop.local_paused = g_paused ? 1u : 0u;
    if (++g_coop_keepalive >= 6u) { /* also while nobody steps: pause, level-up screen, waiting */
        coop_send_color();
        uint8_t pk[NT_COOP_PACKET_MAX];
        const size_t pn = nt_coop_make_packet(&g_coop, pk);
        g_coop_keepalive = 0u;
        if (pn) (void)nt_link_send(pk, pn);
    }
    if ((g_game.mutation_screen_active || g_game.crown_screen_active) && coop_may_choose() &&
        (g_mutation_cursor != g_coop_cursor_sent || ++g_coop_cursor_frames >= 10u)) {
        const uint8_t msg[4] = {'N', 'M', g_coop_sel_serial, (uint8_t)g_mutation_cursor};
        (void)nt_link_send(msg, sizeof(msg));
        g_coop_cursor_sent = g_mutation_cursor;
        g_coop_cursor_frames = 0u;
    }
    ++g_coop_sync_frames;
    if (g_coop_sync_waiting && g_coop_sync_frames % 6u == 0u)
        (void)nt_link_send(g_coop_sync_packet, g_coop_sync_size);
    if (g_coop_retry_asked && g_game.game_over) coop_host_new_run();
    if (g_coop.desynced && g_coop_resyncs < COOP_MAX_RESYNCS && !g_game.game_over) {
        if (g_coop_role == NT_COOP_ROLE_HOST) (void)coop_host_resync();
        else if (g_coop_sync_frames % 6u == 0u) { /* the host answers with its snapshot */
            const uint8_t ask[3] = {'N', 'R', g_coop.epoch};
            (void)nt_link_send(ask, sizeof(ask));
        }
    } else if (g_coop.desynced && !g_game.game_over) { /* on the death screen it no longer matters */
        why = en ? "THE GAMES GOT OUT OF SYNC" : "LAS PARTIDAS SE DESINCRONIZARON";
    }
    state = nt_link_poll();
    if (why) { /* out of sync for good */
    } else if (g_coop_bye) why = en ? "THE OTHER PLAYER LEFT" : "EL OTRO JUGADOR SALIO";
    else if (state == NT_UDS_ERROR || (!g_coop_online && state != NT_UDS_CONNECTED) ||
             osGetTime() - g_coop_heard_ms > COOP_LOST_MS)
        why = g_coop_role == NT_COOP_ROLE_HOST ? (en ? "CONNECTION TO THE GUEST LOST" : "SE PERDIO LA CONEXION CON EL INVITADO") :
            (en ? "CONNECTION TO THE HOST LOST" : "SE PERDIO LA CONEXION CON EL ANFITRION");
    if (!why) return;
    {
        FILE *log = fopen(NT3DS_LOG, "a");
        if (log) {
            fprintf(log, "coop-end: %s role=%u tick=%lu %s\n", why, (unsigned)g_coop.role, (unsigned long)g_coop.tick,
                g_coop_online ? nt_link_trace() : "local");
            fclose(log);
        }
    }
    coop_end();
    g_paused = false;
    g_start_mode_confirmed = false;
    g_start_mode_cursor = 0u;
    nt_game_clear_transients(&g_game);
    g_coop_alert = why;
}

/* A notice drawn over everything: without the depth test the box cannot bury its own text. */
static void draw_banner(float width, float y, const char *text)
{
    C2D_Flush();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C2D_DrawRectSolid(10.0f, y, 0.99f, width - 20.0f, 28.0f, C2D_Color32(0, 0, 0, 235));
    (void)draw_centered_text(width * 0.5f, y + 9.0f, text, width - 30.0f, C2D_Color32(255, 230, 140, 255));
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}

/* Top screen: the disconnect screen, that the other player paused, or that we are waiting for them. */
static void draw_coop_alert(void)
{
    const bool en = g_language != NT_LANGUAGE_ES;
    draw_tutorial();
    if (g_coop_link && g_start_mode_confirmed) {
        if (g_coop.desynced || (g_coop_resyncs && osGetTime() - g_coop_resync_ms < 2500u))
            draw_banner(400.0f, 172.0f, en ? "RESYNCING..." : "RESINCRONIZANDO...");
        else if (g_coop.peer_paused && !g_paused)
            draw_banner(400.0f, 172.0f, en ? "THE OTHER PLAYER PAUSED" : "EL OTRO JUGADOR PAUSO");
        else if (osGetTime() - g_coop_heard_ms > 1500u)
            draw_banner(400.0f, 172.0f, en ? "WAITING FOR THE OTHER PLAYER..." : "ESPERANDO AL OTRO JUGADOR...");
    } else if (g_coop_alert) {
        C2D_Flush();
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        C2D_DrawRectSolid(0.0f, 0.0f, 0.99f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 245));
        (void)draw_centered_text(200.0f, 80.0f, en ? "DISCONNECTED" : "DESCONECTADO", 380.0f,
            C2D_Color32(255, 90, 90, 255));
        (void)draw_centered_text(200.0f, 112.0f, g_coop_alert, 380.0f, C2D_Color32(255, 255, 255, 255));
        (void)draw_centered_text(200.0f, 160.0f, en ? "PRESS A" : "PULSA A", 380.0f, C2D_Color32(170, 170, 170, 255));
        C2D_Flush();
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    }
}

static void coop_apply_received_choice(void)
{
    if (!g_coop_sel_has || coop_may_choose()) return;
    if (g_game.crown_screen_active) (void)nt_game_select_crown_offer(&g_game, g_coop_sel_idx);
    else if (g_game.mutation_screen_active) (void)nt_game_select_mutation_offer(&g_game, g_coop_sel_idx);
    else return; /* the screen has not opened here yet: keep it for then */
    g_coop_sel_has = 0u;
    ++g_coop_sel_serial;
}

static void coop_choose(bool crown, uint8_t index)
{
    bool done;
    if (!coop_may_choose()) return;
    done = crown ? nt_game_select_crown_offer(&g_game, index) : nt_game_select_mutation_offer(&g_game, index);
    if (done && g_coop_link) {
        const uint8_t msg[4] = {'N', 'P', g_coop_sel_serial, index};
        (void)nt_link_send(msg, sizeof(msg));
        (void)nt_link_send(msg, sizeof(msg)); /* twice: the other console waits for it */
        ++g_coop_sel_serial;
    }
}

static void render_mutation_select_top(void)
{
    /* LevCont/Draw_0.gml: spiral with the mutant spinning in it, the banner sliding in from
       the right and the subtitle from above, both eased by lerp(appear, 0, 0.75). */
    static u64 seen_ms;
    static float appear;
    const bool is_ultra = g_game.ultra_screen_active != 0u;
    const bool is_crown = g_game.crown_screen_active != 0u; /* LevCont/Draw_0: sprPickCrownText */
    const unsigned hdr_frame = is_crown ? nt_mutation_atlas.pick_crown_text_frame :
        is_ultra ? nt_mutation_atlas.level_ultra_text_frame : nt_mutation_atlas.level_up_text_frame;
    const unsigned hdr_count = is_crown ? nt_mutation_atlas.pick_crown_text_count :
        is_ultra ? nt_mutation_atlas.level_ultra_text_count : nt_mutation_atlas.level_up_text_count;
    const unsigned picks = is_ultra ? g_game.ultrapoints : g_game.skillpoints;
    const u64 now = osGetTime();
    char line[48];
    if (now - seen_ms > 200u) {
        unsigned warm;
        nt_spiral_init(&g_levelup_spiral, current_area_id());
        for (warm = 0u; warm < 90u; ++warm) nt_spiral_step(&g_levelup_spiral);
        appear = 120.0f;
    }
    seen_ms = now;
    nt_spiral_step(&g_levelup_spiral);
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_spiral(&g_levelup_spiral, current_area_id(), 200.0f, 126.0f, true);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.5f, 400.0f, 24.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 216.0f, 0.5f, 400.0f, 24.0f, C2D_Color32(0, 0, 0, 255));
    /* LevCont/Draw_0: subimage 2, the green one (0 is the white flash), outlined in black. */
    if (g_mutation_sheet && hdr_count &&
        hdr_frame + (hdr_count > 2u ? 2u : 0u) < C2D_SpriteSheetCount(g_mutation_sheet)) {
        static const int8_t offset[4][2] = {{1, 1}, {1, 0}, {0, 1}, {0, 0}};
        C2D_Sprite sp;
        C2D_ImageTint black;
        unsigned pass;
        C2D_SpriteFromSheet(&sp, g_mutation_sheet, hdr_frame + (hdr_count > 2u ? 2u : 0u));
        C2D_PlainImageTint(&black, C2D_Color32(0, 0, 0, 255), 1.0f);
        if (sp.image.subtex) for (pass = 0u; pass < 4u; ++pass) {
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, floorf(200.0f + appear) + offset[pass][0], 34.0f + offset[pass][1]);
            C2D_SpriteSetScale(&sp, 1.5f, 1.5f);
            C2D_SpriteSetDepth(&sp, 0.6f + 0.001f * (float)pass);
            if (pass < 3u) C2D_DrawSpriteTinted(&sp, &black);
            else C2D_DrawSprite(&sp);
        }
    }
    if (is_crown)
        snprintf(line, sizeof(line), "%s", g_language == NT_LANGUAGE_ES ?
            "ELIGE CON CUIDADO" : "CHOOSE WISELY");
    else if (g_language == NT_LANGUAGE_ES)
        snprintf(line, sizeof(line), "ELIGE %u %s", picks, is_ultra ? "ULTRA" : "MUTACIONES");
    else
        snprintf(line, sizeof(line), "SELECT %u %s", picks, is_ultra ? "ULTRA" : "MUTATIONS");
    draw_nt_font_text(200.0f - nt_font_measure_width(1.2f, line) * 0.5f, floorf(58.0f - appear),
        1.2f, line, C2D_Color32(125, 131, 141, 255));
    appear *= 0.25f;
}

/* One centred line per '\n', each shrunk on its own to fit; '@x' colour codes take no room. */
static void draw_card_description(float center_x, float y, const char *text)
{
    while (text && *text) {
        char line[192], plain[192];
        size_t used = 0u, visible = 0u, i;
        float width, scale = 1.0f;
        while (text[used] && text[used] != '\n' && used + 1u < sizeof(line)) {
            line[used] = text[used];
            ++used;
        }
        line[used] = '\0';
        for (i = 0u; i < used; ++i) {
            if (line[i] == '@' && line[i + 1u]) { ++i; continue; }
            plain[visible++] = line[i];
        }
        plain[visible] = '\0';
        width = nt_font_measure_width(1.0f, plain);
        if (width > 304.0f) scale = 304.0f / width;
        draw_colored_gml_text(center_x - width * scale * 0.5f, y, 0.2f, scale * 0.4f, line,
            C2D_Color32(235, 242, 250, 255));
        y += 12.0f;
        text += used;
        while (*text == '\n') ++text;
    }
}

#define CARD_LINES 8u

/* Word wrap for the mutation card. '@x' colour codes take no room and carry over to the next line. */
static unsigned card_wrap(const char *text, float max_w, char lines[CARD_LINES][96])
{
    unsigned n = 0u;
    char colour = 0;
    while (text && *text && n < CARD_LINES) {
        char line[96], plain[96];
        size_t used = 0u, seen = 0u;
        if (colour) { line[used++] = '@'; line[used++] = colour; }
        plain[0] = '\0';
        while (*text && *text != '\n') {
            size_t u = used, v = seen;
            char c = colour;
            const char *s = text;
            if (*s == ' ' && v + 1u < sizeof(plain)) { line[u++] = ' '; plain[v++] = ' '; ++s; }
            while (*s && *s != ' ' && *s != '\n' && u + 3u < sizeof(line)) {
                if (*s == '@' && s[1]) { c = s[1]; line[u++] = *s++; line[u++] = *s++; continue; }
                line[u++] = *s; plain[v++] = *s++;
            }
            plain[v] = '\0';
            if (seen && nt_font_measure_width(1.0f, plain) > max_w) break;
            if (s == text) break;
            used = u; seen = v; colour = c; text = s;
        }
        line[used] = '\0';
        memcpy(lines[n++], line, used + 1u);
        while (*text == ' ') ++text;
        if (*text == '\n') ++text;
    }
    return n;
}

/* Name and effect of the highlighted card, at whole-number font scales so the pixel letters stay even. */
static void draw_card_text(float ty, const char *name, const char *desc, u32 title_col)
{
    char lines[CARD_LINES][96];
    const float name_scale = nt_font_measure_width(2.0f, name) <= 308.0f ? 2.0f : 1.0f;
    float scale = 2.0f, step = 16.0f, y = ty + 20.0f;
    unsigned i, n = card_wrap(desc, 154.0f, lines); /* 2x: at most four lines fit above the ammo */
    if (n > 4u) {
        scale = 1.0f;
        step = 10.0f;
        n = card_wrap(desc, 308.0f, lines);
        if (n > 6u) n = 6u;
    }
    draw_nt_font_text(floorf(160.0f - nt_font_measure_width(name_scale, name) * 0.5f), floorf(ty),
        name_scale, name, title_col);
    for (i = 0u; i < n; ++i) {
        char plain[96];
        size_t k, v = 0u;
        for (k = 0u; lines[i][k]; ++k) {
            if (lines[i][k] == '@' && lines[i][k + 1u]) { ++k; continue; }
            plain[v++] = lines[i][k];
        }
        plain[v] = '\0';
        draw_nt_font_text(floorf(160.0f - nt_font_measure_width(scale, plain) * 0.5f), floorf(y),
            scale, lines[i], C2D_Color32(235, 242, 250, 255));
        y += step;
    }
}

static void render_mutation_select_bottom(void)
{
    /* Bottom screen: mutation/ultra icons row on upper half + centered name & explanation below in fntM1
       with smooth slide-in transition when navigating! */
    static unsigned s_last_sel = 999u;
    static float s_slide_y = 0.0f;
    unsigned i;
    const bool is_crown = g_game.crown_screen_active != 0u;
    const unsigned n = is_crown ? g_game.crown_offer_count : g_game.mutation_offer_count;
    const unsigned sel = n ? (g_mutation_cursor % n) : 0u;
    const bool is_ultra = g_game.ultra_screen_active != 0u;
    const char *sel_name = NULL, *sel_desc = NULL;
    const char *official_name = NULL, *official_desc = NULL;
    const unsigned language = g_settings.percent[NT_SETTING_LANGUAGE];
    if (sel != s_last_sel) {
        s_last_sel = sel;
        s_slide_y = 12.0f;
    } else if (s_slide_y > 0.2f) {
        s_slide_y *= 0.72f;
    } else {
        s_slide_y = 0.0f;
    }
    if (n && is_crown) {
        const NtCrownData *cd = nt_crown_by_id(g_game.crown_offers[sel]);
        if (cd) {
            sel_name = g_language == NT_LANGUAGE_ES ? cd->name_es : cd->name_en;
            sel_desc = g_language == NT_LANGUAGE_ES ? cd->desc_es : cd->desc_en;
        }
    } else if (n) {
        if (is_ultra) {
            const NtUltraData *ud = nt_ultra_find(g_game.ultra_race, g_game.mutation_offers[sel]);
            if (ud) {
                sel_name = g_language == NT_LANGUAGE_ES ? ud->name_es : ud->name_en;
                sel_desc = g_language == NT_LANGUAGE_ES ? ud->desc_es : ud->desc_en;
                official_name = nt_ultra_text(ud->race_id, ud->ultra_num, language, 0);
                official_desc = nt_ultra_text(ud->race_id, ud->ultra_num, language, 1);
            }
        } else {
            const NtMutationData *md = nt_mutation_by_id(g_game.mutation_offers[sel]);
            if (md) {
                sel_name = g_language == NT_LANGUAGE_ES ? md->name_es : md->name_en;
                sel_desc = g_language == NT_LANGUAGE_ES ? md->desc_es : md->desc_en;
                official_name = nt_mutation_text(md->id, language, 0);
                official_desc = nt_mutation_text(md->id, language, 1);
            }
        }
        if (official_name) sel_name = official_name;
        if (official_desc) sel_desc = official_desc;
    }
    /* Mutation / Ultra icons row on bottom screen (touchable or D-Pad / Stick / L / R) */
    for (i = 0u; is_crown && i < n; ++i) {
        float x, y;
        crown_offer_position(i, n, &x, &y);
        draw_ui_pick(UI_CROWNS + g_game.crown_offers[i], x, i == sel ? y - 4.0f : y + 4.0f, i == sel);
    }
    for (i = 0u; !is_crown && i < n; ++i) {
        const uint8_t offer_val = g_game.mutation_offers[i];
        const float step = (n >= 5u) ? 58.0f : (is_ultra ? 84.0f : 68.0f);
        const float cx = 160.0f + ((float)i - (float)(n - 1u) * 0.5f) * step;
        const float cy = (i == sel) ? 68.0f : 76.0f;
        unsigned frame_idx = 0u;
        bool has_icon = false;
        if (is_ultra) {
            const NtUltraData *ud = nt_ultra_find(g_game.ultra_race, offer_val);
            if (ud && ud->race_id == 0u && g_mutation_sheet && ud->eg_icon_frame < nt_mutation_atlas.coop_skill_icon_count) {
                frame_idx = nt_mutation_atlas.coop_skill_icon_frame + ud->eg_icon_frame; /* sprCoopSkillIcon */
                has_icon = frame_idx < C2D_SpriteSheetCount(g_mutation_sheet);
            } else if (ud && g_mutation_sheet && ud->eg_icon_frame < nt_mutation_atlas.eg_skill_icon_count) {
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
        if (g_font_sheet) {
            g_font_outline = true; /* the portal's debris and bolts pass behind this text */
            draw_card_text(100.0f + s_slide_y, sel_name, sel_desc, title_col);
            g_font_outline = false;
        }
    }
    if (g_coop_link && !coop_may_choose()) { /* the other player is choosing */
        const char *wait = g_language == NT_LANGUAGE_ES ? "ELIGE EL OTRO JUGADOR" : "THE OTHER PLAYER CHOOSES";
        draw_nt_font_text(160.0f - nt_font_measure_width(1.0f, wait) * 0.5f, 214.0f, 1.0f, wait,
            C2D_Color32(180, 188, 198, 255));
    }
}

static float draw_centered_text(float center_x, float y, const char *text, float max_width, u32 color)
{
    char line[128];
    while (text && *text) {
        size_t used = 0u, fit = 0u;
        while (text[used] && text[used] != '\n' && used + 1u < sizeof(line)) {
            line[used] = text[used];
            ++used;
            if (text[used] == ' ' || text[used] == '\n' || !text[used]) {
                line[used] = '\0';
                if (fit && nt_font_measure_width(1.0f, line) > max_width) break;
                fit = used;
            }
        }
        if (!fit) fit = used; /* one word longer than the buffer */
        memcpy(line, text, fit);
        line[fit] = '\0';
        draw_pause_line(floorf(center_x - nt_font_measure_width(1.0f, line) * 0.5f), y, line, color);
        y += 11.0f;
        text += fit;
        while (*text == ' ' || *text == '\n') ++text;
    }
    return y;
}

/* Small game font, shrunk when a translation is longer than its column. */
static void draw_fit_line(float x, float y, const char *text, u32 color, float max_w)
{
    const float width = nt_font_measure_width(1.0f, text);
    if (g_font_sheet)
        draw_nt_font_text(x, y, width > max_w ? max_w / width : 1.0f, text, color);
}

static void draw_pause_line(float x, float y, const char *line, u32 color)
{
    if (g_font_sheet) {
        draw_nt_font_text(x, y, 1.0f, line, color);
    } else {
        C2D_Text text;
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, x, y, 0.95f, 0.40f, 0.40f, color);
    }
}

/* Option rows of the pause menu (D-Pad Up/Down selects, Left/Right changes). */
/* Pause, top screen: who, where and how far (character portrait, area bar, kills). */
static void render_pause_screen(void)
{
    const unsigned race = g_game.player_race_id;
    const int area = g_game.current_area_id;
    char line[64];
    /* scrGamePause.gml + UberCont/Draw_0.gml:66-112: the frozen level and the portrait
       darken together; splats, letterbox, title and road map stay bright. */
    static uint32_t seen_frame, drawn;
    uint32_t anim;
    float slide;
    /* counted in drawn frames: a slow frame can no longer restart the animation at its empty first image */
    if (g_render_frame - seen_frame > 2u) drawn = 0u;
    seen_frame = g_render_frame;
    g_pause_frame = drawn++;
    anim = g_pause_frame > 3u ? 3u : g_pause_frame;
    slide = g_pause_frame == 0u ? -180.0f : g_pause_frame == 1u ? -90.0f :
        g_pause_frame == 2u ? 2.0f : 0.0f;
    /* Painter's order with no depth test (UberCont/Draw_0.gml): the frozen level, the portrait, then
       one 0.7 black rectangle over both, then splats, title and road map. Depth ordering hid or
       boxed the portrait before. */
    C2D_Flush();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    g_portrait_lift = 36.0f; /* above the black splats so they do not hide it */
    /* scrCampfireMenuCreate.gml:366: a Chicken paused without a head has its own portrait. */
    g_portrait_headless = race == NT_RACE_CHICKEN && g_game.players[0].active && g_game.players[0].headless;
    draw_corner_portrait(race, slide, 0.5f);
    g_portrait_headless = false;
    g_portrait_lift = 0.0f;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 178));
    if (extra_sheet()) {
        C2D_Sprite s;
        Tex3DS_SubTexture mirror;
        unsigned side;
        for (side = 0u; side < 2u; ++side) { /* sprCharSplat in both bottom corners */
            C2D_SpriteFromSheet(&s, extra_sheet(), NT_EXTRA_CHAR_SPLAT_FRAME + anim);
            if (!s.image.subtex) continue;
            C2D_SpriteSetCenter(&s, 0.0f, 1.0f); /* origin (0, 64) */
            if (side) { /* mirrored: swap the texture columns and anchor the right edge */
                mirror = *s.image.subtex;
                mirror.left = s.image.subtex->right;
                mirror.right = s.image.subtex->left;
                s.image.subtex = &mirror;
                C2D_SpriteSetPos(&s, 400.0f - (float)mirror.width, 209.0f);
            } else {
                C2D_SpriteSetPos(&s, 0.0f, 209.0f);
            }
            C2D_SpriteSetDepth(&s, 0.905f);
            C2D_DrawSprite(&s);
        }
        /* scrDrawLetterbox: torn 36px bars, 320 wide plus a solid margin. */
        C2D_DrawRectSolid(0.0f, 0.0f, 0.915f, 80.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
        C2D_DrawRectSolid(320.0f, 204.0f, 0.915f, 80.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
        C2D_SpriteFromSheet(&s, extra_sheet(), NT_EXTRA_LETTERBOX_FRAME + anim);
        C2D_SpriteSetPos(&s, 80.0f, -1.0f);
        C2D_SpriteSetScale(&s, 1.0f, 36.0f / 35.0f);
        C2D_SpriteSetDepth(&s, 0.915f);
        C2D_DrawSprite(&s);
        C2D_SpriteSetPos(&s, 320.0f, 241.0f);
        C2D_SpriteSetRotation(&s, 3.14159265f);
        C2D_DrawSprite(&s);
    }
    draw_big_text(200.0f, 66.0f, tr(NT_STR_PAUSED), BIG_WHITE);
    draw_ui_sprite(UI_SPLAT, 156.0f, 108.0f, 0.93f, 1.0f);
    draw_ui_sprite(UI_SPLAT, 252.0f, 108.0f, 0.93f, 1.0f);
    nt_area_map_name(area, g_game.current_subarea, (unsigned)g_loops, line, sizeof(line));
    draw_pause_line(134.0f, 107.0f, line, BIG_WHITE); /* scrDrawRoadmap: inside its splat */
    draw_ui_sprite(UI_KILLS, 228.0f, 111.0f, 0.95f, 1.0f);
    snprintf(line, sizeof(line), "%u", (unsigned)g_game.enemies_killed);
    draw_pause_line(237.0f, 107.0f, line, BIG_WHITE);
    draw_roadmap(200.0f, 140.0f);
    draw_clock();
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}

/* Co-op: the guest's console pauses on the guest's own mutant and skin. */
static void render_pause_top(void)
{
    const bool guest = g_coop_link && g_game.active_player_count > 1u && g_coop_role == NT_COOP_ROLE_GUEST;
    const uint8_t host_skin = g_run_skin;
    if (guest) {
        nt_game_draw_swap_partner(&g_game, true);
        g_run_skin = g_coop_partner_skin;
    }
    render_pause_screen();
    if (guest) {
        g_run_skin = host_skin;
        nt_game_draw_swap_partner(&g_game, false);
    }
}

static void draw_portrait_sprite(const C2D_Sprite *portrait)
{
    C2D_Sprite mirrored;
    if (g_portrait_mirror) { /* the other player's portrait: flipped, flush against the right edge */
        const float w = portrait->params.pos.w, h = portrait->params.pos.h;
        mirrored = *portrait;
        C2D_SpriteSetCenter(&mirrored, 0.5f, 0.5f); /* flip about the centre: a negative width alone is culled */
        C2D_SpriteSetPos(&mirrored, 400.0f - portrait->params.pos.x - w * 0.5f, portrait->params.pos.y + h * 0.5f);
        C2D_SpriteSetScale(&mirrored, -1.0f, 1.0f);
        portrait = &mirrored;
    }
    if (g_portrait_dim > 0.0f) {
        C2D_ImageTint tint;
        C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), g_portrait_dim);
        C2D_DrawSpriteTinted(portrait, &tint);
    } else {
        C2D_DrawSprite(portrait);
    }
}

/* sprBigPortrait flush against the bottom left corner (its frames have empty margins). */
static void draw_corner_portrait(unsigned race, float slide, float depth)
{
    static const uint8_t left_pad[12] = {15, 25, 38, 34, 50, 13, 1, 30, 9, 1, 9, 18};
    static const uint8_t bottom[12] = {196, 190, 188, 191, 196, 192, 197, 189, 195, 194, 197, 197};
    C2D_Sprite portrait;
    if (!g_charselect_sheet) /* the pause and level-up screens need it too */
        g_charselect_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.charselect_romfs_path);
    /* scrCampfireMenuCreate.gml:369: Rebel B puts the hood up in the Frozen City (pause and level-up). */
    const bool hooded = !g_char_select_mode && race == NT_RACE_REBEL && g_run_skin == 1u &&
        g_game.current_area_id == 5;
    if (g_charselect_sheet && (g_portrait_headless || hooded)) { /* both sit after the hidden art */
        const size_t frame = (size_t)nt_charselect_atlas.hidden_frame +
            (g_portrait_headless ? 4u + (g_run_skin ? 1u : 0u) : 6u);
        if (frame < C2D_SpriteSheetCount(g_charselect_sheet)) {
            C2D_SpriteFromSheet(&portrait, g_charselect_sheet, frame);
            if (!portrait.image.subtex) return;
            C2D_SpriteSetPos(&portrait, slide, 240.0f - g_portrait_lift - (float)portrait.image.subtex->height);
            C2D_SpriteSetDepth(&portrait, depth);
            draw_portrait_sprite(&portrait);
            return;
        }
    }
    if (g_charselect_sheet && (race == NT_RACE_SKELETON || race == NT_RACE_FROG)) {
        C2D_SpriteFromSheet(&portrait, g_charselect_sheet,
            nt_charselect_atlas.hidden_frame + race - NT_RACE_SKELETON);
        if (!portrait.image.subtex) return;
        C2D_SpriteSetPos(&portrait, slide,
            240.0f - g_portrait_lift - (float)portrait.image.subtex->height);
        C2D_SpriteSetDepth(&portrait, depth);
        draw_portrait_sprite(&portrait);
        return;
    }
    if (!g_charselect_sheet || race < 1u || race > 12u ||
        race > nt_charselect_atlas.portrait_count) return;
    if ((g_portrait_skin_override >= 0 ? (uint8_t)g_portrait_skin_override : (g_char_select_mode ? g_skin[race - 1u] : g_run_skin)) &&
        g_skin_sheet) {
        /* trimmed art: flush with the corner */
        C2D_SpriteFromSheet(&portrait, g_skin_sheet, race - 1u);
        if (!portrait.image.subtex) return;
        C2D_SpriteSetPos(&portrait, slide, 240.0f - g_portrait_lift - (float)portrait.image.subtex->height);
        C2D_SpriteSetDepth(&portrait, depth);
        draw_portrait_sprite(&portrait);
        return;
    }
    C2D_SpriteFromSheet(&portrait, g_charselect_sheet, nt_charselect_atlas.portrait_frame + race - 1u);
    if (!portrait.image.subtex) return;
    C2D_SpriteSetPos(&portrait, slide - (float)left_pad[race - 1u],
        240.0f - g_portrait_lift - (float)bottom[race - 1u]);
    C2D_SpriteSetDepth(&portrait, depth);
    draw_portrait_sprite(&portrait);
}

/* One player's marker: sprMapIcon at its real size, headless Chicken included. */
static void draw_roadmap_icon(unsigned race, unsigned skin, bool headless, float x, float y, float depth)
{
    C2D_Sprite icon;
    size_t frame;
    /* scrDrawRoadmap.gml:189: Rebel B's hooded icon while in the Frozen City. */
    const bool hooded = race == NT_RACE_REBEL && skin == 1u && current_area_id() == 5;
    const C2D_SpriteSheet sheet = race >= 1u && race <= 12u ?
        (headless || hooded ? extra_sheet() : g_ui_sheet) : g_charselect_sheet;
    if (hooded) frame = NT_EXTRA_MAPICON_HOODED_FRAME;
    else if (race >= 1u && race <= 12u && !headless) frame = (skin ? UI_MAP_ICON_B : UI_MAP_ICON) + race - 1u;
    else if (race == NT_RACE_CHICKEN) frame = NT_EXTRA_MAPICON_HEADLESS_FRAME + (skin ? 1u : 0u);
    else if (race == NT_RACE_SKELETON || race == NT_RACE_FROG) /* sprMapIcon frames 26 and 28 */
        frame = (size_t)nt_charselect_atlas.hidden_frame + 2u + race - NT_RACE_SKELETON;
    else return;
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&icon, sheet, frame);
    if (!icon.image.subtex) return;
    C2D_SpriteSetCenter(&icon, 0.5f, 0.5f);
    C2D_SpriteSetPos(&icon, floorf(x), floorf(y));
    C2D_SpriteSetScale(&icon, 1.0f, 1.0f);
    C2D_SpriteSetDepth(&icon, depth);
    C2D_DrawSprite(&icon);
}

/* scrDrawRoadmap at twice the GML size, centred: white track, visited path coloured by loop,
   secret areas as a detour below. */
static void draw_roadmap(float center_x, float y)
{
    const float x0 = floorf(center_x - (float)(NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT));
    const u32 black = C2D_Color32(0, 0, 0, 255);
    const u32 loop_colors[4] = {C2D_Color32(200, 44, 44, 255), C2D_Color32(188, 200, 44, 255),
        C2D_Color32(44, 200, 104, 255), C2D_Color32(44, 118, 200, 255)};
    float px = x0, py = y, gx = 0.0f;
    unsigned i, pass;
    int area;
    /* The platform's level, which changes all at once: the core's is stale while a level loads. */
    nt_route_update(&g_route, current_area_id(), g_subarea, g_loops, g_game.run_ticks);
    C2D_DrawRectSolid(x0 + 2.0f, y + 2.0f, 0.93f, NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT * 2.0f, 2.0f, black);
    C2D_DrawRectSolid(x0, y, 0.932f, NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT * 2.0f, 2.0f, BIG_WHITE);
    for (area = 1; area <= 7; ++area) { /* sprMapDot (3x3) where each area starts */
        const float x = x0 + (float)(nt_route_x(area, 1, 0) * 2);
        C2D_DrawRectSolid(x - 2.0f, y - 0.0f, 0.934f, 6.0f, 6.0f, black);
        C2D_DrawRectSolid(x - 2.0f, y - 2.0f, 0.936f, 6.0f, 6.0f, BIG_WHITE);
    }
    draw_ui_scaled(UI_MAP_CROWN, x0 + NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT * 2.0f + 4.0f, y, 0.938f, 1.0f);
    for (pass = 0u; pass < 2u; ++pass) { /* all the shadows first, then the coloured path */
        px = x0; py = y; gx = 0.0f;
        for (i = 0u; i < g_route.count; ++i) {
            const NtRoutePoint *point = &g_route.point[i];
            const u32 color = pass ? loop_colors[point->loop % 4u] : black;
            const float drop = pass ? 0.0f : 2.0f, depth = pass ? 0.95f : 0.94f;
            const bool secret = point->area >= 100u;
            float nx, ny;
            if (i && point->loop != g_route.point[i - 1u].loop) { px = x0; py = y; gx = 0.0f; }
            gx = (float)nt_route_x(point->area, point->subarea, (int)gx);
            nx = x0 + gx * 2.0f;
            ny = y + (secret ? 20.0f : 0.0f); /* (segment + 1) below, twice */
            C2D_DrawLine(px + drop, py + 1.0f + drop, color, nx + drop, ny + 1.0f + drop, color, 2.0f, depth);
            if (secret) /* sprMapDotOut, 4x4 */
                C2D_DrawRectSolid(nx - 3.0f + drop, ny - 3.0f + drop, depth + 0.005f, 8.0f, 8.0f, color);
            else if (point->subarea == 1u)
                C2D_DrawRectSolid(nx - 2.0f + drop, ny - 2.0f + drop, depth + 0.005f, 6.0f, 6.0f, color);
            px = nx;
            py = ny;
        }
    }
    /* Each player's icon; in co-op they sit 3 GML pixels up-left and down-right of the spot. */
    {
        const bool duo = g_game.active_player_count > 1u;
        const bool swapped = g_game.partner_in_turn != 0u;
        unsigned seat;
        for (seat = 0u; seat < (duo ? 2u : 1u); ++seat) {
            const float off = duo ? (seat ? 3.0f : -3.0f) : 0.0f; /* _perplayer_offsets */
            if (duo) nt_game_draw_swap_partner(&g_game, seat != 0u);
            draw_roadmap_icon(g_game.player_race_id, seat ? g_coop_partner_skin : g_run_skin,
                g_game.players[0].active && g_game.players[0].headless != 0u,
                px + off, py + off, seat ? 0.975f : 0.97f);
        }
        if (duo) nt_game_draw_swap_partner(&g_game, swapped);
    }
}

static void render_pause_corners(void)
{
    static const NtStr names[4] =
        {NT_STR_PAUSE_MENU, NT_STR_SETTINGS, NT_STR_RETRY, NT_STR_RESUME};
    unsigned i;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_side_art();
    /* Splash first: glyph quads write depth and would cut boxes into a later splash. */
    draw_menu_splat(g_pause_corner % 2u ? 238.0f : 78.0f, g_pause_corner / 2u ? 196.0f : 44.0f);
    for (i = 0u; i < 4u; ++i)
    {
        /* scrMakePauseButtons: appear = 1, 3, 2, 3 (menu, settings, retry, resume). */
        static const uint8_t appear[4] = {1u, 3u, 2u, 3u};
        const float drop = appear[i] > g_pause_frame ? (float)(appear[i] - g_pause_frame) : 0.0f;
        draw_big_fit(i % 2u ? 238.0f : 78.0f, (i / 2u ? 196.0f : 44.0f) + drop, tr(names[i]),
            g_pause_corner == i ? BIG_WHITE : BIG_GRAY, 150.0f);
    }
    if (osGetTime() - g_saved_ms < 1000u)
        draw_saving_icon(304.0f, 224.0f, (unsigned)(osGetTime() / 66u));
}

/* MenuOptions/Other_10 "slider": track, filled part cut to the value, and the end cap. */
static void draw_option_slider(float x, float y, float value)
{
    const float width = floorf(PAUSE_BAR_W * value);
    C2D_Sprite sprite;
    C2D_Image image;
    Tex3DS_SubTexture crop;
    const Tex3DS_SubTexture *base;
    if (!g_ui_sheet || UI_SLIDER_END >= C2D_SpriteSheetCount(g_ui_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, UI_SLIDER);
    C2D_SpriteSetPos(&sprite, x - 1.0f, y - 6.0f);
    C2D_SpriteSetDepth(&sprite, 0.92f);
    C2D_DrawSprite(&sprite);
    image = C2D_SpriteSheetGetImage(g_ui_sheet, UI_SLIDER_FILL);
    base = image.subtex;
    if (image.tex && base && base->width > 9u) { /* draw_sprite_part from column 4 */
        const float w = width + 5.0f > (float)base->width - 4.0f ? (float)base->width - 4.0f : width + 5.0f;
        const float per_pixel = (base->right - base->left) / (float)base->width;
        crop.width = (uint16_t)w;
        crop.height = base->height;
        crop.left = base->left + per_pixel * 4.0f;
        crop.right = crop.left + per_pixel * w;
        crop.top = base->top;
        crop.bottom = base->bottom;
        image.subtex = &crop;
        C2D_DrawImageAt(image, x, y - 5.0f, 0.93f, NULL, 1.0f, 1.0f);
    }
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, UI_SLIDER_END);
    C2D_SpriteSetPos(&sprite, x + width + 4.0f - 4.0f, y + 2.0f - 8.0f);
    C2D_SpriteSetDepth(&sprite, 0.94f);
    C2D_DrawSprite(&sprite);
}

/* Pause, bottom screen: sliders and buttons for touch, D-pad and Select. */
static void draw_ui_scaled(size_t frame, float x, float y, float depth, float scale)
{
    C2D_Sprite sprite;
    if (!g_ui_sheet || frame >= C2D_SpriteSheetCount(g_ui_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, x, y);
    C2D_SpriteSetScale(&sprite, scale, scale);
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

/* scrDrawSidearts: the chosen 64x64 tile, here behind the in-game bottom screen. */
static void draw_side_art(void)
{
    const unsigned art = g_settings.percent[NT_SETTING_SIDEART] % NT_SETTINGS_SIDEARTS;
    unsigned x, y;
    if (!art) return;
    if (!g_sideart_sheet || art >= C2D_SpriteSheetCount(g_sideart_sheet)) return;
    for (y = 0u; y < 4u; ++y)
        for (x = 0u; x < 5u; ++x) {
            C2D_Sprite tile;
            C2D_SpriteFromSheet(&tile, g_sideart_sheet, art);
            if (!tile.image.subtex) return;
            C2D_SpriteSetPos(&tile, (float)x * 64.0f, (float)y * 64.0f);
            C2D_DrawSprite(&tile);
        }
}

static void draw_menu_splat(float x, float y)
{
    draw_ui_scaled(UI_MENU_SPLAT, x, y + 2.0f, 0.91f, 1.0f);
}

static void draw_saving_icon(float x, float y, unsigned frame)
{
    draw_ui_scaled(UI_SAVING + frame % 31u, x, y, 0.96f, 1.0f);
}

static const char *menu_title(unsigned page)
{
    static const NtStr names[7] = {NT_STR_SETTINGS, NT_STR_AUDIO, NT_STR_VIDEO, NT_STR_GAME,
        NT_STR_CONTROLS, NT_STR_LANGUAGE, NT_STR_CREDITS};
    return tr(names[page]);
}

static const char *menu_label(unsigned id)
{
    switch (id) {
    case NT_SETTING_AUTOAIM: return tr(NT_STR_AUTO_AIM);
    case NT_SETTING_MASTER: return tr(NT_STR_MASTER_VOLUME);
    case NT_SETTING_MUSIC: return tr(NT_STR_MUSIC_VOLUME);
    case NT_SETTING_SFX: return tr(NT_STR_SOUND_VOLUME);
    case NT_SETTING_AMBIENT: return tr(NT_STR_AMBIENT_VOLUME);
    case NT_SETTING_SHAKE: return tr(NT_STR_SCREENSHAKE);
    case NT_SETTING_CLOCK: return tr(NT_STR_SHOW_TIMER);
    case NT_SETTING_AREA: return tr(NT_STR_SHOW_AREA);
    case NT_SETTING_BOSS_INTRO: return tr(NT_STR_BOSS_INTROS);
    case NT_SETTING_AUTOPAUSE: return tr(NT_STR_AUTO_PAUSE);
    case NT_SETTING_KEY_FIRE: return tr(NT_STR_FIRE);
    case NT_SETTING_KEY_ACTIVE: return tr(NT_STR_ACTIVE);
    case NT_SETTING_KEY_SWAP: return tr(NT_STR_SWAP);
    case NT_SETTING_KEY_PICKUP: return tr(NT_STR_PICK_UP);
    case NT_SETTING_KEY_HORN: return nt_settings_label(id, g_language != NT_LANGUAGE_ES); /* added, not in the GML */
    case NT_SETTING_AIM_RETICLE: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_TOUCH_CARD: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_COOP_COLOR: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_TUTORIAL: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_CROSSHAIR: return tr(NT_STR_CROSSHAIR);
    case NT_SETTING_SIDEART: return tr(NT_STR_SIDE_ART);
    case NT_SETTING_FREEZE: return tr(NT_STR_FREEZE_FRAMES);
    default: return "";
    }
}

/* Setting ids of a page (MENU_CREDITS_ROW opens the credits). */
static unsigned menu_rows(unsigned page, const unsigned **rows)
{
    static const unsigned sound[4] =
        {NT_SETTING_MASTER, NT_SETTING_SFX, NT_SETTING_MUSIC, NT_SETTING_AMBIENT};
    static const unsigned video[6] =
        {NT_SETTING_SHAKE, NT_SETTING_FREEZE, NT_SETTING_CROSSHAIR, NT_SETTING_SIDEART,
         NT_SETTING_AIM_RETICLE, NT_SETTING_COOP_COLOR};
    static const unsigned game[7] = {NT_SETTING_BOSS_INTRO, NT_SETTING_CLOCK, NT_SETTING_AREA,
        NT_SETTING_AUTOPAUSE, NT_SETTING_AUTOAIM, NT_SETTING_TUTORIAL, MENU_CREDITS_ROW};
    static const unsigned controls[7] = {NT_SETTING_KEY_FIRE, NT_SETTING_KEY_ACTIVE,
        NT_SETTING_KEY_SWAP, NT_SETTING_KEY_PICKUP, NT_SETTING_KEY_HORN, NT_SETTING_TOUCH_CARD,
        MENU_CPP_ROW};
    if (rows) *rows = page == MENU_SOUND ? sound : page == MENU_VIDEO ? video :
        page == MENU_GAME ? game : page == MENU_CONTROLS ? controls : NULL;
    switch (page) {
    case MENU_MAIN: return 5u;
    case MENU_SOUND: return 4u;
    case MENU_VIDEO: return 6u;
    case MENU_GAME: return 7u;
    case MENU_CONTROLS: return nt3ds_input_is_new3ds() ? 6u : 7u;
    case MENU_LANGUAGE: return NT_SETTINGS_LANGUAGES;
    default: return 0u;
    }
}

#define MENU_BIG_Y 66.0f
#define MENU_BIG_H 34.0f
#define MENU_LANG_Y 54.0f
#define MENU_LANG_H 29.0f
#define MENU_ROW_Y 52.0f
#define MENU_ROW_H 28.0f
#define MENU_ROW_STEP(count) ((count) > 6u ? 26.0f : MENU_ROW_H) /* seven rows still fit */

static void menu_change(NtSettingId id, int direction)
{
    const uint8_t before = g_settings.percent[id];
    nt_settings_step(&g_settings, id, direction);
    if (g_settings.percent[id] == before) return;
    g_settings_dirty = true;
    apply_settings();
    ui_sound(NT_SND_sndSlider);
}

static void menu_open(unsigned page)
{
    g_menu_row = page == MENU_MAIN && g_menu_page >= MENU_SOUND && g_menu_page <= MENU_LANGUAGE ?
        g_menu_page - MENU_SOUND : 0u;
    g_menu_page = page;
    g_bind_id = -1;
    ui_sound(NT_SND_sndClick);
}

/* Returns true when the whole menu closes. */
static bool menu_input(u32 down, u32 held)
{
    const unsigned *rows = NULL;
    const unsigned count = menu_rows(g_menu_page, &rows);
    const bool big = g_menu_page == MENU_MAIN || g_menu_page == MENU_LANGUAGE;
    bool confirm = (down & KEY_A) != 0;
    int step = (down & KEY_DRIGHT) ? 1 : (down & KEY_DLEFT) ? -1 : 0;
    touchPosition tp = {0, 0};
    if (g_bind_id >= 0) {
        /* waiting for the new button: D-pad, START and SELECT are not assignable; a tap cancels */
        static const u32 keys[NT_BUTTON_COUNT] =
            {KEY_R, KEY_L, KEY_ZR, KEY_ZL, KEY_A, KEY_B, KEY_X, KEY_Y};
        unsigned b;
        if (down & KEY_TOUCH) {
            g_bind_id = -1;
            ui_sound(NT_SND_sndClick);
            return false;
        }
        for (b = 0u; b < NT_BUTTON_COUNT; ++b) {
            if (!(down & keys[b])) continue;
            nt_settings_bind(&g_settings, (NtSettingId)g_bind_id, b);
            g_bind_id = -1;
            g_settings_dirty = true;
            apply_settings();
            ui_sound(NT_SND_sndSlider);
            break;
        }
        return false;
    }
    if ((down | held) & KEY_TOUCH) hidTouchRead(&tp);
    if ((down & KEY_B) || ((down & KEY_TOUCH) && tp.px < 56u && tp.py < 40u)) {
        if (g_menu_page == MENU_MAIN) {
            if (g_settings_dirty) save_settings();
            ui_sound(NT_SND_sndClick);
            return true;
        }
        menu_open(g_menu_page == MENU_CREDITS ? MENU_GAME : MENU_MAIN);
        if (g_settings_dirty) save_settings();
        return false;
    }
    if (!count) return false;
    if (g_menu_row >= count) g_menu_row = 0u;
    if (down & KEY_DDOWN) { g_menu_row = (g_menu_row + 1u) % count; ui_sound(NT_SND_sndHover); }
    if (down & KEY_DUP) { g_menu_row = (g_menu_row + count - 1u) % count; ui_sound(NT_SND_sndHover); }
    if ((down | held) & KEY_TOUCH) {
        const bool languages = g_menu_page == MENU_LANGUAGE;
        const float height = languages ? MENU_LANG_H : big ? MENU_BIG_H : MENU_ROW_STEP(count);
        const float top = (languages ? MENU_LANG_Y : big ? MENU_BIG_Y : MENU_ROW_Y) - height * 0.5f;
        const float y = (float)tp.py;
        if (y >= top && y < top + height * (float)count) {
            const unsigned row = (unsigned)((y - top) / height);
            if (down & KEY_TOUCH) {
                if (row != g_menu_row) ui_sound(NT_SND_sndHover);
                g_menu_row = row;
                confirm = true;
            }
            /* sliders follow the finger */
            if (!big && rows && rows[row] < NT_SETTING_COUNT && (float)tp.px >= PAUSE_BAR_X - 12.0f) {
                const NtSettingId id = (NtSettingId)rows[row];
                if (!nt_settings_is_toggle(id) && !nt_settings_is_key(id) &&
                    !nt_settings_choice_max(id)) {
                    const uint8_t before = g_settings.percent[id];
                    g_menu_row = row;
                    nt_settings_set(&g_settings, id,
                        (int)(((float)tp.px - PAUSE_BAR_X) * 100.0f / PAUSE_BAR_W));
                    if (g_settings.percent[id] != before) {
                        g_settings_dirty = true;
                        apply_settings();
                        ui_sound(NT_SND_sndSlider);
                    }
                    confirm = false;
                }
            }
        }
    }
    if (g_menu_page == MENU_MAIN) {
        if (confirm) menu_open(MENU_SOUND + g_menu_row);
    } else if (g_menu_page == MENU_LANGUAGE) {
        if (confirm && g_menu_row != g_settings.percent[NT_SETTING_LANGUAGE]) {
            nt_settings_set(&g_settings, NT_SETTING_LANGUAGE, (int)g_menu_row);
            g_settings_dirty = true;
            apply_settings();
            ui_sound(NT_SND_sndClick);
        }
    } else if (rows) {
        const unsigned id = rows[g_menu_row];
        if (id == MENU_CPP_ROW) {
            /* not during a co-op run: the screen would stop the link */
            if (confirm && !g_coop_link) nt3ds_cpp_calibration_applet();
        } else if (id == MENU_CREDITS_ROW) {
            if (confirm) menu_open(MENU_CREDITS);
        } else if (nt_settings_is_toggle((NtSettingId)id)) {
            if (confirm) menu_change((NtSettingId)id, g_settings.percent[id] ? -1 : 1);
            else if (step) menu_change((NtSettingId)id, step);
        } else if (nt_settings_is_key((NtSettingId)id)) {
            if (confirm) {
                g_bind_id = (int)id;
                ui_sound(NT_SND_sndClick);
            }
        } else if (nt_settings_choice_max((NtSettingId)id)) {
            if (step) menu_change((NtSettingId)id, step);
            else if (confirm) { /* a tap walks the list and wraps */
                nt_settings_set(&g_settings, (NtSettingId)id,
                    (int)((g_settings.percent[id] + 1u) %
                        (nt_settings_choice_max((NtSettingId)id) + 1u)));
                g_settings_dirty = true;
                ui_sound(NT_SND_sndSlider);
            }
        } else if (step) {
            menu_change((NtSettingId)id, step);
        }
    }
    return false;
}

/* MenuOptions: black band with the page name and the back arrow, one page at a time. */
static void render_pause_bottom(void)
{
    const unsigned *rows = NULL;
    unsigned count, i;
    if (!g_title_settings && !g_pause_settings) {
        render_pause_corners();
        return;
    }
    count = menu_rows(g_menu_page, &rows);
    C2D_TargetClear(g_bottom, C2D_Color32(52, 22, 74, 255));
    C2D_SceneBegin(g_bottom);
    /* The video page previews the side art; during a pause it stays behind every page. */
    if (g_title_settings && g_menu_page != MENU_VIDEO)
        draw_spiral(&g_title_spiral, 1, 160.0f, 130.0f, false);
    else draw_side_art();
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 320.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 222.0f, 0.90f, 320.0f, 18.0f, C2D_Color32(0, 0, 0, 255));
    draw_big_fit(160.0f, 18.0f, menu_title(g_menu_page), BIG_GRAY, 220.0f);
    draw_ui_scaled(UI_BACK + (size_t)(osGetTime() / 100u % 6u), 24.0f, 19.0f, 0.95f, 1.2f);
    if (g_menu_page == MENU_CREDITS) {
        static const char *const team[7] = {"VLAMBEER", "PAUL VEER", "JUKIO KALLIO",
            "JOONAS TURNER", "JUSTIN CHAN", "YELLOWAFTERLIFE", "PORT: NESSUNAFIORE"};
        for (i = 0u; i < 7u; ++i)
            (void)draw_centered_text(160.0f, 52.0f + (float)i * 22.0f, team[i], 300.0f, BIG_WHITE);
        return;
    }
    if (g_menu_page == MENU_MAIN || g_menu_page == MENU_LANGUAGE) {
        static const char *const languages[NT_SETTINGS_LANGUAGES] =
            {"ENGLISH", "ESPAÑOL", "FRANÇAIS", "ITALIANO", "PORTUGUÊS", "РУССКИЙ"};
        const bool language = g_menu_page == MENU_LANGUAGE;
        if (g_menu_row < count) /* behind every row (see render_pause_corners) */
            draw_menu_splat(160.0f, language ? MENU_LANG_Y + (float)g_menu_row * MENU_LANG_H :
                MENU_BIG_Y + (float)g_menu_row * MENU_BIG_H);
        for (i = 0u; i < count; ++i) {
            const float y = language ? MENU_LANG_Y + (float)i * MENU_LANG_H :
                MENU_BIG_Y + (float)i * MENU_BIG_H;
            const char *name = language ? languages[i] : menu_title(MENU_SOUND + i);
            const bool current = language &&
                i == (unsigned)g_settings.percent[NT_SETTING_LANGUAGE];
            draw_big_text(160.0f, y, name, i == g_menu_row || current ? BIG_WHITE : BIG_GRAY);
        }
        return;
    }
    for (i = 0u; rows && i < count; ++i) {
        const float y = MENU_ROW_Y + (float)i * MENU_ROW_STEP(count);
        const bool selected = i == g_menu_row;
        const u32 text = selected ? BIG_WHITE : C2D_Color32(150, 160, 175, 255);
        const unsigned id = rows[i];
        char line[16];
        if (selected)
            C2D_DrawRectSolid(4.0f, y - 11.0f, 0.905f, 312.0f, 22.0f, C2D_Color32(0, 0, 0, 200));
        if (id == MENU_CPP_ROW) { /* added: green once the accessory answers */
            draw_fit_line(12.0f, y - 4.0f, "CIRCLE PAD PRO", text, PAUSE_BAR_X - 20.0f);
            char label[32], status[48] = "";
            nt3ds_cpp_status(status, sizeof(status));
            (void)snprintf(label, sizeof(label), "%s",
                g_language != NT_LANGUAGE_ES ? "CALIBRATE" : "CALIBRAR");
            draw_fit_line(PAUSE_BAR_X, y - 4.0f, label,
                nt3ds_cpp_connected() ? C2D_Color32(120, 230, 130, 255) : text, 316.0f - PAUSE_BAR_X);
            draw_fit_line(12.0f, y + 12.0f, status, text, 296.0f); /* diagnosis, for a photo */
            continue;
        }
        if (id == MENU_CREDITS_ROW) {
            draw_fit_line(12.0f, y - 4.0f, tr(NT_STR_VIEW_CREDITS), text, 296.0f);
            continue;
        }
        draw_fit_line(12.0f, y - 4.0f, menu_label(id), text, PAUSE_BAR_X - 20.0f);
        if (nt_settings_is_toggle((NtSettingId)id)) {
            draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f,
                tr(g_settings.percent[id] ? NT_STR_YES : NT_STR_NO), text);
        } else if (nt_settings_is_key((NtSettingId)id)) {
            /* NtButton order: R, L, ZR, ZL, A, B, X, Y */
            static const uint8_t glyph[NT_BUTTON_COUNT] = {5, 4, 7, 6, 0, 1, 2, 3};
            const unsigned button = g_settings.percent[id] % NT_BUTTON_COUNT;
            if ((int)id == g_bind_id) {
                draw_fit_line(PAUSE_BAR_X, y - 4.0f, tr(NT_STR_PRESS_KEY),
                    C2D_Color32(255, 240, 130, 255), 316.0f - PAUSE_BAR_X);
            } else if (g_ui_sheet && UI_SWITCH + glyph[button] < C2D_SpriteSheetCount(g_ui_sheet)) {
                draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, "<     >", text);
                draw_ui_scaled(UI_SWITCH + glyph[button],
                    PAUSE_BAR_X + 20.0f + nt_font_measure_width(1.0f, "<     >") * 0.5f, y, 0.96f, 1.0f);
            } else {
                snprintf(line, sizeof(line), "< %s >", nt_button_name(button));
                draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, line, text);
            }
        } else if (id == NT_SETTING_CROSSHAIR) {
            draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, "<     >", text);
            draw_ui_scaled(UI_CROSSHAIR + g_settings.percent[id] % NT_SETTINGS_CROSSHAIRS,
                PAUSE_BAR_X + 20.0f + nt_font_measure_width(1.0f, "<     >") * 0.5f, y, 0.96f, 1.0f);
        } else if (id == NT_SETTING_COOP_COLOR) { /* the name in its own colour */
            const unsigned choice = g_settings.percent[id];
            const uint32_t rgb = nt_coop_color(choice, 0u);
            char color_line[24];
            (void)snprintf(color_line, sizeof(color_line), "< %s >",
                nt_coop_color_name(choice, g_language != NT_LANGUAGE_ES));
            draw_fit_line(PAUSE_BAR_X, y - 4.0f, color_line,
                choice ? C2D_Color32((rgb >> 16) & 255u, (rgb >> 8) & 255u, rgb & 255u, 255) : text,
                316.0f - PAUSE_BAR_X);
        } else if (id == NT_SETTING_SIDEART) {
            if (g_settings.percent[id])
                snprintf(line, sizeof(line), "< %u >", (unsigned)g_settings.percent[id]);
            else snprintf(line, sizeof(line), "< %s >", tr(NT_STR_NONE));
            draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, line, text);
        } else {
            draw_option_slider(PAUSE_BAR_X, y - 3.0f, (float)g_settings.percent[id] / 100.0f);
            snprintf(line, sizeof(line), "%u%%", (unsigned)g_settings.percent[id]);
            draw_pause_line(PAUSE_BAR_X + 2.0f, y - 8.0f, line, BIG_WHITE);
        }
    }
}

static bool death_screen(void)
{
    return g_game.game_over && g_start_mode_confirmed && !g_debug_map_mode &&
        !g_gallery_mode && !g_char_select_mode && !g_title_settings;
}

/* Blasts and the portal strike play their own animation, like the original killer picture. */
static bool draw_death_blast(const char *source, float x, float y)
{
    C2D_SpriteSheet sheet = g_weapon_sheet;
    unsigned base = 0u, count = 0u;
    float scale = 1.0f;
    C2D_Sprite sp;
    if (strcmp(source, "Explosion") == 0) {
        const NtAreaAtlas *atlas = g_sheet_area >= 0 ? nt_area_atlas_find(g_sheet_area) : NULL;
        if (atlas) { sheet = g_sheet; base = atlas->sniper_explosion_frame; count = atlas->sniper_explosion_count; }
    } else if (strcmp(source, "SmallExplosion") == 0) {
        base = nt_weapon_fx_atlas.small_explosion_frame; count = nt_weapon_fx_atlas.small_explosion_count;
    } else if (strcmp(source, "GreenExplosion") == 0) {
        base = nt_weapon_fx_atlas.green_explosion_frame; count = nt_weapon_fx_atlas.green_explosion_count;
    } else if (strcmp(source, "PopoExplosion") == 0) {
        base = nt_weapon_fx_atlas.popo_explosion_frame; count = nt_weapon_fx_atlas.popo_explosion_count;
        scale = 0.75f; /* 96 px tall */
    } else if (strcmp(source, "RogueStrike") == 0) {
        sheet = g_char_sheet; base = nt_ability_atlas.rogue_strike_frame; count = nt_ability_atlas.rogue_strike_count;
    }
    if (!sheet || !count) return false;
    base += (unsigned)(osGetTime() / 83u % count); /* image_speed 0.4 at 30 steps */
    if (base >= C2D_SpriteSheetCount(sheet)) return false;
    C2D_SpriteFromSheet(&sp, sheet, base);
    if (!sp.image.subtex) return false;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, scale, scale);
    C2D_SpriteSetDepth(&sp, 0.96f);
    C2D_DrawSprite(&sp);
    return true;
}

/* The idle sprite of what killed the player (scrDeathCauseGetSprite). */
static bool draw_death_cause(const char *source, float x, float y)
{
    static const char *const effects[5] =
        {"Explosion", "PopoExplosion", "ToxicGas", "Disc", "BloodHammer"};
    const NtBossData *bd;
    bool drawn = false;
    unsigned i;
    if (!source) return false;
    if (draw_death_blast(source, x, y)) return true;
    for (i = 0u; i < 5u; ++i) {
        if (strcmp(source, effects[i]) == 0) {
            draw_ui_scaled(UI_CAUSE_EXPLOSION + i, x, y, 0.96f, 1.0f);
            return true;
        }
    }
    /* World sprites carry no depth of their own: draw them over the overlay. */
    C2D_Flush();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_ALL);
    if (strcmp(source, "IceFlower") == 0) { /* HitId.IceFlower: the flower's idle sprite */
        draw_secret_frame(SECRET_FLOWER, x, y, 1.0f);
        C2D_Flush();
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
        return true;
    }
    bd = nt_boss_by_gml_name(source);
    if (bd) {
        const NtBossAtlasEntry *ba = nt_boss_atlas_find(bd->id);
        C2D_SpriteSheet sheet = ba ? ensure_boss_sheet(ba->sheet) : NULL;
        if (sheet && ba->idle_count) {
            C2D_Sprite sprite;
            C2D_SpriteFromSheet(&sprite, sheet,
                ba->idle_frame + (unsigned)(osGetTime() / 100u) % ba->idle_count);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sprite, x, y);
                C2D_DrawSprite(&sprite);
                drawn = true;
            }
        }
    } else {
        drawn = draw_enemy_sprite(source, NT_GAME_STATE_IDLE, x, y, 0.0f,
            (float)(osGetTime() / 100u % 64u));
    }
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    return drawn;
}

/* GameOver/Draw_0 over the frozen level: letterbox, outcome, score, road map and killer. */
static void render_death_top(void)
{
    const int area = g_game.current_area_id;
    const u32 black = C2D_Color32(0, 0, 0, 255);
    const char *title;
    char line[40];
    float width;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.89f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 178)); /* GameOver/Draw_0: alpha 0.7 */
    const float dy = g_rank_run ? 16.0f : 0.0f; /* the DAILY / WEEKLY label takes a line more */
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 400.0f, 36.0f + dy, black);
    C2D_DrawRectSolid(0.0f, 216.0f, 0.90f, 400.0f, 24.0f, black);
    if (g_loops) title = tr(NT_STR_STRUGGLE_CONTINUES);
    else if (area == 7 && g_game.current_subarea == 3u) title = tr(NT_STR_ALMOST_REACHED);
    else title = tr(NT_STR_DID_NOT_REACH);
    if (g_rank_run) {
        draw_big_text(200.0f, 14.0f, g_rank_kind == NT_RANK_DAILY ? rk_t("DAILY", "DIARIA") : rk_t("WEEKLY", "SEMANAL"),
            BIG_WHITE);
        (void)draw_centered_text(200.0f, 30.0f, title, 380.0f, BIG_WHITE);
    } else {
        (void)draw_centered_text(200.0f, 14.0f, title, 380.0f, BIG_WHITE);
    }
    /* zone and kills, centred above the road map */
    nt_area_map_name(area, g_game.current_subarea, (unsigned)g_loops, line, sizeof(line));
    draw_ui_sprite(UI_SPLAT, 156.0f, 52.0f + dy, 0.93f, 1.0f);
    draw_ui_sprite(UI_SPLAT, 252.0f, 52.0f + dy, 0.93f, 1.0f);
    draw_pause_line(136.0f, 45.0f + dy, line, BIG_WHITE);
    draw_ui_sprite(UI_KILLS, 230.0f, 49.0f + dy, 0.95f, 1.0f);
    snprintf(line, sizeof(line), "%u", (unsigned)g_game.enemies_killed);
    draw_pause_line(242.0f, 45.0f + dy, line, BIG_WHITE);
    draw_roadmap(200.0f, 84.0f + dy);
    draw_ui_sprite(UI_SPLAT, 200.0f, 134.0f + dy, 0.93f, 1.0f);
    draw_big_text(200.0f, 132.0f + dy, tr(NT_STR_KILLED_BY), BIG_WHITE);
    if (!draw_death_cause(g_game.death_source, 200.0f, 176.0f + dy) && g_game.death_cause[0]) {
        width = nt_font_measure_width(1.0f, g_game.death_cause);
        draw_pause_line(200.0f - width * 0.5f, 172.0f + dy, g_game.death_cause, BIG_WHITE);
    }
    draw_clock();
}

static void render_death_bottom(void)
{
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_side_art();
    if (g_death_ticks < 30u) return; /* no accidental retry while still firing */
    if (g_rank_run && g_rank_kind == NT_RANK_DAILY) { /* one attempt per day: only the way back */
        draw_big_text(160.0f, 120.0f, tr(NT_STR_PAUSE_MENU), BIG_WHITE);
        return;
    }
    draw_big_text(160.0f, 80.0f, tr(NT_STR_RETRY),
        g_death_cursor == 0u ? BIG_WHITE : BIG_GRAY);
    draw_big_text(160.0f, 160.0f, tr(NT_STR_PAUSE_MENU),
        g_death_cursor == 1u ? BIG_WHITE : BIG_GRAY);
}

/* AchievementSplash/Other_10.gml over the bottom of the top screen. */
static void draw_achievement_splash(void)
{
    const unsigned column = text_column();
    unsigned ticks, id;
    float index, height, y = 212.0f;
    char first[96];
    const char *name, *text;
    u32 ink = C2D_Color32(255, 235, 90, 255), sub_ink = C2D_Color32(195, 210, 225, 255);
    if (!g_splash.count) return;
    ticks = (unsigned)((osGetTime() - g_splash.ms) / 33u);
    if (ticks >= 100u) { /* alarm 90 and the slide out: the next one */
        --g_splash.count;
        memmove(g_splash.id, g_splash.id + 1, g_splash.count);
        g_splash.ms = osGetTime();
        if (!g_splash.count) return;
        ticks = 0u;
    }
    id = g_splash.id[0];
    if (id >= NT_ACHIEVEMENT_COUNT) return;
    index = ticks < 90u ? 4.0f * (1.0f - powf(0.2f, (float)ticks))
                        : 4.0f * powf(0.2f, (float)(ticks - 89u));
    if (index <= 0.4f) return;
    if (id == NT_ACH_CAPTAIN) {
        ink = C2D_Color32(110, 185, 255, 255); sub_ink = BIG_WHITE;
    } else if (id == NT_ACH_THRONE || id == NT_ACH_THRONE2) {
        ink = C2D_Color32(110, 245, 110, 255); sub_ink = BIG_WHITE;
    }
    name = nt_achievements[id].name[column];
    text = nt_achievements[id].text[column];
    height = 20.0f + 13.0f;
    C2D_DrawRectSolid(0.0f, y - 6.0f, 0.95f, 400.0f, index * 8.0f < height ? index * 8.0f : height,
        C2D_Color32(0, 0, 0, 235));
    if (index <= 1.0f) return;
    y += index * 2.0f - 8.0f;
    snprintf(first, sizeof(first), "%s", name);
    if (nt_font_measure_width(1.0f, first) < 320.0f && nt_font_measure_width(1.0f, text) < 320.0f) {
        draw_ui_sprite(UI_TROPHY, 32.0f, y + 8.0f, 0.97f, 1.0f);
        draw_ui_sprite(UI_TROPHY, 368.0f, y + 8.0f, 0.97f, 1.0f);
    }
    draw_pause_line(floorf(200.0f - nt_font_measure_width(1.0f, first) * 0.5f), y, first, ink);
    (void)draw_centered_text(200.0f, y + 11.0f, text, 390.0f, sub_ink);
}
