/* Enemy AI: per-enemy alarms and movement rules.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static bool ai_chance(NtGame *game, uint32_t favourable, uint32_t total)
{
    return nt_rng_bounded(&game->rng, total) < favourable;
}

static bool ai_is_freak(const char *name)
{
    return strcmp(name, "Freak") == 0 || strcmp(name, "RhinoFreak") == 0 ||
        strcmp(name, "ExploFreak") == 0;
}

static bool ai_is_rat(const char *name)
{
    return strcmp(name, "Rat") == 0 || strcmp(name, "FastRat") == 0 ||
        strcmp(name, "BoneFish") == 0;
}

static bool ai_is_spider(const char *name)
{
    return strcmp(name, "Spider") == 0 || strcmp(name, "InvSpider") == 0;
}

static bool ai_is_crystal(const char *name)
{
    return strcmp(name, "LaserCrystal") == 0 || strcmp(name, "InvLaserCrystal") == 0 ||
        strcmp(name, "LightningCrystal") == 0;
}

static bool ai_is_guardian(const char *name)
{
    return strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0;
}

/* Create_0.gml alarm[1] of the objects handled here. */
static void strict_ai_spawn(NtRng *rng, NtGameEnemy *enemy, const char *name)
{
    float base = 0.0f, spread = 0.0f;
    if (strcmp(name, "FastRat") == 0) enemy->life_ticks = 900u;
    if (ai_is_freak(name)) { base = 20.0f; spread = 10.0f; }
    else if (strcmp(name, "FastRat") == 0) { base = 1.0f; spread = 90.0f; }
    else if (strcmp(name, "Rat") == 0 || strcmp(name, "BoneFish") == 0 ||
        ai_is_spider(name) || strcmp(name, "Necromancer") == 0 ||
        strcmp(name, "Raven") == 0) { base = 30.0f; spread = 90.0f; }
    else if (strcmp(name, "Exploder") == 0) { base = 40.0f; spread = 40.0f; }
    else if (strcmp(name, "SnowTank") == 0) { base = 30.0f; spread = 10.0f; }
    else if (strcmp(name, "GoldSnowTank") == 0) { base = 120.0f; spread = 10.0f; }
    else if (strcmp(name, "InvLaserCrystal") == 0) { base = 30.0f; spread = 90.0f; }
    else if (ai_is_crystal(name)) { base = 50.0f; spread = 90.0f; }
    else if (ai_is_guardian(name)) { base = 40.0f; spread = 10.0f; }
    else if (strcmp(name, "ExploGuardian") == 0 || strcmp(name, "PopoFreak") == 0) {
        base = 20.0f; spread = 10.0f;
    } else if (strcmp(name, "SuperFireBaller") == 0) { base = 10.0f; spread = 10.0f; }
    else if (strcmp(name, "SnowBot") == 0) { base = 80.0f; }
    else if (strcmp(name, "Wolf") == 0) { base = 60.0f; spread = 40.0f; enemy->walk_ticks = 30u; }
    else if (strcmp(name, "FrogEgg") == 0) { base = 120.0f; }
    else if (strcmp(name, "Gator") == 0) { base = 30.0f; spread = 90.0f; }
    else if (strcmp(name, "Salamander") == 0) { base = 60.0f; spread = 90.0f; }
    else if (strcmp(name, "SuperFrog") == 0) { base = 40.0f; spread = 40.0f; }
    else if (strcmp(name, "Grunt") == 0) { base = 30.0f; spread = 15.0f; enemy->grenades = 2u; }
    else if (strcmp(name, "Inspector") == 0) { base = 30.0f; spread = 15.0f; enemy->grenades = 4u; }
    else if (strcmp(name, "EliteInspector") == 0) { base = 30.0f; spread = 15.0f; enemy->grenades = 5u; }
    else if (strcmp(name, "EliteGrunt") == 0) { base = 25.0f; enemy->grenades = 4u; }
    else if (strcmp(name, "Shielder") == 0 || strcmp(name, "EliteShielder") == 0) {
        base = 30.0f; spread = 15.0f; enemy->freeze = 20u;
    }
    else return;
    enemy->alarm_ticks = (uint16_t)rng_range(rng, base, base + spread);
    if (strcmp(name, "Raven") == 0) enemy->variant = 60u; /* nofly = 30, in half steps */
}

/* scripts/scrRavenLift/scrRavenLift.gml */
static void ai_raven_lift(NtGame *game, const NtEntity *entity, NtGameEnemy *enemy,
    const NtEntity *player)
{
    unsigned tries;
    if (!player || enemy->flight_phase || enemy->variant) return;
    for (tries = 0; tries < 8u; ++tries) {
        const float dir = (angle_to_player(entity, player) +
            rng_range(&game->rng, -25.0f, 25.0f)) * NT_PI / 180.0f;
        const float tx = entity->x + cosf(dir) * 128.0f +
            rng_range(&game->rng, -48.0f, 48.0f);
        const float ty = entity->y - sinf(dir) * 128.0f +
            rng_range(&game->rng, -48.0f, 48.0f);
        if (enemy_blocked(game, enemy, tx, ty)) continue;
        if (hypotf(tx - entity->x, ty - entity->y) <= 16.0f) continue;
        enemy->target_x = tx;
        enemy->target_y = ty;
        enemy->flight_z = 0.0f;
        enemy->flight_phase = 1u;
        enemy->variant = 100u; /* nofly = 50 */
        return;
    }
}

/* objects/Raven/Alarm_1.gml: "with Raven" flock take-off and furthest partner. */
static void ai_raven_flock(NtGame *game, const NtEntity *entity, NtGameEnemy *enemy,
    const NtEntity *player, bool call_nearby)
{
    NtGameEnemy *furthest = NULL;
    const NtEntity *furthest_entity = NULL;
    float best = -1.0f;
    size_t i;
    if (!player) return;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *other = &game->enemy_storage[i];
        const NtEntity *body;
        float d;
        if (!game->enemy_used[i] || other == enemy || !other->active || other->dead ||
            !other->source || strcmp(other->source->name, "Raven") != 0) continue;
        body = nt_entity_get(&game->entities, other->entity);
        if (!body) continue;
        d = hypotf(body->x - entity->x, body->y - entity->y);
        if (call_nearby) {
            if (d < 120.0f && !enemy_line_blocked(game, player->x, player->y,
                body->x, body->y) && ai_chance(game, 2u, 3u))
                ai_raven_lift(game, body, other, player);
        } else if (d > best) {
            best = d; furthest = other; furthest_entity = body;
        }
    }
    if (furthest) ai_raven_lift(game, furthest_entity, furthest, player);
}

/* objects/Necromancer/Alarm_1.gml: ReviveCircle on the nearest visible Corpse. */
static bool ai_revive_nearest(NtGame *game, const NtEntity *entity, NtGameEnemy *enemy)
{
    const NtGameCorpse *best = NULL;
    float best_d = HUGE_VALF;
    NtGameShell *circle;
    size_t i;
    if (game->enemy_pool.live >= 48u) return false;
    for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i) {
        const NtGameCorpse *corpse = &game->corpse_storage[i];
        float d;
        if (!corpse->active) continue;
        d = hypotf(corpse->x - entity->x, corpse->y - entity->y);
        if (d < best_d) { best_d = d; best = corpse; }
    }
    if (!best || enemy_line_blocked(game, entity->x, entity->y, best->x, best->y))
        return false;
    circle = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (!circle) return false;
    memset(circle, 0, sizeof(*circle));
    circle->x = best->x; circle->y = best->y;
    circle->life_frames = 30u; /* ReviveCircle/Create_0.gml:1 */
    circle->bullet_hit = 7u;
    enemy->gun_angle = atan2f(-(best->y - entity->y), best->x - entity->x) *
        180.0f / NT_PI;
    return true;
}

static void ai_wander(NtGame *game, NtEntity *entity, NtGameEnemy *enemy)
{
    enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
    ai_motion_add(entity, enemy->wander_angle, 0.4f);
    enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
    enemy->alarm_ticks = (uint16_t)(enemy->walk_ticks + ai_ticks(game, 10.0f, 30.0f));
    enemy->gun_angle = enemy->wander_angle;
}

static void ai_walk(NtGame *game, NtEntity *entity, NtGameEnemy *enemy, float angle,
    float base, float spread)
{
    enemy->wander_angle = angle;
    ai_set_motion(entity, angle, 0.4f);
    enemy->walk_ticks = ai_ticks(game, base, spread);
}

/* "No line of sight" wander shared by the ranged enemies. */
static void ai_stroll(NtGame *game, NtEntity *entity, NtGameEnemy *enemy, float base,
    float extra_base, float extra_spread)
{
    enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
    ai_motion_add(entity, enemy->wander_angle, 0.4f);
    enemy->walk_ticks = ai_ticks(game, base, 10.0f);
    enemy->alarm_ticks = (uint16_t)(enemy->walk_ticks +
        ai_ticks(game, extra_base, extra_spread));
    enemy->gun_angle = enemy->wander_angle;
}

static void spawn_toxic_gas(NtGame *game, float x, float y, unsigned count)
{
    unsigned i;
    for (i = 0; i < count; ++i) {
        NtGameShell *gas = (NtGameShell *)nt_ring_push(&game->decor_ring);
        const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        const float s = rng_range(&game->rng, 0.2f, 1.5f) +
            (team_ultra(game, NT_RACE_FROG, 2u) ? 1.0f : 0.0f);
        if (!gas) return;
        memset(gas, 0, sizeof(*gas));
        gas->x = x; gas->y = y;
        gas->vx = cosf(a) * s; gas->vy = -sinf(a) * s;
        gas->rotation = rng_range(&game->rng, 0.0f, 360.0f);
        gas->life_frames = 75u;
        gas->bullet_hit = 10u; /* ToxicGas */
    }
}

static unsigned ai_live_nades(const NtGame *game)
{
    unsigned n = 0u;
    size_t i;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game->projectile_used[i] && game->projectile_storage[i].hostile == 19u) ++n;
    return n;
}

static void ai_popo_nade(NtGame *game, const NtEntity *entity, NtGameEnemy *enemy)
{
    enemy->gun_angle = atan2f(-(enemy->target_y - entity->y),
        enemy->target_x - entity->x) * 180.0f / NT_PI;
    --enemy->grenades;
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -10.0f, 10.0f), 10.0f, 0.0f, 0.0f, 19u);
}

/* Grunt/Inspector grenade test: toward the last place the target was seen. */
static bool ai_popo_wants_nade(NtGame *game, const NtEntity *entity,
    const NtGameEnemy *enemy, const NtEntity *player)
{
    if (!enemy->grenades || enemy->freeze <= 40u) return false;
    if (!ai_chance(game, 1u, 5u + ai_live_nades(game) * 3u)) return false;
    return (hypotf(enemy->target_x - player->x, enemy->target_y - player->y) < 96.0f &&
        hypotf(entity->x - enemy->target_x, entity->y - enemy->target_y) > 64.0f) ||
        ai_chance(game, 1u, 12u);
}

static void ai_shield(NtGameEnemy *enemy, uint16_t ticks)
{
    enemy->rage = 1u; /* PopoShield / EliteShield */
    enemy->image_index = 0.0f;
    enemy->walk_ticks = 0u;
    enemy->alarm_ticks = ticks;
}

/* Stage D (I01-I14) Alarm_1.gml handlers. */
static bool strict_ai_alarm_ranged(NtGame *game, NtEntity *entity, NtGameEnemy *enemy,
    const NtEntity *player, bool visible, float distance, float target_angle)
{
    const char *name = enemy->source->name;
    if (!player) return false;
    if (visible && (strcmp(name, "Grunt") == 0 || strcmp(name, "Inspector") == 0 ||
        strcmp(name, "EliteInspector") == 0)) {
        enemy->target_x = player->x; /* lastx / lasty */
        enemy->target_y = player->y;
    }
    if (strcmp(name, "Ratking") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 30.0f, 10.0f);
        enemy->walk_ticks = ai_ticks(game, 10.0f, 10.0f);
        if (visible && !enemy->ammo && ai_chance(game, 1u, 3u)) {
            enemy->ammo = (uint16_t)(3u + nt_rng_bounded(&game->rng, 3u));
            enemy->fire_ticks = 1u;
            enemy->alarm2_ticks = 1u;
            enemy->gun_angle = target_angle;
            enemy->alarm_ticks = ai_ticks(game, 30.0f, 5.0f);
            enemy->walk_ticks = ai_ticks(game, 40.0f, 10.0f);
        }
        enemy->wander_angle = target_angle + 180.0f + rng_range(&game->rng, -40.0f, 40.0f);
        ai_set_motion(entity, enemy->wander_angle, 0.4f);
        if (distance < 64.0f) {
            enemy->walk_ticks = ai_ticks(game, 40.0f, 10.0f);
            enemy->wander_angle = target_angle + 180.0f +
                rng_range(&game->rng, -10.0f, 10.0f) +
                (ai_chance(game, 2u, 3u) ? 180.0f : 0.0f);
        }
    } else if (strcmp(name, "Salamander") == 0) {
        const bool aimed = visible && ai_chance(game, 1u, 2u);
        enemy->alarm_ticks = ai_ticks(game, 10.0f, 10.0f);
        enemy->walk_ticks = 0u;
        if (aimed || ai_chance(game, 1u, 20u)) {
            enemy->ammo = 45u;
            enemy->fire_ticks = 1u;
            enemy->alarm2_ticks = 5u;
            enemy->gun_angle = aimed ? target_angle + rng_range(&game->rng, -20.0f, 20.0f) :
                rng_range(&game->rng, 0.0f, 360.0f);
        } else {
            ai_walk(game, entity, enemy,
                target_angle + rng_range(&game->rng, -50.0f, 50.0f), 40.0f, 10.0f);
            enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + 40u);
        }
    } else if (strcmp(name, "Wolf") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 30.0f, 20.0f);
        enemy->walk_ticks = enemy->alarm_ticks;
        if (visible) {
            if (ai_chance(game, 1u, 2u)) {
                enemy->wander_angle = enemy->gun_angle = target_angle;
                enemy->fire_ticks = 12u; /* sprWolfFire roll */
                enemy->alarm2_ticks = 10u;
                enemy->image_index = 0.0f;
                enemy->alarm_ticks = 30u;
            } else {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -15.0f, 15.0f);
                if (ai_chance(game, 1u, 4u)) {
                    entity->vx = entity->vy = 0.0f;
                    enemy->walk_ticks = 0u;
                }
            }
        } else {
            if (ai_chance(game, 1u, 3u)) {
                entity->vx = entity->vy = 0.0f;
                enemy->walk_ticks = 0u;
            }
            ai_motion_add(entity, rng_range(&game->rng, 0.0f, 360.0f), 2.0f);
            ai_motion_add(entity, target_angle, 1.5f);
        }
    } else if (strcmp(name, "SuperFrog") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 30.0f, 20.0f);
        if (visible) {
            enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
            ai_set_motion(entity, enemy->wander_angle, 2.5f);
        } else {
            ai_motion_add(entity, rng_range(&game->rng, 0.0f, 360.0f), 0.5f);
        }
    } else if (strcmp(name, "Gator") == 0 || strcmp(name, "BuffGator") == 0) {
        const bool buff = name[0] == 'B';
        enemy->alarm_ticks = ai_ticks(game, buff ? 30.0f : 20.0f, 10.0f);
        if (visible) {
            enemy->gun_angle = target_angle;
            if (distance > 48.0f && distance < 128.0f) {
                if (ai_chance(game, 1u, 3u)) {
                    enemy->fire_ticks = 1u;
                    enemy->ammo = 1u;
                    enemy->alarm2_ticks = buff ? 15u : 10u;
                } else {
                    ai_walk(game, entity, enemy,
                        target_angle + rng_range(&game->rng, -90.0f, 90.0f), 10.0f, 10.0f);
                }
            } else {
                ai_walk(game, entity, enemy,
                    target_angle + 180.0f + rng_range(&game->rng, -10.0f, 10.0f), 40.0f, 10.0f);
            }
        } else if (ai_chance(game, 1u, 4u)) {
            ai_stroll(game, entity, enemy, 20.0f, 10.0f, 30.0f);
        }
    } else if (strcmp(name, "Molefish") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 15.0f, 10.0f);
        if (visible) {
            enemy->gun_angle = target_angle;
            if (distance <= 96.0f) {
                ai_walk(game, entity, enemy,
                    target_angle + 180.0f + rng_range(&game->rng, -10.0f, 10.0f), 20.0f, 10.0f);
            } else if (ai_chance(game, 1u, 4u)) {
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    target_angle + rng_range(&game->rng, -2.0f, 2.0f), 4.0f, 3.0f, 3.0f, 3u);
                enemy->alarm_ticks = ai_ticks(game, 20.0f, 5.0f);
            } else {
                ai_walk(game, entity, enemy, target_angle +
                    (ai_chance(game, 1u, 2u) ? 1.0f : -1.0f) *
                    rng_range(&game->rng, 45.0f, 135.0f), 10.0f, 10.0f);
            }
        } else if (ai_chance(game, 1u, 4u)) {
            ai_stroll(game, entity, enemy, 20.0f, 5.0f, 0.0f);
        }
    } else if (strcmp(name, "Molesarge") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 15.0f, 10.0f);
        if (visible) {
            enemy->gun_angle = target_angle;
            if (distance >= 120.0f) {
                ai_walk(game, entity, enemy,
                    target_angle + rng_range(&game->rng, -10.0f, 10.0f), 30.0f, 10.0f);
            } else if (ai_chance(game, 1u, 3u)) {
                static const float spread[5] = { 0.0f, -15.0f, 15.0f, -30.0f, 30.0f };
                const float base = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
                unsigned i;
                for (i = 0; i < 5u; ++i)
                    (void)spawn_enemy_projectile(game, entity->x, entity->y,
                        base + spread[i], rng_range(&game->rng, 10.0f, 12.0f),
                        1.0f, 3.0f, 8u);
                enemy->gun_angle = base;
                ai_motion_add(entity, base + 180.0f, 3.0f);
                enemy->alarm_ticks = ai_ticks(game, 30.0f, 5.0f);
            } else {
                ai_walk(game, entity, enemy, target_angle +
                    (ai_chance(game, 1u, 2u) ? 1.0f : -1.0f) *
                    rng_range(&game->rng, 45.0f, 135.0f), 10.0f, 10.0f);
            }
        } else if (ai_chance(game, 1u, 4u)) {
            ai_stroll(game, entity, enemy, 20.0f, 5.0f, 0.0f);
        }
    } else if (strcmp(name, "JungleBandit") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 10.0f, 5.0f);
        if (visible) {
            enemy->gun_angle = target_angle;
            if (distance <= 48.0f) {
                ai_walk(game, entity, enemy,
                    target_angle + 180.0f + rng_range(&game->rng, -10.0f, 10.0f), 40.0f, 10.0f);
            } else if (ai_chance(game, 1u, 2u) && distance <= 96.0f) {
                enemy->ammo = 6u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 1u;
                enemy->alarm_ticks = ai_ticks(game, 20.0f, 5.0f);
            } else {
                ai_walk(game, entity, enemy,
                    target_angle + rng_range(&game->rng, -90.0f, 90.0f), 10.0f, 10.0f);
            }
        } else if (ai_chance(game, 1u, 4u)) {
            ai_stroll(game, entity, enemy, 20.0f, 10.0f, 30.0f);
        }
    } else if (strcmp(name, "Jock") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 20.0f, 10.0f);
        enemy->fire_ticks = 0u;
        if (visible) {
            enemy->gun_angle = target_angle;
            if (distance <= 96.0f) {
                ai_walk(game, entity, enemy,
                    target_angle + rng_range(&game->rng, -5.0f, 5.0f), 40.0f, 10.0f);
            } else if (enemy->ammo &&
                ai_chance(game, 1u, enemy->ammo < 8u ? 8u - enemy->ammo : 1u)) {
                --enemy->ammo;
                enemy->fire_ticks = 1u;
                enemy->image_index = 0.0f;
                enemy->alarm_ticks = 8u;
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    target_angle + rng_range(&game->rng, -5.0f, 5.0f),
                    2.0f, 4.0f, 4.0f, 12u);
            } else if (ai_chance(game, 2u, 3u)) {
                ai_walk(game, entity, enemy,
                    target_angle + rng_range(&game->rng, -40.0f, 40.0f), 10.0f, 10.0f);
            }
        } else if (ai_chance(game, 1u, 4u)) {
            ai_stroll(game, entity, enemy, 20.0f, 10.0f, 30.0f);
        }
    } else if (strcmp(name, "Grunt") == 0) {
        const unsigned cooling = game->reload_frames ? 0u : 3u; /* target.can_shoot * 3 */
        enemy->alarm_ticks = ai_ticks(game, 15.0f, 20.0f);
        if (enemy->roll_ticks) return true;
        if (rng_range(&game->rng, 0.0f, (float)entity->hp / 2.0f + 2.0f + (float)cooling) < 1.0f &&
            enemy->freeze > 40u) {
            enemy->wander_angle = target_angle + (distance > 150.0f ?
                rng_range(&game->rng, -30.0f, 30.0f) :
                (ai_chance(game, 1u, 2u) ? 1.0f : -1.0f) * rng_range(&game->rng, 70.0f, 130.0f));
            enemy->roll_ticks = 18u;
            enemy->body_angle = 0.0f;
        } else if (visible) {
            enemy->gun_angle = target_angle;
            if (ai_chance(game, 1u, 2u) && enemy->freeze > 40u) {
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    target_angle + rng_range(&game->rng, -3.0f, 3.0f), 8.0f, 3.0f, 3.0f, 9u);
                enemy->alarm_ticks = ai_ticks(game, 3.0f, 2.0f);
            } else {
                ai_walk(game, entity, enemy, target_angle + (distance > 48.0f ? 0.0f : 180.0f) +
                    rng_range(&game->rng, -25.0f, 25.0f), 10.0f, 10.0f);
                if (enemy->freeze < 40u)
                    enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + ai_ticks(game, 0.0f, 30.0f));
            }
        } else if (ai_chance(game, 1u, 4u)) {
            enemy->wander_angle = enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
        } else if (ai_popo_wants_nade(game, entity, enemy, player)) {
            ai_popo_nade(game, entity, enemy);
        }
    } else if (strcmp(name, "Inspector") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 20.0f, 20.0f);
        enemy->aiming = 0u;
        if (ai_chance(game, 1u, 3u) && enemy->freeze > 40u) {
            enemy->aiming = 1u; /* control */
        } else if (visible) {
            enemy->gun_angle = target_angle;
            if (ai_chance(game, 1u, 2u) && enemy->freeze > 40u) {
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    target_angle + rng_range(&game->rng, -6.0f, 6.0f), 16.0f, 5.0f, 4.0f, 10u);
                enemy->alarm_ticks = ai_ticks(game, 20.0f, 10.0f);
            } else {
                ai_walk(game, entity, enemy, target_angle + (distance > 48.0f ? 0.0f : 180.0f) +
                    rng_range(&game->rng, -25.0f, 25.0f), 10.0f, 10.0f);
                if (enemy->freeze < 40u)
                    enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + ai_ticks(game, 0.0f, 30.0f));
            }
        } else if (ai_chance(game, 1u, 4u)) {
            enemy->wander_angle = enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
        } else if (ai_popo_wants_nade(game, entity, enemy, player)) {
            ai_popo_nade(game, entity, enemy);
        }
    } else if (strcmp(name, "EliteInspector") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 20.0f, 10.0f);
        if (enemy->aiming && ai_chance(game, 1u, 2u)) enemy->aiming = 0u;
        if (ai_chance(game, 1u, 2u) && enemy->freeze > 40u) {
            enemy->aiming = 1u;
            enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + 10u);
        }
        if (visible) {
            enemy->gun_angle = target_angle;
            if (ai_chance(game, 2u, 3u) && enemy->freeze > 40u && distance < 64.0f) {
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 5u;
                enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + 5u);
                enemy->walk_ticks = 0u;
            } else {
                ai_walk(game, entity, enemy,
                    target_angle + rng_range(&game->rng, -20.0f, 20.0f), 30.0f, 10.0f);
                enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks / 2u);
            }
        } else if (ai_chance(game, 2u, 3u)) {
            enemy->wander_angle = enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
        } else if (enemy->grenades && ((ai_chance(game, 1u, 3u + ai_live_nades(game) * 3u) &&
            enemy->freeze > 40u && distance < 160.0f &&
            hypotf(enemy->target_x - player->x, enemy->target_y - player->y) < 160.0f &&
            hypotf(entity->x - enemy->target_x, entity->y - enemy->target_y) > 64.0f) ||
            ai_chance(game, 1u, 8u))) {
            ai_popo_nade(game, entity, enemy);
        }
    } else if (strcmp(name, "EliteGrunt") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 13.0f, 5.0f);
        if (ai_chance(game, 1u, 3u)) enemy->roll_ticks = 0u;
        if (distance < 64.0f && ai_chance(game, 3u, 4u)) {
            enemy->gun_angle = enemy->wander_angle = target_angle;
            enemy->roll_ticks = 0u;
            ai_motion_add(entity, target_angle, 10.0f);
            enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
            enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks / 3u);
        } else if (ai_chance(game, 1u, 2u) && enemy->freeze > 40u) {
            enemy->wander_angle = target_angle + (distance > 150.0f ?
                rng_range(&game->rng, -30.0f, 30.0f) :
                (ai_chance(game, 1u, 2u) ? 1.0f : -1.0f) * rng_range(&game->rng, 70.0f, 130.0f));
            enemy->roll_ticks = 22u;
        }
        if (visible) {
            enemy->gun_angle = target_angle + rng_range(&game->rng, -15.0f, 15.0f);
            if (ai_chance(game, 2u, 3u) && enemy->freeze > 40u) {
                enemy->ammo = 3u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 1u;
                enemy->alarm_ticks = ai_ticks(game, 14.0f, 2.0f);
            } else {
                ai_walk(game, entity, enemy, target_angle + (distance > 48.0f ? 0.0f : 180.0f) +
                    rng_range(&game->rng, -25.0f, 25.0f), 10.0f, 10.0f);
                if (enemy->freeze < 40u)
                    enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + ai_ticks(game, 0.0f, 30.0f));
            }
        } else if (ai_chance(game, 1u, 4u)) {
            enemy->wander_angle = enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
        } else if (enemy->grenades && enemy->freeze > 40u && ai_chance(game, 1u, 5u) &&
            distance < 180.0f) {
            enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + 30u);
            enemy->roll_ticks = 0u;
            enemy->walk_ticks = 0u;
            --enemy->grenades;
            enemy->gun_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -10.0f, 10.0f),
                10.0f, 4.0f, 4.0f, 23u);
        }
    } else if (strcmp(name, "Shielder") == 0 || strcmp(name, "EliteShielder") == 0) {
        const bool elite = name[0] == 'E';
        enemy->alarm_ticks = ai_ticks(game, 15.0f, 5.0f);
        if (enemy->rage) {
            /* Shield over; the EliteShield also relocates its owner. */
            unsigned tries;
            enemy->rage = 0u;
            for (tries = 0; elite && tries < 8u; ++tries) {
                const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float dist = rng_range(&game->rng, 32.0f, 96.0f);
                const float tx = player->x + cosf(dir) * dist;
                const float ty = player->y - sinf(dir) * dist;
                NtGameShell *from, *to;
                if (enemy_blocked(game, enemy, tx, ty)) continue;
                from = (NtGameShell *)nt_ring_push(&game->decor_ring);
                if (from) {
                    memset(from, 0, sizeof(*from));
                    from->x = entity->x; from->y = entity->y;
                    from->life_frames = 16u; from->bullet_hit = 13u;
                }
                to = (NtGameShell *)nt_ring_push(&game->decor_ring);
                if (to) {
                    memset(to, 0, sizeof(*to));
                    to->x = tx; to->y = ty; to->life_frames = 16u; to->bullet_hit = 13u;
                }
                entity->x = tx; entity->y = ty;
                break;
            }
        }
        if (visible) {
            enemy->gun_angle = target_angle;
            if ((elite ? ai_chance(game, 3u, 4u) : ai_chance(game, 1u, 2u)) &&
                enemy->freeze > 40u && distance <= (elite ? 150.0f : 250.0f)) {
                enemy->ammo = elite ? 6u : 8u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = elite ? 5u : 2u;
                enemy->alarm_ticks = elite ? 20u : 50u;
            } else if (ai_chance(game, 1u, 3u)) {
                ai_shield(enemy, 85u);
            } else {
                ai_walk(game, entity, enemy, target_angle + (elite ?
                    rng_range(&game->rng, -25.0f, 25.0f) : distance > 64.0f ?
                    rng_range(&game->rng, -25.0f, 25.0f) :
                    180.0f + rng_range(&game->rng, -45.0f, 45.0f)), 10.0f, 10.0f);
                if (enemy->freeze < 40u)
                    enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + ai_ticks(game, 0.0f, 30.0f));
            }
        } else if (ai_chance(game, 1u, 3u)) {
            enemy->wander_angle = enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
        } else if (enemy->freeze > 40u && ai_chance(game, 1u, 4u) &&
            (elite || distance < 96.0f)) {
            ai_shield(enemy, 75u);
        }
    } else {
        return false;
    }
    return true;
}

static bool strict_ai_alarm_run(NtGame *game, NtEntity *entity, NtGameEnemy *enemy,
    const NtEntity *player, bool visible, float distance, float target_angle)
{
    const char *name = enemy->source->name;
    if (strict_ai_alarm_ranged(game, entity, enemy, player, visible, distance,
        target_angle)) return true;
    if (ai_is_freak(name)) {
        const float arc = strcmp(name, "Freak") == 0 ? 40.0f : 90.0f;
        enemy->alarm_ticks = ai_ticks(game, 6.0f, 5.0f);
        if (visible) {
            enemy->walk_ticks = 20u;
            enemy->wander_angle = target_angle + rng_range(&game->rng, -arc, arc);
            ai_motion_add(entity, enemy->wander_angle, 1.5f);
        } else {
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.5f);
        }
    } else if (ai_is_rat(name)) {
        enemy->alarm_ticks = strcmp(name, "BoneFish") == 0 ? 5u : ai_ticks(game, 10.0f, 30.0f);
        if (visible) {
            enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
            ai_set_motion(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 40.0f, 10.0f);
            enemy->alarm_ticks = enemy->walk_ticks;
        } else if (ai_chance(game, 1u, 5u)) {
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 10.0f, 15.0f);
            enemy->alarm_ticks = (uint16_t)(enemy->walk_ticks + ai_ticks(game, 10.0f, 30.0f));
        }
    } else if (ai_is_spider(name)) {
        enemy->alarm_ticks = ai_ticks(game, 20.0f, 10.0f);
        enemy->rage = 0u; /* maxspeed 3 */
        if (visible && distance < 96.0f) {
            enemy->rage = 1u; /* maxspeed 5 */
            enemy->wander_angle = target_angle + rng_range(&game->rng, -40.0f, 40.0f);
            ai_set_motion(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 15.0f, 5.0f);
            enemy->alarm_ticks = (uint16_t)(enemy->walk_ticks + 5u);
        } else if (ai_chance(game, 1u, 2u)) {
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 10.0f, 10.0f);
            enemy->alarm_ticks = (uint16_t)(enemy->walk_ticks + ai_ticks(game, 10.0f, 10.0f));
        }
    } else if (strcmp(name, "Exploder") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 30.0f, 20.0f);
        if (visible) {
            const float speed = hypotf(entity->vx, entity->vy);
            enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
            ai_set_motion(entity, enemy->wander_angle, speed);
        } else {
            ai_motion_add(entity, rng_range(&game->rng, 0.0f, 360.0f), 0.5f);
        }
    } else if (ai_is_crystal(name)) {
        const bool lightning = strcmp(name, "LightningCrystal") == 0;
        const bool inverted = strcmp(name, "InvLaserCrystal") == 0;
        enemy->alarm_ticks = ai_ticks(game, lightning ? 20.0f : 30.0f, 10.0f);
        if (!inverted) enemy->walk_ticks = 0u;
        else if (!enemy->walk_ticks && ai_chance(game, 1u, 5u))
            enemy->walk_ticks = 45u; /* alarm[3] teleport countdown */
        if (visible && distance < 160.0f) {
            if (lightning ? distance < 96.0f : distance > 64.0f) {
                enemy->ammo = 4u;
                enemy->fire_ticks = 1u;
                enemy->aiming = 1u;
                enemy->alarm2_ticks = lightning ? 20u : 30u;
                enemy->gun_angle = target_angle;
                enemy->alarm_ticks = ai_ticks(game, 90.0f, 10.0f);
            } else if (lightning ? ai_chance(game, 1u, 2u) : ai_chance(game, 1u, 3u)) {
                enemy->wander_angle = lightning ?
                    target_angle + rng_range(&game->rng, -20.0f, 20.0f) : target_angle;
            } else if (ai_chance(game, 1u, 2u)) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, 90.0f, 270.0f);
            }
        } else if (ai_chance(game, 1u, 3u)) {
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
        }
    } else if (strcmp(name, "SnowTank") == 0 || strcmp(name, "GoldSnowTank") == 0) {
        const bool gold = strcmp(name, "GoldSnowTank") == 0;
        const float side = ai_chance(game, 1u, 2u) ? 1.0f : -1.0f;
        enemy->alarm_ticks = ai_ticks(game, gold ? 15.0f : 40.0f, gold ? 5.0f : 30.0f);
        enemy->variant = 0u; /* rest = 0 */
        if (visible && (gold || distance < 240.0f)) {
            const bool in_range = distance > 64.0f && (!gold || distance < 160.0f);
            const bool attack = !enemy->ammo && ai_chance(game, 1u, gold ? 2u : 6u) && in_range;
            if (attack) {
                enemy->gun_angle = target_angle;
                enemy->aiming = 1u;
                enemy->fire_ticks = 1u;
                enemy->ammo = 16u;
                enemy->alarm2_ticks = gold ? 10u : 40u;
            }
            if (!gold)
                enemy->wander_angle = target_angle +
                    side * rng_range(&game->rng, 70.0f, 110.0f);
            else if (attack)
                enemy->wander_angle = target_angle + 70.0f +
                    side * rng_range(&game->rng, 0.0f, 40.0f);
            else
                ai_motion_add(entity, rng_range(&game->rng, 0.0f, 360.0f), 0.5f);
        } else {
            ai_motion_add(entity, rng_range(&game->rng, 0.0f, 360.0f), 0.5f);
        }
    } else if (ai_is_guardian(name)) {
        const bool just_fired = enemy->aiming != 0u;
        enemy->aiming = 0u;
        enemy->alarm_ticks = (uint16_t)(ai_ticks(game, 10.0f, 40.0f) + (just_fired ? 10u : 0u));
        if (enemy->rage) {
            ai_motion_add(entity, rng_range(&game->rng, 0.0f, 360.0f), 0.5f);
        } else if (visible) {
            const bool fire = ((distance > 96.0f && ai_chance(game, 2u, 3u)) ||
                ai_chance(game, 1u, 3u)) && !just_fired;
            enemy->wander_angle = target_angle + rng_range(&game->rng, -90.0f, 90.0f);
            if (fire) {
                const float gx = entity->x + (float)enemy->facing * 16.0f;
                if (strcmp(name, "Guardian") == 0) {
                    (void)spawn_enemy_projectile(game, gx, entity->y, target_angle,
                        1.0f, 5.0f, 3.0f, 14u);
                    (void)spawn_enemy_projectile(game, gx, entity->y, target_angle - 40.0f,
                        2.0f, 5.0f, 3.0f, 14u);
                    (void)spawn_enemy_projectile(game, gx, entity->y, target_angle + 40.0f,
                        2.0f, 5.0f, 3.0f, 14u);
                } else {
                    (void)spawn_enemy_projectile(game, entity->x, entity->y,
                        target_angle + rng_range(&game->rng, -4.0f, 4.0f),
                        8.0f, 12.0f, 4.0f, 21u);
                }
                enemy->aiming = 1u;
                enemy->fire_ticks = 12u;
                enemy->alarm2_ticks = 12u;
                enemy->alarm_ticks = 12u;
            } else if (ai_chance(game, 1u, 2u)) {
                enemy->rage = 1u; /* sprGuardianDisappear, 12 frames at 0.4 */
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 30u;
                enemy->image_index = 0.0f;
                enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + 60u);
            }
        }
    } else if (strcmp(name, "ExploGuardian") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 6.0f, 5.0f);
        if (!enemy->rage) {
            enemy->walk_ticks = (uint16_t)(enemy->alarm_ticks - 1u);
            if (visible) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -20.0f, 20.0f);
                ai_motion_add(entity, enemy->wander_angle, 1.5f);
            } else {
                ai_motion_add(entity, rng_range(&game->rng, 0.0f, 360.0f), 0.5f);
            }
            if (distance <= 90.0f) {
                enemy->rage = 1u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 60u;
                enemy->walk_ticks = 0u;
            }
        }
    } else if (strcmp(name, "Raven") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 20.0f, 10.0f);
        if (visible && distance > 64.0f) {
            if (ai_chance(game, 1u, 6u)) {
                enemy->ammo = 3u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 1u;
                enemy->gun_angle = target_angle;
                enemy->alarm_ticks = ai_ticks(game, 20.0f, 5.0f);
            } else {
                enemy->walk_ticks = ai_ticks(game, 20.0f, 10.0f);
                enemy->gun_angle = target_angle;
                if (ai_chance(game, 1u, 5u))
                    ai_raven_flock(game, entity, enemy, player, true);
            }
        } else if (visible) {
            enemy->wander_angle = target_angle + 180.0f + rng_range(&game->rng, -10.0f, 10.0f);
            ai_set_motion(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = ai_ticks(game, 40.0f, 10.0f);
            enemy->gun_angle = target_angle;
        } else if (ai_chance(game, 1u, 3u)) {
            ai_wander(game, entity, enemy);
        } else if ((entity->hp < (int16_t)enemy->max_hp || ai_chance(game, 1u, 50u)) &&
            ai_chance(game, 1u, 2u)) {
            ai_raven_lift(game, entity, enemy, player);
            ai_raven_flock(game, entity, enemy, player, false);
        }
    } else if (strcmp(name, "SnowBot") == 0) {
        enemy->alarm_ticks = 40u;
        enemy->melee_damage = 0.0f;
        enemy->fire_ticks = 0u;
        if (player && distance < 120.0f && ai_chance(game, 1u, 4u)) {
            enemy->walk_ticks = 40u;
            enemy->gun_angle = target_angle + rng_range(&game->rng, -15.0f, 15.0f);
            enemy->melee_damage = 4.0f;
            enemy->fire_ticks = 40u;
        } else if (ai_chance(game, 1u, 5u)) {
            enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
            enemy->walk_ticks = 30u;
        }
    } else if (strcmp(name, "SnowBotCar") == 0) {
        /* A successful throw is left to the existing CarThrow branch. */
        if (visible && enemy->ammo && distance < 160.0f && ai_chance(game, 1u, 3u))
            return false;
        enemy->alarm_ticks = 40u;
        if (ai_chance(game, 1u, 5u)) {
            enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
            enemy->walk_ticks = 30u;
        }
    } else if (strcmp(name, "PopoFreak") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 15.0f, 5.0f);
        if (visible) {
            enemy->walk_ticks = 20u;
            enemy->wander_angle = target_angle + rng_range(&game->rng, -45.0f, 45.0f);
            ai_motion_add(entity, enemy->wander_angle, 5.0f);
            if (distance < 160.0f && distance > 64.0f && ai_chance(game, 2u, 3u)) {
                enemy->gun_angle = target_angle + rng_range(&game->rng, -45.0f, 45.0f);
                enemy->alarm_ticks = (uint16_t)(enemy->alarm_ticks + 30u);
                enemy->alarm2_ticks = 15u;
                enemy->walk_ticks = 6u;
                enemy->ammo = 8u;
                enemy->fire_ticks = 1u;
            }
        } else {
            if (ai_chance(game, 1u, 4u)) enemy->walk_ticks = 20u;
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 3.0f);
        }
        enemy->body_angle = enemy->wander_angle; /* walkdir */
    } else if (strcmp(name, "Necromancer") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 20.0f, 5.0f);
        if (visible && ai_chance(game, 3u, 5u)) {
            if (ai_chance(game, 2u, 3u)) {
                enemy->wander_angle = target_angle + 180.0f +
                    rng_range(&game->rng, -40.0f, 40.0f);
                ai_motion_add(entity, enemy->wander_angle, 0.4f);
                enemy->walk_ticks = ai_ticks(game, 40.0f, 10.0f);
                enemy->alarm_ticks = enemy->walk_ticks;
                enemy->gun_angle = enemy->wander_angle;
            } else if (ai_revive_nearest(game, entity, enemy)) {
                enemy->alarm_ticks = ai_ticks(game, 40.0f, 5.0f);
            }
        } else if (ai_chance(game, 3u, 4u)) {
            if (ai_revive_nearest(game, entity, enemy))
                enemy->alarm_ticks = ai_ticks(game, 15.0f, 5.0f);
        } else if (ai_chance(game, 1u, 2u)) {
            ai_wander(game, entity, enemy);
        }
    } else if (strcmp(name, "RatkingRage") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 30.0f, 10.0f);
        if (player && distance < 100.0f) {
            enemy->walk_ticks = ai_ticks(game, 40.0f, 10.0f);
            enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
            enemy->melee_damage = 4.0f;
            ai_set_motion(entity, enemy->wander_angle, 0.4f);
        }
    } else if (strcmp(name, "SuperFireBaller") == 0) {
        enemy->alarm_ticks = ai_ticks(game, 20.0f, 10.0f);
        enemy->fire_ticks = 0u;
        if (!visible) {
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 1.0f);
        } else if (ai_chance(game, 1u, 5u)) {
            /* random(5) >= 4: approach */
            enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
        } else {
            unsigned speed;
            enemy->wander_angle = target_angle + 180.0f;
            for (speed = 3u; speed <= 5u; ++speed)
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    target_angle + rng_range(&game->rng, -6.0f, 6.0f),
                    (float)speed, 3.0f, 3.0f, 13u);
            enemy->gun_angle = target_angle;
            enemy->fire_ticks = 8u;
            enemy->alarm2_ticks = 8u;
            enemy->alarm_ticks = 8u;
        }
    } else {
        return false;
    }
    return true;
}

/* Returns true when the object's Alarm_1.gml was run here. */
static bool strict_ai_alarm(NtGame *game, NtEntity *entity, NtGameEnemy *enemy,
    const NtEntity *player, bool visible, float distance, float target_angle)
{
    const float before = enemy->wander_angle;
    float speed;
    if (!strict_ai_alarm_run(game, entity, enemy, player, visible, distance,
        target_angle)) return false;
    /* GML "direction = x" turns the current velocity. */
    speed = hypotf(entity->vx, entity->vy);
    if (enemy->wander_angle != before && speed > 0.05f)
        ai_set_motion(entity, enemy->wander_angle, speed);
    return true;
}

static float ai_stage_d_accel(const char *name)
{
    static const char *const walkers[] = { "Gator", "BuffGator", "Molefish", "Molesarge",
        "JungleBandit", "Jock", "Grunt", "Inspector", "Shielder", "EliteGrunt",
        "EliteInspector", "EliteShielder" };
    size_t i;
    if (strcmp(name, "Salamander") == 0) return 2.0f;
    if (strcmp(name, "Wolf") == 0) return 1.0f;
    for (i = 0; i < sizeof(walkers) / sizeof(walkers[0]); ++i)
        if (strcmp(name, walkers[i]) == 0) return 0.8f;
    return 0.0f;
}

/* Other_10.gml / Step_0.gml movement. Returns true when the generic walk
   block must be skipped. */
static bool strict_ai_move(NtGame *game, NtEntity *entity, NtGameEnemy *enemy,
    const NtEntity *player)
{
    const char *name = enemy->source->name;
    const float speed = hypotf(entity->vx, entity->vy);
    const bool hurt = enemy->hurt_ticks != 0u;
    const bool freak = ai_is_freak(name), rat = ai_is_rat(name), spider = ai_is_spider(name);
    const bool tank = strcmp(name, "SnowTank") == 0 || strcmp(name, "GoldSnowTank") == 0;
    const bool follows_velocity = freak || rat || spider || tank || ai_is_crystal(name) ||
        ai_is_guardian(name) || strcmp(name, "Exploder") == 0 ||
        strcmp(name, "Raven") == 0 || strcmp(name, "Necromancer") == 0 ||
        strcmp(name, "ExploGuardian") == 0 || strcmp(name, "PopoFreak") == 0 ||
        strcmp(name, "SuperFireBaller") == 0 || ai_stage_d_accel(name) > 0.0f;
    if (player && (strcmp(name, "Grunt") == 0 || strcmp(name, "Inspector") == 0 ||
        strcmp(name, "Shielder") == 0 || strcmp(name, "EliteGrunt") == 0 ||
        strcmp(name, "EliteInspector") == 0 || strcmp(name, "EliteShielder") == 0) &&
        !enemy->roll_ticks && enemy->freeze < 1000u) {
        /* Other_10.gml / Step_0.gml "freeze" wake-up counter. */
        const bool can_shoot = game->reload_frames == 0u;
        if (hypotf(player->vx, player->vy) > 0.05f ||
            hypotf(game->input.move_x, game->input.move_y) > 0.1f ||
            entity->hp < (int16_t)enemy->max_hp) ++enemy->freeze;
        if (strcmp(name, "EliteInspector") == 0 ? can_shoot : !can_shoot)
            enemy->freeze = (uint16_t)(enemy->freeze + 3u);
    }
    /* GML "direction" follows the velocity, including wall bounces. */
    if (follows_velocity && !enemy->roll_ticks && speed > 0.05f)
        enemy->wander_angle = atan2f(-entity->vy, entity->vx) * 180.0f / NT_PI;

    if (freak || rat || spider) {
        float accel = 0.8f;
        if (strcmp(name, "Freak") == 0) accel = 0.55f;
        else if (strcmp(name, "ExploFreak") == 0) accel = 0.6f;
        else if (spider) accel = 2.0f;
        if (enemy->walk_ticks) {
            --enemy->walk_ticks;
            if (!freak || !hurt) ai_motion_add(entity, enemy->wander_angle, accel);
        }
        if (player && (strcmp(name, "RhinoFreak") == 0 || strcmp(name, "ExploFreak") == 0)) {
            /* mp_potential_step(target, 1): one pixel, sliding round obstacles. */
            static const float turn[5] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f };
            const float base = angle_to_player(entity, player);
            unsigned i;
            for (i = 0; i < 5u; ++i) {
                const float a = (base + turn[i]) * NT_PI / 180.0f;
                const float nx = entity->x + cosf(a), ny = entity->y - sinf(a);
                if (enemy_blocked(game, enemy, nx, ny)) continue;
                entity->x = nx; entity->y = ny;
                break;
            }
        }
        return true;
    }
    if (strcmp(name, "Exploder") == 0) {
        if (!hurt) ai_motion_add(entity, enemy->wander_angle, 0.6f);
        if (hypotf(entity->vx, entity->vy) > 0.05f)
            enemy->wander_angle = atan2f(-entity->vy, entity->vx) * 180.0f / NT_PI;
        ai_set_motion(entity, enemy->wander_angle, 3.0f);
        return true;
    }
    if (ai_is_crystal(name)) {
        if (!enemy->ammo && !hurt) ai_motion_add(entity, enemy->wander_angle, 0.5f);
        return false; /* InvLaserCrystal keeps its teleport countdown in walk_ticks. */
    }
    if (tank) {
        if (!hurt && !enemy->variant) ai_motion_add(entity, enemy->wander_angle, 0.6f);
        return true;
    }
    if (ai_is_guardian(name)) {
        if (enemy->rage) entity->vx = entity->vy = 0.0f;
        else if (!hurt) ai_motion_add(entity, enemy->wander_angle, 0.6f);
        return true;
    }
    if (strcmp(name, "SuperFireBaller") == 0) {
        if (!hurt) ai_motion_add(entity, enemy->wander_angle, 0.6f);
        return true;
    }
    if (strcmp(name, "SuperFrog") == 0) {
        if (!hurt) ai_motion_add(entity, enemy->wander_angle, 0.6f);
        if (hypotf(entity->vx, entity->vy) > 0.05f)
            enemy->wander_angle = atan2f(-entity->vy, entity->vx) * 180.0f / NT_PI;
        ai_set_motion(entity, enemy->wander_angle, 2.5f);
        return true;
    }
    if (ai_stage_d_accel(name) > 0.0f) {
        if (enemy->walk_ticks && !enemy->roll_ticks) {
            --enemy->walk_ticks;
            ai_motion_add(entity, enemy->wander_angle, ai_stage_d_accel(name));
        }
        return true;
    }
    if (strcmp(name, "Raven") == 0 || strcmp(name, "Necromancer") == 0) {
        if (enemy->walk_ticks) {
            --enemy->walk_ticks;
            ai_motion_add(entity, enemy->wander_angle, 0.8f);
            if (name[0] == 'R' && enemy->variant) --enemy->variant; /* nofly */
        }
    } else if (strcmp(name, "ExploGuardian") == 0) {
        if (enemy->walk_ticks) {
            --enemy->walk_ticks;
            if (!enemy->rage && !hurt) ai_motion_add(entity, enemy->wander_angle, 0.5f);
        }
    } else if (strcmp(name, "PopoFreak") == 0) {
        if (enemy->walk_ticks) {
            --enemy->walk_ticks;
            if (!hurt) ai_motion_add(entity, enemy->wander_angle, 0.55f);
            else ai_motion_add(entity, enemy->body_angle, 1.0f);
        }
    } else if (strcmp(name, "SnowBot") == 0 || strcmp(name, "SnowBotCar") == 0) {
        if (enemy->walk_ticks) {
            --enemy->walk_ticks;
            ai_motion_add(entity, enemy->gun_angle, 1.0f);
        }
    } else if (strcmp(name, "RatkingRage") == 0) {
        if (enemy->walk_ticks) {
            --enemy->walk_ticks;
            ai_motion_add(entity, enemy->wander_angle, 1.5f);
        }
    } else {
        return false;
    }
    return true;
}
