/* Draw queue: what the core asks the platform to draw.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static uint8_t draw_layer(const NtGame *game, NtGameDrawKind kind, const char *name,
    NtGameDrawState state)
{
    if (kind == NT_GAME_DRAW_THRONE2_PROP && name && strcmp(name, "Pipes") == 0)
        return LAYER_PLANT; /* 5 */
    if (kind == NT_GAME_DRAW_THRONE2_PROP && name &&
        (strcmp(name, "Dead") == 0 || strcmp(name, "CampfireOff") == 0))
        return LAYER_DEBRIS; /* the dead mutants lie on the floor, under the player */
    if (kind == NT_GAME_DRAW_BOSS && name && strcmp(name, "Nothing") == 0 &&
        (unsigned)state % 20u == 4u)
        return LAYER_DEBRIS; /* NothingDeath leaves the wreck under the player */
    if (kind == NT_GAME_DRAW_BOSS && name && strcmp(name, "Nothing") == 0)
        return LAYER_FX; /* depth 0: the player (-2) walks over the Throne; its beam is a later pass */
    if (kind == NT_GAME_DRAW_THRONE2_PROP && name && strcmp(name, "IceFlower") == 0)
        return LAYER_GROUND;
    switch (kind) {
    case NT_GAME_DRAW_TANGLE: case NT_GAME_DRAW_TANGLE_SEED:
        return LAYER_PLANT; /* 4 */
    case NT_GAME_DRAW_CORPSE: case NT_GAME_DRAW_CHEST_OPEN: case NT_GAME_DRAW_SHELL:
    case NT_GAME_DRAW_HEAVY_SHELL: case NT_GAME_DRAW_SHOT_SHELL: case NT_GAME_DRAW_FEATHER:
    case NT_GAME_DRAW_DEFLECT: case NT_GAME_DRAW_MONEY_FX:
        return LAYER_DEBRIS; /* 1 */
    case NT_GAME_DRAW_RAD: case NT_GAME_DRAW_BIG_RAD: case NT_GAME_DRAW_CHEST:
    case NT_GAME_DRAW_PICKUP: case NT_GAME_DRAW_ROGUE_AMMO: case NT_GAME_DRAW_PICKUP_FADE:
    case NT_GAME_DRAW_BULLET: case NT_GAME_DRAW_PELLET: case NT_GAME_DRAW_BOLT:
    case NT_GAME_DRAW_GRENADE: case NT_GAME_DRAW_PLASMA: case NT_GAME_DRAW_SLASH:
    case NT_GAME_DRAW_HEAVY_SLASH: case NT_GAME_DRAW_HORROR_BULLET: case NT_GAME_DRAW_BOLT_TRAIL:
    case NT_GAME_DRAW_PLASMA_TRAIL: case NT_GAME_DRAW_ZAP: case NT_GAME_DRAW_PLAYER_LASER_BEAM:
        return LAYER_GROUND; /* 0 */
    case NT_GAME_DRAW_PLAYER_PROJ: /* BouncerBullet and Flame sit with the enemies, -2 */
        return name && (strstr(name, "Bouncer") || strstr(name, "Flame")) ?
            LAYER_ACTORS : LAYER_GROUND;
    case NT_GAME_DRAW_DUST: case NT_GAME_DRAW_SMOKE: case NT_GAME_DRAW_MELEE_HIT_WALL:
    case NT_GAME_DRAW_BULLET_HIT: case NT_GAME_DRAW_IMPACT: case NT_GAME_DRAW_GROUND_FLAME:
    case NT_GAME_DRAW_CHEST_FX_OPEN: case NT_GAME_DRAW_CROWN:
        return LAYER_FX; /* -1 */
    case NT_GAME_DRAW_NOTHING2_APPEAR:
        return LAYER_TOP; /* the huge Throne II rises above the wall tops */
    case NT_GAME_DRAW_PORTAL:
        return LAYER_PORTAL; /* -3 */
    case NT_GAME_DRAW_PLAYER: case NT_GAME_DRAW_PLAYER_BUBBLE: case NT_GAME_DRAW_PARTNER:
        /* Portal/Collision_Player: depth = portal depth - 1. */
        return game->portal_entering ? LAYER_PORTAL : LAYER_ACTORS;
    case NT_GAME_DRAW_LEVEL_UP: case NT_GAME_DRAW_BLOOD_STREAK: case NT_GAME_DRAW_ACID_STREAK:
    case NT_GAME_DRAW_ROBOT_EAT: case NT_GAME_DRAW_ALLY_DAMAGE:
        return LAYER_OVER; /* -4 */
    case NT_GAME_DRAW_ENEMY_EXPLOSION: case NT_GAME_DRAW_SMALL_EXPLOSION:
    case NT_GAME_DRAW_GREEN_EXPLOSION: case NT_GAME_DRAW_MEAT_EXPLOSION:
    case NT_GAME_DRAW_POPO_EXPLOSION: case NT_GAME_DRAW_ROGUE_EXPLOSION:
    case NT_GAME_DRAW_PLASMA_IMPACT: case NT_GAME_DRAW_CRYSTAL_SHIELD:
        return LAYER_BLAST; /* -5 */
    case NT_GAME_DRAW_ROGUE_STRIKE:
        return LAYER_STRIKE; /* -7 */
    default:
        return LAYER_ACTORS; /* -2 */
    }
}

static void draw_enqueue(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    DrawQueue *q = (DrawQueue *)user;
    DrawCmd *c;
    if (q->count >= DRAW_QUEUE_CAPACITY) {
        q->draw(q->user, kind, name, state, x, y, angle, image_index);
        return;
    }
    c = &draw_queue[q->count++];
    c->kind = (uint16_t)kind; c->name = name; c->state = (int16_t)state;
    c->x = x; c->y = y; c->angle = angle; c->image_index = image_index;
    c->layer = g_draw_layer_force ? (uint8_t)(g_draw_layer_force - 1u) : draw_layer(q->game, kind, name, state);
}

void nt_game_draw(const NtGame *game, NtGameDrawFn draw, void *user)
{
    DrawQueue q = { game, draw, user, 0u };
    unsigned layer;
    size_t i;
    if (!game || !draw) return;
    game_draw_emit(game, draw_enqueue, &q);
    for (layer = 0u; layer < LAYER_TOP; ++layer)
        for (i = 0u; i < q.count; ++i) {
            const DrawCmd *c = &draw_queue[i];
            if (c->layer == layer)
                draw(user, (NtGameDrawKind)c->kind, c->name, (NtGameDrawState)c->state,
                    c->x, c->y, c->angle, c->image_index);
        }
}

/* Second pass, after the wall tops: only what draw_enqueue sent to LAYER_TOP. */
void nt_game_draw_overlay(const NtGame *game, NtGameDrawFn draw, void *user)
{
    DrawQueue q = { game, draw, user, 0u };
    size_t i;
    if (!game || !draw) return;
    game_draw_emit(game, draw_enqueue, &q);
    for (i = 0u; i < q.count; ++i) {
        const DrawCmd *c = &draw_queue[i];
        if (c->layer == LAYER_TOP)
            draw(user, (NtGameDrawKind)c->kind, c->name, (NtGameDrawState)c->state,
                c->x, c->y, c->angle, c->image_index);
    }
}

static void game_draw_emit(const NtGame *game, NtGameDrawFn draw, void *user)
{
    DrawDispatch dispatch;
    size_t i;
    const NtEntity *player;
    if (!game || !draw) return;
    /* IceFlower is depth 0: above the corpses, below the actors. */
    if (game->ice_flower_active)
        draw(user, NT_GAME_DRAW_THRONE2_PROP, "IceFlower", NT_GAME_STATE_IDLE,
            game->ice_flower_x, game->ice_flower_y, 0.0f, 0.0f);
    /* Draw corpses (Corpse depth=1) and opened/closed chests BEFORE player and living enemies! */
    for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i) {
        const NtGameCorpse *corpse = &game->corpse_storage[i];
        if (corpse->active) draw(user, NT_GAME_DRAW_CORPSE, corpse->name,
            NT_GAME_STATE_DEAD, corpse->x, corpse->y, corpse->still == 2u ? 180.0f : 0.0f,
            corpse->animation_done ? 999.0f : corpse->image_index);
    }
    for (i = 0; i < game->opened_chest_count && i < NT_GAME_OPENED_CHEST_CAPACITY; ++i) {
        const NtGameOpenedChest *oc = &game->opened_chests[i];
        if (oc->active)
            draw(user, NT_GAME_DRAW_CHEST_OPEN, chest_open_name(oc->type),
                NT_GAME_STATE_IDLE, oc->x, oc->y, 0.0f, oc->image_index);
    }
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i) {
        const NtGameRad *r = &game->rad_storage[i];
        if (!game->rad_used[i] || !r->active || !r->visible) continue;
        draw(user, r->value >= 10u ? NT_GAME_DRAW_BIG_RAD : NT_GAME_DRAW_RAD,
            r->value >= 10u ? "BigRad" : "Rad", NT_GAME_STATE_IDLE,
            r->x, r->y, r->angle_degrees, r->image_index);
    }
    if (game->level_up_fx_ticks > 0u) {
        const NtEntity *pl = nt_game_player(game);
        /* LevelUp/Create_0 + Alarm_0: eight frames at 0.4, a 60-tick hold, then the other eight. */
        const unsigned t = NT_LEVEL_UP_TICKS - game->level_up_fx_ticks;
        const unsigned moving = t < 20u ? t : (t < 80u ? 20u : t - 60u);
        if (pl) draw(user, NT_GAME_DRAW_LEVEL_UP, "LevelUp", NT_GAME_STATE_IDLE,
            pl->x, pl->y - 8.0f, 0.0f, (float)moving * 0.4f); /* sprite origin is (32, 40) */
    }
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        if (is_chest_pickup(p->type)) {
            if (p->active) draw(user, NT_GAME_DRAW_CHEST, chest_closed_name(p->type),
                NT_GAME_STATE_IDLE, p->x, p->y, 0.0f, p->image_index);
        }
    }
    dispatch.game = game; dispatch.draw = draw; dispatch.user = user;
    /* Money feathers are drawn behind Y.V. */
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        const NtGameShell *shell = &game->decor_storage[i];
        if (shell->bullet_hit == 32u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_MONEY_FX, "Money", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
    }
    nt_entity_draw_all((NtEntityWorld *)&game->entities, &dispatch);
    /* BecomeNothing/Create_0: NothingPipes stay on the floor, depth 5. */
    for (i = 0; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *bs = &game->boss_storage[i];
        if (game->boss_used[i] && bs->boss_id == NT_BOSS_NOTHING && (bs->phase >= 2u || bs->dead))
            draw(user, NT_GAME_DRAW_THRONE2_PROP, "Pipes", NT_GAME_STATE_IDLE,
                bs->x, bs->y, 0.0f, 0.0f);
    }
    /* Hito 10 Etapa C: Bosses and Van are ALWAYS drawn regardless of distance (never culled). */
    for (i = 0; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *bs = &game->boss_storage[i];
        const NtBossData *bd;
        if (!game->boss_used[i] || !bs->active) continue;
        bd = nt_boss_by_id(bs->boss_id);
        if (!bd) continue;
        /* Pass anim_slot directly in state + facing in angle; draw boss weapon for Big Bandit / Lil' Hunter! */
        const float kick = bs->boss_id == NT_BOSS_LIL_HUNTER ? (float)bs->charge :
            (bs->boss_id == NT_BOSS_BANDIT ? (float)bs->wkick : 0.0f);
        const float gx = bs->x - cosf(bs->aim_deg * NT_PI / 180.0f) * kick;
        const float gy = bs->y + bs->z + sinf(bs->aim_deg * NT_PI / 180.0f) * kick;
        const bool gun = !bs->dead && (bs->boss_id == NT_BOSS_BANDIT || bs->boss_id == NT_BOSS_LIL_HUNTER);
        const bool behind = bs->boss_id == NT_BOSS_LIL_HUNTER && sinf(bs->aim_deg * NT_PI / 180.0f) >= 0.0f;
        g_draw_layer_force = (bs->boss_id == NT_BOSS_HYPER_CRYSTAL || bs->boss_id == NT_BOSS_NOTHING2 ||
            (bs->boss_id == NT_BOSS_LIL_HUNTER && bs->z < -4.0f)) ? (uint8_t)(LAYER_TOP + 1u) : 0u;
        if (gun && behind)
            draw(user, NT_GAME_DRAW_BOSS_GUN, bd->gml_name, NT_GAME_STATE_IDLE,
                gx, gy, bs->aim_deg, bs->facing_right ? 1.0f : -1.0f);
        draw(user, NT_GAME_DRAW_BOSS, bd->gml_name, (NtGameDrawState)bs->anim_slot,
            bs->x, bs->y + bs->z, bs->anim_slot == 30u ? bs->move_dir - 90.0f :
            (bs->facing_right ? 0.0f : 180.0f), bs->image_index);
        if (gun && !behind) {
            draw(user, NT_GAME_DRAW_BOSS_GUN, bd->gml_name, NT_GAME_STATE_IDLE,
                gx, gy, bs->aim_deg, bs->facing_right ? 1.0f : -1.0f);
        }
        g_draw_layer_force = 0u;
    }
    /* LastDie, LastExecute, then its corpse (sprLastDeathCollapse) stays on the floor. */
    if (game->win_kind == NT_WIN_CAPTAIN && game->win_state >= NT_WIN_LASTDIE &&
        game->win_state <= NT_WIN_SIT) {
        const bool die = game->win_state == NT_WIN_LASTDIE;
        const bool wait = game->win_state == NT_WIN_EXECUTE;
        draw(user, NT_GAME_DRAW_WIN, die ? "Die" : (wait ? "Wait" : "Collapse"),
            NT_GAME_STATE_IDLE, game->win_body_x, game->win_body_y, 0.0f,
            die ? (float)(18u - game->win_ticks) * 0.4f :
            wait ? (float)(400u - game->win_ticks) * 0.4f :
            game->win_state == NT_WIN_CHAIR ? (float)(120u - game->win_ticks) * 0.4f : 100.0f);
    }
    if (game->win_state == NT_WIN_GOSIT || game->win_state == NT_WIN_SIT)
        draw(user, NT_GAME_DRAW_WIN, game->win_state == NT_WIN_GOSIT ? "GoSit" : "Sit",
            NT_GAME_STATE_IDLE, game->win_x, game->win_y, 0.0f,
            (float)(10u - (game->win_ticks < 10u ? game->win_ticks : 10u)) * 0.4f);
    else if (game->win_state == NT_WIN_EPILOGUE) {
        const uint16_t t = game->win_ticks;
        if (t >= NT_EPI_DESK_TURN + 12u)
            draw(user, NT_GAME_DRAW_WIN, "DeskTurn", NT_GAME_STATE_IDLE, game->win_x, game->win_y,
                0.0f, (float)(t - NT_EPI_DESK_TURN - 12u) * 0.4f);
        if (t >= NT_EPI_TV_ON)
            draw(user, NT_GAME_DRAW_WIN, "Tv", NT_GAME_STATE_IDLE, game->win_x, game->win_y - 110.0f,
                0.0f, (float)(t - NT_EPI_TV_ON) * 0.4f);
        draw(user, NT_GAME_DRAW_WIN,
            t < NT_EPI_WALK ? "MsgIdle" : (t >= NT_EPI_SIGH && t < NT_EPI_SIGH + 20u ? "MsgSigh" : "MsgWalk"),
            NT_GAME_STATE_IDLE, game->win_x - 40.0f, game->win_messenger_y, 0.0f,
            t >= NT_EPI_SIGH && t < NT_EPI_SIGH + 20u ? (float)(t - NT_EPI_SIGH) : (float)t * 0.4f);
    }
    if (game->camp_dead_mask) { /* CampfireOff and the dead mutants */
        draw(user, NT_GAME_DRAW_THRONE2_PROP, "CampfireOff", NT_GAME_STATE_IDLE,
            game->camp_off_x, game->camp_off_y, 0.0f, 0.0f);
        for (i = 0; i < 12u; ++i)
            if (i + 1u != game->player_race_id)
                draw(user, NT_GAME_DRAW_THRONE2_PROP, "Dead", NT_GAME_STATE_IDLE,
                    game->camp_dead[i].x, game->camp_dead[i].y, 0.0f, (float)(i + 1u));
    }
    if (game->throne2_state == 2u)
        draw(user, NT_GAME_DRAW_NOTHING2_APPEAR, "Nothing2Appear", NT_GAME_STATE_IDLE,
            game->throne2_x, game->throne2_y, 0.0f, (float)(68u - game->throne2_ticks) * 0.4f);
    if (game->cuz_active) {
        draw(user, NT_GAME_DRAW_YUNG_CUZ, cuz_sprite(game), NT_GAME_STATE_IDLE,
            game->cuz_x, game->cuz_y, game->cuz_mirrored ? 180.0f : 0.0f, game->cuz_anim);
    }
    if (game->debug_map_active && game->debug_dummy_x > 1.0f)
        draw(user, NT_GAME_DRAW_DEBUG_DUMMY, "Dummy", NT_GAME_STATE_IDLE,
            game->debug_dummy_x, game->debug_dummy_y, 0.0f, 0.0f);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p;
        NtHandle h;
        if (!game->projectile_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->projectile_generations[i];
        p = (const NtGameProjectile *)nt_pool_get(&game->projectile_pool, h);
        if (p && !p->area_effect) {
            NtGameDrawKind kind = p->bouncing ? NT_GAME_DRAW_PELLET : NT_GAME_DRAW_BULLET;
            if (p->bolt) kind = NT_GAME_DRAW_BOLT;
            else if (p->special_kind == 1u) kind = NT_GAME_DRAW_JOCK_ROCKET;
            else if (p->special_kind == 7u || p->special_kind == 8u) kind = NT_GAME_DRAW_TRAP_FIRE;
            else if (p->grenade || p->special_kind == 2u || p->special_kind == 3u ||
                     p->special_kind == 4u || p->special_kind == 11u || p->special_kind == 12u)
                kind = NT_GAME_DRAW_GRENADE;
            else if (p->plasma || p->special_kind == 9u || p->special_kind == 10u)
                kind = NT_GAME_DRAW_PLASMA;
            else if (p->slash)
                kind = (p->weapon_id == 13u || p->weapon_id == 27u || p->weapon_id == 107u) ?
                    NT_GAME_DRAW_HEAVY_SLASH : NT_GAME_DRAW_SLASH;
            {
                const uint8_t hk = p->hostile ? p->hostile : p->visual_kind;
                if (hk == 3u) kind = NT_GAME_DRAW_ENEMY_BULLET1;
                else if (hk == 4u) kind = NT_GAME_DRAW_ENEMY_BULLET2;
                else if (hk == 5u) kind = NT_GAME_DRAW_ENEMY_BULLET4;
                else if (hk == 6u) kind = NT_GAME_DRAW_FIRED_MAGGOT;
                else if (hk == 7u) kind = NT_GAME_DRAW_ENEMY_SLASH;
                else if (hk == 8u) kind = NT_GAME_DRAW_ENEMY_BULLET3;
                else if (hk == 9u) kind = NT_GAME_DRAW_IDPD_BULLET;
                else if (hk == 10u) kind = NT_GAME_DRAW_POPO_SLUG;
                else if (hk == 11u) kind = NT_GAME_DRAW_POPO_PLASMA;
                else if (hk == 12u) kind = NT_GAME_DRAW_JOCK_ROCKET;
                else if (hk == 13u) kind = NT_GAME_DRAW_FIREBALL;
                else if (hk == 14u) kind = NT_GAME_DRAW_GUARDIAN_BULLET;
                else if (hk == 15u) kind = NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET;
                else if (hk == 16u) kind = NT_GAME_DRAW_ENEMY_LASER;
                else if (hk == 17u) kind = NT_GAME_DRAW_CAR_THROW;
                else if (hk == 18u) kind = NT_GAME_DRAW_POPO_SLASH;
                else if (hk == 19u) kind = NT_GAME_DRAW_POPO_NADE;
                else if (hk == 20u) kind = NT_GAME_DRAW_ENEMY_FLAK;
                else if (hk == 21u) kind = NT_GAME_DRAW_BIG_GUARDIAN_BULLET;
                else if (hk == 29u) kind = NT_GAME_DRAW_THRONE_VOLLEY;
                else if (hk == 30u) kind = NT_GAME_DRAW_LH_BOUNCER;
                else if (hk == 22u) kind = NT_GAME_DRAW_TRAP_FIRE;
                else if (hk == 23u) kind = NT_GAME_DRAW_POPO_ROCKET;
                else if (hk == 24u) kind = NT_GAME_DRAW_GOLD_ROCKET;
                else if (hk == 25u) kind = NT_GAME_DRAW_RED_CAR_THROW;
                else if (hk == 26u) kind = NT_GAME_DRAW_BIGDOG_MISSILE;
                else if (hk == 27u) kind = NT_GAME_DRAW_BOSS_BLUE_FIRE;
                else if (hk == 33u) kind = NT_GAME_DRAW_VAN_FLAME;
                else if (hk == 28u) kind = NT_GAME_DRAW_MOM_BALL;
                else if (hk == 31u) kind = NT_GAME_DRAW_THRONE2_BALL;
                else if (hk == 32u) kind = p->age_frames <= 10u ?
                    NT_GAME_DRAW_GUARDIAN_SPAWN : NT_GAME_DRAW_GUARDIAN_BULLET;
                if (hk == 21u && p->age_frames <= 12u) kind = NT_GAME_DRAW_BIG_GUARDIAN_SPAWN;
            }
            {
                const uint8_t hk = p->hostile ? p->hostile : p->visual_kind;
                float img = 0.0f;
                if (p->hostile == 7u || kind == NT_GAME_DRAW_SLASH || kind == NT_GAME_DRAW_HEAVY_SLASH)
                    img = (float)p->age_frames * 0.4f;
                else if (p->fading)
                    img = p->fade_progress;
                else if (kind == NT_GAME_DRAW_BOLT)
                    img = p->age_frames > 0u ? 1.0f : 0.0f;
                else if (kind == NT_GAME_DRAW_GUARDIAN_SPAWN)
                    img = (float)p->age_frames * 0.7f;
                else if (kind == NT_GAME_DRAW_BIG_GUARDIAN_SPAWN)
                    img = (float)p->age_frames * 0.5f;
                else if (kind == NT_GAME_DRAW_PLASMA)
                    img = p->visual_scale;
                else if (kind == NT_GAME_DRAW_GRENADE)
                    img = (float)(60u > p->age_frames ? 60u - p->age_frames : 0u);
                else if (kind == NT_GAME_DRAW_POPO_NADE)
                    img = (float)(p->lifetime_ticks > p->age_frames ? (unsigned)(p->lifetime_ticks - p->age_frames) : 0u);
                else if (p->hostile == 26u) /* negative: sprScrapBossMissileHurt */
                    img = p->lifetime_ticks && p->lifetime_ticks > p->age_frames + 45u ?
                        -1.0f - (float)((p->age_frames / 2u) % 3u) : (float)p->age_frames * 0.4f;
                else if (kind == NT_GAME_DRAW_TRAP_FIRE)
                    img = (float)p->age_frames * 0.25f; /* TrapFire/Create_0.gml:2 */
                else if (hk >= 3u)
                    img = p->age_frames > 0u ? (float)(1u + (p->age_frames / 3u)) : 0.0f;
                const float draw_ang = (fabsf(p->vx) > 0.001f || fabsf(p->vy) > 0.001f) ?
                    atan2f(-p->vy, p->vx) * 180.0f / NT_PI : p->angle_degrees;
                if (!p->hostile && p->special_kind == 24u) {
                    draw(user, NT_GAME_DRAW_ALLY_BULLET, "AllyBullet",
                        NT_GAME_STATE_IDLE, p->x, p->y, draw_ang, (float)p->age_frames * 0.4f);
                } else if (!p->hostile && p->special_kind == 25u) {
                    draw(user, NT_GAME_DRAW_HORROR_BULLET, "HorrorBullet",
                        NT_GAME_STATE_IDLE, p->x, p->y, draw_ang, (float)p->age_frames * 0.4f);
                } else if (!p->hostile && p->visual_kind == 0u && !p->fading &&
                    p->proj_sprite_id > 0u && p->proj_sprite_id <= NT_PROJ_SPRITE_COUNT) {
                    float pimg = p->age_frames > 0u ? 1.0f : 0.0f;
                    if (p->slash) pimg = (float)p->age_frames * 0.4f;
                    else if (p->special_kind == 7u || p->special_kind == 8u) pimg = (float)p->age_frames * 0.25f;
                    else if (p->plasma || p->special_kind == 9u || p->special_kind == 10u) pimg = (float)(p->age_frames / 2u);
                    draw(user, NT_GAME_DRAW_PLAYER_PROJ,
                        nt_proj_sprite_names[p->proj_sprite_id - 1u],
                        NT_GAME_STATE_IDLE, p->x, p->y, draw_ang, pimg);
                } else if (p->fading && p->proj_sprite_id &&
                    (strcmp(nt_proj_sprite_names[p->proj_sprite_id - 1u], "sprSlugBullet") == 0 ||
                     strcmp(nt_proj_sprite_names[p->proj_sprite_id - 1u], "sprHeavySlug") == 0 ||
                     strcmp(nt_proj_sprite_names[p->proj_sprite_id - 1u], "sprUltraShell") == 0)) {
                    /* Slug/Step_0.gml: sprSlugDisappear; UltraShell: its own dissolve. */
                    const char *n2 = nt_proj_sprite_names[p->proj_sprite_id - 1u];
                    const unsigned v = strcmp(n2, "sprUltraShell") == 0 ? 4u :
                        (strcmp(n2, "sprHeavySlug") == 0 ? 11u : 10u);
                    draw(user, NT_GAME_DRAW_IMPACT, "Fade", NT_GAME_STATE_IDLE, p->x, p->y, draw_ang,
                        floorf(p->fade_progress) + (float)v * 100.0f);
                } else {
                    draw(user, kind, NULL,
                        p->fading ? NT_GAME_STATE_FADE : NT_GAME_STATE_IDLE,
                        p->x, p->y,
                        draw_ang, /* Bullet2 fading keeps image_angle; img is its frame */
                        img);
                }
            }
        }
    }
    player = nt_game_player(game);
    (void)player;
    for (i = 0; i < NT_GAME_ZAP_CAPACITY; ++i) {
        const NtGameZap *z = &game->zaps[i];
        if (z->life)
            draw(user, z->hostile ? NT_GAME_DRAW_ENEMY_ZAP : NT_GAME_DRAW_ZAP, "Lightning",
                (NtGameDrawState)(int)(hypotf(z->ox - z->x, z->oy - z->y) + 0.5f), z->x, z->y,
                atan2f(-(z->oy - z->y), z->ox - z->x) * 180.0f / NT_PI, (float)z->age * 0.4f);
    }
    for (i = 0; i < NT_GAME_LASER_CAPACITY; ++i) {
        const NtGameLaser *l = &game->lasers[i];
        if (l->life)
            draw(user, l->hostile ? NT_GAME_DRAW_ENEMY_LASER_BEAM : NT_GAME_DRAW_PLAYER_LASER_BEAM,
                "Laser", (NtGameDrawState)l->life,
                l->x, l->y, l->angle, l->len);
    }
    if (game->cannon_charge && player) {
        const float rad = game->aim_degrees * NT_PI / 180.0f;
        draw(user, NT_GAME_DRAW_LASER_CHARGE, "LaserCannon", NT_GAME_STATE_IDLE,
            player->x + cosf(rad) * 16.0f, player->y - sinf(rad) * 16.0f, 0.0f,
            0.2f + 0.02f * (float)(15u - game->cannon_charge));
    }
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        const NtGameShell *shell = &game->decor_storage[i];
        if (shell->bullet_hit == 2u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_PICKUP_FADE, NULL, NT_GAME_STATE_FADE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 1u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_BULLET_HIT, NULL, NT_GAME_STATE_IDLE,
                shell->x, shell->y, floorf((float)shell->age_frames *
                    nt_projectile_visual_data.bullet_hit_speed) +
                    (shell->rotation - floorf(shell->rotation / 360.0f) * 360.0f) / 360.0f,
                    0.0f);
        else if (shell->bullet_hit == 3u || shell->bullet_hit == 4u || shell->bullet_hit == 11u || shell->bullet_hit == 30u || shell->bullet_hit == 33u)
            continue; /* Drawn in foreground explosions pass AFTER all sprites and corpses! */
        else if (shell->bullet_hit == 31u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ROBOT_EAT, "RobotEat", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 35u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_TANGLE_KILL, "TangleKill", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 36u && shell->life_frames && shell->age_frames < shell->life_frames) {
            const bool fading = (unsigned)(shell->life_frames - shell->age_frames) <= 10u;
            draw(user, NT_GAME_DRAW_GROUND_FLAME, "GroundFlame",
                fading ? NT_GAME_STATE_DEAD : NT_GAME_STATE_IDLE, shell->x, shell->y, 0.0f,
                (float)(fading ? 10u - (shell->life_frames - shell->age_frames) :
                    shell->age_frames) * 0.4f);
        }
        else if (shell->bullet_hit == 34u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ALLY_DAMAGE, "AllyDamage", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 6u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_CHEST_FX_OPEN, "FXChestOpen", NT_GAME_STATE_FIRE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 7u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_REVIVE_CIRCLE, "ReviveCircle", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if ((shell->bullet_hit == 23u || shell->bullet_hit == 24u) && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_RAD_EAT, shell->bullet_hit == 24u ? "BigRadEat" : "RadEat",
                nt_game_has_mutation(game, NT_MUT_PLUTONIUM_HUNGER) ? NT_GAME_STATE_FIRE : NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.5f);
        else if (shell->bullet_hit == 25u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_SMALL_EXPLOSION, "SmallExplosion", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 26u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_GREEN_EXPLOSION, "GreenExplosion", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 27u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_MEAT_EXPLOSION, "MeatExplosion", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 28u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_BLOOD_STREAK, "BloodStreak", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 50u && shell->life_frames && shell->age_frames < shell->life_frames) {
            const float n = (float)shell->age_frames, d = 8.0f * n - 0.2f * n * (n + 1.0f);
            const float r = shell->rotation * NT_PI / 180.0f;
            draw(user, NT_GAME_DRAW_ACID_STREAK, "AcidStreak", NT_GAME_STATE_IDLE,
                shell->x + cosf(r) * d, shell->y - sinf(r) * d, shell->rotation, n * 0.4f);
        }
        else if (shell->bullet_hit == 51u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_FROG_HEAL, "FrogHeal", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 60u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_HEAL_FX, "HealFX", NT_GAME_STATE_IDLE, shell->x, shell->y, 0.0f,
                (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 61u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_LASER_SPARK, "LaserCharge", NT_GAME_STATE_IDLE, shell->x, shell->y,
                0.0f, shell->rotation);
        else if (shell->bullet_hit == 62u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_THROW_HIT, "ThrowHit", NT_GAME_STATE_IDLE, shell->x, shell->y,
                shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 59u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_IMPACT, "Impact", NT_GAME_STATE_IDLE, shell->x, shell->y,
                shell->rotation, floorf((float)shell->age_frames * 0.4f) + shell->vx * 100.0f);
        else if (shell->bullet_hit >= 55u && shell->bullet_hit <= 56u &&
            shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, shell->bullet_hit == 55u ? NT_GAME_DRAW_DISC_TRAIL :
                NT_GAME_DRAW_LASER_BRAIN,
                "Fx", NT_GAME_STATE_IDLE, shell->x, shell->y, shell->rotation,
                (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 53u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ZAP_SPAWN, "LightningSpawn", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 54u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ZAP_HIT, "LightningHit", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 8u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ENEMY_LASER_BEAM, "EnemyLaser",
                (NtGameDrawState)(shell->life_frames - shell->age_frames),
                shell->x, shell->y, shell->rotation, shell->vx);
        else if (shell->bullet_hit == 9u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ENEMY_LIGHTNING, "EnemyLightning",
                (NtGameDrawState)(shell->life_frames - shell->age_frames),
                shell->x, shell->y, shell->rotation, shell->vx);
        else if (shell->bullet_hit == 10u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_TOXIC_GAS, "ToxicGas", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.1f);
        else if ((shell->bullet_hit == 12u || shell->bullet_hit == 13u) &&
            shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_IDPD_PORTAL, shell->age_frames < 40u ? "IDPDPortal" : "IDPDPortalClose",
                NT_GAME_STATE_IDLE, shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if ((shell->bullet_hit == 14u || shell->bullet_hit == 15u) &&
            shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ENEMY, shell->bullet_hit == 15u ? "GoldSnowTank" : "SnowTank",
                NT_GAME_STATE_TELL, shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 16u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_SMOKE, "Smoke", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 17u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_BOLT_TRAIL, "BoltTrail", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 18u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_PLASMA_TRAIL, "PlasmaTrail", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 63u && shell->life_frames && shell->pin_sprite &&
                 shell->pin_sprite <= NT_PROJ_SPRITE_COUNT)
            draw(user, NT_GAME_DRAW_PLAYER_PROJ, nt_proj_sprite_names[shell->pin_sprite - 1u],
                NT_GAME_STATE_IDLE, shell->x, shell->y, shell->rotation,
                /* BoltStick: the last frame of the shot's own sprite */
                strcmp(nt_proj_sprite_names[shell->pin_sprite - 1u], "sprSplinter") == 0 ? 2.0f : 1.0f);
        else if (shell->bullet_hit == 19u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_DUST, "Dust", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 20u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_MELEE_HIT_WALL, "MeleeHitWall", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 21u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_DEFLECT, "Deflect", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 52u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_HEAVY_SHELL, "HeavyShell", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, 0.0f);
        else if (!shell->bullet_hit && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_SHELL, NULL, NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, 0.0f);
    }
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        if (is_chest_pickup(p->type)) continue; /* Already drawn behind entities! */
        if (p->type == NT_PICKUP_WEAPON) {
            const NtWeaponData *w = nt_weapon_by_id(p->weapon_id);
            if (p->active && p->visible) draw(user, NT_GAME_DRAW_PICKUP,
                w ? w->sprite_symbol : "sprRevolver",
                p->has_ammo ? NT_GAME_STATE_FIRE : NT_GAME_STATE_IDLE,
                p->x, p->y, p->angle, p->image_index);
            continue;
        }
        if (p->type == NT_PICKUP_ROGUE_AMMO) {
            if (p->active && p->visible) draw(user, NT_GAME_DRAW_ROGUE_AMMO, "RogueAmmo",
                NT_GAME_STATE_IDLE, p->x, p->y, 0.0f, p->image_index);
            continue;
        }
        {
            const char *name = p->type == NT_PICKUP_HEALTH ? "Health" :
                (p->cursed ? "CursedAmmo" : "Ammo");
            if (p->active && p->visible) draw(user, NT_GAME_DRAW_PICKUP, name,
                NT_GAME_STATE_IDLE, p->x, p->y, (float)p->ammo_type, p->image_index);
        }
    }
    /* Foreground explosions pass: ALWAYS draw explosions ON TOP of all entities, pickups, and corpses! */
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p;
        NtHandle h;
        if (!game->projectile_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->projectile_generations[i];
        p = (const NtGameProjectile *)nt_pool_get(&game->projectile_pool, h);
        if (p && p->area_effect) {
            draw(user, p->plasma_impact ? NT_GAME_DRAW_PLASMA_IMPACT : NT_GAME_DRAW_ENEMY_EXPLOSION,
                p->plasma_impact ? NULL : "Explosion", NT_GAME_STATE_FADE,
                p->x, p->y,
                p->plasma_impact ? 0.0f : (float)p->age_frames / (float)(p->lifetime_ticks ? p->lifetime_ticks : 1u),
                p->plasma_impact ? (float)p->age_frames * nt_projectile_visual_data.explosion_speed : 0.0f);
        }
    }
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        const NtGameShell *shell = &game->decor_storage[i];
        if (!shell->life_frames || shell->age_frames >= shell->life_frames) continue;
        if (shell->bullet_hit == 57u) /* CaveSparkle over the golden gun, not under its owner */
            draw(user, NT_GAME_DRAW_GOLD_SPARKLE, "Fx", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 58u) /* Curse smoke rises over the gun and its owner */
            draw(user, NT_GAME_DRAW_CURSE, "Fx", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 45u)
            draw(user, NT_GAME_DRAW_BUBBLE_POP, "sprPlayerBubblePop", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 43u || shell->bullet_hit == 44u)
            draw(user, shell->bullet_hit == 44u ? NT_GAME_DRAW_ELITE_SHIELD_END :
                NT_GAME_DRAW_POPO_SHIELD_END, "ShieldEnd", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 40u)
            draw(user, NT_GAME_DRAW_FEATHER, "Feather", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, 0.0f);
        else if (shell->bullet_hit == 41u) /* sprLeaf: 5 frames until it settles */
            draw(user, NT_GAME_DRAW_LEAF, "Leaf", NT_GAME_STATE_IDLE, shell->x, shell->y,
                shell->rotation, (float)((shell->age_frames < 55u ? shell->age_frames : 55u) * 2u / 5u % 5u));
        else if (shell->bullet_hit == 42u)
            draw(user, NT_GAME_DRAW_SHOT_SHELL, "ShotShell", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, 0.0f);
        else if (shell->bullet_hit == 3u)
            draw(user, NT_GAME_DRAW_ENEMY_EXPLOSION, "Explosion", NT_GAME_STATE_FIRE,
                shell->x, shell->y, (float)shell->age_frames / (float)shell->life_frames, 0.0f);
        else if (shell->bullet_hit == 4u)
            draw(user, NT_GAME_DRAW_FLOOR_EXPLOSION, "FloorExplo", NT_GAME_STATE_FIRE,
                shell->x, shell->y, (float)shell->age_frames / (float)shell->life_frames, 0.0f);
        else if (shell->bullet_hit == 11u)
            draw(user, NT_GAME_DRAW_POPO_EXPLOSION, "PopoExplosion", NT_GAME_STATE_FIRE,
                shell->x, shell->y, (float)shell->age_frames / (float)shell->life_frames, 0.0f);
        else if (shell->bullet_hit == 30u)
            draw(user, NT_GAME_DRAW_PLASMA_IMPACT, "PlasmaImpact", NT_GAME_STATE_FIRE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 33u)
            draw(user, NT_GAME_DRAW_ROGUE_EXPLOSION, "RogueExplosion", NT_GAME_STATE_FIRE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
    }
    /* Hito 8 Etapa D: Crystal Shield & Eyes MindPower overlays on active player */
    if (player && game->players[0].active) {
        const NtPlayerState *ps = &game->players[0];
        if (ps->shield_active || ps->shield_disappearing > 0u) {
            draw(user, NT_GAME_DRAW_CRYSTAL_SHIELD,
                ps->shield_disappearing > 0u ? "ShieldDisappear" : "Shield",
                ps->shield_disappearing > 0u ? NT_GAME_STATE_FADE : NT_GAME_STATE_IDLE,
                player->x, player->y - 2.0f, 0.0f,
                ps->shield_disappearing > 0u ? (float)(8u - ps->shield_disappearing) * 0.6f : ps->shield_time * 0.2f);
        }
        if (ps->telekinesis_active) {
            draw(user, NT_GAME_DRAW_MIND_POWER, "MindPower", NT_GAME_STATE_IDLE,
                player->x, player->y, 0.0f, (float)game->player_image_index);
        }
    }
    if (game->active_player_count > 1u) { /* co-op: the partner's shield and mind power */
        const NtEntity *mate = nt_entity_get_const(&game->entities, game->partner.player);
        const NtPlayerState *ps = &game->partner.state;
        if (mate && ps->active) {
            if (ps->shield_active || ps->shield_disappearing > 0u)
                draw(user, NT_GAME_DRAW_CRYSTAL_SHIELD,
                    ps->shield_disappearing > 0u ? "ShieldDisappear" : "Shield",
                    ps->shield_disappearing > 0u ? NT_GAME_STATE_FADE : NT_GAME_STATE_IDLE,
                    mate->x, mate->y - 2.0f, 0.0f,
                    ps->shield_disappearing > 0u ? (float)(8u - ps->shield_disappearing) * 0.6f : ps->shield_time * 0.2f);
            if (ps->telekinesis_active)
                draw(user, NT_GAME_DRAW_MIND_POWER, "MindPower", NT_GAME_STATE_IDLE,
                    mate->x, mate->y, 0.0f, game->partner.player_image_index);
        }
    }
    /* Hito 8 Etapa E: Plant Snare, Rebel Allies, and Rogue Portal Strike telegraph */
    for (i = 0; i < NT_GAME_SNARE_CAPACITY; ++i) {
        const NtGameSnare *sn = &game->snares[i];
        if (!sn->active) continue;
        draw(user, sn->bloomed ? NT_GAME_DRAW_TANGLE : NT_GAME_DRAW_TANGLE_SEED,
            sn->bloomed ? "Tangle" : "TangleSeed", NT_GAME_STATE_IDLE,
            sn->x, sn->y, 0.0f, sn->image_index);
    }
    for (i = 0; i < NT_GAME_ALLY_CAPACITY; ++i) {
        const NtGameAlly *al = &game->allies[i];
        NtGameDrawState ast;
        if (!al->active) continue;
        ast = al->appear_ticks > 0u ? NT_GAME_STATE_TELL :
            (al->hurt_ticks > 0u ? NT_GAME_STATE_HURT :
            (al->moving ? NT_GAME_STATE_WALK : NT_GAME_STATE_IDLE));
        draw(user, NT_GAME_DRAW_ALLY, "Ally", ast, al->x, al->y, al->gun_angle, al->image_index);
        if (al->appear_ticks == 0u)
            draw(user, NT_GAME_DRAW_ALLY_GUN, "AllyGun", NT_GAME_STATE_IDLE, al->x, al->y, al->gun_angle, 0.0f);
    }
    for (i = 0; i < NT_GAME_STRIKE_CAPACITY; ++i) {
        const NtGameStrike *st = &game->strikes[i];
        if (!st->active || !st->aiming) continue; /* PortalStrike/Other_10.gml:5: visible=false on launch */
        draw(user, NT_GAME_DRAW_ROGUE_STRIKE, "RogueStrike", NT_GAME_STATE_IDLE,
            st->x, st->y, st->dir_deg, st->anim_index);
    }
    /* GML's portal is a foreground transition object; draw after every world entity. */
    if (game->portal_active) {
        const NtGamePortal *ex = nt_game_portal_first_exit(game);
        const NtPortalDef *ed = nt_portal_def_get(ex ? ex->kind : NT_PORTAL_EXIT_NORMAL);
        const unsigned total = nt_game_portal_anim_ticks(game, game->portal_player_hidden);
        const unsigned left = game->portal_player_hidden ? game->portal_disappear_ticks :
            game->portal_spawn_ticks;
        const bool idle = !game->portal_player_hidden && !game->portal_spawn_ticks;
        if (ed)
            draw(user, NT_GAME_DRAW_PORTAL, ed->name,
                game->portal_player_hidden ? NT_GAME_STATE_FADE :
                    (game->portal_spawn_ticks ? NT_GAME_STATE_FIRE : NT_GAME_STATE_IDLE),
                game->portal_x, game->portal_y,
                idle ? fmodf((float)game->portal_animation_ticks * 0.4f, (float)ed->idle_frames) :
                    (float)(total > left ? total - left : 0u) * 0.4f,
                nt_game_player(game) && nt_game_player(game)->x < game->portal_x ? -1.0f : 0.0f);
    }
    /* Also draw any non-exit visible portals in portal_pool (ProtoPortal, BigPortal, VanSpawn, etc.). */
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        const NtGamePortal *p = &game->portal_storage[i];
        const NtPortalDef *def;
        NtGameDrawState pstate;
        if (!game->portal_used[i] || !p->active) continue;
        if (p->kind == NT_PORTAL_CLEAR ||
            p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD ||
            p->kind == NT_PORTAL_EXIT_PROTO || p->kind == NT_PORTAL_BIG) continue;
        def = nt_portal_def_get(p->kind);
        if (!def) continue;
        pstate = (p->state == NT_PORTAL_STATE_SPAWNING) ? NT_GAME_STATE_FIRE :
                 (p->state == NT_PORTAL_STATE_DISAPPEARING) ? NT_GAME_STATE_FADE :
                 NT_GAME_STATE_IDLE;
        draw(user, NT_GAME_DRAW_PORTAL, def->name, pstate, p->x, p->y, p->image_index, 0.0f);
    }
    if (game->crown_pet.active)
        draw(user, NT_GAME_DRAW_CROWN, "Crown",
            game->crown_pet.vx != 0.0f || game->crown_pet.vy != 0.0f ?
                NT_GAME_STATE_WALK : NT_GAME_STATE_IDLE,
            game->crown_pet.x, game->crown_pet.y, (float)game->players[0].crown_id,
            (float)game->run_ticks * 0.4f);
    /* Portal/Collision_Player assigns Player depth=portal.depth-1. Draw Fish
       after the portal while the absorption sequence is visible. */
    if (game->portal_entering && !game->portal_player_hidden) {
        player = nt_entity_get_const(&game->entities, game->player);
        if (player) {
            if (game->win_state < NT_WIN_GOSIT)
            draw(user, NT_GAME_DRAW_PLAYER, NULL,
                player->hp <= 0 ? NT_GAME_STATE_DEAD :
                    (game->portal_sucking ? NT_GAME_STATE_HURT :
                        (NtGameDrawState)game->player_animation_state),
                player->x, player->y, game->aim_degrees,
                game->portal_sucking ? 1.0f : game->player_image_index);
            /* Player/Draw_0.gml:144: not Fish nor Robot. */
            if (game->current_area_id == 101 && player->hp > 0 &&
                game->player_race_id != NT_RACE_FISH && game->player_race_id != NT_RACE_ROBOT)
                draw(user, NT_GAME_DRAW_PLAYER_BUBBLE, "sprPlayerBubble", NT_GAME_STATE_IDLE,
                    player->x, player->y, 0.0f, (float)game->run_ticks * 0.4f);
        }
    }
}
