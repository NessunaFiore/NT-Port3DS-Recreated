/* Popups and the top-screen world render.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

/* TopCont/Draw_0.gml:121-126: PopupText, clamped inside the view, centred. */
static void draw_popups(float camera_x, float camera_y)
{
    static const char *const ammo_en[6] = { "", "BULLETS", "SHELLS", "BOLTS", "EXPLOSIVES", "ENERGY" };
    static const char *const ammo_es[6] = { "", "BALAS", "CARTUCHOS", "VIROTES", "EXPLOSIVOS", "ENERGIA" };
    const bool es = g_language == NT_LANGUAGE_ES;
    size_t i;
    if (!g_font_sheet || g_loading_frames) return;
    for (i = 0u; i < NT_GAME_POPUP_CAPACITY; ++i) {
        const NtGamePopup *p = &g_game.popups[i];
        const char *ammo = (p->arg >= 1u && p->arg <= 5u) ? (es ? ammo_es : ammo_en)[p->arg] : "";
        char text[64];
        float x, y;
        if (!nt_game_popup_visible(p)) continue;
        switch (p->kind) {
        case NT_POPUP_LEVEL:
            if (p->value >= 10) snprintf(text, sizeof(text), "%s", es ? "NIVEL ULTRA!" : "LEVEL ULTRA!");
            else if (es) snprintf(text, sizeof(text), "NIVEL %d!", (int)p->value);
            else snprintf(text, sizeof(text), "LEVEL %d!", (int)p->value);
            break;
        case NT_POPUP_WEAPON: {
            const char *name = nt_weapon_name((uint16_t)p->value, g_settings.percent[NT_SETTING_LANGUAGE]);
            if (!name) { const NtWeaponData *w = nt_weapon_by_id((uint16_t)p->value); name = w ? w->name : "?"; }
            snprintf(text, sizeof(text), "%s!", name);
            break;
        }
        case NT_POPUP_AMMO: snprintf(text, sizeof(text), "+%d %s", (int)p->value, ammo); break;
        case NT_POPUP_AMMO_MAX: snprintf(text, sizeof(text), "MAX %s", ammo); break;
        case NT_POPUP_HP:
            if (es) snprintf(text, sizeof(text), "+%d PV", (int)p->value);
            else snprintf(text, sizeof(text), "+%d HP", (int)p->value);
            break;
        case NT_POPUP_HP_MAX: snprintf(text, sizeof(text), "%s", es ? "PV MAX" : "MAX HP"); break;
        case NT_POPUP_LOW_AMMO:
            if (es) snprintf(text, sizeof(text), "FALTA %s", ammo);
            else snprintf(text, sizeof(text), "NOT ENOUGH %s", ammo);
            break;
        case NT_POPUP_NO_RADS: snprintf(text, sizeof(text), "%s", es ? "FALTAN RADS" : "NOT ENOUGH RADS"); break;
        default: snprintf(text, sizeof(text), "%s", es ? "VACIO" : "EMPTY"); break;
        }
        x = p->x * NT_WORLD_SCALE - camera_x;
        y = p->y * NT_WORLD_SCALE - camera_y;
        if (x < 20.0f) x = 20.0f;
        if (x > 380.0f) x = 380.0f;
        if (y < 5.0f) y = 5.0f;
        if (y > 235.0f) y = 235.0f;
        draw_nt_font_text(floorf(x - nt_font_measure_width(1.0f, text) * 0.5f), floorf(y - 5.0f), 1.0f,
            text, C2D_Color32(255, 255, 255, 255));
    }
}

/* draw_pickup_button with a gamepad (scrDrawPlayerHUD): sprEPickup's empty box over the weapon
   the player stands on, with the bound Switch button in it. */
static void draw_pickup_prompt(float camera_x, float camera_y)
{
    static const uint8_t glyph[NT_BUTTON_COUNT] = {5, 4, 7, 6, 0, 1, 2, 3}; /* R L ZR ZL A B X Y */
    const bool guest = g_coop_link && g_coop_role == NT_COOP_ROLE_GUEST;
    const NtGamePickup *drop;
    float x, y;
    if (g_loading_frames) return;
    if (guest) nt_game_draw_swap_partner(&g_game, true);
    drop = nt_game_nearest_weapon_drop(&g_game);
    if (guest) nt_game_draw_swap_partner(&g_game, false);
    if (!drop) return;
    x = floorf(drop->x * NT_WORLD_SCALE - camera_x);
    y = floorf(drop->y * NT_WORLD_SCALE - camera_y) - 7.0f;
    draw_extra_at(NT_EXTRA_PICKUP_KEY_FRAME + 1u, x, y, 5.0f, 14.0f); /* subimage 1: no letter */
    draw_ui_scaled(UI_SWITCH + glyph[g_settings.percent[NT_SETTING_KEY_PICKUP] % NT_BUTTON_COUNT],
        x, y - 8.0f, 0.91f, 1.0f);
}

/* scrShadows: each wall's outline mirrored under its base (y + 2 + 16, yscale -1), so the shade
   keeps the wall's own shape. Only the rows that fall below the wall base are drawn, and only
   over floor: the exterior ring never casts one. */
static void draw_wall_shadows(const NtWorldTiles *wt, const NtAreaAtlas *atlas, float scale,
    float camera_x, float camera_y, float view_w, int area)
{
    C2D_SpriteSheet wsheet = active_world_sheet();
    C2D_ImageTint tint;
    int sx0, sy0, sx1, sy1, sx, sy;
    if (!wsheet || !atlas || !atlas->wall_out_count || !wt->sub_kind) return;
    sx0 = (int)floorf(camera_x / (16.0f * scale)) - 1;
    sy0 = (int)floorf(camera_y / (16.0f * scale)) - 1;
    sx1 = (int)floorf((camera_x + view_w) / (16.0f * scale)) + 2;
    sy1 = (int)floorf((camera_y + 240.0f) / (16.0f * scale)) + 2;
    if (sx0 < 0) sx0 = 0;
    if (sy0 < 0) sy0 = 0;
    if (sx1 >= (int)wt->sub_width) sx1 = (int)wt->sub_width - 1;
    if (sy1 + 1 >= (int)wt->sub_height) sy1 = (int)wt->sub_height - 2;
    C2D_PlainImageTint(&tint, area_shadow_color(area), 1.0f);
    for (sy = sy0; sy <= sy1; ++sy)
        for (sx = sx0; sx <= sx1; ++sx) {
            const size_t sidx = (size_t)sy * (size_t)wt->sub_width + (size_t)sx;
            const uint8_t below = wt->sub_kind[sidx + wt->sub_width];
            NtWallOutlineRect rc;
            unsigned frame, r1;
            C2D_Image img;
            C2D_Sprite flip;
            Tex3DS_SubTexture crop;
            const Tex3DS_SubTexture *base;
            if (wt->sub_kind[sidx] != NT_SUB_WALL ||
                (below != NT_SUB_FLOOR && below != NT_SUB_FLOOR_EXPLO)) continue;
            rc = nt_world_wall_lrwh(wt, sx, sy);
            r1 = (unsigned)rc.r + rc.h;
            if (r1 > 15u) r1 = 15u; /* rows 0..14 land below the wall base */
            if (r1 <= rc.r) continue;
            frame = atlas->wall_out_frame + (((unsigned)(wt->sub_meta[sidx] & NT_SUB_META_OUT_MASK) >>
                NT_SUB_META_OUT_SHIFT) % atlas->wall_out_count);
            if (frame >= C2D_SpriteSheetCount(wsheet)) continue;
            img = C2D_SpriteSheetGetImage(wsheet, frame);
            base = img.subtex;
            if (!img.tex || !base || !base->width || !base->height) continue;
            crop.width = rc.w;
            crop.height = (uint16_t)(r1 - rc.r);
            crop.left = base->left + (base->right - base->left) * ((float)rc.l / (float)base->width);
            crop.right = base->left + (base->right - base->left) * ((float)(rc.l + rc.w) / (float)base->width);
            crop.top = base->top + (base->bottom - base->top) * ((float)rc.r / (float)base->height);
            crop.bottom = base->top + (base->bottom - base->top) * ((float)r1 / (float)base->height);
            /* mirrored about its own centre, like the flipped guns (a sprite flips reliably) */
            C2D_SpriteFromSheet(&flip, wsheet, frame);
            flip.image.subtex = &crop;
            C2D_SpriteSetCenter(&flip, 0.5f, 0.5f);
            C2D_SpriteSetPos(&flip,
                floorf((float)(sx * 16 - 4 + (int)rc.l) * scale - camera_x) + (float)rc.w * 0.5f * scale,
                floorf((float)(sy * 16 + 30 - (int)r1) * scale - camera_y) +
                    (float)(r1 - rc.r) * 0.5f * scale);
            C2D_SpriteSetScale(&flip, scale, -scale);
            C2D_SpriteSetDepth(&flip, 0.0f);
            C2D_DrawSpriteTinted(&flip, &tint);
        }
}

static void draw_shadows(const DrawContext *context, bool walls)
{
    if (walls && g_world_tiles.sub_kind)
        draw_wall_shadows(&g_world_tiles, current_atlas(), NT_WORLD_SCALE, context->camera_x,
            context->camera_y, 400.0f, current_area_id());
    g_shadow_pass = true;
    nt_game_draw(&g_game, draw_game_entity, (void *)context);
    nt_game_draw_overlay(&g_game, draw_game_entity, (void *)context);
    g_shadow_pass = false;
}

/* 'N' 'X': shown, shape, x, y. Sent when it changes, at most every 6 frames (the online relay counts
   messages), and once a second otherwise so a lost one heals. */
static void coop_send_crosshair(bool shown, float x, float y)
{
    static uint8_t last[8], ticks;
    const int16_t ix = shown ? (int16_t)floorf(x) : 0, iy = shown ? (int16_t)floorf(y) : 0;
    const uint8_t msg[8] = {'N', 'X', shown ? 1u : 0u,
        (uint8_t)(g_settings.percent[NT_SETTING_CROSSHAIR] % NT_SETTINGS_CROSSHAIRS),
        (uint8_t)(uint16_t)ix, (uint8_t)((uint16_t)ix >> 8), (uint8_t)(uint16_t)iy, (uint8_t)((uint16_t)iy >> 8)};
    if (ticks < 60u) ++ticks;
    if (ticks < 6u || (ticks < 60u && memcmp(msg, last, sizeof(msg)) == 0)) return;
    (void)nt_link_send(msg, sizeof(msg));
    memcpy(last, msg, sizeof(msg));
    ticks = 0u;
}

/* The other player's crosshair: their shape in their co-op colour, gliding between the updates. */
static void draw_partner_crosshair(float camera_x, float camera_y)
{
    static float x, y;
    static bool placed;
    const size_t frame = UI_CROSSHAIR + g_coop_aim_shape % NT_SETTINGS_CROSSHAIRS;
    C2D_Sprite ch;
    C2D_ImageTint tint;
    if (!g_coop_aim_shown || osGetTime() - g_coop_aim_ms > 2000u ||
        !g_ui_sheet || frame >= C2D_SpriteSheetCount(g_ui_sheet)) {
        placed = false;
        return;
    }
    if (!placed) { x = (float)g_coop_aim_x; y = (float)g_coop_aim_y; placed = true; }
    x += ((float)g_coop_aim_x - x) * 0.35f;
    y += ((float)g_coop_aim_y - y) * 0.35f;
    C2D_SpriteFromSheet(&ch, g_ui_sheet, frame);
    if (!ch.image.subtex) return;
    C2D_PlainImageTint(&tint, seat_color(local_is_guest() ? 0u : 1u), 0.85f);
    C2D_SpriteSetCenter(&ch, 0.5f, 0.5f);
    C2D_SpriteSetPos(&ch, floorf(x * NT_WORLD_SCALE - camera_x), floorf(y * NT_WORLD_SCALE - camera_y));
    C2D_SpriteSetScale(&ch, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSpriteTinted(&ch, &tint);
}

/* In co-op your own crosshair wears your colour too, at the strength of the partner's. */
static void coop_tint_own_crosshair(C2D_ImageTint *tint, u8 alpha)
{
    const bool duo = g_coop_link && g_game.active_player_count > 1u;
    const u32 color = duo ? seat_color(local_is_guest() ? 1u : 0u) : C2D_Color32(255, 255, 255, 255);
    C2D_PlainImageTint(tint, (color & 0x00FFFFFFu) | ((u32)alpha << 24), duo ? 0.85f : 0.0f);
}

static void render_top(void)
{
    int x, y;
    const NtEntity *player = nt_game_camera_target(&g_game, /* this console's player; the other one if down */
        g_coop_link && g_coop_role == NT_COOP_ROLE_GUEST ? 1u : 0u);
    const NtAreaAtlas *atlas = current_atlas();
    float player_x = player ? player->x : 0.0f;
    float player_y = player ? player->y : 0.0f;
    float camera_x = player_x * NT_WORLD_SCALE - 200.0f;
    float camera_y = player_y * NT_WORLD_SCALE - 120.0f;
    if (g_game.win_state == NT_WIN_EPILOGUE) { /* Cinematic/Create_0: fixed on the desk */
        camera_x = g_game.win_x * NT_WORLD_SCALE - 200.0f;
        {
            /* BackCont/Step_0 eases 0.1 a tick towards Cinematic.y: -75 at tick 100, +176 at 335. */
            const unsigned t = g_game.win_ticks;
            float look = g_game.win_y + 15.0f;
            if (t >= 100u) look -= 75.0f * (1.0f - powf(0.9f, (float)((t < 335u ? t : 335u) - 100u)));
            if (t >= 335u)
                look += (g_game.win_y + 15.0f - 75.0f + 176.0f - look) *
                    (1.0f - powf(0.9f, (float)(t - 335u)));
            camera_y = look * NT_WORLD_SCALE - 120.0f;
        }
    }
    float screen_tile = TILE_SIZE * NT_WORLD_SCALE;
    const int map_width = g_game.map_width;
    const int map_height = g_game.map_height;
    uint8_t bg_r = 0u, bg_g = 0u, bg_b = 0u;
    if (g_title_credits || !g_language_confirmed || title_menu_active()) {
        g_sprites_drawn_frame = 0u;
        if (rank_screen_active() && title_menu_active()) render_rank_top();
        else if (g_stats_open && title_menu_active()) {
            if (g_achievements_open) render_achievements_top();
            else render_stats_top();
        }
        else draw_title_top();
        return;
    }
    g_sprites_drawn_frame = 0u;
    if (g_epilogue_loading || g_game.win_state == NT_WIN_DONE) {
        /* Between the HQ reload, the cinematic and the menu there is nothing to show. */
        C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(g_top);
        return;
    }
    if (g_game.win_state >= NT_WIN_CREDITS && g_game.win_state <= NT_WIN_EPILOGUE_LOAD) {
        render_credits_top();
        return;
    }
    nt_world_area_bg_color((int16_t)current_area_id(), &bg_r, &bg_g, &bg_b);
    /* The wall sprites carry this same colour, but tex3ds keeps 5 bits per channel (rgba5551, truncated):
       clear with the colour the textures really show, or walls and outside come out as two tones. */
    bg_r = (uint8_t)((bg_r & 0xF8u) | (bg_r >> 5));
    bg_g = (uint8_t)((bg_g & 0xF8u) | (bg_g >> 5));
    bg_b = (uint8_t)((bg_b & 0xF8u) | (bg_b >> 5));
    C2D_TargetClear(g_top, C2D_Color32(bg_r, bg_g, bg_b, 255));
    C2D_SceneBegin(g_top);
    if (!g_game.tiles || !map_width || !map_height) return;
    /* Nuclear Throne II: the walls are invisible and the floor floats over the spiral. */
    const bool floating = g_game.throne2_state == 3u;
    if (floating) {
        static NtSpiral s_throne_spiral;
        static bool s_throne_ready;
        if (!s_throne_ready) { nt_spiral_init(&s_throne_spiral, 0); s_throne_ready = true; }
        nt_spiral_step(&s_throne_spiral);
        C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(g_top);
        draw_spiral(&s_throne_spiral, 0, 200.0f, 120.0f, false);
    }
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
    /* Screenshake moves only the top-screen camera; touch aim is unaffected. */
    {
        const float shake = (float)g_settings.percent[NT_SETTING_SHAKE] / 100.0f;
        camera_x += g_game.camera_offset_x * shake * NT_WORLD_SCALE;
        camera_y += g_game.camera_offset_y * shake * NT_WORLD_SCALE;
    }
    /* Snap camera to integer screen pixels to prevent vertical/horizontal sub-pixel seams. */
    camera_x = floorf(camera_x + 0.5f);
    camera_y = floorf(camera_y + 0.5f);
    begin_darkness(player, camera_x, camera_y);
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

        if (floating) { /* NothingSpiral/Draw_0: sprBackFloor2 under the edges, sprBackFloor under all */
            int pass, fx, fy;
            for (pass = 0; pass < 2; ++pass)
                for (fy = 0; fy < map_height; ++fy)
                    for (fx = 0; fx < map_width; ++fx) {
                        const size_t at = (size_t)fy * (size_t)map_width + (size_t)fx;
                        const float px = (float)fx * screen_tile - camera_x;
                        const float py = (float)fy * screen_tile - camera_y;
                        if (g_game.tiles[at] != NT_TILE_FLOOR || px < -64.0f || py < -64.0f ||
                            px > 464.0f || py > 304.0f) continue;
                        if (pass) {
                            BFX(6, CAMP2_FLOOR, 0u, px, py, 1.0f, 1.0f, false);
                        } else if ((fy + 1 >= map_height || g_game.tiles[at + (size_t)map_width] != NT_TILE_FLOOR) ||
                            (fx == 0 || g_game.tiles[at - 1u] != NT_TILE_FLOOR) ||
                            (fx + 1 >= map_width || g_game.tiles[at + 1u] != NT_TILE_FLOOR)) {
                            BFX(6, CAMP2_FLOOR2, 0u, px, py, 1.0f, 1.0f, false);
                        }
                    }
        }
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
        /* scrDrawBloom.gml:114-115: the sewer grates glow (additive, alpha 0.1). */
        if ((current_area_id() == 2 || current_area_id() == 102) && extra_sheet()) {
            const unsigned base = current_area_id() == 2 ?
                NT_EXTRA_FLOOR2B_BLOOM_FRAME : NT_EXTRA_FLOOR102B_BLOOM_FRAME;
            const unsigned cnt = current_area_id() == 2 ?
                NT_EXTRA_FLOOR2B_BLOOM_COUNT : NT_EXTRA_FLOOR102B_BLOOM_COUNT;
            C2D_ImageTint glow;
            C2D_AlphaImageTint(&glow, 0.1f);
            C2D_Flush();
            C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE,
                GPU_SRC_ALPHA, GPU_ONE);
            for (y = fy0; y <= fy1; ++y) for (x = fx0; x <= fx1; ++x) {
                const size_t idx = (size_t)y * (size_t)map_width + (size_t)x;
                C2D_Sprite bloom;
                if (g_game.tiles[idx] != NT_TILE_FLOOR || !cnt ||
                    !(g_world_tiles.floor_meta[idx] & NT_FLOOR_META_STYLEB_BIT)) continue;
                C2D_SpriteFromSheet(&bloom, extra_sheet(), base +
                    (unsigned)(g_world_tiles.floor_meta[idx] & NT_FLOOR_META_FRAME_MASK) % cnt);
                C2D_SpriteSetPos(&bloom, floorf((float)x * screen_tile - 4.0f * NT_WORLD_SCALE - camera_x),
                    floorf((float)y * screen_tile - 4.0f * NT_WORLD_SCALE - camera_y));
                C2D_SpriteSetScale(&bloom, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSpriteTinted(&bloom, &glow);
            }
            C2D_Flush();
            C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
        }
        /* HQ 3: FloorMiddle emblem and the empty desk under the Captain (LastIntro/Draw_0.gml). */
        if (current_area_id() == 106 && g_subarea >= 3 && extra_sheet()) {
            /* FloorMiddle, LastIntro and BigTV share one x, the arena's centre line. */
            const float cx = (float)(map_width / 2u) * 32.0f * NT_WORLD_SCALE - camera_x;
            const float cy = ((float)(map_height / 2u) * 32.0f - 128.0f) * NT_WORLD_SCALE - camera_y;
            C2D_Sprite mark;
            C2D_SpriteFromSheet(&mark, extra_sheet(), NT_EXTRA_FLOOR_MIDDLE_FRAME);
            C2D_SpriteSetCenter(&mark, 0.5f, 0.5f);
            C2D_SpriteSetPos(&mark, cx, cy);
            C2D_SpriteSetScale(&mark, NT_WORLD_SCALE, NT_WORLD_SCALE);
            C2D_DrawSprite(&mark);
            /* desk origin (64,52), 132px above the emblem (9740 vs 9872 - 4).
               sprDeskEmpty belongs to LastIntro (Draw_0): it goes with it when
               the desk breaks, leaving only sprDeskDead. */
            const NtWorldProp *desk = find_world_prop("LastIntro", NULL);
            if (desk && !desk->dead) {
                C2D_SpriteFromSheet(&mark, extra_sheet(), NT_EXTRA_DESK_EMPTY_FRAME);
                C2D_SpriteSetPos(&mark, cx - 64.0f * NT_WORLD_SCALE, cy - 184.0f * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&mark, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&mark);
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
                    if (sidx / 8u < sizeof(g_foreign_floor) &&
                        (g_foreign_floor[sidx / 8u] & (1u << (sidx % 8u))) &&
                        secret_area_index(g_foreign_area) >= 0 && ensure_secret_sheet()) {
                        draw_secret_frame(SECRET_EXPLO +
                            (unsigned)secret_area_index(g_foreign_area) * 4u +
                            (g_world_tiles.sub_meta[sidx] & NT_SUB_META_FRAME_MASK) % 4u,
                            floorf((float)(sx * 16 - 1) - camera_x) + 9.0f,
                            floorf((float)(sy * 16 - 1) - camera_y) + 9.0f, 1.0f);
                        continue;
                    }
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
                if (floating || g_world_tiles.sub_kind[sidx] != NT_SUB_WALL) continue;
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
        if (g_game.tiles) { /* area ambience on the ground (BackCont/Alarm_0.gml) */
            update_weather(&g_weather, current_area_id(), &g_weather_ms, camera_x, camera_y,
                game_floor, !g_paused && !g_loading_frames && !g_game.mutation_screen_active);
            draw_weather(false, camera_x, camera_y, 0.0f);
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
                if (strcmp(p->def->name, "IceFlower") == 0) continue; /* drawn over the corpses */
                if (strcmp(p->def->name, "Trap") == 0) continue; /* Drawn in Layer 4c2 on top of WallTop */
                if (strcmp(p->def->name, "BigTV") == 0) continue; /* Layer 4c2 too */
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
                if (g_game.throne_active && strcmp(p->def->name, "BigGeneratorInactive") == 0) {
                    /* Nothing/Create_0 swaps each one for a BigGenerator: its own idle and hurt sprites. */
                    const NtPropAtlasSprite *live = nt_area_prop_sprite_find(current_area_id(), "BigGenerator");
                    if (live) pspr = live;
                }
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
                /* LastIntro/Step_0 + Alarm_2: after 30 ticks on screen the Captain turns
                   (sprDeskIdleTrans) and then waits (sprDeskIdleWait). */
                if (!p->dead && g_desk_seen > 30u && strcmp(p->def->name, "LastIntro") == 0 && extra_sheet()) {
                    const unsigned step = (unsigned)(g_desk_seen - 30u) * 2u / 5u;
                    draw_extra_at(step < NT_EXTRA_DESK_TRANS_COUNT ?
                        NT_EXTRA_DESK_TRANS_FRAME + step :
                        NT_EXTRA_DESK_WAIT_FRAME + step % NT_EXTRA_DESK_WAIT_COUNT,
                        px, py, 18.0f, 52.0f);
                    continue;
                }
                if (count && base + frame < C2D_SpriteSheetCount(wsheet)) {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, wsheet, base + frame);
                    if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
                        C2D_SpriteSetPos(&sp, px, py);
                        C2D_SpriteSetScale(&sp, (float)p->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
                        sprite_origin_pivot(&sp, (float)ox, (float)oy,
                            (float)p->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
                /* LastIntro/Destroy_0.gml: LastChair, LastFire (3 blue flames) and 4 debris. */
                if (p->dead && strcmp(p->def->name, "LastIntro") == 0 && extra_sheet()) {
                    static const int8_t debris[4][2] = {{-14, 6}, {13, -7}, {-5, 13}, {15, 11}};
                    static const int8_t flames[3][2] = {{-20, -9}, {7, 16}, {22, -4}};
                    unsigned n;
                    draw_extra_at(NT_EXTRA_LAST_CHAIR_FRAME, px, py - 32.0f, 12.0f, 6.0f);
                    for (n = 0u; n < 4u; ++n)
                        draw_extra_at(NT_EXTRA_DESK_DEBRIS_FRAME + n % NT_EXTRA_DESK_DEBRIS_COUNT,
                            px + (float)debris[n][0], py + (float)debris[n][1], 12.0f, 12.0f);
                    for (n = 0u; n < 3u; ++n)
                        draw_extra_at(NT_EXTRA_BLUE_FLAME_FRAME +
                            (unsigned)(g_game.run_ticks * 2u / 5u + n * 3u) % NT_EXTRA_BLUE_FLAME_COUNT,
                            px + (float)flames[n][0], py + (float)flames[n][1], 4.0f, 6.0f);
                }
            }
            draw_secret_structures(camera_x, camera_y);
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
                if (d->kind == 4u && g_game.secret_portal_area >= 100 &&
                    g_game.secret_portal_area != current_area_id() &&
                    draw_destination_debris(g_game.secret_portal_area, (unsigned)pi, dx, dy))
                    continue;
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
            draw_shadows(&context, !floating);
            nt_game_draw(&g_game, draw_game_entity, &context);
            draw_throne_beams(camera_x, camera_y);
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
        if (!floating && atlas->wall_out_count) {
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
        if (!floating && atlas->wall_trans_count) {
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
        if (!floating && atlas->wall_top_count) {
            for (sy = sy0; sy <= sy1; ++sy) {
                for (sx = sx0; sx <= sx1; ++sx) {
                    size_t sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    unsigned frame;
                    if (g_world_tiles.sub_kind[sidx] != NT_SUB_WALL) continue;
                    frame = atlas->wall_top_frame + nt_world_sub_top_frame_at(sx, sy, atlas->wall_top_count);
                    draw_sheet_frame_at(frame,
                        floorf((float)(sx * 16) - camera_x),
                        floorf((float)(sy * 16 - 8) - camera_y),
                        16.0f * NT_WORLD_SCALE, 16.0f * NT_WORLD_SCALE, 0);
                }
            }
        }
        { /* Hyper Crystal, Throne II and a flying Lil Hunter draw above the wall tops. */
            DrawContext overlay_context = { camera_x, camera_y };
            nt_game_draw_overlay(&g_game, draw_game_entity, &overlay_context);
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
        { /* BigTV: above the walls; the epilogue screen replaces the dark one. */
            C2D_SpriteSheet wsheet = active_world_sheet();
            size_t ti;
            for (ti = 0; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                const NtWorldProp *tp = &g_world_props.prop_storage[ti];
                const NtPropAtlasSprite *pspr;
                unsigned frame;
                if (!g_world_props.prop_used[ti] || !tp->def || strcmp(tp->def->name, "BigTV") != 0)
                    continue;
                pspr = nt_area_prop_sprite_find(current_area_id(), "BigTV");
                if (!pspr || !wsheet || g_deferred_tv_frame >= 0) continue;
                frame = tp->dead ? pspr->dead_frame : pspr->idle_frame;
                if (frame < C2D_SpriteSheetCount(wsheet)) {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, wsheet, frame);
                    if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
                        C2D_SpriteSetPos(&sp, floorf(tp->x * NT_WORLD_SCALE - camera_x),
                            floorf(tp->y * NT_WORLD_SCALE - camera_y));
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        sprite_origin_pivot(&sp,
                            (float)(tp->dead ? pspr->dead_origin_x : pspr->idle_origin_x),
                            (float)(tp->dead ? pspr->dead_origin_y : pspr->idle_origin_y),
                            NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
            draw_deferred_tv();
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
        if (!floating && atlas->top_decal_count) {
            uint16_t ti;
            for (ti = 0; ti < g_world_props.top_decal_count; ++ti) {
                const NtWorldDecal *d = &g_world_props.top_decals[ti];
                float dx = floorf(d->x * NT_WORLD_SCALE - (float)atlas->top_decal_origin_x - camera_x);
                float dy = floorf(d->y * NT_WORLD_SCALE - (float)atlas->top_decal_origin_y - camera_y);
                if (dx < -32.0f || dy < -32.0f || dx > 416.0f || dy > 256.0f) continue;
                draw_sheet_frame_native(atlas->top_decal_frame + (d->frame % atlas->top_decal_count), dx, dy);
            }
        }
        /* objects/LightBeam/Draw_0.gml: sprLightBeam at 45 degrees, xscale 2, additive, alpha
           1 - distance to the view centre / 200. */
        if (g_world_props.light_beam_count && extra_sheet()) {
            uint16_t li;
            C2D_Flush();
            C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE,
                GPU_SRC_ALPHA, GPU_ONE);
            for (li = 0; li < g_world_props.light_beam_count; ++li) {
                const NtWorldDecal *d = &g_world_props.light_beams[li];
                const float bx = d->x * NT_WORLD_SCALE - camera_x;
                const float by = d->y * NT_WORLD_SCALE - camera_y;
                const float alpha = 1.0f - hypotf(bx - 200.0f, by - 120.0f) / 200.0f;
                C2D_Sprite beam;
                C2D_ImageTint tint;
                if (alpha <= 0.0f) continue;
                C2D_SpriteFromSheet(&beam, extra_sheet(), NT_EXTRA_LIGHTBEAM_FRAME);
                if (!beam.image.subtex) continue;
                C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                C2D_SpriteSetPos(&beam, bx, by);
                C2D_SpriteSetScale(&beam, 2.0f * NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&beam, -0.78539816f);
                C2D_AlphaImageTint(&tint, alpha);
                C2D_DrawSpriteTinted(&beam, &tint);
            }
            C2D_Flush();
            C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
        }
        /* Layer 4e: Corridor Bones / Decals (SubTopCont/Draw_0.gml:34-40) */
        if (!floating && atlas->corridor_decal_count) {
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
            g_deferred_raven_count = 0u;
            draw_shadows(&context, false);
            nt_game_draw(&g_game, draw_game_entity, &context);
            draw_throne_beams(camera_x, camera_y);
            if (g_portal_sheet) draw_portal_sparks(&context);
            if (g_debug_weapons_mode && g_game.debug_show_explo_overlay && g_game.debug_last_explo_ticks > 0u) {
                const float ex = g_game.debug_last_explo_x * NT_WORLD_SCALE - camera_x;
                const float ey = g_game.debug_last_explo_y * NT_WORLD_SCALE - camera_y;
                C2D_DrawCircleSolid(ex, ey, 0.45f, g_game.debug_last_explo_dmg_rad * NT_WORLD_SCALE,
                    C2D_Color32(255, 60, 60, 65));
                C2D_DrawCircleSolid(ex, ey, 0.46f, g_game.debug_last_explo_wall_rad * NT_WORLD_SCALE * 0.85f,
                    C2D_Color32(255, 225, 60, 50));
            }
        }
        if (!floating && g_wall_top_ready) {
            for (y = 0; y < map_height; ++y) for (x = 0; x < map_width; ++x) {
                float sx, sy;
                if (g_game.tiles[(size_t)y * (size_t)map_width + (size_t)x] != NT_TILE_WALL) continue;
                sx = floorf((float)x * screen_tile - camera_x);
                sy = floorf((float)y * screen_tile - camera_y);
                if (sx < -screen_tile || sy < -screen_tile || sx > 400 || sy > 240) continue;
                draw_tile_sprite(&g_wall_top_sprite, true, sx, floorf(sy - 8.0f * NT_WORLD_SCALE), 0);
            }
        }
        { /* Hyper Crystal, Throne II and a flying Lil Hunter draw above the wall tops. */
            DrawContext overlay_context = { camera_x, camera_y };
            nt_game_draw_overlay(&g_game, draw_game_entity, &overlay_context);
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
    draw_weather(true, camera_x, camera_y, 0.0f); /* snow and rain fall over everything */
    draw_fog(camera_x, camera_y);
    draw_darkness(); /* TopCont/Draw_0.gml:79-83 */
    draw_glows();
    if (g_spiral_outro) { /* the loading spiral opens from the centre over the new level */
        step_loading_spiral();
        draw_loading_spiral();
        g_spiral_outro = nt_spiral_alive(&g_spiral);
    }
    /* Top-screen GML crosshair (objects/TopCont/Draw_0.gml:48-67):
       ONLY active when C-Stick (New 3DS) or Circle Pad Pro (Old 3DS) is moved;
       smoothly lerps world position (0.8 active / 0.1 idle) and fades alpha (0.4 lerp) using sprCrosshair. */
    const NtEntity *local_pl = nt_game_player_n(&g_game, local_is_guest() ? 1u : 0u);
    if (!local_pl) local_pl = player;
    bool own_shown = false; /* the crosshair this console shows, to be sent to the other one */
    float own_x = 0.0f, own_y = 0.0f;
    if (g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode &&
        local_pl && local_pl->hp > 0 && !g_game.portal_player_hidden) {
        const float rad = local_aim_degrees() * 0.0174532925f;
        const float target_wx = local_pl->x + cosf(rad) * (16.0f + g_cstick_aim_dist);
        const float target_wy = local_pl->y - sinf(rad) * (16.0f + g_cstick_aim_dist);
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
            const size_t frame = UI_CROSSHAIR +
                g_settings.percent[NT_SETTING_CROSSHAIR] % NT_SETTINGS_CROSSHAIRS;
            if (alpha_f > 0.5f) { own_shown = true; own_x = g_crosshair_world_x; own_y = g_crosshair_world_y; }
            if (g_ui_sheet && frame < C2D_SpriteSheetCount(g_ui_sheet)) {
                C2D_Sprite ch;
                C2D_ImageTint tint;
                C2D_SpriteFromSheet(&ch, g_ui_sheet, frame);
                if (ch.image.subtex) {
                    coop_tint_own_crosshair(&tint, alpha_u8);
                    C2D_SpriteSetCenter(&ch, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&ch, sx, sy);
                    C2D_SpriteSetScale(&ch, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSpriteTinted(&ch, &tint);
                }
            }
        }
    } else {
        g_crosshair_alpha = 0.0f;
        g_crosshair_initialized = false;
    }
    { /* TopCont/Draw_0.gml:86: the revive clock over a fallen player, kept on screen */
        unsigned seat;
        for (seat = 0u; seat < 2u; ++seat) {
            const NtEntity *down = nt_game_player_is_ghost(&g_game, seat) ? nt_game_player_n(&g_game, seat) : NULL;
            float bx, by;
            if (!down || !g_start_mode_confirmed || g_char_select_mode || g_gallery_mode) continue;
            bx = down->x * NT_WORLD_SCALE - camera_x;
            by = (down->y - 16.0f) * NT_WORLD_SCALE - camera_y;
            bx = fminf(fmaxf(bx, 30.0f), 370.0f);
            by = fminf(fmaxf(by, 6.0f), 234.0f);
            draw_faint_bar(floorf(bx - 16.0f * NT_WORLD_SCALE), floorf(by - 5.0f * NT_WORLD_SCALE),
                32.0f * NT_WORLD_SCALE, 10.0f * NT_WORLD_SCALE, seat);
        }
    }
    /* Added (not in the GML): the player's chosen crosshair on the auto-aim target, if enabled in Settings. */
    if (g_settings.percent[NT_SETTING_AIM_RETICLE] && !g_stylus_aiming && g_start_mode_confirmed && !g_gallery_mode &&
        !g_char_select_mode && g_game.players[0].active &&
        (g_coop_link ? g_local_aim_has : (g_game.players[0].autoaim_percent > 0u && g_game.players[0].autoaim_has_target)) &&
        local_pl && local_pl->hp > 0 && !g_game.portal_player_hidden) {
        const size_t frame = UI_CROSSHAIR + g_settings.percent[NT_SETTING_CROSSHAIR] % NT_SETTINGS_CROSSHAIRS;
        if (g_ui_sheet && frame < C2D_SpriteSheetCount(g_ui_sheet)) {
            C2D_Sprite ch;
            C2D_SpriteFromSheet(&ch, g_ui_sheet, frame);
            if (ch.image.subtex) {
                C2D_SpriteSetCenter(&ch, 0.5f, 0.5f);
                C2D_SpriteSetPos(&ch,
                    floorf((g_coop_link ? g_local_aim_x : g_game.players[0].autoaim_target_x) * NT_WORLD_SCALE - camera_x),
                    floorf((g_coop_link ? g_local_aim_y : g_game.players[0].autoaim_target_y) * NT_WORLD_SCALE - camera_y));
                C2D_SpriteSetScale(&ch, NT_WORLD_SCALE, NT_WORLD_SCALE);
                {
                    C2D_ImageTint tint;
                    coop_tint_own_crosshair(&tint, 255u);
                    C2D_DrawSpriteTinted(&ch, &tint);
                }
                if (!own_shown) {
                    own_shown = true;
                    own_x = g_coop_link ? g_local_aim_x : g_game.players[0].autoaim_target_x;
                    own_y = g_coop_link ? g_local_aim_y : g_game.players[0].autoaim_target_y;
                }
            }
        }
    }
    if (g_coop_link && g_game.active_player_count > 1u) {
        coop_send_crosshair(own_shown, own_x, own_y);
        draw_partner_crosshair(camera_x, camera_y);
    }
    /* Hito 9 Etapa B: optional Auto-Aim target indicator in Debug Run when Auto-Aim > 0% */
    if (g_debug_run_mode && !g_settings.percent[NT_SETTING_AIM_RETICLE] && g_game.players[0].active &&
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
            const char *bname = (g_language != NT_LANGUAGE_ES) ? bd->name_en : bd->name_es;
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
    draw_pickup_prompt(camera_x, camera_y);
    draw_popups(camera_x, camera_y);
    if (g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode && !g_paused &&
        !g_title_settings) {
        if (!g_intro.active && !g_loading_frames && !g_game.game_over) draw_clock();
        if (g_unlock_banner_ms && osGetTime() - g_unlock_banner_ms < 4000u) {
            const bool en = g_language != NT_LANGUAGE_ES;
            (void)draw_centered_text(200.0f, 40.0f, en ? "HARDMODE UNLOCKED" : "MODO DIFÍCIL DESBLOQUEADO",
                390.0f, C2D_Color32(255, 255, 255, 255));
            (void)draw_centered_text(200.0f, 56.0f, en ? "FOR REACHING LOOP 2" : "POR LLEGAR AL LOOP 2",
                390.0f, C2D_Color32(170, 170, 170, 255));
        }
        draw_boss_intro();
    }
    if (death_screen()) {
        render_death_top();
    } else if (g_coop_link && g_coop.peer_paused && !g_paused && g_start_mode_confirmed) {
        render_pause_top(); /* the other player paused: their pause screen, without our menu */
    } else if (g_paused && g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode && !g_pause_controls) {
        render_pause_top();
    } else if (g_paused && g_start_mode_confirmed && !g_gallery_mode && !g_char_select_mode) {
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
        if (nt_game_format_autoaim_label(&g_game, g_language != NT_LANGUAGE_ES, aa_line, sizeof(aa_line)) > 0u) {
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
            (void)nt_game_format_rad_debug_hud(&g_game, g_language != NT_LANGUAGE_ES,
                rad_l1, sizeof(rad_l1), rad_l2, sizeof(rad_l2));
            draw_nt_font_text(40.0f, 198.0f, 0.95f, rad_l1, C2D_Color32(140, 255, 160, 255));
            draw_nt_font_text(40.0f, 212.0f, 0.95f, rad_l2, C2D_Color32(180, 255, 210, 255));
            if (g_game.ability_test_active) {
                char ability_line[48];
                if (nt_game_format_ability_debug(&g_game, g_language != NT_LANGUAGE_ES,
                        ability_line, sizeof(ability_line)) > 0u)
                    draw_nt_font_text(40.0f, 184.0f, 0.95f, ability_line,
                        C2D_Color32(255, 230, 140, 255));
            }
        }
        if (!g_debug_run_mode)
            draw_pause_line(40.0f, 212.0f, g_language != NT_LANGUAGE_ES ?
                "DOWN: OPTIONS" : "ABAJO: OPCIONES", C2D_Color32(255, 240, 130, 255));
    }
    if (g_game.win_state == NT_WIN_SIT && g_game.win_ticks < 265u) /* SitDown/Draw_64 */
        C2D_DrawRectSolid(0.0f, 0.0f, 0.9f, 400.0f, 240.0f,
            C2D_Color32(0, 0, 0, (u8)(255u - g_game.win_ticks * 255u / 265u)));
}
