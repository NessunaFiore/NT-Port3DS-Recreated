/* Enemy attacks as classes: one `can` (who it is) and one `fire` method (what it does on a shot tick).
   The table is scanned in order and the first class that applies acts.
   Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

/* The object a method works on: one enemy during its update. */
typedef struct NtEnemyAct {
    NtGame *game;
    NtEntity *entity;
    NtGameEnemy *enemy;
    const char *name;
    const NtEntity *player;
    float target_angle;
} NtEnemyAct;

static bool scorpion_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "Scorpion") == 0;
}

static void scorpion_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const float speed = rng_range(&game->rng, 3.0f, 4.0f); /* Scorpion/Alarm_2:7 */
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -20.0f, 20.0f),
        speed, 2.0f, 4.0f, 4u);
    --enemy->ammo;
    enemy->alarm2_ticks = 2u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f); /* Scorpion/Alarm_2.gml */
    }
}

static bool gold_scorpion_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "GoldScorpion") == 0;
}

static void gold_scorpion_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -5.0f, 5.0f),
        rng_range(&game->rng, 5.0f, 6.0f), 2.0f, 4.0f, 4u);
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -40.0f, 40.0f),
        rng_range(&game->rng, 1.5f, 2.0f), 2.0f, 4.0f, 4u);
    --enemy->ammo;
    enemy->alarm2_ticks = 1u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f); /* GoldScorpion/Alarm_2.gml */
    }
}

static bool jungle_fly_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "JungleFly") == 0;
}

static void jungle_fly_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* FiredMaggot/Create_0.gml:3: meleedamage = 1. */
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -1.0f, 1.0f),
        5.0f, 1.0f, 0.0f, 6u);
    --enemy->fire_ticks;
    enemy->alarm2_ticks = 2u;
}

static bool melee_bandit_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "MeleeBandit") == 0 ||
            enemy->source->behavior_family == NT_ENEMY_FAMILY_MELEE;
}

static void melee_bandit_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    /* MeleeBandit/Alarm_2.gml:2 & EliteInspector/Alarm_2.gml:12: exact gunangle (0 spread). */
    const bool elite_insp = strcmp(name, "EliteInspector") == 0;
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle,
        2.0f, elite_insp ? 8.0f : 5.0f, 0.0f, elite_insp ? 18u : 7u);
    if (elite_insp) {
        entity->vx += cosf(enemy->gun_angle * NT_PI / 180.0f) * 6.0f;
        entity->vy -= sinf(enemy->gun_angle * NT_PI / 180.0f) * 6.0f;
    }
    enemy->weapon_angle_offset = -enemy->weapon_angle_offset;
    enemy->fire_ticks = 0u;
}

static bool gold_snow_tank_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "GoldSnowTank") == 0 && enemy->ammo > 0u;
}

static void gold_snow_tank_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* GoldSnowTank/Alarm_2.gml:2-31: JockRocket on ammo==16 + twin EnemyBullet4 (+-sin(wave)*15, wave+=0.1). */
    if (enemy->ammo == 16u) {
        /* GoldSnowTank/Alarm_2.gml:3-9: JockRocket with sprGoldRocket (hostile=24). */
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            enemy->gun_angle, 2.0f, 4.0f, 4.0f, 24u);
    }
    {
        const float wave = (float)(16u - enemy->ammo) * 0.1f;
        const float spread = sinf(wave) * 15.0f;
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            enemy->gun_angle + spread, 12.0f, 3.0f, 4.0f, 5u);
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            enemy->gun_angle - spread, 12.0f, 3.0f, 4.0f, 5u);
    }
    --enemy->ammo;
    enemy->alarm2_ticks = 2u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u; enemy->aiming = 0u;
        enemy->alarm_ticks = 10u; /* GoldSnowTank/Alarm_2.gml:36 */
        enemy->variant = 1u; /* rest = true */
    }
}

static bool snow_tank_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "SnowTank") == 0 && enemy->ammo > 0u;
}

static void snow_tank_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* SnowTank/Alarm_2.gml:4-13: twin sinusoidal EnemyBullet4 (+-sin(wave)*20, wave+=0.1) every 2 ticks. */
    const float wave = (float)(16u - enemy->ammo) * 0.1f;
    const float spread = sinf(wave) * 20.0f;
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + spread, 12.0f, 3.0f, 4.0f, 5u);
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle - spread, 12.0f, 3.0f, 4.0f, 5u);
    --enemy->ammo;
    enemy->alarm2_ticks = 2u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u; enemy->aiming = 0u;
        enemy->alarm_ticks = 10u; /* SnowTank/Alarm_2.gml:18 (4 / 0.4 = 10) */
        enemy->variant = 1u; /* rest = true */
    }
}

static bool buff_gator_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "BuffGator") == 0;
}

static void buff_gator_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* BuffGator/Alarm_2.gml:6-17: 1 EnemyFlak (+-25 deg, spd 8..10) + alarm1=20..25. */
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -25.0f, 25.0f),
        rng_range(&game->rng, 8.0f, 10.0f), 6.0f /* EnemyFlak/Create_0.gml dmg */, 4.0f, 20u);
    enemy->fire_ticks = 0u;
    enemy->ammo = 0u;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f); /* BuffGator/Alarm_2.gml:17 */
}

static bool gator_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "Gator") == 0;
}

static void gator_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* Gator/Alarm_2.gml:5-18: 6 EnemyBullet3 (+-25 deg, spd 10..14) + alarm1=20..25. */
    unsigned p_i;
    for (p_i = 0; p_i < 6u; ++p_i)
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            enemy->gun_angle + rng_range(&game->rng, -25.0f, 25.0f),
            rng_range(&game->rng, 10.0f, 14.0f), 1.0f, 3.0f, 8u);
    enemy->fire_ticks = 0u;
    enemy->ammo = 0u;
    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f); /* Gator/Alarm_2.gml:18 */
}

static bool explo_guardian_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "ExploGuardian") == 0;
}

static void explo_guardian_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const NtEntity *player = self->player;
    float target_angle = self->target_angle;
    if (enemy->rage == 1u) {
        /* ExploGuardian/Alarm_2.gml:2-15: random base angle, 14x ExploGuardianBullet (dmg 2, spd 10) + PortalClear. */
        const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
        unsigned s;
        for (s = 0; s < 14u; ++s)
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                base_ang + (float)s * 24.0f, 10.0f, 2.0f, 3.0f, 15u);
        clear_walls_box(game, entity->x, entity->y, 32.0f); /* ExploGuardian/Alarm_2.gml:15 (PortalClear) */
        enemy->rage = 0u;
        enemy->fire_ticks = 12u;
        enemy->alarm2_ticks = 12u;
        enemy->alarm_ticks = 20u; /* ExploGuardian/Alarm_2.gml: 8 / image_speed */
        if (player) ai_motion_add(entity, target_angle +
            rng_range(&game->rng, -20.0f, 20.0f), 1.5f);
        enemy->walk_ticks = 20u;
    } else {
        enemy->fire_ticks = 0u;
    }
}

static bool guardian_rage1_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return ai_is_guardian(name) && enemy->rage == 1u;
}

static void guardian_rage1_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const NtEntity *player = self->player;
    /* Guardian/Other_7.gml: reappear 64..184 px from the player. */
    unsigned tries;
    for (tries = 0; player && tries < 16u; ++tries) {
        const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        const float dist = rng_range(&game->rng, 64.0f, 184.0f);
        const float tx = player->x + cosf(dir) * dist;
        const float ty = player->y - sinf(dir) * dist;
        if (hypotf(tx - entity->x, ty - entity->y) > 32.0f &&
            !enemy_blocked(game, enemy, tx, ty)) {
            entity->x = tx; entity->y = ty;
            break;
        }
    }
    enemy->melee_damage = 0.0f;
    enemy->rage = 2u; /* sprGuardianAppear: 21 frames at 0.4 */
    enemy->alarm2_ticks = 53u;
    enemy->image_index = 0.0f;
}

static bool guardian_rage2_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return ai_is_guardian(name) && enemy->rage == 2u;
}

static void guardian_rage2_fire(NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    enemy->rage = 0u;
    enemy->fire_ticks = 0u;
    enemy->melee_damage = 2.0f;
}

static bool wolf_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "Wolf") == 0;
}

static void wolf_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* Wolf/Alarm_2.gml: fires 3 EnemyBullet1 (0, +-20 deg, spd 4) after lunge. */
    int s;
    for (s = -1; s <= 1; ++s)
        (void)spawn_enemy_projectile(game, entity->x, entity->y,
            enemy->gun_angle + (float)s * 20.0f, 4.0f, 3.0f, 3.0f, 3u);
    enemy->fire_ticks = 0u;
    enemy->walk_ticks = 0u; /* Wolf/Alarm_2.gml */
}

static bool crab_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "Crab") == 0 && enemy->ammo > 0u;
}

static void crab_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* Crab/Alarm_2.gml:4-22: 8-tick twin-lobe spray (-20 +-3 and +20 +-3 deg, spd 5..7, alarm2=1). */
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle - 20.0f + rng_range(&game->rng, -3.0f, 3.0f),
        rng_range(&game->rng, 5.0f, 7.0f), 2.0f, 2.0f, 4u);
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + 20.0f + rng_range(&game->rng, -3.0f, 3.0f),
        rng_range(&game->rng, 5.0f, 7.0f), 2.0f, 2.0f, 4u);
    --enemy->ammo;
    enemy->alarm2_ticks = 1u; /* Crab/Alarm_2.gml:20 */
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f); /* Crab/Alarm_2.gml:24 */
    }
}

static bool turret_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "Turret") == 0 && enemy->ammo > 0u;
}

static void turret_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* Turret/Alarm_2.gml:1-15: 10-round rapid EnemyBullet1 burst (spd 8, alarm2=3), then alarm1=10..15. */
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -4.0f, 4.0f),
        8.0f, 3.0f, 3.0f, 3u);
    --enemy->ammo;
    enemy->fire_ticks = 4u;
    enemy->alarm2_ticks = 3u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 15.0f); /* Turret/Alarm_2.gml:14 */
    }
}

static bool jungle_bandit_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "JungleBandit") == 0 && enemy->ammo > 0u;
}

static void jungle_bandit_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* JungleBandit/Alarm_2.gml: 6-round rapid burst of EnemyBullet3 (+-8 deg, spd 11..13). */
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -8.0f, 8.0f),
        rng_range(&game->rng, 11.0f, 13.0f), 1.0f, 3.0f, 8u);
    --enemy->ammo;
    enemy->alarm2_ticks = 4u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
    }
}

static bool popo_freak_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "PopoFreak") == 0 && enemy->ammo > 0u;
}

static void popo_freak_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const NtEntity *player = self->player;
    float target_angle = self->target_angle;
    if (enemy->ammo == 8u && player)
        enemy->gun_angle = target_angle + rng_range(&game->rng, -45.0f, 45.0f);
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -50.0f, 50.0f),
        rng_range(&game->rng, 4.0f, 7.0f), 3.0f, 3.0f, 9u);
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -20.0f, 20.0f),
        rng_range(&game->rng, 4.0f, 7.0f), 3.0f, 3.0f, 9u);
    --enemy->ammo;
    enemy->alarm2_ticks = 1u;
    if (!enemy->ammo) enemy->fire_ticks = 0u;
}

static bool ratking_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "Ratking") == 0 && enemy->ammo > 0u;
}

static void ratking_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* Ratking/Alarm_2.gml:242-259: vomit burst of FastRat every 6 ticks;
       after spawning 24 FastRats, instance_change(RatkingRage, false). */
    const size_t cap = game->debug_map_active ? 8u : 48u;
    if (game->enemy_pool.live < cap &&
        spawn_enemy_with_flags(game, "FastRat", entity->x, entity->y,
            nt_rng_next(&game->rng), NT_SPAWN_FLAG_NO_KILL_CREDIT)) {
        /* Ratking/Alarm_2.gml: motion_add(gunangle +- 20, 3 + random(1)). */
        size_t r;
        for (r = 0; r < NT_GAME_ENEMY_CAPACITY; ++r) {
            const NtGameEnemy *rat = &game->enemy_storage[r];
            NtEntity *body;
            if (!game->enemy_used[r] || rat->life_ticks != 900u) continue;
            body = nt_entity_get(&game->entities, rat->entity);
            if (!body || body->vx != 0.0f || body->vy != 0.0f ||
                body->x != entity->x || body->y != entity->y) continue;
            ai_motion_add(body, enemy->gun_angle + rng_range(&game->rng, -20.0f, 20.0f),
                3.0f + rng_range(&game->rng, 0.0f, 1.0f));
            break;
        }
    }
    ++enemy->rage;
    --enemy->ammo;
    enemy->alarm2_ticks = 6u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f); /* Ratking/Alarm_2.gml */
        if (enemy->rage > 24u && nt_rng_bounded(&game->rng, 4u) < 3u) {
            const NtEnemyData *rage_data = enemy_data_named("RatkingRage");
            if (rage_data) {
                enemy->source = rage_data;
                enemy->melee_damage = 4.0f;
            }
        }
    }
}

static bool shielder_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return (strcmp(name, "Shielder") == 0 || strcmp(name, "EliteShielder") == 0 ||
            strcmp(name, "EliteGrunt") == 0) && enemy->ammo > 0u;
}

static void shielder_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    /* Shielder/Alarm_2.gml:6-15 (8x IDPDBullet +-10, spd 8, recoil 0.5);
       EliteShielder/Alarm_2.gml:6-14 (6x PopoPlasma +-10, spd 1.5, recoil 0.5);
       EliteGrunt/Alarm_2.gml:5-13 (3x IDPDBullet +-2, spd 10, alarm2=3). */
    const bool plasma = strcmp(name, "EliteShielder") == 0;
    const bool egrunt = strcmp(name, "EliteGrunt") == 0;
    const float spd = plasma ? 1.5f : (egrunt ? 10.0f : 8.0f);
    const float spread = egrunt ? 2.0f : 10.0f;
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -spread, spread),
        spd, plasma ? 8.0f : 3.0f, 3.0f, plasma ? 11u : 9u);
    if (!egrunt) {
        entity->vx -= cosf(enemy->gun_angle * NT_PI / 180.0f) * 0.5f;
        entity->vy += sinf(enemy->gun_angle * NT_PI / 180.0f) * 0.5f;
    }
    --enemy->ammo;
    enemy->alarm2_ticks = plasma ? 4u : 3u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
    }
}

static bool salamander_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "Salamander") == 0 && enemy->ammo > 0u;
}

static void salamander_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* Salamander/Alarm_2.gml:1-24: sweeping TrapFire (hostile=22, wave+=0.03, spd 6). */
    enemy->walk_ticks = 0u;
    enemy->weapon_angle_offset += 0.03f;
    {
        const float ang = enemy->gun_angle + sinf(enemy->weapon_angle_offset) * 70.0f;
        const float ca = cosf(ang * NT_PI / 180.0f);
        const float sa = sinf(ang * NT_PI / 180.0f);
        enemy->facing = ca >= 0.0f ? 1 : -1;
        (void)spawn_enemy_projectile(game,
            entity->x + ca * 12.0f,
            entity->y - sa * 12.0f,
            ang, 6.0f, 1.0f, 1.0f, 22u);
    }
    --enemy->ammo;
    enemy->fire_ticks = 4u;
    enemy->alarm2_ticks = 1u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f); /* Salamander/Alarm_2.gml:22 */
    }
}

static bool raven_can(const NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    return strcmp(name, "Raven") == 0 && enemy->ammo > 0u;
}

static void raven_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    /* Raven/Alarm_1..2.gml: 3-round EnemyBullet1 burst (spd 4, alarm2=5). */
    (void)spawn_enemy_projectile(game, entity->x, entity->y,
        enemy->gun_angle + rng_range(&game->rng, -8.0f, 8.0f),
        4.0f, 3.0f, 3.0f, 3u);
    --enemy->ammo;
    enemy->alarm2_ticks = 5u;
    if (!enemy->ammo) {
        enemy->fire_ticks = 0u;
        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f); /* Raven/Alarm_1.gml:11 */
    }
}

static bool dog_guardian_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "DogGuardian") == 0;
}

static void dog_guardian_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    if (enemy->rage == 1u) {
        /* DogGuardian/Alarm_2.gml: launch single leap (spd 8, 16 ticks, sprDogGuardianJumpUp)! */
        enemy->rage = 2u;
        enemy->alarm2_ticks = 16u;
        enemy->walk_ticks = 16u;
        entity->vx = cosf(enemy->wander_angle * NT_PI / 180.0f) * 8.0f;
        entity->vy = -sinf(enemy->wander_angle * NT_PI / 180.0f) * 8.0f;
    } else {
        /* DogGuardian/Alarm_3.gml:1-14: land + PortalClear wall destruction (single leap, no 3-chain). */
        clear_walls_box(game, entity->x, entity->y, 32.0f);
        entity->vx = entity->vy = 0.0f;
        enemy->rage = 0u;
        enemy->fire_ticks = 0u;
        enemy->walk_ticks = 0u;
        enemy->ammo = 0u;
        enemy->anim_extra_ticks = 8u; /* sprDogGuardianLand until Alarm_1 */
        enemy->alarm_ticks = 8u; /* DogGuardian/Alarm_3.gml:9: alarm[1] = 8 after landing */
    }
}

static bool inv_laser_crystal_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "InvLaserCrystal") == 0 ||
            strcmp(name, "LaserCrystal") == 0 || strcmp(name, "LightningCrystal") == 0;
}

static void inv_laser_crystal_fire(NtEnemyAct *self)
{
    NtGame *game = self->game;
    NtEntity *entity = self->entity;
    NtGameEnemy *enemy = self->enemy;
    const char *name = self->name;
    /* LaserCrystal/Alarm_2.gml + Laser/Alarm_0.gml:1-14: instant raycast EnemyLaser beam.
       LightningCrystal/Alarm_2.gml:6-15: instant jagged EnemyLightning chain. */
    if (enemy->ammo > 0u) {
        if (strcmp(name, "LightningCrystal") == 0) /* Alarm_2.gml:6-15 */
            spawn_bolt(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -15.0f, 15.0f),
                6u + nt_rng_bounded(&game->rng, 8u), true);
        else
            spawn_beam(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -3.0f, 3.0f), true);
        ++game->hostile_shots; /* a beam or bolt is a shot too: it plays the fire sound */
        --enemy->ammo;
        enemy->alarm2_ticks = 5u;
        if (!enemy->ammo) {
            enemy->fire_ticks = 0u; enemy->aiming = 0u;
        }
    } else {
        enemy->fire_ticks = 0u;
        enemy->aiming = 0u;
    }
}

static bool snow_bot_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "SnowBot") == 0;
}

static void snow_bot_fire(NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    /* SnowBot/Alarm_1.gml:7-14: slide/charge uses spr_fire while walk_ticks > 0. */
    if (enemy->walk_ticks == 0u) {
        enemy->fire_ticks = 0u;
        enemy->melee_damage = 0.0f;
    }
}

static bool turtle_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "Turtle") == 0;
}

static void turtle_fire(NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    enemy->fire_ticks = 0u;
    enemy->melee_damage = 0.0f; /* Turtle/Other_10.gml:8: meleedamage=0 when not spinning */
}

static bool guardian_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0;
}

static void guardian_fire(NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    /* Keep enemy->aiming (justfired) intact until Alarm_1 consumes it (Guardian/Alarm_1.gml:4-8)! */
    enemy->fire_ticks = 0u;
}

static bool snow_bot_car_can(const NtEnemyAct *self)
{
    const char *name = self->name;
    return strcmp(name, "SnowBotCar") == 0 ||
            strcmp(name, "ExploGuardian") == 0 || strcmp(name, "FireBaller") == 0 ||
            strcmp(name, "SuperFireBaller") == 0 || strcmp(name, "SnowTank") == 0 ||
            strcmp(name, "Crab") == 0 || strcmp(name, "Wolf") == 0;
}

static void snow_bot_car_fire(NtEnemyAct *self)
{
    NtGameEnemy *enemy = self->enemy;
    enemy->fire_ticks = 0u;
    enemy->aiming = 0u;
}

typedef struct NtEnemyAttackClass {
    bool (*can)(const NtEnemyAct *self);
    void (*fire)(NtEnemyAct *self);
} NtEnemyAttackClass;

static const NtEnemyAttackClass k_enemy_attacks[] = {
    { scorpion_can, scorpion_fire },
    { gold_scorpion_can, gold_scorpion_fire },
    { jungle_fly_can, jungle_fly_fire },
    { melee_bandit_can, melee_bandit_fire },
    { gold_snow_tank_can, gold_snow_tank_fire },
    { snow_tank_can, snow_tank_fire },
    { buff_gator_can, buff_gator_fire },
    { gator_can, gator_fire },
    { explo_guardian_can, explo_guardian_fire },
    { guardian_rage1_can, guardian_rage1_fire },
    { guardian_rage2_can, guardian_rage2_fire },
    { wolf_can, wolf_fire },
    { crab_can, crab_fire },
    { turret_can, turret_fire },
    { jungle_bandit_can, jungle_bandit_fire },
    { popo_freak_can, popo_freak_fire },
    { ratking_can, ratking_fire },
    { shielder_can, shielder_fire },
    { salamander_can, salamander_fire },
    { raven_can, raven_fire },
    { dog_guardian_can, dog_guardian_fire },
    { inv_laser_crystal_can, inv_laser_crystal_fire },
    { snow_bot_can, snow_bot_fire },
    { turtle_can, turtle_fire },
    { guardian_can, guardian_fire },
    { snow_bot_car_can, snow_bot_car_fire },
};

static void enemy_attack(NtEnemyAct *self)
{
    size_t i;
    for (i = 0u; i < sizeof(k_enemy_attacks) / sizeof(k_enemy_attacks[0]); ++i) {
        const NtEnemyAttackClass *cls = &k_enemy_attacks[i];
        if (cls->can && !cls->can(self)) continue;
        cls->fire(self);
        return;
    }
}
