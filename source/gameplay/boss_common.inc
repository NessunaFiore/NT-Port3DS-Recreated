/* Boss spawning, damage and shared boss movement.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

NtHandle nt_game_spawn_boss(NtGame *game, uint8_t boss_id, float x, float y, uint32_t loops)
{
    NtHandle invalid = { UINT16_MAX, 0u };
    const NtBossData *bd = nt_boss_by_id(boss_id);
    void *item = NULL;
    NtHandle h;
    NtGameBoss *b;
    if (!game || !bd) return invalid;
    h = nt_pool_alloc(&game->boss_pool, &item);
    if (h.index == UINT16_MAX || !item) return invalid;
    b = (NtGameBoss *)item;
    memset(b, 0, sizeof(*b));
    b->boss_id = boss_id;
    b->active = 1u;
    b->dead = 0u;
    b->phase = 0u;
    b->intro_done = 0u;
    b->facing_right = 0u;
    {   /* Boss Create (1 + loops / n), then enemy/Create_0.gml:7 (1 + loops / 20), rounded once. */
        const NtBossData *bd = nt_boss_by_id(boss_id);
        float hp = bd ? (float)bd->base_hp : 100.0f;
        if (bd && bd->loop_hp_divisor > 0.0f) hp *= 1.0f + (float)loops / bd->loop_hp_divisor;
        b->max_hp = (int32_t)ceilf(hp * (1.0f + (float)loops / 20.0f) - 0.01f);
    }
    b->hp = b->max_hp;
    b->x = x;
    b->y = y;
    b->z = 0.0f;
    b->hit_radius = bd->hit_radius;
    b->loops = loops;
    b->turn = (nt_rng_bounded(&game->rng, 2u) == 0u) ? 1 : -1;
    if (boss_id == NT_BOSS_BANDIT) {
        /* BanditBoss/Create_0.gml:22-29 */
        b->ammo = 10u;
        b->chargewait = 2u;
        b->alarm1 = 1u;
    } else if (boss_id == NT_BOSS_SCRAP) {
        /* BecomeScrapBoss/Create_0.gml:3-15: starts SLEEPING (30 HP, sprScrapBossSleep)! */
        b->sleeping = 1u;
        b->hp = 30;
        b->max_hp = 30;
        b->sleep_timer = 0u;
        b->anim_slot = 5u; /* sprScrapBossSleep */
        b->alarm0 = 30u;
    } else if (boss_id == NT_BOSS_LIL_HUNTER) {
        /* LilHunter/Create_0.gml:20-23 */
        b->spawns_left = 6u;
        b->alarm1 = (uint16_t)(30u + nt_rng_bounded(&game->rng, 91u));
        b->alarm2 = 30u;
    } else if (boss_id == NT_BOSS_FROG_QUEEN) {
        /* FrogQueen/Create_0.gml:22 */
        b->alarm1 = 60u;
    } else if (boss_id == NT_BOSS_HYPER_CRYSTAL) {
        /* HyperCrystal/Create_0.gml:6-9,19-20: 4 PortalClear (+-48,0 / 0,+-48) */
        clear_walls_box(game, x - 48.0f, y, 32.0f);
        clear_walls_box(game, x + 48.0f, y, 32.0f);
        clear_walls_box(game, x, y - 48.0f, 32.0f);
        clear_walls_box(game, x, y + 48.0f, 32.0f);
        b->alarm1 = (uint16_t)(30u + nt_rng_bounded(&game->rng, 60u));
        /* alarm[2] is only armed when the player hides. */
    } else if (boss_id == NT_BOSS_TECHNOMANCER) {
        /* TechnoMancer/Create_0.gml: every console starts main; first alarm at 300. */
        clear_walls_radius(game, x, y, 48.0f, false);
        b->is_main = 1u;
        b->alarm1 = 300u;
    } else if (boss_id == NT_BOSS_NOTHING) {
        /* Nothing/Create_0.gml:1-25 (Palace 7-3) */
        b->alarm1 = 60u;
        b->attack_mode = 2u;
    } else if (boss_id == NT_BOSS_NOTHING2) {
        /* Nothing2/Create_0.gml */
        b->alarm0 = 1u;
        b->alarm1 = 90u;
        b->attack_mode = 1u;
        b->turn = nt_rng_bounded(&game->rng, 2u) ? 1 : -1;
        b->charge = nt_rng_bounded(&game->rng, 2u) ? 1 : -1;
        b->move_dir = rng_range(&game->rng, 0.0f, 360.0f);
        b->aim_deg = rng_range(&game->rng, 0.0f, 360.0f);
    } else if (boss_id == NT_BOSS_VAN) {
        /* Van/Create_0.gml + Alarm_0..4: drives fast breaking walls, opens door (can_hq), deploys IDPD! */
        const NtEntity *pl_v = nt_game_player(game);
        b->phase = 0u; /* driving */
        b->facing_right = (pl_v && pl_v->x >= x) ? 1u : 0u;
        b->vx = b->facing_right ? 8.0f : -8.0f; /* Van/Create_0.gml:24 drivespeed = 8 */
        b->vy = 0.0f;
        b->alarm0 = 40u; /* Van/Create_0.gml: alarm[0] = 40 */
        b->bounces = 6u; /* wallbreak budget */
    } else if (boss_id == NT_BOSS_LAST) {
        /* Last/Create_0.gml:1-25 (IDPD Captain — HQ 106-3) */
        nt_game_spawn_explosion_typed(game, x, y, NT_EXPLO_POPO);
        b->alarm1 = 15u;
        b->attack_mode = 0u;
    } else {
        b->alarm0 = 30u;
        b->alarm1 = 45u;
    }
    return h;
}

static void spawn_bigdog_missile(NtGame *game, float x, float y, float angle_deg)
{
    /* ScrapBossMissile/Create_0.gml:2-3: max_hp=22 (stored in knockback), meleedamage=5, speed=2 */
    void *slot = NULL;
    NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
    NtGameProjectile *p = (NtGameProjectile *)slot;
    const float rad = angle_deg * NT_PI / 180.0f;
    if (ph.index == UINT16_MAX || !p) return;
    game->projectile_generations[ph.index] = ph.generation;
    memset(p, 0, sizeof(*p));
    p->x = x; p->y = y;
    p->vx = cosf(rad) * 2.0f;
    p->vy = -sinf(rad) * 2.0f;
    p->angle_degrees = angle_deg;
    p->damage = 5.0f;
    p->knockback = 22.0f; /* Remaining missile HP (shootable!) */
    p->bouncing = 1u;
    p->bouncer = 1u; /* no Bullet2 friction or fade-out: the GML missile keeps speed = 2 until it dies */
    p->wallbounce = 6;
    p->hostile = 26u; /* NT_GAME_DRAW_BIGDOG_MISSILE */
    p->source = game->acting_source;
    p->lifetime_ticks = 0u; /* dies 50 ticks after its last hit */
}

static void spawn_boss_bouncer(NtGame *game, float x, float y, float angle_deg, float speed, float damage)
{
    void *slot = NULL;
    NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
    NtGameProjectile *p = (NtGameProjectile *)slot;
    const float rad = angle_deg * NT_PI / 180.0f;
    if (ph.index == UINT16_MAX || !p) return;
    game->projectile_generations[ph.index] = ph.generation;
    memset(p, 0, sizeof(*p));
    p->x = x; p->y = y;
    p->vx = cosf(rad) * speed;
    p->vy = -sinf(rad) * speed;
    p->angle_degrees = angle_deg;
    p->damage = damage;
    p->hostile = 30u; /* LHBouncer: bounce = 0, dies on the first wall */
    p->source = game->acting_source;
    p->lifetime_ticks = 240u;
}

static void kill_all_enemies_for_secret_portal(NtGame *game);

enum { TECHNO_INACTIVE, TECHNO_IDLE, TECHNO_FIRE1, TECHNO_FIRE2, TECHNO_APPEAR, TECHNO_DISAPPEAR,
    TECHNO_DEAD };

static void lilhunter_ring(NtGame *game, NtGameBoss *b);

static void boss_motion_add(NtGameBoss *b, float deg, float speed);
static void boss_friction(NtGameBoss *b, float amount);
static void bigdog_wake(NtGame *game, NtGameBoss *b);

bool nt_game_damage_boss(NtGame *game, size_t slot, float damage)
{
    NtGameBoss *b;
    const NtBossData *bd;
    int32_t dmg;
    if (!game || slot >= NT_GAME_BOSS_CAPACITY || !game->boss_used[slot]) return false;
    b = &game->boss_storage[slot];
    if (!b->active || b->dead) return false;
    if (b->boss_id == NT_BOSS_NOTHING && b->phase != 3u) {
        emit_sfx(game, NT_SND_sndHitRock, NT_SFX_PLAY);
        if (b->phase == 1u) {
            b->phase = 2u;
            b->sleep_timer = 0u;
            b->image_index = 0.0f;
            nt_game_add_screenshake(game, 5.0f);
            emit_sfx(game, NT_SND_sndBecomeNothingHurt, NT_SFX_PLAY);
        }
        return true;
    }
    dmg = (int32_t)ceilf(damage);
    if (dmg < 1) dmg = 1;
    b->hp -= dmg;
    b->hurt_ticks = 6u;
    {
        const NtBossData *sd = nt_boss_by_id(b->boss_id);
        if (b->boss_id == NT_BOSS_NOTHING && b->hp > 0 && (b->voice_flags & 6u))
            emit_sfx(game, (b->voice_flags & 4u) ? NT_SND_sndNothingHurtLow : NT_SND_sndNothingHurtMid,
                NT_SFX_HIT);
        else
            emit_object_sfx(game, sd ? sd->gml_name : "enemy", b->x, b->y,
                b->hp <= 0 && !(b->boss_id == NT_BOSS_SCRAP && b->sleeping == 1u));
    }
    if (b->boss_id == NT_BOSS_SCRAP && b->sleeping == 1u) {
        if (b->hp <= 0) {
            bigdog_wake(game, b);
            b->anim_slot = 6u; /* sprScrapBossIntro */
        }
        return true;
    }
    if (b->hp <= 0) {
        b->hp = 0;
        b->dead = 1u;
        {
            /* scrOnBossKill: Technomancer counts when the last one falls. */
            unsigned other;
            bool last = true;
            for (other = 0u; b->boss_id == NT_BOSS_TECHNOMANCER && other < NT_GAME_BOSS_CAPACITY; ++other)
                if (other != slot && game->boss_used[other] && !game->boss_storage[other].dead &&
                    game->boss_storage[other].boss_id == NT_BOSS_TECHNOMANCER)
                    last = false;
            if (last) game->events.bosses |= 1u << b->boss_id;
        }
        b->dead_ticks = 90u;
        b->image_index = 0.0f;
        b->z = 0.0f;
        bd = nt_boss_by_id(b->boss_id);
        if (bd && bd->raddrop > 0u)
            (void)nt_game_spawn_rads_ex(game, b->x, b->y, bd->raddrop, 0.0f, 0.0f, false, false, 0u);
        if (b->boss_id == NT_BOSS_BANDIT) {
            /* BanditBoss/Destroy_0: two scrDrop(200, 0); Rebel's line on loop 0. */
            unsigned k, n;
            for (k = 0u; k < 2u; ++k)
                for (n = 0u; n < 32u; ++n)
                    if (nt_game_spawn_enemy_drop(game, "Bandit", b->x + (k ? 8.0f : -8.0f), b->y,
                        nt_rng_next(&game->rng))) break;
            if (!b->loops && team_race(game, NT_RACE_REBEL))
                emit_sfx(game, NT_SND_sndMutant10KillBigBandit, NT_SFX_PLAY);
            if (game->can_oasis) {
                game->can_oasis = 0u;
                kill_all_enemies_for_secret_portal(game); /* BanditBoss/Destroy_0.gml:13-22 */
                game->secret_portal_area = 101;
                (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, b->x, b->y, false);
                game->portal_active = true;
                game->portal_x = b->x;
                game->portal_y = b->y;
            }
        } else if (b->boss_id == NT_BOSS_VAN) {
            /* Van/Destroy_0.gml:5-13: 3 drops + 3 PopoExplosions + 7 BlueFlames! */
            unsigned vk;
            for (vk = 0u; vk < 3u; ++vk) {
                (void)nt_game_spawn_enemy_drop(game, "Grunt", b->x, b->y, nt_rng_next(&game->rng));
                nt_game_spawn_explosion_typed(game,
                    b->x + rng_range(&game->rng, -12.0f, 12.0f),
                    b->y + rng_range(&game->rng, -12.0f, 12.0f), NT_EXPLO_POPO);
            }
            for (vk = 0u; vk < 21u; ++vk) { /* 3 x 7 BlueFlame, orandom(48) */
                (void)queue_hostile_projectile(game, b->x + rng_range(&game->rng, -48.0f, 48.0f),
                    b->y + rng_range(&game->rng, -48.0f, 48.0f),
                    rng_range(&game->rng, 0.0f, 360.0f), 2.0f, 2.0f, 33u);
            }
            emit_sfx(game, NT_SND_sndIDPDNadeExplo, NT_SFX_PLAY);
            if (!game->debug_map_active && b->loops > 2u) {
                /* Van/Destroy_0.gml:19-23: only a freak van releases PopoFreaks. */
                for (vk = 0u; vk < 3u && nt_game_live_enemies(game) < 24u; ++vk)
                    (void)nt_game_spawn_enemy(game, "PopoFreak", b->x, b->y, nt_rng_next(&game->rng));
            }
        } else if (b->boss_id == NT_BOSS_SCRAP) {
            /* ScrapBoss/Destroy_0: scrDrop(0, 100), then BigDogExplo. */
            (void)spawn_weapon_pickup(game, b->x, b->y, decide_slice_weapon(game, 0), true, false, true);
            b->dead_ticks = 50u;
        } else if (b->boss_id == NT_BOSS_LIL_HUNTER) {
            /* LilHunter/Destroy_0: PortalClear, Explosion, 80 TrapFire, then LilHunterDie. */
            const NtEntity *p = nt_game_player(game);
            unsigned n;
            clear_walls_box(game, b->x, b->y, 32.0f);
            nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_NORMAL);
            lilhunter_ring(game, b);
            for (n = 0u; n < 32u; ++n) /* scrDrop(200, 0): a pickup for sure */
                if (nt_game_spawn_enemy_drop(game, "Bandit", b->x, b->y, nt_rng_next(&game->rng))) break;
            emit_sfx(game, NT_SND_sndLilHunterBreak, NT_SFX_PLAY);
            b->bounces = 0u;
            b->orbit_dist = rng_range(&game->rng, 5.0f, 10.0f) * (nt_rng_bounded(&game->rng, 2u) ? 1.0f : -1.0f);
            b->move_dir = p ? atan2f(-(p->y - b->y), p->x - b->x) * 180.0f / NT_PI
                            : rng_range(&game->rng, 0.0f, 360.0f);
            b->vx = cosf(b->move_dir * NT_PI / 180.0f) * 2.0f;
            b->vy = -sinf(b->move_dir * NT_PI / 180.0f) * 2.0f;
            b->dead_ticks = 600u;
        } else if (b->boss_id == NT_BOSS_FROG_QUEEN) {
            /* FrogQueen/Destroy_0: with a golden weapon in hand she also leaves the Frog Pistol,
               which turns golden once stored in the Crown Vault chest. */
            const NtWeaponData *w1 = nt_game_current_weapon(game), *w2 = nt_game_secondary_weapon(game);
            if ((w1 && nt_weapon_is_gold(w1->id)) || (w2 && nt_weapon_is_gold(w2->id)))
                (void)spawn_weapon_pickup(game, b->x, b->y, 120u, true, false, true); /* wep_frog_pistol */
            /* FrogQueen/Destroy_0: two sure drops, then FrogQueenDeath (sprFrogQueenDying). */
            unsigned k, n;
            for (k = 0u; k < 2u; ++k)
                for (n = 0u; n < 32u; ++n)
                    if (nt_game_spawn_enemy_drop(game, "Bandit", b->x + (k ? 8.0f : -8.0f), b->y,
                        nt_rng_next(&game->rng))) break;
            b->dead_ticks = 75u; /* 30 frames at 0.4 */
        } else if (b->boss_id == NT_BOSS_TECHNOMANCER) {
            /* TechnoMancer/Destroy_0.gml: the others switch at once; 2 drops. */
            size_t ti;
            unsigned others = 0u;
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x - 8.0f, b->y, nt_rng_next(&game->rng));
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x + 8.0f, b->y, nt_rng_next(&game->rng));
            for (ti = 0u; ti < NT_GAME_BOSS_CAPACITY; ++ti) {
                NtGameBoss *o = &game->boss_storage[ti];
                if (o == b || !game->boss_used[ti] || !o->active || o->dead ||
                    o->boss_id != NT_BOSS_TECHNOMANCER) continue;
                o->alarm4 = 1u;
                ++others;
            }
            b->phase = others ? TECHNO_DISAPPEAR : TECHNO_DEAD;
            if (!others) emit_sfx(game, NT_SND_sndTechnomancerDead, NT_SFX_PLAY);
        } else if (b->boss_id == NT_BOSS_LAST) {
            /* Last/Destroy_0.gml + LastDie: clear hostile projectiles, 3 PopoExplosions, BigPortal to next loop! */
            size_t pi;
            for (pi = 0u; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
                if (game->projectile_used[pi] && game->projectile_storage[pi].hostile)
                    release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
            }
            if (!game->debug_map_active)
                win_begin(game, NT_WIN_CAPTAIN, NT_WIN_LASTDIE, b->x, b->y, 18u);
            game->win_body_x = b->x;
            game->win_body_y = b->y;
            b->active = 0u; /* Last/Destroy_0: the object is gone, LastDie takes its place */
        } else if (b->boss_id == NT_BOSS_NOTHING) {
            /* Nothing/Destroy_0: enemies and hostile projectiles go; NothingDeath follows. */
            size_t pi;
            for (pi = 0u; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi)
                if (game->projectile_used[pi] && game->projectile_storage[pi].hostile)
                    release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
            kill_all_enemies_for_secret_portal(game);
            b->alarm4 = 0u;
            b->dead_ticks = 110u; /* 90 of explosions + the death animation */
            emit_sfx(game, NT_SND_sndNothingDeath1, NT_SFX_PLAY);
        } else if (b->boss_id == NT_BOSS_NOTHING2) {
            /* Nothing2/Destroy_0, then Nothing2Death for 80 ticks. */
            size_t pi;
            for (pi = 0u; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi)
                if (game->projectile_used[pi] && game->projectile_storage[pi].hostile)
                    release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
            emit_sfx(game, NT_SND_sndNothing2DeadStart, NT_SFX_PLAY);
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x - 10.0f, b->y, nt_rng_next(&game->rng));
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x + 10.0f, b->y, nt_rng_next(&game->rng));
            b->dead_ticks = 80u;
        } else if (b->boss_id == NT_BOSS_HYPER_CRYSTAL) {
            /* HyperCrystal/Destroy_0: three drops. */
            unsigned k;
            for (k = 0u; k < 3u; ++k)
                (void)nt_game_spawn_enemy_drop(game, "LaserCrystal", b->x + (float)k * 8.0f - 8.0f, b->y,
                    nt_rng_next(&game->rng));
            if (nt_rng_bounded(&game->rng, 100u) < 5u)
                (void)spawn_weapon_pickup(game, b->x, b->y, decide_slice_weapon(game, 0), true, false, true);
        } else {
            nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_NORMAL);
        }
        nt_game_add_freeze(game, 50u); /* boss death */
        ++game->enemies_killed;
        if (b->boss_id == NT_BOSS_VAN || b->boss_id == NT_BOSS_LAST || b->boss_id == NT_BOSS_LIL_HUNTER)
            game->want_van_canspawn = 1u; /* Van/Destroy_0.gml:21, scrOnPopoKill */
        if (b->boss_id != NT_BOSS_SCRAP && b->boss_id != NT_BOSS_FROG_QUEEN) { /* their corpses place it */
            game->portal_candidate_valid = true;
            game->portal_candidate_x = b->x;
            game->portal_candidate_y = b->y;
            game->portal_candidate_delay = 15u;
        }
    }
    return true;
}

size_t nt_game_live_bosses(const NtGame *game)
{
    size_t i, count = 0u;
    if (!game) return 0u;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *bs = &game->boss_storage[i];
        /* NothingDeath keeps the level open until it spawns its BigPortal. */
        if (game->boss_used[i] && bs->active &&
            (!bs->dead || ((bs->boss_id == NT_BOSS_NOTHING || bs->boss_id == NT_BOSS_NOTHING2) &&
                bs->dead_ticks > 0u)))
            ++count;
    }
    return count;
}

const NtGameBoss *nt_game_active_boss(const NtGame *game)
{
    size_t i;
    if (!game) return NULL;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        if (game->boss_used[i] && game->boss_storage[i].active && !game->boss_storage[i].dead)
            return &game->boss_storage[i];
    }
    return NULL;
}

static void boss_move_with_walls(NtGame *game, NtGameBoss *b, bool destroy_walls)
{
    if (!destroy_walls && !game->debug_map_active && blocked(game, b->x, b->y)) {
        int r, k; /* already inside a wall: step out to the nearest free spot */
        for (r = 4; r <= 48; r += 4) for (k = 0; k < 8; ++k) {
            const float x = b->x + (float)r * cosf((float)k * NT_PI / 4.0f);
            const float y = b->y + (float)r * sinf((float)k * NT_PI / 4.0f);
            if (!blocked(game, x, y)) { b->x = x; b->y = y; r = 48; break; }
        }
    }
    const float nx = b->x + b->vx;
    const float ny = b->y + b->vy;
    if (blocked(game, nx, b->y)) {
        if (destroy_walls) {
            clear_walls_radius(game, nx, b->y, 18.0f, false);
        } else {
            b->vx = -b->vx * 0.6f;
        }
    } else {
        b->x = nx;
    }
    if (blocked(game, b->x, ny)) {
        if (destroy_walls) {
            clear_walls_radius(game, b->x, ny, 18.0f, false);
        } else {
            b->vy = -b->vy * 0.6f;
        }
    } else {
        b->y = ny;
    }
}

static void boss_motion_add(NtGameBoss *b, float deg, float speed)
{
    b->vx += cosf(deg * NT_PI / 180.0f) * speed;
    b->vy -= sinf(deg * NT_PI / 180.0f) * speed;
}

static void boss_friction(NtGameBoss *b, float amount)
{
    const float s = hypotf(b->vx, b->vy);
    if (s <= amount) b->vx = b->vy = 0.0f;
    else { b->vx *= (s - amount) / s; b->vy *= (s - amount) / s; }
}

/* BigDog wakes: 10 Dust, walls broken, Raven/scrRavenLift, intro 20 ticks later. */
static void bigdog_wake(NtGame *game, NtGameBoss *b)
{
    size_t i;
    NtEntity *player = nt_entity_get(&game->entities, game->player);
    b->sleeping = 2u;
    b->sleep_timer = 20u;
    b->max_hp = (int32_t)ceilf((float)nt_boss_scaled_hp(NT_BOSS_SCRAP, b->loops) *
        (1.0f + (float)b->loops / 20.0f));
    b->hp = b->max_hp;
    b->image_index = 0.0f;
    clear_walls_radius(game, b->x, b->y, 36.0f, false);
    for (i = 0u; i < 10u; ++i) {
        NtGameShell *dust = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!dust) break;
        memset(dust, 0, sizeof(*dust));
        dust->x = b->x; dust->y = b->y;
        dust->vx = cosf((float)i * 36.0f * NT_PI / 180.0f) * 8.0f;
        dust->vy = -sinf((float)i * 36.0f * NT_PI / 180.0f) * 8.0f;
        dust->life_frames = 12u;
        dust->bullet_hit = 19u;
    }
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *e = &game->enemy_storage[i];
        NtEntity *ent = game->enemy_used[i] ? nt_entity_get(&game->entities, e->entity) : NULL;
        if (ent && player && e->active && !e->dead && e->source && strcmp(e->source->name, "Raven") == 0)
            ai_raven_lift(game, ent, e, player);
    }
}
