/* Bosses: Lil Hunter and Mom (frog queen).
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* LilHunter phases: 0 on the ground, 1 LilHunterFly going up, 2 coming down.
   charge = wkick, fire_ticks = LiftStart/LandEnd frames, orbit_count = dodge. */
static void lilhunter_lift(NtGame *game, NtGameBoss *b)
{
    b->phase = 1u;
    b->fire_ticks = 8u; /* sprLilHunterLiftStart */
    b->image_index = 0.0f;
    b->vx = b->vy = 0.0f;
    emit_sfx(game, NT_SND_sndLilHunterLaunch, NT_SFX_PLAY);
}

static void lilhunter_move(NtGameBoss *b, float deg, float speed)
{
    b->move_dir = deg;
    b->vx = cosf(deg * NT_PI / 180.0f) * speed;
    b->vy = -sinf(deg * NT_PI / 180.0f) * speed;
}

static void lilhunter_ring(NtGame *game, NtGameBoss *b)
{
    const float a0 = rng_range(&game->rng, 0.0f, 360.0f);
    unsigned k;
    for (k = 1u; k <= 80u; ++k) { /* TrapFire with sprFireLilHunter */
        const float a = a0 + (float)k * 4.5f, r = a * NT_PI / 180.0f;
        (void)queue_hostile_projectile(game, b->x + cosf(r) * 12.0f, b->y - sinf(r) * 12.0f, a,
            rng_range(&game->rng, 2.0f, 2.2f), 1.0f, 27u);
    }
}

static void update_boss_lilhunter(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    const float dist = pl ? hypotf(pl->x - b->x, pl->y - b->y) : 999.0f;
    const float tdir = pl ? atan2f(-(pl->y - b->y), pl->x - b->x) * 180.0f / NT_PI : b->aim_deg;
    const bool alone = nt_game_live_enemies(game) + nt_game_queued_enemies(game) == 0u;

    if (b->charge > 0) --b->charge;
    if (b->phase == 1u) { /* LilHunterFly/Step_0: LiftStart, then z -= 8 */
        if (b->fire_ticks > 0u) { --b->fire_ticks; b->anim_slot = 4u; return; }
        b->anim_slot = 5u;
        b->z -= 8.0f;
        if (b->z > -160.0f) return;
        if (!game->debug_map_active && alone) {
            const NtHandle gone = {(uint16_t)(b - game->boss_storage),
                game->boss_generations[b - game->boss_storage]};
            (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
                floorf(b->x / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f,
                floorf(b->y / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f, false);
            b->active = 0u;
            (void)nt_pool_release(&game->boss_pool, gone);
            return;
        }
        if (pl) {
            b->x = pl->x; b->y = pl->y;
            if (nt_rng_bounded(&game->rng, 3u) == 0u) {
                const float ang = rng_range(&game->rng, 0.0f, 2.0f * NT_PI);
                const float lx = pl->x + cosf(ang) * 120.0f, ly = pl->y - sinf(ang) * 120.0f;
                if (!blocked(game, lx, ly)) { b->x = lx; b->y = ly; }
            }
        }
        b->phase = 2u;
        return;
    }
    if (b->phase == 2u) {
        unsigned k;
        b->anim_slot = 6u; /* sprLilHunterLand */
        b->z += 10.0f;
        if (b->z < 0.0f) return;
        b->z = 0.0f;
        b->phase = 0u;
        b->fire_ticks = 12u; /* sprLilHunterLandEnd, Alarm_3 */
        b->alarm1 = (uint16_t)(20u + nt_rng_bounded(&game->rng, 10u));
        nt_game_add_screenshake(game, 5.0f);
        emit_sfx(game, NT_SND_sndLilHunterLand, NT_SFX_PLAY);
        clear_walls_box(game, b->x, b->y, 32.0f);
        lilhunter_ring(game, b);
        for (k = 0u; k < 6u; ++k)
            spawn_charge_particle(game, b->x + rng_range(&game->rng, -8.0f, 8.0f),
                b->y + rng_range(&game->rng, 0.0f, 16.0f));
        b->intro_done = 1u; /* first landing: sndLilHunterAppear + scrBossIntro */
        return;
    }
    if (b->fire_ticks > 0u) --b->fire_ticks;
    if (b->alarm2 > 0u && --b->alarm2 == 0u) { /* Alarm_2: waits for the player to move */
        if (pl && hypotf(pl->vx, pl->vy) <= 0.01f) b->alarm2 = 2u;
        else { lilhunter_lift(game, b); return; }
    }
    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = (uint16_t)(20u + nt_rng_bounded(&game->rng, 6u));
        if (pl) {
            const float away = tdir + 180.0f + rng_range(&game->rng, -10.0f, 10.0f);
            const bool force = team_race(game, NT_RACE_ROGUE) && alone;
            if (force || nt_rng_bounded(&game->rng, 30u) == 0u ||
                (dist < 64.0f && nt_rng_bounded(&game->rng, 3u) < 2u) ||
                (dist > 160.0f && nt_rng_bounded(&game->rng, 16u) == 0u)) {
                lilhunter_lift(game, b);
                return;
            }
            if (!enemy_line_blocked(game, b->x, b->y, pl->x, pl->y)) {
                if (nt_rng_bounded(&game->rng, 4u) < 3u) {
                    b->charge = 8;
                    if (dist < 140.0f) {
                        const float aim = tdir + rng_range(&game->rng, -25.0f, 25.0f);
                        float add = -50.0f - (float)b->loops * 10.0f;
                        unsigned k;
                        emit_sfx(game, NT_SND_sndLilHunterBouncer, NT_SFX_PLAY);
                        b->alarm1 = (uint16_t)(b->alarm1 / (1u + b->loops * 2u));
                        if (b->alarm1 < 1u) b->alarm1 = 1u;
                        for (k = 0u; k < 11u + b->loops; ++k, add += 10.0f)
                            spawn_boss_bouncer(game, b->x, b->y, aim + add, 3.0f, 3.0f);
                        lilhunter_move(b, away, 0.4f);
                        b->walk_ticks = 20u;
                        b->aim_deg = tdir;
                    } else {
                        unsigned k;
                        b->alarm1 = (uint16_t)(5u + nt_rng_bounded(&game->rng, 6u));
                        b->aim_deg = tdir + rng_range(&game->rng, -15.0f, 15.0f);
                        emit_sfx(game, NT_SND_sndLilHunterSniper, NT_SFX_PLAY);
                        for (k = 0u; k < 10u + b->loops * 2u; ++k)
                            (void)queue_hostile_projectile(game, b->x, b->y, b->aim_deg,
                                rng_range(&game->rng, 7.0f, 13.0f), 3.0f, 3u);
                    }
                } else {
                    lilhunter_move(b, away, 0.4f);
                    b->walk_ticks = (uint16_t)(8u + nt_rng_bounded(&game->rng, 4u));
                    b->alarm1 = b->walk_ticks;
                    b->aim_deg = tdir;
                }
            } else if (nt_rng_bounded(&game->rng, 2u) == 0u && b->spawns_left > 0u &&
                (float)b->hp / (float)(b->max_hp > 0 ? b->max_hp : 1) < (float)b->spawns_left / 6.0f) {
                unsigned k;
                const unsigned count = 1u + (game->want_boss_loops > 1u ? game->want_boss_loops - 1u : 0u);
                emit_sfx(game, NT_SND_sndLilHunterSummon, NT_SFX_PLAY);
                b->walk_ticks = 0u;
                for (k = 0u; k < 30u; ++k) spawn_charge_particle(game, b->x, b->y);
                --b->spawns_left;
                for (k = 0u; k < count && k < 6u; ++k)
                    (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, b->x, b->y, false);
                b->alarm1 += 45u;
            } else {
                lilhunter_move(b, away, 0.4f);
                b->walk_ticks = (uint16_t)(40u + nt_rng_bounded(&game->rng, 10u));
                b->aim_deg = tdir;
                b->alarm1 /= 3u;
            }
            if (pl->x < b->x) b->facing_right = 0u;
            else if (pl->x > b->x) b->facing_right = 1u;
        } else if (nt_rng_bounded(&game->rng, 10u) == 0u) {
            lilhunter_move(b, rng_range(&game->rng, 0.0f, 360.0f), 0.4f);
            b->walk_ticks = (uint16_t)(8u + nt_rng_bounded(&game->rng, 4u));
            b->alarm1 = (uint16_t)(b->walk_ticks + 10u + nt_rng_bounded(&game->rng, 30u));
            b->aim_deg = b->move_dir;
        }
        if (pl && b->walk_ticks > 0u) { /* motion_add away from the player, 0.3 */
            b->vx -= cosf(tdir * NT_PI / 180.0f) * 0.3f;
            b->vy += sinf(tdir * NT_PI / 180.0f) * 0.3f;
        }
    }
    { /* Other_10: walk, speed between 1 and 4, dodges */
        float spd;
        if (b->walk_ticks > 0u) {
            --b->walk_ticks;
            b->vx += cosf(b->move_dir * NT_PI / 180.0f) * 0.8f;
            b->vy -= sinf(b->move_dir * NT_PI / 180.0f) * 0.8f;
        }
        spd = hypotf(b->vx, b->vy);
        if (spd > 0.01f) b->move_dir = atan2f(-b->vy, b->vx) * 180.0f / NT_PI;
        spd -= 0.4f; /* friction */
        if (spd > 4.0f) spd = 4.0f;
        if (spd < 1.0f) spd = 1.0f;
        lilhunter_move(b, b->move_dir, spd);
        if (pl && nt_rng_bounded(&game->rng, 90u) == 0u) {
            if (dist <= 64.0f) b->move_dir = tdir;
            b->orbit_count = 4u;
        }
        if (b->orbit_count > 0u) {
            const float dx = cosf(b->move_dir * NT_PI / 180.0f) * 6.0f;
            const float dy = -sinf(b->move_dir * NT_PI / 180.0f) * 6.0f;
            --b->orbit_count;
            if (!blocked(game, b->x + dx, b->y + dy)) { b->x += dx; b->y += dy; }
        }
    }
    boss_move_with_walls(game, b, false);
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->fire_ticks > 0u) b->anim_slot = 7u;
    else b->anim_slot = 0u; /* spr_idle and spr_walk are both sprLilHunter */
}

/* LilHunterDie: the body careens, bounces four times and blows up. */
static void lilhunter_step_death(NtGame *game, NtGameBoss *b)
{
    if (b->bounces <= 3u) {
        float spd = hypotf(b->vx, b->vy), nx, ny;
        if (spd < 6.0f) spd += 2.0f;
        spd += 0.05f;
        b->move_dir += b->orbit_dist; /* trn */
        b->orbit_dist += rng_range(&game->rng, -0.5f, 0.5f);
        b->vx = cosf(b->move_dir * NT_PI / 180.0f) * spd;
        b->vy = -sinf(b->move_dir * NT_PI / 180.0f) * spd;
        nx = b->x + b->vx; ny = b->y + b->vy;
        if (blocked(game, nx, ny)) {
            const bool side = blocked(game, nx, b->y);
            b->move_dir = side ? 180.0f - b->move_dir : -b->move_dir;
            b->vx = cosf(b->move_dir * NT_PI / 180.0f) * spd;
            b->vy = -sinf(b->move_dir * NT_PI / 180.0f) * spd;
            if (++b->bounces > 3u) { b->dead_ticks = 15u; b->vx = b->vy = 0.0f; }
            else clear_walls_box(game, b->x, b->y, 32.0f);
        } else {
            b->x = nx; b->y = ny;
        }
        if (b->dead_ticks == 1u) b->dead_ticks = 2u; /* keeps flying until the fourth bounce */
    }
    if (b->dead_ticks == 1u) {
        unsigned k, rep;
        emit_sfx(game, NT_SND_sndExplosionL, NT_SFX_PLAY);
        emit_sfx(game, NT_SND_sndLilHunterDeath, NT_SFX_PLAY);
        for (rep = 0u; rep < 1u + b->loops && rep < 3u; ++rep) {
            const float a0 = rng_range(&game->rng, 0.0f, 360.0f);
            for (k = 0u; k < 3u; ++k) {
                const float r = (a0 + (float)k * 120.0f) * NT_PI / 180.0f;
                nt_game_spawn_explosion_typed(game, b->x + cosf(r) * 12.0f,
                    b->y - sinf(r) * 12.0f, NT_EXPLO_NORMAL);
            }
        }
    }
}

/* WantLH/Alarm_0: LilHunter arrives on the floor furthest from the player. */
static void update_want_lil_hunter(NtGame *game, const NtEntity *pl)
{
    float best = -1.0f, bx = 0.0f, by = 0.0f;
    unsigned x, y;
    if (!game->lil_hunter_wait || !pl || --game->lil_hunter_wait) return;
    for (y = 0u; y < game->map_height; ++y)
        for (x = 0u; x < game->map_width; ++x) {
            const float px = (float)x * NT_GAME_TILE_SIZE + 16.0f, py = (float)y * NT_GAME_TILE_SIZE + 16.0f;
            const float d = hypotf(px - pl->x, py - pl->y);
            if (d > best && !blocked(game, px, py)) { best = d; bx = px; by = py; }
        }
    if (best >= 0.0f) (void)nt_game_spawn_boss(game, NT_BOSS_LIL_HUNTER, bx, by, game->want_boss_loops);
}

static void update_boss_frog_queen(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* FrogQueen (Mom) — Loop L1+ Sewers 2-1 (Alarm_1, Alarm_2, Other_10, Collision_ToxicGas) */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 0.0f;
    const float dist = pl ? hypotf(dx, dy) : 999.0f;
    const float tdir = pl ? atan2f(-dy, dx) * 180.0f / NT_PI : b->aim_deg;
    const float max_spd = 1.5f + (float)b->loops * 0.5f;

    if (b->fire_ticks > 0u) --b->fire_ticks;
    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = (uint16_t)(30u + nt_rng_bounded(&game->rng, 20u));
        b->walk_ticks = 0u;
        if (pl) {
            const bool los = !enemy_line_blocked(game, b->x, b->y, pl->x, pl->y);
            b->move_dir = los ? (tdir + rng_range(&game->rng, -10.0f, 10.0f)) : rng_range(&game->rng, 0.0f, 360.0f);
            if (nt_rng_bounded(&game->rng, 4u) == 0u) {
                b->alarm2 = 10u;
            } else {
                b->walk_ticks = 50u;
                if ((nt_rng_bounded(&game->rng, 3u) == 0u && los) || dist < 160.0f) {
                    b->walk_ticks += 30u;
                    b->alarm1 = b->walk_ticks;
                    b->ammo = (uint16_t)(2u + b->loops);
                    b->alarm2 = 10u;
                }
            }
        }
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u) {
        if (b->ammo > 0u) {
            /* FrogQueen/Alarm_2: an egg while Exploder + 2 * SuperFrog < 8. */
            unsigned brood = 0u;
            size_t ei;
            for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtGameEnemy *e = &game->enemy_storage[ei];
                if (!game->enemy_used[ei] || !e->active || e->dead || !e->source) continue;
                if (strcmp(e->source->name, "Exploder") == 0) ++brood;
                else if (strcmp(e->source->name, "SuperFrog") == 0) brood += 2u;
            }
            if (!game->debug_map_active && brood < 8u &&
                nt_game_spawn_enemy(game, "FrogEgg", b->x, b->y, nt_rng_next(&game->rng))) {
                static const uint16_t lay[3] = {NT_SND_sndFrogEggSpawn1, NT_SND_sndFrogEggSpawn2,
                    NT_SND_sndFrogEggSpawn3};
                emit_sfx(game, lay[nt_rng_bounded(&game->rng, 3u)], NT_SFX_PLAY);
                --b->ammo;
            }
            if (b->ammo > 0u) b->alarm2 = 10u;
        } else if (pl) {
            /* MomProjectile -> ToxicGas (speed 4, +-30 deg) */
            (void)queue_hostile_projectile(game, b->x, b->y,
                tdir + rng_range(&game->rng, -30.0f, 30.0f), 4.0f, 5.0f, 28u);
            emit_sfx(game, NT_SND_sndBallMamaFire, NT_SFX_PLAY);
            b->fire_ticks = 14u;
        }
    }
    if (b->walk_ticks > 0u) {
        const float mrad = b->move_dir * NT_PI / 180.0f;
        float spd;
        --b->walk_ticks;
        if (b->hurt_ticks == 0u) {
            b->vx += cosf(mrad) * 0.6f;
            b->vy -= sinf(mrad) * 0.6f;
        }
        spd = hypotf(b->vx, b->vy);
        if (spd > max_spd) { b->vx *= max_spd / spd; b->vy *= max_spd / spd; }
    } else {
        b->vx *= 0.85f; b->vy *= 0.85f;
    }
    boss_move_with_walls(game, b, false);
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->fire_ticks > 0u) b->anim_slot = 4u; /* sprFrogQueenFire */
    else if (b->walk_ticks > 0u) b->anim_slot = 1u; /* sprFrogQueenWalk */
    else b->anim_slot = 0u;
}
