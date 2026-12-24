/* Stage routes, event rooms and debug indicators.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* GameCont/Other_5.gml:68-134: the stage a normal level exit leads to. */
static void next_stage_from(const NtGame *game, int area, int subarea, int max_subarea,
    int *out_area, int *out_subarea, uint32_t *loops)
{
    int target = 1, next_sub = 1;
    if (area >= 100) {
        if (area == 101 || area == 103) {
            target = 3; next_sub = 3; /* Oasis / Mansion -> 3-3 */
        } else if (area == 102) {
            target = 3; next_sub = 1; /* Pizza Sewers -> 3-1 */
        } else if (area == 104) {
            target = 5; next_sub = 1; /* Cursed Caves -> 5-1 */
        } else if (area == 105) {
            target = 5; next_sub = 3; /* Jungle -> 5-3 */
        } else if (area == 106) {
            if (subarea < 3) { target = 106; next_sub = subarea + 1; }
            else { target = 0; next_sub = 1; ++*loops; } /* Adapted: next loop (TODO credits Prioridad B) */
        }
    } else if (area == 0) {
        target = 1; next_sub = 1;
    } else if (subarea < max_subarea) {
        target = area; next_sub = subarea + 1;
    } else if (area < 7) {
        target = area + 1; next_sub = 1;
        /* GameCont/Other_5.gml:110-111: cursed weapon entering Caves (4-1) -> Cursed Crystal Caves (104-1)! */
        if (target == 4 && (game->primary_cursed || game->secondary_cursed))
            target = 104;
    } else {
        target = 0; next_sub = 1; ++*loops;
    }
    *out_area = target;
    *out_subarea = next_sub;
}

void nt_game_resolve_next_stage(NtGame *game, int cur_area, int cur_subarea,
    int max_subarea, uint32_t cur_loops, int *out_area, int *out_subarea, uint32_t *out_loops)
{
    /* 1:1 GameCont/Other_5.gml:30-134 stage & secret-area transition router. */
    int target = 1;
    int next_sub = 1;
    uint32_t next_loops = cur_loops;
    const uint8_t here_sub = (uint8_t)(cur_subarea > 0 ? cur_subarea : 1);
    if (!game || !out_area || !out_subarea || !out_loops) return;
    game->fromcrib = 0u;
    if (cur_area == 107) {
        /* Player/Collision_CarVenusFixed.gml + Other_5: the car leads to the level that was pending. */
        game->secret_portal_area = 0;
        game->fromcrib = 1u;
        *out_area = game->last_area_id >= 0 ? (int)game->last_area_id : 1;
        *out_subarea = game->last_subarea > 0u ? (int)game->last_subarea : 1;
        *out_loops = next_loops;
        return;
    }
    if (game->secret_portal_area >= 100) {
        target = (int)game->secret_portal_area;
        next_sub = 1;
        game->secret_portal_area = 0;
        if (cur_area < 100) {
            game->last_area_id = (int16_t)cur_area;
            game->last_subarea = here_sub;
        }
    } else if (cur_area == 100) {
        /* CrownPickup/Destroy_0.gml:1-3 restores lastarea, then the portal advances past it
           (the Vault is only entered from a x-2 level of a three-subarea area or 7-2). */
        const int back = game->last_area_id >= 0 ? (int)game->last_area_id : 1;
        const int back_sub = game->last_subarea > 0u ? (int)game->last_subarea : 1;
        next_stage_from(game, back, back_sub, (back & 1) ? 3 : 1, &target, &next_sub, &next_loops);
    } else {
        if (cur_area < 100) {
            game->last_area_id = (int16_t)cur_area;
            game->last_subarea = here_sub;
        }
        next_stage_from(game, cur_area, cur_subarea, max_subarea, &target, &next_sub, &next_loops);
    }
    /* GameCont/Other_5.gml:30-43: the Crib sits in front of the pending level.
       The Vault keeps its own return point, so the Crib waits one more exit there. */
    if (game->gocrib && target != 100) {
        game->gocrib = 0u;
        game->last_area_id = (int16_t)target;
        game->last_subarea = (uint8_t)next_sub;
        target = 107;
        next_sub = 1;
    }
    *out_area = target;
    *out_subarea = next_sub;
    *out_loops = next_loops;
}

bool nt_game_leave_crib_by_car(NtGame *game, float car_x, float car_y)
{
    const NtEntity *pl;
    if (!game || game->current_area_id != 107 || game->portal_active) return false;
    pl = nt_game_player(game);
    if (!pl || hypotf(pl->x - car_x, pl->y - car_y) > 44.0f) return false;
    (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, car_x, car_y, false);
    game->portal_active = true;
    game->portal_x = car_x;
    game->portal_y = car_y;
    return true;
}

bool nt_game_debug_event_room_start(NtGame *game, uint8_t event_kind, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    const NtSecretEventDef *ev;
    if (!game) return false;
    event_kind = (uint8_t)(event_kind % (uint8_t)NT_SEVENT_COUNT);
    ev = nt_secret_event_by_kind(event_kind);
    if (!ev) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 3u, 6u);
    game->debug_map_active = 1u;
    game->debug_event_room_active = 1u;
    game->debug_event_kind = event_kind;
    game->debug_event_triggered = 0u;
    game->debug_enemy_name = ev->gml_object;
    game->debug_dummy_x = 0.0f;
    game->debug_dummy_y = 0.0f;
    nt_game_reseed(game, seed);
    return true;
}

bool nt_game_debug_event_trigger(NtGame *game)
{
    const float ex = 10.5f * (float)NT_GAME_TILE_SIZE;
    const float ey = 6.0f * (float)NT_GAME_TILE_SIZE;
    if (!game || !game->debug_event_room_active) return false;
    game->debug_event_triggered = 1u;
    switch ((NtSecretEventKind)game->debug_event_kind) {
    case NT_SEVENT_CAN_OASIS:
        game->can_oasis = 1u;
        (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, ex, ey, 0u);
        break;
    case NT_SEVENT_PIZZA_ENTRANCE:
        nt_game_spawn_explosion_typed(game, ex, ey, NT_EXPLO_NORMAL);
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_CAR_VENUS:
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_PROTO_STATUE:
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, ex, ey, false);
        (void)nt_game_spawn_enemy(game, "CrownGuardian", ex - 24.0f, ey, nt_rng_next(&game->rng));
        (void)nt_game_spawn_enemy(game, "CrownGuardian", ex + 24.0f, ey, nt_rng_next(&game->rng));
        break;
    case NT_SEVENT_ICE_FLOWER:
        ++game->skillpoints;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_VAN_BOARDING:
        (void)nt_game_portal_spawn(game, NT_PORTAL_VAN_SPAWN, ex, ey, false);
        break;
    case NT_SEVENT_VENUZ_TV:
        nt_game_spawn_explosion_typed(game, ex, ey, NT_EXPLO_NORMAL);
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_THRONE_STATUE:
        (void)nt_game_spawn_enemy(game, "Guardian", ex, ey, nt_rng_next(&game->rng));
        break;
    default:
        return false;
    }
    return true;
}

size_t nt_game_format_event_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtSecretEventDef *ev;
    int written;
    if (!game || !out || !out_size) return 0u;
    out[0] = '\0';
    ev = nt_secret_event_by_kind(game->debug_event_kind);
    if (!ev) return 0u;
    written = snprintf(out, out_size, "%s %u/%u [%s] E:%u P:%u",
        english ? ev->name_en : ev->name_es,
        (unsigned)(game->debug_event_kind + 1u), (unsigned)NT_SEVENT_COUNT,
        game->debug_event_triggered ? (english ? "ACTIVE" : "ACTIVO") : "IDLE",
        (unsigned)(nt_game_live_enemies(game) + nt_game_live_bosses(game)),
        (unsigned)nt_game_live_portals(game));
    return written > 0 ? (size_t)written : 0u;
}

size_t nt_game_format_weapon_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtWeaponData *w;
    int written;
    if (!game || !out || !out_size) return 0u;
    out[0] = '\0';
    w = current_weapon(game);
    if (!w) return 0u;
    if (english) {
        written = snprintf(out, out_size, "%s P:%u V:%.0f E:%.0f A:+%u",
            w->name,
            (unsigned)(game->debug_last_shot_proj ? game->debug_last_shot_proj : w->pellets),
            (double)(game->debug_last_shot_speed > 0.0f ? game->debug_last_shot_speed : w->projectile_speed_min),
            (double)game->debug_last_explo_dmg_rad,
            (unsigned)game->debug_last_ammo_gained);
    } else {
        written = snprintf(out, out_size, "%s P:%u V:%.0f E:%.0f M:+%u",
            w->name,
            (unsigned)(game->debug_last_shot_proj ? game->debug_last_shot_proj : w->pellets),
            (double)(game->debug_last_shot_speed > 0.0f ? game->debug_last_shot_speed : w->projectile_speed_min),
            (double)game->debug_last_explo_dmg_rad,
            (unsigned)game->debug_last_ammo_gained);
    }
    return written > 0 ? (size_t)written : 0u;
}

bool nt_game_debug_cell_start(NtGame *game, const char *enemy_name,
    uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    const char *spawn_name = enemy_name;
    bool is_red_car_variant = false;
    bool is_trap_cell = false;
    if (!game || !enemy_name) return false;
    if (strcmp(enemy_name, "SnowBandit") == 0) spawn_name = "Bandit";
    else if (strcmp(enemy_name, "SnowBotRedCar") == 0) { spawn_name = "SnowBotCar"; is_red_car_variant = true; }
    else if (strcmp(enemy_name, "Trap") == 0) is_trap_cell = true;
    if (!is_trap_cell && !enemy_data_named(spawn_name)) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    /* BigMaggot/Alarm_1.gml:7 requires blocked LOS + hp < max_hp to trigger BigMaggotBurrow:
       place a 3-tile interior wall pillar between dummy (col 2) and BigMaggot (col 8). */
    if (!is_trap_cell && strcmp(spawn_name, "BigMaggot") == 0) {
        for (y = 4u; y <= 8u && y + 1u < height; ++y)
            game->debug_tiles[(size_t)y * width + 5u] = NT_TILE_WALL;
    }
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 4u, 2u);
    game->debug_map_active = 1u;
    game->debug_enemy_name = enemy_name;
    /* JungleFly/Alarm_1.gml:7 requires target distance >96 to fire. */
    game->debug_dummy_x = 2.0f * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    game->debug_dummy_y = 6.0f * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    nt_game_reseed(game, seed);
    if (is_trap_cell) return true;
    {
        const bool close_spawn = strcmp(spawn_name, "MeleeBandit") == 0 ||
            strcmp(spawn_name, "JungleAssassin") == 0 ||
            strcmp(spawn_name, "EliteInspector") == 0 ||
            strcmp(spawn_name, "RatkingRage") == 0 ||
            strcmp(spawn_name, "ExploFreak") == 0 ||
            strcmp(spawn_name, "MaggotSpawn") == 0 ||
            strcmp(spawn_name, "Exploder") == 0 ||
            is_mimic_name(spawn_name);
        const bool mid_spawn = strcmp(spawn_name, "SnowBotCar") == 0 ||
            strcmp(spawn_name, "BigMaggot") == 0;
        const bool far_spawn = strcmp(spawn_name, "Sniper") == 0 ||
            strcmp(spawn_name, "JungleFly") == 0 ||
            strcmp(spawn_name, "SnowTank") == 0 ||
            strcmp(spawn_name, "GoldSnowTank") == 0 ||
            strcmp(spawn_name, "Jock") == 0;
        const bool is_prop = strcmp(spawn_name, "Barrel") == 0 ||
            strcmp(spawn_name, "GoldBarrel") == 0 ||
            strcmp(spawn_name, "ToxicBarrel") == 0 ||
            strcmp(spawn_name, "RadChest") == 0 ||
            strcmp(spawn_name, "RadChestBig") == 0 ||
            strcmp(spawn_name, "RadMaggotChest") == 0 ||
            strcmp(spawn_name, "SnowMan") == 0 ||
            strcmp(spawn_name, "WaterMine") == 0;
        const float spawn_col = close_spawn ? 3.2f : (mid_spawn ? 8.0f : (far_spawn ? 12.0f : 6.0f));
        const bool ok = spawn_enemy_with_flags(game, spawn_name,
            spawn_col * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            game->debug_dummy_y, seed, NT_SPAWN_FLAG_NO_KILL_CREDIT |
            (is_prop ? NT_SPAWN_FLAG_PROP : 0u));
        if (ok && (is_red_car_variant || is_mimic_name(spawn_name) || strcmp(spawn_name, "DogGuardian") == 0)) {
            size_t i;
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game->enemy_used[i] && game->enemy_storage[i].active &&
                    game->enemy_storage[i].source &&
                    strcmp(game->enemy_storage[i].source->name, spawn_name) == 0) {
                    if (is_red_car_variant) game->enemy_storage[i].variant = 1u;
                    else game->enemy_storage[i].alarm_ticks = 15u;
                    break;
                }
        }
        return ok;
    }
}

bool nt_game_debug_cell_status(const NtGame *game, NtDebugCellStatus *out)
{
    size_t i;
    uint16_t hostile_proj = 0u;
    if (!game || !out || !game->debug_map_active) return false;
    memset(out, 0, sizeof(*out));
    out->enemy_name = game->debug_enemy_name ? game->debug_enemy_name : "";
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (!game->projectile_used[i]) continue;
        if (game->projectile_storage[i].hostile != 0u) ++hostile_proj;
    }
    out->hostile_projectiles = hostile_proj;
    if (strcmp(out->enemy_name, "Trap") == 0) {
        out->active = 1u;
        out->state_name = hostile_proj > 0u ? "FIRE" : "TRAP";
        return true;
    }
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        const NtEntity *ent;
        const char *ename;
        if (!game->enemy_used[i] || !en->active || en->dead || !en->source) continue;
        ent = nt_entity_get_const(&game->entities, en->entity);
        ename = en->source->name;
        out->active = 1u;
        out->alarm1_ticks = en->alarm_ticks;
        out->alarm2_ticks = en->alarm2_ticks;
        out->hp = ent ? ent->hp : 0;
        out->max_hp = (int16_t)en->max_hp;
        if (strcmp(ename, "BigMaggot") == 0 && en->flight_phase == 1u)
            out->state_name = "BURROW";
        else if (strcmp(ename, "BigMaggot") == 0 && en->flight_phase == 2u)
            out->state_name = "UNDER";
        else if (strcmp(ename, "BigMaggot") == 0 && en->flight_phase == 3u)
            out->state_name = "APPEAR";
        else if (en->flight_phase > 0u)
            out->state_name = "FLY";
        else if (en->roll_ticks > 0u)
            out->state_name = "ROLL";
        else if (en->hurt_ticks > 0u)
            out->state_name = "HURT";
        else if (en->animation_state == NT_GAME_STATE_TELL)
            out->state_name = "TELL";
        else if (en->animation_state == NT_GAME_STATE_FIRE)
            out->state_name = "FIRE";
        else if (en->animation_state == NT_GAME_STATE_WALK || en->walk_ticks > 0u)
            out->state_name = "WALK";
        else if (en->animation_state == NT_GAME_STATE_DEAD)
            out->state_name = "HIDE";
        else
            out->state_name = "IDLE";
        return true;
    }
    out->state_name = "DEAD";
    return true;
}

size_t nt_game_format_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    NtDebugCellStatus st;
    int written;
    if (!out || !out_size) return 0u;
    out[0] = '\0';
    if (!nt_game_debug_cell_status(game, &st)) return 0u;
    if (english) {
        written = snprintf(out, out_size, "St:%s A1:%u A2:%u Proj:%u",
            st.state_name, (unsigned)st.alarm1_ticks,
            (unsigned)st.alarm2_ticks, (unsigned)st.hostile_projectiles);
    } else {
        written = snprintf(out, out_size, "Est:%s A1:%u A2:%u Proy:%u",
            st.state_name, (unsigned)st.alarm1_ticks,
            (unsigned)st.alarm2_ticks, (unsigned)st.hostile_projectiles);
    }
    return written > 0 ? (size_t)written : 0u;
}

void nt_game_reseed(NtGame *game, uint32_t seed)
{
    if (game) nt_rng_seed(&game->rng, seed);
}

/* Tangle/Create_0.gml sound and TangleSeed/Destroy_0.gml (Trapper: five more tangles). */
static void snare_bloom(NtGame *game, const NtGameSnare *origin)
{
    const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
    const bool trapper = nt_game_has_ultra(game, NT_RACE_PLANT, 1u);
    const float cx = origin->x, cy = origin->y;
    const float base = trapper ? rng_range(&game->rng, 0.0f, 360.0f) : 0.0f;
    unsigned n;
    size_t i;
    emit_sfx(game, trapper ? (tb ? NT_SND_sndPlantSnareTrapperTB : NT_SND_sndPlantSnareTrapper)
                           : (tb ? NT_SND_sndPlantSnareTB : NT_SND_sndPlantSnare), NT_SFX_PLAY);
    for (n = 0u; trapper && n < 5u; ++n) {
        const float a = (base + 72.0f * (float)n) * NT_PI / 180.0f;
        const unsigned reach = 26u + nt_rng_bounded(&game->rng, 9u);
        float x = cx, y = cy;
        unsigned d;
        for (d = 0u; d < reach && !blocked(game, x + cosf(a), y - sinf(a)); ++d) {
            x += cosf(a); y -= sinf(a);
        }
        for (i = 0; i < NT_GAME_SNARE_CAPACITY; ++i) {
            NtGameSnare *sn = &game->snares[i];
            if (sn->active) continue;
            memset(sn, 0, sizeof(*sn));
            sn->x = x; sn->y = y;
            sn->active = 1u;
            sn->bloomed = 1u;
            break;
        }
    }
}

/* WaterMine/Destroy_0.gml: the death sound now, WaterMineExplode's blast nine frames at 0.4 later. */
void nt_game_water_mine(NtGame *game, float x, float y)
{
    size_t i;
    if (!game) return;
    emit_sfx(game, NT_SND_sndOasisDeath, NT_SFX_PLAY);
    for (i = 0u; i < sizeof(game->mines) / sizeof(game->mines[0]); ++i)
        if (!game->mines[i].ticks) {
            game->mines[i].x = x; game->mines[i].y = y; game->mines[i].ticks = 23u;
            return;
        }
}

/* WaterMineExplode/Step_0.gml: an Explosion and 16 EnemyBullet3 of no team. */
static void update_water_mines(NtGame *game)
{
    size_t i;
    for (i = 0u; i < sizeof(game->mines) / sizeof(game->mines[0]); ++i) {
        const float x = game->mines[i].x, y = game->mines[i].y;
        float angle;
        unsigned shot;
        if (!game->mines[i].ticks || --game->mines[i].ticks) continue;
        nt_game_spawn_explosion_typed(game, x, y - 8.0f, NT_EXPLO_NORMAL);
        angle = rng_range(&game->rng, 0.0f, 360.0f);
        game->acting_source = "WaterMine";
        for (shot = 0u; shot < 16u; ++shot)
            (void)queue_hostile_projectile(game, x, y - 12.0f,
                angle + (float)shot * 22.5f, rng_range(&game->rng, 5.0f, 12.0f), 1.0f, 8u);
        game->acting_source = NULL;
        emit_sfx(game, NT_SND_sndOasisExplosion, NT_SFX_PLAY);
    }
}

/* Ally/Create_0.gml: a hitme on the player's side, so hostile shots hurt it. */
static void ally_take_hits(NtGame *game, NtGameAlly *al)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY && al->hp > 0; ++i) {
        const NtGameProjectile *p = &game->projectile_storage[i];
        const bool slash = game->projectile_pool.used[i] && p->hostile == 7u;
        if (!game->projectile_pool.used[i] || !p->hostile || p->damage <= 0.0f) continue;
        if (p->hostile == 16u || p->hostile == 19u || p->hostile == 26u) continue; /* beams, nades, missiles */
        if (fabsf(p->x - al->x) > (slash ? 16.0f : 8.0f) || fabsf(p->y - al->y) > (slash ? 16.0f : 8.0f)) continue;
        if (slash && al->hurt_ticks) continue;
        al->hurt_ticks = 0u; /* each bullet hits */
        ally_hurt(game, al, p->damage);
        if (!slash) release_projectile(game, i, PROJECTILE_DESTROY_HIT);
    }
}

static void update_ability_entities(NtGame *game)
{
    const NtEntity *player = nt_game_player(game);
    size_t i, j;
    if (!game || !player) return;
    update_water_mines(game);
    /* 1. Plant TangleSeed -> Tangle (scrPowers.gml:116-131, Tangle/Collision_enemy.gml) */
    for (i = 0; i < NT_GAME_SNARE_CAPACITY; ++i) {
        NtGameSnare *sn = &game->snares[i];
        if (!sn->active) continue;
        sn->image_index += 0.4f;
        if (!sn->bloomed) {
            const float nx = sn->x + sn->vx, ny = sn->y + sn->vy;
            bool hit_enemy = false;
            for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j) {
                const NtGameEnemy *en = &game->enemy_storage[j];
                const NtEntity *ee;
                if (!game->enemy_used[j] || !en->active || en->dead) continue;
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (ee && hypotf(ee->x - nx, ee->y - ny) <= 16.0f) { hit_enemy = true; break; }
            }
            if (blocked(game, nx, ny) || hit_enemy) {
                sn->vx = sn->vy = 0.0f;
                sn->bloomed = 1u;
                sn->image_index = 0.0f;
                snare_bloom(game, sn);
            } else {
                sn->x = nx; sn->y = ny; /* TangleSeed has no friction */
            }
        } else {
            for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j) {
                NtGameEnemy *en = &game->enemy_storage[j];
                NtEntity *ee;
                if (!game->enemy_used[j] || !en->active || en->dead) continue;
                ee = nt_entity_get(&game->entities, en->entity);
                if (ee && hypotf(ee->x - sn->x, ee->y - sn->y) <= 24.0f) {
                    ee->vx *= 0.1f; ee->vy *= 0.1f; /* Tangle/Collision_enemy.gml: 10% movement */
                    /* Plant Throne Butt (Tangle/Collision_enemy.gml:13): execute snared enemies <= 33% HP! */
                    if (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) &&
                        ee->hp > 0 && (float)ee->hp <= en->max_hp * 0.33f) {
                        spawn_weapon_fx(game, 35u, ee->x, ee->y, 0.0f, 0.0f, 0.0f, 15u); /* sprTangleKill */
                        (void)nt_game_damage_enemy(game, en->entity, 999.0f, 0.0f, 0.0f);
                    }
                }
            }
        }
    }
    /* 2. Rebel Allies (Ally/Step_0.gml, Alarm_1.gml, Alarm_2.gml, Destroy_0.gml) */
    for (i = 0; i < NT_GAME_ALLY_CAPACITY; ++i) {
        NtGameAlly *al = &game->allies[i];
        const NtEntity *target = NULL;
        float best_d2 = 240.0f * 240.0f;
        const NtEntity *host_player = nt_game_player(game);
        if (!al->active) continue;
        /* co-op: each ally follows the player who summoned it (the host's if that one is gone) */
        if (al->owner && game->active_player_count > 1u) {
            player = nt_entity_get_const(&game->entities, game->partner.player);
            if (!player || player->hp <= 0) player = host_player;
        } else player = host_player;
        if (!player) continue;
        al->image_index += 0.4f;
        al->moving = 0u;
        if (al->hurt_ticks > 0u) --al->hurt_ticks;
        if (al->voice_ticks && !--al->voice_ticks)
            emit_sfx(game, al->voice ? NT_SND_sndGuardBob : NT_SND_sndGuardWeave, NT_SFX_PLAY);
        if (al->appear_ticks > 0u) { --al->appear_ticks; continue; }
        ally_take_hits(game, al);
        /* Ally/Step_0.gml: with a Portal open, alarm[2] stays at 1, one HP a tick until it dies. */
        if (al->decay_ticks > 0u && !game->portal_active && al->hp > 0) {
            --al->decay_ticks;
        } else {
            /* Ally/Alarm_2.gml:1-4: hp--, AllyDamage bleed FX, alarm[2] = 30 */
            al->decay_ticks = 30u;
            if (al->hp > 0) --al->hp;
            spawn_weapon_fx(game, 34u, al->x, al->y, 0.0f, 0.0f, 0.0f, 10u); /* sprAllyDamage */
            if (al->hp <= 0) emit_sfx(game, NT_SND_sndAllyDead, NT_SFX_PLAY);
        }
        if (al->hp <= 0) {
                /* Ally/Destroy_0.gml:2-20,36: 14 radial AllyBullets (spd=4), 5 Rads, sprAllyDead corpse! */
                unsigned bi;
                const float base_a = rng_range(&game->rng, 0.0f, 360.0f);
                for (bi = 0u; bi < 14u; ++bi) {
                    void *slot = NULL;
                    NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
                    NtGameProjectile *pr = (NtGameProjectile *)slot;
                    if (ph.index != UINT16_MAX && pr) {
                        const float rad = (base_a + (float)bi * (360.0f / 14.0f)) * NT_PI / 180.0f;
                        memset(pr, 0, sizeof(*pr));
                        pr->x = al->x; pr->y = al->y;
                        pr->vx = cosf(rad) * 4.0f;
                        pr->vy = -sinf(rad) * 4.0f;
                        pr->angle_degrees = rad * 180.0f / NT_PI;
                        pr->damage = 3.0f;
                        pr->knockback = 1.0f;
                        pr->special_kind = 24u; /* AllyBullet (non-explosive!) */
                        pr->lifetime_ticks = 45u;
                    }
                }
                (void)nt_game_spawn_rads(game, al->x, al->y, 5u);
                {
                    NtGameCorpse *cp = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
                    if (cp) {
                        memset(cp, 0, sizeof(*cp));
                        cp->x = al->x; cp->y = al->y;
                        cp->name = "AllyDead";
                        cp->frame_count = 6u;
                        cp->active = 1u;
                    }
                }
                al->active = 0u;
                continue;
        }
        for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j) {
            const NtGameEnemy *en = &game->enemy_storage[j];
            const NtEntity *ee;
            float d2;
            if (!game->enemy_used[j] || !en->active || en->dead || en->is_prop) continue;
            ee = nt_entity_get_const(&game->entities, en->entity);
            if (!ee) continue;
            d2 = (ee->x - al->x) * (ee->x - al->x) + (ee->y - al->y) * (ee->y - al->y);
            if (d2 < best_d2) { best_d2 = d2; target = ee; }
        }
        if (al->fire_cd > 0u) {
            --al->fire_cd;
        } else {
            /* alarm[1]: shoot with line of sight, otherwise wander. */
            const float to_owner = atan2f(-(player->y - al->y), player->x - al->x) * 180.0f / NT_PI;
            float push = -1000.0f;
            al->fire_cd = (uint16_t)(10u + nt_rng_bounded(&game->rng, 5u));
            if (target && !enemy_line_blocked(game, al->x, al->y, target->x, target->y)) {
                const float aim = atan2f(-(target->y - al->y), target->x - al->x) * 180.0f / NT_PI;
                al->gun_angle = aim;
                if (nt_rng_bounded(&game->rng, 10u) < 9u) {
                    void *slot = NULL;
                    NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
                    NtGameProjectile *pr = (NtGameProjectile *)slot;
                    if (ph.index != UINT16_MAX && pr) {
                        const float ang = aim + rng_range(&game->rng, -10.0f, 10.0f);
                        const float rad = ang * NT_PI / 180.0f;
                        memset(pr, 0, sizeof(*pr));
                        pr->x = al->x; pr->y = al->y;
                        pr->vx = cosf(rad) * 6.0f;
                        pr->vy = -sinf(rad) * 6.0f;
                        pr->angle_degrees = ang;
                        pr->damage = 3.0f; /* AllyBullet/Create_0.gml:5 */
                        pr->knockback = 1.0f;
                        pr->special_kind = 24u;
                        pr->lifetime_ticks = 60u;
                    }
                    al->fire_cd = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 5u : 8u;
                    emit_sfx(game, NT_SND_sndEnemyFire, NT_SFX_PLAY);
                } else {
                    al->walk_dir = aim + rng_range(&game->rng, -90.0f, 90.0f);
                    al->walk_ticks = (uint16_t)(10u + nt_rng_bounded(&game->rng, 10u));
                    push = to_owner;
                }
            } else if (target && nt_rng_bounded(&game->rng, 4u) < 3u) {
                al->walk_dir = rng_range(&game->rng, 0.0f, 360.0f);
                al->walk_ticks = (uint16_t)(10u + nt_rng_bounded(&game->rng, 10u));
                al->fire_cd = (uint16_t)(al->walk_ticks + 2u);
                al->gun_angle = al->walk_dir;
                push = to_owner;
            } else if (!target && nt_rng_bounded(&game->rng, 10u) < 1u) {
                al->walk_dir = rng_range(&game->rng, 0.0f, 360.0f);
                al->walk_ticks = (uint16_t)(20u + nt_rng_bounded(&game->rng, 10u));
                al->fire_cd = (uint16_t)(al->walk_ticks + 5u);
                al->gun_angle = al->walk_dir;
            }
            if (push > -999.0f) {
                al->vx += cosf(push * NT_PI / 180.0f) * 1.8f;
                al->vy -= sinf(push * NT_PI / 180.0f) * 1.8f;
            }
        }
        if (al->walk_ticks > 0u) {
            --al->walk_ticks;
            al->vx += cosf(al->walk_dir * NT_PI / 180.0f) * 0.8f;
            al->vy -= sinf(al->walk_dir * NT_PI / 180.0f) * 0.8f;
        }
        {
            const float dx = player->x - al->x, dy = player->y - al->y;
            const float d = hypotf(dx, dy);
            float spd = hypotf(al->vx, al->vy);
            float mx_al = 0.0f, my_al = 0.0f;
            if (spd > 4.5f) { al->vx *= 4.5f / spd; al->vy *= 4.5f / spd; spd = 4.5f; }
            if (spd > 0.4f) {
                al->vx *= (spd - 0.4f) / spd; al->vy *= (spd - 0.4f) / spd; /* friction 0.4 */
                mx_al = al->vx; my_al = al->vy;
            } else {
                al->vx = al->vy = 0.0f;
            }
            if (d > 52.0f) { mx_al += dx / d; my_al += dy / d; } /* mp_potential_step toward Rebel */
            if (mx_al != 0.0f && !blocked(game, al->x + mx_al, al->y)) { al->x += mx_al; al->moving = 1u; }
            if (my_al != 0.0f && !blocked(game, al->x, al->y + my_al)) { al->y += my_al; al->moving = 1u; }
        }
    }
    /* 3. Rogue Portal Strike (PortalStrike/Alarm_0.gml:1-35: 5 sequential explosions, CAN hurt Rogue!) */
    for (i = 0; i < NT_GAME_STRIKE_CAPACITY; ++i) {
        NtGameStrike *st = &game->strikes[i];
        if (!st->active || st->aiming) continue;
        if (st->timer > 0u) {
            --st->timer;
            continue;
        }
        nt_game_spawn_explosion_typed(game, st->x, st->y,
            nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? NT_EXPLO_ROGUE_STRIKE_TB : NT_EXPLO_ROGUE_STRIKE);
        --st->remaining;
        if (st->remaining == 0u) {
            st->active = 0u;
        } else {
            const float rad = st->dir_deg * NT_PI / 180.0f;
            st->x += cosf(rad) * 28.0f;
            st->y -= sinf(rad) * 28.0f;
            st->timer = 1u; /* alarm[0] = 2 */
        }
    }
    /* 4. HorrorBullet (special_kind==25) destroys hostile typ==1 projectiles on contact */
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *hb;
        if (!game->projectile_used[i]) continue;
        hb = &game->projectile_storage[i];
        if (hb->hostile || hb->special_kind != 25u) continue;
        for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
            const NtGameProjectile *ep;
            if (!game->projectile_used[j]) continue;
            ep = &game->projectile_storage[j];
            if (!ep->hostile || ep->area_effect) continue;
            if (hypotf(ep->x - hb->x, ep->y - hb->y) <= 12.0f)
                nt_game_destroy_projectile(game, j);
        }
    }
}

/* Hito 12: one player's state swapped in and out of the NtGame fields. */
void nt_player_slot_save(const NtGame *game, NtPlayerSlot *slot)
{
    slot->player = game->player;
    slot->state = game->players[0];
    {
        NtGame *seats = (NtGame *)game;
        const unsigned seat = slot == &game->partner ? 1u : 0u;
        seats->seat_race[seat] = game->players[0].race_id;
        seats->seat_ultra[seat] = game->players[0].ultra_id_hook;
    }
    memcpy(slot->fx, game->player_fx, sizeof(slot->fx));
    memcpy(slot->bursts, game->weapon_bursts, sizeof(slot->bursts));
    slot->player_max_hp = game->player_max_hp;
    slot->player_last_hp = game->player_last_hp;
    slot->player_melee_flip = game->player_melee_flip;
    slot->player_invulnerability_ticks = game->player_invulnerability_ticks;
    slot->player_death_animation_ticks = game->player_death_animation_ticks;
    slot->aim_degrees = game->aim_degrees;
    slot->weapon_recoil = game->weapon_recoil;
    slot->secondary_recoil = game->secondary_recoil;
    slot->player_image_index = game->player_image_index;
    slot->player_animation_state = game->player_animation_state;
    slot->player_race_id = game->player_race_id;
    memcpy(slot->ammo, game->ammo, sizeof(slot->ammo));
    slot->reload_frames = game->reload_frames;
    slot->secondary_reload_frames = game->secondary_reload_frames;
    slot->secondary_weapon_id = game->secondary_weapon_id;
    slot->primary_cursed = game->primary_cursed;
    slot->secondary_cursed = game->secondary_cursed;
    slot->weapon_index = game->weapon_index;
    slot->input = game->input;
    slot->hammerhead_charges = game->hammerhead_charges;
    slot->strong_spirit_ready = game->strong_spirit_ready;
    slot->strong_spirit_can_refill = game->strong_spirit_can_refill;
    slot->bloodlust_kills = game->bloodlust_kills;
    slot->strong_spirit_anim = game->strong_spirit_anim;
    slot->strong_spirit_index = game->strong_spirit_index;
    slot->hammerhead_hold = game->hammerhead_hold;
    slot->skeleton_streak = game->skeleton_streak;
}

void nt_player_slot_load(NtGame *game, const NtPlayerSlot *slot)
{
    game->player = slot->player;
    game->players[0] = slot->state;
    memcpy(game->player_fx, slot->fx, sizeof(slot->fx));
    memcpy(game->weapon_bursts, slot->bursts, sizeof(slot->bursts));
    game->player_max_hp = slot->player_max_hp;
    game->player_last_hp = slot->player_last_hp;
    game->player_melee_flip = slot->player_melee_flip;
    game->player_invulnerability_ticks = slot->player_invulnerability_ticks;
    game->player_death_animation_ticks = slot->player_death_animation_ticks;
    game->aim_degrees = slot->aim_degrees;
    game->weapon_recoil = slot->weapon_recoil;
    game->secondary_recoil = slot->secondary_recoil;
    game->player_image_index = slot->player_image_index;
    game->player_animation_state = slot->player_animation_state;
    game->player_race_id = slot->player_race_id;
    memcpy(game->ammo, slot->ammo, sizeof(slot->ammo));
    game->reload_frames = slot->reload_frames;
    game->secondary_reload_frames = slot->secondary_reload_frames;
    game->secondary_weapon_id = slot->secondary_weapon_id;
    game->primary_cursed = slot->primary_cursed;
    game->secondary_cursed = slot->secondary_cursed;
    game->weapon_index = slot->weapon_index;
    game->input = slot->input;
    game->hammerhead_charges = slot->hammerhead_charges;
    game->strong_spirit_ready = slot->strong_spirit_ready;
    game->strong_spirit_can_refill = slot->strong_spirit_can_refill;
    game->bloodlust_kills = slot->bloodlust_kills;
    game->strong_spirit_anim = slot->strong_spirit_anim;
    game->strong_spirit_index = slot->strong_spirit_index;
    game->hammerhead_hold = slot->hammerhead_hold;
    game->skeleton_streak = slot->skeleton_streak;
}

static bool partner_alive(const NtGame *game)
{
    const NtEntity *b = nt_entity_get_const(&game->entities, game->partner.player);
    return b && b->hp > 0;
}
