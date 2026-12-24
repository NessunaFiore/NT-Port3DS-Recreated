/* Debug rooms, gallery and custom sprite drawing.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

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

/* GameCont.area is already the destination while a secret portal breaks the level. */
static void mark_secret_floor(float x, float y, float radius)
{
    const int dest = g_game.secret_portal_area;
    const int reach = (int)(radius / 16.0f) + 2;
    int sx, sy;
    if (dest < 100 || dest == current_area_id()) return;
    g_foreign_area = dest;
    for (sy = (int)(y / 16.0f) - reach; sy <= (int)(y / 16.0f) + reach; ++sy) {
        for (sx = (int)(x / 16.0f) - reach; sx <= (int)(x / 16.0f) + reach; ++sx) {
            size_t i;
            if (sx < 0 || sy < 0 || sx >= (int)g_world_tiles.sub_width ||
                sy >= (int)g_world_tiles.sub_height) continue;
            i = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
            if (i / 8u < sizeof(g_foreign_floor) && g_world_tiles.sub_kind[i] == NT_SUB_WALL)
                g_foreign_floor[i / 8u] |= (uint8_t)(1u << (i % 8u));
        }
    }
}

/* Block of the destination inside the SECRET_EXPLO frames, or -1. */
static int secret_area_index(int area)
{
    static const int areas[6] = { 100, 101, 102, 103, 105, 106 };
    int i;
    for (i = 0; i < 6; ++i) if (areas[i] == area) return i;
    return -1;
}

static void on_world_wall_destroy(void *user, float x, float y, float radius, bool leave_scorch)
{
    (void)user;
    if (!g_world_tiles_ready || (g_debug_map_mode && !g_debug_weapons_mode && !g_debug_bosses_mode && !g_debug_events_mode)) return;
    mark_secret_floor(x, y, radius);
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
        if (g_tutorial.active) tutorial_room();
        for (retry = 0; retry < 8u && !g_generation_ok; ++retry) {
            config.seed = nt_level_seed(g_seed + retry, (int16_t)current_area_id(),
                (uint8_t)g_subarea, g_loops);
            g_level_seed = config.seed;
            config.vault_statues = nt_game_vault_statue_count(&g_game);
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
    memset(g_foreign_floor, 0, sizeof(g_foreign_floor));
    g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
        g_tiles, MAP_W, MAP_H,
        (int16_t)current_area_id(), (uint8_t)g_subarea, g_level_seed,
        g_floor_meta, sizeof(g_floor_meta),
        g_sub_kind, sizeof(g_sub_kind),
        g_sub_meta, sizeof(g_sub_meta));
    nt_world_tiles_apply_styleb(&g_world_tiles, g_candidate_flags);
    {
        const NtAreaParams *ap = current_area_params();
        const uint8_t max_sub = (uint8_t)(ap ? ap->max_subarea : 1u);
        const float start_px = (float)g_level.start_x * 32.0f + 16.0f;
        const float start_py = (float)g_level.start_y * 32.0f + 16.0f;
        if (g_tutorial.active) nt_world_props_init(&g_world_props);
        else {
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
            const time_t now = time(NULL);
            const struct tm *date = localtime(&now);
            /* UberCont/Other_4.gml:40 */
            g_game.halloween = !g_coop_link && date && date->tm_mon == 9 && date->tm_mday >= 30; /* co-op: each clock differs */
        }
        g_game.tutorial_hold = g_tutorial.active && !g_tutorial.portal ? 1u : 0u;
        if (g_tutorial.active) tutorial_targets();
        else {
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
            {
                const NtWorldProp *couch = find_world_prop("VenuzCouch", NULL);
                if (couch) nt_game_seat_cuz(&g_game, couch->x, couch->y);
            }
            place_secret_structures();
            (void)nt_game_unstick_entities(&g_game);
    nt_game_halloween_howl(&g_game, g_subarea);
    nt_game_level_arrival(&g_game, (unsigned)g_subarea);
        }
    }
}

static void unload_bfx_sheets(void);

static void unload_boss_sheets(void)
{
    unload_bfx_sheets();
    if (g_boss_g2_sheet) { C2D_SpriteSheetFree(g_boss_g2_sheet); g_boss_g2_sheet = NULL; }
    if (g_boss_g1_sheet) { C2D_SpriteSheetFree(g_boss_g1_sheet); g_boss_g1_sheet = NULL; }
    if (g_boss_throne_sheet) { C2D_SpriteSheetFree(g_boss_throne_sheet); g_boss_throne_sheet = NULL; }
    if (g_boss_sheet) { C2D_SpriteSheetFree(g_boss_sheet); g_boss_sheet = NULL; }
}

static C2D_SpriteSheet ensure_boss_sheet(uint8_t sheet_idx)
{
    /* Lazy-load boss atlases on demand so Old 3DS linear RAM is not starved by 6 MiB of idle sheets. */
    C2D_SpriteSheet *slot = (sheet_idx == 3u) ? &g_boss_g2_sheet : (sheet_idx == 2u) ? &g_boss_g1_sheet :
        ((sheet_idx == 1u) ? &g_boss_throne_sheet : &g_boss_sheet);
    const char *path = (sheet_idx == 3u) ? "romfs:/gfx/nt3ds_bosses_g2.t3x" :
        (sheet_idx == 2u) ? nt_boss_fx_atlas.g1_romfs_path :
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
    for (fi = 0u; fi < NT_SHEET_SLOTS; ++fi) {
        if (g_fallback_sheets[fi]) C2D_SpriteSheetFree(g_fallback_sheets[fi]);
        g_fallback_sheets[fi] = NULL;
        g_fallback_area_ids[fi] = -1;
    }
    if (g_world_sheet) C2D_SpriteSheetFree(g_world_sheet);
    g_world_sheet = NULL;
    if (g_sheet) C2D_SpriteSheetFree(g_sheet);
    g_sheet = NULL;
    g_sheet_area = -1;
    if (g_secret_sheet) C2D_SpriteSheetFree(g_secret_sheet);
    g_secret_sheet = NULL;
    if (g_extra_sheet) C2D_SpriteSheetFree(g_extra_sheet);
    g_extra_sheet = NULL;
    g_floor_ready = false;
    g_wall_ready = false;
    g_wall_top_ready = g_player_ready = false;
    g_bullet1_ready = g_bullet2_ready = false;
}

static C2D_SpriteSheet get_fallback_enemy_sheet(int area_id)
{
    const NtAreaAtlas *atlas;
    int slot;
    if (area_id == current_area_id()) return g_sheet;
    atlas = nt_area_atlas_find(area_id);
    if (!atlas || !atlas->romfs_path) return NULL;
    /* A further sheet (2 MiB) only while linear memory allows it. */
    slot = nt_sheet_slot(g_fallback_area_ids, g_fallback_used, area_id, g_render_frame,
        g_fallback_area_ids[0] < 0 || g_fallback_area_ids[1] < 0 ||
        linearSpaceFree() > 5u * 1024u * 1024u);
    if (slot < 0) return NULL;
    g_fallback_used[slot] = g_render_frame;
    if (g_fallback_area_ids[slot] == area_id && g_fallback_sheets[slot])
        return g_fallback_sheets[slot];
    if (g_fallback_sheets[slot]) C2D_SpriteSheetFree(g_fallback_sheets[slot]);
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
    if (g_sheet_override) return g_sheet_override;
    return g_world_sheet ? g_world_sheet : g_sheet;
}

static void load_area_atlas(void)
{
    const NtAreaAtlas *atlas = current_atlas();
    C2D_SpriteSheet wsheet;
    if (!atlas) return;
    g_sheet = C2D_SpriteSheetLoad(atlas->romfs_path);
    if (!g_sheet) return;
    g_sheet_area = current_area_id();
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
    if (g_run.active) {
        unlock_level_start(g_loops > g_run.loops);
        if (g_profile_dirty) save_profile(); /* a room change is a safe moment to write */
    }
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
    FILE *fp = fopen(NT3DS_LOG, "a");
    if (fp) {
        const unsigned long us = (unsigned long)((svcGetSystemTick() - start) / CPU_TICKS_PER_USEC);
        fprintf(fp, "transition %d->%d sub=%d phase=%s us=%lu linear=%lu\n",
            g_transition_from, g_transition_to, g_subarea, phase, us,
            (unsigned long)linearSpaceFree());
        fflush(fp);
        fclose(fp);
    }
}

static void diagnostic_checkpoint(const char *name)
{
    FILE *fp = fopen(NT3DS_LOG, "a");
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
        /* Same frame on purpose: the bottom HUD never sees an empty sheet. */
        if (g_transition_load_atlas) {
            t = svcGetSystemTick(); unload_area_atlas();
            transition_phase_log("unload-atlas", t);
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

/* A weapon's own sprite with its GML origin at (x, y); false when it is not in the sheet. */
static bool draw_weapon_at(uint16_t id, float x, float y, float degrees, float yscale, uint8_t shade)
{
    const NtWeaponAtlasEntry *entry = nt_weapon_atlas_find_id(id);
    C2D_Sprite sp;
    C2D_ImageTint tint;
    if (!g_weapon_sheet || !entry || !entry->count ||
        entry->frame >= C2D_SpriteSheetCount(g_weapon_sheet)) return false;
    C2D_SpriteFromSheet(&sp, g_weapon_sheet, entry->frame);
    if (!sp.image.subtex || !sp.image.subtex->width || !sp.image.subtex->height) return false;
    C2D_SpriteSetCenter(&sp, (float)entry->origin_x / sp.image.subtex->width,
        (float)entry->origin_y / sp.image.subtex->height);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, yscale * NT_WORLD_SCALE);
    C2D_SpriteSetRotation(&sp, -degrees * 0.01745329252f);
    C2D_PlainImageTint(&tint, C2D_Color32(shade, shade, shade, 255), 0.0f);
    C2D_DrawSpriteTinted(&sp, &tint);
    return true;
}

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
    if (draw_weapon_at(bwep->id, sx - facing * 2.0f * NT_WORLD_SCALE, sy, 90.0f + 15.0f * facing,
            facing < 0.0f ? -1.0f : 1.0f, 192u)) return;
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

static bool g_font_outline; /* set only around text that sits on a busy background */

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
                /* The atlas glyph has a clear 1 px margin: start one pixel up and left. */
                const float gx0 = cx + ((float)g->offset - 1.0f) * scale, gy0 = cy - scale;
                if (g_font_outline) { /* full 1 px black rim, for text over a busy background */
                    static const signed char rim[7][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}};
                    unsigned k;
                    for (k = 0u; k < 7u; ++k) {
                        C2D_SpriteSetPos(&sp, gx0 + (float)rim[k][0], gy0 + (float)rim[k][1]);
                        C2D_DrawSpriteTinted(&sp, &sh_t);
                    }
                }
                C2D_SpriteSetPos(&sp, gx0 + scale, gy0 + scale);
                C2D_DrawSpriteTinted(&sp, &sh_t);
                C2D_PlainImageTint(&fg_t, col, 1.0f);
                C2D_SpriteSetPos(&sp, gx0, gy0);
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

static C2D_SpriteSheet ensure_secret_sheet(void)
{
    if (!g_secret_sheet) {
        g_secret_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_secret.t3x");
        if (g_secret_sheet) {
            C2D_Image img = C2D_SpriteSheetGetImage(g_secret_sheet, 0);
            if (img.tex) C3D_TexSetFilter(img.tex, GPU_NEAREST, GPU_NEAREST);
        }
    }
    return g_secret_sheet && C2D_SpriteSheetCount(g_secret_sheet) >= SECRET_FRAMES ? g_secret_sheet : NULL;
}

/* Draws a structure frame centred on (x, y) in screen pixels. */
static void draw_secret_frame(unsigned frame, float x, float y, float scale)
{
    C2D_Sprite sp;
    if (!ensure_secret_sheet()) return;
    C2D_SpriteFromSheet(&sp, g_secret_sheet, frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, scale, scale);
    C2D_DrawSprite(&sp);
}

static C2D_SpriteSheet g_bfx_sheet[12]; /* 0 techno, 1 throne, 2 activation, 3 hunter, 4 mom, 5 dog,
    6 camp2, 7 nothing2, 8/9 appear, 10 win, 11 activate (second half) */
static float g_bfx_rotation; /* GML image_angle, degrees */

static C2D_SpriteSheet bfx_sheet(unsigned which)
{
    static const char *const paths[12] = {"romfs:/gfx/nt3ds_bfx_techno.t3x",
        "romfs:/gfx/nt3ds_bfx_throne.t3x", "romfs:/gfx/nt3ds_bfx_activate.t3x",
        "romfs:/gfx/nt3ds_bfx_hunter.t3x",
        "romfs:/gfx/nt3ds_bfx_mom.t3x",
        "romfs:/gfx/nt3ds_bfx_dog.t3x",
        "romfs:/gfx/nt3ds_bfx_camp2.t3x", "romfs:/gfx/nt3ds_bfx_nothing2.t3x",
        "romfs:/gfx/nt3ds_bfx_appear.t3x", "romfs:/gfx/nt3ds_bfx_appear2.t3x",
        "romfs:/gfx/nt3ds_bfx_win.t3x", "romfs:/gfx/nt3ds_bfx_activate2.t3x"};
    if (!g_bfx_sheet[which]) {
        g_bfx_sheet[which] = C2D_SpriteSheetLoad(paths[which]);
        if (!g_bfx_sheet[which]) {
            static unsigned s_logged;
            if (!(s_logged & (1u << which))) {
                FILE *fp = fopen(NT3DS_LOG, "a");
                s_logged |= 1u << which;
                if (fp) {
                    fprintf(fp, "sheet-fail bfx=%u linear=%lu\n", which,
                        (unsigned long)linearSpaceFree());
                    fclose(fp);
                }
            }
        }
    }
    return g_bfx_sheet[which];
}

static void unload_bfx_sheets(void)
{
    unsigned i;
    for (i = 0u; i < sizeof(g_bfx_sheet) / sizeof(g_bfx_sheet[0]); ++i)
        if (g_bfx_sheet[i]) { C2D_SpriteSheetFree(g_bfx_sheet[i]); g_bfx_sheet[i] = NULL; }
}

/* One frame with its GML origin at screen (x, y); xscale/yscale are GML scales. */
/* draw_sprite_ext semantics: the image scales and mirrors about its GML origin, which may
   lie outside a cropped frame (negative). Call after C2D_SpriteSetScale. */
static void sprite_origin_pivot(C2D_Sprite *sp, float ox, float oy, float xs, float ys)
{
    const float w = (float)sp->image.subtex->width, h = (float)sp->image.subtex->height;
    sp->params.center.x = (xs < 0.0f ? w - ox : ox) * fabsf(xs);
    sp->params.center.y = (ys < 0.0f ? h - oy : oy) * fabsf(ys);
}

static int g_deferred_tv_frame = -1;
static float g_deferred_tv_x, g_deferred_tv_y;

static void draw_bfx(unsigned which, unsigned frame, float x, float y, float ox, float oy,
    float xscale, float yscale, bool flash)
{
    C2D_SpriteSheet sheet;
    if (which == 2u && frame >= NT_BFX_ACTIVATE_ACTIVATE_FRAME + 10u) {
        which = 11u;
        frame -= NT_BFX_ACTIVATE_ACTIVATE_FRAME + 10u;
    }
    sheet = bfx_sheet(which);
    C2D_Sprite sp;
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&sp, sheet, frame);
    if (!sp.image.subtex || !sp.image.subtex->width || !sp.image.subtex->height) return;
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE * xscale, NT_WORLD_SCALE * yscale);
    sprite_origin_pivot(&sp, ox, oy, NT_WORLD_SCALE * xscale, NT_WORLD_SCALE * yscale);
    if (g_bfx_rotation != 0.0f) C2D_SpriteRotateDegrees(&sp, g_bfx_rotation);
    if (flash) { /* gpu_set_fog(true, c_white) */
        C2D_ImageTint tint;
        C2D_PlainImageTint(&tint, C2D_Color32(255, 255, 255, 255), 1.0f);
        C2D_DrawSpriteTinted(&sp, &tint);
    } else {
        C2D_DrawSprite(&sp);
    }
    ++g_sprites_drawn_frame;
}

#define BFX(which, tag, index, x, y, xs, ys, flash) \
    draw_bfx((which), NT_BFX_##tag##_FRAME + (index), (x), (y), (float)NT_BFX_##tag##_OX, \
        (float)NT_BFX_##tag##_OY, (xs), (ys), (flash))
#define BFX_LOOP(tag, t) ((unsigned)(t) % NT_BFX_##tag##_COUNT)
#define BFX_ONCE(tag, t) ((unsigned)(t) < NT_BFX_##tag##_COUNT ? (unsigned)(t) : NT_BFX_##tag##_COUNT - 1u)

/* bm_add with image_alpha, for GammaGuts and its blast. */
static void draw_gamma(unsigned frame, float x, float y, float alpha)
{
    C2D_Sprite sp;
    C2D_ImageTint tint;
    C2D_SpriteFromSheet(&sp, g_mutation_sheet, frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_AlphaImageTint(&tint, alpha);
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE,
        GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    C2D_DrawSpriteTinted(&sp, &tint);
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
        GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

static bool g_seat_on_tv; /* BigTV/Draw_0 leans them at 75 and 110 instead */

static void draw_win_seat(unsigned race, bool going, unsigned frame, float sx, float sy)
{
    if (!going) { /* SitDown/Draw_0: the weapons lean behind the seated mutant */
        const NtWeaponData *w[2] = {nt_game_current_weapon(&g_game), nt_game_secondary_weapon(&g_game)};
        unsigned i;
        for (i = 0u; i < 2u; ++i) /* merge_color(white, dkgray, i / 6) */
            if (w[i]) (void)draw_weapon_at(w[i]->id, sx + (g_seat_on_tv ? NT_WORLD_SCALE : 0.0f), sy,
                g_seat_on_tv ? (i ? 110.0f : 75.0f) : 90.0f + 15.0f * (float)i, 1.0f,
                (uint8_t)(g_seat_on_tv ? 255u : 255u - i * 32u));
    }
    switch (g_run_skin && race <= 12u ? race + 100u : race) { /* sprMutant<race>(B)GoSit / Sit */
#define SEATB(n) case 100u + n: \
        if (going) BFX(10, WIN_GOSITB##n, BFX_ONCE(WIN_GOSITB##n, frame), sx, sy, 1.0f, 1.0f, false); \
        else BFX(10, WIN_SITB##n, 0u, sx, sy, 1.0f, 1.0f, false); \
        break
        SEATB(1); SEATB(2); SEATB(3); SEATB(4); SEATB(5); SEATB(6);
        SEATB(7); SEATB(8); SEATB(9); SEATB(10); SEATB(11); SEATB(12);
#undef SEATB
#define SEAT(n) case n: \
        if (going) BFX(10, WIN_GOSIT##n, BFX_ONCE(WIN_GOSIT##n, frame), sx, sy, 1.0f, 1.0f, false); \
        else BFX(10, WIN_SIT##n, 0u, sx, sy, 1.0f, 1.0f, false); \
        break
        SEAT(1); SEAT(2); SEAT(3); SEAT(4); SEAT(5); SEAT(6);
        SEAT(7); SEAT(8); SEAT(9); SEAT(10); SEAT(11); SEAT(12);
        SEAT(14); SEAT(15);
#undef SEAT
        default: break;
    }
}

/* Credits over both screens: one 400x480 canvas, the bottom screen is x 40..360, y 240..480. */
static NtSpiral g_credits_spiral;
static struct { float x, y, dist, angle, turn, spin, rotation, scale, grow; uint8_t frame, active; }
    g_credits_team[8];
static uint8_t g_credits_team_page;

static float credits_rand(float max)
{
    static uint32_t seed = 0x9E3779B9u;
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (float)(seed % 10000u) * max / 10000.0f;
}

/* Credits/Step_0 spawns a team member on pages 2..7 and 11; SpiralDebris/Step_0 flies it. */
static void step_credits(void)
{
    static bool s_ready;
    unsigned i;
    const unsigned page = g_game.win_page;
    if (!s_ready) { nt_spiral_init(&g_credits_spiral, 0); s_ready = true; }
    nt_spiral_step(&g_credits_spiral);
    if (g_game.win_state == NT_WIN_CREDITS && page != g_credits_team_page &&
        ((page >= 2u && page <= 7u) || page == 11u))
        for (i = 0u; i < 8u; ++i) {
            if (g_credits_team[i].active) continue;
            g_credits_team[i].dist = credits_rand(135.0f) + 10.0f;
            g_credits_team[i].angle = credits_rand(360.0f);
            g_credits_team[i].turn = credits_rand(8.0f) - 4.0f;
            g_credits_team[i].spin = credits_rand(16.0f) - 8.0f;
            g_credits_team[i].rotation = credits_rand(360.0f);
            g_credits_team[i].scale = g_credits_team[i].grow = 0.0f;
            g_credits_team[i].frame = (uint8_t)((page == 11u ? 6u : page - 2u) % 6u);
            g_credits_team[i].x = 0.0f; g_credits_team[i].y = 0.0f;
            g_credits_team[i].active = 1u;
            break;
        }
    g_credits_team_page = (uint8_t)page;
    for (i = 0u; i < 8u; ++i) {
        float a, g, sc;
        if (!g_credits_team[i].active) continue;
        a = g_credits_team[i].angle * 3.14159265f / 180.0f;
        sc = g_credits_team[i].scale;
        g = g_credits_team[i].grow;
        g_credits_team[i].x = cosf(a) * g_credits_team[i].dist * sc;
        g_credits_team[i].y = -sinf(a) * g_credits_team[i].dist * sc;
        g_credits_team[i].angle += g_credits_team[i].turn;
        g_credits_team[i].dist += g;
        g += 0.0005f;
        sc += g / 1.5f;
        g = (g + 1.0f) * (1.0f + 0.001f * sc) - 1.0f;
        g *= sc * 0.05f + 1.0f;
        g_credits_team[i].grow = g;
        g_credits_team[i].scale = sc;
        g_credits_team[i].rotation += g_credits_team[i].spin;
        if (fabsf(g_credits_team[i].x) > 216.0f || fabsf(g_credits_team[i].y) > 256.0f)
            g_credits_team[i].active = 0u;
    }
}

/* (ox, oy) is where the canvas centre falls on this screen. */
static void draw_credits(float ox, float oy, float screen_h)
{
    const float left = ox - 200.0f, top = oy - 240.0f;
    const char *line;
    char buf[128];
    unsigned lines = 1u, i;
    float y;
    draw_spiral(&g_credits_spiral, 0, ox, oy, false);
    for (i = 0u; i < 8u; ++i)
        if (g_credits_team[i].active && bfx_sheet(10)) {
            C2D_Sprite s;
            C2D_SpriteFromSheet(&s, bfx_sheet(10), NT_BFX_WIN_TEAM_FRAME +
                g_credits_team[i].frame % NT_BFX_WIN_TEAM_COUNT);
            C2D_SpriteSetCenter(&s, 0.5f, 0.5f);
            C2D_SpriteSetPos(&s, ox + g_credits_team[i].x, oy + g_credits_team[i].y);
            C2D_SpriteSetScale(&s, g_credits_team[i].scale, g_credits_team[i].scale);
            C2D_SpriteSetRotationDegrees(&s, -g_credits_team[i].rotation);
            C2D_DrawSprite(&s);
        }
    if (g_game.win_state == NT_WIN_LOGO) {
        if (oy > 0.0f) draw_big_text(ox, 108.0f, "NUCLEAR THRONE", BIG_WHITE);
        return;
    }
    if (g_game.win_state != NT_WIN_CREDITS || !g_game.win_page) return;
    line = nt_credits_pages[g_game.win_page];
    for (i = 0u; line[i]; ++i) if (line[i] == '\n') ++lines;
    {
    bool own_screen = g_game.win_scroll != 0u || (g_game.win_page & 1u) == (oy > 0.0f ? 1u : 0u);
    /* A static page taller than one screen (the music credits) is split at a blank line: top, then bottom. */
    if (!g_game.win_scroll && lines * 10u > 230u) {
        const char *scan = line, *cut = NULL;
        unsigned at = 0u, cut_at = 0u;
        for (; *scan; ++at) {
            const char *end = strchr(scan, '\n');
            if (end && end == scan + 1 && (!cut || abs((int)at - (int)lines / 2) < abs((int)cut_at - (int)lines / 2))) {
                cut = scan; cut_at = at; /* a colour letter alone: a blank line */
            }
            if (!end) break;
            scan = end + 1;
        }
        if (cut) {
            if (oy > 0.0f) lines = cut_at;
            else { line = cut + 2; lines -= cut_at + 1u; }
            own_screen = true;
        }
    }
    const float own_max = (oy > 0.0f) ? 392.0f : 312.0f; /* width of this screen */
    if (g_game.win_scroll)
        y = top + (float)g_game.win_scroll - (float)lines * 10.0f + 48.0f;
    else
        y = 120.0f - (float)lines * 5.0f; /* oy > 0 is the top screen */
    for (i = 0u; *line && i < lines; ++i) {
        const char colour = *line++;
        const char *end = strchr(line, '\n');
        size_t n = end ? (size_t)(end - line) : strlen(line);
        if (n >= sizeof(buf)) n = sizeof(buf) - 1u;
        memcpy(buf, line, n); buf[n] = '\0';
        if (n && y > -10.0f && y < screen_h) {
            const float w = nt_font_measure_width(1.0f, buf);
            const u32 ink = colour == 'w' ? BIG_WHITE : colour == 'y' ?
                C2D_Color32(250, 204, 46, 255) : C2D_Color32(125, 131, 141, 255);
            /* Static pages: a line too wide for its own screen is split at a space, the first part
               on the page's screen and the rest on the other one, at the same height. */
            const float page_max = ((g_game.win_page & 1u) ? 392.0f : 312.0f);
            if (!g_game.win_scroll && w > page_max) {
                char first[128], rest[128];
                size_t cut = n / 2u, k;
                for (k = 0u; k < n; ++k) /* the space nearest to the middle */
                    if (buf[k] == ' ' && (cut == n / 2u && buf[cut] != ' ' ? 1 : 1) &&
                        (buf[cut] != ' ' || k == cut ? 1 : 1)) {
                        const size_t dk = k > n / 2u ? k - n / 2u : n / 2u - k;
                        const size_t dc = cut > n / 2u ? cut - n / 2u : n / 2u - cut;
                        if (buf[cut] != ' ' || dk < dc) cut = k;
                    }
                memcpy(first, buf, cut); first[cut] = '\0';
                snprintf(rest, sizeof(rest), "%s", buf + (cut < n ? cut + 1u : cut));
                {
                    const char *mine = own_screen ? first : rest;
                    const float mw = nt_font_measure_width(1.0f, mine);
                    if (mw > own_max) draw_fit_line(left + (oy > 0.0f ? 4.0f : 44.0f), y, mine, ink, own_max);
                    else draw_pause_line(left + 200.0f - mw * 0.5f, y, mine, ink);
                }
            } else if (own_screen) {
                /* long lines shrink so the 320 px screen never cuts them */
                if (w > own_max) draw_fit_line(left + (oy > 0.0f ? 4.0f : 44.0f), y, buf, ink, own_max);
                else draw_pause_line(left + 200.0f - w * 0.5f, y, buf, ink);
            }
        }
        y += 10.0f;
        line = end ? end + 1 : line + strlen(line);
    }
    }
}

static void render_credits_top(void)
{
    step_credits();
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_credits(200.0f, 240.0f, 240.0f);
}

static void render_credits_bottom(void)
{
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_credits(160.0f, 0.0f, 240.0f);
}

/* TechnoMancer/Draw_0.gml */
static void draw_deferred_tv(void);

static void draw_technomancer(float sx, float sy, unsigned state, float t)
{
    const bool flash = state >= 40u && (((unsigned)(t * 2.5f)) & 1u) == 0u;
    const unsigned phase = state % 20u;
    if (phase >= 2u && phase <= 5u)
        BFX(0, TECHNO_ACTIVATE, NT_BFX_TECHNO_ACTIVATE_COUNT - 1u, sx, sy, 1.0f, 1.0f, flash);
    switch (phase) {
    case 1: BFX(0, TECHNO_IDLE, BFX_LOOP(TECHNO_IDLE, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 2: BFX(0, TECHNO_FIRE1, BFX_LOOP(TECHNO_FIRE1, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 3: BFX(0, TECHNO_FIRE2, BFX_LOOP(TECHNO_FIRE2, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 4: BFX(0, TECHNO_APPEAR, BFX_ONCE(TECHNO_APPEAR, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 5: BFX(0, TECHNO_DISAPPEAR, BFX_ONCE(TECHNO_DISAPPEAR, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 6: BFX(0, TECHNO_DEAD, BFX_ONCE(TECHNO_DEAD, t), sx, sy, 1.0f, 1.0f, false); break;
    default: BFX(0, TECHNO_INACTIVE, 0u, sx, sy, 1.0f, 1.0f, flash); break;
    }
}

/* NothingInactive/Draw_0, BecomeNothing/Draw_0, NothingDeath and Nothing/Draw_0. */
static void draw_throne(float sx, float sy, unsigned state, float image_index)
{
    const unsigned phase = state % 20u;
    const unsigned tick = (unsigned)g_enemy_anim_accum;
    const float s = NT_WORLD_SCALE;
    const NtGameBoss *b = NULL;
    size_t i;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i)
        if (g_game.boss_used[i] && g_game.boss_storage[i].boss_id == NT_BOSS_NOTHING) b = &g_game.boss_storage[i];
    if (!b) return;
    if (phase == 0u || phase == 1u) {
        if (phase == 1u && b->sleep_timer < NT_BFX_ACTIVATE_SWITCHON_COUNT * 5u / 2u)
            BFX(2, ACTIVATE_SWITCHON, BFX_ONCE(ACTIVATE_SWITCHON, b->sleep_timer * 2u / 5u), sx, sy, 1.0f, 1.0f, false);
        else if (phase == 1u) /* NothingInactive/Other_7: after sprNothingSwitchOn it stays on sprNothingOn */
            BFX(2, ACTIVATE_ON, 0u, sx, sy, 1.0f, 1.0f, false);
        else
            BFX(2, ACTIVATE_OFF, 0u, sx, sy, 1.0f, 1.0f, false);
        BFX(1, THRONE_SEAT, 0u, sx, sy - 22.0f * s, 1.0f, 1.0f, false);
        if (phase == 1u) {
            int k;
            for (k = 0; k < 4; ++k) {
                const float fx = sx + (k & 1 ? 81.0f : -81.0f) * s, fy = sy + (k & 2 ? 18.0f : -38.0f) * s;
                if (b->sleep_timer < 8u)
                    BFX(2, ACTIVATE_FLAMESTART, BFX_ONCE(ACTIVATE_FLAMESTART, b->sleep_timer * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
                else
                    BFX(1, THRONE_FLAMEIDLE, BFX_LOOP(THRONE_FLAMEIDLE, tick * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
            }
        }
    } else if (phase == 2u) {
        const unsigned t = b->sleep_timer;
        const unsigned seat = t * 2u / 5u;
        if (t < 200u)
            BFX(2, ACTIVATE_ON, t * 2u / 5u < NT_BFX_ACTIVATE_ON_COUNT || NT_BFX_ACTIVATE_ON_COUNT <= 4u ?
                BFX_ONCE(ACTIVATE_ON, t * 2u / 5u) : 4u, sx, sy, 1.0f, 1.0f, false); /* drawimg = 4 */
        else
            BFX(2, ACTIVATE_ACTIVATE, BFX_ONCE(ACTIVATE_ACTIVATE, image_index), sx, sy, 1.0f, 1.0f, false);
        /* BecomeNothing/Draw_0: sprThroneCorpseDead plays once, then nothing is left of it. */
        if (seat < NT_BFX_THRONE_SEAT_COUNT)
            BFX(1, THRONE_SEAT, seat, sx, sy - 22.0f * s, 1.0f, 1.0f, false);
    } else if (phase == 4u) {
        BFX(1, THRONE_DEATH, BFX_ONCE(THRONE_DEATH, image_index), sx, sy, 1.0f, 1.0f, false);
    } else {
        const bool flash = state >= 40u && (tick & 1u) == 0u;
        const float wave = b->orbit_want_dist * 8.0f;
        int leg;
        for (leg = 0; leg < 4; ++leg) {
            const unsigned f = BFX_LOOP(THRONE_LEG, wave + 2.75f * (float)leg);
            const float ly = sy + (float)(leg * 24 - 24) * s;
            BFX(1, THRONE_LEG, f, sx - 128.0f * s, ly, 1.0f, 1.0f, false);
            BFX(1, THRONE_LEG, f, sx + 128.0f * s, ly, -1.0f, 1.0f, false);
        }
        BFX(1, THRONE_BACK, BFX_LOOP(THRONE_BACK, image_index), sx, sy, 1.0f, 1.0f, flash);
        BFX(1, THRONE_MIDDLE, BFX_LOOP(THRONE_MIDDLE, image_index), sx, sy, 1.0f, 1.0f, flash);
        BFX(1, THRONE_LEFT, BFX_LOOP(THRONE_LEFT, image_index), sx, sy, 1.0f, 1.0f, flash);
        BFX(1, THRONE_RIGHT, BFX_LOOP(THRONE_RIGHT, image_index), sx, sy, 1.0f, 1.0f, flash);
        if (!b->dead) {
            int k;
            for (k = 0; k < 4; ++k) {
                const float fx = sx + (k & 1 ? 91.0f : -89.0f) * s, fy = sy + (k & 2 ? 13.0f : -43.0f) * s;
                if (b->alarm4)
                    BFX(1, THRONE_FLAMEBIG, BFX_LOOP(THRONE_FLAMEBIG, tick * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
                else
                    BFX(1, THRONE_FLAMEIDLE, BFX_LOOP(THRONE_FLAMEIDLE, tick * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
            }
        }
    }
}

/* BigTV/Draw_0: the screen, the seated mutant, scanlines. */
static void draw_deferred_tv(void)
{
    const float sx = g_deferred_tv_x, sy = g_deferred_tv_y;
    const int f = g_deferred_tv_frame;
    if (f < 0) return;
    g_deferred_tv_frame = -1;
    if (f < (int)NT_BFX_WIN_TV_TURN_COUNT) BFX(10, WIN_TV_TURN, (unsigned)f, sx, sy, 1.0f, 1.0f, false);
    else {
        BFX(10, WIN_TV_ON, 0u, sx, sy, 1.0f, 1.0f, false);
        g_seat_on_tv = true;
        draw_win_seat(g_game.player_race_id, false, 0u, sx, sy);
        g_seat_on_tv = false;
        BFX(10, WIN_TV_LINES, 0u, sx, sy, 1.0f, 1.0f, false);
    }
}

/* NothingBeam/Draw_0 with its charge, stream and hit particles. */
static void draw_throne_beam(const NtGameBoss *b, float sx, float sy)
{
    const unsigned t = 110u - b->alarm4;
    const float y0 = sy + 48.0f * NT_WORLD_SCALE;
    unsigned k;
    if (!b->alarm4) return;
    if (t < 30u) { /* NothingBeamChargeParticle: gathers on the mouth from 16..80 px */
        for (k = 0u; k < 12u; ++k) {
            const unsigned age = (t + k * 7u) % 20u;
            const float a = (float)((k * 137u + (t + k * 7u) / 20u * 53u) % 360u) * 0.01745329252f;
            const float d = (16.0f + (float)((k * 29u) % 64u)) * (1.0f - (float)age / 20.0f) * NT_WORLD_SCALE;
            BFX(2, ACTIVATE_CHARGE, BFX_ONCE(ACTIVATE_CHARGE, age / 5u), sx + cosf(a) * d,
                y0 - 16.0f * NT_WORLD_SCALE - sinf(a) * d, 1.0f, 1.0f, false);
        }
        return;
    }
    if (t >= 90u) {
        BFX(1, THRONE_BEAMSTOP, BFX_ONCE(THRONE_BEAMSTOP, (t - 90u) * 2u / 5u), sx, y0, 1.0f, 1.0f, false);
        return;
    }
    /* sprNothingBeamStretch: 30x10 with origin (15,10), drawn flipped downwards. */
    BFX(1, THRONE_STRETCH, BFX_LOOP(THRONE_STRETCH, t * 2u / 5u), sx, y0, 1.0f, -b->orbit_dist / 10.0f, false);
    BFX(1, THRONE_BEAM, BFX_LOOP(THRONE_BEAM, t * 2u / 5u), sx, y0, 1.0f, 1.0f, false);
    for (k = 0u; k < 10u; ++k) { /* NothingBeamParticle: 12..22 px per step down the ray */
        const float len = b->orbit_dist > 8.0f ? b->orbit_dist : 8.0f;
        const float d = fmodf((float)(t * (12u + (k * 7u) % 11u) + k * 61u), len);
        const float x = sx + (float)((int)((k * 17u) % 41u) - 20) * NT_WORLD_SCALE;
        BFX(2, ACTIVATE_PARTICLE, BFX_ONCE(ACTIVATE_PARTICLE, (t + k) % 8u), x,
            y0 + d * NT_WORLD_SCALE, 1.0f, 1.0f, false);
    }
    for (k = 0u; k < 3u; ++k) /* NothingBeamHit where the ray meets the wall */
        BFX(2, ACTIVATE_BEAMHIT, BFX_LOOP(ACTIVATE_BEAMHIT, t + k * 2u),
            sx + (float)((int)((t * 13u + k * 19u) % 41u) - 20) * NT_WORLD_SCALE,
            y0 + b->orbit_dist * NT_WORLD_SCALE, 1.0f, 1.0f, false);
}

/* Throne2Ball charge particles: sprNothingBeamParticle rotated along its travel direction. */
static void draw_beam_charge_sparks(float camera_x, float camera_y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        const NtPortalSpark *s = &g_game.portal_sparks[i];
        if (!s->active || s->variant != NT_PORTAL_SPARK_BEAM) continue;
        g_bfx_rotation = -(atan2f(-s->vy, s->vx) * 180.0f / 3.14159265f);
        BFX(2, ACTIVATE_PARTICLE, BFX_ONCE(ACTIVATE_PARTICLE, (unsigned)s->frame_speed),
            floorf(s->x * NT_WORLD_SCALE - camera_x), floorf(s->y * NT_WORLD_SCALE - camera_y), 1.0f, 1.0f, false);
        g_bfx_rotation = 0.0f;
    }
}

/* NothingBeam depth is -3: the ray is drawn over the Throne, not under it. */
static void draw_throne_beams(float camera_x, float camera_y)
{
    size_t tb;
    draw_beam_charge_sparks(camera_x, camera_y);
    for (tb = 0u; tb < NT_GAME_BOSS_CAPACITY; ++tb) {
        const NtGameBoss *b = &g_game.boss_storage[tb];
        if (g_game.boss_used[tb] && b->active && b->boss_id == NT_BOSS_NOTHING)
            draw_throne_beam(b, floorf(b->x * NT_WORLD_SCALE - camera_x), floorf(b->y * NT_WORLD_SCALE - camera_y));
    }
}

static void draw_secret_structures(float camera_x, float camera_y)
{
#define SX(v) floorf((v) * NT_WORLD_SCALE - camera_x)
#define SY(v) floorf((v) * NT_WORLD_SCALE - camera_y)
    const unsigned tick = (unsigned)g_enemy_anim_accum;
    if (g_game.pizza_grate_active)
        draw_secret_frame(SECRET_GRATE + (g_game.pizza_grate_open ? 1u : 0u),
            SX(g_game.pizza_grate_x), SY(g_game.pizza_grate_y), NT_WORLD_SCALE);
    if (g_game.proto_statue_dead) {
        unsigned f = (unsigned)g_game.proto_statue_dead_anim;
        draw_secret_frame(SECRET_STATUE_DEAD + (f > 2u ? 2u : f),
            SX(g_game.proto_statue_x), SY(g_game.proto_statue_y), NT_WORLD_SCALE);
    } else if (g_game.proto_statue_active) {
        const float x = SX(g_game.proto_statue_x), y = SY(g_game.proto_statue_y);
        const unsigned lights = (unsigned)g_game.proto_statue_anim;
        const unsigned body = g_game.proto_statue_hurt ?
            (g_game.proto_statue_opened ? SECRET_STATUE_HURT2 : SECRET_STATUE_HURT1) + tick % 3u :
            (g_game.proto_statue_opened ? SECRET_STATUE_IDLE2 : SECRET_STATUE_IDLE1);
        draw_secret_frame(body, x, y, NT_WORLD_SCALE);
        draw_secret_frame(SECRET_STATUE_LIGHTS + (lights > 39u ? 39u : lights), x, y, NT_WORLD_SCALE);
        if (g_game.proto_statue_charged && g_game.proto_statue_canim > 0.0f)
            draw_secret_frame(SECRET_STATUE_CHARGED + (unsigned)g_game.proto_statue_canim % 8u,
                x, y, NT_WORLD_SCALE);
    }
    { /* ReviveFX over the corpse that just stood up. */
        size_t rf;
        for (rf = 0u; rf < 8u; ++rf)
            if (g_game.revive_fx[rf].ticks)
                BFX(0, TECHNO_REVIVE, BFX_ONCE(TECHNO_REVIVE, (20u - g_game.revive_fx[rf].ticks) * 2u / 5u),
                    SX(g_game.revive_fx[rf].x), SY(g_game.revive_fx[rf].y), 1.0f, 1.0f, false);
    }
    { /* NecroReviveArea: the circle under a corpse being raised. */
        size_t ra;
        for (ra = 0u; ra < 8u; ++ra)
            if (g_game.revive_area[ra].ticks)
                BFX(0, TECHNO_CIRCLE, BFX_LOOP(TECHNO_CIRCLE, (15u - g_game.revive_area[ra].ticks) * 2u / 5u),
                    SX(g_game.revive_area[ra].x), SY(g_game.revive_area[ra].y), 1.0f, 1.0f, false);
    }
    if (g_game.last_ball_active)
        draw_secret_frame(SECRET_LAST_BALL + tick % 4u,
            SX(g_game.last_ball_x), SY(g_game.last_ball_y), NT_WORLD_SCALE);
    if (g_game.vault_pickup_active)
        draw_secret_frame(SECRET_CROWN, SX(g_game.vault_pickup_x), SY(g_game.vault_pickup_y), NT_WORLD_SCALE);
    if (g_game.venus_car_active && g_game.venus_car_repaired)
        draw_secret_frame(g_game.venus_car_anim < 7.0f ?
            SECRET_CAR_FIX + (unsigned)g_game.venus_car_anim : SECRET_CAR_FIXED,
            SX(g_game.venus_car_x), SY(g_game.venus_car_y), NT_WORLD_SCALE);
#undef SX
#undef SY
}

/* The repaired Venus car of 3-1 next to the player (the Crib cars are props). */
static bool near_fixed_car(void)
{
    const NtEntity *pl = nt_game_player(&g_game);
    return pl && g_game.venus_car_active && g_game.venus_car_repaired && !g_game.portal_active &&
        hypotf(pl->x - g_game.venus_car_x, pl->y - g_game.venus_car_y) <= 44.0f;
}

/* The secret-route structures are one entity each: the prop, when there is one, owns the spot. */
static NtWorldProp *find_world_prop(const char *name, NtHandle *handle)
{
    size_t i;
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        NtWorldProp *p = &g_world_props.prop_storage[i];
        if (!g_world_props.prop_used[i] || !p->def || strcmp(p->def->name, name) != 0) continue;
        if (handle) {
            handle->index = (uint16_t)i;
            handle->generation = g_world_props.prop_generations[i];
        }
        return p;
    }
    return NULL;
}

static int32_t g_ice_flower_hp;

static void place_secret_structures(void)
{
    const NtWorldProp *p;
    if (g_game.venus_car_active) {
        /* Chests clear nearby props and a full pool drops the last spawn: the car must survive both. */
        p = nt_world_props_require(&g_world_props, "CarVenus", g_game.venus_car_x, g_game.venus_car_y);
        if (p) { g_game.venus_car_x = p->x; g_game.venus_car_y = p->y; }
        else g_game.venus_car_active = 0u;
    }
    if (g_game.vault_pickup_active) {
        p = find_world_prop("CrownPed", NULL);
        if (p) { g_game.vault_pickup_x = p->x; g_game.vault_pickup_y = p->y; }
        g_game.vault_statues = g_level.vault_statue_count;
    }
    if (current_area_id() == 100) {
        p = find_world_prop("ProtoChest", NULL);
        if (p) {
            NtHandle chest;
            nt_game_place_proto_chest(&g_game, p->x, p->y);
            if (!g_game.proto_chest_active && find_world_prop("ProtoChest", &chest))
                (void)nt_pool_release(&g_world_props.prop_pool, chest);
        }
    }
    if (g_game.proto_statue_active)
        nt_world_props_clear_near(&g_world_props, g_game.proto_statue_x, g_game.proto_statue_y, 40.0f);
    if (g_world_tiles_ready)
        nt_game_place_pizza_grate(&g_game, g_floor_meta, MAP_CELLS, g_level_seed);
    if (g_game.pizza_grate_active) /* PizzaEntrance/Create_0.gml */
        nt_world_props_clear_near(&g_world_props, g_game.pizza_grate_x, g_game.pizza_grate_y, 64.0f);
    if (g_game.ice_flower_active) {
        const NtWorldProp *fl;
        nt_world_props_clear_near(&g_world_props, g_game.ice_flower_x, g_game.ice_flower_y, 24.0f);
        fl = nt_world_props_require(&g_world_props, "IceFlower", g_game.ice_flower_x, g_game.ice_flower_y);
        if (fl) {
            g_game.ice_flower_x = fl->x; g_game.ice_flower_y = fl->y;
            g_ice_flower_hp = fl->hp;
            /* IceFlower/Create_0.gml: snd_play(snd_hurt) */
            nt_sfx_push(&g_game.sfx, NT_SND_sndHitFlesh, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        } else g_game.ice_flower_active = 0u;
    }
    /* Load now: a first load on the repairing hit stalls a frame and the logic catch-up skips
       the 7-frame sprVenusCarFix animation. */
    if (g_game.venus_car_active) (void)ensure_secret_sheet();
}

/* The feedable flower follows its world prop: shot down it stays as a corpse (2), fed four times it goes (0). */
static void sync_ice_flower(void)
{
    NtHandle h;
    const NtWorldProp *p;
    if (current_area_id() != 5) return;
    p = find_world_prop("IceFlower", &h);
    if (p && p->hp < g_ice_flower_hp) /* scr_hit: snd_play_hit(snd_hurt) */
        nt_sfx_push(&g_game.sfx, NT_SND_sndHitFlesh, NT_SFX_HIT, 0.0f, 1.0f, 0.0f);
    if (p) g_ice_flower_hp = p->hp;
    if (g_game.ice_flower_active == 1u) {
        if (!p || p->dead) g_game.ice_flower_active = 2u;
        else if (g_game.ice_flower_hurt) /* feeding flashes it too */
            g_world_props.prop_storage[h.index].hurt_timer = g_game.ice_flower_hurt;
    } else if (!g_game.ice_flower_active && p && g_game.ice_flower_feed >= 4u) {
        (void)nt_pool_release(&g_world_props.prop_pool, h);
    }
}

static bool near_ice_flower(void)
{
    const NtEntity *pl = nt_game_player(&g_game);
    return pl && g_game.ice_flower_active == 1u &&
        hypotf(pl->x - g_game.ice_flower_x, pl->y - g_game.ice_flower_y) <= 30.0f;
}

/* IceFlower's own sprites: idle, hurt and dead (spr_idle / spr_hurt / spr_dead). */
static void draw_ice_flower(float sx, float sy)
{
    C2D_SpriteSheet sheet = active_world_sheet();
    const NtPropAtlasSprite *a = nt_area_prop_sprite_find(current_area_id(), "IceFlower");
    const NtWorldProp *p = find_world_prop("IceFlower", NULL);
    unsigned base, count, frame;
    int ox, oy;
    C2D_Sprite sp;
    if (!sheet || !a || !p) return;
    if (p->dead) {
        base = a->dead_frame; count = a->dead_count; ox = a->dead_origin_x; oy = a->dead_origin_y;
        frame = count && (unsigned)p->anim_index >= count ? count - 1u : (unsigned)p->anim_index;
    } else if (p->hurt_timer && a->hurt_count) {
        base = a->hurt_frame; count = a->hurt_count; ox = a->hurt_origin_x; oy = a->hurt_origin_y;
        frame = (unsigned)p->anim_index % count;
    } else {
        base = a->idle_frame; count = a->idle_count; ox = a->idle_origin_x; oy = a->idle_origin_y;
        frame = 0u;
    }
    if (!count || base + frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&sp, sheet, base + frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetPos(&sp, sx, sy);
    C2D_SpriteSetScale(&sp, (float)p->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
    sprite_origin_pivot(&sp, (float)ox, (float)oy, (float)p->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&sp);
}

/* The usable CarVenusFixed of the Crib next to the player, or NT_WORLD_PROP_CAPACITY. */
static size_t nearby_crib_car(void)
{
    const NtEntity *pl = nt_game_player(&g_game);
    size_t i;
    if (!pl || current_area_id() != 107 || g_game.portal_active) return NT_WORLD_PROP_CAPACITY;
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        const NtWorldProp *cp = &g_world_props.prop_storage[i];
        if (g_world_props.prop_used[i] && cp->def && !cp->dead &&
            strcmp(cp->def->name, "CarVenusFixed") == 0 &&
            hypotf(pl->x - cp->x, pl->y - cp->y) <= 44.0f)
            return i;
    }
    return NT_WORLD_PROP_CAPACITY;
}

/* Secret routes answer the pick up button (Player/Collision_*.gml use KeyCont.press_pick). They act on whichever
   player is the primary one right now, so in co-op the caller swaps the player who pressed in first. */
static void run_pickup_routes(void)
{
    if (g_game.van_can_board) {
        (void)nt_game_try_board_van(&g_game);
    } else if (current_area_id() == 107) {
        const size_t car = nearby_crib_car();
        if (car < NT_WORLD_PROP_CAPACITY) {
            const NtWorldProp *cp = &g_world_props.prop_storage[car];
            if (nt_game_leave_crib_by_car(&g_game, cp->x, cp->y)) {
                const NtHandle h = { (uint16_t)car, g_world_props.prop_generations[car] };
                (void)nt_pool_release(&g_world_props.prop_pool, h);
            }
        }
    } else {
        /* CarVenusFixed (103), IceFlower (105); the Vault crown needs no button */
        (void)nt_game_interact_secret_prop(&g_game);
    }
}

/* Co-op: this console's player is the host (slot 0) or the guest (the partner slot). Each console draws and aims
   only its own crosshair; the other player's is never shown. */
static bool local_is_guest(void)
{
    return g_coop_link && g_game.active_player_count > 1u && g_coop_role == NT_COOP_ROLE_GUEST;
}

static float local_aim_degrees(void)
{
    return local_is_guest() ? g_game.partner.aim_degrees : g_game.aim_degrees;
}

/* Auto-aim in co-op is an input-side feature: the aim it picks is what travels, so the simulation never reads a
   setting that differs between consoles (the core's own auto-aim stays at 0%). */
static bool g_local_aim_has;
static float g_local_aim_x, g_local_aim_y;

static void coop_local_autoaim(NtGameInput *in)
{
    const bool guest = local_is_guest();
    NtPlayerState *ps;
    float aim;
    g_local_aim_has = false;
    if (g_autoaim_percent == 0u || g_game.active_player_count < 2u) return;
    if (guest) nt_game_partner_enter(&g_game);
    nt_game_set_autoaim_percent(&g_game, 0u, g_autoaim_percent);
    aim = nt_game_compute_autoaim(&g_game, 0u, in->aim_degrees, in->aim_valid);
    ps = &g_game.players[0];
    g_local_aim_has = ps->autoaim_has_target != 0u;
    g_local_aim_x = ps->autoaim_target_x;
    g_local_aim_y = ps->autoaim_target_y;
    nt_game_set_autoaim_percent(&g_game, 0u, 0u);
    if (guest) nt_game_partner_leave(&g_game);
    if (aim != in->aim_degrees) { in->aim_degrees = aim; in->aim_valid = true; }
}

#define NT_HUD_WEAPON_ANGLE (-25.0f) /* the centre card weapon points slightly up */

static void draw_card_label(float cx, const char *label, u32 color)
{
    if (g_font_sheet)
        draw_nt_font_text(cx - nt_font_measure_width(1.0f, label) * 0.5f,
            NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 1.0f, label, color);
}

static void draw_card_car(float cx, float cy)
{
    const NtPropAtlasSprite *pspr = nt_area_prop_sprite_find(current_area_id(), "CarVenusFixed");
    C2D_SpriteSheet wsheet = active_world_sheet();
    if (pspr && wsheet && pspr->idle_count && pspr->idle_frame < C2D_SpriteSheetCount(wsheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, wsheet, pspr->idle_frame);
        if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
            float sc = fminf(120.0f / (float)sp.image.subtex->width, 56.0f / (float)sp.image.subtex->height);
            if (sc > 2.0f) sc = 2.0f;
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, cx, cy);
            C2D_SpriteSetScale(&sp, sc, sc);
            C2D_DrawSprite(&sp);
        }
    }
    draw_card_label(cx, tr(NT_STR_PICK_UP), C2D_Color32(255, 245, 210, 255));
}

/* The open IDPD van under the player (sprVanDeactivate, boss sheet). */
static void draw_card_van(float cx, float cy)
{
    const NtBossAtlasEntry *ba = nt_boss_atlas_find(NT_BOSS_VAN);
    C2D_SpriteSheet sheet = ba ? ensure_boss_sheet(ba->sheet) : NULL;
    if (sheet && ba->sp1_count && ba->sp1_frame + ba->sp1_count <= C2D_SpriteSheetCount(sheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, sheet, ba->sp1_frame + ba->sp1_count - 1u); /* doors open */
        if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
            const float sc = fminf(120.0f / (float)sp.image.subtex->width,
                56.0f / (float)sp.image.subtex->height);
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, cx, cy);
            C2D_SpriteSetScale(&sp, sc, sc);
            C2D_DrawSprite(&sp);
        }
    }
    draw_card_label(cx, tr(NT_STR_PICK_UP), C2D_Color32(255, 245, 210, 255));
}

/* TopCont/Draw_0.gml:86: the bar of a fallen player (sprFaintedBar, drawn with rectangles). The dark red
   empties while there is time to revive; after that the bright red fills towards each damage pulse. */
static void draw_faint_bar(float x, float y, float w, float h, unsigned seat)
{
    const float unit = h / 9.0f;
    const unsigned left = g_game.ghost[seat].timer;
    float fill;
    u32 color;
    C2D_DrawRectSolid(x, y, 0.8f, w, h, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(x + unit, y + unit, 0.81f, w - 2.0f * unit, h - 2.0f * unit, C2D_Color32(255, 255, 255, 255));
    C2D_DrawRectSolid(x + 2.0f * unit, y + 2.0f * unit, 0.82f, w - 4.0f * unit, h - 4.0f * unit,
        C2D_Color32(0, 0, 0, 255));
    if (left) {
        const float mix = 0.5f + sinf((float)g_game.run_ticks / 4.0f) * 0.25f;
        fill = (float)left / 300.0f;
        color = C2D_Color32((u8)(255.0f * (1.0f - mix)), 0, 0, 255);
    } else {
        fill = (float)g_game.ghost[seat].dmg / 30.0f;
        color = C2D_Color32(255, 0, 0, 255);
    }
    C2D_DrawRectSolid(x + 2.0f * unit, y + 2.0f * unit, 0.83f, (w - 4.0f * unit) * fill, h - 4.0f * unit, color);
}

/* The seat this console plays. */
static unsigned coop_seat(void)
{
    return g_coop_link && g_coop_role == NT_COOP_ROLE_GUEST ? 1u : 0u;
}

/* The other player is down: their mutant on the card, so it is clear who to go to. */
static void draw_card_fallen(float cx, float cy, unsigned seat)
{
    const uint8_t race = g_game.seat_race[seat];
    const uint8_t skin = g_coop_link ? (seat ? g_coop_hello.guest_skin : g_coop_hello.host_skin) :
        (seat ? g_coop_partner_skin : g_run_skin);
    const bool skinned = skin && g_skin_sheet && race <= NT_RACE_ROGUE;
    const C2D_SpriteSheet sheet = skinned ? g_skin_sheet : g_char_sheet;
    const NtCharacterAtlasSprite *cspr = nt_character_sprite_find((uint8_t)(race +
        (skinned && race == NT_RACE_REBEL && g_game.current_area_id == 5 ? 32u : skinned ? 16u : 0u)));
    if (sheet && cspr && cspr->hurt_count) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, sheet, cspr->hurt_frame + (unsigned)(g_game.run_ticks * 0.4f) % cspr->hurt_count);
        if (sp.image.subtex) {
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, cx, cy - 4.0f);
            C2D_SpriteSetScale(&sp, 2.0f, 2.0f);
            C2D_DrawSprite(&sp);
        }
    }
    draw_card_label(cx, g_language != NT_LANGUAGE_ES ? "WALK OVER TO REVIVE" : "PASA ENCIMA PARA REVIVIR",
        C2D_Color32(255, 140, 120, 255));
}

/* Centre of the bottom screen: the thing to use or pick up, else the stowed weapon (tap swaps). */
static void draw_touch_weapon_card(void)
{
    const NtWeaponData *w = nt_game_nearest_weapon_pickup(&g_game);
    const NtWeaponAtlasEntry *wentry;
    const float cx = NT_WEP_CARD_X + NT_WEP_CARD_W * 0.5f;
    const float cy = NT_WEP_CARD_Y + NT_WEP_CARD_H * 0.5f - 4.0f;
    if (nt_game_player_is_ghost(&g_game, 1u - coop_seat())) {
        draw_card_fallen(cx, cy, 1u - coop_seat());
        return;
    }
    if (nearby_crib_car() < NT_WORLD_PROP_CAPACITY) {
        draw_card_car(cx, cy);
        return;
    }
    if (g_game.van_can_board) {
        draw_card_van(cx, cy);
        return;
    }
    if (near_fixed_car()) {
        draw_secret_frame(SECRET_CAR_FIXED, cx, cy, 2.0f);
        draw_card_label(cx, tr(NT_STR_PICK_UP), C2D_Color32(255, 245, 210, 255));
        return;
    }
    if (near_ice_flower()) { /* scrDrawInteractionHUD: "FEED" */
        draw_secret_frame(SECRET_FLOWER, cx, cy, 2.0f);
        draw_card_label(cx, g_language != NT_LANGUAGE_ES ? "FEED" : "ALIMENTAR",
            C2D_Color32(255, 245, 210, 255));
        return;
    }
    if (!w) w = nt_game_secondary_weapon(&g_game);
    if (!w) return;
    /* Frameless centered large weapon sprite + name in original game font (fntM1), NO black box! */
    wentry = nt_weapon_atlas_find_id(w->id);
    if (g_weapon_sheet && wentry && wentry->count &&
        wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, g_weapon_sheet, wentry->frame);
        if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
            float sc = fminf(128.0f / (float)sp.image.subtex->width, 40.0f / (float)sp.image.subtex->height);
            if (sc > 3.2f) sc = 3.2f;
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetRotationDegrees(&sp, NT_HUD_WEAPON_ANGLE);
            C2D_SpriteSetPos(&sp, cx, cy);
            C2D_SpriteSetScale(&sp, sc, sc);
            C2D_DrawSprite(&sp);
        }
    }
    if (g_font_sheet) {
        const char *name = nt_weapon_name(w->id, g_settings.percent[NT_SETTING_LANGUAGE]);
        if (!name) name = w->name;
        draw_nt_font_text(cx - nt_font_measure_width(1.0f, name) * 0.5f,
            NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 1.0f, name,
            w->is_golden ? C2D_Color32(255, 230, 95, 255) : C2D_Color32(255, 245, 210, 255));
    } else {
        C2D_Text txt;
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&txt, g_text_buffer, w->name);
        C2D_DrawText(&txt, C2D_WithColor, NT_WEP_CARD_X + 8.0f, NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 0.3f,
            0.38f, 0.38f, w->is_golden ? C2D_Color32(255, 230, 95, 255) : C2D_Color32(255, 245, 210, 255));
    }
}

/* second: Steroids dual wield, mirrored against the first gun (Player/Draw_0.gml). */
static void draw_held_weapon(const NtWeaponData *weapon, float sx, float sy, float angle,
    const NtAreaAtlas *atlas, float kick, bool second)
{
    const float recoil = kick * NT_WORLD_SCALE;
    const NtWeaponAtlasEntry *wentry;
    C2D_SpriteSheet wsheet = g_sheet;
    unsigned frame = atlas->revolver_frame;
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
        const bool flipped = (g_game.player_melee_flip < 0) != second;
        /* wepangle * (1 - wkick / 20) */
        const float melee_ang = norm + (flipped ? -120.0f : 120.0f) * (1.0f - kick / 20.0f);
        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, flipped ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&gun, -melee_ang * 0.01745329252f);
    } else {
        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE,
            (norm > 90.0f && norm < 270.0f) != second ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&gun, -norm * 0.01745329252f);
    }
    C2D_DrawSprite(&gun);
}

static void draw_player_weapon(float sx, float sy, float angle,
    const NtAreaAtlas *atlas)
{
    if (g_game.players[0].active && g_game.players[0].unarmed) return;
    draw_held_weapon(nt_game_current_weapon(&g_game), sx, sy, angle, atlas,
        g_game.weapon_recoil, false);
}

/* WepSwap: sprWepSwap once, 10 px along the aim, whenever the two weapons trade places. */
static void draw_weapon_swap(float sx, float sy, float angle)
{
    static uint16_t held, stowed;
    static float frame = 1000.0f;
    const NtWeaponData *a = nt_game_current_weapon(&g_game), *b = nt_game_secondary_weapon(&g_game);
    const uint16_t ha = a ? a->id : 0u, sb = b ? b->id : 0u;
    C2D_Sprite sp;
    if (ha != held && ha == stowed && sb == held) frame = 0.0f;
    held = ha; stowed = sb;
    if (!g_weapon_sheet || frame >= (float)nt_weapon_fx_atlas.wep_swap_count) return;
    C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.wep_swap_frame + (unsigned)frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, sx + cosf(angle * 0.01745329252f) * 10.0f * NT_WORLD_SCALE,
        sy - sinf(angle * 0.01745329252f) * 10.0f * NT_WORLD_SCALE);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&sp);
    frame += 0.4f;
}

static C2D_SpriteSheet extra_sheet(void)
{
    if (!g_extra_sheet)
        g_extra_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_extra.t3x");
    return g_extra_sheet;
}

/* Frame of the shared extra sheet with its GML origin at (x, y). */
static void draw_extra_at(unsigned frame, float x, float y, float origin_x, float origin_y)
{
    C2D_Sprite sp;
    if (!extra_sheet() || frame >= C2D_SpriteSheetCount(extra_sheet())) return;
    C2D_SpriteFromSheet(&sp, extra_sheet(), frame);
    if (!sp.image.subtex || !sp.image.subtex->width || !sp.image.subtex->height) return;
    C2D_SpriteSetCenter(&sp, origin_x / (float)sp.image.subtex->width,
        origin_y / (float)sp.image.subtex->height);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&sp);
}

/* Ticks the Captain's desk (LastIntro) has been on screen. */
static uint16_t g_desk_seen;

/* Debris/Create_0.gml: sprDebris<area> follows GameCont.area. */
static bool draw_destination_debris(int area, unsigned index, float x, float y)
{
    C2D_Sprite sprite;
    unsigned first, count;
    switch (area) {
    case 100: first = NT_EXTRA_DEBRIS100_FRAME; count = NT_EXTRA_DEBRIS100_COUNT; break;
    case 101: first = NT_EXTRA_DEBRIS101_FRAME; count = NT_EXTRA_DEBRIS101_COUNT; break;
    case 102: first = NT_EXTRA_DEBRIS102_FRAME; count = NT_EXTRA_DEBRIS102_COUNT; break;
    case 103: first = NT_EXTRA_DEBRIS103_FRAME; count = NT_EXTRA_DEBRIS103_COUNT; break;
    case 105: first = NT_EXTRA_DEBRIS105_FRAME; count = NT_EXTRA_DEBRIS105_COUNT; break;
    case 106: first = NT_EXTRA_DEBRIS106_FRAME; count = NT_EXTRA_DEBRIS106_COUNT; break;
    default: return false;
    }
    if (!extra_sheet() || !count) return false;
    C2D_SpriteFromSheet(&sprite, extra_sheet(), first + index % count);
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, x, y);
    C2D_DrawSprite(&sprite);
    return true;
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
    if (!entry && name && strcmp(name, "SpookyBandit") == 0) {
        static const NtEnemyAtlasSprite spooky = NT_EXTRA_SPOOKY_BANDIT_INIT;
        entry = &spooky;
        sheet = extra_sheet();
    }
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
    case NT_GAME_STATE_EXTRA: frame = entry->extra_frame; count = entry->extra_count; origin_x = entry->extra_origin_x; origin_y = entry->extra_origin_y; break;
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
    else if (state == NT_GAME_STATE_EXTRA && strcmp(entry->name, "SpookyBandit") != 0)
        sheet = extra_sheet(); /* extra_frame indexes the shared sheet, not the area one */
    if (!count || !sheet) return false;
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
            weapon_class_label(wd->ammo_type, g_language != NT_LANGUAGE_ES));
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
