/* Enemy update and animation.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* Returns a negative value when the generic max speed table applies. */
static float strict_ai_max_speed(const NtGameEnemy *enemy)
{
    const char *name = enemy->source->name;
    if (strcmp(name, "FastRat") == 0) return 4.5f;
    if (strcmp(name, "Rat") == 0 || strcmp(name, "BoneFish") == 0 ||
        strcmp(name, "Freak") == 0) return 4.0f;
    if (strcmp(name, "RhinoFreak") == 0) return 1.0f;
    if (strcmp(name, "ExploFreak") == 0 || strcmp(name, "Exploder") == 0) return 3.0f;
    if (ai_is_spider(name)) return enemy->rage ? 5.0f : 3.0f;
    if (strcmp(name, "Raven") == 0) return 3.5f;
    if (strcmp(name, "Necromancer") == 0) return 3.0f;
    if (strcmp(name, "PopoFreak") == 0) return 4.5f;
    if (strcmp(name, "SnowBot") == 0) return enemy->fire_ticks ? 8.0f : 3.0f;
    if (strcmp(name, "SnowBotCar") == 0) return 1.0f;
    if (strcmp(name, "RatkingRage") == 0) return 6.0f;
    if (strcmp(name, "SuperFireBaller") == 0) return 1.5f;
    if (strcmp(name, "Wolf") == 0) return enemy->fire_ticks ? 5.0f : 3.5f;
    if (strcmp(name, "Salamander") == 0 || strcmp(name, "SuperFrog") == 0) return 2.5f;
    if (strcmp(name, "Molefish") == 0 || strcmp(name, "Molesarge") == 0 ||
        strcmp(name, "JungleBandit") == 0 || strcmp(name, "Shielder") == 0 ||
        strcmp(name, "EliteShielder") == 0 || strcmp(name, "EliteInspector") == 0) return 3.5f;
    if (strcmp(name, "Gator") == 0 || strcmp(name, "BuffGator") == 0 ||
        strcmp(name, "Jock") == 0 || strcmp(name, "Inspector") == 0) return 3.0f;
    return -1.0f;
}

/* HostileHorror/Alarm_1 + Other_10. charge = target_x, gunoffset = weapon_angle_offset,
   raddrop = extra_raddrop (fed by nearby Rads, spent by the beam). */
static void update_horror(NtGame *game, NtEntity *entity, NtGameEnemy *enemy, const NtEntity *player,
    float target_angle, float distance, bool visible)
{
    float speed, nx, ny;
    if (enemy->alarm_ticks) --enemy->alarm_ticks;
    if (!enemy->alarm_ticks) {
        bool moved = false;
        enemy->alarm_ticks = (uint16_t)(10u + nt_rng_bounded(&game->rng, 10u));
        if (player && (visible || nt_rng_bounded(&game->rng, 6u) == 0u)) {
            if (distance > 48.0f || (nt_rng_bounded(&game->rng, 8u) == 0u && enemy->extra_raddrop > 0u)) {
                if (rng_range(&game->rng, 0.0f, 2.0f + distance / 100.0f) < 1.0f) {
                    if (enemy->ammo)
                        clear_walls_box(game, entity->x, entity->y, 32.0f);
                    enemy->ammo = 30u;
                    enemy->gun_angle = target_angle;
                    enemy->weapon_angle_offset = rng_range(&game->rng, -10.0f, 10.0f);
                } else if (nt_rng_bounded(&game->rng, 4u) < 3u) {
                    enemy->wander_angle = target_angle + (nt_rng_bounded(&game->rng, 2u) ? 1.0f : -1.0f) *
                        rng_range(&game->rng, 40.0f, 100.0f);
                    moved = true;
                }
            } else {
                enemy->wander_angle = target_angle;
                moved = true;
            }
            if (moved) enemy->gun_angle = target_angle;
            enemy->facing = player->x < entity->x ? -1 : 1;
        } else if (nt_rng_bounded(&game->rng, player ? 4u : 10u) == 0u) {
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            ai_motion_add(entity, enemy->wander_angle, 0.4f);
            moved = true;
            if (!player) enemy->gun_angle = enemy->wander_angle;
        }
        if (moved) {
            if (player && (visible || distance <= 48.0f))
                ai_set_motion(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = (uint16_t)(20u + nt_rng_bounded(&game->rng, 10u));
        }
    }
    if (enemy->walk_ticks) {
        ai_motion_add(entity, enemy->wander_angle, 0.8f);
        --enemy->walk_ticks;
    }
    if (enemy->ammo) {
        const unsigned n = (unsigned)floorf(enemy->target_x + 1.0f + 0.5f);
        if (player) enemy->gun_angle = target_angle + enemy->weapon_angle_offset;
        if (enemy->extra_raddrop >= n) {
            unsigned k;
            enemy->extra_raddrop = (uint16_t)(enemy->extra_raddrop - n);
            for (k = 0u; k < n; ++k)
                (void)spawn_enemy_projectile(game,
                    entity->x + rng_range(&game->rng, -2.0f - enemy->target_x, 2.0f + enemy->target_x),
                    entity->y + rng_range(&game->rng, -2.0f - enemy->target_x, 2.0f + enemy->target_x),
                    enemy->gun_angle, 12.0f, 3.0f, 2.0f, 29u);
            enemy->target_x += 0.1f;
        }
        --enemy->ammo;
    } else {
        enemy->target_x = 0.0f;
    }
    speed = hypotf(entity->vx, entity->vy);
    if (speed > 4.5f) { entity->vx *= 4.5f / speed; entity->vy *= 4.5f / speed; }
    enemy_unstick(game, entity, enemy);
    nx = entity->x + entity->vx;
    if (enemy_blocked(game, enemy, nx, entity->y)) entity->vx = -entity->vx; else entity->x = nx;
    ny = entity->y + entity->vy;
    if (enemy_blocked(game, enemy, entity->x, ny)) entity->vy = -entity->vy; else entity->y = ny;
    speed = hypotf(entity->vx, entity->vy);
    enemy->moving = speed > 0.05f;
    if (speed > 0.0f) {
        const float reduced = speed > 0.4f ? speed - 0.4f : 0.0f;
        entity->vx *= reduced / speed; entity->vy *= reduced / speed;
    }
    update_enemy_animation(enemy, entity);
}

/* A resting Rad within 170 px of an idle HostileHorror flies to it (Rad/Step_0). */
static NtGameEnemy *rad_horror_target(NtGame *game, float x, float y, float *hx, float *hy)
{
    size_t i;
    if (!game->horror_spawned) return NULL;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *e = &game->enemy_storage[i];
        const NtEntity *body;
        if (!game->enemy_used[i] || !e->active || e->dead || !e->source || e->target_x > 0.0f ||
            strcmp(e->source->name, "HostileHorror") != 0) continue;
        body = nt_entity_get(&game->entities, e->entity);
        if (!body || hypotf(body->x - x, body->y - y) >= 170.0f ||
            enemy_line_blocked(game, x, y, body->x, body->y)) continue;
        *hx = body->x; *hy = body->y;
        return e;
    }
    return NULL;
}

/* Top and bottom walking speed of an enemy, from its Other_10 event. Writes only what that enemy sets. */
static void enemy_speed_limits(const NtGameEnemy *enemy, const char *name, float *maximum_speed,
    float *minimum_speed)
{
    if (strcmp(name, "Bandit") == 0) *maximum_speed = 3.0f; /* Bandit/Other_10.gml:3-7 */
    else if (strcmp(name, "Scorpion") == 0) *maximum_speed = 4.0f; /* Scorpion/Other_10.gml */
    else if (strcmp(name, "Sniper") == 0) *maximum_speed = 1.5f; /* Sniper/Other_10.gml:12 */
    else if (strcmp(name, "JungleFly") == 0) { *maximum_speed = 2.0f + enemy->rage * 2.0f; *minimum_speed = 1.0f; }
    else if (strcmp(name, "MeleeBandit") == 0) *maximum_speed = 3.0f;
    else if (strcmp(name, "BigMaggot") == 0) { *maximum_speed = 1.0f + enemy->rage * 2.0f; *minimum_speed = 0.5f; }
    else if (strcmp(name, "GoldScorpion") == 0) { *maximum_speed = 3.0f; *minimum_speed = enemy->ammo ? 0.0f : 1.0f; }
    else if (strcmp(name, "MaggotSpawn") == 0 || strcmp(name, "FrogEgg") == 0 ||
        enemy->source->behavior_family == NT_ENEMY_FAMILY_TURRET ||
        enemy->source->behavior_family == NT_ENEMY_FAMILY_PROP) *maximum_speed = 0.0f;
    else if (strcmp(name, "SnowBot") == 0) *maximum_speed = enemy->fire_ticks ? 8.0f : 3.0f; /* SnowBot/Other_10.gml:11-12 */
    else if (strcmp(name, "DogGuardian") == 0) *maximum_speed = (enemy->rage == 2u) ? 8.0f : 2.0f; /* DogGuardian/Other_10.gml:15,24 */
    else if (strcmp(name, "Grunt") == 0) *maximum_speed = enemy->roll_ticks ? 5.0f : 3.0f;
    else if (strcmp(name, "Turtle") == 0) *maximum_speed = 5.0f; /* Turtle/Other_10.gml */
    else if (strcmp(name, "Crab") == 0) *maximum_speed = 4.5f; /* Crab/Other_10.gml */
    else if (strcmp(name, "Ratking") == 0) *maximum_speed = 2.0f;
    else if (strcmp(name, "EliteGrunt") == 0) *maximum_speed = enemy->roll_ticks ? 7.0f : 3.0f;
    else if (strcmp(name, "SuperFrog") == 0) *maximum_speed = 2.5f; /* SuperFrog/Other_10.gml:12 */
    else if (strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0)
        *maximum_speed = enemy->rage == 1u ? 0.0f : 0.6f; /* Guardian/Step_0.gml:4,10 */
    else if (strcmp(name, "ExploGuardian") == 0)
        *maximum_speed = enemy->rage == 1u ? 0.0f : 2.5f; /* ExploGuardian/Other_10.gml:24,27 */
    else if (is_mimic_name(name)) *maximum_speed = enemy->rage ? 2.0f : 0.0f; /* Mimic/Other_10.gml:10 */
    else *maximum_speed = enemy->source->max_speed > 0.0f ? enemy->source->max_speed : 3.0f;
    if (strict_ai_max_speed(enemy) >= 0.0f) *maximum_speed = strict_ai_max_speed(enemy);
}

/* Prop-like enemies (chests, statues...): no AI, only their idle and hurt frames. */
static void update_prop_enemy(NtGame *game, NtEntity *entity, NtGameEnemy *enemy, const char *name,
    const NtEntity *player, float distance)
{
    if ((strcmp(name, "RadChest") == 0 || strcmp(name, "RadChestBig") == 0 ||
        strcmp(name, "RadMaggotChest") == 0)) {
        if (!game->debug_map_active && player && distance < 18.0f) {
            /* RadChest/Collision_Player.gml:1-4: breaks when player walks over it! */
            (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f);
            return;
        }
        /* RadChest/Create_0.gml:15 + chestprop/Step_0.gml:4-7: slow idle glint. */
        if (enemy->animation_state == NT_GAME_STATE_HURT) {
            enemy->image_index += 0.4f;
            if (enemy->image_index > 2.0f) {
                enemy->animation_state = NT_GAME_STATE_IDLE;
                enemy->image_index = 0.0f;
            }
        } else if (strcmp(name, "RadMaggotChest") == 0) {
            /* RadMaggotChest: steady maggot wriggle across all 4 frames (never freezes!). */
            enemy->animation_state = NT_GAME_STATE_IDLE;
            enemy->image_index += 0.2f;
            if (enemy->image_index >= 4.0f) enemy->image_index -= 4.0f;
        } else {
            enemy->animation_state = NT_GAME_STATE_IDLE;
            if (enemy->image_index < 1.0f)
                enemy->image_index += rng_range(&game->rng, 0.0f, 0.04f);
            else enemy->image_index += 0.4f;
            if (enemy->image_index >= 7.0f) enemy->image_index = 0.0f;
        }
        return;
    }
    update_enemy_animation(enemy, entity);
    return;
}

static void update_other_enemy(NtGame *game, NtEntity *entity, NtGameEnemy *enemy)
{
    game->acting_source = enemy->source ? enemy->source->name : NULL;
    const char *name = enemy->source->name;
    const NtEntity *player = nt_game_player(game);
    NtEntity debug_target;
    if (game->debug_map_active) {
        memset(&debug_target, 0, sizeof(debug_target));
        debug_target.x = game->debug_dummy_x;
        debug_target.y = game->debug_dummy_y;
        player = &debug_target;
    }
    float target_angle = player ? angle_to_player(entity, player) : enemy->wander_angle;
    float distance = player ? hypotf(player->x - entity->x, player->y - entity->y) : HUGE_VALF;
    bool visible = player && !enemy_line_blocked(game, entity->x, entity->y,
        player->x, player->y);
    float acceleration = 0.0f, maximum_speed = 3.0f, minimum_speed = 0.0f;
    float speed;

    if (visible && !enemy->is_prop && strcmp(name, "MaggotSpawn") != 0 &&
        strcmp(name, "SnowMan") != 0 && !is_fake_corpse(enemy))
        enemy->facing = player->x < entity->x ? -1 : 1;

    if (strcmp(name, "HostileHorror") == 0) {
        update_horror(game, entity, enemy, player, target_angle, distance, visible);
        return;
    }

    if (enemy->is_prop) {
        update_prop_enemy(game, entity, enemy, name, player, distance);
        return;
    }
    /* MeleeFake (MeleeBandit) / JungleAssassinHide (JungleAssassin) ambush wake-up! */
    if ((strcmp(name, "MeleeBandit") == 0 || strcmp(name, "JungleAssassin") == 0) &&
        enemy->rage == 2u && !enemy->fire_ticks) {
        const bool wake = (entity->hp < enemy->max_hp) ||
            (!game->debug_map_active && visible && distance < 64.0f) || /* MeleeFake: 64 px */
            (!game->debug_map_active && nt_game_live_enemies(game) <= 1u) ||
            (game->debug_map_active && enemy->alarm_ticks <= 1u);
        if (enemy->alarm_ticks) --enemy->alarm_ticks;
        if (wake) {
            enemy->rage = 0u;
            enemy->alarm_ticks = 8u;
            enemy->animation_state = NT_GAME_STATE_IDLE;
        } else {
            /* MeleeFake/Step_0.gml: scrFirstFrameAnim(0.4) lies still on frame 0 for about a
               hundred ticks, then twitches through the whole strip. */
            entity->vx = entity->vy = 0.0f;
            enemy->image_index += enemy->image_index < 1.0f ? 0.01f : 0.4f;
            if (enemy->image_index >= (strcmp(name, "JungleAssassin") == 0 ? 41.0f : 14.0f))
                enemy->image_index = 0.0f;
            return;
        }
    }
    /* BecomeTurret (Turret) underground ambush & pop-up (objects/BecomeTurret/Step_0.gml:4-17). */
    if (strcmp(name, "Turret") == 0) {
        if (enemy->rage == 2u) {
            if (!game->debug_map_active && nt_game_logical_enemies(game) < 10u) {
                /* BecomeTurret/Step_0.gml:4-7: destroy silently if < 10 active enemies remain. */
                enemy->active = 0u;
                enemy->dead = 0u;
                (void)nt_entity_destroy(&game->entities, enemy->entity, game);
                return;
            }
            if (enemy->alarm_ticks) --enemy->alarm_ticks;
            if ((game->debug_map_active && enemy->alarm_ticks == 0u) ||
                (!game->debug_map_active && player && distance < 120.0f &&
                 nt_rng_bounded(&game->rng, 90u) == 0u && visible)) {
                /* Wake self and all other BecomeTurrets with LOS (BecomeTurret/Step_0.gml:12-17). */
                size_t ti;
                for (ti = 0; ti < NT_GAME_ENEMY_CAPACITY; ++ti) {
                    NtGameEnemy *te = &game->enemy_storage[ti];
                    NtEntity *tent;
                    if (!game->enemy_used[ti] || !te->active || te->dead || !te->source) continue;
                    if (strcmp(te->source->name, "Turret") != 0 || te->rage != 2u) continue;
                    tent = nt_entity_get(&game->entities, te->entity);
                    if (!tent || tent->state != NT_ENTITY_ALIVE) continue;
                    if (te != enemy && player &&
                        enemy_line_blocked(game, tent->x, tent->y, player->x, player->y)) continue;
                    te->rage = 1u;
                    te->animation_state = NT_GAME_STATE_TELL;
                    te->image_index = 0.0f;
                    te->alarm_ticks = (uint16_t)rng_range(&game->rng, 60.0f, 120.0f); /* Turret/Create_0.gml:15 */
                    clear_walls_radius(game, tent->x, tent->y, 16.0f, false); /* Turret/Alarm_3.gml */
                    if (!game->debug_map_active)
                        nt_spawn_queue_enemy_added(&game->enemy_spawn_queue);
                }
            }
            entity->vx = entity->vy = 0.0f;
            return;
        }
        if (enemy->rage == 1u) {
            /* Playing 11-frame sprTurretAppear animation before activating. */
            entity->vx = entity->vy = 0.0f;
            update_enemy_animation(enemy, entity);
            return;
        }
    }
    /* Grunt / EliteGrunt active combat roll (Grunt/Other_10.gml:21-30, EliteGrunt/Step_0.gml:31-42). */
    if (enemy->roll_ticks > 0u) {
        --enemy->roll_ticks;
        if (strcmp(name, "Grunt") == 0) {
            enemy->body_angle += 40.0f * (float)(enemy->facing ? enemy->facing : 1);
            entity->vx = cosf(enemy->wander_angle * NT_PI / 180.0f) * 5.0f;
            entity->vy = -sinf(enemy->wander_angle * NT_PI / 180.0f) * 5.0f;
        } else {
            enemy->body_angle = enemy->wander_angle - 90.0f;
            entity->vx = cosf(enemy->wander_angle * NT_PI / 180.0f) * 7.0f;
            entity->vy = -sinf(enemy->wander_angle * NT_PI / 180.0f) * 7.0f;
        }
        if (enemy->roll_ticks == 0u) enemy->body_angle = 0.0f;
    }
    if (enemy->flight_phase > 0u && enemy->source && strcmp(enemy->source->name, "Raven") == 0) {
        /* RavenFly/Step_0.gml:4-26: Lift (z -= 3) -> Fly (6 px/tick) -> Land (z += 3). */
        if (enemy->flight_phase == 1u) {
            enemy->flight_z -= 3.0f;
            if (enemy->flight_z <= -24.0f) {
                enemy->flight_z = -24.0f;
                enemy->flight_phase = 2u;
                enemy->walk_ticks = 45u;
            }
        } else if (enemy->flight_phase == 2u) {
            const float dx = enemy->target_x - entity->x;
            const float dy = enemy->target_y - entity->y;
            const float d = hypotf(dx, dy);
            if (d <= 10.0f || enemy->walk_ticks == 0u) {
                enemy->flight_phase = 3u;
            } else {
                const float nx = entity->x + (dx / d) * 6.0f;
                const float ny = entity->y + (dy / d) * 6.0f;
                if (!game->debug_map_active || !enemy_blocked(game, enemy, nx, ny)) {
                    entity->x = nx; entity->y = ny;
                } else {
                    enemy->flight_phase = 3u;
                }
                if (enemy->walk_ticks) --enemy->walk_ticks;
            }
        } else {
            enemy->flight_z += 3.0f;
            if (enemy->flight_z >= 0.0f) {
                enemy->flight_z = 0.0f;
                enemy->flight_phase = 0u;
                enemy->alarm_ticks = 25u;
            }
        }
        enemy->image_index += 0.4f;
        return;
    }
    if (enemy->hurt_ticks && enemy->rage && ai_is_guardian(name)) {
        /* Guardian/Step_0.gml:7: a hit cancels the disappearance. */
        enemy->rage = 0u;
        enemy->fire_ticks = 0u;
        enemy->alarm2_ticks = 0u;
        enemy->melee_damage = enemy->source->melee_damage;
    }
    if (enemy->life_ticks && !--enemy->life_ticks) {
        (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f); /* FastRat/Alarm_3.gml */
        return;
    }
    /* hurt_ticks (nexthurt) and the melee cooldown count down once per tick, in enemy_update_core. */
    if (enemy->anim_extra_ticks) --enemy->anim_extra_ticks;
    if (enemy->alarm_ticks) --enemy->alarm_ticks;
    if (enemy->alarm2_ticks > 8u && (strcmp(name, "LaserCrystal") == 0 || strcmp(name, "InvLaserCrystal") == 0 ||
        strcmp(name, "LightningCrystal") == 0)) {
        /* LaserCrystal/Other_10.gml:10-21 while alarm[2] > 8: one spark converges from a 96 px box,
           two more sit near the crystal along its aim, up to a wall. */
        const float sx = entity->x + rng_range(&game->rng, -48.0f, 48.0f);
        const float sy = entity->y + rng_range(&game->rng, -48.0f, 48.0f);
        const float dir = atan2f(-(entity->y - sy), entity->x - sx) * 180.0f / NT_PI;
        const float spd = rng_range(&game->rng, 2.0f, 3.0f);
        const float dist = hypotf(entity->x - sx, entity->y - sy);
        unsigned q;
        spawn_laser_charge(game, sx, sy, dir, spd, (uint16_t)(dist / spd + 1.0f));
        for (q = 0u; q < 2u; ++q) {
            const float reach = rng_range(&game->rng, 0.0f, 480.0f);
            const float a = enemy->gun_angle * NT_PI / 180.0f;
            float d = 0.0f, px = entity->x + rng_range(&game->rng, -3.0f, 3.0f),
                py = entity->y + rng_range(&game->rng, -3.0f, 3.0f);
            while (d < reach && !blocked(game, px + cosf(a), py - sinf(a))) { px += cosf(a); py -= sinf(a); d += 1.0f; }
            spawn_laser_charge(game, px, py, rng_range(&game->rng, 0.0f, 360.0f),
                rng_range(&game->rng, 2.0f, 3.0f), (uint16_t)(2u + nt_rng_bounded(&game->rng, 4u)));
        }
    }
    if (enemy->alarm2_ticks) --enemy->alarm2_ticks;
    else if (is_mimic_name(name) && enemy->animation_state == NT_GAME_STATE_TELL) {
        /* Mimic/Alarm_2.gml:1-2: return from spr*MimicTell to spr*MimicIdle (never chases!). */
        enemy->fire_ticks = 0u;
        enemy->animation_state = NT_GAME_STATE_IDLE;
        enemy->image_index = 0.0f;
    }
    /* SuperFrog/Alarm_2.gml:1-2: EnemyBullet2 every 3 ticks while moving (walk_ticks > 0). */
    if (strcmp(name, "SuperFrog") == 0 && !enemy->alarm2_ticks) {
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            rng_range(&game->rng, 0.0f, 360.0f), 2.0f, 2.0f, 2.0f, 4u);
        enemy->alarm2_ticks = 3u;
    }
    if (is_mimic_name(name) && visible && distance < 48.0f &&
        enemy->animation_state == NT_GAME_STATE_HURT) {
        /* Mimic/Other_10.gml:5-7: snap jaws (spr_walk = sprMimicFire) when hurt & target < 48 px. */
        enemy->animation_state = NT_GAME_STATE_WALK;
        enemy->image_index = 0.0f;
    }
    if (enemy->fire_ticks && enemy->alarm2_ticks == 0u) {
        NtEnemyAct act;
        act.game = game;
        act.entity = entity;
        act.enemy = enemy;
        act.name = name;
        act.player = player;
        act.target_angle = target_angle;
        enemy_attack(&act);
    }
    if (enemy->aiming && strcmp(name, "Sniper") == 0) {
        /* Sniper/Other_10.gml:8-10: tracks player while gonnafire==1 && alarm[2] > 5;
           locks aim for final 5 ticks, then fires and clears laser sight immediately. */
        if (enemy->alarm2_ticks > 5u && player)
            enemy->gun_angle = target_angle;
        if (!enemy->alarm2_ticks) {
            unsigned shot;
            for (shot = 0; shot < 3u; ++shot) {
                const float offset = shot == 0u ? 4.0f : (shot == 1u ? -4.0f : 0.0f);
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    enemy->gun_angle + offset, 16.0f, 3.0f, 4.0f, 5u);
            }
            enemy->aiming = 0u;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 45.0f);
        }
    }
    if (!enemy->alarm_ticks && !strict_ai_alarm(game, entity, enemy, player,
        visible, distance, target_angle)) {
        NtEnemyThink mind;
        mind.game = game;
        mind.entity = entity;
        mind.enemy = enemy;
        mind.name = name;
        mind.target_angle = target_angle;
        mind.distance = distance;
        mind.visible = visible;
        enemy_think(&mind);
    }
    if ((strcmp(name, "JungleFly") == 0 || strcmp(name, "BigMaggot") == 0) &&
        !enemy->hurt_ticks) {
        /* These GML Other_10 events add motion every Step. */
        const float acceleration = strcmp(name, "JungleFly") == 0 ? 1.0f : 0.5f;
        entity->vx += cosf(enemy->wander_angle * NT_PI / 180.0f) * acceleration;
        entity->vy -= sinf(enemy->wander_angle * NT_PI / 180.0f) * acceleration;
    }
    /* Inspector & EliteInspector telekinesis pull on player AND player projectiles! */
    if ((strcmp(name, "Inspector") == 0 || strcmp(name, "EliteInspector") == 0) && enemy->aiming) {
        size_t pi;
        if (!game->debug_map_active) {
            NtEntity *pl = nt_entity_get(&game->entities, game->player);
            const bool elite_pull = strcmp(name, "EliteInspector") == 0;
            const float pull = elite_pull ? 2.0f : 1.0f;
            if (pl && hypotf(entity->x - pl->x, entity->y - pl->y) < (elite_pull ? 160.0f : 240.0f)) {
                const float pdir = atan2f(-(entity->y - pl->y), entity->x - pl->x);
                const float px = pl->x + cosf(pdir) * pull, py = pl->y - sinf(pdir) * pull;
                if (!blocked(game, px, pl->y)) pl->x = px;
                if (!blocked(game, pl->x, py)) pl->y = py;
            }
        }
        /* EliteInspector/Other_10.gml: `with projectile` of the other team (typ != 0) is pushed
           2 px away from the Inspector, at any range, when the way is free. */
        for (pi = 0; strcmp(name, "EliteInspector") == 0 && pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
            NtGameProjectile *pr;
            static const float point[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            if (!game->projectile_used[pi]) continue;
            pr = &game->projectile_storage[pi];
            if (pr->hostile || pr->slash || pr->area_effect) continue;
            {
                const float bdir = atan2f(-(pr->y - entity->y), pr->x - entity->x);
                const float nx = pr->x + cosf(bdir) * 2.0f, ny = pr->y - sinf(bdir) * 2.0f;
                if (!projectile_wall_at(game, nx, pr->y, point)) pr->x = nx;
                if (!projectile_wall_at(game, pr->x, ny, point)) pr->y = ny;
            }
        }
    }
    if (is_mimic_name(name) && enemy->rage && visible) {
        enemy->wander_angle = target_angle;
        enemy->walk_ticks = 1u;
    }
    if (strcmp(name, "DogGuardian") == 0 && enemy->rage == 2u) {
        /* DogGuardian/Other_10.gml:24: maintain leap speed=8 while airborne! */
        entity->vx = cosf(enemy->wander_angle * NT_PI / 180.0f) * 8.0f;
        entity->vy = -sinf(enemy->wander_angle * NT_PI / 180.0f) * 8.0f;
    }
    if (!strict_ai_move(game, entity, enemy, player) && enemy->walk_ticks) {
        if (strcmp(name, "Bandit") == 0 || strcmp(name, "Sniper") == 0 ||
            is_mimic_name(name)) acceleration = 0.8f;
        else if (strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0)
            acceleration = 2.0f; /* Scorpion/Other_10.gml */
        else if (strcmp(name, "Turtle") == 0) acceleration = 1.0f;
        else if (strcmp(name, "Crab") == 0) acceleration = 1.5f;
        else if (strcmp(name, "MeleeBandit") == 0 ||
            enemy->source->behavior_family == NT_ENEMY_FAMILY_MELEE)
            acceleration = enemy->speed > 0.0f ? enemy->speed : 2.0f;
        else if (strcmp(name, "JungleFly") == 0) acceleration = 0.0f;
        else if (strcmp(name, "BigMaggot") == 0) acceleration = 0.0f;
        else if (strcmp(name, "InvLaserCrystal") == 0) acceleration = 0.0f;
        else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_TURRET ||
            enemy->source->behavior_family == NT_ENEMY_FAMILY_PROP) acceleration = 0.0f;
        else acceleration = 0.9f;
        if (strcmp(name, "InvLaserCrystal") == 0) {
            /* InvLaserCrystal/Alarm_3.gml:1-18: countdown alarm[3] in walk_ticks, then teleport
               to random(128) on valid Floor; 1/8 chance chains alarm[3]=15, blocked retries in 1 tick. */
            --enemy->walk_ticks;
            if (enemy->walk_ticks == 0u) {
                const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float dis = rng_range(&game->rng, 0.0f, 128.0f);
                const float tx = entity->x + cosf(dir) * dis;
                const float ty = entity->y - sinf(dir) * dis;
                const int col = (int)floorf(tx / NT_GAME_TILE_SIZE);
                const int row = (int)floorf(ty / NT_GAME_TILE_SIZE);
                const bool on_floor = col >= 0 && row >= 0 &&
                    col < (int)game->map_width && row < (int)game->map_height &&
                    game->tiles[(size_t)row * game->map_width + (size_t)col] == NT_TILE_FLOOR;
                if (on_floor && !enemy_blocked(game, enemy, tx, ty)) {
                    entity->x = tx;
                    entity->y = ty;
                    if (nt_rng_bounded(&game->rng, 8u) == 0u)
                        enemy->walk_ticks = 15u; /* Alarm_3.gml:11-12 */
                } else {
                    enemy->walk_ticks = 1u; /* Alarm_3.gml:15 */
                }
            }
        } else if (strcmp(name, "MaggotSpawn") != 0 && acceleration > 0.0f) {
            entity->vx += cosf(enemy->wander_angle * NT_PI / 180.0f) * acceleration;
            entity->vy -= sinf(enemy->wander_angle * NT_PI / 180.0f) * acceleration;
            --enemy->walk_ticks;
        } else if (strcmp(name, "MaggotSpawn") != 0) {
            --enemy->walk_ticks;
        }
    }
    if (strcmp(name, "MaggotSpawn") == 0 && player && distance < 64.0f &&
        !enemy->hurt_ticks && enemy->animation_state != NT_GAME_STATE_TELL) {
        /* MaggotSpawn/Other_10.gml:8-14: hp -= 1, sprite_index = sprMSpawnChrg, image_index = 0. */
        --entity->hp;
        enemy->animation_state = NT_GAME_STATE_TELL;
        enemy->image_index = 0.0f;
        if (entity->hp <= 0) {
            enemy->dead = 1u;
            (void)nt_entity_destroy(&game->entities, enemy->entity, game);
            return;
        }
    }
    enemy_speed_limits(enemy, name, &maximum_speed, &minimum_speed);
    speed = sqrtf(entity->vx * entity->vx + entity->vy * entity->vy);
    if (speed > maximum_speed && speed > 0.0f) {
        entity->vx *= maximum_speed / speed; entity->vy *= maximum_speed / speed;
    } else if (speed > 0.0f && speed < minimum_speed) {
        entity->vx *= minimum_speed / speed; entity->vy *= minimum_speed / speed;
    }
    {
        const float nx = entity->x + entity->vx, ny = entity->y + entity->vy;
        bool hit_wall = false;
        if (!enemy_blocked(game, enemy, nx, entity->y)) entity->x = nx;
        else { entity->vx = -entity->vx; hit_wall = true; }
        if (!enemy_blocked(game, enemy, entity->x, ny)) entity->y = ny;
        else { entity->vy = -entity->vy; hit_wall = true; }
        if (hit_wall && (strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0 ||
            strcmp(name, "Turtle") == 0)) /* Collision_Wall.gml: move_bounce_solid turns direction */
            enemy->wander_angle = atan2f(-entity->vy, entity->vx) * 180.0f / NT_PI;
        if (hit_wall && strcmp(name, "RatkingRage") == 0 && enemy->walk_ticks > 0u)
            clear_walls_radius(game, entity->x, entity->y, 24.0f, false); /* RatkingRage/Collision_Wall.gml:4 */
        if (hit_wall && strcmp(name, "ExploFreak") == 0 && player &&
            hypotf(player->x - entity->x, player->y - entity->y) < 96.0f) {
            (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f); /* Collision_Wall.gml */
            return;
        }
    }
    speed = sqrtf(entity->vx * entity->vx + entity->vy * entity->vy);
    enemy->moving = speed > 0.05f;
    if (speed > 0.0f) {
        const float reduced = speed > 0.4f ? speed - 0.4f : 0.0f; /* enemy/Create_0.gml:4 */
        entity->vx *= reduced / speed; entity->vy *= reduced / speed;
    }
    /* JungleFly Alarm_1 sets fire=6 and Alarm_2 emits one FiredMaggot every
       two ticks. Do not collapse that burst to a single shot here. */
    update_enemy_animation(enemy, entity);
}

static void enemy_update_core(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    NtGame *game = (NtGame *)context;
    NtEntity *entity = nt_entity_get(world, handle);
    NtGameEnemy *enemy = enemy_from_entity(game, entity);
    float speed, nx, ny;
    if (!game || !entity || !enemy) return;
    if (entity->hp <= 0) {
        enemy->dead = 1;
        (void)nt_entity_destroy(world, handle, game);
        return;
    }
    {
        const NtEntity *player = nt_game_player(game);
        const int32_t dx = player ? (int32_t)(entity->x - player->x) : INT32_MAX / 2;
        const int32_t dy = player ? (int32_t)(entity->y - player->y) : INT32_MAX / 2;
        /* Runtime culling radii doubled (x2) for smooth 3DS draw range without pop-up. */
        enemy->cull_state = game->debug_map_active ? (uint8_t)NT_CULL_ACTIVE :
            (uint8_t)nt_cull_classify(dx, dy, 512u * 512u, 896u * 896u);
        if (enemy->cull_state == NT_CULL_FROZEN) return;
        if (enemy->cull_state == NT_CULL_NEAR_UPDATE) {
            nx = entity->x + entity->vx;
            ny = entity->y + entity->vy;
            if (!enemy_blocked(game, enemy, nx, entity->y)) entity->x = nx;
            else entity->vx = 0.0f;
            if (!enemy_blocked(game, enemy, entity->x, ny)) entity->y = ny;
            else entity->vy = 0.0f;
            entity->vx *= 0.85f; entity->vy *= 0.85f;
            update_enemy_animation(enemy, entity);
            return;
        }
    }
    if (enemy->flight_phase > 0u && enemy->source && strcmp(enemy->source->name, "BigMaggot") == 0) {
        /* BigMaggotBurrow (BigMaggot/Alarm_1.gml:7-13, BigMaggotBurrow/Alarm_0.gml:1-14,
           BigMaggotBurrow/Other_7.gml:1-6):
           phase 1 = sprBigMaggotBurrow (12 frames @ 0.4), phase 2 = underground invisible/invulnerable,
           phase 3 = sprBigMaggotAppear (11 frames @ 0.4) -> return to BigMaggot. */
        entity->vx = entity->vy = 0.0f;
        if (enemy->flight_phase == 1u) {
            enemy->animation_state = NT_GAME_STATE_TELL;
            enemy->image_index += 0.4f;
            if (enemy->alarm2_ticks > 1u) --enemy->alarm2_ticks;
            if (enemy->image_index >= 11.2f) {
                enemy->flight_phase = 2u; /* Other_7.gml:4-5: visible = 0 after burrow anim */
                enemy->image_index = 0.0f;
            }
            return;
        }
        if (enemy->flight_phase == 2u) {
            if (enemy->alarm2_ticks > 0u) --enemy->alarm2_ticks;
            if (enemy->alarm2_ticks == 0u) {
                const NtEntity *tgt = nt_game_player(game);
                const float tx_base = game->debug_map_active ? game->debug_dummy_x : (tgt ? tgt->x : entity->x);
                const float ty_base = game->debug_map_active ? game->debug_dummy_y : (tgt ? tgt->y : entity->y);
                const float ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float cx = tx_base + cosf(ang) * 64.0f;
                const float cy = ty_base - sinf(ang) * 64.0f;
                const int col = (int)floorf(cx / NT_GAME_TILE_SIZE);
                const int row = (int)floorf(cy / NT_GAME_TILE_SIZE);
                const bool on_floor = col >= 0 && row >= 0 &&
                    col < (int)game->map_width && row < (int)game->map_height &&
                    game->tiles[(size_t)row * game->map_width + (size_t)col] == NT_TILE_FLOOR;
                if (on_floor && !enemy_blocked(game, enemy, cx, cy)) {
                    entity->x = cx;
                    entity->y = cy;
                    enemy->flight_phase = 3u;
                    enemy->animation_state = NT_GAME_STATE_FIRE; /* sprBigMaggotAppear */
                    enemy->image_index = 0.0f;
                } else {
                    enemy->alarm2_ticks = 1u; /* Alarm_0.gml:13 retry next tick */
                }
            }
            return;
        }
        /* phase 3: sprBigMaggotAppear (11 frames @ 0.4/tick) */
        enemy->animation_state = NT_GAME_STATE_FIRE;
        enemy->image_index += 0.4f;
        if (enemy->image_index >= 11.0f) {
            enemy->flight_phase = 0u;
            enemy->animation_state = NT_GAME_STATE_IDLE;
            enemy->image_index = 0.0f;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f); /* Other_7.gml:3 */
        }
        return;
    }
    if (enemy->flight_phase > 0u && enemy->source && strcmp(enemy->source->name, "Raven") == 0) {
        /* RavenFly/Step_0.gml:4-26: Lift (z -= 3) -> Fly (6 px/tick) -> Land (z += 3). */
        if (enemy->flight_phase == 1u) {
            enemy->flight_z -= 3.0f;
            if (enemy->flight_z <= -24.0f) {
                enemy->flight_z = -24.0f;
                enemy->flight_phase = 2u;
                enemy->walk_ticks = 45u;
            }
        } else if (enemy->flight_phase == 2u) {
            const float dx = enemy->target_x - entity->x;
            const float dy = enemy->target_y - entity->y;
            const float d = hypotf(dx, dy);
            if (d <= 10.0f || enemy->walk_ticks == 0u) {
                enemy->flight_phase = 3u;
            } else {
                const float nx = entity->x + (dx / d) * 6.0f;
                const float ny = entity->y + (dy / d) * 6.0f;
                if (!game->debug_map_active || !enemy_blocked(game, enemy, nx, ny)) {
                    entity->x = nx; entity->y = ny;
                } else {
                    enemy->flight_phase = 3u;
                }
                if (enemy->walk_ticks) --enemy->walk_ticks;
            }
        } else {
            enemy->flight_z += 3.0f;
            if (enemy->flight_z >= 0.0f) {
                enemy->flight_z = 0.0f;
                enemy->flight_phase = 0u;
                enemy->alarm_ticks = 25u;
            }
        }
        enemy->image_index += 0.4f;
        return;
    }
    if (enemy->hurt_ticks) --enemy->hurt_ticks;
    if (enemy->melee_cooldown_ticks) --enemy->melee_cooldown_ticks;
    if (!enemy->melee_cooldown_ticks) enemy->can_melee = 1u;
    /* Spawned or left overlapping a wall (a lone 16 px block inside a floor cell): step out now,
       also while idle. Flying and burrowed states returned above; props are skipped inside. */
    enemy_unstick(game, entity, enemy);
    if (enemy->source && strcmp(enemy->source->name, "Maggot") != 0 &&
        strcmp(enemy->source->name, "RadMaggot") != 0) {
        update_other_enemy(game, entity, enemy);
        return;
    }
    if (enemy->alarm_ticks) --enemy->alarm_ticks;
    if (!enemy->alarm_ticks) {
        const NtEntity *player = nt_game_player(game);
        NtEntity debug_target;
        if (game->debug_map_active) {
            memset(&debug_target, 0, sizeof(debug_target));
            debug_target.x = game->debug_dummy_x;
            debug_target.y = game->debug_dummy_y;
            player = &debug_target;
        }
        const float range = rng_range(&game->rng, 30.0f, 50.0f); /* Maggot/Alarm_1.gml:2 */
        bool apply_alarm_impulse = false;
        enemy->alarm_ticks = (uint16_t)range;
        if (enemy_blocked(game, enemy, entity->x, entity->y))
            enemy_relocate_to_floor(game, entity); /* Maggot/Alarm_1.gml:8-14 */
        if (player) {
            const float dx = player->x - entity->x, dy = player->y - entity->y;
            const float distance = sqrtf(dx * dx + dy * dy);
            const bool wall = enemy_line_blocked(game, entity->x, entity->y,
                player->x, player->y);
            if (!wall && distance > 0.0f) {
                enemy->wander_angle = atan2f(-dy, dx) * 180.0f / NT_PI +
                    rng_range(&game->rng, -10.0f, 10.0f); /* Maggot/Alarm_1.gml:4 */
            } else {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                apply_alarm_impulse = true;
            }
        } else {
            enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            apply_alarm_impulse = true;
        }
        if (apply_alarm_impulse) {
            entity->vx += cosf(enemy->wander_angle * NT_PI / 180.0f) * 0.5f;
            entity->vy -= sinf(enemy->wander_angle * NT_PI / 180.0f) * 0.5f;
        }
    }
    if (!enemy->hurt_ticks) {
        entity->vx += cosf(enemy->wander_angle * NT_PI / 180.0f) * 0.6f;
        entity->vy -= sinf(enemy->wander_angle * NT_PI / 180.0f) * 0.6f;
    }
    speed = sqrtf(entity->vx * entity->vx + entity->vy * entity->vy);
    {
        const float cap = enemy->source && strcmp(enemy->source->name, "RadMaggot") == 0 ?
            2.5f : 2.0f; /* RadMaggot/Other_10.gml */
        if (speed > cap) {
            entity->vx *= cap / speed; entity->vy *= cap / speed;
        }
    }
    nx = entity->x + entity->vx;
    if (enemy_blocked(game, enemy, nx, entity->y)) {
        const float wx = floorf(nx / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        const float wy = floorf(entity->y / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        float dx = entity->x - wx, dy = entity->y - wy;
        float length = sqrtf(dx * dx + dy * dy);
        entity->vx = -entity->vx;
        if (length > 0.0f) { entity->vx += dx / length; entity->vy += dy / length; }
    } else entity->x = nx;
    ny = entity->y + entity->vy;
    if (enemy_blocked(game, enemy, entity->x, ny)) {
        const float wx = floorf(entity->x / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        const float wy = floorf(ny / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        float dx = entity->x - wx, dy = entity->y - wy;
        float length = sqrtf(dx * dx + dy * dy);
        entity->vy = -entity->vy;
        if (length > 0.0f) { entity->vx += dx / length; entity->vy += dy / length; }
    } else entity->y = ny;
    speed = sqrtf(entity->vx * entity->vx + entity->vy * entity->vy);
    enemy->moving = speed > 0.05f;
    if (speed > 0.0f) { /* enemy/Create_0.gml:4 friction = 0.4 */
        const float reduced = speed > 0.4f ? speed - 0.4f : 0.0f;
        entity->vx *= reduced / speed; entity->vy *= reduced / speed;
    }
    update_enemy_animation(enemy, entity);
}

/* Grunt, Inspector and Shielder roll their sex in Create_0 (irandom(1)). */
static bool enemy_female(const NtGameEnemy *e) { return (e->drop_seed & 1u) != 0u; }

#define SEX(e, f, m) (enemy_female(e) ? NT_SND_##f : NT_SND_##m)

/* The voice lines and cues of the Alarm / Create events, found by what changed this tick. */
static void enemy_voice_cues(NtGame *game, const NtGameEnemy *was, float was_vx, float was_vy,
    NtGameEnemy *now, const NtEntity *body)
{
    const char *n = was->source->name;
    const bool started_walk = !was->walk_ticks && now->walk_ticks;
    uint16_t cue = NT_SND_NONE;
    if (strcmp(n, "Grunt") == 0) {
        if (now->grenades < was->grenades) cue = SEX(now, sndGruntThrowNadeF, sndGruntThrowNadeM);
    } else if (strcmp(n, "Inspector") == 0) {
        if (now->grenades < was->grenades) cue = SEX(now, sndGruntThrowNadeF, sndGruntThrowNadeM);
        else if (!was->aiming && now->aiming) cue = SEX(now, sndInspectorStartF, sndInspectorStartM);
        else if (was->aiming && !now->aiming) cue = SEX(now, sndInspectorEndF, sndInspectorEndM);
    } else if (strcmp(n, "EliteInspector") == 0) {
        if (now->grenades < was->grenades || (!was->fire_ticks && now->fire_ticks))
            cue = NT_SND_sndEliteInspectorAlarmed;
        else if (!was->aiming && now->aiming) cue = NT_SND_sndEliteInspectorStart;
        else if (was->aiming && !now->aiming) cue = NT_SND_sndEliteInspectorEnd;
    } else if (strcmp(n, "EliteGrunt") == 0) {
        if (now->grenades < was->grenades) cue = NT_SND_sndEliteGruntRocketFire;
        else if (!was->roll_ticks && now->roll_ticks) cue = NT_SND_sndEliteGruntRoll;
    } else if (strcmp(n, "Shielder") == 0) {
        if (!was->rage && now->rage) cue = SEX(now, sndShielderShieldF, sndShielderShieldM);
    } else if (strcmp(n, "EliteShielder") == 0) {
        if (!was->rage && now->rage) cue = NT_SND_sndEliteShielderShield;
    } else if (strcmp(n, "Guardian") == 0) {
        if (!was->rage && now->rage == 1u) cue = NT_SND_sndGuardianDisappear;
        else if (was->rage == 1u && now->rage == 2u) cue = NT_SND_sndGuardianAppear;
    } else if (strcmp(n, "CrownGuardian") == 0) {
        if (!was->rage && now->rage == 1u) cue = NT_SND_sndCrownGuardianDisappear;
        else if (was->rage == 1u && now->rage == 2u) cue = NT_SND_sndCrownGuardianAppear;
    } else if (strcmp(n, "Mimic") == 0 || strcmp(n, "WepMimic") == 0 || strcmp(n, "SuperMimic") == 0) {
        if (was->animation_state != NT_GAME_STATE_TELL && now->animation_state == NT_GAME_STATE_TELL)
            cue = strcmp(n, "Mimic") == 0 ? NT_SND_sndMimicSlurp : NT_SND_sndHPMimicTaunt;
    } else if (strcmp(n, "Ratking") == 0) {
        if (!was->ammo && now->ammo) cue = NT_SND_sndRatKingVomit;
    } else if (strcmp(n, "RatkingRage") == 0) {
        if (started_walk) cue = NT_SND_sndRatkingCharge;
        else if (was->walk_ticks && !now->walk_ticks) cue = NT_SND_sndRatkingChargeEnd;
    } else if (strcmp(n, "Raven") == 0) {
        if (started_walk && !now->ammo && nt_rng_bounded(&game->rng, 4u) == 0u)
            cue = NT_SND_sndRavenScreech;
    } else if (strcmp(n, "Salamander") == 0) {
        if (was->ammo == 45u && now->ammo < 45u) {
            emit_sfx(game, NT_SND_sndSalamanderFire, NT_SFX_PLAY);
            cue = NT_SND_sndSalamanderFireLoop;
        }
        else if (was->ammo && !now->ammo) {
            emit_sfx(game, NT_SND_sndSalamanderFireLoop, NT_SFX_STOP);
            cue = NT_SND_sndSalamanderEndFire;
        }
    } else if (strcmp(n, "SnowTank") == 0 || strcmp(n, "GoldSnowTank") == 0) {
        const bool gold = n[0] == 'G';
        if (was->ammo == 16u && now->ammo < 16u)
            cue = gold ? NT_SND_sndGoldTankPreShoot : NT_SND_sndSnowTankPreShoot;
        else if (was->ammo && !now->ammo)
            cue = gold ? NT_SND_sndGoldTankCooldown : NT_SND_sndSnowTankCooldown;
    } else if (strcmp(n, "SnowBot") == 0) {
        if (started_walk && now->melee_damage > 0.0f) cue = NT_SND_sndSnowBotSlideLoop;
        else if (was->walk_ticks && !now->walk_ticks)
            emit_sfx(game, NT_SND_sndSnowBotSlideLoop, NT_SFX_STOP);
    } else if (strcmp(n, "Wolf") == 0) {
        if (!was->fire_ticks && now->fire_ticks) cue = NT_SND_sndWolfRoll;
    } else if (strcmp(n, "DogGuardian") == 0) {
        if (was->rage == 1u && now->rage == 2u) cue = NT_SND_sndDogGuardianJump;
        else if (was->rage == 2u && !now->rage) cue = NT_SND_sndDogGuardianLand;
        else if (now->rage == 2u && (was_vx * body->vx < 0.0f || was_vy * body->vy < 0.0f))
            cue = NT_SND_sndDogGuardianBounce;
    } else if (strcmp(n, "BigMaggot") == 0) {
        if (!was->flight_phase && now->flight_phase) cue = NT_SND_sndBigMaggotBurrow;
    } else if (strcmp(n, "Exploder") == 0 || strcmp(n, "SuperFrog") == 0) {
        const NtEntity *pl = nt_entity_get(&game->entities, game->player);
        if (!now->voiced && pl && hypotf(pl->x - body->x, pl->y - body->y) < 64.0f) {
            now->voiced = 1u;
            cue = NT_SND_sndFrogClose;
        }
    }
    emit_sfx(game, cue, NT_SFX_PLAY);
}

/* Any enemy that launched a projectile this tick plays its GML firing sound. */
static void enemy_update(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    bool idle;
    NtGame *game = (NtGame *)context;
    uint32_t shots;
    const NtEntity *entity;
    const NtGameEnemy *enemy;
    const NtEntity *player;
    uint16_t sound;
    if (!game) return;
    shots = game->hostile_shots;
    entity = nt_entity_get(world, handle);
    enemy = enemy_from_entity(game, entity);
    idle = enemy && !enemy->aiming && !enemy->fire_ticks;
    {
        const bool shielded = enemy && enemy->rage;
        const bool known = enemy && enemy->source && entity && !enemy->dead;
        NtGameEnemy was;
        float vx = 0.0f, vy = 0.0f;
        memset(&was, 0, sizeof(was));
        if (known) {
            was = *enemy;
            vx = entity->vx; vy = entity->vy;
            if (was.life_ticks == 1u) emit_sfx(game, NT_SND_sndFastRatExpire, NT_SFX_PLAY);
        }
        enemy_update_core(world, handle, context);
        {
            NtGameEnemy *k = enemy_from_entity(game, nt_entity_get(world, handle));
            if (k && k->source) {
                if (k->wkick) --k->wkick;
                if (game->hostile_shots != shots) { /* wkick from each Alarm that fires */
                    static const struct { const char *n; uint8_t k; } kick[] = {
                        {"BuffGator", 8u}, {"EliteGrunt", 8u}, {"EliteInspector", 8u},
                        {"EliteShielder", 8u}, {"Gator", 8u}, {"Grunt", 4u}, {"Inspector", 8u},
                        {"Molesarge", 8u}, {"Sniper", 7u}, {"Necromancer", 5u},
                        {"PopoFreak", 5u}, {"Raven", 5u}, {"Shielder", 5u}};
                    size_t j;
                    k->wkick = 4u;
                    for (j = 0u; j < sizeof(kick) / sizeof(kick[0]); ++j)
                        if (strcmp(k->source->name, kick[j].n) == 0) k->wkick = kick[j].k;
                }
            }
        }
        if (known) {
            const NtEntity *body = nt_entity_get(world, handle);
            NtGameEnemy *after = enemy_from_entity(game, nt_entity_get(world, handle));
            if (body && after && after->source && !after->dead)
                enemy_voice_cues(game, &was, vx, vy, after, body);
        }
        if (shielded) {
            const NtEntity *body = nt_entity_get(world, handle);
            const NtGameEnemy *after = enemy_from_entity(game, nt_entity_get(world, handle));
            if (body && after && !after->rage) spawn_shield_end(game, after, body);
        }
    }
    if (game->hostile_shots == shots) {
        /* No shot this tick: did it just start aiming or charging? */
        entity = nt_entity_get(world, handle);
        enemy = enemy_from_entity(game, entity);
        if (!idle || !enemy || !enemy->source || (!enemy->aiming && !enemy->fire_ticks)) return;
        sound = nt_game_enemy_tell_sound(enemy->source->name);
        if (sound == NT_SND_NONE) return;
        player = nt_entity_get(&game->entities, game->player);
        emit_sfx_at(game, sound, NT_SFX_HIT_BIG,
            player ? hypotf(player->x - entity->x, player->y - entity->y) : 0.0f);
        return;
    }
    entity = nt_entity_get(world, handle);
    enemy = enemy_from_entity(game, entity);
    if (!enemy || !enemy->source) return;
    /* Salamander/Alarm_2.gml:3 sounds once per volley, not on every flame. */
    if (strcmp(enemy->source->name, "Salamander") == 0) return;
    sound = nt_game_enemy_fire_sound(enemy->source->name);
    /* snd_play(GameCont.underwater ? sndOasisShoot : sndEnemyFire) */
    if (sound == NT_SND_sndEnemyFire && game->current_area_id == 101) sound = NT_SND_sndOasisShoot;
    player = nt_entity_get(&game->entities, game->player);
    emit_sfx_at(game, sound, NT_SFX_HIT_BIG,
        player ? hypotf(player->x - entity->x, player->y - entity->y) : 0.0f);
}
