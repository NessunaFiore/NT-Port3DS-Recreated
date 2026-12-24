/* The frame step, sound and draw emission.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* The per-player parts of step_core, in the order step_core runs them. The second player runs the same code
   with its own state swapped into the NtGame fields (Hito 12). */
static void player_swap_weapons(NtGame *game, NtGameInput input)
{
    if (input.change_weapon && nt_slice_weapon_count) {
        if (game->debug_map_active || game->debug_run_godmode) {
            game->weapon_index = (game->weapon_index + 1u) % nt_slice_weapon_count;
            game->reload_frames = 0u;
        } else if (game->secondary_weapon_id != 0u) {
            /* scripts/scrSwapWeps/scrSwapWeps.gml:1-18: swap primary <-> secondary. */
            const NtWeaponData *old_primary = current_weapon(game);
            const int sec_index = weapon_index_by_id(game->secondary_weapon_id);
            if (old_primary && sec_index >= 0) {
                const uint16_t old_reload = game->reload_frames;
                const uint8_t old_cursed = game->primary_cursed;
                game->weapon_index = (size_t)sec_index;
                game->secondary_weapon_id = old_primary->id;
                game->reload_frames = game->secondary_reload_frames;
                game->secondary_reload_frames = old_reload;
                game->primary_cursed = game->secondary_cursed;
                game->secondary_cursed = old_cursed;
            }
        }
    }
}

static void player_health_fx(NtGame *game)
{
    if (game->player_invulnerability_ticks) --game->player_invulnerability_ticks;
    {
        const NtEntity *hp_p = nt_game_player(game);
        if (hp_p) {
            const float cur_hp = hp_p->hp > 0 ? (float)hp_p->hp : 0.0f;
            if (game->player_last_hp > cur_hp) {
                game->player_last_hp -= 0.12f;
                if (game->player_last_hp < cur_hp) game->player_last_hp = cur_hp;
            } else {
                game->player_last_hp = cur_hp;
            }
        }
    }
}

static void player_recoil_decay(NtGame *game)
{
    if (game->secondary_recoil > 0.0f)
        game->secondary_recoil = game->secondary_recoil > 1.0f ? game->secondary_recoil - 1.0f : 0.0f;
    else if (game->secondary_recoil < 0.0f)
        game->secondary_recoil = game->secondary_recoil < -1.0f ? game->secondary_recoil + 1.0f : 0.0f;
    if (game->weapon_recoil > 0.0f) {
        game->weapon_recoil -= 1.0f; /* Player/Draw_0.gml:138, timescale 1 per logic tick. */
        if (game->weapon_recoil < 0.0f) game->weapon_recoil = 0.0f;
    } else if (game->weapon_recoil < 0.0f) {
        game->weapon_recoil += 1.0f;
        if (game->weapon_recoil > 0.0f) game->weapon_recoil = 0.0f;
    }
}

static void player_reload_tick(NtGame *game)
{
    if (game->reload_frames) {
        /* Y.V. (+20% reload speed, Player/Step_0.gml:472-473) + Stress (:482) */
        NtPlayerState *ps = &game->players[0];
        float rate = (ps->active && ps->reload_scale > 0.0f) ? ps->reload_scale : 1.0f;
        unsigned dec;
        if (nt_game_has_mutation(game, NT_MUT_STRESS)) {
            const NtEntity *pl = nt_game_player(game);
            if (pl && game->player_max_hp > 0.0f && (float)pl->hp < game->player_max_hp) {
                /* Player/Step_0.gml: _stress = 1 - hp / max_hp, so a headless Chicken (0 HP) reloads at double speed. */
                rate += (game->player_max_hp - (pl->hp > 0 ? (float)pl->hp : 0.0f)) / game->player_max_hp;
            }
        }
        ps->reload_accum += rate;
        dec = (unsigned)floorf(ps->reload_accum);
        ps->reload_accum -= (float)dec;
        if (dec > 0u)
            game->reload_frames = game->reload_frames > dec ? (uint16_t)(game->reload_frames - dec) : 0u;
        if (!game->reload_frames) { /* Player/Step_0.gml:503-507 */
            emit_sfx(game, nt_game_reload_sound(current_weapon(game)), NT_SFX_PLAY);
            spawn_reload_casings(game, current_weapon(game));
        }
    }
    if (game->secondary_reload_frames) {
        NtPlayerState *ps = &game->players[0];
        float rate = (ps->active && ps->reload_scale > 0.0f) ? ps->reload_scale : 1.0f;
        unsigned dec;
        ps->secondary_reload_accum += rate;
        dec = (unsigned)floorf(ps->secondary_reload_accum);
        ps->secondary_reload_accum -= (float)dec;
        if (dec > 0u)
            game->secondary_reload_frames = game->secondary_reload_frames > dec ?
                (uint16_t)(game->secondary_reload_frames - dec) : 0u;
        if (!game->secondary_reload_frames && game->player_race_id == NT_RACE_STEROIDS) {
            /* Player/Step_0.gml:513-519 */
            const NtWeaponData *b = nt_weapon_by_id(game->secondary_weapon_id);
            emit_sfx(game, nt_game_reload_sound(b), NT_SFX_PLAY);
            spawn_reload_casings(game, b);
        }
    }
}

static void step_core(NtGame *game, NtGameInput input)
{
    bool p0_down = false; /* co-op: player 0 is dead but the partner plays on */
    if (!game) return;
    if (game->mutation_screen_active || game->crown_screen_active) return; /* Paused while choosing mutation/crown. */
    ++game->run_ticks;
    {
        const NtEntity *alive = nt_game_player(game);
        if (game->win_state == NT_WIN_NONE && !game->game_over &&
            !game->player_death_animation_ticks && (!alive || alive->hp > 0 ||
             (game->players[0].active && game->players[0].headless)))
            ++game->play_ticks;
    }
    if (game->venuz_ammo_ticks) {
        const uint8_t at = decide_ammo_type(game, true);
        --game->venuz_ammo_ticks;
        (void)add_pickup_typed(game, NT_PICKUP_AMMO,
            game->venuz_ammo_x + rng_range(&game->rng, -5.0f, 5.0f),
            game->venuz_ammo_y + rng_range(&game->rng, -5.0f, 5.0f),
            14.0f, 0u, (int16_t)nt_game_ammo_pickup_amount(game, at), at);
    }
    /* VenuzWeaponSpawn/Step_0.gml: scrWeaponPickupCreate(scrDecideWep(6)), motion_add(random, 10). */
    if (game->venuz_weapon_ticks) {
        const uint16_t wid = nt_game_decide_weapon(game, 6, false);
        --game->venuz_weapon_ticks;
        if (spawn_weapon_pickup(game, game->venuz_weapon_x, game->venuz_weapon_y, wid, true, false, false)) {
            size_t pk;
            for (pk = NT_GAME_PICKUP_CAPACITY; pk-- > 0u;)
                if (game->pickup_used[pk] && game->pickup_storage[pk].type == NT_PICKUP_WEAPON) {
                    const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                    game->pickup_storage[pk].vx = cosf(a) * 10.0f;
                    game->pickup_storage[pk].vy = -sinf(a) * 10.0f;
                    break;
                }
        }
    }
    /* ProtoStatue/Step_0.gml:14-27 animation; its rads arrive through update_rads. */
    if (game->proto_statue_hurt) --game->proto_statue_hurt;
    if (game->ice_flower_hurt) --game->ice_flower_hurt;
    if (game->proto_statue_dead && game->proto_statue_dead_anim < 2.0f) game->proto_statue_dead_anim += 0.4f;
    if (game->venus_car_repaired && game->venus_car_anim < 7.0f) game->venus_car_anim += 0.4f;
    if (game->proto_statue_active) {
        if (game->proto_statue_charged) game->proto_statue_canim += 0.4f;
        if (game->proto_statue_opened && game->proto_statue_anim < 40.0f &&
            game->proto_statue_anim < (float)((game->proto_statue_rad + 1u) / 2u * 3u + 3u))
            game->proto_statue_anim += 0.4f;
    }
    touch_vault_crown(game);
    service_maggot_bursts(game);
    service_hostile_projectiles(game);
    update_corpses(game);
    update_rads(game);
    if (game->level_up_fx_ticks > 0u) --game->level_up_fx_ticks;
    update_popups(game);
    if ((game->run_ticks & 7u) == 0u && !game->debug_map_active) {
        NtEntity *stuck = nt_entity_get(&game->entities, game->player);
        float sx = stuck ? stuck->x : 0.0f, sy = stuck ? stuck->y : 0.0f;
        if (stuck && stuck->hp > 0 && blocked(game, sx, sy) && find_free_spot(game, &sx, &sy)) {
            stuck->x = sx;
            stuck->y = sy;
        }
    }
    game->input = input;
    {
        const NtEntity *player = nt_game_player(game);
        /* Chicken Hard to Kill (Player/Step_0.gml:232-286): do NOT trigger game_over while headless! */
        const bool chicken_headless = game->players[0].active && game->players[0].headless != 0u;
        /* Co-op: the run ends when BOTH players are down. While the partner lives, a fallen player 0 just sits out. */
        const bool team_alive = game->active_player_count > 1u && partner_alive(game);
        p0_down = player && player->hp <= 0 && !chicken_headless && team_alive;
        if (player && player->hp <= 0 && !chicken_headless && !team_alive) {
            if (game->player_death_animation_ticks) {
                --game->player_death_animation_ticks;
                if (!game->player_death_animation_ticks) game->game_over = true;
            } else game->game_over = true;
            /* Build-only restart confirmation; GameOver buttons/menu are not ported. */
            if (game->game_over && input.fire_pressed) restart_simple_level(game);
            return;
        }
    }
    if (!p0_down) player_swap_weapons(game, input);
    {
        size_t oc_i;
        for (oc_i = 0; oc_i < game->opened_chest_count && oc_i < NT_GAME_OPENED_CHEST_CAPACITY; ++oc_i) {
            NtGameOpenedChest *oc = &game->opened_chests[oc_i];
            if (!oc->active || oc->frame_count <= 1u) continue;
            if (oc->image_index < (float)(oc->frame_count - 1u)) {
                oc->image_index += 0.4f; /* objects/ChestOpen/Create_0.gml:1 */
                if (oc->image_index >= (float)(oc->frame_count - 1u))
                    oc->image_index = (float)(oc->frame_count - 1u);
            }
        }
    }
    player_health_fx(game);
    nt_entity_update_all(&game->entities, game);
    game->ai_ref_valid = 0u;
    update_bosses(game);
    rebuild_enemy_grid(game);
    resolve_enemy_player_contacts(game);
    update_projectiles(game);
    update_blasts(game);
    service_enemy_queue(game);
    service_pending_pickup(game);
    service_want_popo(game);
    update_portal(game);
    update_drop_pickups(game);
    update_ability_entities(game);
    update_decor(game);
    player_recoil_decay(game);
    if (!p0_down) {
        try_fire(game);
        update_weapon_bursts(game);
    }
    update_beams(game);
    update_crown_pet(game);
    update_curses(game);
    update_proto_chest(game);
    {   /* Player/Step_0.gml:458-468: golden weapons sparkle. */
        const NtWeaponData *gw = current_weapon(game);
        const NtEntity *gp = nt_entity_get_const(&game->entities, game->player);
        if (gp && gw && gw->is_golden &&
            nt_rng_bounded(&game->rng, 11u + nt_rng_bounded(&game->rng, 30u)) <= 2u) {
            const float r = game->aim_degrees * NT_PI / 180.0f;
            spawn_weapon_fx(game, 57u,
                gp->x + rng_range(&game->rng, -6.0f, 6.0f) + cosf(r) * 4.0f,
                gp->y + rng_range(&game->rng, -6.0f, 6.0f) - sinf(r) * 4.0f, 0.0f, 0.0f, 0.0f, 13u);
        }
    }
    if (!p0_down) player_reload_tick(game);
}

const NtEntity *nt_game_player(const NtGame *game)
{
    const NtEntity *a, *b;
    if (!game) return NULL;
    a = nt_entity_get_const(&game->entities, game->player);
    if (game->active_player_count < 2u || !game->ai_ref_valid) return a;
    /* An enemy is updating in co-op: it answers to the nearest living player (a tie goes to player 0). */
    b = nt_entity_get_const(&game->entities, game->partner.player);
    if (!b || b->hp <= 0) return a;
    if (!a || a->hp <= 0) return b;
    {
        const float ax = a->x - game->ai_ref_x, ay = a->y - game->ai_ref_y;
        const float bx = b->x - game->ai_ref_x, by = b->y - game->ai_ref_y;
        return (bx * bx + by * by < ax * ax + ay * ay) ? b : a;
    }
}

const NtEntity *nt_game_player_n(const NtGame *game, unsigned index)
{
    if (!game || index >= game->active_player_count) return NULL;
    return nt_entity_get_const(&game->entities, index == 0u ? game->player : game->partner.player);
}

const NtEntity *nt_game_camera_target(const NtGame *game, unsigned local)
{
    const NtEntity *own, *other;
    if (!game) return NULL;
    if (game->active_player_count < 2u) return nt_entity_get_const(&game->entities, game->player);
    own = nt_game_player_n(game, local ? 1u : 0u);
    other = nt_game_player_n(game, local ? 0u : 1u);
    if (own && (own->hp > 0 || !other || other->hp <= 0)) return own; /* a downed player watches the other */
    return other ? other : nt_entity_get_const(&game->entities, game->player);
}

static void ai_ref_at(NtGame *game, float x, float y)
{
    game->ai_ref_x = x;
    game->ai_ref_y = y;
    game->ai_ref_valid = 1u;
}

/* Runs fn for player 0 and then, in co-op, for the partner swapped in as the player in turn. */
static void for_each_player(NtGame *game, void (*fn)(NtGame *, void *), void *arg)
{
    static NtPlayerSlot saved;
    uint8_t ai_ref;
    if (game->active_player_count < 2u || game->partner_in_turn) { fn(game, arg); return; }
    /* "the player in turn" must mean that player, not whoever is nearest to the enemy being updated */
    ai_ref = game->ai_ref_valid;
    game->ai_ref_valid = 0u;
    fn(game, arg);
    nt_player_slot_save(game, &saved);
    nt_player_slot_load(game, &game->partner);
    game->partner_in_turn = 1u;
    fn(game, arg);
    game->partner_in_turn = 0u;
    nt_player_slot_save(game, &game->partner);
    nt_player_slot_load(game, &saved);
    game->ai_ref_valid = ai_ref;
}

typedef struct { float x, y, radius, damage, angle; unsigned immunity; const char *cause; bool hit; } Hazard;

static void hazard_hurt_one(NtGame *game, void *arg)
{
    Hazard *h = (Hazard *)arg;
    const NtEntity *pl = nt_game_player(game);
    float angle;
    if (!pl || hypotf(pl->x - h->x, pl->y - h->y) > h->radius) return;
    if (game->active_player_count > 1u && pl->hp <= 0) return; /* a ghost */
    if ((h->immunity & NT_HAZARD_FROG) && game->player_race_id == NT_RACE_FROG) return;
    if ((h->immunity & NT_HAZARD_BOILING_VEINS) && nt_game_has_mutation(game, NT_MUT_BOILING_VEINS) && pl->hp <= 4)
        return;
    angle = isnan(h->angle) ? atan2f(-(pl->y - h->y), pl->x - h->x) * 180.0f / NT_PI : h->angle;
    h->hit = true;
    game->damage_source = h->cause;
    (void)nt_game_damage_player(game, h->damage, angle);
}

static bool hazard_hurt(NtGame *game, float x, float y, float radius, float damage, float angle,
    unsigned immunity, const char *cause)
{
    Hazard h;
    h.x = x; h.y = y; h.radius = radius; h.damage = damage; h.angle = angle;
    h.immunity = immunity; h.cause = cause; h.hit = false;
    for_each_player(game, hazard_hurt_one, &h);
    return h.hit;
}

static void ai_pre_update(NtEntityWorld *world, const NtEntity *entity, void *context)
{
    NtGame *game = (NtGame *)context;
    (void)world;
    if (!game) return;
    if (entity->type == NT_GAME_ENTITY_TYPE_PLAYER) { game->ai_ref_valid = 0u; return; }
    game->ai_ref_x = entity->x;
    game->ai_ref_y = entity->y;
    game->ai_ref_valid = 1u;
}

/* The second player's turn: swap it into the fields, run its per-player steps, swap it back. */
static void step_partner_turn(NtGame *game, NtGameInput input)
{
    static NtPlayerSlot first; /* static: the slot is big and nt_game_step2 may run deep in the call stack */
    NtEntity *pl;
    if (game->active_player_count < 2u || game->mutation_screen_active || game->crown_screen_active) return;
    nt_player_slot_save(game, &first);
    nt_player_slot_load(game, &game->partner);
    game->partner_in_turn = 1u;
    game->input = input;
    pl = nt_entity_get(&game->entities, game->player);
    if (pl && pl->hp > 0) {
        if (input.pickup_pressed) (void)nt_game_pickup_nearest(game);
        player_swap_weapons(game, input);
        player_health_fx(game);
        {
            const uint32_t uses = game->players[0].ability_uses;
            player_update(&game->entities, game->player, game);
            emit_ability_sfx(game, input, uses); /* the partner's ability is heard too */
        }
        if (game->portal_active && !game->portal_entering && !game->portal_spawn_ticks) {
            /* Adaptation: when the partner reaches the exit portal the whole team goes through it. */
            NtEntity *p0 = nt_entity_get(&game->entities, first.player);
            if (p0 && p0->hp > 0 && fabsf(game->portal_x - pl->x) <= 16.0f + nt_player_mask_extents[0] &&
                fabsf(game->portal_y - pl->y) <= 16.0f + nt_player_mask_extents[2]) {
                p0->x = game->portal_x;
                p0->y = game->portal_y;
            }
        }
        resolve_enemy_player_contacts(game);
        player_recoil_decay(game);
        try_fire(game);
        update_weapon_bursts(game);
        player_reload_tick(game);
    }
    game->partner_in_turn = 0u;
    nt_player_slot_save(game, &game->partner);
    nt_player_slot_load(game, &first);
}
