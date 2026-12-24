/* The player: abilities, movement, firing.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static float clampf(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}

static float rng_unit(NtRng *rng)
{
    return (float)nt_rng_next(rng) / (float)UINT32_MAX;
}

static float rng_range(NtRng *rng, float low, float high)
{
    return low + (high - low) * rng_unit(rng);
}

static const NtWeaponData *current_weapon(const NtGame *game)
{
    if (!game || game->weapon_index >= nt_arsenal_weapon_count) return NULL;
    return &nt_arsenal_weapons[game->weapon_index];
}

static void fire_weapon_volley(NtGame *game, const NtWeaponData *weapon, NtEntity *player);
static void clear_ultras(NtGame *game);

/* ToxicGas/Create_0 counted for the Frog's GAS VOLUMES (scrFrogGasStat.gml), in thousandths. */
static void frog_gas_cloud(NtGame *game, float x, float y, unsigned count)
{
    static const uint16_t volume[5] = {800u, 500u, 850u, 400u, 825u};
    unsigned i;
    spawn_toxic_gas(game, x, y, count);
    for (i = 0u; i < count; ++i) game->events.uniq += volume[nt_rng_bounded(&game->rng, 5u)];
}

static void frog_burst(NtGame *game, float x, float y)
{
    const float start = rng_range(&game->rng, 0.0f, 360.0f);
    unsigned n;
    for (n = 0u; n < 14u; ++n) {
        void *slot = NULL;
        NtHandle h = nt_pool_alloc(&game->projectile_pool, &slot);
        NtGameProjectile *pr = (NtGameProjectile *)slot;
        const float a = (start + (float)n * 360.0f / 14.0f) * NT_PI / 180.0f;
        if (h.index == UINT16_MAX || !pr) break;
        memset(pr, 0, sizeof(*pr));
        pr->x = x; pr->y = y;
        pr->vx = cosf(a) * 4.0f; pr->vy = -sinf(a) * 4.0f;
        pr->angle_degrees = a * 180.0f / NT_PI;
        pr->damage = 2.0f;
        pr->lifetime_ticks = 90u;
    }
}

/* Player/Step_0.gml:640-690: hold to charge (30 ticks), release to let it out. */
static void frog_gas(NtGame *game, NtPlayerState *ps, const NtEntity *player)
{
    const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
    if (nt_game_has_ultra(game, NT_RACE_FROG, 2u) && nt_rng_bounded(&game->rng, 2u) == 0u)
        frog_gas_cloud(game, player->x, player->y, 1u); /* Intimacy */
    if (game->input.ability_held) {
        if (!ps->ability_timer)
            emit_sfx(game, tb ? NT_SND_sndFrogStartButt : NT_SND_sndFrogStart, NT_SFX_PLAY);
        if (ps->ability_timer < 30u) ++ps->ability_timer;
        ps->ability_state = NT_ABILITY_ACTIVE;
    } else if (ps->ability_timer) {
        frog_gas_cloud(game, player->x, player->y, ps->ability_timer);
        if (ps->ability_timer >= 25u) {
            emit_sfx(game, NT_SND_sndFrogGasRelease, NT_SFX_PLAY);
            emit_sfx(game, tb ? NT_SND_sndFrogEndButt : NT_SND_sndFrogEnd, NT_SFX_PLAY);
        }
        ps->ability_timer = 0u;
        ps->ability_state = NT_ABILITY_READY;
        ++ps->ability_uses;
    }
}

/* scrPowers.gml:384-424: a free shot, paid with a chance of losing health. */
static void skeleton_gamble(NtGame *game, NtPlayerState *ps, NtEntity *player)
{
    const NtWeaponData *weapon = current_weapon(game);
    unsigned cost, pickup;
    if (ps->ability_timer > 0u) --ps->ability_timer; /* the luck streak is kept apart */
    if (!game->input.ability_pressed || game->reload_frames || !weapon) return;
    cost = weapon->rad_cost ? weapon->rad_cost : weapon->ammo_cost;
    if (!weapon->ammo_type || !cost) return;
    fire_weapon_volley(game, weapon, player);
    game->reload_frames = weapon->reload_frames;
    if (nt_game_has_ultra(game, NT_RACE_SKELETON, 2u)) /* Damnation */
        game->reload_frames = game->reload_frames > 5u ? (uint16_t)(game->reload_frames / 5u) : 1u;
    ++ps->ability_uses;
    emit_sfx(game, NT_SND_sndBloodGamble, NT_SFX_PLAY);
    if (game->skeleton_streak < 0xFFFFu) ++game->skeleton_streak;
    pickup = nt_game_ammo_pickup_amount(game, weapon->ammo_type);
    if (nt_rng_bounded(&game->rng, pickup ? pickup : 1u) < cost &&
        (!nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) || nt_rng_bounded(&game->rng, 3u) < 2u)) {
        game->skeleton_streak = 0u;
        spawn_blood_streaks(game, player->x, player->y, 0.0f);
        game->damage_source = "BloodGamble";
        (void)nt_game_damage_player(game, 1.0f, 0.0f);
    } else if (game->skeleton_streak > game->events.allies) {
        game->events.allies = game->skeleton_streak; /* LUCK STREAK */
    }
}

/* scrTurnIntoSkeleton: level and mutations start over. */
static void turn_into_skeleton(NtGame *game, NtEntity *player)
{
    const NtPlayableCharacter *ch = nt_playable_character_by_id(NT_RACE_SKELETON);
    NtPlayerState *ps = &game->players[0];
    game->level = 1u;
    game->rad = 0u;
    game->max_rad = 60u;
    game->skillpoints = 0u;
    game->ultrapoints = 0u;
    memset(game->mutations, 0, sizeof(game->mutations));
    clear_ultras(game);
    game->player_race_id = NT_RACE_SKELETON;
    ps->race_id = NT_RACE_SKELETON;
    ps->max_hp = ch->max_hp;
    ps->max_speed = ch->max_speed;
    ps->accuracy = ch->accuracy;
    ps->ability_is_hold = 0u;
    ps->ability_state = NT_ABILITY_READY;
    ps->ability_timer = 0u;
    game->player_max_hp = (float)ch->max_hp;
    player->hp = 1;
    game->player_last_hp = 1.0f;
    game->player_invulnerability_ticks = 5u;
    emit_sfx(game, NT_SND_sndMutant14Turn, NT_SFX_HIT_BIG);
}

/* A ReviveCircle under the dying Melting (Player/Step_0.gml:289). */
static bool on_revive_circle(const NtGame *game, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_DECOR_CAPACITY; ++i) {
        const NtGameShell *s = &game->decor_storage[i];
        if (s->bullet_hit == 7u && s->age_frames < s->life_frames &&
            hypotf(s->x - x, s->y - y) <= 20.0f)
            return true;
    }
    return false;
}

static void clear_ultras(NtGame *game) { game->players[0].ultra_id_hook = 0u; }

static bool blocked(const NtGame *game, float x, float y)
{
    int min_x, max_x, min_y, max_y, tx, ty;
    if (!game->tiles || !game->map_width || !game->map_height) return true;
    if (game->world_is_walkable && !game->debug_map_active) {
        min_x = (int)floorf((x - nt_player_mask_extents[0]) / 16.0f);
        max_x = (int)floorf((x + nt_player_mask_extents[1]) / 16.0f);
        min_y = (int)floorf((y - nt_player_mask_extents[2]) / 16.0f);
        max_y = (int)floorf((y + nt_player_mask_extents[3]) / 16.0f);
        for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
            if (!game->world_is_walkable(game->world_cb_user, tx, ty)) return true;
        }
        return false;
    }
    min_x = (int)floorf((x - nt_player_mask_extents[0]) / (float)NT_GAME_TILE_SIZE);
    max_x = (int)floorf((x + nt_player_mask_extents[1]) / (float)NT_GAME_TILE_SIZE);
    min_y = (int)floorf((y - nt_player_mask_extents[2]) / (float)NT_GAME_TILE_SIZE);
    max_y = (int)floorf((y + nt_player_mask_extents[3]) / (float)NT_GAME_TILE_SIZE);
    for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
        if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height)
            return true;
        if (game->tiles[(size_t)ty * game->map_width + (size_t)tx] != NT_TILE_FLOOR)
            return true;
    }
    return false;
}

static bool projectile_wall_at(const NtGame *game, float x, float y,
    const float extent[4])
{
    int min_x, max_x, min_y, max_y, tx, ty;
    if (!game->tiles || !game->map_width || !game->map_height) return false;
    if (game->world_is_wall && !game->debug_map_active) {
        min_x = (int)floorf((x - extent[0]) / 16.0f);
        max_x = (int)floorf((x + extent[1]) / 16.0f);
        min_y = (int)floorf((y - extent[2]) / 16.0f);
        max_y = (int)floorf((y + extent[3]) / 16.0f);
        for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
            if (game->world_is_wall(game->world_cb_user, tx, ty)) return true;
        }
        return false;
    }
    min_x = (int)floorf((x - extent[0]) / (float)NT_GAME_TILE_SIZE);
    max_x = (int)floorf((x + extent[1]) / (float)NT_GAME_TILE_SIZE);
    min_y = (int)floorf((y - extent[2]) / (float)NT_GAME_TILE_SIZE);
    max_y = (int)floorf((y + extent[3]) / (float)NT_GAME_TILE_SIZE);
    for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
        /* Void/out-of-level is not a GameMaker Wall instance; only wall tiles collide. */
        if (tx >= 0 && ty >= 0 && tx < game->map_width && ty < game->map_height &&
            game->tiles[(size_t)ty * game->map_width + (size_t)tx] == NT_TILE_WALL)
            return true;
    }
    return false;
}

#include "player_abilities.inc"

static void player_update(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    NtGame *game = (NtGame *)context;
    NtEntity *player = nt_entity_get(world, handle);
    float mx, my, length, speed, nx, ny;
    if (!game || !player || game->portal_player_hidden) return;
    /* Only the player in turn moves here; the partner has its own turn (nt_game_step2). */
    if (handle.index != game->player.index || handle.generation != game->player.generation) return;
    if (player->hp <= 0 && game->active_player_count > 1u && !game->players[0].headless) return; /* down in co-op */
    mx = clampf(game->input.move_x, -1.0f, 1.0f);
    my = clampf(game->input.move_y, -1.0f, 1.0f);
    length = sqrtf(mx * mx + my * my);
    if (length > 1.0f) { mx /= length; my /= length; }
    player->vx += mx * nt_base_character.acceleration;
    player->vy += my * nt_base_character.acceleration;
    {
        const float base_spd = (game->players[0].active && game->players[0].max_speed > 0.0f) ?
            game->players[0].max_speed : nt_base_character.max_speed;
        const float max_spd = base_spd +
            (nt_game_has_mutation(game, NT_MUT_EXTRA_FEET) ? 0.5f : 0.0f); /* scrSkills.gml:265 */
        speed = sqrtf(player->vx * player->vx + player->vy * player->vy);
        if (speed > max_spd && speed > 0.0f) {
            const float scale = max_spd / speed;
            player->vx *= scale; player->vy *= scale;
            speed = max_spd;
        }
        if (game->player_race_id == NT_RACE_FROG) { /* Player/Step_0.gml:640-690 */
            if (game->input.ability_held) speed = 0.0f;
            else if (speed > 0.01f) speed = max_spd;
            else {
                const float a = game->aim_degrees * NT_PI / 180.0f;
                player->vx = cosf(a); player->vy = -sinf(a);
                speed = 1.0f;
            }
            if (speed == 0.0f) player->vx = player->vy = 0.0f;
            else {
                const float scale = speed / hypotf(player->vx, player->vy);
                player->vx *= scale; player->vy *= scale;
                /* Player/Collision_Wall.gml:84: move_bounce_solid */
                if (blocked(game, player->x + player->vx, player->y)) player->vx = -player->vx;
                if (blocked(game, player->x, player->y + player->vy)) player->vy = -player->vy;
            }
        }
    }
    if (speed > 0.0f && game->player_race_id != NT_RACE_FROG) {
        /* Extra Feet (Player/Step_0.gml:587) ignores ice & web friction! */
        const float fric = (!nt_game_has_mutation(game, NT_MUT_EXTRA_FEET) &&
            game->world_floor_friction && !game->debug_map_active) ?
            game->world_floor_friction(game->world_cb_user, player->x, player->y) :
            nt_base_character.friction;
        const float reduced = speed > fric ? speed - fric : 0.0f;
        const float scale = reduced / speed;
        player->vx *= scale; player->vy *= scale;
    }
    /* Strong Spirit animation & dynamic refill (Player/Step_0.gml:37-46,569-571; scrStrongSpiritRefill.gml:1-12) */
    if (game->strong_spirit_ready) {
        game->strong_spirit_anim += 0.1f;
        if (game->strong_spirit_anim >= 6.2f) game->strong_spirit_anim = 0.0f;
        game->strong_spirit_index = 0.0f;
    } else if (nt_game_has_mutation(game, NT_MUT_STRONG_SPIRIT)) {
        if (game->strong_spirit_index < 8.0f) game->strong_spirit_index += 0.4f;
        if (game->strong_spirit_can_refill && player->hp >= (int16_t)game->player_max_hp &&
            game->player_max_hp > 1.0f) {
            game->strong_spirit_ready = 1u;
            game->strong_spirit_can_refill = 0u;
            game->strong_spirit_index = 0.0f;
            spawn_player_fx(game, NT_PFX_STRONG_SPIRIT_REFILL, true, player->x, player->y, 12u);
        }
    }
    /* Hammerhead hold decay (Player/Step_0.gml:630) & transient player mutation FX advance */
    if (game->hammerhead_hold > 0.0f) {
        game->hammerhead_hold -= 1.0f;
        if (game->hammerhead_hold < 0.0f) game->hammerhead_hold = 0.0f;
    }
    if (game->debug_last_explo_ticks > 0u) --game->debug_last_explo_ticks;
    /* Hito 8 Etapa B/C/D: per-player active-ability state machine + first wave (Fish..Robot) + Chicken bleed. */
    if (game->players[0].active) {
        NtPlayerState *ps = &game->players[0];
        NtAbilityAct act;
        act.game = game;
        act.player = player;
        act.ps = ps;
        /* Chicken headless bleed & head regeneration (Player/Step_0.gml:205-219,285-286) */
        ability_chicken_bleed(&act);
        /* Fish Roll (scrPowers.gml:13-27, Player/Step_0.gml:143-185,583-585) */
        ability_fish_roll_start(&act);
        ability_fish_roll(&act);
        if (ps->gun_warrant_ticks > 0u) --ps->gun_warrant_ticks;
        /* Crystal Shield active duration, deflection & enemy push (CrystalShield/Step_2.gml:28,83-94, Collision_projectile.gml:4-17) */
        ability_shield(&act);
        /* Eyes Telekinesis (scrEyesTelekinesis.gml:1-42): push projectiles, pull enemies/pickups/rads */
        ps->telekinesis_active = (ps->race_id == NT_RACE_EYES && game->input.ability_held) ? 1u : 0u;
        ability_telekinesis(&act);
        /* Monster Style (scrPowers.gml:69-84): while NOT using telekinesis, push enemies within 130 px. */
        if (ps->race_id == NT_RACE_EYES && !ps->telekinesis_active &&
            nt_game_has_ultra(game, NT_RACE_EYES, 2u)) {
            size_t k;
            for (k = 0; k < NT_GAME_ENEMY_CAPACITY; ++k) {
                NtGameEnemy *en = &game->enemy_storage[k];
                NtEntity *ee;
                float dx, dy, d;
                if (!game->enemy_used[k] || !en->active || en->dead || en->is_prop) continue;
                ee = nt_entity_get(&game->entities, en->entity);
                if (!ee) continue;
                dx = ee->x - player->x; dy = ee->y - player->y;
                d = hypotf(dx, dy);
                if (d > 0.5f && d <= 130.0f) {
                    if (!blocked(game, ee->x + dx / d, ee->y)) ee->x += dx / d;
                    if (!blocked(game, ee->x, ee->y + dy / d)) ee->y += dy / d;
                }
            }
        }
        /* Triggered actives & generic Etapa B state machine */
        race_ability(&act);
    }
    {
        size_t fi;
        for (fi = 0; fi < NT_GAME_PLAYER_FX_CAPACITY; ++fi) {
            NtPlayerFx *fx = &game->player_fx[fi];
            if (fx->kind == NT_PFX_NONE) continue;
            if (fx->follow_player) { fx->x = player->x; fx->y = player->y; }
            fx->frame += 0.4f;
            if (fx->frame >= (float)fx->max_frames) fx->kind = NT_PFX_NONE;
        }
    }
    nx = player->x + player->vx;
    if (blocked(game, nx, player->y)) {
        /* Hammerhead (Player/Collision_Wall.gml:1-14): hold against wall >6 ticks, then break (no Scorch!) */
        if (nt_game_has_mutation(game, NT_MUT_HAMMERHEAD) && game->hammerhead_charges > 0u &&
            (fabsf(mx) > 0.35f || fabsf(my) > 0.35f)) {
            if (game->hammerhead_hold > 6.0f) {
                game->hammerhead_hold = 12.0f;
                --game->hammerhead_charges;
                spawn_player_fx(game, NT_PFX_HAMMERHEAD, false, nx, player->y, 5u);
                clear_walls_radius(game, nx, player->y, 20.0f, false);
            } else {
                game->hammerhead_hold += 2.0f;
            }
        }
        if (blocked(game, nx, player->y)) {
            player->vx *= 0.5f;
            nx = player->x + player->vx;
            if (blocked(game, nx, player->y)) player->vx = 0.0f;
        }
    }
    player->x += player->vx;
    ny = player->y + player->vy;
    if (blocked(game, player->x, ny)) {
        if (nt_game_has_mutation(game, NT_MUT_HAMMERHEAD) && game->hammerhead_charges > 0u &&
            (fabsf(mx) > 0.35f || fabsf(my) > 0.35f)) {
            if (game->hammerhead_hold > 6.0f) {
                game->hammerhead_hold = 12.0f;
                --game->hammerhead_charges;
                spawn_player_fx(game, NT_PFX_HAMMERHEAD, false, player->x, ny, 5u);
                clear_walls_radius(game, player->x, ny, 20.0f, false);
            } else {
                game->hammerhead_hold += 2.0f;
            }
        }
        if (blocked(game, player->x, ny)) {
            player->vy *= 0.5f;
            ny = player->y + player->vy;
            if (blocked(game, player->x, ny)) player->vy = 0.0f;
        }
    }
    player->y += player->vy;
    if (game->input.aim_valid) game->aim_degrees = game->input.aim_degrees;
    if (game->players[0].active && game->players[0].autoaim_percent > 0u) {
        game->aim_degrees = nt_game_compute_autoaim(game, 0u, game->aim_degrees, game->input.aim_valid);
    } else if (game->players[0].active) {
        game->players[0].autoaim_has_target = 0u;
    }
    update_player_animation(game, player);
}

static void player_draw_in_turn(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    DrawDispatch *dispatch = (DrawDispatch *)context;
    const NtEntity *player = nt_entity_get_const(world, handle);
    /* SitDown/Draw_0: while GoSit / Sit play, the seated mutant replaces the idle one. */
    if (dispatch && dispatch->draw && player && !dispatch->game->portal_player_hidden &&
        !dispatch->game->portal_entering &&
        dispatch->game->win_state != NT_WIN_GOSIT && dispatch->game->win_state != NT_WIN_SIT) {
        const NtWeaponData *w = current_weapon(dispatch->game);
        if (w && w->id == 6u && player->hp > 0) {
            /* Crossbow laser sight (sprLaserSight) along aim_degrees to nearest wall. */
            static const float point_extent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            float d;
            for (d = 0.0f; d <= 1000.0f; d += 2.0f) {
                const float lx = player->x + cosf(dispatch->game->aim_degrees * NT_PI / 180.0f) * d;
                const float ly = player->y - sinf(dispatch->game->aim_degrees * NT_PI / 180.0f) * d;
                if (projectile_wall_at(dispatch->game, lx, ly, point_extent)) break;
            }
            dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_SIGHT, "sprLaserSight",
                NT_GAME_STATE_IDLE, player->x, player->y, dispatch->game->aim_degrees, d);
        }
        dispatch->draw(dispatch->user, NT_GAME_DRAW_PLAYER, NULL,
            (player->hp <= 0 && !(dispatch->game->players[0].active && dispatch->game->players[0].headless)) ?
                (dispatch->game->ghost[dispatch->game->partner_in_turn ? 1 : 0].active ?
                    NT_GAME_STATE_GHOST : NT_GAME_STATE_DEAD) :
                (dispatch->game->portal_sucking ? NT_GAME_STATE_HURT :
                    (NtGameDrawState)dispatch->game->player_animation_state),
            player->x, player->y,
            dispatch->game->aim_degrees,
            dispatch->game->portal_sucking ? 1.0f : dispatch->game->player_image_index);
        /* Player/Draw_0.gml:144: not Fish nor Robot. */
        if (dispatch->game->current_area_id == 101 && player->hp > 0 &&
            dispatch->game->player_race_id != NT_RACE_FISH && dispatch->game->player_race_id != NT_RACE_ROBOT)
            dispatch->draw(dispatch->user, NT_GAME_DRAW_PLAYER_BUBBLE, "sprPlayerBubble", NT_GAME_STATE_IDLE,
                player->x, player->y, 0.0f, (float)dispatch->game->run_ticks * 0.4f);
    }
}

/* Co-op: the draw commands are queued and replayed later, so the partner is tagged NT_GAME_DRAW_PARTNER and the
   platform swaps the partner's state in (race, weapon, skin) only while it draws that command. */
typedef struct PartnerShim { NtGameDrawFn draw; void *user; } PartnerShim;

static void partner_draw_shim(void *user, NtGameDrawKind kind, const char *name, NtGameDrawState state,
    float x, float y, float angle, float image_index)
{
    const PartnerShim *s = (const PartnerShim *)user;
    s->draw(s->user, kind == NT_GAME_DRAW_PLAYER ? NT_GAME_DRAW_PARTNER : kind, name, state, x, y, angle, image_index);
}

void nt_game_draw_swap_partner(NtGame *game, bool in)
{
    static NtPlayerSlot saved;
    if (!game || game->active_player_count < 2u) return;
    if (in && !game->partner_in_turn) {
        nt_player_slot_save(game, &saved);
        nt_player_slot_load(game, &game->partner);
        game->partner_in_turn = 1u;
    } else if (!in && game->partner_in_turn) {
        game->partner_in_turn = 0u;
        nt_player_slot_load(game, &saved);
    }
}

static NtPlayerSlot g_partner_scope; /* the primary player, parked while an action runs as the partner */

void nt_game_partner_enter(NtGame *game)
{
    if (!game || game->active_player_count < 2u || game->partner_in_turn) return;
    nt_player_slot_save(game, &g_partner_scope);
    nt_player_slot_load(game, &game->partner);
    game->partner_in_turn = 1u;
}

void nt_game_partner_leave(NtGame *game)
{
    if (!game || !game->partner_in_turn) return;
    nt_player_slot_save(game, &game->partner); /* what the action changed stays with the partner */
    game->partner_in_turn = 0u;
    nt_player_slot_load(game, &g_partner_scope);
}

static void player_draw(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    static NtPlayerSlot scratch;
    DrawDispatch *dispatch = (DrawDispatch *)context;
    const NtGame *game = dispatch ? dispatch->game : NULL;
    if (game && game->active_player_count > 1u &&
        handle.index == game->partner.player.index && handle.generation == game->partner.player.generation) {
        /* the queued fields (state, angle, frame) come from the partner's own slot */
        NtGame *g = (NtGame *)game; /* draw callbacks only read; the slot is restored before returning */
        PartnerShim shim;
        DrawDispatch d2 = *dispatch;
        shim.draw = dispatch->draw; shim.user = dispatch->user;
        d2.draw = partner_draw_shim; d2.user = &shim;
        nt_player_slot_save(g, &scratch);
        nt_player_slot_load(g, &g->partner);
        g->partner_in_turn = 1u;
        player_draw_in_turn(world, handle, &d2);
        g->partner_in_turn = 0u;
        nt_player_slot_load(g, &scratch);
        return;
    }
    player_draw_in_turn(world, handle, context);
}

static void player_destroy(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    (void)world; (void)handle; (void)context;
}

typedef enum ProjectileDestroyReason {
    PROJECTILE_DESTROY_WALL,
    PROJECTILE_DESTROY_OUTSIDE,
    PROJECTILE_DESTROY_LIFETIME,
    PROJECTILE_DESTROY_LEVEL,
    PROJECTILE_DESTROY_HIT
} ProjectileDestroyReason;

static int weapon_index_by_id(uint16_t id);
static void spawn_weapon_fx(NtGame *game, uint8_t kind, float x, float y,
    float vx, float vy, float rotation, uint16_t life_frames)
{
    NtGameShell *fx;
    if (!game) return;
    fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (!fx) return;
    memset(fx, 0, sizeof(*fx));
    fx->x = x; fx->y = y;
    fx->vx = vx; fx->vy = vy;
    fx->rotation = rotation;
    fx->life_frames = life_frames;
    fx->bullet_hit = kind;
}

/* Feathers (40) and leaves (41): Feather/Create_0.gml. Shot shells (42): Shell/Create_0.gml. */
static void spawn_death_debris(NtGame *game, uint8_t kind, unsigned count, float x, float y)
{
    const float base = rng_range(&game->rng, 0.0f, 360.0f);
    unsigned i;
    for (i = 0; i < count; ++i) {
        const bool shot = kind == 42u;
        const float ang = (shot ? base + (float)i * 90.0f :
            rng_range(&game->rng, 0.0f, 360.0f)) * NT_PI / 180.0f;
        const float speed = shot ? rng_range(&game->rng, 4.0f, 6.0f) :
            rng_range(&game->rng, 1.8f, 3.0f);
        spawn_weapon_fx(game, kind, x, y, cosf(ang) * speed,
            -sinf(ang) * speed - (shot ? 0.0f : rng_range(&game->rng, 0.9f, 1.2f)),
            rng_range(&game->rng, 0.0f, 360.0f),
            (uint16_t)rng_range(&game->rng, shot ? 90.0f : 150.0f, shot ? 120.0f : 180.0f));
    }
}

/* PopoShield/EliteShield Alarm_0 + Other_7: the 5-frame dissolve. No-op for other enemies. */
static void spawn_shield_end(NtGame *game, const NtGameEnemy *enemy, const NtEntity *entity)
{
    const char *name = enemy->source ? enemy->source->name : "";
    const bool elite = strcmp(name, "EliteShielder") == 0;
    if (!elite && strcmp(name, "Shielder") != 0) return;
    spawn_weapon_fx(game, elite ? 44u : 43u, entity->x, entity->y, 0.0f, 0.0f, 0.0f, 13u);
}

static void spawn_bubble_pop(NtGame *game, float x, float y)
{
    if (game->current_area_id == 101)
        spawn_weapon_fx(game, 45u, x, y, 0.0f, 0.0f, 0.0f, 10u);
}

static void spawn_bullet_hit(NtGame *game, const NtGameProjectile *projectile)
{
    /* Each projectile's spr_fade (Create_0.gml); bolts, splinters and explosives have none. */
    static const struct { const char *sprite; uint8_t variant, frames; } fade[] = {
        {"sprBullet2", 1u, 5u}, {"sprHeavyBullet", 2u, 4u}, {"sprUltraBullet", 3u, 4u},
        {"sprUltraShell", 4u, 5u}, {"sprSlugBullet", 5u, 4u}, {"sprHeavySlug", 6u, 4u},
        {"sprSuperFlakBullet", 7u, 9u}, {"sprRogueBullet", 8u, 4u},
        {"sprScorpionBullet", 9u, 3u}, {"sprFireShell", 1u, 5u}};
    const char *name = projectile->proj_sprite_id && projectile->proj_sprite_id <= NT_PROJ_SPRITE_COUNT ?
        nt_proj_sprite_names[projectile->proj_sprite_id - 1u] : "";
    NtGameShell *effect;
    size_t k;
    for (k = 0u; k < sizeof(fade) / sizeof(fade[0]); ++k)
        if (strcmp(name, fade[k].sprite) == 0) {
            spawn_weapon_fx(game, 59u, projectile->x, projectile->y, (float)fade[k].variant, 0.0f,
                atan2f(-projectile->vy, projectile->vx) * 180.0f / NT_PI,
                (uint16_t)((fade[k].frames * 5u + 1u) / 2u));
            return;
        }
    if (name[0] && strcmp(name, "sprBullet1") != 0 && strcmp(name, "sprBouncerBullet") != 0 &&
        !projectile->plasma) return;
    effect = (NtGameShell *)nt_ring_push(&game->decor_ring);
    memset(effect, 0, sizeof(*effect));
    effect->x = projectile->x;
    effect->y = projectile->y;
    effect->rotation = atan2f(-projectile->vy, projectile->vx) * 180.0f / NT_PI;
    effect->life_frames = (uint16_t)ceilf(
        (float)nt_projectile_visual_data.bullet_hit_frames /
        nt_projectile_visual_data.bullet_hit_speed);
    effect->bullet_hit = 1u;
}

static void release_projectile(NtGame *game, size_t index, ProjectileDestroyReason reason)
{
    NtHandle handle;
    NtGameProjectile *projectile = &game->projectile_storage[index];
    if (!projectile->hostile &&
        (reason == PROJECTILE_DESTROY_WALL || reason == PROJECTILE_DESTROY_HIT))
        spawn_bullet_hit(game, projectile);
    handle.index = (uint16_t)index;
    handle.generation = game->projectile_generations[index];
    if (nt_pool_release(&game->projectile_pool, handle)) {
        switch (reason) {
        case PROJECTILE_DESTROY_WALL: ++game->projectiles_destroyed_wall; break;
        case PROJECTILE_DESTROY_OUTSIDE: ++game->projectiles_destroyed_outside; break;
        case PROJECTILE_DESTROY_LIFETIME: ++game->projectiles_destroyed_lifetime; break;
        case PROJECTILE_DESTROY_LEVEL: ++game->projectiles_cleared_on_level; break;
        case PROJECTILE_DESTROY_HIT: break;
        }
    }
}

void nt_game_set_world_callbacks(NtGame *game,
    NtGameWallDestroyFn on_wall_destroy,
    NtGameSubCheckFn is_walkable, NtGameSubCheckFn is_wall, void *user)
{
    if (!game) return;
    game->world_on_wall_destroy = on_wall_destroy;
    game->world_is_walkable = is_walkable;
    game->world_is_wall = is_wall;
    game->world_cb_user = user;
}

void nt_game_set_floor_friction_cb(NtGame *game, NtGameFrictionFn cb)
{
    if (!game) return;
    game->world_floor_friction = cb;
}

void nt_game_set_explode_props_cb(NtGame *game, NtGameExplodePropsFn cb)
{
    if (!game) return;
    game->world_explode_dead_props = cb;
}

/* CrystalShield/Collision_projectile.gml: typ 1 changes team and direction, typ 2 is destroyed.
   The shield stops projectiles only; contact and explosions still hurt. */
static bool shield_blocks(NtGame *game, size_t index)
{
    NtGameProjectile *pr;
    const NtEntity *player = nt_game_player(game);
    if (!player || !game->projectile_used[index]) return false;
    pr = &game->projectile_storage[index];
    if (!pr->hostile || pr->area_effect) return false;
    if (pr->hostile == 4u || pr->hostile == 29u || pr->hostile == 14u || pr->hostile == 32u || pr->hostile == 15u || pr->hostile == 19u) {
        nt_game_destroy_projectile(game, index);
    } else {
        const float out_ang = atan2f(-(pr->y - player->y), pr->x - player->x);
        const float spd = hypotf(pr->vx, pr->vy);
        const float rspd = spd > 1.0f ? spd : 6.0f;
        pr->vx = cosf(out_ang) * rspd;
        pr->vy = -sinf(out_ang) * rspd;
        pr->visual_kind = pr->hostile;
        pr->hostile = 0u;
        if (pr->damage <= 0.0f) pr->damage = 3.0f;
        spawn_weapon_fx(game, 21u, pr->x, pr->y, 0.0f, 0.0f, out_ang * 180.0f / NT_PI, 8u);
    }
    return true;
}

/* Enemies whose Create_0.gml sets size >= 2 (scrMeltingCorpseExplosion: 3 meat explosions). */
static bool corpse_is_big(const char *name)
{
    static const char *const big[] = {
        "Anchor", "BanditBoss", "BecomeScrapBoss", "BigGenerator", "Crab", "CrownGuardian",
        "DogGuardian", "ExploGuardian", "FrogQueen", "GoldScorpion", "GoldSnowTank", "Guardian",
        "HostileHorror", "HyperCrystal", "InvLaserCrystal", "Jock", "LaserCrystal", "Last",
        "LightningCrystal", "MaggotSpawn", "Nothing", "Nothing2", "PopoFreak", "Ratking",
        "RhinoFreak", "Scorpion", "ScrapBoss", "SnowBot", "SnowTank", "TechnoMancer", "Van", "YVBoss" };
    size_t i;
    if (!name) return false;
    for (i = 0; i < sizeof(big) / sizeof(big[0]); ++i)
        if (strcmp(name, big[i]) == 0) return true;
    return false;
}

/* scrPowers.gml:464-510. MeltSplat decal is still pending. */
static void melting_explode(NtGame *game, float x, float y, bool big)
{
    const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
    unsigned ring, i;
    const unsigned rings = (tb ? 1u : 0u) + (big ? 1u : 0u);
    spawn_blood_streaks(game, x, y, 0.0f);
    for (ring = 0u; ring < rings; ++ring) {
        const float base = rng_range(&game->rng, 0.0f, 360.0f);
        for (i = 0u; i < 3u; ++i) {
            const float a = (base + 120.0f * (float)i) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, x + cosf(a) * 24.0f, y - sinf(a) * 24.0f, NT_EXPLO_MEAT);
        }
    }
    if (!big) nt_game_spawn_explosion_typed(game, x, y, NT_EXPLO_MEAT);
}

static void melting_explode_dead_prop_cb(void *ctx, float x, float y)
{
    NtGame *game = (NtGame *)ctx;
    if (!game) return;
    melting_explode(game, x, y, false);
}

bool nt_game_try_snowbot_pickup_car(NtGame *game, float car_x, float car_y, float radius, bool is_red_car)
{
    /* SnowBot/Collision_Car.gml:1-33: SnowBot picks up Car/FrozenCar -> transforms into SnowBotCar! */
    const NtEnemyData *car_bot = enemy_data_named("SnowBotCar");
    size_t i;
    if (!game || !car_bot) return false;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *en = &game->enemy_storage[i];
        NtEntity *ent;
        if (!game->enemy_used[i] || !en->active || en->dead || !en->source) continue;
        if (strcmp(en->source->name, "SnowBot") != 0) continue;
        ent = nt_entity_get(&game->entities, en->entity);
        if (!ent || ent->state != NT_ENTITY_ALIVE) continue;
        if (hypotf(ent->x - car_x, ent->y - car_y) <= radius) {
            en->source = car_bot;
            en->alarm_ticks = 40u; /* SnowBot/Collision_Car.gml:8 */
            emit_sfx(game, NT_SND_sndSnowBotPickup, NT_SFX_PLAY);
            en->animation_state = NT_GAME_STATE_IDLE;
            en->image_index = 0.0f;
            en->ammo = 1u; /* Carrying car so SnowBotCar/Alarm_1.gml throws CarThrow! */
            en->melee_damage = 0.0f; /* SnowBot/Collision_Car.gml:25 */
            en->walk_ticks = 0u; /* SnowBot/Collision_Car.gml:29 */
            en->rage = 0u;
            en->variant = is_red_car ? 1u : 0u;
            en->anim_extra_ticks = 10u; /* SnowBot/Collision_Car.gml: alarm[2] = 4 / 0.4 */
            ent->vx = 0.0f;
            ent->vy = 0.0f;
            return true;
        }
    }
    return false;
}

void nt_game_spawn_trap_fire(NtGame *game, float x, float y, float angle_degrees)
{
    if (!game) return;
    (void)spawn_enemy_projectile(game, x, y, angle_degrees, 6.0f, 1.0f, 1.0f, 22u);
}

const NtExplosionSpec nt_explosion_data[NT_EXPLO_COUNT] = {
    /* kind,            rad,   dmg,  kb,   life, decor, walls, scorch, hurts_pl, clr_proj */
    /* rad = half the collision mask (mskExplosion 64x64, mskSmallExplosion 24x24, mskPopoExplo 96x96,
       sprMeatExplosion 32x32); the hit test is a box, as GML's mask overlap. */
    { NT_EXPLO_NORMAL, 32.0f,  5.0f, 6.0f, 23u,   3u,    1u,    1u,     1u,       0u },
    { NT_EXPLO_SMALL,  12.0f,  5.0f, 4.0f, 18u,  25u,    1u,    0u,     1u,       0u },
    { NT_EXPLO_GREEN,  32.0f, 12.0f, 6.0f, 23u,  26u,    1u,    1u,     1u,       0u },
    { NT_EXPLO_POPO,   48.0f,  8.0f, 6.0f, 22u,  11u,    1u,    0u,     1u,       1u },
    { NT_EXPLO_MEAT,   16.0f,  4.0f, 4.0f, 18u,  27u,    0u,    0u,     0u,       1u },
    { NT_EXPLO_PLASMA,      16.0f, 10.0f, 2.0f, 18u,  30u,    0u,    0u,     0u,       0u },
    { NT_EXPLO_ROGUE_BLAST,  30.0f,  8.0f, 6.0f, 18u,  33u,    1u,    1u,     0u,       1u },
    { NT_EXPLO_ROGUE_STRIKE, 30.0f,  8.0f, 6.0f, 18u,  33u,    1u,    1u,     1u,       1u },
    { NT_EXPLO_ROGUE_STRIKE_TB, 54.0f, 8.0f, 6.0f, 18u, 33u,  1u,    1u,     1u,       1u }
};
