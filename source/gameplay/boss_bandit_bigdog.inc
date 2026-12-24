/* Bosses: Big Bandit and Big Dog.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static void update_boss_bandit(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* BanditBoss/Alarm_1..5 + Other_10.gml + Collision_Wall.gml */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 0.0f;
    const float dist = pl ? hypotf(dx, dy) : 999.0f;
    const float tdir = pl ? atan2f(-dy, dx) * 180.0f / NT_PI : b->aim_deg;

    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = b->loops ? (uint16_t)(20u + nt_rng_bounded(&game->rng, 50u)) :
            (uint16_t)(30u + nt_rng_bounded(&game->rng, 60u));
        if (pl && (dist < 240.0f || !b->intro_done)) {
            if (!enemy_line_blocked(game, b->x, b->y, pl->x, pl->y) &&
                dist > 48.0f && b->intro_done) {
                if (nt_rng_bounded(&game->rng, 3u) < 2u) {
                    b->ammo = (uint16_t)(10u + (b->loops ? 5u : 0u));
                    b->alarm2 = 1u;
                    b->aim_deg = tdir;
                    emit_sfx(game, NT_SND_sndBigBanditStartShoot, NT_SFX_PLAY);
                    b->alarm1 = (uint16_t)(70u + nt_rng_bounded(&game->rng, 5u));
                }
            } else if (b->shot || b->hp < b->max_hp || !b->intro_done) {
                ++b->chargewait;
                if (dist < 96.0f) ++b->chargewait;
                if (b->chargewait >= 2u || !b->intro_done) {
                    b->alarm3 = 1u;
                    b->alarm1 = 0u;
                    b->chargewait = 0u;
                }
            }
        }
        if (pl) {
            b->move_dir = atan2f(dy, -dx) * 180.0f / NT_PI + rng_range(&game->rng, -90.0f, 90.0f);
            b->walk_ticks = (dist > 64.0f) ? 40u : (uint16_t)(10u + nt_rng_bounded(&game->rng, 10u));
            b->facing_right = (pl->x >= b->x) ? 1u : 0u;
        }
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u) {
        /* Alarm_2.gml:1-22: 10-shot (15 in loop) EnemyBullet1 burst every 4 ticks, speed=8 */
        if (b->ammo > 0u) {
            const float rad = b->aim_deg * NT_PI / 180.0f;
            b->shot = 1u;
            b->wkick = 5u;
            if (b->ammo == 10u) emit_sfx(game, NT_SND_sndBigBanditShootLaugh, NT_SFX_PLAY);
            emit_sfx(game, NT_SND_sndEnemyFire, NT_SFX_PLAY);
            --b->ammo;
            if (b->ammo == 7u && b->loops && pl) b->aim_deg = tdir;
            b->alarm2 = 4u;
            b->fire_ticks = 6u;
            b->walk_ticks = 0u;
            b->vx -= cosf(rad) * 1.0f;
            b->vy += sinf(rad) * 1.0f;
            (void)queue_hostile_projectile(game, b->x, b->y,
                b->aim_deg + rng_range(&game->rng, -15.0f, 15.0f), 8.0f, 3.0f, 3u);
        } else {
            emit_sfx(game, NT_SND_sndBigBanditStopShoot, NT_SFX_PLAY);
            b->alarm1 = (uint16_t)(60u + nt_rng_bounded(&game->rng, 10u));
        }
    }
    if (b->fire_ticks > 0u) --b->fire_ticks;
    if (b->alarm3 > 0u && --b->alarm3 == 0u) {
        /* Alarm_3.gml:1-16: charge tell */
        b->walk_ticks = 0u;
        b->phase = 1u;
        b->alarm4 = 15u;
        emit_sfx(game, NT_SND_sndBigBanditMeleeStart, NT_SFX_PLAY);
    }
    if (b->alarm4 > 0u && --b->alarm4 == 0u) {
        /* Alarm_4.gml:1-18: dash speed=10 (capped 5), destroys walls */
        if (b->charge == 0) {
            const float rad = tdir * NT_PI / 180.0f;
            b->charge = 1;
            b->phase = 2u;
            emit_sfx(game, NT_SND_sndBigBanditMelee, NT_SFX_PLAY);
            b->aim_deg = tdir;
            b->alarm4 = b->intro_done ? 20u : 5u;
            b->vx += cosf(rad) * 10.0f;
            b->vy -= sinf(rad) * 10.0f;
        } else {
            b->charge = -1;
            b->phase = 3u;
            b->alarm5 = 10u;
        }
    }
    if (b->alarm5 > 0u && --b->alarm5 == 0u) {
        /* Alarm_5.gml:1-15: recover & mark intro complete */
        b->charge = 0;
        b->phase = 0u;
        b->intro_done = 1u;
        b->alarm1 = (uint16_t)(45u + nt_rng_bounded(&game->rng, 30u));
    }
    /* Other_10.gml:3-18: velocity & friction */
    if (b->charge > 0) { /* Other_10: dust, motion_add(direction, 2) + motion_add(gunangle, 2), max 5 */
        NtGameShell *dust = (NtGameShell *)nt_ring_push(&game->decor_ring);
        float spd;
        if (dust) {
            memset(dust, 0, sizeof(*dust));
            dust->x = b->x + rng_range(&game->rng, -4.0f, 4.0f);
            dust->y = b->y + 4.0f + rng_range(&game->rng, 0.0f, 4.0f);
            dust->life_frames = 12u;
            dust->bullet_hit = 19u;
        }
        boss_motion_add(b, b->move_dir, 2.0f);
        boss_motion_add(b, b->aim_deg, 2.0f);
        spd = hypotf(b->vx, b->vy);
        if (spd > 5.0f) { b->vx *= 5.0f / spd; b->vy *= 5.0f / spd; }
        if (pl && !game->debug_map_active && dist <= b->hit_radius + 10.0f) {
            game->damage_source = "ScrapBoss";
            if (nt_game_damage_player(game, 10.0f, tdir)) /* meleedamage = 10 during charge */
                emit_sfx(game, NT_SND_sndBigBanditMeleeHit, NT_SFX_PLAY);
        }
    } else if (b->walk_ticks > 0u) {
        float spd;
        boss_motion_add(b, b->move_dir, 2.0f);
        boss_motion_add(b, b->aim_deg, 1.0f);
        --b->walk_ticks;
        spd = hypotf(b->vx, b->vy);
        if (spd > 3.0f) { b->vx *= 3.0f / spd; b->vy *= 3.0f / spd; }
    } else {
        boss_friction(b, 0.4f);
    }
    if (hypotf(b->vx, b->vy) > 0.01f) b->move_dir = atan2f(-b->vy, b->vx) * 180.0f / NT_PI;
    boss_move_with_walls(game, b, b->charge > 0 || !b->intro_done);
    /* Exact GML BanditBoss animation slot */
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->phase == 1u) b->anim_slot = 5u; /* sprBanditBossTell */
    else if (b->phase == 2u) b->anim_slot = 6u; /* sprBanditBossDash */
    else if (b->phase == 3u) b->anim_slot = 7u; /* sprBanditBossStop */
    else if (b->fire_ticks > 0u) b->anim_slot = 4u; /* sprBanditBossFire */
    else if (b->walk_ticks > 0u) b->anim_slot = 1u; /* sprBanditBossWalk */
    else b->anim_slot = 0u; /* sprBanditBossIdle */
}

static unsigned bigdog_missiles(const NtGame *game)
{
    unsigned n = 0u;
    size_t i;
    for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game->projectile_used[i] && game->projectile_storage[i].hostile == 26u) ++n;
    return n;
}

static void update_boss_scrap(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* BecomeScrapBoss -> ScrapBossIntro -> ScrapBoss/Alarm_0..1 + Other_10.gml */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 0.0f;
    const float dist = pl ? hypotf(dx, dy) : 999.0f;
    const float tdir = pl ? atan2f(-dy, dx) * 180.0f / NT_PI : b->aim_deg;

    if (b->sleeping == 1u) {
        /* BecomeScrapBoss/Step_0.gml:6-14: wakes after >150 ticks of LOS + dist < 160 (or 30 dmg) */
        if (pl && !enemy_line_blocked(game, b->x, b->y, pl->x, pl->y)) {
            ++b->sleep_timer;
            if (dist < 160.0f && b->sleep_timer > 150u && !game->portal_active)
                bigdog_wake(game, b);
        }
        b->anim_slot = b->hurt_ticks > 0u ? 8u : 5u; /* sprScrapBossSleepHurt : sprScrapBossSleep */
        return;
    }
    if (b->sleeping == 2u) {
        /* ScrapBossIntro animation before waking */
        b->anim_slot = 6u; /* sprScrapBossIntro */
        if (b->sleep_timer > 0u && --b->sleep_timer == 0u) {
            b->sleeping = 0u;
            b->alarm0 = 10u;
            b->anim_slot = 0u;
        }
        return;
    }

    if (b->alarm0 > 0u && --b->alarm0 == 0u) {
        if (nt_rng_bounded(&game->rng, 3u) == 0u) {
            /* Spin attack (Alarm_0.gml:3-13) */
            const float hp_frac = b->max_hp > 0 ? (float)b->hp / (float)b->max_hp : 0.0f;
            b->alarm1 = 15u;
            b->ammo = (uint16_t)(10u + (unsigned)(10.0f * (1.0f - hp_frac)));
            b->turn = (nt_rng_bounded(&game->rng, 2u) == 0u) ? 1 : -1;
            b->walk_ticks = 0u;
            b->phase = 1u; /* sprScrapBossCharge */
            emit_sfx(game, NT_SND_sndBigDogSpin, NT_SFX_PLAY);
            b->vx = 0.0f; b->vy = 0.0f;
        } else if (pl && rng_range(&game->rng, 0.0f, 3.0f + (float)bigdog_missiles(game) * 0.5f) < 1.0f) {
            /* Missile salvo: 3 real homing destructible ScrapBossMissiles (Alarm_0.gml:16-24) */
            unsigned mk;
            emit_sfx(game, NT_SND_sndBigDogMissile, NT_SFX_PLAY);
            b->ammo = 0u;
            for (mk = 0u; mk < 3u; ++mk) {
                spawn_bigdog_missile(game, b->x, b->y, rng_range(&game->rng, 0.0f, 360.0f));
            }
            b->alarm0 = 10u;
        } else {
            /* Walk toward player (Alarm_0.gml:26-29) */
            b->ammo = 0u;
            b->walk_ticks = (uint16_t)(20u + nt_rng_bounded(&game->rng, 10u));
            b->move_dir = rng_range(&game->rng, 0.0f, 360.0f);
            b->alarm0 = (uint16_t)(b->walk_ticks + 10u);
        }
    }
    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        /* Spin radial bullets (Alarm_1.gml:1-37) */
        if (b->ammo > 0u) {
            const unsigned cnt = 6u + (unsigned)b->loops;
            const float step = 360.0f / (float)cnt;
            unsigned k;
            emit_sfx(game, NT_SND_sndEnemyFire, NT_SFX_PLAY);
            --b->ammo;
            b->alarm1 = 5u;
            b->phase = 2u; /* sprScrapBossFire */
            b->walk_ticks = 0u;
            if (pl) {
                const float srad = (tdir + (float)b->turn * 80.0f) * NT_PI / 180.0f;
                b->vx += cosf(srad) * 0.3f;
                b->vy -= sinf(srad) * 0.3f;
            }
            for (k = 0u; k < cnt; ++k) {
                const float r = b->aim_deg * NT_PI / 180.0f;
                (void)queue_hostile_projectile(game,
                    b->x + cosf(r) * 24.0f, b->y - sinf(r) * 16.0f,
                    b->aim_deg, 2.0f, 3.0f, 3u);
                b->aim_deg += step;
            }
            b->aim_deg = fmodf(b->aim_deg + 4.0f * (float)b->turn + 360.0f, 360.0f);
        } else {
            b->phase = 3u; /* sprScrapBossStop */
            b->fire_ticks = 12u;
            b->alarm0 = 20u;
        }
    }
    if (b->fire_ticks > 0u && --b->fire_ticks == 0u && b->phase == 3u) b->phase = 0u;
    if (b->walk_ticks > 0u) { /* Other_10: motion_add(direction, .5) + motion_add(target, .5), max 2 */
        float spd;
        --b->walk_ticks;
        boss_motion_add(b, b->move_dir, 0.5f);
        if (pl) boss_motion_add(b, tdir, 0.5f);
        spd = hypotf(b->vx, b->vy);
        if (spd > 2.0f) { b->vx *= 2.0f / spd; b->vy *= 2.0f / spd; }
        if (b->walk_ticks % 10u == 0u) emit_sfx(game, NT_SND_sndBigDogWalk, NT_SFX_PLAY);
    } else {
        boss_friction(b, 0.4f);
    }
    if (b->ammo > 0u) { /* speed = 1 while spinning */
        const float spd = hypotf(b->vx, b->vy);
        if (spd > 0.01f) { b->vx /= spd; b->vy /= spd; }
    }
    if (hypotf(b->vx, b->vy) > 0.01f) b->move_dir = atan2f(-b->vy, b->vx) * 180.0f / NT_PI;
    boss_move_with_walls(game, b, false);
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->phase == 1u) b->anim_slot = 7u; /* sprScrapBossCharge */
    else if (b->phase == 2u) b->anim_slot = 4u; /* sprScrapBossFire */
    else if (b->phase == 3u) b->anim_slot = 9u; /* sprScrapBossStop (gun slot) */
    else if (b->walk_ticks > 0u) b->anim_slot = 1u;
    else b->anim_slot = 0u;
}
