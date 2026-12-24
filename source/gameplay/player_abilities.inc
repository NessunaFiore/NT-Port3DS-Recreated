/* Player abilities as objects: components every mutant may carry (shield, telekinesis, bleed, roll) and one
   ability class per mutant, picked from a table in order.
   Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

typedef struct NtAbilityAct {
    NtGame *game;
    NtEntity *player;
    NtPlayerState *ps;
} NtAbilityAct;

static void ability_shield(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    if (ps->shield_active) {
        size_t pi, ei;
        /* Crystal Ultra B: Juggernaut (CrystalShield/Step_2.gml:12): slow move while shielding! */
        if (nt_game_has_ultra(game, NT_RACE_CRYSTAL, 2u)) {
            player->vx *= 0.5f;
            player->vy *= 0.5f;
        } else {
            player->vx = 0.0f;
            player->vy = 0.0f;
        }
        /* time += 1.6 (+1 with Throne Butt) up to 60: 38 ticks, or 24. */
        ps->shield_time += nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 2.6f : 1.6f;
        for (pi = 0; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
            const NtGameProjectile *pr;
            if (!game->projectile_used[pi]) continue;
            pr = &game->projectile_storage[pi];
            if (hypotf(pr->x - player->x, pr->y - player->y) <= 22.0f)
                if (shield_blocks(game, pi)) ++game->events.uniq; /* DEFLECTS */
        }
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            NtGameEnemy *en = &game->enemy_storage[ei];
            NtEntity *ee;
            if (!game->enemy_used[ei] || !en->active || en->dead) continue;
            ee = nt_entity_get(&game->entities, en->entity);
            if (ee && hypotf(ee->x - player->x, ee->y - player->y) <= 24.0f) {
                const float out_ang = atan2f(-(ee->y - player->y), ee->x - player->x);
                ee->vx = cosf(out_ang) * 4.0f;
                ee->vy = -sinf(out_ang) * 4.0f;
            }
        }
        /* Releasing ends the shield, except with Throne Butt: then it runs out and teleports. */
        if ((!game->input.ability_held && !nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)) ||
            ps->shield_time >= 60.0f) {
            /* Crystal Throne Butt (CrystalShield/Other_11.gml:2, Step_2.gml:30,90): teleport toward aim! */
            if (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)) {
                const float tr = game->aim_degrees * NT_PI / 180.0f;
                float dist_try;
                for (dist_try = 96.0f; dist_try >= 16.0f; dist_try -= 8.0f) {
                    const float tx = player->x + cosf(tr) * dist_try;
                    const float ty = player->y - sinf(tr) * dist_try;
                    if (!blocked(game, tx, ty)) {
                        player->x = tx; player->y = ty;
                        spawn_weapon_fx(game, 19u, tx, ty, 0.0f, 0.0f, 0.0f, 10u);
                        break;
                    }
                }
            }
            ps->shield_active = 0u;
            ps->shield_disappearing = 10u; /* 6 frames at 0.6 */
            ps->ability_state = NT_ABILITY_COOLDOWN;
        }
    } else if (ps->shield_disappearing > 0u) {
        --ps->shield_disappearing;
        if (ps->shield_disappearing == 0u) {
            ps->shield_time = 0.0f;
            ps->ability_state = NT_ABILITY_READY;
        }
    }
}

static void ability_telekinesis(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    if (ps->telekinesis_active) {
        size_t k;
        ++game->events.uniq; /* TELEKINESIS time */
        /* Eyes Throne Butt (scrEyesTelekinesis.gml:14): double telekinesis strength! */
        const float str = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 2.0f : 1.0f;
        if (ps->ability_state != NT_ABILITY_ACTIVE) {
            ps->ability_state = NT_ABILITY_ACTIVE;
            ++ps->ability_uses;
        }
        for (k = 0; k < NT_GAME_PROJECTILE_CAPACITY; ++k) {
            NtGameProjectile *pr;
            float dx, dy, d;
            if (!game->projectile_used[k]) continue;
            pr = &game->projectile_storage[k];
            if (pr->slash || pr->area_effect) continue;
            if (!pr->hostile && nt_game_has_ultra(game, NT_RACE_EYES, 1u)) {
                /* Projectile Style: own shots are pulled to 8 px around Eyes, keeping their speed. */
                const float spd = hypotf(pr->vx, pr->vy);
                if (spd > 0.01f) {
                    const float ux = pr->vx / spd, uy = pr->vy / spd;
                    pr->x += (player->x + ux * 8.0f - pr->x) * 0.6f;
                    pr->y += (player->y + uy * 8.0f - pr->y) * 0.6f;
                    if (spd < 16.0f && pr->friction > 0.0f) {
                        pr->vx = ux * (spd + pr->friction);
                        pr->vy = uy * (spd + pr->friction);
                    }
                }
            }
            dx = pr->x - player->x; dy = pr->y - player->y;
            d = hypotf(dx, dy);
            if (d > 0.5f) { /* every projectile is pushed away, on screen or not */
                const float lx = (dx / d) * str, ly = (dy / d) * str;
                if (!blocked(game, pr->x + lx, pr->y)) pr->x += lx;
                if (!blocked(game, pr->x, pr->y + ly)) pr->y += ly;
            }
        }
        for (k = 0; k < NT_GAME_ENEMY_CAPACITY; ++k) {
            NtGameEnemy *en = &game->enemy_storage[k];
            NtEntity *ee;
            float dx, dy, d;
            if (!game->enemy_used[k] || !en->active || en->dead) continue;
            /* enemy, chestprop and RadChest are attracted; other props are not. */
            if (en->is_prop && !(en->source && en->source->name && strstr(en->source->name, "Chest")))
                continue;
            ee = nt_entity_get(&game->entities, en->entity);
            if (!ee) continue;
            dx = player->x - ee->x; dy = player->y - ee->y;
            d = hypotf(dx, dy);
            if (d > 4.0f && fabsf(dx) <= 160.0f && fabsf(dy) <= 120.0f) {
                const float lx = (dx / d) * str, ly = (dy / d) * str;
                if (!blocked(game, ee->x + lx, ee->y)) ee->x += lx;
                if (!blocked(game, ee->x, ee->y + ly)) ee->y += ly;
            }
        }
        for (k = 0; k < NT_GAME_PICKUP_CAPACITY; ++k) {
            NtGamePickup *pk;
            float dx, dy, d;
            if (!game->pickup_used[k]) continue;
            pk = &game->pickup_storage[k];
            if (!pk->active) continue;
            dx = player->x - pk->x; dy = player->y - pk->y;
            d = hypotf(dx, dy);
            if (d > 2.0f && fabsf(dx) <= 160.0f && fabsf(dy) <= 120.0f) {
                const float lx = (dx / d) * str, ly = (dy / d) * str;
                if (!blocked(game, pk->x + lx, pk->y)) pk->x += lx;
                if (!blocked(game, pk->x, pk->y + ly)) pk->y += ly;
            }
        }
        for (k = 0; k < NT_GAME_RAD_CAPACITY; ++k) {
            NtGameRad *rd = &game->rad_storage[k];
            float dx, dy, d;
            if (!game->rad_used[k] || !rd->active) continue;
            dx = player->x - rd->x; dy = player->y - rd->y;
            d = hypotf(dx, dy);
            if (d > 2.0f && fabsf(dx) <= 160.0f && fabsf(dy) <= 120.0f) {
                const float lx = (dx / d) * str, ly = (dy / d) * str;
                if (!blocked(game, rd->x + lx, rd->y)) rd->x += lx;
                if (!blocked(game, rd->x, rd->y + ly)) rd->y += ly;
            }
        }
    } else if (ps->race_id == NT_RACE_EYES && ps->ability_state == NT_ABILITY_ACTIVE) {
        ps->ability_state = NT_ABILITY_READY;
    }
}

static void ability_chicken_bleed(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    if (ps->race_id == NT_RACE_CHICKEN && ps->headless) {
        if (player->hp > 0) {
            emit_sfx(game, NT_SND_sndChickenHeadlessLoop, NT_SFX_STOP);
            emit_sfx(game, NT_SND_sndChickenRegenHead, NT_SFX_PLAY);
            ps->headless = 0u;
            ps->bleed_ticks = 0u;
        } else {
            ++ps->bleed_ticks;
            ++game->events.uniq; /* HEADLESS time */
            if (ps->bleed_ticks >= 150u) {
                const NtPlayableCharacter *ch = nt_playable_character_by_id(ps->race_id);
                ps->headless = 0u;
                emit_sfx(game, NT_SND_sndChickenHeadlessLoop, NT_SFX_STOP); /* Player/Destroy_0.gml:69 */
                game->player_death_animation_ticks = ch ? ch->dead_ticks : 15u;
                ++game->player_deaths;
            }
        }
    }
}

static void ability_fish_roll_start(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    if (ps->race_id == NT_RACE_FISH && ps->roll_ticks == 0u && (game->input.ability_pressed ||
        (game->input.ability_held && nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)))) {
        float rdx = player->vx, rdy = player->vy, rlen = hypotf(rdx, rdy);
        if (rlen < 1.0f) {
            const float rad = game->aim_degrees * NT_PI / 180.0f;
            rdx = cosf(rad); rdy = -sinf(rad);
        } else { rdx /= rlen; rdy /= rlen; }
        ps->roll_dir_x = rdx; ps->roll_dir_y = rdy;
        ps->roll_ticks = 14u; /* 40 degrees per tick until 540 */
        ps->roll_angle = 0.0f;
        ps->ability_state = NT_ABILITY_ACTIVE;
        ++ps->ability_uses;
        ++game->events.uniq; /* ROLLS */
        spawn_weapon_fx(game, 19u, player->x, player->y, 0.0f, 0.0f, 0.0f, 10u);
    }
}

static void ability_fish_roll(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    if (ps->roll_ticks > 0u) {
        const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
        const float rspd = tb ? 6.5f : 6.0f;
        if (tb) {
            /* Water Boost: rolls while held and can be steered. */
            if (fabsf(game->input.move_x) > 0.1f || fabsf(game->input.move_y) > 0.1f) {
                const float ml = hypotf(game->input.move_x, game->input.move_y);
                ps->roll_dir_x = game->input.move_x / ml;
                ps->roll_dir_y = game->input.move_y / ml;
            }
            ps->roll_ticks = game->input.ability_held ? 2u : 1u;
        }
        player->vx = ps->roll_dir_x * rspd;
        player->vy = ps->roll_dir_y * rspd;
        ps->roll_angle += 40.0f;
        if (ps->roll_angle >= 360.0f) ps->roll_angle -= 360.0f;
        --ps->roll_ticks;
        if (ps->roll_ticks == 0u) {
            ps->roll_angle = 0.0f;
            ps->ability_state = NT_ABILITY_READY;
        }
    }
}

static bool crystal_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_CRYSTAL;
}

static void crystal_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    /* scrPowers.gml:28-40: Shield starts ONLY on fresh press (no infinite re-trigger while held),
       plus shield_disappearing cooldown fade (CrystalShield/Step_2.gml:83-94). */
    if (game->input.ability_pressed && !ps->shield_active && ps->shield_disappearing == 0u) {
        ps->shield_active = 1u;
        ps->shield_time = 0.0f;
        ps->ability_state = NT_ABILITY_ACTIVE;
        ++ps->ability_uses;
        nt_game_add_screenshake(game, 5.0f); /* CrystalShield/Create_0.gml */
        spawn_weapon_fx(game, 19u, player->x, player->y, 0.0f, 0.0f, 0.0f, 10u);
    }
}

static bool fish_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_FISH;
}

static void fish_ability(NtAbilityAct *self)
{
    (void)self;
    /* Triggered and stepped above in roll_ticks block (zero 1-frame latency). */
}

static bool melting_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_MELTING;
}

static void melting_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    if (ps->ability_timer > 0u) {
        --ps->ability_timer;
        if (ps->ability_timer == 0u) ps->ability_state = NT_ABILITY_READY;
    }
    if (game->input.ability_pressed) {
        /* scrPowers.gml:87-115: needs an enemy or a portal; only corpses that stopped animating. */
        size_t ci, ei;
        bool exploded_any = false, allowed = false;
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei)
            if (game->enemy_used[ei] && game->enemy_storage[ei].active &&
                !game->enemy_storage[ei].dead && !game->enemy_storage[ei].is_prop) allowed = true;
        for (ei = 0; ei < NT_GAME_PORTAL_CAPACITY; ++ei)
            if (game->portal_storage[ei].active) allowed = true;
        for (ci = 0; allowed && ci < NT_GAME_CORPSE_CAPACITY; ++ci) {
            NtGameCorpse *cp = &game->corpse_storage[ci];
            if (!cp->active || !cp->animation_done) continue;
            if (fabsf(cp->x - player->x) > 160.0f || fabsf(cp->y - player->y) > 120.0f) continue;
            melting_explode(game, cp->x, cp->y, corpse_is_big(cp->name));
            ++game->events.uniq; /* EXPLODED */
            cp->active = 0u;
            exploded_any = true;
        }
        if (allowed && game->world_explode_dead_props &&
            game->world_explode_dead_props(game->world_cb_user, player->x, player->y,
                160.0f, 120.0f, melting_explode_dead_prop_cb, game) > 0u) {
            exploded_any = true;
        }
        /* Brain Capacity: live enemies with <= 5 HP explode too. */
        if (allowed && nt_game_has_ultra(game, NT_RACE_MELTING, 1u)) {
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *ee;
                if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (!ee || ee->hp <= 0 || ee->hp > 5) continue;
                if (fabsf(ee->x - player->x) > 160.0f || fabsf(ee->y - player->y) > 120.0f) continue;
                melting_explode(game, ee->x, ee->y,
                    corpse_is_big(en->source ? en->source->name : NULL));
                (void)nt_game_damage_enemy(game, en->entity, 99.0f, 0.0f, 0.0f);
                exploded_any = true;
            }
        }
        if (exploded_any) {
            ps->ability_state = NT_ABILITY_ACTIVE;
            ps->ability_timer = 8u;
            ++ps->ability_uses;
        }
    }
}

static bool eyes_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_EYES;
}

static void eyes_ability(NtAbilityAct *self)
{
    (void)self;
    /* Handled above in telekinesis_active block. */
}

static bool plant_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_PLANT;
}

static void plant_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    /* Plant Snare (scrPowers.gml:116-131): nothing while a seed is in flight; firing clears the Tangle. */
    if (ps->ability_timer > 0u) {
        --ps->ability_timer;
        if (ps->ability_timer == 0u) ps->ability_state = NT_ABILITY_READY;
    }
    bool seed_in_flight = false;
    size_t fi;
    for (fi = 0; fi < NT_GAME_SNARE_CAPACITY; ++fi)
        if (game->snares[fi].active && !game->snares[fi].bloomed &&
            game->snares[fi].owner_player == game->partner_in_turn) seed_in_flight = true;
    if (game->input.ability_pressed && !seed_in_flight) {
        size_t si;
        const float rad = game->aim_degrees * NT_PI / 180.0f;
        for (si = 0; si < NT_GAME_SNARE_CAPACITY; ++si)
            if (game->snares[si].active && game->snares[si].owner_player == game->partner_in_turn)
                game->snares[si].active = 0u;
        for (si = 0; si < NT_GAME_SNARE_CAPACITY; ++si) {
            if (!game->snares[si].active) {
                NtGameSnare *sn = &game->snares[si];
                memset(sn, 0, sizeof(*sn));
                sn->x = player->x; sn->y = player->y;
                sn->vx = cosf(rad) * 12.0f;
                sn->vy = -sinf(rad) * 12.0f;
                sn->active = 1u;
                sn->owner_player = game->partner_in_turn;
                ps->ability_state = NT_ABILITY_ACTIVE;
                ps->ability_timer = 10u;
                ++ps->ability_uses;
                break;
            }
        }
    }
}

static bool chicken_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_CHICKEN;
}

static void chicken_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    /* Chicken Throw Weapon (scrPowers.gml:218-243): throw primary weapon; unarmed if no secondary! */
    if (ps->ability_timer > 0u) {
        --ps->ability_timer;
        if (ps->ability_timer == 0u) ps->ability_state = NT_ABILITY_READY;
    }
    if (game->input.ability_pressed && !ps->unarmed && !game->primary_cursed) {
        const NtWeaponData *cw = current_weapon(game);
        if (cw) {
            const float rad = (game->aim_degrees + rng_range(&game->rng, -2.0f, 2.0f)) * NT_PI / 180.0f;
            void *slot = NULL;
            NtHandle h = nt_pool_alloc(&game->pickup_pool, &slot);
            NtGamePickup *pk = (NtGamePickup *)slot;
            if (h.index != UINT16_MAX && pk) {
                memset(pk, 0, sizeof(*pk));
                pk->type = NT_PICKUP_WEAPON;
                pk->x = player->x; pk->y = player->y;
                pk->vx = cosf(rad) * 16.0f;
                pk->vy = -sinf(rad) * 16.0f;
                pk->angle = game->aim_degrees;
                pk->rotspeed = 1.0f;
                pk->interaction_radius = 14.0f;
                pk->weapon_id = cw->id;
                pk->cursed = game->primary_cursed;
                pk->active = 1u; pk->visible = 1u; pk->thrown = 1u; pk->thrower = game->partner_in_turn;
                game->reload_frames = 0u;
                if (game->secondary_weapon_id != 0u) {
                    int next_idx = weapon_index_by_id(game->secondary_weapon_id);
                    if (next_idx >= 0) {
                        game->weapon_index = (size_t)next_idx;
                        game->secondary_weapon_id = 0u;
                        game->primary_cursed = game->secondary_cursed;
                        game->secondary_cursed = 0u;
                    }
                } else {
                    /* scrPowers.gml:238: wep = wep_none -> Chicken is unarmed until picking up a weapon! */
                    ps->unarmed = 1u;
                }
                ps->ability_state = NT_ABILITY_ACTIVE;
                ps->ability_timer = 10u;
                ++ps->ability_uses;
            }
        }
    }
}

static bool rebel_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_REBEL;
}

static void rebel_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    /* Rebel Spawn Ally (scrPowers.gml:244-276, Ally/Create_0.gml:5,32): 1 HP first, 2 HP extra; heals all! */
    if (ps->ability_timer > 0u) {
        --ps->ability_timer;
        if (ps->ability_timer == 0u) ps->ability_state = NT_ABILITY_READY;
    }
    {
        size_t ai;
        uint16_t alive = 0u;
        for (ai = 0; ai < NT_GAME_ALLY_CAPACITY; ++ai)
            if (game->allies[ai].active) ++alive;
        game->events.allies = alive;
    }
    if (game->input.ability_pressed) {
        size_t ai, live_allies = 0u;
        int16_t cost;
        for (ai = 0; ai < NT_GAME_ALLY_CAPACITY; ++ai)
            if (game->allies[ai].active && game->allies[ai].owner == game->partner_in_turn) ++live_allies;
        cost = (live_allies > 0u || nt_game_has_ultra(game, NT_RACE_REBEL, 2u)) ? 2 : 1;
        if (game->debug_run_godmode || player->hp > cost) {
            if (!game->debug_run_godmode) player->hp = (int16_t)(player->hp - cost);
            for (ai = 0; ai < NT_GAME_ALLY_CAPACITY; ++ai)
                if (game->allies[ai].active && game->allies[ai].owner == game->partner_in_turn) {
                    game->allies[ai].hp = game->allies[ai].max_hp;
                    game->allies[ai].decay_ticks = 120u; /* alarm[2] = 120 */
                }
            {
                /* Rebel Ultra B: Riot (scrPowers.gml:269): spawn 2 allies per press! */
                uint8_t to_spawn = nt_game_has_ultra(game, NT_RACE_REBEL, 2u) ? 2u : 1u;
                const int16_t ally_hp = nt_game_has_ultra(game, NT_RACE_REBEL, 1u) ? 30 : 12;
                for (ai = 0; ai < NT_GAME_ALLY_CAPACITY && to_spawn > 0u; ++ai) {
                    if (!game->allies[ai].active) {
                        NtGameAlly *al = &game->allies[ai];
                        memset(al, 0, sizeof(*al));
                        al->x = player->x + (to_spawn == 2u ? -6.0f : 6.0f);
                        al->y = player->y;
                        al->hp = ally_hp; al->max_hp = ally_hp; /* Ally/Create_0.gml:5,11 */
                        al->appear_ticks = 12u;
                        al->fire_cd = 48u; /* alarm[1] = 60, minus the appear animation */
                        al->decay_ticks = 160u; /* Ally/Create_0.gml:32 */
                        al->gun_angle = game->aim_degrees;
                        al->active = 1u;
                        al->owner = game->partner_in_turn;
                        spawn_weapon_fx(game, 19u, al->x, al->y, 0.0f, 0.0f, 0.0f, 10u);
                        emit_sfx(game, NT_SND_sndAllySpawn, NT_SFX_PLAY);
                        ps->ability_state = NT_ABILITY_ACTIVE;
                        ps->ability_timer = 10u;
                        ++ps->ability_uses;
                        --to_spawn;
                    }
                }
            }
        }
    }
}

static bool horror_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_HORROR;
}

static void horror_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    /* Horror Rad Beam (scrPowers.gml:277-344): continuous HorrorBullet (special_kind=25u) costing rads! */
    if (ps->horrornorad_ticks > 0u) --ps->horrornorad_ticks;
    {
        /* horrortime grows 0.03 per tick: cost floor(t+1) rads, round(t+1) bullets. */
        const unsigned cost = 1u + ((unsigned)ps->horror_beam_ticks * 3u) / 100u;
        if (game->input.ability_held && (game->debug_run_godmode || game->rad >= cost)) {
            unsigned n, count, jitter;
            if (ps->horror_beam_ticks < 3000u) ++ps->horror_beam_ticks;
            ++game->events.uniq; /* BEAM TIME */
            ps->horrornorad_ticks = 40u;
            count = (150u + (unsigned)ps->horror_beam_ticks * 3u) / 100u;
            jitter = 2u + ((unsigned)ps->horror_beam_ticks * 3u) / 100u;
            /* Throne Butt: heal 1 every 30 ticks of sustained beam. */
            if (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) &&
                (ps->horror_beam_ticks % 30u) == 0u &&
                player->hp > 0 && player->hp < (int16_t)game->player_max_hp) {
                ++player->hp;
            }
            if (ps->ability_state != NT_ABILITY_ACTIVE) {
                ps->ability_state = NT_ABILITY_ACTIVE;
                ++ps->ability_uses;
            }
            if (!game->debug_run_godmode)
                game->rad -= cost;
            for (n = 0u; n < count; ++n) {
                void *slot = NULL;
                NtHandle ph;
                NtGameProjectile *pr;
                float rad, off_a, off_d;
                /* Old 3DS: keep 64 slots free so enemies can still shoot. */
                if (!pool_has_room(game, 65u)) break;
                ph = nt_pool_alloc(&game->projectile_pool, &slot);
                pr = (NtGameProjectile *)slot;
                if (ph.index == UINT16_MAX || !pr) break;
                rad = game->aim_degrees * NT_PI / 180.0f;
                off_a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                off_d = (float)nt_rng_bounded(&game->rng, jitter + 1u);
                memset(pr, 0, sizeof(*pr));
                pr->x = player->x + cosf(off_a) * off_d;
                pr->y = player->y - sinf(off_a) * off_d;
                pr->vx = cosf(rad) * 12.0f;
                pr->vy = -sinf(rad) * 12.0f;
                pr->angle_degrees = game->aim_degrees;
                pr->damage = 3.0f;
                pr->knockback = 2.0f;
                pr->special_kind = 25u; /* HorrorBullet */
                pr->lifetime_ticks = 300u; /* HorrorBullet/Create_0.gml: alarm[1] */
            }
        } else {
            ps->horror_beam_ticks = 0u;
            if (ps->ability_state == NT_ABILITY_ACTIVE)
                ps->ability_state = (game->rad == 0u && !game->debug_run_godmode) ?
                    NT_ABILITY_EMPTY : NT_ABILITY_READY;
        }
    }
}

static bool skeleton_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_SKELETON;
}

static void skeleton_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    skeleton_gamble(game, ps, player);
}

static bool frog_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_FROG;
}

static void frog_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    frog_gas(game, ps, player);
}

static bool rogue_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->race_id == NT_RACE_ROGUE;
}

static void rogue_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtEntity *player = self->player;
    NtPlayerState *ps = self->ps;
    /* Rogue Portal Strike (PortalStrike/Create_0, Step_0, Other_10, Alarm_0):
       HOLD L spawns marker ahead of Rogue at fixed world pos (NEVER on Rogue, does NOT follow Rogue!);
       while held, ONLY direction rotates with Touch / C-Stick / CPP; RELEASE L detonates 5 explosions! */
    size_t si;
    NtGameStrike *aim_st = NULL;
    for (si = 0; si < NT_GAME_STRIKE_CAPACITY; ++si)
        if (game->strikes[si].active && game->strikes[si].aiming) { aim_st = &game->strikes[si]; break; }
    if (game->input.ability_held) {
        const float cur_aim = game->input.aim_valid ? game->input.aim_degrees : game->aim_degrees;
        if (!aim_st && (ps->rogue_ammo > 0u || game->debug_run_godmode)) {
            for (si = 0; si < NT_GAME_STRIKE_CAPACITY; ++si) {
                if (!game->strikes[si].active) {
                    const float rad = cur_aim * NT_PI / 180.0f;
                    aim_st = &game->strikes[si];
                    memset(aim_st, 0, sizeof(*aim_st));
                    aim_st->x = player->x + cosf(rad) * 64.0f; /* scrPowers.gml:367 */
                    aim_st->y = player->y - sinf(rad) * 64.0f;
                    aim_st->dir_deg = cur_aim;
                    aim_st->anim_index = 0.0f;
                    aim_st->active = 1u;
                    aim_st->aiming = 1u;
                    aim_st->remaining = 5u; /* PortalStrike/Create_0.gml: ammo = 5 */
                    ps->ability_state = NT_ABILITY_ACTIVE;
                    break;
                }
            }
        } else if (aim_st) {
            /* Fixed world anchor: keep (x, y) fixed even if Rogue walks; only rotate orientation & animate arrow! */
            aim_st->dir_deg = cur_aim;
            aim_st->anim_index += 0.4f;
        } else if (ps->rogue_ammo == 0u && !game->debug_run_godmode) {
            ps->ability_state = NT_ABILITY_EMPTY;
        }
    } else if (aim_st) {
        /* Release L -> detonate Portal Strike centered along aimed direction (Other_10.gml:7-11) */
        const float rad = aim_st->dir_deg * NT_PI / 180.0f;
        const float shift = 28.0f * 0.5f * 4.5f;
        aim_st->x -= cosf(rad) * shift;
        aim_st->y += sinf(rad) * shift;
        aim_st->aiming = 0u;
        aim_st->timer = 0u;
        if (!game->debug_run_godmode && ps->rogue_ammo > 0u) --ps->rogue_ammo;
        ++ps->ability_uses;
        ps->ability_state = (ps->rogue_ammo == 0u && !game->debug_run_godmode) ?
            NT_ABILITY_EMPTY : NT_ABILITY_READY;
    }
}

static bool hold_ability_can(const NtAbilityAct *self)
{
    NtPlayerState *ps = self->ps;
    return ps->ability_is_hold;
}

static void hold_ability_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtPlayerState *ps = self->ps;
    if (game->input.ability_held) {
        if (ps->ability_state != NT_ABILITY_ACTIVE) {
            ps->ability_state = NT_ABILITY_ACTIVE;
            ++ps->ability_uses;
        }
    } else if (ps->ability_state == NT_ABILITY_ACTIVE) {
        ps->ability_state = NT_ABILITY_READY;
    }
}

static void timed_ability_ability(NtAbilityAct *self)
{
    NtGame *game = self->game;
    NtPlayerState *ps = self->ps;
    if (ps->ability_timer > 0u) {
        --ps->ability_timer;
        if (ps->ability_timer == 0u)
            ps->ability_state = (ps->race_id == NT_RACE_ROGUE && ps->rogue_ammo == 0u) ?
                NT_ABILITY_EMPTY : NT_ABILITY_READY;
    }
    if (game->input.ability_pressed && ps->ability_timer == 0u &&
        ps->race_id != NT_RACE_VENUZ && ps->race_id != NT_RACE_ROBOT) {
        if (ps->race_id == NT_RACE_ROGUE && ps->rogue_ammo == 0u) {
            ps->ability_state = NT_ABILITY_EMPTY;
        } else {
            ps->ability_state = NT_ABILITY_ACTIVE;
            ps->ability_timer = 10u;
            ++ps->ability_uses;
        }
    }
}

typedef struct NtRaceAbility {
    bool (*can)(const NtAbilityAct *self);
    void (*use)(NtAbilityAct *self);
} NtRaceAbility;

static const NtRaceAbility k_race_abilities[] = {
    { crystal_can, crystal_ability },
    { fish_can, fish_ability },
    { melting_can, melting_ability },
    { eyes_can, eyes_ability },
    { plant_can, plant_ability },
    { chicken_can, chicken_ability },
    { rebel_can, rebel_ability },
    { horror_can, horror_ability },
    { skeleton_can, skeleton_ability },
    { frog_can, frog_ability },
    { rogue_can, rogue_ability },
    { hold_ability_can, hold_ability_ability },
    { NULL, timed_ability_ability },
};

static void race_ability(NtAbilityAct *self)
{
    size_t i;
    for (i = 0u; i < sizeof(k_race_abilities) / sizeof(k_race_abilities[0]); ++i) {
        const NtRaceAbility *cls = &k_race_abilities[i];
        if (cls->can && !cls->can(self)) continue;
        cls->use(self);
        return;
    }
}
