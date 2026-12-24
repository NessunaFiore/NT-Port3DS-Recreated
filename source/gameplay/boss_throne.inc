/* Bosses: the Throne.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* Throne: phase 0 asleep, 1 switched on (waits for a hit), 2 BecomeNothing, 3 awake.
   sleep_timer counts BecomeNothing ticks, alarm4 the NothingBeam, orbit_want_dist the leg wave. */
#define THRONE_BEAM_TICKS 110u /* 30 charge + 60 firing + 20 NothingBeamStop */

static void throne_step_beam(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    unsigned t;
    float y0, len;
    if (b->alarm4 == 0u) return;
    t = THRONE_BEAM_TICKS - b->alarm4;
    --b->alarm4;
    y0 = b->y + 48.0f;
    if (t < 30u) return;
    if (t == 30u) {
        emit_sfx(game, NT_SND_sndNothingBeamStart, NT_SFX_PLAY);
        emit_sfx(game, NT_SND_sndNothingBeamLoop, NT_SFX_PLAY);
        nt_game_add_screenshake(game, 7.0f);
    }
    for (len = 0.0f; len < 640.0f && !blocked(game, b->x, y0 + len); len += 8.0f) {}
    b->orbit_dist = len;
    if (t < 90u) {
        /* NothingBeam/Collision_hitme: 5 damage, pushed down. */
        if (pl && fabsf(pl->x - b->x) <= 15.0f + 6.0f && pl->y >= y0 - 16.0f && pl->y <= y0 + len)
            (void)nt_game_damage_player(game, 5.0f, 270.0f);
    } else if (t == 90u) {
        emit_sfx(game, NT_SND_sndNothingBeamEnd, NT_SFX_PLAY);
    }
}

static void throne_start_beam(NtGame *game, NtGameBoss *b)
{
    b->alarm4 = THRONE_BEAM_TICKS;
    b->orbit_dist = 0.0f;
    emit_sfx(game, NT_SND_sndNothingBeamWarn, NT_SFX_PLAY);
    nt_game_add_screenshake(game, 3.0f);
}

/* mskNothingInactive: x -96..96, y -30..79 around the origin; nothing walks through it. */
static void throne_push_out(const NtGameBoss *b, NtEntity *e, float r)
{
    /* mskNothingActive (origin 128,100; bbox 3..252 x 76..179) once the Throne is awake. */
    const bool awake = b->phase >= 2u;
    const float x0 = b->x - (awake ? 125.0f : 96.0f) - r, x1 = b->x + (awake ? 125.0f : 96.0f) + r;
    const float y0 = b->y - (awake ? 24.0f : 30.0f) - r, y1 = b->y + 79.0f + r;
    float l, rr, t, d;
    if (e->x <= x0 || e->x >= x1 || e->y <= y0 || e->y >= y1) return;
    l = e->x - x0; rr = x1 - e->x; t = e->y - y0; d = y1 - e->y;
    if (l <= rr && l <= t && l <= d) e->x = x0;
    else if (rr <= t && rr <= d) e->x = x1;
    else if (t <= d) e->y = y0;
    else e->y = y1;
}

static void throne_solid_push(NtGame *game, const NtGameBoss *b)
{
    NtEntity *e = nt_entity_get(&game->entities, game->player);
    size_t i;
    if (e) throne_push_out(b, e, 6.0f);
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        if (!game->enemy_used[i] || !en->active || en->dead) continue;
        e = nt_entity_get(&game->entities, en->entity);
        if (e) throne_push_out(b, e, 6.0f);
    }
}

static void update_boss_nothing(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    const uint8_t flash = b->hurt_ticks > 0u ? 20u : 0u;
    b->vx = 0.0f; b->vy = 0.0f;
    if (b->phase != 3u) throne_solid_push(game, b);
    if (b->phase == 0u) { /* NothingInactive/Step_0 */
        if (pl && fabsf(pl->x - b->x) <= 88.0f + 24.0f && pl->y - b->y >= -96.0f && pl->y - b->y <= 113.0f) {
            b->phase = 1u;
            b->image_index = 0.0f;
            b->sleep_timer = 0u;
            emit_sfx(game, NT_SND_sndBecomeNothingStartup, NT_SFX_PLAY);
            emit_sfx(game, NT_SND_sndBecomeNothingIdle, NT_SFX_PLAY);
        }
    } else if (b->phase == 1u) {
        if (b->sleep_timer < 1000u) ++b->sleep_timer;
    } else if (b->phase == 2u) { /* BecomeNothing/Alarm_0..6 */
        const uint16_t t = ++b->sleep_timer;
        if (t == 1u) nt_game_add_screenshake(game, 5.0f); /* BecomeNothing/Create_0: scr_screenshake(5) */
        if (t >= 200u && t < 299u) { /* Step_0: BackCont.shake = 5 - drawimg while sprNothingActivate */
            const float want = 5.0f - (float)(t - 200u) * 0.4f;
            if (want > game->shake) game->shake = want;
        }
        if (t == 170u) emit_sfx(game, NT_SND_sndBecomeNothingRumble, NT_SFX_PLAY);
        if (t == 200u) b->image_index = 0.0f; /* sprNothingActivate, held */
        if (t == 269u) throne_start_beam(game, b);
        if (t == 299u) {
            b->image_index = 1.0f;
            nt_game_add_screenshake(game, 7.0f);
            game->throne_debris_pending = 1u;
            game->throne_debris_x = b->x;
            game->throne_debris_y = b->y + 50.0f;
        }
        if (t == 389u) emit_sfx(game, NT_SND_sndNothingRise, NT_SFX_PLAY);
        if (t >= 389u) b->image_index += 0.4f;
        /* BecomeNothing/Step_0: drawimg >= sprite_get_number(sprNothingActivate) = 20 -> instance_create(Nothing). */
        if (t >= 389u && b->image_index >= 19.99f) {
            b->phase = 3u;
            b->intro_done = 1u;
            game->throne_active = 1u; /* Nothing/Create_0: the generators become real */
            b->sleep_timer = 0u;
            b->alarm1 = 30u;
            b->alarm2 = 0u;
            b->ammo = 0u;
            b->attack_mode = 0u;
            b->image_index = 0.0f;
            emit_sfx(game, NT_SND_sndNothingStart, NT_SFX_PLAY);
        }
    }
    throne_step_beam(game, b, pl);
    if (b->phase != 3u) {
        /* sleep_timer frames: SwitchOn/On play once. */
        b->anim_slot = (uint8_t)(flash + 20u + b->phase);
        return;
    }
    {
        size_t i; /* Nothing/Other_10: no other enemies but Guardians. */
        for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            NtGameEnemy *e = &game->enemy_storage[i];
            if (game->enemy_used[i] && e->active && !e->dead && e->source &&
                !strstr(e->source->name, "Guardian") && !strstr(e->source->name, "Generator")) {
                const NtHandle gone = {(uint16_t)i, game->enemy_generations[i]};
                e->active = 0u;
                (void)nt_pool_release(&game->enemy_pool, gone);
            }
        }
    }
    if (b->alarm1 > 0u && --b->alarm1 == 0u) { /* Nothing/Alarm_1 */
        const bool low_hp = b->hp * 10 <= b->max_hp * 4;
        static const float wide[7] = {0.0f, -10.0f, 10.0f, 20.0f, -20.0f, 30.0f, -30.0f};
        b->walk_ticks = 0u;
        clear_walls_radius(game, b->x, b->y, 80.0f, false);
        b->alarm1 = low_hp ? 70u : 130u;
        if (pl) {
            if (hypotf(pl->x - b->x, pl->y - b->y) > 290.0f || pl->y < b->y + 48.0f || !b->shot) {
                b->shot = 1u; /* introwalk */
                b->move_dir = pl->y < b->y ? 90.0f : 270.0f;
                b->walk_ticks = 40u;
                b->alarm1 = 40u;
            } else {
                if (pl->x < b->x - 140.0f || pl->x > b->x + 140.0f) {
                    b->alarm1 /= 4u;
                    b->attack_mode = 1u;
                    throne_want_statue(game, b->x, b->y, 1.0e6f);
                }
                if (b->attack_mode == 0u) {
                    if (fabsf(pl->x - b->x) < 32.0f && rng_range(&game->rng, 0.0f, 3.0f) < 2.0f) {
                        throne_start_beam(game, b);
                    } else {
                        b->alarm1 = low_hp ? 20u : 60u;
                        b->addangle = wide[nt_rng_bounded(&game->rng, low_hp ? 7u : 5u)];
                        b->ammo = (uint16_t)((low_hp ? 3u : 8u) + b->loops);
                        b->alarm2 = 5u;
                    }
                }
            }
            if (b->attack_mode == 1u) { /* twin BigGuardianBullet */
                int side;
                for (side = -1; side <= 1; side += 2) {
                    const float ox = b->x + (float)side * 70.0f, oy = b->y + 10.0f;
                    const float aim = atan2f(-(pl->y - b->y), pl->x - b->x) * 180.0f / NT_PI;
                    (void)queue_hostile_projectile(game, ox, oy, aim + rng_range(&game->rng, -25.0f, 25.0f),
                        rng_range(&game->rng, 7.0f, 8.0f), 3.0f, 21u);
                }
            }
        }
        {
            const uint8_t m = b->attack_mode;
            const unsigned pick = nt_rng_bounded(&game->rng, 5u);
            b->attack_mode = pick < 2u ? m : (pick == 4u ? 1u : 0u);
            if (rng_range(&game->rng, 0.0f, (float)b->bounces) > 150.0f && nt_rng_bounded(&game->rng, 2u))
                b->attack_mode = 1u;
            if (pl && pl->y < b->y) b->attack_mode = 1u;
        }
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u && b->ammo > 0u) { /* Alarm_2: six HorrorBullets */
        int flip;
        b->alarm2 = 5u;
        --b->ammo;
        emit_sfx(game, NT_SND_sndNothingFire, NT_SFX_PLAY);
        /* Nothing/Alarm_2: 270 + (addangle +/- 20) * flip. The sweep lives in its own field: the port used aim_deg,
           which update_bosses overwrites every tick with the angle to the player, so the shots left sideways. */
        for (flip = -1; flip <= 1; flip += 2) {
            const float f = (float)flip, y = b->y + 50.0f;
            (void)queue_hostile_projectile(game, b->x - 40.0f * f, y, 270.0f + (b->addangle + 20.0f) * f, 6.0f, 2.0f, 29u);
            (void)queue_hostile_projectile(game, b->x - 56.0f * f, y, 270.0f + b->addangle * f, 6.0f, 2.0f, 29u);
            (void)queue_hostile_projectile(game, b->x - 72.0f * f, y, 270.0f + (b->addangle - 20.0f) * f, 6.0f, 2.0f, 29u);
        }
    }
    /* Other_10: walk adds 2 to speed (max 4) against friction 1.7; bounces counts GML dmg. */
    if (b->bounces < 250u) ++b->bounces;
    if (b->hurt_ticks) b->bounces = 0u;
    if (b->walk_ticks > 0u) {
        const float dir = b->move_dir == 90.0f ? -1.0f : 1.0f;
        --b->walk_ticks;
        b->chargewait = b->chargewait < 23u ? (uint8_t)(b->chargewait + 3u) : 23u;
        b->y += dir * (float)b->chargewait / 10.0f + 1.0f;
        b->orbit_want_dist += 0.05f;
        clear_walls_radius(game, b->x, b->y, 80.0f, false);
        if (b->walk_ticks % 7u == 0u) {
            emit_sfx(game, NT_SND_sndNothingFootstep, NT_SFX_PLAY);
            nt_game_add_screenshake(game, 2.0f);
        }
    } else {
        b->chargewait = 0u;
    }
    b->anim_slot = (uint8_t)(flash + 23u);
}

static void throne_want_statue(NtGame *game, float x, float y, float r)
{
    if (game->statue_break_count >= 4u) return;
    game->statue_break[game->statue_break_count].x = x;
    game->statue_break[game->statue_break_count].y = y;
    game->statue_break[game->statue_break_count].r = r;
    ++game->statue_break_count;
}

/* mskNothingActive (-125..124 x -24..79) against a statue, once the Throne is up. */
bool nt_game_throne_touches(const NtGame *game, float x, float y)
{
    size_t i;
    if (!game || !game->throne_active) return false;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *b = &game->boss_storage[i];
        if (game->boss_used[i] && b->active && !b->dead && b->boss_id == NT_BOSS_NOTHING &&
            x >= b->x - 137.0f && x <= b->x + 136.0f && y >= b->y - 36.0f && y <= b->y + 91.0f)
            return true;
    }
    return false;
}

/* ThroneStatue/Destroy_0: 1 + loops Guardians step out. */
void nt_game_on_throne_statue_destroyed(NtGame *game, float x, float y)
{
    unsigned k;
    if (!game) return;
    for (k = 0u; k <= (unsigned)game->want_boss_loops && k < 4u; ++k)
        (void)nt_game_spawn_enemy(game, "Guardian", x, y, nt_rng_next(&game->rng));
}
