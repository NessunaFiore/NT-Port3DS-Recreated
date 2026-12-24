/* Enemy decisions (Alarm_1) as classes: `can` says which enemy it is, `alarm` is what it decides when its
   alarm runs out. The table is scanned in order and the first class that applies acts.
   Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

typedef struct NtEnemyThink {
    NtGame *game;
    NtEntity *entity;
    NtGameEnemy *enemy;
    const char *name;
    float target_angle;
    float distance;
    bool visible;
} NtEnemyThink;

static bool think_mimic_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return is_mimic_name(name);
}

static void think_mimic_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    /* Mimic/WepMimic/SuperMimic Alarm_1.gml: stationary chest ambush, periodic Tell animation only. */
    size_t profile;
    uint16_t rearm_min = 90u, rearm_max = 240u, tell_ticks = 1u;
    for (profile = 0; profile < nt_chest_data_count; ++profile)
        if (strcmp(nt_chest_data[profile].name, name) == 0) {
            rearm_min = nt_chest_data[profile].rearm_min;
            rearm_max = nt_chest_data[profile].rearm_max;
            tell_ticks = nt_chest_data[profile].tell_ticks;
            break;
        }
    enemy->fire_ticks = 1u;
    enemy->animation_state = NT_GAME_STATE_TELL;
    enemy->image_index = 0.0f;
    enemy->alarm2_ticks = tell_ticks ? tell_ticks : 1u;
    enemy->alarm_ticks = (uint16_t)(rearm_min +
        nt_rng_bounded(&game->rng, (uint32_t)rearm_max - rearm_min + 1u));
}

static bool think_bandit_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "Bandit") == 0;
}

static void think_bandit_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
    if (visible) {
        enemy->gun_angle = target_angle;
        if (distance > 48.0f && nt_rng_next(&game->rng) % 4u == 0u) {
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -10.0f, 10.0f),
                4.0f, 3.0f, 4.0f, 3u);
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f);
        } else {
            enemy->wander_angle = distance > 48.0f ?
                target_angle + rng_range(&game->rng, -90.0f, 90.0f) :
                target_angle + 180.0f + rng_range(&game->rng, -10.0f, 10.0f);
            enemy->walk_ticks = (uint16_t)rng_range(&game->rng,
                distance > 48.0f ? 10.0f : 40.0f,
                distance > 48.0f ? 20.0f : 50.0f);
        }
    } else if (nt_rng_next(&game->rng) % 4u == 0u) {
        enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
    }
}

static bool think_scorpion_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0;
}

static void think_scorpion_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    /* Scorpion/Alarm_1.gml and GoldScorpion/Alarm_1.gml, in their order. */
    const bool gold = strcmp(name, "GoldScorpion") == 0;
    const bool fire = visible && (gold || distance <= 210.0f) &&
        nt_rng_next(&game->rng) % 2u == 0u;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 40.0f);
    if (!gold) { /* scrWalk(target + orandom(60) + 180, 0, 10, 20) */
        enemy->wander_angle = target_angle + 180.0f + rng_range(&game->rng, -60.0f, 60.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
    }
    if (fire) {
        enemy->gun_angle = target_angle;
        enemy->ammo = gold ? 20u : 10u;
        enemy->fire_ticks = 1u;
        enemy->alarm2_ticks = 1u;
        if (gold) enemy->walk_ticks = 0u;
        enemy->alarm_ticks = gold ? (uint16_t)rng_range(&game->rng, 20.0f, 25.0f) :
            (uint16_t)rng_range(&game->rng, 30.0f, 35.0f);
    }
    if (gold) {
        enemy->wander_angle = target_angle + 180.0f + rng_range(&game->rng, -60.0f, 60.0f);
        if (!enemy->ammo) enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
        if (distance < 64.0f) {
            enemy->walk_ticks = 40u;
            enemy->wander_angle = target_angle + 180.0f + rng_range(&game->rng, -10.0f, 10.0f);
        }
    } else if (distance < 64.0f) {
        enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f) +
            (distance > 32.0f ? 180.0f : 0.0f);
        enemy->walk_ticks = 40u;
    }
    ai_set_motion(entity, enemy->wander_angle, 0.4f);
    if (gold && !enemy->ammo) { /* motion_add(target, 0.3) */
        entity->vx += cosf(target_angle * NT_PI / 180.0f) * 0.3f;
        entity->vy -= sinf(target_angle * NT_PI / 180.0f) * 0.3f;
    }
}

static bool think_sniper_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "Sniper") == 0;
}

static void think_sniper_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
    if (!enemy->aiming && visible && distance > 96.0f &&
        nt_rng_next(&game->rng) % 3u < 2u) {
        enemy->gun_angle = target_angle;
        enemy->aiming = 1u;
        enemy->alarm2_ticks = 30u;
        enemy->alarm_ticks = 40u;
    } else if (visible) {
        enemy->wander_angle = distance > 96.0f ?
            target_angle + rng_range(&game->rng, -80.0f, 80.0f) :
            target_angle + 180.0f + rng_range(&game->rng, -10.0f, 10.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
    }
}

static bool think_jungle_fly_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "JungleFly") == 0;
}

static void think_jungle_fly_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 15.0f, 20.0f);
    if (visible && nt_rng_next(&game->rng) % 5u > 1u) {
        if (nt_rng_next(&game->rng) % 6u == 0u && enemy->ammo && distance > 96.0f) {
            --enemy->ammo; enemy->fire_ticks = 6u; enemy->alarm2_ticks = 5u;
            enemy->gun_angle = target_angle + rng_range(&game->rng, -3.0f, 3.0f);
            enemy->alarm_ticks = 30u;
            enemy->rage = 0u;
        } else {
            enemy->rage = 1u;
            enemy->wander_angle = target_angle + rng_range(&game->rng, -30.0f, 30.0f);
        }
    } else {
        enemy->rage = 0u;
        enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
    }
}

static bool think_melee_bandit_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "MeleeBandit") == 0;
}

static void think_melee_bandit_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 15.0f);
    if (visible && distance < 64.0f) {
        enemy->gun_angle = target_angle;
        enemy->walk_ticks = 20u;
        enemy->speed = 6.0f;
        enemy->fire_ticks = 1u;
        enemy->alarm2_ticks = 10u;
        enemy->weapon_angle_offset = -enemy->weapon_angle_offset;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 50.0f, 56.0f);
    } else if (visible) {
        /* MeleeBandit Step/Other_10 pursues via mp_potential_step during
           walk. The old port translated Alarm_1's retreat vector into a
           permanent flee and omitted that target-navigation behavior. */
        enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f);
    }
}

static bool think_big_maggot_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "BigMaggot") == 0;
}

static void think_big_maggot_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    bool visible = self->visible;
    /* BigMaggot/Alarm_1.gml:2-16: chase when visible; when LOS blocked, hp < max_hp,
       and random(2) < 1 -> instance_change(BigMaggotBurrow, false), speed=0, alarm[0]=30. */
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 40.0f);
    if (visible) {
        enemy->rage = 1u;
        enemy->wander_angle = target_angle + rng_range(&game->rng, -30.0f, 30.0f);
    } else if (entity->hp < (int16_t)enemy->max_hp && (nt_rng_next(&game->rng) % 2u) == 0u) {
        enemy->flight_phase = 1u; /* BigMaggotBurrow: sprBigMaggotBurrow (TELL) */
        enemy->animation_state = NT_GAME_STATE_TELL;
        enemy->image_index = 0.0f;
        entity->vx = entity->vy = 0.0f;
        enemy->speed = 0.0f;
        enemy->rage = 0u;
        enemy->alarm2_ticks = 30u; /* BigMaggot/Alarm_1.gml:12 */
    } else {
        enemy->rage = 0u;
        enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
    }
}

static bool think_maggot_spawn_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "MaggotSpawn") == 0;
}

static void think_maggot_spawn_alarm(NtEnemyThink *self)
{
    NtGameEnemy *enemy = self->enemy;
    enemy->alarm_ticks = 1u;
}

static bool think_melee_family_can(const NtEnemyThink *self)
{
    NtGameEnemy *enemy = self->enemy;
    return enemy->source->behavior_family == NT_ENEMY_FAMILY_MELEE;
}

static void think_melee_family_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    /* JungleAssassin / EliteInspector close-range slash + telegraph + telekinesis + PopoNade. */
    const bool elite_insp = strcmp(name, "EliteInspector") == 0;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 12.0f, 18.0f);
    if (elite_insp) enemy->aiming = (nt_rng_next(&game->rng) % 2u == 0u) ? 1u : 0u;
    if (visible && distance < 64.0f) {
        enemy->gun_angle = target_angle;
        enemy->walk_ticks = elite_insp ? 0u : 20u;
        enemy->speed = 5.0f;
        enemy->fire_ticks = 1u;
        enemy->alarm2_ticks = elite_insp ? 5u : 10u;
        enemy->weapon_angle_offset = -enemy->weapon_angle_offset;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 45.0f);
    } else if (elite_insp && visible && distance < 160.0f &&
        nt_rng_bounded(&game->rng, 8u) == 0u) {
        /* EliteInspector/Alarm_1.gml:41-49: throws PopoNade (gunangle +-10 deg, speed 10). */
        enemy->gun_angle = target_angle;
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            enemy->gun_angle + rng_range(&game->rng, -10.0f, 10.0f),
            10.0f, 0.0f, 0.0f, 19u);
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
    } else if (visible) {
        enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 45.0f);
    }
}

static bool think_snow_bot_car_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "SnowBotCar") == 0;
}

static void think_snow_bot_car_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    /* SnowBotCar/Alarm_1.gml: throws CarThrow at speed 12 in one clean action, then becomes SnowBot. */
    enemy->alarm_ticks = 40u;
    if (visible && enemy->ammo > 0u && (distance < 160.0f || game->debug_map_active)) {
        const NtEnemyData *snowbot = enemy_data_named("SnowBot");
        enemy->gun_angle = target_angle + rng_range(&game->rng, -4.0f, 4.0f);
        /* SnowBotCar/Alarm_1.gml:21-29: red car uses sprCarThrown (25u), blue car sprFrozenCarThrown (17u). */
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            enemy->gun_angle, 12.0f, 6.0f, 6.0f, enemy->variant == 1u ? 25u : 17u);
        enemy->ammo = 0u;
        enemy->walk_ticks = 0u;
        enemy->variant = 0u;
        if (snowbot) {
            enemy->source = snowbot;
            enemy->melee_damage = snowbot->melee_damage;
        }
    } else if (visible) {
        enemy->wander_angle = target_angle + rng_range(&game->rng, -15.0f, 15.0f);
        enemy->walk_ticks = 20u;
    }
}

static bool think_frog_egg_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "FrogEgg") == 0;
}

static void think_frog_egg_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* FrogEgg/Alarm_1.gml:12-16: hatches into Exploder AND leaves sprFrogEggDead corpse! */
    enemy->alarm_ticks = 120u;
    emit_sfx(game, nt_rng_bounded(&game->rng, 2u) ? NT_SND_sndFrogEggOpen1 :
        NT_SND_sndFrogEggOpen2, NT_SFX_PLAY);
    spawn_acid_streaks(game, entity->x, entity->y, rng_range(&game->rng, 0.0f, 360.0f), 8u, 45.0f);
    if (game->enemy_pool.live < (game->debug_map_active ? 8u : 48u)) {
        const NtEnemyData *ex = enemy_data_named("Exploder");
        if (ex) {
            NtGameCorpse *egg_corpse = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
            if (egg_corpse) {
                memset(egg_corpse, 0, sizeof(*egg_corpse));
                egg_corpse->x = entity->x; egg_corpse->y = entity->y;
                egg_corpse->name = "FrogEgg";
                egg_corpse->frame_count = enemy->source->dead_frame_count ? enemy->source->dead_frame_count : 1u;
                egg_corpse->active = 1u;
            }
            enemy->source = ex;
            entity->hp = (int16_t)ex->max_hp;
            enemy->max_hp = ex->max_hp;
            enemy->rage = 0u;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 80.0f); /* Exploder/Create_0.gml */
        }
    }
}

static bool think_turtle_can(const NtEnemyThink *self)
{
    const char *name = self->name;
    return strcmp(name, "Turtle") == 0;
}

static void think_turtle_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    /* Turtle/Alarm_1.gml: every walk is a spinning charge (Turtle/Other_10.gml). */
    const bool sees = visible && distance < 320.0f;
    const bool charge = sees ? nt_rng_next(&game->rng) % 3u < 2u :
        nt_rng_next(&game->rng) % 4u == 0u;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 50.0f, 60.0f);
    if (!charge) enemy->alarm_ticks /= 2u;
    enemy->wander_angle = sees ? target_angle + rng_range(&game->rng, -30.0f, 30.0f) :
        rng_range(&game->rng, 0.0f, 360.0f);
    enemy->walk_ticks = charge ? 50u : 0u;
    enemy->fire_ticks = charge ? 50u : 0u;
    enemy->alarm2_ticks = enemy->fire_ticks;
    enemy->melee_damage = charge ? 4.0f : 0.0f;
}

static bool think_charger_family_can(const NtEnemyThink *self)
{
    NtGameEnemy *enemy = self->enemy;
    return enemy->source->behavior_family == NT_ENEMY_FAMILY_CHARGER ||
            enemy->source->behavior_family == NT_ENEMY_FAMILY_EXPLODER;
}

static void think_charger_family_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    /* DogGuardian; the other chasers are handled by strict_ai_alarm(). */
    enemy->alarm_ticks = strcmp(name, "DogGuardian") == 0 ?
        (uint16_t)(30u + nt_rng_bounded(&game->rng, 20u)) : /* DogGuardian/Alarm_1.gml:3 */
        (uint16_t)rng_range(&game->rng, 15.0f, 30.0f);
    if (visible) {
        enemy->wander_angle = target_angle + rng_range(&game->rng, -15.0f, 15.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 15.0f, 25.0f);
        if (strcmp(name, "DogGuardian") == 0 && !enemy->rage &&
            distance < 100.0f + rng_range(&game->rng, 0.0f, 60.0f) && /* Alarm_1.gml:9 */
            nt_rng_next(&game->rng) % 3u < 2u) {
            /* DogGuardian/Alarm_1.gml:9-18: 10-tick charge then single leap + PortalClear. */
            enemy->ammo = 1u;
            enemy->wander_angle = target_angle + rng_range(&game->rng, -20.0f, 20.0f);
            enemy->rage = 1u; /* charging (sprDogGuardianCharge) */
            enemy->fire_ticks = 1u;
            enemy->alarm2_ticks = 10u;
            enemy->alarm_ticks = 60u;
            enemy->walk_ticks = 0u;
        }
    } else {
        enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
    }
}

static bool think_heavy_family_can(const NtEnemyThink *self)
{
    NtGameEnemy *enemy = self->enemy;
    return enemy->source->behavior_family == NT_ENEMY_FAMILY_HEAVY;
}

static void think_heavy_family_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    bool visible = self->visible;
    /* FireBaller/Alarm_1.gml:1-24 + Other_10.gml:1-10:
       1/3 fire chance (1 Fireball spd 3, dmg 3), 20..30 tick reload pause, continuous glide. */
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
    enemy->fire_ticks = 0u;
    if (visible && nt_rng_bounded(&game->rng, 3u) == 0u) {
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            target_angle + rng_range(&game->rng, -6.0f, 6.0f),
            3.0f, 3.0f, 3.0f, 13u); /* Fireball inherits EnemyBullet1: damage = 3 */
        enemy->gun_angle = target_angle;
        enemy->fire_ticks = 8u;
        enemy->alarm2_ticks = 8u;
        enemy->wander_angle = target_angle + 180.0f;
        enemy->walk_ticks = enemy->alarm_ticks; /* Other_10.gml: continuous glide */
    } else if (visible) {
        enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
        enemy->walk_ticks = enemy->alarm_ticks;
    } else {
        enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
        enemy->walk_ticks = enemy->alarm_ticks;
    }
}

static bool think_turret_family_can(const NtEnemyThink *self)
{
    NtGameEnemy *enemy = self->enemy;
    return enemy->source->behavior_family == NT_ENEMY_FAMILY_TURRET;
}

static void think_turret_family_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtGameEnemy *enemy = self->enemy;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    /* Turret/Alarm_1.gml:1-10: alarm 50..60, LOS + <160px + random(4)<3 -> ammo=10, alarm2=10. */
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 50.0f, 60.0f);
    if (visible && !enemy->ammo && (distance < 160.0f || game->debug_map_active) &&
        nt_rng_next(&game->rng) % 4u < 3u) {
        enemy->gun_angle = target_angle + rng_range(&game->rng, -5.0f, 5.0f);
        enemy->ammo = 10u;
        enemy->alarm2_ticks = 10u; /* Turret/Alarm_1.gml:6 */
        enemy->fire_ticks = 1u;
        enemy->alarm_ticks = 75u;
    }
}

static bool think_bandit_family_can(const NtEnemyThink *self)
{
    NtGameEnemy *enemy = self->enemy;
    return enemy->source->behavior_family == NT_ENEMY_FAMILY_BANDIT;
}

static void think_bandit_family_alarm(NtEnemyThink *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    float target_angle = self->target_angle;
    float distance = self->distance;
    bool visible = self->visible;
    /* Crab (twin spray); Raven, Wolf, Molefish and Grunt are strict. */
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 35.0f);
    if (strcmp(name, "Crab") == 0) { /* Crab/Alarm_1.gml */
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
        if (visible && nt_rng_next(&game->rng) % 2u == 0u) {
            enemy->ammo = 8u;
            enemy->fire_ticks = 1u;
            enemy->alarm2_ticks = 2u;
            enemy->gun_angle = target_angle + rng_range(&game->rng, -20.0f, 20.0f);
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 15.0f);
        } else if (distance < 120.0f && nt_rng_next(&game->rng) % 4u < 3u) {
            enemy->walk_ticks = 50u;
            enemy->gun_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 50.0f, 60.0f);
        } else {
            enemy->wander_angle = target_angle + rng_range(&game->rng, -80.0f, 80.0f);
            enemy->gun_angle = enemy->wander_angle;
            ai_set_motion(entity, enemy->wander_angle, 0.4f);
            enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
        }
    } else if (visible) {
        enemy->gun_angle = target_angle;
        enemy->wander_angle = (distance > 48.0f ? target_angle : target_angle + 180.0f) +
            rng_range(&game->rng, -50.0f, 50.0f);
        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 12.0f, 22.0f);
    } else if (nt_rng_next(&game->rng) % 3u == 0u) {
        enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
        enemy->walk_ticks = 15u;
    }
}

typedef struct NtEnemyMindClass {
    bool (*can)(const NtEnemyThink *self);
    void (*alarm)(NtEnemyThink *self);
} NtEnemyMindClass;

static const NtEnemyMindClass k_enemy_minds[] = {
    { think_mimic_can, think_mimic_alarm },
    { think_bandit_can, think_bandit_alarm },
    { think_scorpion_can, think_scorpion_alarm },
    { think_sniper_can, think_sniper_alarm },
    { think_jungle_fly_can, think_jungle_fly_alarm },
    { think_melee_bandit_can, think_melee_bandit_alarm },
    { think_big_maggot_can, think_big_maggot_alarm },
    { think_maggot_spawn_can, think_maggot_spawn_alarm },
    { think_melee_family_can, think_melee_family_alarm },
    { think_snow_bot_car_can, think_snow_bot_car_alarm },
    { think_frog_egg_can, think_frog_egg_alarm },
    { think_turtle_can, think_turtle_alarm },
    { think_charger_family_can, think_charger_family_alarm },
    { think_heavy_family_can, think_heavy_family_alarm },
    { think_turret_family_can, think_turret_family_alarm },
    { think_bandit_family_can, think_bandit_family_alarm },
};

static void enemy_think(NtEnemyThink *self)
{
    size_t i;
    for (i = 0u; i < sizeof(k_enemy_minds) / sizeof(k_enemy_minds[0]); ++i) {
        const NtEnemyMindClass *cls = &k_enemy_minds[i];
        if (cls->can && !cls->can(self)) continue;
        cls->alarm(self);
        return;
    }
}
