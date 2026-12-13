#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_enemy_data.h"
#include "nt_chest_data.h"
#include "nt_character_data.h"
#include "nt_cull.h"

#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#define NT_PI 3.14159265358979323846f

/* Generated from mskBullet1/2 .yy bboxes and origins by generate_weapon_data.js. */
extern const float nt_bullet_mask_extents[2][4];
/* Generated from mskPlayer's inclusive bbox and origin in its .yy. */
extern const float nt_player_mask_extents[4];
static bool add_pickup_typed(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount, uint8_t ammo_type);

typedef struct DrawDispatch {
    const NtGame *game;
    NtGameDrawFn draw;
    void *user;
} DrawDispatch;

static void clear_level_transients(NtGame *game);
static void restart_simple_level(NtGame *game);
static bool spawn_enemy_with_flags(NtGame *game, const char *name, float x,
    float y, uint32_t seed, uint16_t flags);
static void service_maggot_bursts(NtGame *game);
static bool blocked(const NtGame *game, float x, float y);
static bool projectile_wall_at(const NtGame *game, float x, float y,
    const float extent[4]);
static void portal_clear_overlapping_walls(NtGame *game);

static bool is_mimic_name(const char *name)
{
    return name && (strcmp(name, "Mimic") == 0 ||
        strcmp(name, "WepMimic") == 0 || strcmp(name, "SuperMimic") == 0);
}

static bool is_chest_pickup(uint8_t type)
{
    return type == NT_PICKUP_WEAPON_CHEST || type == NT_PICKUP_AMMO_CHEST ||
        type == NT_PICKUP_HEALTH_CHEST || type == NT_PICKUP_BIG_WEAPON_CHEST ||
        type == NT_PICKUP_CURSED_CHEST || type == NT_PICKUP_CURSED_BIG_CHEST ||
        type == NT_PICKUP_AMMO_CHEST_MYSTERY || type == NT_PICKUP_GIANT_WEAPON_CHEST;
}

static const char *chest_closed_name(uint8_t type)
{
    switch (type) {
    case NT_PICKUP_BIG_WEAPON_CHEST: return "BigWeaponChest";
    case NT_PICKUP_CURSED_CHEST: return "CursedChest";
    case NT_PICKUP_CURSED_BIG_CHEST: return "CursedBigChest";
    case NT_PICKUP_AMMO_CHEST: return "AmmoChest";
    case NT_PICKUP_AMMO_CHEST_MYSTERY: return "AmmoChestMystery";
    case NT_PICKUP_HEALTH_CHEST: return "HealthChest";
    case NT_PICKUP_GIANT_WEAPON_CHEST: return "GiantWeaponChest";
    default: return "WeaponChest";
    }
}

static const char *chest_open_name(uint8_t type)
{
    switch (type) {
    case NT_PICKUP_BIG_WEAPON_CHEST: return "BigWeaponChestOpen";
    case NT_PICKUP_CURSED_CHEST: return "CursedChestOpen";
    case NT_PICKUP_CURSED_BIG_CHEST: return "CursedBigChestOpen";
    case NT_PICKUP_AMMO_CHEST: return "AmmoChestOpen";
    case NT_PICKUP_AMMO_CHEST_MYSTERY: return "AmmoChestMysteryOpen";
    case NT_PICKUP_HEALTH_CHEST: return "HealthChestOpen";
    case NT_PICKUP_GIANT_WEAPON_CHEST: return "GiantWeaponChestOpen";
    default: return "WeaponChestOpen";
    }
}

static const char *chest_data_profile_name(uint8_t type)
{
    switch (type) {
    case NT_PICKUP_BIG_WEAPON_CHEST: return "BigWeaponChest";
    case NT_PICKUP_CURSED_BIG_CHEST: return "CursedBigChest";
    case NT_PICKUP_AMMO_CHEST: return "AmmoChest";
    case NT_PICKUP_AMMO_CHEST_MYSTERY: return "AmmoChestMystery";
    case NT_PICKUP_HEALTH_CHEST: return "HealthChest";
    case NT_PICKUP_GIANT_WEAPON_CHEST: return "GiantWeaponChest";
    default: return "WeaponChest";
    }
}

static const NtEnemyData *enemy_data_named(const char *name)
{
    size_t i;
    for (i = 0; i < nt_area1_enemy_count; ++i)
        if (strcmp(nt_area1_enemy_data[i].name, name) == 0)
            return &nt_area1_enemy_data[i];
    return NULL;
}

static float rng_range(NtRng *rng, float low, float high);

static NtGameEnemy *enemy_from_entity(NtGame *game, const NtEntity *entity)
{
    uint16_t index, generation;
    NtHandle handle;
    if (!game || !entity) return NULL;
    memcpy(&index, entity->user.bytes, sizeof(index));
    memcpy(&generation, entity->user.bytes + sizeof(index), sizeof(generation));
    handle.index = index; handle.generation = generation;
    return (NtGameEnemy *)nt_pool_get(&game->enemy_pool, handle);
}

static const NtGameEnemy *enemy_from_entity_const(const NtGame *game,
    const NtEntity *entity)
{
    uint16_t index, generation;
    NtHandle handle;
    if (!game || !entity) return NULL;
    memcpy(&index, entity->user.bytes, sizeof(index));
    memcpy(&generation, entity->user.bytes + sizeof(index), sizeof(generation));
    handle.index = index; handle.generation = generation;
    return (const NtGameEnemy *)nt_pool_get(&game->enemy_pool, handle);
}

static bool enemy_blocked(const NtGame *game, const NtGameEnemy *enemy,
    float x, float y)
{
    int min_x, max_x, min_y, max_y, tx, ty;
    if (!game->tiles || !game->map_width || !game->map_height) return true;
    if (game->world_is_walkable && !game->debug_map_active) {
        min_x = (int)floorf((x - enemy->mask_left) / 16.0f);
        max_x = (int)floorf((x + enemy->mask_right) / 16.0f);
        min_y = (int)floorf((y - enemy->mask_top) / 16.0f);
        max_y = (int)floorf((y + enemy->mask_bottom) / 16.0f);
        for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
            if (!game->world_is_walkable(game->world_cb_user, tx, ty)) return true;
        }
        return false;
    }
    min_x = (int)floorf((x - enemy->mask_left) / NT_GAME_TILE_SIZE);
    max_x = (int)floorf((x + enemy->mask_right) / NT_GAME_TILE_SIZE);
    min_y = (int)floorf((y - enemy->mask_top) / NT_GAME_TILE_SIZE);
    max_y = (int)floorf((y + enemy->mask_bottom) / NT_GAME_TILE_SIZE);
    for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
        if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height ||
            game->tiles[(size_t)ty * game->map_width + (size_t)tx] != NT_TILE_FLOOR)
            return true;
    }
    return false;
}

static bool enemy_line_blocked(const NtGame *game, float x0, float y0,
    float x1, float y1)
{
    const float dx = x1 - x0, dy = y1 - y0;
    const unsigned steps = (unsigned)ceilf(sqrtf(dx * dx + dy * dy));
    unsigned i;
    for (i = 1; i <= steps; ++i) {
        const float t = (float)i / (float)(steps ? steps : 1u);
        const float px = x0 + dx * t;
        const float py = y0 + dy * t;
        if (game->world_is_wall && !game->debug_map_active) {
            if (game->world_is_wall(game->world_cb_user,
                (int)floorf(px / 16.0f), (int)floorf(py / 16.0f)))
                return true;
        } else {
            const int tx = (int)floorf(px / NT_GAME_TILE_SIZE);
            const int ty = (int)floorf(py / NT_GAME_TILE_SIZE);
            if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height ||
                game->tiles[(size_t)ty * game->map_width + (size_t)tx] == NT_TILE_WALL)
                return true;
        }
    }
    return false;
}

static void enemy_relocate_to_floor(const NtGame *game, NtEntity *entity)
{
    float best_distance = HUGE_VALF;
    uint16_t best_x = 0, best_y = 0, x, y;
    for (y = 0; y < game->map_height; ++y) for (x = 0; x < game->map_width; ++x) {
        const float cx = x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        const float cy = y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        const float dx = cx - entity->x, dy = cy - entity->y;
        const float distance = dx * dx + dy * dy;
        if (game->tiles[(size_t)y * game->map_width + x] == NT_TILE_FLOOR &&
            distance < best_distance) {
            best_distance = distance; best_x = x; best_y = y;
        }
    }
    if (best_distance < HUGE_VALF) {
        entity->x = best_x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        entity->y = best_y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    }
}

static bool spawn_enemy_projectile(NtGame *game, float x, float y,
    float angle_degrees, float speed, float damage, float knockback,
    uint8_t projectile_kind)
{
    NtGameProjectile *p = NULL;
    NtHandle handle = nt_pool_alloc(&game->projectile_pool, (void **)&p);
    /* Enemy shots are critical: callers retry when the fixed pool is full. */
    if (handle.index == UINT16_MAX || !p) return false;
    memset(p, 0, sizeof(*p));
    /* Spawn projectile from weapon muzzle (8 px ahead along firing direction) when not a radial burst or TrapFire. */
    if (projectile_kind != 7u && projectile_kind != 18u && projectile_kind != 16u &&
        projectile_kind != 19u && projectile_kind != 22u && !projectile_wall_at(game,
            x + cosf(angle_degrees * NT_PI / 180.0f) * 8.0f,
            y - sinf(angle_degrees * NT_PI / 180.0f) * 8.0f, nt_bullet_mask_extents[0])) {
        p->x = x + cosf(angle_degrees * NT_PI / 180.0f) * 8.0f;
        p->y = y - sinf(angle_degrees * NT_PI / 180.0f) * 8.0f;
    } else {
        p->x = x; p->y = y;
    }
    p->vx = cosf(angle_degrees * NT_PI / 180.0f) * speed;
    p->vy = -sinf(angle_degrees * NT_PI / 180.0f) * speed;
    p->damage = damage; p->knockback = knockback;
    p->hostile = projectile_kind;
    p->visual_kind = projectile_kind;
    p->ammo_type = projectile_kind;
    p->age_frames = 0u;
    if (projectile_kind == 7u || projectile_kind == 18u) {
        p->lifetime_ticks = 8u; /* Slash/Other_7.gml: 3 frames / 0.4 = 8 ticks */
        p->slash = 1u;
    } else if (projectile_kind == 16u)
        p->lifetime_ticks = 18u; /* EnemyLaser short beam lifetime */
    else if (projectile_kind == 19u)
        p->lifetime_ticks = 90u; /* PopoNade/Create_0.gml:4 alarm[0] = 90 */
    else if (projectile_kind == 22u)
        p->lifetime_ticks = 28u; /* TrapFire/Create_0.gml:2 + Other_7: 7 frames / 0.25 = 28 ticks */
    else
        p->lifetime_ticks = 0u;
    return true;
}

static bool queue_hostile_projectile(NtGame *game, float x, float y,
    float angle, float speed, float damage, uint8_t kind)
{
    size_t tail;
    if (!game || game->pending_hostile_projectile_count >=
        NT_GAME_PENDING_PROJECTILE_CAPACITY) return false;
    tail = (game->pending_hostile_projectile_head +
        game->pending_hostile_projectile_count) % NT_GAME_PENDING_PROJECTILE_CAPACITY;
    game->pending_hostile_projectiles[tail] = (NtGamePendingProjectile){
        x, y, angle, speed, damage, kind};
    ++game->pending_hostile_projectile_count;
    return true;
}

static void service_hostile_projectiles(NtGame *game)
{
    while (game && game->pending_hostile_projectile_count &&
        game->projectile_pool.live < NT_GAME_PROJECTILE_CAPACITY) {
        const NtGamePendingProjectile shot =
            game->pending_hostile_projectiles[game->pending_hostile_projectile_head];
        if (!spawn_enemy_projectile(game, shot.x, shot.y, shot.angle,
            shot.speed, shot.damage, 0.0f, shot.kind)) break;
        game->pending_hostile_projectile_head =
            (game->pending_hostile_projectile_head + 1u) % NT_GAME_PENDING_PROJECTILE_CAPACITY;
        --game->pending_hostile_projectile_count;
    }
}

static float angle_to_player(const NtEntity *entity, const NtEntity *player)
{
    return atan2f(-(player->y - entity->y), player->x - entity->x) *
        180.0f / NT_PI;
}

static bool is_idpd_enemy(const char *name)
{
    return name && (strcmp(name, "Grunt") == 0 || strcmp(name, "Inspector") == 0 ||
        strcmp(name, "Shielder") == 0 || strcmp(name, "EliteGrunt") == 0 ||
        strcmp(name, "EliteInspector") == 0 || strcmp(name, "EliteShielder") == 0 ||
        strcmp(name, "PopoFreak") == 0);
}

static bool is_idpd_projectile(uint8_t hostile)
{
    return hostile == 9u || hostile == 10u || hostile == 11u ||
        hostile == 18u || hostile == 19u || hostile == 23u;
}

static void clear_walls_radius(NtGame *game, float x, float y, float radius)
{
    int tx, ty, cx, cy;
    if (!game || game->debug_map_active || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) {
        game->world_on_wall_destroy(game->world_cb_user, x, y, radius);
    }
    cx = (int)floorf(x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(y / NT_GAME_TILE_SIZE);
    for (ty = cy - 1; ty <= cy + 1; ++ty) {
        for (tx = cx - 1; tx <= cx + 1; ++tx) {
            size_t idx;
            if (tx <= 0 || ty <= 0 || tx >= (int)game->map_width - 1 ||
                ty >= (int)game->map_height - 1) continue;
            idx = (size_t)ty * game->map_width + (size_t)tx;
            if (game->terrain_storage[idx] == NT_TILE_WALL) {
                const float wx = (float)tx * NT_GAME_TILE_SIZE + 16.0f;
                const float wy = (float)ty * NT_GAME_TILE_SIZE + 16.0f;
                if (hypotf(wx - x, wy - y) <= radius) {
                    game->terrain_storage[idx] = NT_TILE_FLOOR;
                }
            }
        }
    }
}

static void update_enemy_animation(NtGameEnemy *enemy, const NtEntity *entity)
{
    const float speed = sqrtf(entity->vx * entity->vx + entity->vy * entity->vy);
    const char *name = enemy->source ? enemy->source->name : "";
    const bool has_gun = strcmp(name, "Bandit") == 0 || strcmp(name, "Sniper") == 0 ||
        strcmp(name, "Gator") == 0 || strcmp(name, "BuffGator") == 0 ||
        strcmp(name, "Raven") == 0 || strcmp(name, "Grunt") == 0 ||
        strcmp(name, "EliteGrunt") == 0 || strcmp(name, "Inspector") == 0 ||
        strcmp(name, "Shielder") == 0 || strcmp(name, "EliteShielder") == 0 ||
        strcmp(name, "JungleBandit") == 0 || strcmp(name, "Molefish") == 0 ||
        strcmp(name, "Molesarge") == 0 || strcmp(name, "Necromancer") == 0 ||
        strcmp(name, "PopoFreak") == 0;
    if (!has_gun) {
        if (entity->vx > 0.0f) enemy->facing = 1;
        else if (entity->vx < 0.0f) enemy->facing = -1;
    }
    if (enemy->animation_state == NT_GAME_STATE_HURT) {
        enemy->image_index += 0.4f; /* objects/enemy/Create_0.gml:3 */
        if (enemy->image_index > 2.0f) {
            enemy->animation_state = NT_GAME_STATE_IDLE;
            enemy->image_index = 0.0f;
        }
        return;
    }
    if ((strcmp(name, "MeleeBandit") == 0 || strcmp(name, "JungleAssassin") == 0) &&
        enemy->rage == 2u) {
        enemy->animation_state = NT_GAME_STATE_TELL; /* sprMeleeFake / sprJungleAssassinHide */
        enemy->image_index = 0.0f;
        return;
    }
    if (strcmp(name, "DogGuardian") == 0 && enemy->rage == 2u) {
        enemy->animation_state = NT_GAME_STATE_TELL; /* sprDogGuardianJumpUp */
        enemy->image_index += 0.4f;
        return;
    }
    if (strcmp(name, "Turret") == 0) {
        if (enemy->rage == 2u) {
            /* BecomeTurret: underground, invisible until player enters range. */
            enemy->image_index = 0.0f;
            return;
        }
        if (enemy->rage == 1u) {
            /* Turret/Create_0.gml:5 + Other_7.gml:1: sprTurretAppear (11 frames) -> sprTurretIdle. */
            enemy->animation_state = NT_GAME_STATE_TELL;
            enemy->image_index += 0.4f;
            if (enemy->image_index >= 11.0f) {
                enemy->rage = 0u;
                enemy->animation_state = NT_GAME_STATE_IDLE;
                enemy->image_index = 0.0f;
            }
            return;
        }
    }
    if (strcmp(name, "MaggotSpawn") == 0 && enemy->animation_state == NT_GAME_STATE_TELL) {
        /* MaggotSpawn/Other_10.gml:9-13: sprMSpawnChrg (4 frames @ 0.4/tick). */
        enemy->image_index += 0.4f;
        if (enemy->image_index >= 4.0f) {
            enemy->animation_state = NT_GAME_STATE_IDLE;
            enemy->image_index = 0.0f;
        }
        return;
    }
    if (enemy->fire_ticks) {
        const bool is_tell = strcmp(name, "Mimic") == 0 ||
            strcmp(name, "WepMimic") == 0 || strcmp(name, "SuperMimic") == 0 ||
            ((strcmp(name, "ExploGuardian") == 0 || strcmp(name, "Guardian") == 0 ||
              strcmp(name, "CrownGuardian") == 0) && enemy->rage == 1u);
        enemy->animation_state = is_tell ? NT_GAME_STATE_TELL : NT_GAME_STATE_FIRE;
    }
    else enemy->animation_state = speed > 0.05f ? NT_GAME_STATE_WALK : NT_GAME_STATE_IDLE;
    enemy->image_index += 0.4f; /* objects/enemy/Create_0.gml:3 */
}

static void update_player_animation(NtGame *game, const NtEntity *player)
{
    const float speed = sqrtf(player->vx * player->vx + player->vy * player->vy);
    if (player->hp <= 0) {
        game->player_animation_state = NT_GAME_STATE_DEAD;
        return;
    }
    if (game->player_animation_state == NT_GAME_STATE_HURT) {
        game->player_image_index += 0.4f; /* Player/Create_0.gml:131 */
        if (game->player_image_index > 2.0f) { /* Player/Step_0.gml:199-202 */
            game->player_animation_state = NT_GAME_STATE_IDLE;
            game->player_image_index = 0.0f;
        }
        return;
    }
    game->player_animation_state = speed > 0.05f
        ? NT_GAME_STATE_WALK : NT_GAME_STATE_IDLE;
    game->player_image_index += 0.4f; /* Player/Create_0.gml:131 */
}

static void update_corpses(NtGame *game)
{
    size_t i;
    for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i) {
        NtGameCorpse *corpse = &game->corpse_storage[i];
        float speed;
        if (!corpse->active) continue;
        speed = hypotf(corpse->vx, corpse->vy);
        if (speed > 0.0f) {
            float nx = corpse->x + corpse->vx, ny = corpse->y + corpse->vy;
            /* Adapted CorpseActive/Collision_Wall bounce against tile wall masks. */
            if (blocked(game, nx, corpse->y)) corpse->vx = -corpse->vx;
            else corpse->x = nx;
            if (blocked(game, corpse->x, ny)) corpse->vy = -corpse->vy;
            else corpse->y = ny;
            speed = hypotf(corpse->vx, corpse->vy);
            if (speed <= 0.4f) corpse->vx = corpse->vy = 0.0f;
            else {
                corpse->vx *= (speed - 0.4f) / speed; /* Corpse/Create_0.gml:4 */
                corpse->vy *= (speed - 0.4f) / speed;
            }
        }
        if (corpse->animation_done) continue;
        if (!corpse->frame_count) {
            corpse->animation_done = 1u; /* TODO(source): dead frame metadata missing. */
        } else {
            corpse->image_index += 0.4f; /* objects/Corpse/Create_0.gml:4 */
            if (corpse->image_index >= (float)corpse->frame_count) {
                corpse->image_index = (float)(corpse->frame_count - 1u);
                corpse->animation_done = 1u; /* objects/Corpse/Other_7.gml:1-3 */
            }
        }
        if (!game->debug_map_active && corpse->animation_done &&
            nt_game_logical_enemies(game) == 0u) {
            /* Corpse/Other_7.gml arms alarm[0]=30 on the final corpse. */
            game->portal_candidate_x = corpse->x;
            game->portal_candidate_y = corpse->y;
            game->portal_candidate_delay = 30u;
            game->portal_candidate_corpse_index = (uint8_t)i;
            game->portal_candidate_valid = true;
        }
    }
}

static void update_other_enemy(NtGame *game, NtEntity *entity, NtGameEnemy *enemy)
{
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
        strcmp(name, "SnowMan") != 0)
        enemy->facing = player->x < entity->x ? -1 : 1;

    if (enemy->is_prop) {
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
    /* MeleeFake (MeleeBandit) / JungleAssassinHide (JungleAssassin) ambush wake-up! */
    if ((strcmp(name, "MeleeBandit") == 0 || strcmp(name, "JungleAssassin") == 0) &&
        enemy->rage == 2u && !enemy->fire_ticks) {
        const bool wake = (entity->hp < enemy->max_hp) ||
            (!game->debug_map_active && visible && distance < 64.0f) ||
            (!game->debug_map_active && nt_game_live_enemies(game) <= 1u) ||
            (game->debug_map_active && enemy->alarm_ticks <= 1u);
        if (enemy->alarm_ticks) --enemy->alarm_ticks;
        if (wake) {
            enemy->rage = 0u;
            enemy->alarm_ticks = 8u;
            enemy->animation_state = NT_GAME_STATE_IDLE;
        } else {
            entity->vx = entity->vy = 0.0f;
            update_enemy_animation(enemy, entity);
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
                    clear_walls_radius(game, tent->x, tent->y, 16.0f); /* Turret/Alarm_3.gml */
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
    if (enemy->hurt_ticks) --enemy->hurt_ticks;
    if (enemy->melee_cooldown_ticks) --enemy->melee_cooldown_ticks;
    if (!enemy->melee_cooldown_ticks) enemy->can_melee = 1u;
    if (enemy->alarm_ticks) --enemy->alarm_ticks;
    if (enemy->alarm2_ticks) --enemy->alarm2_ticks;
    else if (is_mimic_name(name) && enemy->animation_state == NT_GAME_STATE_TELL) {
        /* Mimic/Alarm_2.gml:1-2: return from spr*MimicTell to spr*MimicIdle (never chases!). */
        enemy->fire_ticks = 0u;
        enemy->animation_state = NT_GAME_STATE_IDLE;
        enemy->image_index = 0.0f;
    }
    /* SuperFrog/Alarm_2.gml:1-2: EnemyBullet2 every 3 ticks while moving (walk_ticks > 0). */
    if (strcmp(name, "SuperFrog") == 0 && enemy->walk_ticks > 0u && !enemy->alarm2_ticks) {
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
        if (strcmp(name, "Scorpion") == 0) {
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
        } else if (strcmp(name, "GoldScorpion") == 0) {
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
        } else if (strcmp(name, "JungleFly") == 0) {
            /* FiredMaggot/Create_0.gml:3: meleedamage = 1. */
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -1.0f, 1.0f),
                5.0f, 1.0f, 0.0f, 6u);
            --enemy->fire_ticks;
            enemy->alarm2_ticks = 2u;
        } else if (strcmp(name, "MeleeBandit") == 0 ||
            enemy->source->behavior_family == NT_ENEMY_FAMILY_MELEE) {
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
        } else if (strcmp(name, "GoldSnowTank") == 0 && enemy->ammo > 0u) {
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
            }
        } else if (strcmp(name, "SnowTank") == 0 && enemy->ammo > 0u) {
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
            }
        } else if (strcmp(name, "BuffGator") == 0) {
            /* BuffGator/Alarm_2.gml:6-17: 1 EnemyFlak (+-25 deg, spd 8..10) + alarm1=20..25. */
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -25.0f, 25.0f),
                rng_range(&game->rng, 8.0f, 10.0f), 4.0f, 4.0f, 20u);
            enemy->fire_ticks = 0u;
            enemy->ammo = 0u;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f); /* BuffGator/Alarm_2.gml:17 */
        } else if (strcmp(name, "Gator") == 0) {
            /* Gator/Alarm_2.gml:5-18: 6 EnemyBullet3 (+-25 deg, spd 10..14) + alarm1=20..25. */
            unsigned p_i;
            for (p_i = 0; p_i < 6u; ++p_i)
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    enemy->gun_angle + rng_range(&game->rng, -25.0f, 25.0f),
                    rng_range(&game->rng, 10.0f, 14.0f), 1.0f, 3.0f, 8u);
            enemy->fire_ticks = 0u;
            enemy->ammo = 0u;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f); /* Gator/Alarm_2.gml:18 */
        } else if (strcmp(name, "ExploGuardian") == 0) {
            if (enemy->rage == 1u) {
                /* ExploGuardian/Alarm_2.gml:2-15: random base angle, 14x ExploGuardianBullet (dmg 2, spd 10) + PortalClear. */
                const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
                unsigned s;
                for (s = 0; s < 14u; ++s)
                    (void)spawn_enemy_projectile(game, entity->x, entity->y,
                        base_ang + (float)s * 24.0f, 10.0f, 2.0f, 3.0f, 15u);
                clear_walls_radius(game, entity->x, entity->y, 28.0f); /* ExploGuardian/Alarm_2.gml:15 */
                enemy->rage = 0u;
                enemy->fire_ticks = 12u;
                enemy->alarm2_ticks = 12u;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 50.0f, 70.0f); /* Post-shot recovery before next charge */
            } else {
                enemy->fire_ticks = 0u;
            }
        } else if ((strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0) && enemy->rage == 1u) {
            /* Guardian/Other_7.gml: sprGuardianDisappear finished -> teleport to valid floor! */
            unsigned tries;
            for (tries = 0; tries < 8u; ++tries) {
                const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float dist = rng_range(&game->rng, 32.0f, 128.0f);
                const float tx = entity->x + cosf(dir) * dist;
                const float ty = entity->y - sinf(dir) * dist;
                if (!enemy_blocked(game, enemy, tx, ty)) {
                    entity->x = tx; entity->y = ty;
                    break;
                }
            }
            enemy->rage = 0u;
            enemy->fire_ticks = 0u;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 55.0f);
        } else if (strcmp(name, "Wolf") == 0) {
            /* Wolf/Alarm_2.gml: fires 3 EnemyBullet1 (0, +-20 deg, spd 4) after lunge. */
            int s;
            for (s = -1; s <= 1; ++s)
                (void)spawn_enemy_projectile(game, entity->x, entity->y,
                    enemy->gun_angle + (float)s * 20.0f, 4.0f, 3.0f, 3.0f, 3u);
            enemy->fire_ticks = 0u;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 50.0f); /* Wolf/Alarm_1..2.gml */
        } else if (strcmp(name, "Crab") == 0 && enemy->ammo > 0u) {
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
        } else if (strcmp(name, "Turret") == 0 && enemy->ammo > 0u) {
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
        } else if (strcmp(name, "JungleBandit") == 0 && enemy->ammo > 0u) {
            /* JungleBandit/Alarm_2.gml: 6-round rapid burst of EnemyBullet3 (+-8 deg, spd 11..13). */
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -8.0f, 8.0f),
                rng_range(&game->rng, 11.0f, 13.0f), 1.0f, 3.0f, 8u);
            --enemy->ammo;
            enemy->alarm2_ticks = 4u;
            if (!enemy->ammo) {
                enemy->fire_ticks = 0u;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 25.0f, 35.0f); /* JungleBandit/Alarm_1..2.gml */
            }
        } else if (strcmp(name, "PopoFreak") == 0 && enemy->ammo > 0u) {
            /* PopoFreak/Alarm_2.gml: 8-shot wild twin IDPDBullet spray (+-50 & +-20 deg, spd 4..7). */
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -50.0f, 50.0f),
                rng_range(&game->rng, 4.0f, 7.0f), 3.0f, 3.0f, 9u);
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -20.0f, 20.0f),
                rng_range(&game->rng, 4.0f, 7.0f), 3.0f, 3.0f, 9u);
            --enemy->ammo;
            enemy->alarm2_ticks = 3u;
            if (!enemy->ammo) {
                enemy->fire_ticks = 0u;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 35.0f, 50.0f); /* PopoFreak/Alarm_1..2.gml */
            }
        } else if (strcmp(name, "Grunt") == 0 && enemy->ammo > 0u) {
            /* Grunt/Alarm_2.gml: rapid IDPDBullet burst (spd 8, +-3 deg, alarm2=4). */
            (void)spawn_enemy_projectile(game, entity->x, entity->y,
                enemy->gun_angle + rng_range(&game->rng, -3.0f, 3.0f),
                8.0f, 3.0f, 3.0f, 9u);
            --enemy->ammo;
            enemy->alarm2_ticks = 4u;
            if (!enemy->ammo) {
                enemy->fire_ticks = 0u;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 25.0f, 40.0f); /* Grunt/Alarm_1.gml */
            }
        } else if (strcmp(name, "Ratking") == 0 && enemy->ammo > 0u) {
            /* Ratking/Alarm_2.gml:242-259: vomit burst of FastRat every 6 ticks;
               after spawning 24 FastRats, instance_change(RatkingRage, false). */
            const size_t cap = game->debug_map_active ? 8u : 48u;
            if (game->enemy_pool.live < cap) {
                (void)spawn_enemy_with_flags(game, "FastRat", entity->x, entity->y,
                    nt_rng_next(&game->rng), NT_SPAWN_FLAG_NO_KILL_CREDIT);
            }
            ++enemy->rage;
            --enemy->ammo;
            enemy->alarm2_ticks = 6u;
            if (!enemy->ammo) {
                enemy->fire_ticks = 0u;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f); /* Ratking/Alarm_2.gml */
                if (enemy->rage >= 24u) {
                    const NtEnemyData *rage_data = enemy_data_named("RatkingRage");
                    if (rage_data) {
                        enemy->source = rage_data;
                        enemy->melee_damage = 4.0f;
                    }
                }
            }
        } else if ((strcmp(name, "Shielder") == 0 || strcmp(name, "EliteShielder") == 0 ||
            strcmp(name, "EliteGrunt") == 0) && enemy->ammo > 0u) {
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
                enemy->alarm_ticks = egrunt ? (uint16_t)rng_range(&game->rng, 14.0f, 16.0f) :
                    (uint16_t)rng_range(&game->rng, 35.0f, 50.0f);
            }
        } else if (strcmp(name, "Salamander") == 0 && enemy->ammo > 0u) {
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
        } else if (strcmp(name, "Raven") == 0 && enemy->ammo > 0u) {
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
        } else if (strcmp(name, "DogGuardian") == 0) {
            if (enemy->rage == 1u) {
                /* DogGuardian/Alarm_2.gml: launch single leap (spd 8, 16 ticks, sprDogGuardianJumpUp)! */
                enemy->rage = 2u;
                enemy->alarm2_ticks = 16u;
                enemy->walk_ticks = 16u;
                entity->vx = cosf(enemy->wander_angle * NT_PI / 180.0f) * 8.0f;
                entity->vy = -sinf(enemy->wander_angle * NT_PI / 180.0f) * 8.0f;
            } else {
                /* DogGuardian/Alarm_3.gml:1-14: land + PortalClear wall destruction (single leap, no 3-chain). */
                clear_walls_radius(game, entity->x, entity->y, 28.0f);
                entity->vx = entity->vy = 0.0f;
                enemy->rage = 0u;
                enemy->fire_ticks = 0u;
                enemy->walk_ticks = 0u;
                enemy->ammo = 0u;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 50.0f); /* DogGuardian/Alarm_1.gml:3 */
            }
        } else if (strcmp(name, "InvLaserCrystal") == 0 ||
            strcmp(name, "LaserCrystal") == 0 || strcmp(name, "LightningCrystal") == 0) {
            /* LaserCrystal/Alarm_2.gml + Laser/Alarm_0.gml:1-14: instant raycast EnemyLaser beam.
               LightningCrystal/Alarm_2.gml:6-15: instant jagged EnemyLightning chain. */
            if (enemy->ammo > 0u) {
                const bool is_lightning = strcmp(name, "LightningCrystal") == 0;
                const float ang = enemy->gun_angle + (is_lightning ?
                    rng_range(&game->rng, -15.0f, 15.0f) : rng_range(&game->rng, -3.0f, 3.0f));
                const float rad = ang * NT_PI / 180.0f;
                const float ca = cosf(rad), sa = -sinf(rad);
                float rx = entity->x, ry = entity->y, len = 0.0f;
                const float max_len = is_lightning ? rng_range(&game->rng, 84.0f, 182.0f) : 320.0f;
                const NtEntity *pl = nt_game_player(game);
                bool hit_pl = false;
                while (len < max_len) {
                    rx += ca * 4.0f; ry += sa * 4.0f; len += 4.0f;
                    if (blocked(game, rx, ry)) break;
                    if (!hit_pl && !game->debug_map_active && pl &&
                        hypotf(pl->x - rx, pl->y - ry) < (is_lightning ? 12.0f : 10.0f)) {
                        /* EnemyLaser/Create_0.gml:3 dmg=1; EnemyLightning/Create_0.gml:2 dmg=2. */
                        (void)nt_game_damage_player(game, is_lightning ? 2.0f : 1.0f, ang);
                        hit_pl = true;
                    }
                }
                {
                    NtGameShell *fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    memset(fx, 0, sizeof(*fx));
                    fx->x = entity->x; fx->y = entity->y;
                    fx->vx = len; fx->vy = 0.0f;
                    fx->rotation = ang;
                    fx->life_frames = 6u; /* Laser/Step_0.gml:4-8 (1.25 / 0.25 = 5-6 ticks) */
                    fx->bullet_hit = is_lightning ? 9u : 8u;
                }
                --enemy->ammo;
                enemy->alarm2_ticks = 5u;
                if (!enemy->ammo) {
                    enemy->fire_ticks = 0u; enemy->aiming = 0u;
                    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 50.0f, 65.0f); /* Laser/LightningCrystal reload pause */
                }
            } else {
                enemy->fire_ticks = 0u;
                enemy->aiming = 0u;
            }
        } else if (strcmp(name, "SnowBot") == 0) {
            /* SnowBot/Alarm_1.gml:7-14: slide/charge uses spr_fire while walk_ticks > 0. */
            if (enemy->walk_ticks == 0u) {
                enemy->fire_ticks = 0u;
                enemy->melee_damage = 0.0f;
            }
        } else if (strcmp(name, "Turtle") == 0) {
            enemy->fire_ticks = 0u;
            enemy->melee_damage = 0.0f; /* Turtle/Other_10.gml:8: meleedamage=0 when not spinning */
        } else if (strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0) {
            /* Keep enemy->aiming (justfired) intact until Alarm_1 consumes it (Guardian/Alarm_1.gml:4-8)! */
            enemy->fire_ticks = 0u;
        } else if (strcmp(name, "SnowBotCar") == 0 ||
            strcmp(name, "ExploGuardian") == 0 || strcmp(name, "FireBaller") == 0 ||
            strcmp(name, "SuperFireBaller") == 0 || strcmp(name, "SnowTank") == 0 ||
            strcmp(name, "Crab") == 0 || strcmp(name, "Wolf") == 0) {
            enemy->fire_ticks = 0u;
            enemy->aiming = 0u;
        }
    }
    if (enemy->aiming && strcmp(name, "Sniper") == 0) {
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
    if (!enemy->alarm_ticks) {
        if (is_mimic_name(name)) {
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
        } else if (strcmp(name, "Bandit") == 0) {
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
        } else if (strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0) {
            const bool gold = strcmp(name, "GoldScorpion") == 0;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 40.0f);
            if (visible && distance <= 210.0f && nt_rng_next(&game->rng) % 2u == 0u) {
                enemy->gun_angle = target_angle;
                enemy->ammo = gold ? 20u : 10u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 1u;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 35.0f);
            }
            if (visible) {
                enemy->wander_angle = distance < 64.0f ? target_angle + 180.0f :
                    target_angle + 180.0f + rng_range(&game->rng, -60.0f, 60.0f);
                enemy->walk_ticks = (uint16_t)(distance < 64.0f ? 40u : 10u);
            } else {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
            }
        } else if (strcmp(name, "Sniper") == 0) {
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
        } else if (strcmp(name, "JungleFly") == 0) {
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
        } else if (strcmp(name, "MeleeBandit") == 0) {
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
        } else if (strcmp(name, "BigMaggot") == 0) {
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
        } else if (strcmp(name, "MaggotSpawn") == 0) {
            enemy->alarm_ticks = 1u;
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_MELEE) {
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
        } else if (strcmp(name, "SnowBotCar") == 0) {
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
        } else if (strcmp(name, "SuperFrog") == 0) {
            /* SuperFrog/Alarm_1.gml: walks toward target leaving ToxicGas (Alarm_2 shoots every 3 ticks). */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 18.0f, 28.0f);
            if (visible) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -25.0f, 25.0f);
                enemy->walk_ticks = 22u;
                {
                    NtGameShell *gas = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    const float ga = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                    const float gs = rng_range(&game->rng, 0.2f, 1.5f);
                    memset(gas, 0, sizeof(*gas));
                    gas->x = entity->x; gas->y = entity->y;
                    gas->vx = cosf(ga) * gs; gas->vy = -sinf(ga) * gs;
                    gas->rotation = rng_range(&game->rng, 0.0f, 360.0f);
                    gas->life_frames = 75u;
                    gas->bullet_hit = 10u; /* ToxicGas */
                }
            }
        } else if (strcmp(name, "FrogEgg") == 0) {
            /* FrogEgg/Alarm_1.gml:6: stationary egg hatches into Exploder after ~120 ticks! */
            enemy->alarm_ticks = 60u;
            ++enemy->rage;
            if (enemy->rage >= 2u && game->enemy_pool.live < (game->debug_map_active ? 8u : 48u)) {
                const NtEnemyData *ex = enemy_data_named("Exploder");
                if (ex) {
                    enemy->source = ex;
                    entity->hp = (int16_t)ex->max_hp;
                    enemy->max_hp = ex->max_hp;
                    enemy->rage = 0u;
                }
            }
        } else if (strcmp(name, "Turtle") == 0) {
            /* Turtle/Alarm_1.gml + Other_10.gml: spinning shell charge (sprTurtleFire, walk=50, spd 5, melee 4). */
            enemy->alarm_ticks = 55u;
            enemy->melee_damage = 0.0f;
            enemy->fire_ticks = 0u;
            if (visible && distance < 320.0f && nt_rng_next(&game->rng) % 3u < 2u) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -30.0f, 30.0f);
                enemy->walk_ticks = 50u;
                enemy->fire_ticks = 50u;
                enemy->alarm2_ticks = 50u; /* Hold sprTurtleFire for the full 50-tick spin! */
                enemy->melee_damage = 4.0f;
            } else {
                enemy->wander_angle = visible ? target_angle + rng_range(&game->rng, -40.0f, 40.0f) :
                    rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = 20u;
            }
        } else if (strcmp(name, "PopoFreak") == 0) {
            /* PopoFreak/Alarm_1.gml: 8-shot wild twin IDPDBullet spray + aggressive pursuit. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 25.0f, 40.0f);
            if (visible) {
                enemy->gun_angle = target_angle;
                if (!enemy->ammo && nt_rng_next(&game->rng) % 2u == 0u) {
                    enemy->ammo = 8u;
                    enemy->fire_ticks = 1u;
                    enemy->alarm2_ticks = 2u;
                    enemy->alarm_ticks = 55u; /* GML PopoFreak pause between sprays. */
                }
                enemy->wander_angle = target_angle + rng_range(&game->rng, -25.0f, 25.0f);
                enemy->walk_ticks = 20u;
            } else {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = 15u;
            }
        } else if (strcmp(name, "SnowBot") == 0) {
            /* SnowBot/Alarm_1.gml:1-31: charge attack with sprSnowBotFire (spr_fire), melee 4, walk 40. */
            enemy->alarm_ticks = 40u;
            enemy->melee_damage = 0.0f;
            enemy->fire_ticks = 0u;
            if (visible && distance < 140.0f &&
                nt_rng_next(&game->rng) % (game->debug_map_active ? 2u : 4u) == 0u) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -15.0f, 15.0f);
                enemy->walk_ticks = 40u;
                enemy->fire_ticks = 40u;
                enemy->melee_damage = 4.0f;
                enemy->alarm_ticks = 40u;
            } else if (visible) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -30.0f, 30.0f);
                enemy->walk_ticks = 25u;
            } else {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = 20u;
            }
        } else if (strcmp(name, "Jock") == 0) {
            /* Jock/Alarm_1.gml:1-40 + Create_0.gml:22 (ammo=5): fires JockRocket (spd 2 -> accel 0.3 -> max 5). */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
            enemy->fire_ticks = 0u; /* Jock/Alarm_1.gml:3-4: return to spr_idle after fire */
            if (visible) {
                enemy->gun_angle = target_angle;
                if (distance > (game->debug_map_active ? 64.0f : 96.0f)) {
                    const uint32_t den = enemy->ammo < 8u ? (8u - enemy->ammo) : 1u;
                    if (enemy->ammo > 0u && nt_rng_bounded(&game->rng, den) == 0u) {
                        enemy->ammo--;
                        enemy->fire_ticks = 1u;
                        enemy->alarm_ticks = 8u;
                        (void)spawn_enemy_projectile(game, entity->x, entity->y,
                            target_angle, /* Jock/Alarm_1.gml:18: exact gunangle */
                            2.0f, 4.0f, 4.0f, 12u);
                    } else if (nt_rng_bounded(&game->rng, 3u) < 2u) {
                        enemy->wander_angle = target_angle + rng_range(&game->rng, -40.0f, 40.0f);
                        enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
                    }
                } else {
                    enemy->wander_angle = target_angle + rng_range(&game->rng, -5.0f, 5.0f);
                    enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f);
                }
            } else if (nt_rng_bounded(&game->rng, 4u) == 0u) {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
            }
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_CHARGER ||
            enemy->source->behavior_family == NT_ENEMY_FAMILY_EXPLODER) {
            /* Rat/FastRat/Freak/RhinoFreak/SnowBot/Spider/InvSpider/DogGuardian/Exploder/ExploFreak. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 15.0f, 30.0f);
            if (visible) {
                if (strcmp(name, "ExploFreak") == 0 && distance < 28.0f) {
                    /* ExploFreak detonates on close approach, triggering Explosion in Destroy. */
                    (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f);
                    return;
                }
                enemy->wander_angle = target_angle + rng_range(&game->rng, -15.0f, 15.0f);
                enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 15.0f, 25.0f);
                if (strcmp(name, "ExploGuardian") == 0 && !enemy->rage &&
                    (distance <= 96.0f || game->debug_map_active) &&
                    nt_rng_next(&game->rng) % 3u == 0u) {
                    /* ExploGuardian/Alarm_1.gml:10-16: charge when <=90 px -> 60-tick charge. */
                    enemy->rage = 1u;
                    enemy->fire_ticks = 1u;
                    enemy->alarm2_ticks = 60u;
                    enemy->alarm_ticks = 85u;
                    enemy->walk_ticks = 0u;
                } else if (strcmp(name, "DogGuardian") == 0 && !enemy->rage &&
                    distance < 160.0f && nt_rng_next(&game->rng) % 3u < 2u) {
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
        } else if (strcmp(name, "Inspector") == 0) {
            /* Inspector/Alarm_1.gml:376-403: PopoSlug (speed 16, dmg 5) or telekinesis pull. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 35.0f);
            enemy->aiming = 0u;
            if (visible) {
                enemy->gun_angle = target_angle;
                if (nt_rng_next(&game->rng) % 3u == 0u) {
                    enemy->aiming = 1u; /* telekinesis pull active in Other_10 */
                } else if (nt_rng_next(&game->rng) % 2u == 0u) {
                    (void)spawn_enemy_projectile(game, entity->x, entity->y,
                        target_angle + rng_range(&game->rng, -6.0f, 6.0f),
                        16.0f, 5.0f, 4.0f, 10u);
                    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
                } else {
                    enemy->wander_angle = target_angle + rng_range(&game->rng, -70.0f, 70.0f);
                    enemy->walk_ticks = 15u;
                }
            }
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_SHOTGUNNER) {
            /* Gator, BuffGator, Molesarge, JungleBandit. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 25.0f, 40.0f);
            if (visible) {
                enemy->gun_angle = target_angle;
                if (strcmp(name, "BuffGator") == 0 && distance <= 220.0f &&
                    !enemy->fire_ticks && nt_rng_next(&game->rng) % 3u == 0u) {
                    /* BuffGator: 15-tick HitWarning -> 1 EnemyFlak. */
                    enemy->fire_ticks = 1u;
                    enemy->ammo = 1u;
                    enemy->alarm2_ticks = 15u;
                    enemy->alarm_ticks = 45u;
                } else if (strcmp(name, "Gator") == 0 && distance <= 200.0f &&
                    !enemy->fire_ticks && nt_rng_next(&game->rng) % 3u == 0u) {
                    /* Gator: 10-tick HitWarning -> 6 EnemyBullet3 (+-25 deg, spd 10..14). */
                    enemy->fire_ticks = 1u;
                    enemy->ammo = 1u;
                    enemy->alarm2_ticks = 10u;
                    enemy->alarm_ticks = 40u;
                } else if (strcmp(name, "JungleBandit") == 0 && !enemy->ammo &&
                    (distance <= 96.0f || game->debug_map_active) && nt_rng_next(&game->rng) % 2u == 0u) {
                    /* JungleBandit/Alarm_1.gml:7-12: dist<=96, 6-round EnemyBullet3 burst, alarm2=1. */
                    enemy->ammo = 6u;
                    enemy->fire_ticks = 1u;
                    enemy->alarm2_ticks = 1u;
                    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f);
                } else if (strcmp(name, "Molesarge") == 0 && distance <= 160.0f &&
                    nt_rng_bounded(&game->rng, 3u) == 0u) {
                    /* Molesarge/Alarm_1.gml:6-49: recoils backward (spd 3) + 5 EnemyBullet3 (0, +-15, +-30 deg, spd 10..12). */
                    static const float ms_off[5] = { 0.0f, -15.0f, 15.0f, -30.0f, 30.0f };
                    const float base_ang = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
                    unsigned p_i;
                    for (p_i = 0; p_i < 5u; ++p_i)
                        (void)spawn_enemy_projectile(game, entity->x, entity->y,
                            base_ang + ms_off[p_i],
                            rng_range(&game->rng, 10.0f, 12.0f), 1.0f, 3.0f, 8u);
                    entity->vx -= cosf(base_ang * NT_PI / 180.0f) * 3.0f;
                    entity->vy += sinf(base_ang * NT_PI / 180.0f) * 3.0f;
                    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 35.0f);
                } else {
                    enemy->wander_angle = target_angle + rng_range(&game->rng, -70.0f, 70.0f);
                    enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 15.0f, 25.0f);
                }
            } else {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = 12u;
            }
        } else if (strcmp(name, "RatkingRage") == 0) {
            /* RatkingRage/Alarm_1.gml:321-336: charges at speed 6, melee 4, bursts on death. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 40.0f);
            if (visible) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -10.0f, 10.0f);
                enemy->walk_ticks = 45u;
                enemy->melee_damage = 4.0f;
            }
        } else if (strcmp(name, "Ratking") == 0) {
            /* Ratking/Alarm_1.gml:213-240: vomits 3-5 FastRats via Alarm_2! */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 40.0f);
            if (visible) {
                enemy->gun_angle = target_angle;
                if (!enemy->ammo && nt_rng_next(&game->rng) % 2u == 0u) {
                    enemy->ammo = (uint16_t)(3u + nt_rng_bounded(&game->rng, 3u));
                    enemy->fire_ticks = 1u;
                    enemy->alarm2_ticks = 1u;
                    enemy->alarm_ticks = 40u;
                }
                enemy->wander_angle = target_angle + 180.0f + rng_range(&game->rng, -40.0f, 40.0f);
                enemy->walk_ticks = 20u;
            }
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_SPAWNER) {
            /* Necromancer/Alarm_1.gml:14-42 + ReviveCircle/Create_0..Alarm_0.gml:
               spawns 30-tick ReviveCircle (sprNecroReviveArea) over nearest Corpse
               (or near Necromancer in Debug Map), reviving into a Freak when timer expires. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 50.0f);
            if (visible) {
                size_t ci, best = NT_GAME_CORPSE_CAPACITY;
                float best_d = 1e9f;
                enemy->gun_angle = target_angle;
                for (ci = 0; ci < NT_GAME_CORPSE_CAPACITY; ++ci) {
                    if (!game->corpse_storage[ci].active) continue;
                    const float d = hypotf(game->corpse_storage[ci].x - entity->x,
                        game->corpse_storage[ci].y - entity->y);
                    if (d < best_d) { best_d = d; best = ci; }
                }
                if ((best < NT_GAME_CORPSE_CAPACITY || game->debug_map_active) &&
                    game->enemy_pool.live < (game->debug_map_active ? 8u : 48u) &&
                    nt_rng_next(&game->rng) % 2u == 0u) {
                    NtGameShell *rc = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    const float rx = best < NT_GAME_CORPSE_CAPACITY ?
                        game->corpse_storage[best].x : entity->x + (float)enemy->facing * 18.0f;
                    const float ry = best < NT_GAME_CORPSE_CAPACITY ?
                        game->corpse_storage[best].y : entity->y;
                    memset(rc, 0, sizeof(*rc));
                    rc->x = rx; rc->y = ry;
                    rc->life_frames = 30u; /* ReviveCircle/Create_0.gml:1 */
                    rc->bullet_hit = 7u;
                    enemy->gun_angle = atan2f(-(ry - entity->y), rx - entity->x) * 180.0f / NT_PI;
                }
                enemy->wander_angle = target_angle + 180.0f + rng_range(&game->rng, -30.0f, 30.0f);
                enemy->walk_ticks = 20u;
            }
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_CRYSTAL) {
            /* LaserCrystal, InvLaserCrystal, LightningCrystal, Guardian, CrownGuardian. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 55.0f, 85.0f);
            if (strcmp(name, "InvLaserCrystal") == 0) {
                /* InvLaserCrystal/Alarm_1.gml:27: if !irandom(4) && !alarm[3] alarm[3] = 45. */
                if (enemy->walk_ticks == 0u && nt_rng_bounded(&game->rng, 5u) == 0u)
                    enemy->walk_ticks = 45u;
            }
            if ((strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0) &&
                !enemy->rage && nt_rng_next(&game->rng) % 3u == 0u) {
                /* Guardian/CrownGuardian: play sprGuardianDisappear (TELL, 18 ticks) then teleport! */
                enemy->rage = 1u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 18u;
                enemy->walk_ticks = 0u;
                enemy->alarm_ticks = 45u;
            } else if (visible) {
                if (strcmp(name, "Guardian") == 0) {
                    /* Guardian/Alarm_1.gml:3-34: justfired guard + 3 GuardianBullets (spd 1, 2, 2). */
                    if (!enemy->aiming) {
                        const float gx = entity->x + (float)enemy->facing * 16.0f;
                        (void)spawn_enemy_projectile(game, gx, entity->y, target_angle, 1.0f, 5.0f, 3.0f, 14u);
                        (void)spawn_enemy_projectile(game, gx, entity->y, target_angle - 40.0f, 2.0f, 5.0f, 3.0f, 14u);
                        (void)spawn_enemy_projectile(game, gx, entity->y, target_angle + 40.0f, 2.0f, 5.0f, 3.0f, 14u);
                        enemy->aiming = 1u; /* justfired = 1 */
                        enemy->fire_ticks = 12u;
                        enemy->alarm2_ticks = 12u;
                        enemy->alarm_ticks = 12u;
                    } else {
                        enemy->aiming = 0u;
                        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 65.0f); /* Guardian/Alarm_1.gml:3,7 */
                    }
                } else if (strcmp(name, "CrownGuardian") == 0) {
                    /* CrownGuardian/Alarm_1.gml:3-27: justfired guard + BigGuardianBullet at (x, y). */
                    if (!enemy->aiming) {
                        (void)spawn_enemy_projectile(game, entity->x, entity->y,
                            target_angle + rng_range(&game->rng, -4.0f, 4.0f),
                            8.0f, 12.0f, 4.0f, 21u);
                        enemy->aiming = 1u; /* justfired = 1 */
                        enemy->fire_ticks = 12u;
                        enemy->alarm2_ticks = 12u;
                        enemy->alarm_ticks = 12u;
                    } else {
                        enemy->aiming = 0u;
                        enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 65.0f); /* CrownGuardian/Alarm_1.gml:3,7 */
                    }
                } else if (!enemy->ammo) {
                    const bool is_lightning = strcmp(name, "LightningCrystal") == 0;
                    enemy->gun_angle = target_angle;
                    enemy->ammo = 4u;
                    enemy->fire_ticks = 1u;
                    enemy->aiming = 1u;
                    /* LaserCrystal/InvLaserCrystal Alarm_1.gml:7 -> alarm2=30; LightningCrystal -> 20. */
                    enemy->alarm2_ticks = is_lightning ? 20u : 30u;
                    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 90.0f, 100.0f);
                }
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = 12u;
            } else {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = 10u;
            }
        } else if (strcmp(name, "GoldSnowTank") == 0) {
            /* GoldSnowTank/Alarm_1.gml: laser sight + JockRocket + 16 twin EnemyBullet4. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 15.0f, 20.0f);
            if (visible && !enemy->ammo && (distance > 64.0f || game->debug_map_active)) {
                enemy->gun_angle = target_angle;
                enemy->aiming = 1u;
                enemy->fire_ticks = 1u;
                enemy->ammo = 16u;
                enemy->alarm2_ticks = 10u;
                enemy->alarm_ticks = 50u;
            }
            enemy->wander_angle = target_angle + rng_range(&game->rng, -70.0f, 70.0f);
            enemy->walk_ticks = 15u;
        } else if (strcmp(name, "Salamander") == 0) {
            /* Salamander/Alarm_1.gml:1-30: 50% flame burst (ammo=45, alarm2=5 charge), 50% walk 40-50 ticks! */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
            enemy->walk_ticks = 0u;
            if (visible && !enemy->ammo && nt_rng_bounded(&game->rng, 2u) == 0u) {
                enemy->gun_angle = target_angle + rng_range(&game->rng, -20.0f, 20.0f);
                enemy->ammo = 45u;
                enemy->fire_ticks = 1u; /* Arm Alarm_2 gate (line 633) */
                enemy->alarm2_ticks = 5u; /* 5-tick pre-fire charge */
                enemy->alarm_ticks = 60u;
            } else if (!enemy->ammo && nt_rng_bounded(&game->rng, 20u) == 0u) {
                enemy->gun_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->ammo = 45u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 5u;
                enemy->alarm_ticks = 60u;
            } else if (visible) {
                enemy->wander_angle = target_angle + rng_range(&game->rng, -50.0f, 50.0f);
                enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 40.0f, 50.0f);
                enemy->alarm_ticks += 40u;
            } else if (nt_rng_bounded(&game->rng, 4u) == 0u) {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
                enemy->alarm_ticks = (uint16_t)(enemy->walk_ticks + rng_range(&game->rng, 10.0f, 40.0f));
            }
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_HEAVY) {
            /* SnowTank, FireBaller, SuperFireBaller. */
            if (strcmp(name, "SnowTank") == 0) {
                /* SnowTank/Alarm_1.gml: laser sight + 16 twin sinusoidal EnemyBullet4. */
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 25.0f, 35.0f);
                if (visible && !enemy->ammo && (distance > 64.0f || game->debug_map_active)) {
                    enemy->gun_angle = target_angle;
                    enemy->aiming = 1u;
                    enemy->fire_ticks = 1u;
                    enemy->ammo = 16u;
                    enemy->alarm2_ticks = 40u; /* SnowTank/Alarm_1.gml:13 */
                    enemy->alarm_ticks = 65u;
                }
                enemy->wander_angle = target_angle + rng_range(&game->rng, -45.0f, 45.0f);
                enemy->walk_ticks = 18u;
            } else if (strcmp(name, "SuperFireBaller") == 0) {
                /* SuperFireBaller/Alarm_1.gml:1-28 + Other_10.gml:1-6:
                   Note: nt-recreated-public line 13 has inverted `random(5) >= 4` (80% every 8 ticks);
                   using 1/3 fire chance + 20..30 tick reload pause (spr_fire held 8 ticks) & continuous glide. */
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 30.0f);
                enemy->fire_ticks = 0u;
                if (visible && nt_rng_bounded(&game->rng, 3u) == 0u) {
                    float spd;
                    for (spd = 3.0f; spd <= 5.0f; spd += 1.0f)
                        (void)spawn_enemy_projectile(game, entity->x, entity->y,
                            target_angle + rng_range(&game->rng, -6.0f, 6.0f),
                            spd, 3.0f, 3.0f, 13u); /* Fireball inherits EnemyBullet1: damage = 3 */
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
            } else {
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
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_TURRET) {
            /* Turret/Alarm_1.gml:1-10: alarm 50..60, LOS + <160px + random(4)<3 -> ammo=10, alarm2=10. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 50.0f, 60.0f);
            if (visible && !enemy->ammo && (distance < 160.0f || game->debug_map_active) &&
                nt_rng_next(&game->rng) % 4u < 3u) {
                enemy->gun_angle = target_angle + rng_range(&game->rng, -5.0f, 5.0f);
                enemy->ammo = 10u;
                enemy->alarm2_ticks = 10u; /* Turret/Alarm_1.gml:6 */
                enemy->alarm_ticks = 75u;
            }
        } else if (strcmp(name, "Shielder") == 0 || strcmp(name, "EliteShielder") == 0) {
            /* Shielder/EliteShielder: rapid burst + shield activation (+ teleport FX for EliteShielder). */
            const bool elite = strcmp(name, "EliteShielder") == 0;
            if (enemy->rage) {
                /* Shield just finished! EliteShielder teleports with visible portal FX. */
                enemy->rage = 0u;
                if (elite && player) {
                    unsigned tries;
                    const float old_x = entity->x, old_y = entity->y;
                    for (tries = 0; tries < 8u; ++tries) {
                        const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                        const float dist = rng_range(&game->rng, 32.0f, 96.0f);
                        const float tx = player->x + cosf(dir) * dist;
                        const float ty = player->y - sinf(dir) * dist;
                        if (!enemy_blocked(game, enemy, tx, ty)) {
                            NtGameShell *p1 = (NtGameShell *)nt_ring_push(&game->decor_ring);
                            NtGameShell *p2 = (NtGameShell *)nt_ring_push(&game->decor_ring);
                            if (p1) { memset(p1, 0, sizeof(*p1)); p1->x = old_x; p1->y = old_y; p1->life_frames = 16u; p1->bullet_hit = 13u; }
                            if (p2) { memset(p2, 0, sizeof(*p2)); p2->x = tx; p2->y = ty; p2->life_frames = 16u; p2->bullet_hit = 13u; }
                            entity->x = tx; entity->y = ty;
                            break;
                        }
                    }
                }
            }
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 18.0f, 25.0f);
            if (visible) {
                enemy->gun_angle = target_angle;
                if (!enemy->ammo && (game->debug_map_active || distance <= (elite ? 150.0f : 250.0f)) &&
                    nt_rng_next(&game->rng) % 2u == 0u) {
                    enemy->ammo = elite ? 6u : 8u;
                    enemy->fire_ticks = 1u;
                    enemy->alarm2_ticks = elite ? 5u : 2u; /* EliteShielder/Alarm_1.gml:10, Shielder:14 */
                    enemy->alarm_ticks = elite ? 35u : 50u;
                } else if (nt_rng_next(&game->rng) % 2u == 0u) {
                    /* Activate PopoShield / EliteShield (EliteShielder/Alarm_1.gml:19 alarm1=85). */
                    enemy->rage = 1u;
                    enemy->image_index = 0.0f;
                    enemy->walk_ticks = 0u;
                    enemy->alarm_ticks = elite ? 85u : 65u;
                } else {
                    enemy->wander_angle = target_angle + rng_range(&game->rng, -45.0f, 45.0f);
                    enemy->walk_ticks = 15u;
                }
            }
        } else if (strcmp(name, "EliteGrunt") == 0) {
            /* EliteGrunt/Alarm_1..2 + Step_0: jetpack roll (spd 7, rotated) + PopoRocket + 4-shot burst. */
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 35.0f);
            if (visible && !enemy->roll_ticks) {
                enemy->gun_angle = target_angle;
                if (nt_rng_next(&game->rng) % (game->debug_map_active ? 2u : 3u) == 0u) {
                    enemy->wander_angle = target_angle + (distance > 150.0f ?
                        rng_range(&game->rng, -30.0f, 30.0f) :
                        rng_range(&game->rng, 70.0f, 130.0f) * (nt_rng_next(&game->rng) % 2u ? 1.0f : -1.0f));
                    enemy->roll_ticks = 22u;
                    enemy->alarm_ticks = 26u;
                } else if (!enemy->ammo && nt_rng_next(&game->rng) % 3u == 0u) {
                    if (nt_rng_next(&game->rng) % 3u == 0u) {
                        /* EliteGrunt/Alarm_1.gml:60-63: fires IDPDRocket (sprPopoRocket, hostile=23, spd 10->12). */
                        (void)spawn_enemy_projectile(game, entity->x, entity->y,
                            target_angle + rng_range(&game->rng, -10.0f, 10.0f),
                            10.0f, 4.0f, 4.0f, 23u);
                    } else {
                        enemy->ammo = 3u; /* EliteGrunt/Alarm_1.gml:32: 3-round burst */
                        enemy->fire_ticks = 1u;
                        enemy->alarm2_ticks = 1u;
                    }
                } else {
                    enemy->wander_angle = target_angle + rng_range(&game->rng, -35.0f, 35.0f);
                    enemy->walk_ticks = 18u;
                }
            }
        } else if (enemy->source->behavior_family == NT_ENEMY_FAMILY_BANDIT) {
            /* Raven (always 3-round burst), Wolf (lunge+3 shots), Crab (twin spray), Molefish, Grunt. */
            const bool is_popo = strcmp(name, "Grunt") == 0;
            const bool is_raven = strcmp(name, "Raven") == 0;
            const bool is_wolf = strcmp(name, "Wolf") == 0;
            const bool is_crab = strcmp(name, "Crab") == 0;
            const bool is_molefish = strcmp(name, "Molefish") == 0;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 35.0f);
            if (visible) {
                enemy->gun_angle = target_angle;
                if (is_wolf && !enemy->fire_ticks && nt_rng_next(&game->rng) % 2u == 0u) {
                    /* Wolf: lunge with spr_fire (spd 5) -> fires 3 EnemyBullet1 (0, +-20 deg). */
                    enemy->wander_angle = target_angle;
                    enemy->walk_ticks = 12u;
                    enemy->fire_ticks = 12u;
                    enemy->alarm2_ticks = 10u;
                    enemy->alarm_ticks = 30u;
                } else if (is_crab && !enemy->ammo && nt_rng_next(&game->rng) % 2u == 0u) {
                    /* Crab: 8-tick twin spray of EnemyBullet2 (+-20 deg, spd 5..7) + pause. */
                    enemy->ammo = 8u;
                    enemy->fire_ticks = 1u;
                    enemy->alarm2_ticks = 2u;
                    enemy->alarm_ticks = 55u;
                } else if (is_molefish && nt_rng_bounded(&game->rng, 4u) == 0u) {
                    /* Molefish/Alarm_1.gml:7-15: 1/4 chance fires EnemyBullet1 (+-2 deg, spd 4). */
                    (void)spawn_enemy_projectile(game, entity->x, entity->y,
                        target_angle + rng_range(&game->rng, -2.0f, 2.0f),
                        4.0f, 3.0f, 3.0f, 3u);
                    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 20.0f, 25.0f);
                } else if (is_popo && !enemy->roll_ticks &&
                    nt_rng_next(&game->rng) % (game->debug_map_active ? 3u : 5u) == 0u) {
                    /* Grunt/Alarm_1.gml:5-12, Other_10.gml:21-30: 720-deg combat roll at speed 5! */
                    enemy->wander_angle = target_angle +
                        (distance > 150.0f ? rng_range(&game->rng, -30.0f, 30.0f) :
                            rng_range(&game->rng, 70.0f, 130.0f) * (nt_rng_next(&game->rng) % 2u ? 1.0f : -1.0f));
                    enemy->roll_ticks = 18u;
                    enemy->body_angle = 0.0f;
                    enemy->alarm_ticks = 22u;
                } else if (is_raven && !enemy->ammo && nt_rng_next(&game->rng) % 4u == 0u) {
                    /* scripts/scrRavenLift/scrRavenLift.gml:1-43: lift off & fly to valid floor! */
                    unsigned tries;
                    for (tries = 0; tries < 8u; ++tries) {
                        const float ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                        const float dist = rng_range(&game->rng, 48.0f, 128.0f);
                        const float tx = entity->x + cosf(ang) * dist;
                        const float ty = entity->y - sinf(ang) * dist;
                        if (!enemy_blocked(game, enemy, tx, ty)) {
                            enemy->target_x = tx;
                            enemy->target_y = ty;
                            enemy->flight_z = 0.0f;
                            enemy->flight_phase = 1u;
                            break;
                        }
                    }
                } else if (is_raven && !enemy->ammo && distance > 64.0f) {
                    /* Raven/Alarm_1.gml:6-11: ALWAYS fires in a 3-round burst + reload pause. */
                    enemy->ammo = 3u;
                    enemy->fire_ticks = 1u;
                    enemy->alarm2_ticks = 1u;
                    enemy->alarm_ticks = 45u;
                } else if (is_popo && !enemy->ammo && distance > 48.0f && nt_rng_next(&game->rng) % 2u == 0u) {
                    /* Grunt: 3-round IDPDBullet burst (+-3 deg, spd 8, alarm2=4) or PopoNade (+-10 deg, spd 10). */
                    if (nt_rng_bounded(&game->rng, 5u) == 0u) {
                        (void)spawn_enemy_projectile(game, entity->x, entity->y,
                            target_angle + rng_range(&game->rng, -10.0f, 10.0f),
                            10.0f, 0.0f, 0.0f, 19u);
                    } else {
                        enemy->ammo = 3u;
                        enemy->fire_ticks = 1u;
                        enemy->alarm2_ticks = 2u;
                    }
                    enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 45.0f);
                } else {
                    enemy->wander_angle = (distance > 48.0f ? target_angle : target_angle + 180.0f) +
                        rng_range(&game->rng, -50.0f, 50.0f);
                    enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 12.0f, 22.0f);
                }
            } else if (nt_rng_next(&game->rng) % 3u == 0u) {
                enemy->wander_angle = rng_range(&game->rng, 0.0f, 360.0f);
                enemy->walk_ticks = 15u;
            }
        }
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
            if (pl && hypotf(entity->x - pl->x, entity->y - pl->y) < 240.0f &&
                hypotf(entity->x - pl->x, entity->y - pl->y) > 8.0f) {
                const float pdir = atan2f(-(entity->y - pl->y), entity->x - pl->x);
                const float px = pl->x + cosf(pdir), py = pl->y - sinf(pdir);
                if (!blocked(game, px, pl->y)) pl->x = px;
                if (!blocked(game, pl->x, py)) pl->y = py;
            }
        }
        /* Deflect/pull nearby player projectiles within 96 px (Inspector/Other_10.gml). */
        for (pi = 0; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
            NtGameProjectile *pr;
            float dist_p;
            if (!game->projectile_used[pi]) continue;
            pr = &game->projectile_storage[pi];
            if (pr->hostile || pr->slash || pr->area_effect) continue;
            dist_p = hypotf(pr->x - entity->x, pr->y - entity->y);
            if (dist_p > 4.0f && dist_p <= 96.0f) {
                const float bdir = atan2f(-(pr->y - entity->y), pr->x - entity->x);
                pr->vx += cosf(bdir) * 1.4f;
                pr->vy -= sinf(bdir) * 1.4f;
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
    if (enemy->walk_ticks) {
        if (strcmp(name, "Bandit") == 0 || strcmp(name, "Sniper") == 0 ||
            is_mimic_name(name)) acceleration = 0.8f;
        else if (strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0 ||
            strcmp(name, "MeleeBandit") == 0 ||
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
    if (strcmp(name, "Bandit") == 0) maximum_speed = 3.0f; /* Bandit/Other_10.gml:3-7 */
    else if (strcmp(name, "Scorpion") == 0) maximum_speed = 4.0f; /* Scorpion/Other_10.gml */
    else if (strcmp(name, "Sniper") == 0) maximum_speed = 1.5f; /* Sniper/Other_10.gml:12 */
    else if (strcmp(name, "JungleFly") == 0) { maximum_speed = 2.0f + enemy->rage * 2.0f; minimum_speed = 1.0f; }
    else if (strcmp(name, "MeleeBandit") == 0) maximum_speed = 3.0f;
    else if (strcmp(name, "BigMaggot") == 0) { maximum_speed = 1.0f + enemy->rage * 2.0f; minimum_speed = 0.5f; }
    else if (strcmp(name, "GoldScorpion") == 0) { maximum_speed = 3.0f; minimum_speed = enemy->ammo ? 0.0f : 1.0f; }
    else if (strcmp(name, "MaggotSpawn") == 0 || strcmp(name, "FrogEgg") == 0 ||
        enemy->source->behavior_family == NT_ENEMY_FAMILY_TURRET ||
        enemy->source->behavior_family == NT_ENEMY_FAMILY_PROP) maximum_speed = 0.0f;
    else if (strcmp(name, "SnowBot") == 0) maximum_speed = enemy->fire_ticks ? 8.0f : 3.0f; /* SnowBot/Other_10.gml:11-12 */
    else if (strcmp(name, "DogGuardian") == 0) maximum_speed = (enemy->rage == 2u) ? 8.0f : 2.0f; /* DogGuardian/Other_10.gml:15,24 */
    else if (strcmp(name, "Grunt") == 0) maximum_speed = enemy->roll_ticks ? 5.0f : 3.0f;
    else if (strcmp(name, "Turtle") == 0) maximum_speed = enemy->fire_ticks ? 5.0f : 2.0f;
    else if (strcmp(name, "Ratking") == 0) maximum_speed = 2.0f;
    else if (strcmp(name, "EliteGrunt") == 0) maximum_speed = enemy->roll_ticks ? 7.0f : 3.0f;
    else if (strcmp(name, "SuperFrog") == 0) maximum_speed = 2.5f; /* SuperFrog/Other_10.gml:12 */
    else if (strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0)
        maximum_speed = enemy->rage == 1u ? 0.0f : 0.6f; /* Guardian/Step_0.gml:4,10 */
    else if (strcmp(name, "ExploGuardian") == 0)
        maximum_speed = enemy->rage == 1u ? 0.0f : 2.5f; /* ExploGuardian/Other_10.gml:24,27 */
    else if (is_mimic_name(name)) maximum_speed = enemy->rage ? 2.0f : 0.0f; /* Mimic/Other_10.gml:10 */
    else maximum_speed = enemy->source->max_speed > 0.0f ? enemy->source->max_speed : 3.0f;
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
        if (hit_wall && strcmp(name, "RatkingRage") == 0 && enemy->walk_ticks > 0u)
            clear_walls_radius(game, entity->x, entity->y, 24.0f); /* RatkingRage/Collision_Wall.gml:4 */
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

static void enemy_update(NtEntityWorld *world, NtEntityHandle handle, void *context)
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
        /* Runtime culling radii are platform tuning, not claimed as GML data. */
        enemy->cull_state = game->debug_map_active ? (uint8_t)NT_CULL_ACTIVE :
            (uint8_t)nt_cull_classify(dx, dy, 256u * 256u, 448u * 448u);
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
    if (speed > 2.0f && speed > 0.0f) {
        entity->vx *= 2.0f / speed; entity->vy *= 2.0f / speed;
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

static void enemy_draw(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    DrawDispatch *dispatch = (DrawDispatch *)context;
    const NtEntity *entity = nt_entity_get_const(world, handle);
    const NtGameEnemy *enemy = enemy_from_entity_const(dispatch ? dispatch->game : NULL, entity);
    NtGameDrawState state;
    if (!dispatch || !dispatch->draw || !entity || !enemy ||
        enemy->cull_state != NT_CULL_ACTIVE) return;
    state = (NtGameDrawState)enemy->animation_state;
    if (enemy->flight_phase > 0u && enemy->source && strcmp(enemy->source->name, "Raven") == 0) {
        const char *fspr = enemy->flight_phase == 1u ? "sprRavenLift" :
            (enemy->flight_phase == 2u ? "sprRavenFly" : "sprRavenLand");
        dispatch->draw(dispatch->user, NT_GAME_DRAW_RAVEN_FLIGHT, fspr, state,
            entity->x, entity->y + enemy->flight_z,
            enemy->facing < 0 ? 180.0f : 0.0f, enemy->image_index);
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_WEAPON, "sprRavenGun",
            state, entity->x, entity->y + 2.0f + enemy->flight_z,
            enemy->gun_angle, (float)enemy->facing);
        return;
    }
    if (enemy->source && strcmp(enemy->source->name, "BigMaggot") == 0 && enemy->flight_phase == 2u)
        return; /* BigMaggotBurrow/Other_7.gml:5: visible = 0 while underground. */
    if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
        return; /* BecomeTurret is invisible while underground (BecomeTurret.yy visible=false). */
    {
        const char *draw_name = enemy->source ? enemy->source->name : "Maggot";
        /* SnowBot/Collision_Car.gml:12-23: red Car uses sprSnowBotRedCarLift/Walk/Hurt/Throw. */
        if (enemy->source && strcmp(enemy->source->name, "SnowBotCar") == 0 && enemy->variant == 1u)
            draw_name = "SnowBotRedCar";
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY,
            draw_name, state, entity->x, entity->y,
            enemy->roll_ticks ? (1000.0f + enemy->body_angle) : (enemy->facing < 0 ? 180.0f : 0.0f),
            enemy->image_index);
    }
    if (enemy->source && !((strcmp(enemy->source->name, "MeleeBandit") == 0 ||
        strcmp(enemy->source->name, "JungleAssassin") == 0) && enemy->rage == 2u)) {
        const char *en = enemy->source->name;
        const char *wep_spr = NULL;
        bool use_melee_flip = false;
        if (strcmp(en, "MeleeBandit") == 0 || strcmp(en, "JungleAssassin") == 0) { wep_spr = "sprPipe"; use_melee_flip = true; }
        else if (strcmp(en, "Bandit") == 0) wep_spr = "sprBanditGun";
        else if (strcmp(en, "Sniper") == 0) wep_spr = "sprSniperGun";
        else if (strcmp(en, "Gator") == 0) wep_spr = "sprShotgun";
        else if (strcmp(en, "BuffGator") == 0) wep_spr = "sprBuffGatorFlakCannon";
        else if (strcmp(en, "Raven") == 0) wep_spr = "sprRavenGun";
        else if (strcmp(en, "Grunt") == 0) wep_spr = "sprPopoGun";
        else if (strcmp(en, "EliteGrunt") == 0) wep_spr = "sprElitePopoGun";
        else if (strcmp(en, "Inspector") == 0) wep_spr = "sprPopoSlugger";
        else if (strcmp(en, "EliteInspector") == 0) { wep_spr = "sprEnergyBaton"; use_melee_flip = true; }
        else if (strcmp(en, "Shielder") == 0) wep_spr = "sprPopoHeavyGun";
        else if (strcmp(en, "EliteShielder") == 0) wep_spr = "sprPopoPlasmaMinigun";
        else if (strcmp(en, "JungleBandit") == 0) wep_spr = "sprJungleBanditGun";
        else if (strcmp(en, "Molefish") == 0) wep_spr = "sprMolefishGun";
        else if (strcmp(en, "Molesarge") == 0) wep_spr = "sprMolesargeGun";
        else if (strcmp(en, "Necromancer") == 0) wep_spr = "sprNecrogun";
        else if (strcmp(en, "PopoFreak") == 0) wep_spr = "sprPopoFreakGun";
        if (wep_spr) {
            dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_WEAPON, wep_spr,
                state, entity->x, entity->y,
                enemy->gun_angle + enemy->weapon_angle_offset,
                (float)(use_melee_flip ? enemy->weapon_flip : enemy->facing * enemy->weapon_flip));
        }
    }
    if (enemy->source && (strcmp(enemy->source->name, "MeleeBandit") == 0 ||
        strcmp(enemy->source->name, "JungleAssassin") == 0 ||
        strcmp(enemy->source->name, "EliteInspector") == 0 ||
        strcmp(enemy->source->name, "Gator") == 0 ||
        strcmp(enemy->source->name, "BuffGator") == 0) &&
        enemy->fire_ticks && enemy->alarm2_ticks)
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_WEAPON, "sprAssassinNotice",
            NT_GAME_STATE_FIRE, entity->x, entity->y - 16.0f, 0.0f,
            (float)enemy->alarm2_ticks);
    if (enemy->source && (strcmp(enemy->source->name, "Inspector") == 0 ||
        strcmp(enemy->source->name, "EliteInspector") == 0) && enemy->aiming)
        dispatch->draw(dispatch->user, NT_GAME_DRAW_INSPECTOR_CONTROL,
            "sprInspectorControl", NT_GAME_STATE_IDLE, entity->x, entity->y,
            0.0f, enemy->image_index);
    if (enemy->source && (strcmp(enemy->source->name, "Shielder") == 0 ||
        strcmp(enemy->source->name, "EliteShielder") == 0) && enemy->rage)
        dispatch->draw(dispatch->user,
            strcmp(enemy->source->name, "EliteShielder") == 0 ?
                NT_GAME_DRAW_ELITE_SHIELD : NT_GAME_DRAW_POPO_SHIELD,
            enemy->source->name, NT_GAME_STATE_IDLE, entity->x, entity->y,
            0.0f, enemy->image_index);
    if (enemy->source && (strcmp(enemy->source->name, "Sniper") == 0 ||
        strcmp(enemy->source->name, "GoldSnowTank") == 0 ||
        strcmp(enemy->source->name, "SnowTank") == 0) && enemy->aiming) {
        static const float point_extent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float distance;
        for (distance = 0.0f; distance <= 1000.0f; distance += 2.0f) {
            const float x = entity->x + cosf(enemy->gun_angle * NT_PI / 180.0f) * distance;
            const float y = entity->y - sinf(enemy->gun_angle * NT_PI / 180.0f) * distance;
            if (projectile_wall_at(dispatch->game, x, y, point_extent)) break;
        }
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_SIGHT, "sprLaserSight",
            state, entity->x, entity->y, enemy->gun_angle, distance);
    }
}

static void enemy_destroy(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    NtGame *game = (NtGame *)context;
    NtEntity *entity = nt_entity_get(world, handle);
    NtGameEnemy *enemy = enemy_from_entity(game, entity);
    if (!game || !entity || !enemy) return;
    if (enemy->dead && !game->clearing_enemies) {
        if (enemy->source && (strcmp(enemy->source->name, "Sniper") == 0 ||
            strcmp(enemy->source->name, "Barrel") == 0 ||
            strcmp(enemy->source->name, "GoldBarrel") == 0 ||
            strcmp(enemy->source->name, "WaterMine") == 0 ||
            strcmp(enemy->source->name, "ExploFreak") == 0)) {
            NtGameShell *explosion = (NtGameShell *)nt_ring_push(&game->decor_ring);
            memset(explosion, 0, sizeof(*explosion));
            explosion->x = entity->x; explosion->y = entity->y;
            explosion->life_frames = 23u; /* sprExplosion has 9 frames; image_speed=.4 => ceil(9/.4). */
            explosion->bullet_hit = 3u;
            clear_walls_radius(game, entity->x, entity->y, 28.0f);
        } else if (enemy->source && (strcmp(enemy->source->name, "SnowTank") == 0 ||
            strcmp(enemy->source->name, "GoldSnowTank") == 0)) {
            /* SnowTank/Destroy_0.gml:8, GoldSnowTank/Destroy_0.gml:5-12, SnowTankExplode/Create_0.gml:1-2:
               15-tick animated pre-explosion warning (image_speed=0.4) before 3x Explosion + Corpse! */
            NtGameShell *ste = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (ste) {
                memset(ste, 0, sizeof(*ste));
                ste->x = entity->x; ste->y = entity->y;
                ste->rotation = enemy->facing < 0 ? 180.0f : 0.0f;
                ste->life_frames = 15u;
                ste->bullet_hit = strcmp(enemy->source->name, "GoldSnowTank") == 0 ? 15u : 14u;
            }
        } else if (enemy->source && (strcmp(enemy->source->name, "RadChest") == 0 ||
            strcmp(enemy->source->name, "RadChestBig") == 0 ||
            strcmp(enemy->source->name, "RadMaggotChest") == 0 ||
            strcmp(enemy->source->name, "Exploder") == 0 ||
            strcmp(enemy->source->name, "SuperFrog") == 0 ||
            strcmp(enemy->source->name, "ExploGuardian") == 0)) {
            if (strcmp(enemy->source->name, "RadChest") == 0 ||
                strcmp(enemy->source->name, "RadChestBig") == 0 ||
                strcmp(enemy->source->name, "RadMaggotChest") == 0) {
                game->noradch = 0u; /* RadChest/Destroy_0.gml:14 & Collision_Player.gml:2 */
            }
            /* ExploderExplo: visual pop FX only, 0 damage (NO orange Explosion!).
               SuperFrog/Destroy_0.gml:24-28 -> 5; Exploder/Destroy_0.gml:21-23 -> 3. */
            const size_t pop_count = strcmp(enemy->source->name, "SuperFrog") == 0 ? 5u :
                (strcmp(enemy->source->name, "Exploder") == 0 ? 3u : 1u);
            size_t pi;
            for (pi = 0; pi < pop_count; ++pi) {
                NtGameShell *pop = (NtGameShell *)nt_ring_push(&game->decor_ring);
                if (!pop) break;
                memset(pop, 0, sizeof(*pop));
                pop->x = entity->x; pop->y = entity->y;
                if (pop_count > 1u) {
                    const float pa = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                    const float ps = rng_range(&game->rng, 2.0f, 4.0f);
                    pop->x += cosf(pa) * ps * 2.0f;
                    pop->y -= sinf(pa) * ps * 2.0f;
                }
                pop->life_frames = 12u;
                pop->bullet_hit = 4u;
            }
            if (strcmp(enemy->source->name, "SuperFrog") == 0)
                clear_walls_radius(game, entity->x, entity->y, 28.0f); /* SuperFrog/Destroy_0.gml:32 */
        }
        if (enemy->source && strcmp(enemy->source->name, "ExploGuardian") == 0 && enemy->rage == 1u) {
            /* ExploGuardian/Destroy_0.gml:11-15: if killed while charging, 14 bolts (spd 4, dmg 2, random_angle). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            for (shot = 0; shot < 14u; ++shot)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    base_ang + (float)shot * 24.0f, 4.0f, 2.0f, 15u);
        }
        if (enemy->source && strcmp(enemy->source->name, "WaterMine") == 0) {
            /* WaterMine/Destroy_0.gml + WaterMineExplode/Step_0.gml:13-24:
               16 radial EnemyBullet3 (sprEBullet3, y-12, spd 5..12, friction 0.6). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            for (shot = 0; shot < 16u; ++shot)
                (void)queue_hostile_projectile(game, entity->x, entity->y - 12.0f,
                    base_ang + (float)shot * 22.5f, rng_range(&game->rng, 5.0f, 12.0f), 1.0f, 8u);
        }
        if (enemy->source && strcmp(enemy->source->name, "PopoFreak") == 0 &&
            (game->debug_map_active || (enemy->drop_seed % 4u) == 0u)) {
            /* PopoFreak/Destroy_0.gml: 1/4 chance (always in Debug) drops 3 PopoNades! */
            size_t n;
            for (n = 0; n < 3u; ++n)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    rng_range(&game->rng, 0.0f, 360.0f),
                    rng_range(&game->rng, 2.0f, 4.0f), 0.0f, 19u);
        }
        if (enemy->source && (strcmp(enemy->source->name, "ExploGuardian") == 0 ||
            strcmp(enemy->source->name, "DogGuardian") == 0 ||
            strcmp(enemy->source->name, "Guardian") == 0 ||
            strcmp(enemy->source->name, "CrownGuardian") == 0)) {
            /* Guardian/DogGuardian/ExploGuardian/CrownGuardian Destroy: PortalClear!
               TODO(source): LaserCrystal/LightningCrystal/InvLaserCrystal Alarm_4 (4x PortalClear +
               radial beam) is ONLY triggered by boss HyperCrystal/Alarm_2.gml:6-9 (bosses out of scope). */
            clear_walls_radius(game, entity->x, entity->y, 32.0f);
        }
        if (enemy->source && strcmp(enemy->source->name, "ToxicBarrel") == 0) {
            /* ToxicBarrel/Destroy_0.gml:1-9: Explosion + 25 ToxicGas! */
            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (ex) {
                memset(ex, 0, sizeof(*ex));
                ex->x = entity->x; ex->y = entity->y;
                ex->life_frames = 23u;
                ex->bullet_hit = 3u;
            }
            clear_walls_radius(game, entity->x, entity->y, 28.0f);
        }
        if (enemy->source && (strcmp(enemy->source->name, "ToxicBarrel") == 0 ||
            strcmp(enemy->source->name, "SuperFrog") == 0 ||
            strcmp(enemy->source->name, "FrogEgg") == 0)) {
            /* ToxicBarrel/Destroy_0.gml:4 (25) & SuperFrog/Destroy_0.gml:5 (40, adapted to 20
               for 64-slot decor_ring budget). */
            const size_t gas_count = strcmp(enemy->source->name, "ToxicBarrel") == 0 ? 25u :
                (strcmp(enemy->source->name, "SuperFrog") == 0 ? 20u : 10u);
            size_t g;
            for (g = 0; g < gas_count; ++g) {
                NtGameShell *gas = (NtGameShell *)nt_ring_push(&game->decor_ring);
                const float ga = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float gs = rng_range(&game->rng, 0.2f, 1.7f);
                if (!gas) break;
                memset(gas, 0, sizeof(*gas));
                gas->x = entity->x; gas->y = entity->y;
                gas->vx = cosf(ga) * gs; gas->vy = -sinf(ga) * gs;
                gas->rotation = rng_range(&game->rng, 0.0f, 360.0f);
                gas->life_frames = 90u;
                gas->bullet_hit = 10u; /* ToxicGas */
            }
        }
        if (enemy->source && strcmp(enemy->source->name, "SuperFrog") == 0) {
            /* SuperFrog/Destroy_0.gml:9-15: 20 radial EnemyBullet2 (random_angle + i*18 deg, spd 4, dmg 2). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            for (shot = 0; shot < 20u; ++shot)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    base_ang + (float)shot * 18.0f, 4.0f, 2.0f, 4u);
        }
        if (enemy->source && strcmp(enemy->source->name, "Exploder") == 0) {
            /* Exploder/Destroy_0.gml:4-12: 8 radial EnemyBullet2 (random_angle + i*45 deg, spd 4, dmg 2). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            for (shot = 0; shot < 8u; ++shot)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    base_ang + (float)shot * 45.0f, 4.0f, 2.0f, 4u);
        }
        if (enemy->source && strcmp(enemy->source->name, "RatkingRage") == 0) {
            size_t r;
            for (r = 0; r < 5u; ++r)
                (void)spawn_enemy_with_flags(game, "FastRat", entity->x, entity->y,
                    enemy->drop_seed + (uint32_t)r * 0x9E3779B9u, NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source && strcmp(enemy->source->name, "InvSpider") == 0 &&
            game->enemy_pool.live < 48u &&
            ((game->debug_map_active && game->enemy_pool.live <= 1u) ||
             (!game->debug_map_active && (enemy->drop_seed % 5u) == 0u))) {
            /* InvSpider/Destroy_0.gml:1-12: 1/5 chance (even for clones) spawns 2 InvSpiders with givekill=0. */
            size_t c;
            for (c = 0; c < 2u; ++c)
                (void)spawn_enemy_with_flags(game, "InvSpider", entity->x, entity->y,
                    enemy->drop_seed + (uint32_t)(c + 1u) * 0x9E3779B9u, NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source && strcmp(enemy->source->name, "SnowMan") == 0) {
            /* SnowMan/Destroy_0.gml:1-2: repeat(3) instance_create(x + random(8) - 4, y + random(8) - 4, Bandit). */
            size_t b;
            for (b = 0; b < 3u; ++b)
                (void)spawn_enemy_with_flags(game, "Bandit",
                    entity->x + rng_range(&game->rng, -4.0f, 4.0f),
                    entity->y + rng_range(&game->rng, -4.0f, 4.0f),
                    enemy->drop_seed + (uint32_t)(b + 1u) * 0x9E3779B9u,
                    NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source && strcmp(enemy->source->name, "RadMaggotChest") == 0) {
            /* RadMaggotExplosion/Alarm_0.gml:1-4: spawns 20 RadMaggots (capped in Debug). */
            const size_t count = game->debug_map_active ? 8u : 20u;
            size_t rm;
            for (rm = 0; rm < count; ++rm)
                (void)spawn_enemy_with_flags(game, "RadMaggot", entity->x, entity->y,
                    enemy->drop_seed + (uint32_t)rm * 0x9E3779B9u, NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source && strcmp(enemy->source->name, "GoldScorpion") == 0) {
            size_t shot;
            NtRng death_rng;
            nt_rng_seed(&death_rng, enemy->drop_seed ^ 0x60D5C0F1u);
            for (shot = 0; shot < 60u; ++shot) {
                const float angle = (float)nt_rng_bounded(&death_rng, 36000u) / 100.0f;
                const float speed = 3.0f + (float)nt_rng_bounded(&death_rng, 200u) / 100.0f;
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    angle, speed, 2.0f, 4u);
            }
        }
        if (enemy->source && (strcmp(enemy->source->name, "MaggotSpawn") == 0 ||
            strcmp(enemy->source->name, "BigMaggot") == 0 ||
            (strcmp(enemy->source->name, "JungleFly") == 0 && (enemy->drop_seed % 5u) == 0u))) {
            /* BigMaggot/Destroy_0.gml:2, MaggotSpawn/Destroy_0.gml, JungleFly/Destroy_0.gml:3-6 (20%). */
            size_t i;
            for (i = 0; i < NT_GAME_SPAWN_QUEUE_CAPACITY; ++i)
                if (!game->pending_maggot_bursts[i].active) {
                    NtGamePendingMaggotBurst *burst = &game->pending_maggot_bursts[i];
                    burst->x = entity->x; burst->y = entity->y;
                    burst->seed = enemy->drop_seed ^ 0xA511E9B3u;
                    burst->ticks = 2u; /* BigMaggot/Destroy_0.gml:2; MaggotExplosion alarm. */
                    burst->active = 1u;
                    break;
                }
        }
        NtGameCorpse *corpse = (enemy->source && (strcmp(enemy->source->name, "SnowTank") == 0 ||
            strcmp(enemy->source->name, "GoldSnowTank") == 0)) ?
            NULL : (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
        if (corpse) {
            corpse->x = entity->x; corpse->y = entity->y;
            corpse->vx = entity->vx; corpse->vy = entity->vy;
            if (enemy->is_prop || (enemy->source && strcmp(enemy->source->name, "Sniper") == 0))
                corpse->vx = corpse->vy = 0.0f; /* Props & Sniper stay anchored at Destroy x/y. */
            {
                float corpse_speed = hypotf(corpse->vx, corpse->vy);
                if (corpse_speed > 5.0f) {
                    corpse->vx *= 5.0f / corpse_speed;
                    corpse->vy *= 5.0f / corpse_speed;
                }
            }
            corpse->name = enemy->source ? enemy->source->name : "Maggot";
            corpse->image_index = 0.0f;
            corpse->frame_count = enemy->source ? enemy->source->dead_frame_count : 0u;
            corpse->animation_done = 0u;
            corpse->active = 1;
        }
        if (enemy->give_kill && !enemy->is_prop) ++game->enemies_killed;
        if (enemy->source && !enemy->is_prop && !game->debug_map_active) {
            const char *name = enemy->source->name;
            const bool mimic = strcmp(name, "Mimic") == 0 ||
                strcmp(name, "WepMimic") == 0 || strcmp(name, "SuperMimic") == 0;
            (void)nt_game_spawn_enemy_drop(game, name, entity->x, entity->y,
                enemy->drop_seed);
            if (mimic)
                (void)nt_game_spawn_enemy_drop(game, name, entity->x, entity->y,
                    enemy->drop_seed ^ 0x9E3779B9u); /* Destroy calls scrDrop twice. */
            {
                NtRng mimic_rng;
                nt_rng_seed(&mimic_rng, enemy->drop_seed ^ 0x4D1C5u);
            if (strcmp(name, "WepMimic") == 0) {
                const uint16_t wi = (uint16_t)nt_rng_bounded(&mimic_rng,
                    (uint32_t)nt_slice_weapon_count);
                (void)add_pickup_typed(game, NT_PICKUP_WEAPON, entity->x, entity->y,
                    0.0f, nt_slice_weapons[wi].id, 0, 0u);
            } else if (strcmp(name, "SuperMimic") == 0) {
                const float ox = (float)nt_rng_bounded(&mimic_rng, 400u) / 100.0f - 2.0f;
                const float oy = (float)nt_rng_bounded(&mimic_rng, 400u) / 100.0f - 2.0f;
                (void)add_pickup_typed(game, NT_PICKUP_HEALTH, entity->x + ox,
                    entity->y + oy, 32.0f, 0u, (int16_t)nt_area1_hp_pickup, 0u);
            }
            }
        }
        if (!enemy->is_prop) nt_spawn_queue_enemy_removed(&game->enemy_spawn_queue);
    }
    {
        uint16_t index, generation;
        NtHandle pool_handle;
        memcpy(&index, entity->user.bytes, sizeof(index));
        memcpy(&generation, entity->user.bytes + sizeof(index), sizeof(generation));
        pool_handle.index = index; pool_handle.generation = generation;
        (void)nt_pool_release(&game->enemy_pool, pool_handle);
    }
}

static float clampf(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}

static float rng_unit(NtRng *rng)
{
    return (float)nt_rng_next(rng) / (float)UINT32_MAX;
}

static float rng_range(NtRng *rng, float low, float high)
{
    return low + (high - low) * rng_unit(rng);
}

static const NtWeaponData *current_weapon(const NtGame *game)
{
    if (!game || game->weapon_index >= nt_slice_weapon_count) return NULL;
    return &nt_slice_weapons[game->weapon_index];
}

static bool blocked(const NtGame *game, float x, float y)
{
    int min_x, max_x, min_y, max_y, tx, ty;
    if (!game->tiles || !game->map_width || !game->map_height) return true;
    if (game->world_is_walkable && !game->debug_map_active) {
        min_x = (int)floorf((x - nt_player_mask_extents[0]) / 16.0f);
        max_x = (int)floorf((x + nt_player_mask_extents[1]) / 16.0f);
        min_y = (int)floorf((y - nt_player_mask_extents[2]) / 16.0f);
        max_y = (int)floorf((y + nt_player_mask_extents[3]) / 16.0f);
        for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
            if (!game->world_is_walkable(game->world_cb_user, tx, ty)) return true;
        }
        return false;
    }
    min_x = (int)floorf((x - nt_player_mask_extents[0]) / (float)NT_GAME_TILE_SIZE);
    max_x = (int)floorf((x + nt_player_mask_extents[1]) / (float)NT_GAME_TILE_SIZE);
    min_y = (int)floorf((y - nt_player_mask_extents[2]) / (float)NT_GAME_TILE_SIZE);
    max_y = (int)floorf((y + nt_player_mask_extents[3]) / (float)NT_GAME_TILE_SIZE);
    for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
        if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height)
            return true;
        if (game->tiles[(size_t)ty * game->map_width + (size_t)tx] != NT_TILE_FLOOR)
            return true;
    }
    return false;
}

static bool projectile_wall_at(const NtGame *game, float x, float y,
    const float extent[4])
{
    int min_x, max_x, min_y, max_y, tx, ty;
    if (!game->tiles || !game->map_width || !game->map_height) return false;
    if (game->world_is_wall && !game->debug_map_active) {
        min_x = (int)floorf((x - extent[0]) / 16.0f);
        max_x = (int)floorf((x + extent[1]) / 16.0f);
        min_y = (int)floorf((y - extent[2]) / 16.0f);
        max_y = (int)floorf((y + extent[3]) / 16.0f);
        for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
            if (game->world_is_wall(game->world_cb_user, tx, ty)) return true;
        }
        return false;
    }
    min_x = (int)floorf((x - extent[0]) / (float)NT_GAME_TILE_SIZE);
    max_x = (int)floorf((x + extent[1]) / (float)NT_GAME_TILE_SIZE);
    min_y = (int)floorf((y - extent[2]) / (float)NT_GAME_TILE_SIZE);
    max_y = (int)floorf((y + extent[3]) / (float)NT_GAME_TILE_SIZE);
    for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
        /* Void/out-of-level is not a GameMaker Wall instance; only wall tiles collide. */
        if (tx >= 0 && ty >= 0 && tx < game->map_width && ty < game->map_height &&
            game->tiles[(size_t)ty * game->map_width + (size_t)tx] == NT_TILE_WALL)
            return true;
    }
    return false;
}

static void player_update(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    NtGame *game = (NtGame *)context;
    NtEntity *player = nt_entity_get(world, handle);
    float mx, my, length, speed, nx, ny;
    if (!game || !player || game->portal_player_hidden) return;
    mx = clampf(game->input.move_x, -1.0f, 1.0f);
    my = clampf(game->input.move_y, -1.0f, 1.0f);
    length = sqrtf(mx * mx + my * my);
    if (length > 1.0f) { mx /= length; my /= length; }
    player->vx += mx * nt_base_character.acceleration;
    player->vy += my * nt_base_character.acceleration;
    speed = sqrtf(player->vx * player->vx + player->vy * player->vy);
    if (speed > nt_base_character.max_speed && speed > 0.0f) {
        const float scale = nt_base_character.max_speed / speed;
        player->vx *= scale; player->vy *= scale;
        speed = nt_base_character.max_speed;
    }
    if (speed > 0.0f) {
        /* Player/Step_0.gml:587-605: GameMaker applies friction BEFORE integrating x/y so
           spider webs (friction=2.0) halve movement speed while walking and ice (0.1) slides smoothly! */
        const float fric = (game->world_floor_friction && !game->debug_map_active) ?
            game->world_floor_friction(game->world_cb_user, player->x, player->y) :
            nt_base_character.friction;
        const float reduced = speed > fric ? speed - fric : 0.0f;
        const float scale = reduced / speed;
        player->vx *= scale; player->vy *= scale;
    }
    nx = player->x + player->vx;
    if (blocked(game, nx, player->y)) {
        player->vx *= 0.5f;
        nx = player->x + player->vx;
        if (blocked(game, nx, player->y)) player->vx = 0.0f;
    }
    player->x += player->vx;
    ny = player->y + player->vy;
    if (blocked(game, player->x, ny)) {
        player->vy *= 0.5f;
        ny = player->y + player->vy;
        if (blocked(game, player->x, ny)) player->vy = 0.0f;
    }
    player->y += player->vy;
    if (game->input.aim_valid) game->aim_degrees = game->input.aim_degrees;
    update_player_animation(game, player);
}

static void player_draw(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    DrawDispatch *dispatch = (DrawDispatch *)context;
    const NtEntity *player = nt_entity_get_const(world, handle);
    if (dispatch && dispatch->draw && player && !dispatch->game->portal_player_hidden &&
        !dispatch->game->portal_entering) {
        const NtWeaponData *w = current_weapon(dispatch->game);
        if (w && w->id == 6u && player->hp > 0) {
            /* Crossbow laser sight (sprLaserSight) along aim_degrees to nearest wall. */
            static const float point_extent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            float d;
            for (d = 0.0f; d <= 1000.0f; d += 2.0f) {
                const float lx = player->x + cosf(dispatch->game->aim_degrees * NT_PI / 180.0f) * d;
                const float ly = player->y - sinf(dispatch->game->aim_degrees * NT_PI / 180.0f) * d;
                if (projectile_wall_at(dispatch->game, lx, ly, point_extent)) break;
            }
            dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_SIGHT, "sprLaserSight",
                NT_GAME_STATE_IDLE, player->x, player->y, dispatch->game->aim_degrees, d);
        }
        dispatch->draw(dispatch->user, NT_GAME_DRAW_PLAYER, NULL,
            player->hp <= 0 ? NT_GAME_STATE_DEAD :
                (dispatch->game->portal_sucking ? NT_GAME_STATE_HURT :
                    (NtGameDrawState)dispatch->game->player_animation_state),
            player->x, player->y,
            dispatch->game->aim_degrees,
            dispatch->game->portal_sucking ? 1.0f : dispatch->game->player_image_index);
    }
}

static void player_destroy(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    (void)world; (void)handle; (void)context;
}

typedef enum ProjectileDestroyReason {
    PROJECTILE_DESTROY_WALL,
    PROJECTILE_DESTROY_OUTSIDE,
    PROJECTILE_DESTROY_LIFETIME,
    PROJECTILE_DESTROY_LEVEL,
    PROJECTILE_DESTROY_HIT
} ProjectileDestroyReason;

static void spawn_bullet_hit(NtGame *game, const NtGameProjectile *projectile)
{
    NtGameShell *effect = (NtGameShell *)nt_ring_push(&game->decor_ring);
    memset(effect, 0, sizeof(*effect));
    effect->x = projectile->x;
    effect->y = projectile->y;
    effect->rotation = atan2f(-projectile->vy, projectile->vx) * 180.0f / NT_PI;
    effect->life_frames = (uint16_t)ceilf(
        (float)nt_projectile_visual_data.bullet_hit_frames /
        nt_projectile_visual_data.bullet_hit_speed);
    effect->bullet_hit = 1u;
}

static void release_projectile(NtGame *game, size_t index, ProjectileDestroyReason reason)
{
    NtHandle handle;
    NtGameProjectile *projectile = &game->projectile_storage[index];
    if (!projectile->hostile &&
        (reason == PROJECTILE_DESTROY_WALL || reason == PROJECTILE_DESTROY_HIT))
        spawn_bullet_hit(game, projectile);
    handle.index = (uint16_t)index;
    handle.generation = game->projectile_generations[index];
    if (nt_pool_release(&game->projectile_pool, handle)) {
        switch (reason) {
        case PROJECTILE_DESTROY_WALL: ++game->projectiles_destroyed_wall; break;
        case PROJECTILE_DESTROY_OUTSIDE: ++game->projectiles_destroyed_outside; break;
        case PROJECTILE_DESTROY_LIFETIME: ++game->projectiles_destroyed_lifetime; break;
        case PROJECTILE_DESTROY_LEVEL: ++game->projectiles_cleared_on_level; break;
        case PROJECTILE_DESTROY_HIT: break;
        }
    }
}

void nt_game_set_world_callbacks(NtGame *game,
    NtGameWallDestroyFn on_wall_destroy,
    NtGameSubCheckFn is_walkable, NtGameSubCheckFn is_wall, void *user)
{
    if (!game) return;
    game->world_on_wall_destroy = on_wall_destroy;
    game->world_is_walkable = is_walkable;
    game->world_is_wall = is_wall;
    game->world_cb_user = user;
}

void nt_game_set_floor_friction_cb(NtGame *game, NtGameFrictionFn cb)
{
    if (!game) return;
    game->world_floor_friction = cb;
}

bool nt_game_try_snowbot_pickup_car(NtGame *game, float car_x, float car_y, float radius, bool is_red_car)
{
    /* SnowBot/Collision_Car.gml:1-33: SnowBot picks up Car/FrozenCar -> transforms into SnowBotCar! */
    const NtEnemyData *car_bot = enemy_data_named("SnowBotCar");
    size_t i;
    if (!game || !car_bot) return false;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *en = &game->enemy_storage[i];
        NtEntity *ent;
        if (!game->enemy_used[i] || !en->active || en->dead || !en->source) continue;
        if (strcmp(en->source->name, "SnowBot") != 0) continue;
        ent = nt_entity_get(&game->entities, en->entity);
        if (!ent || ent->state != NT_ENTITY_ALIVE) continue;
        if (hypotf(ent->x - car_x, ent->y - car_y) <= radius) {
            en->source = car_bot;
            en->alarm_ticks = 40u; /* SnowBot/Collision_Car.gml:8 */
            en->animation_state = NT_GAME_STATE_IDLE;
            en->image_index = 0.0f;
            en->ammo = 1u; /* Carrying car so SnowBotCar/Alarm_1.gml throws CarThrow! */
            en->melee_damage = 0.0f; /* SnowBot/Collision_Car.gml:25 */
            en->walk_ticks = 0u; /* SnowBot/Collision_Car.gml:29 */
            en->rage = 0u;
            en->variant = is_red_car ? 1u : 0u;
            ent->vx = 0.0f;
            ent->vy = 0.0f;
            return true;
        }
    }
    return false;
}

void nt_game_spawn_trap_fire(NtGame *game, float x, float y, float angle_degrees)
{
    if (!game) return;
    (void)spawn_enemy_projectile(game, x, y, angle_degrees, 6.0f, 1.0f, 1.0f, 22u);
}

void nt_game_spawn_explosion(NtGame *game, float x, float y,
    float radius, float damage, uint8_t kind)
{
    /* kind: 0 = normal sprExplosion (Car/Barrel/Grenade), 1 = Green/Exploder (SmallGenerator),
       2 = PopoExplosion (IDPD), 3 = ToxicGas burst (ToxicBarrel), 4 = WaterMine 16-bullet burst */
    NtGameShell *ex;
    const NtEntity *pl;
    size_t ei;
    if (!game) return;
    if (kind == 4u) {
        /* WaterMineExplode/Step_0.gml:8-24 + EnemyBullet3/Create_0.gml:1-8:
           Explosion at (x, y-8) + 16 radial sprEBullet3 at (x, y-12), spd 5..12, friction 0.6! */
        const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
        unsigned b;
        ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (ex) {
            memset(ex, 0, sizeof(*ex));
            ex->x = x; ex->y = y - 8.0f;
            ex->life_frames = 23u;
            ex->bullet_hit = 3u;
        }
        clear_walls_radius(game, x, y - 8.0f, 28.0f);
        for (b = 0; b < 16u; ++b) {
            float ang = base_ang + (float)b * 22.5f;
            float rad = ang * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 5.0f, 12.0f);
            void *slot = NULL;
            NtGameProjectile *p;
            (void)nt_pool_alloc(&game->projectile_pool, &slot);
            p = (NtGameProjectile *)slot;
            if (!p) break;
            memset(p, 0, sizeof(*p));
            p->x = x; p->y = y - 12.0f;
            p->vx = cosf(rad) * spd;
            p->vy = -sinf(rad) * spd;
            p->damage = 1.0f;
            p->friction = 0.6f;
            p->bouncing = 1u;
            p->hostile = 8u; /* EnemyBullet3 -> sprEBullet3 */
            p->lifetime_ticks = 45u;
        }
        return;
    }
    ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (ex) {
        memset(ex, 0, sizeof(*ex));
        ex->x = x; ex->y = y;
        ex->life_frames = (kind == 2u) ? 22u : 23u;
        ex->bullet_hit = (kind == 2u) ? 11u : (kind == 1u ? 4u : 3u);
    }
    if (kind == 3u) {
        /* ToxicBarrel/Destroy_0.gml:4 + ToxicGas/Create_0.gml:4-8: 25 drifting ToxicGas clouds */
        unsigned g;
        for (g = 0; g < 25u; ++g) {
            NtGameShell *tg = (NtGameShell *)nt_ring_push(&game->decor_ring);
            float ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 0.2f, 1.7f);
            if (!tg) break;
            memset(tg, 0, sizeof(*tg));
            tg->x = x; tg->y = y;
            tg->vx = cosf(ang) * spd; tg->vy = -sinf(ang) * spd;
            tg->rotation = rng_range(&game->rng, 0.0f, 360.0f);
            tg->life_frames = 90u;
            tg->bullet_hit = 10u; /* ToxicGas */
        }
    }
    clear_walls_radius(game, x, y, radius);
    pl = nt_game_player(game);
    if (!game->debug_map_active && pl && hypotf(pl->x - x, pl->y - y) <= radius) {
        (void)nt_game_damage_player(game, 5.0f,
            atan2f(-(pl->y - y), pl->x - x) * 180.0f / NT_PI);
    }
    for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
        NtGameEnemy *en = &game->enemy_storage[ei];
        const NtEntity *ee;
        if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
        ee = nt_entity_get_const(&game->entities, en->entity);
        if (ee && hypotf(ee->x - x, ee->y - y) <= radius) {
            (void)nt_game_damage_enemy(game, en->entity, damage, 5.0f,
                atan2f(-(ee->y - y), ee->x - x) * 180.0f / NT_PI);
        }
    }
}

void nt_game_destroy_projectile(NtGame *game, size_t index)
{
    NtGameProjectile *p;
    if (!game || index >= NT_GAME_PROJECTILE_CAPACITY || !game->projectile_used[index]) return;
    p = &game->projectile_storage[index];
    /* Explosive projectiles (allied or enemy) detonate on prop impact! */
    if (p->grenade) {
        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 10.0f, 0u);
    } else if (p->hostile == 12u || p->visual_kind == 12u ||
        p->hostile == 24u || p->visual_kind == 24u) {
        nt_game_spawn_explosion(game, p->x, p->y, 28.0f, 8.0f, 0u);
    } else if (p->hostile == 19u || p->visual_kind == 19u ||
        p->hostile == 23u || p->visual_kind == 23u) {
        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 8.0f, 2u);
    }
    release_projectile(game, index, PROJECTILE_DESTROY_HIT);
}

bool nt_game_damage_enemy(NtGame *game, NtEntityHandle handle, float damage,
    float knockback, float direction_degrees)
{
    NtEntity *entity;
    NtGameEnemy *enemy;
    if (!game || damage <= 0.0f) return false;
    entity = nt_entity_get(&game->entities, handle);
    enemy = enemy_from_entity(game, entity);
    /* GML scr_hit.gml: enemies have NO invulnerability frames (only Player has nexthurt).
       Removing hurt_ticks from this guard restores 1:1 Shotgun/Shovel/Machinegun multi-hit damage. */
    if (!entity || !enemy || entity->state != NT_ENTITY_ALIVE)
        return false;
    if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
        return false; /* BecomeTurret is underground (not a hitme yet). */
    if (enemy->source && strcmp(enemy->source->name, "BigMaggot") == 0 && enemy->flight_phase >= 1u)
        return false; /* BigMaggotBurrow is not a hitme (invulnerable while burrowing/underground/emerging). */
    entity->hp = (int16_t)((float)entity->hp - damage);
    enemy->animation_state = NT_GAME_STATE_HURT;
    enemy->image_index = 0.0f; /* scr_hit.gml:31-32 */
    enemy->hurt_ticks = 6u;
    if (!enemy->is_prop && !(enemy->source && strcmp(enemy->source->name, "FrogEgg") == 0)) {
        /* Props (SnowMan/WaterMine/Barrels/RadChest) & FrogEgg (friction=1000) never slide on hit! */
        enemy->knockback_x += cosf(direction_degrees * NT_PI / 180.0f) * knockback * 0.45f;
        enemy->knockback_y -= sinf(direction_degrees * NT_PI / 180.0f) * knockback * 0.45f;
        entity->vx += enemy->knockback_x;
        entity->vy += enemy->knockback_y;
    }
    enemy->knockback_x = enemy->knockback_y = 0.0f;
    if (entity->hp <= 0) {
        enemy->dead = 1u;
        (void)nt_entity_destroy(&game->entities, handle, game);
    }
    return true;
}

static void rebuild_enemy_grid(NtGame *game)
{
    size_t i;
    const size_t cells = (size_t)game->map_width * game->map_height;
    for (i = 0; i < NT_GAME_GRID_MAX_CELLS; ++i) game->enemy_grid_heads[i] = -1;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtHandle h;
        NtGameEnemy *enemy;
        NtEntity *entity;
        int tx, ty;
        size_t cell;
        game->enemy_grid_next[i] = -1;
        if (!game->enemy_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, h);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!entity || !game->map_width || !game->map_height ||
            cells > NT_GAME_GRID_MAX_CELLS) continue;
        if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
            continue; /* BecomeTurret is underground; projectiles pass over it. */
        tx = (int)floorf(entity->x / NT_GAME_TILE_SIZE);
        ty = (int)floorf(entity->y / NT_GAME_TILE_SIZE);
        if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
        cell = (size_t)ty * game->map_width + (size_t)tx;
        game->enemy_grid_next[i] = game->enemy_grid_heads[cell];
        game->enemy_grid_heads[cell] = (int16_t)i;
    }
}

static bool projectile_hit_enemy(NtGame *game, NtGameProjectile *projectile)
{
    static const float slash_extent[4] = { 18.0f, 18.0f, 18.0f, 18.0f };
    const float *projectile_extent = projectile->slash ? slash_extent :
        (projectile->bolt ? nt_special_projectile_mask_extents[0] :
        (projectile->grenade ? nt_special_projectile_mask_extents[1] :
        (projectile->plasma ? nt_special_projectile_mask_extents[2] :
            nt_bullet_mask_extents[projectile->bouncing ? 1 : 0])));
    uint8_t visited[NT_GAME_ENEMY_CAPACITY] = {0};
    int cx, cy, ox, oy;
    if (!game->map_width || !game->map_height) return false;
    cx = (int)floorf(projectile->x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(projectile->y / NT_GAME_TILE_SIZE);
    for (oy = -1; oy <= 1; ++oy) for (ox = -1; ox <= 1; ++ox) {
      int16_t slot;
      const int tx = cx + ox, ty = cy + oy;
      if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
      slot = game->enemy_grid_heads[(size_t)ty * game->map_width + (size_t)tx];
      while (slot >= 0) {
        const size_t i = (size_t)slot;
        NtHandle pool_handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        slot = game->enemy_grid_next[i];
        if (visited[i] || !game->enemy_used[i]) continue;
        visited[i] = 1u;
        pool_handle.index = (uint16_t)i;
        pool_handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, pool_handle);
        if (!enemy || !enemy->active ||
            (projectile->hit_targets & (UINT64_C(1) << i))) continue;
        entity = nt_entity_get(&game->entities, enemy->entity);
        if (!entity || entity->state != NT_ENTITY_ALIVE) continue;
        if (projectile->x + projectile_extent[1] < entity->x - enemy->mask_left ||
            projectile->x - projectile_extent[0] > entity->x + enemy->mask_right ||
            projectile->y + projectile_extent[3] < entity->y - enemy->mask_top ||
            projectile->y - projectile_extent[2] > entity->y + enemy->mask_bottom)
            continue;
        {
            float damage = projectile->damage;
            const int16_t hp_before = entity->hp;
            bool hit;
            /* Shielder / EliteShielder active shield deflects player projectiles. */
            if (!projectile->hostile && enemy->source && enemy->rage &&
                (strcmp(enemy->source->name, "Shielder") == 0 ||
                 strcmp(enemy->source->name, "EliteShielder") == 0)) {
                projectile->vx = -projectile->vx;
                projectile->vy = -projectile->vy;
                projectile->hostile = 9u;
                return false;
            }
            if (projectile->plasma) damage = floorf(damage * projectile->visual_scale);
            hit = nt_game_damage_enemy(game, enemy->entity, damage,
                projectile->knockback, atan2f(-projectile->vy, projectile->vx) *
                180.0f / NT_PI);
            if (hit) {
                projectile->hit_targets |= UINT64_C(1) << i;
                if (projectile->slash) return false; /* Slash/Collision_hitme: cleave all targets! */
                if (projectile->bolt && hp_before < projectile->damage * 0.5f)
                    return false; /* scr_projectile_generic_bolt_hit: pierce low-HP targets. */
            }
            return hit;
        }
      }
    }
    return false;
}

static void activate_area_effect(NtGameProjectile *p, bool plasma)
{
    if (!p) return;
    p->area_effect = 1u;
    p->plasma_impact = plasma ? 1u : 0u;
    p->plasma = 0u;
    p->grenade = 0u;
    p->stuck = 0u;
    p->vx = p->vy = 0.0f;
    p->damage = plasma ? 10.0f : 5.0f;
    p->knockback = plasma ? 4.0f : 6.0f;
    p->effect_radius = 0.0f; /* axis extents below are source-generated from masks */
    p->lifetime_ticks = plasma ? nt_projectile_visual_data.plasma_impact_ticks :
        nt_projectile_visual_data.explosion_ticks;
    p->age_frames = 0u;
    p->hit_targets = 0u;
}

static bool update_area_effect(NtGame *game, NtGameProjectile *p)
{
    const float left = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_left :
        nt_projectile_visual_data.explosion_left;
    const float right = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_right :
        nt_projectile_visual_data.explosion_right;
    const float top = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_top :
        nt_projectile_visual_data.explosion_top;
    const float bottom = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_bottom :
        nt_projectile_visual_data.explosion_bottom;
    size_t i;
    if (!p->plasma_impact && p->age_frames == 0u && !game->debug_map_active && game->tiles) {
        /* Explosion/Collision_Wall.gml: destroy walls within 28 px (keep outer map border). */
        int tx, ty;
        const int cx = (int)(p->x / NT_GAME_TILE_SIZE);
        const int cy = (int)(p->y / NT_GAME_TILE_SIZE);
        if (game->world_on_wall_destroy) {
            game->world_on_wall_destroy(game->world_cb_user, p->x, p->y, 32.0f);
        }
        /* Explosion/Collision_Player.gml: player explosions also damage the player! */
        {
            const NtEntity *pl = nt_game_player(game);
            if (pl && hypotf(pl->x - p->x, pl->y - p->y) <= 32.0f) {
                (void)nt_game_damage_player(game, 5.0f,
                    atan2f(-(pl->y - p->y), pl->x - p->x) * 180.0f / NT_PI);
            }
        }
        for (ty = cy - 1; ty <= cy + 1; ++ty) {
            for (tx = cx - 1; tx <= cx + 1; ++tx) {
                if (tx <= 0 || ty <= 0 || tx >= (int)game->map_width - 1 ||
                    ty >= (int)game->map_height - 1) continue;
                if (game->terrain_storage[(size_t)ty * game->map_width + (size_t)tx] == NT_TILE_WALL) {
                    const float wx = (float)tx * NT_GAME_TILE_SIZE + 16.0f;
                    const float wy = (float)ty * NT_GAME_TILE_SIZE + 16.0f;
                    if (hypotf(wx - p->x, wy - p->y) <= 44.0f)
                        game->terrain_storage[(size_t)ty * game->map_width + (size_t)tx] = NT_TILE_FLOOR;
                }
            }
        }
    }
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtHandle handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        if ((p->hit_targets & (UINT64_C(1) << i)) || !game->enemy_used[i]) continue;
        handle.index = (uint16_t)i; handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, handle);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!enemy || !entity || entity->state != NT_ENTITY_ALIVE) continue;
        if (entity->x + enemy->mask_right < p->x - left ||
            entity->x - enemy->mask_left > p->x + right ||
            entity->y + enemy->mask_bottom < p->y - top ||
            entity->y - enemy->mask_top > p->y + bottom) continue;
        if (nt_game_damage_enemy(game, enemy->entity, p->damage,
            p->knockback, atan2f(-(entity->y - p->y), entity->x - p->x) *
                180.0f / NT_PI)
            || !game->enemy_used[i])
            p->hit_targets |= UINT64_C(1) << i;
    }
    if (p->lifetime_ticks && ++p->age_frames >= p->lifetime_ticks) return false;
    return true;
}

static void update_projectiles(NtGame *game)
{
    size_t i;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        NtHandle handle;
        NtGameProjectile *p;
        float nx, ny, old_speed, new_speed, distance;
        const float *extent;
        unsigned sample, samples;
        if (!game->projectile_used[i]) continue;
        handle.index = (uint16_t)i; handle.generation = game->projectile_generations[i];
        p = (NtGameProjectile *)nt_pool_get(&game->projectile_pool, handle);
        if (!p) continue;
        if (p->area_effect) {
            if (!update_area_effect(game, p))
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue;
        }
        if (p->stuck) {
            if (++p->age_frames >= 30u)
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue; /* Bolt/Alarm_0.gml:1 leaves the wall-hit bolt for 30 ticks. */
        }
        p->age_frames++;
        if (p->hostile == 19u || p->visual_kind == 19u) {
            /* PopoNade (hostile OR melee-batted by player!): slows down after 10 ticks and explodes on fuse. */
            if (p->age_frames >= 10u) {
                const float spd = hypotf(p->vx, p->vy);
                if (spd > 0.3f) { p->vx *= (spd - 0.3f) / spd; p->vy *= (spd - 0.3f) / spd; }
                else p->vx = p->vy = 0.0f;
            }
            if (p->age_frames >= p->lifetime_ticks) {
                /* PopoNade/Destroy_0.gml:1 -> PopoExplosion (blue, 8 dmg; batted damages ALL enemies including IDPD!). */
                NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                const bool player_batted = (p->hostile == 0u);
                size_t ei;
                const NtEntity *pl = nt_game_player(game);
                if (ex) {
                    memset(ex, 0, sizeof(*ex));
                    ex->x = p->x; ex->y = p->y;
                    ex->life_frames = 22u;
                    ex->bullet_hit = 11u; /* PopoExplosion */
                }
                /* PopoExplosion/Collision_Wall.gml: IDPD grenades destroy terrain! */
                clear_walls_radius(game, p->x, p->y, 28.0f);
                if (!game->debug_map_active && pl &&
                    hypotf(pl->x - p->x, pl->y - p->y) <= 32.0f)
                    (void)nt_game_damage_player(game, 8.0f,
                        atan2f(-(pl->y - p->y), pl->x - p->x) * 180.0f / NT_PI);
                for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                    NtGameEnemy *en = &game->enemy_storage[ei];
                    const NtEntity *ee;
                    if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
                    if (!player_batted && is_idpd_enemy(en->source->name)) continue; /* Unbatted: IDPD immune! */
                    ee = nt_entity_get_const(&game->entities, en->entity);
                    if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 36.0f)
                        (void)nt_game_damage_enemy(game, en->entity, player_batted ? 16.0f : 8.0f, 6.0f,
                            atan2f(-(ee->y - p->y), ee->x - p->x) * 180.0f / NT_PI);
                }
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                continue;
            }
        }
        if (p->lifetime_ticks && p->age_frames >= p->lifetime_ticks) {
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue;
        }
        if (p->hostile == 11u && p->age_frames == 4u) {
            /* PopoPlasma/Other_7.gml:4: after 2-frame spawn anim (image_speed=0.5 -> 4 ticks), speed = 7! */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f) {
                p->vx = (p->vx / spd) * 7.0f;
                p->vy = (p->vy / spd) * 7.0f;
            }
        }
        if (p->hostile == 12u || p->hostile == 24u) {
            /* JockRocket/Create_0.gml:12 (maxspeed=5) accelerates while flying. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f && spd < 5.0f) {
                const float ns = spd + 0.3f > 5.0f ? 5.0f : spd + 0.3f;
                p->vx *= ns / spd;
                p->vy *= ns / spd;
            }
        }
        if (p->hostile == 23u && p->age_frames >= 5u) {
            /* IDPDRocket/Step_0.gml:4-6: after alarm[1]=5, accelerates +1/tick up to speed 12. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f && spd < 12.0f) {
                const float ns = spd + 1.0f > 12.0f ? 12.0f : spd + 1.0f;
                p->vx *= ns / spd;
                p->vy *= ns / spd;
            }
        }
        if (p->slash) {
            /* Slash/Create_0.gml:6 friction = 0.1; Slash/Collision_projectile deflects bullets. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.1f) {
                p->vx *= (spd - 0.1f) / spd;
                p->vy *= (spd - 0.1f) / spd;
            } else {
                p->vx = p->vy = 0.0f;
            }
            if (!p->hostile) {
                /* objects/Slash/Collision_projectile.gml:1-25:
                   typ==0 (laser/slash/area_effect) -> unaffected;
                   typ==2 (FiredMaggot=6, CarThrow=17) -> destroyed;
                   Grenade (even player's own!) -> batted forward at speed 12;
                   typ==1 (other hostile bullets/orbs/rockets/flak/nades) -> deflected keeping exact sprite! */
                size_t j;
                for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
                    NtGameProjectile *other;
                    if (j == i || !game->projectile_used[j]) continue;
                    other = &game->projectile_storage[j];
                    if (other->slash || other->area_effect) continue;
                    if (!other->hostile && !other->grenade) continue;
                    if (other->hostile == 16u || other->hostile == 7u || other->hostile == 18u) continue;
                    if (hypotf(other->x - p->x, other->y - p->y) <= 26.0f) {
                        const float ref_rad = game->aim_degrees * NT_PI / 180.0f;
                        if (other->grenade || other->hostile == 19u ||
                            other->hostile == 17u || other->hostile == 25u) {
                            /* Slash/Collision_projectile.gml: Grenade, PopoNade & CarThrow batted at speed 12! */
                            other->vx = cosf(ref_rad) * 12.0f;
                            other->vy = -sinf(ref_rad) * 12.0f;
                            other->friction = 0.1f;
                            if (other->hostile == 19u) {
                                other->visual_kind = 19u;
                                other->hostile = 0u;
                                other->lifetime_ticks = 60u;
                            } else if (other->hostile == 17u || other->hostile == 25u) {
                                other->visual_kind = 17u;
                                other->hostile = 0u;
                                other->damage = 20.0f;
                            }
                            other->age_frames = 0u;
                        } else if (other->hostile == 12u || other->hostile == 23u || other->hostile == 24u) {
                            /* JockRocket/Create_0.gml:7 & IDPDRocket/Create_0.gml:6 typ=2 -> destroyed & explodes on melee! */
                            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                            if (ex) {
                                memset(ex, 0, sizeof(*ex));
                                ex->x = other->x; ex->y = other->y;
                                ex->life_frames = 23u; ex->bullet_hit = other->hostile == 23u ? 11u : 3u;
                            }
                            release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                        } else if (other->hostile == 21u) {
                            /* BigGuardianBullet: destroyed by melee before splitting + 50% scrDrop(50,0)! */
                            if (!game->debug_map_active)
                                (void)nt_game_spawn_enemy_drop(game, "Guardian",
                                    other->x, other->y, nt_rng_next(&game->rng));
                            release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                        } else if (other->hostile == 4u || other->hostile == 6u ||
                            other->hostile == 14u || other->hostile == 15u || other->hostile == 22u) {
                            /* typ=2 destructibles: EnemyBullet2 (green), FiredMaggot, GuardianBullet, ExploGuardianBullet, TrapFire. */
                            release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                        } else {
                            /* typ=1 deflectables: keep exact original sprite (visual_kind)! */
                            const float rspd = fmaxf(5.0f, hypotf(other->vx, other->vy) * 1.2f);
                            other->vx = cosf(ref_rad) * rspd;
                            other->vy = -sinf(ref_rad) * rspd;
                            other->visual_kind = other->hostile;
                            other->hostile = 0u;
                            other->damage = other->damage > 0.0f ? other->damage * 2.0f : 6.0f;
                        }
                    }
                }
            }
        }
        if (p->hostile == 8u || p->visual_kind == 8u) {
            /* EnemyBullet3/Create_0.gml:4: friction = 0.6; fades out when slow! */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.6f) {
                p->vx *= (spd - 0.6f) / spd;
                p->vy *= (spd - 0.6f) / spd;
            } else {
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                continue;
            }
            if (spd < 1.5f) {
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                continue;
            }
        }
        if (p->hostile == 20u) {
            /* EnemyFlak (BuffGator): friction 0.4; bursts into 16 EnemyBullet3 when slow! */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.4f) { p->vx *= (spd - 0.4f) / spd; p->vy *= (spd - 0.4f) / spd; }
            else {
                unsigned s;
                for (s = 0; s < 16u; ++s)
                    (void)queue_hostile_projectile(game, p->x, p->y,
                        rng_range(&game->rng, 0.0f, 360.0f),
                        rng_range(&game->rng, 8.0f, 12.0f), 2.0f, 8u);
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                continue;
            }
        }
        if (p->hostile == 21u && p->age_frames >= 70u) {
            /* BigGuardianBullet (CrownGuardian): bursts into 4x7 GuardianBullets on expiry/wall! */
            unsigned r, s;
            for (r = 0; r < 4u; ++r)
                for (s = 0; s < 7u; ++s)
                    (void)queue_hostile_projectile(game, p->x, p->y,
                        (float)s * (360.0f / 7.0f) + (float)r * 12.0f,
                        2.0f + (float)r * 0.6f, 5.0f, 14u);
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue;
        }
        if (p->grenade && p->age_frames >= 60u) {
            activate_area_effect(p, false); /* Grenade/Alarm_0 + Destroy; Explosion source data. */
            continue;
        }
        {
            /* objects/TrapFire/TrapFire.yy:44 + EnemyBullet1: mskEnemyBullet1 is symmetric (3,2,3,2),
               NOT horizontal Bullet1 (7,8,3,2) which clipped TrapFire Left/Right into Trap's own 16x16 Wall! */
            static const float enemy_bullet_mask[4] = { 3.0f, 2.0f, 3.0f, 2.0f };
            extent = p->hostile ? enemy_bullet_mask :
                (p->bolt ? nt_special_projectile_mask_extents[0] :
                (p->grenade ? nt_special_projectile_mask_extents[1] :
                (p->plasma ? nt_special_projectile_mask_extents[2] :
                    nt_bullet_mask_extents[p->bouncing ? 1 : 0])));
        }
        nx = p->x + p->vx; ny = p->y + p->vy;
        distance = sqrtf(p->vx * p->vx + p->vy * p->vy);
        samples = (unsigned)ceilf(distance);
        if (!samples) samples = 1u;
            if (p->bouncing || p->grenade) {
            bool hit_x = false, hit_y = false;
            for (sample = 1; sample <= samples; ++sample) {
                const float t = (float)sample / (float)samples;
                if (!(game->debug_map_active && !p->hostile) &&
                    projectile_wall_at(game, p->x + p->vx * t, p->y, extent)) { hit_x = true; break; }
            }
            for (sample = 1; sample <= samples; ++sample) {
                const float t = (float)sample / (float)samples;
                const float sx = hit_x ? p->x : nx;
                if (!(game->debug_map_active && !p->hostile) &&
                    projectile_wall_at(game, sx, p->y + p->vy * t, extent)) { hit_y = true; break; }
            }
            if (!hit_x && !hit_y) { p->x = nx; p->y = ny; }
            else {
                if (hit_x) p->vx = -p->vx; else p->x = nx;
                if (hit_y) p->vy = -p->vy; else p->y = ny;
                old_speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
                new_speed = p->grenade ? old_speed * 0.6f :
                    old_speed * 0.8f + p->wallbounce;
                if (new_speed > 16.0f) new_speed = 16.0f;
                if (!p->grenade) p->wallbounce *= 0.95f;
                if (old_speed > 0.0f) {
                    p->vx *= new_speed / old_speed;
                    p->vy *= new_speed / old_speed;
                }
            }
        } else {
            bool wall = false;
            for (sample = 1; sample <= samples; ++sample) {
                const float t = (float)sample / (float)samples;
                if (!(game->debug_map_active && !p->hostile) && projectile_wall_at(game, p->x + p->vx * t,
                    p->y + p->vy * t, extent)) { wall = true; break; }
            }
            if (wall) {
                const float contact = (float)(sample > 0u ? sample - 1u : 0u) /
                    (float)samples;
                p->x += p->vx * contact;
                p->y += p->vy * contact;
                if (p->slash) {
                    /* Slash/Collision_Wall.gml: stops at wall, does NOT destroy early. */
                    p->vx = p->vy = 0.0f;
                    continue;
                }
                if (p->bolt) {
                    p->vx = p->vy = 0.0f;
                    p->stuck = 1u;
                    p->age_frames = 0u;
                    continue;
                }
                if (p->plasma) {
                    p->visual_scale -= 0.1f; /* PlasmaBall/Collision_Wall.gml */
                    if (p->visual_scale <= 0.5f) {
                        activate_area_effect(p, true); /* PlasmaBall/Destroy -> PlasmaImpact. */
                        continue;
                    }
                    continue;
                }
                if (p->hostile == 6u) {
                    (void)nt_game_spawn_enemy(game, "Maggot", p->x, p->y,
                        game->rng.state ^ p->age_frames);
                } else if (p->hostile == 20u) {
                    unsigned s;
                    for (s = 0; s < 16u; ++s)
                        (void)queue_hostile_projectile(game, p->x, p->y,
                            rng_range(&game->rng, 0.0f, 360.0f),
                            rng_range(&game->rng, 8.0f, 12.0f), 2.0f, 8u);
                } else if (p->hostile == 21u) {
                    unsigned r, s;
                    for (r = 0; r < 4u; ++r)
                        for (s = 0; s < 7u; ++s)
                            (void)queue_hostile_projectile(game, p->x, p->y,
                                (float)s * (360.0f / 7.0f) + (float)r * 12.0f,
                                2.0f + (float)r * 0.6f, 5.0f, 14u);
                } else if (p->hostile == 12u || p->hostile == 17u || p->hostile == 23u ||
                    p->hostile == 24u || p->hostile == 25u) {
                    /* JockRocket (12), CarThrow (17), IDPDRocket (23): explode & destroy terrain! */
                    NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (ex) {
                        memset(ex, 0, sizeof(*ex));
                        ex->x = p->x; ex->y = p->y;
                        ex->life_frames = 23u;
                        ex->bullet_hit = p->hostile == 23u ? 11u : 3u;
                    }
                    clear_walls_radius(game, p->x, p->y, 28.0f);
                }
                release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                continue;
            }
            p->x = nx; p->y = ny;
        }
        if (p->hostile) {
            const NtEntity *player = nt_game_player(game);
            const float hit_rad = (p->hostile == 17u || p->hostile == 25u) ? 11.0f : ((p->hostile == 12u || p->hostile == 23u || p->hostile == 24u) ? 10.0f : 8.0f);
            const bool use_dummy = (game->debug_map_active && game->debug_dummy_x > 1.0f);
            const float tx = use_dummy ? game->debug_dummy_x : (player ? player->x : 0.0f);
            const float ty = use_dummy ? game->debug_dummy_y : (player ? player->y : 0.0f);
            bool hit_target = false;
            if (use_dummy || player) {
                /* Check both endpoint and midpoint along step so fast projectiles (CarThrow spd 12) never tunnel. */
                const float mx = p->x - p->vx * 0.5f;
                const float my = p->y - p->vy * 0.5f;
                hit_target = (hypotf(tx - p->x, ty - p->y) <= hit_rad) ||
                             (hypotf(tx - mx, ty - my) <= hit_rad);
            }
            if (hit_target) {
                if (p->hostile == 6u) {
                    (void)nt_game_spawn_enemy(game, "Maggot", p->x, p->y,
                        game->rng.state ^ p->age_frames);
                } else if (p->hostile == 12u || p->hostile == 17u || p->hostile == 23u ||
                    p->hostile == 24u || p->hostile == 25u) {
                    /* CarThrow (17), JockRocket (12), IDPDRocket (23): explode on hit! */
                    if (use_dummy) {
                        int k, count = (p->hostile == 17u || p->hostile == 25u) ? 4 : 1;
                        for (k = 0; k < count; ++k) {
                            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                            if (ex) {
                                memset(ex, 0, sizeof(*ex));
                                ex->x = p->x + (count > 1 ? rng_range(&game->rng, -3.0f, 3.0f) : 0.0f);
                                ex->y = p->y + (count > 1 ? rng_range(&game->rng, -3.0f, 3.0f) : 0.0f);
                                ex->life_frames = 23u;
                                ex->bullet_hit = p->hostile == 23u ? 11u : 3u;
                            }
                        }
                    } else {
                        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 5.0f, p->hostile == 23u ? 2u : 0u);
                        if (p->hostile == 17u || p->hostile == 25u) {
                            int k;
                            for (k = 0; k < 3; ++k) {
                                NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                                if (ex) {
                                    memset(ex, 0, sizeof(*ex));
                                    ex->x = p->x + rng_range(&game->rng, -3.0f, 3.0f);
                                    ex->y = p->y + rng_range(&game->rng, -3.0f, 3.0f);
                                    ex->life_frames = 23u;
                                    ex->bullet_hit = 3u;
                                }
                            }
                        }
                    }
                } else if (p->hostile == 19u) {
                    NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (ex) {
                        memset(ex, 0, sizeof(*ex));
                        ex->x = p->x; ex->y = p->y;
                        ex->life_frames = 20u;
                        ex->bullet_hit = 11u; /* PopoExplosion */
                    }
                } else if (p->hostile == 20u) {
                    unsigned s;
                    for (s = 0; s < 16u; ++s)
                        (void)queue_hostile_projectile(game, p->x, p->y,
                            rng_range(&game->rng, 0.0f, 360.0f),
                            rng_range(&game->rng, 8.0f, 12.0f), 2.0f, 8u);
                } else if (p->hostile == 21u) {
                    unsigned r, s;
                    for (r = 0; r < 4u; ++r)
                        for (s = 0; s < 7u; ++s)
                            (void)queue_hostile_projectile(game, p->x, p->y,
                                (float)s * (360.0f / 7.0f) + (float)r * 12.0f,
                                2.0f + (float)r * 0.6f, 5.0f, 14u);
                } else if (!use_dummy) {
                    (void)nt_game_damage_player(game, p->damage,
                        atan2f(-(ty - p->y), tx - p->x) * 180.0f / NT_PI);
                }
                release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                continue;
            }
            /* GML team rules: props (team=0) damaged by all; IDPD (team=3) & normal enemies (team=1) damage each other! */
            {
                const bool popo_proj = is_idpd_projectile(p->hostile);
                size_t ei;
                bool hit_other = false;
                for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                    NtGameEnemy *target = &game->enemy_storage[ei];
                    NtEntity *te;
                    bool can_hit;
                    if (!game->enemy_used[ei] || !target->active || target->dead || !target->source) continue;
                    can_hit = target->is_prop ||
                        (popo_proj ? !is_idpd_enemy(target->source->name) : is_idpd_enemy(target->source->name));
                    if (!can_hit) continue;
                    te = nt_entity_get(&game->entities, target->entity);
                    if (!te || te->state != NT_ENTITY_ALIVE) continue;
                    if (p->x >= te->x - target->mask_left && p->x <= te->x + target->mask_right &&
                        p->y >= te->y - target->mask_top && p->y <= te->y + target->mask_bottom) {
                        (void)nt_game_damage_enemy(game, target->entity, p->damage > 0.0f ? p->damage : 1.0f,
                            p->knockback, atan2f(-p->vy, p->vx) * 180.0f / NT_PI);
                        hit_other = true;
                        break;
                    }
                }
                if (hit_other) {
                    release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                    continue;
                }
            }
        } else {
            /* Sweep fast player projectiles across midpoint + endpoint so they never tunnel! */
            bool hit_any = false;
            if (distance > 8.0f && !p->slash) {
                const float end_x = p->x, end_y = p->y;
                p->x = end_x - p->vx * 0.5f;
                p->y = end_y - p->vy * 0.5f;
                hit_any = projectile_hit_enemy(game, p);
                if (!hit_any) { p->x = end_x; p->y = end_y; hit_any = projectile_hit_enemy(game, p); }
            } else {
                hit_any = projectile_hit_enemy(game, p);
            }
            if (hit_any) {
            if (p->plasma) {
                p->visual_scale -= 0.1f; /* scr_projectile_generic_plasma_hit */
                p->x -= p->vx;
                p->y -= p->vy;
                if (p->visual_scale > 0.5f) continue;
                activate_area_effect(p, true);
                continue;
            }
            if (p->grenade) {
                activate_area_effect(p, false);
                continue;
            }
            if (p->bolt && p->hit_targets) {
                /* High-HP target pins a BoltStick at the enemy; low-HP target pierced. */
                size_t target_index;
                for (target_index = 0; target_index < NT_GAME_ENEMY_CAPACITY; ++target_index)
                    if (p->hit_targets & (UINT64_C(1) << target_index)) break;
                if (target_index < NT_GAME_ENEMY_CAPACITY && game->enemy_used[target_index]) {
                    const NtGameEnemy *target = &game->enemy_storage[target_index];
                    const NtEntity *target_entity = nt_entity_get_const(&game->entities, target->entity);
                    if (target_entity && target_entity->hp > 0) {
                        p->x = target_entity->x;
                        p->y = target_entity->y;
                    }
                }
            }
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            continue;
            }
        }
        if (p->bouncing || p->grenade) {
            float speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
            /* GML built-in friction is applied each simulation frame. */
            if (speed > 0.0f) {
                if (p->grenade && p->age_frames >= 6u) p->friction = 0.4f;
                const float friction = p->grenade ? p->friction : NT_BULLET2_FRICTION;
                const float reduced = speed > friction ? speed - friction : 0.0f;
                p->vx *= reduced / speed;
                p->vy *= reduced / speed;
                speed = reduced;
            }
            if (p->bouncing && !p->grenade) {
                if (speed < 6.0f && !p->fading) {
                    p->fading = 1u;
                    p->fade_progress = 0.0f;
                }
                if (p->fading) {
                    p->fade_progress += nt_projectile_visual_data.bullet2_fade_speed;
                    if (p->fade_progress >= nt_projectile_visual_data.bullet2_fade_frames) {
                        /* Bullet2 Other_7 destroys only after spr_fade ends. */
                        release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                        continue;
                    }
                }
            }
        }
    }
}

static void clear_level_transients(NtGame *game)
{
    size_t i;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game->projectile_used[i]) release_projectile(game, i, PROJECTILE_DESTROY_LEVEL);
    game->clearing_enemies = true;
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i) {
        NtEntity *entity = &game->entities.entities[i];
        NtEntityHandle h = { (uint16_t)i, entity->generation };
        if (entity->state == NT_ENTITY_ALIVE &&
            entity->type == NT_GAME_ENTITY_TYPE_MAGGOT)
            (void)nt_entity_destroy(&game->entities, h, game);
    }
    game->clearing_enemies = false;
    (void)nt_spawn_queue_init(&game->enemy_spawn_queue,
        game->enemy_spawn_storage, NT_GAME_SPAWN_QUEUE_CAPACITY);
    memset(game->corpse_storage, 0, sizeof(game->corpse_storage));
    memset(game->pending_maggot_bursts, 0, sizeof(game->pending_maggot_bursts));
    game->corpse_ring.next = game->corpse_ring.count = 0;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        NtHandle h = { (uint16_t)i, game->pickup_generations[i] };
        if (nt_pool_release(&game->pickup_pool, h)) ++game->pickups_cleared_on_level;
    }
    memset(game->decor_storage, 0, sizeof(game->decor_storage));
    game->decor_ring.next = 0;
    game->decor_ring.count = 0;
    memset(game->pending_pickup_storage, 0, sizeof(game->pending_pickup_storage));
    game->pending_pickup_head = game->pending_pickup_count = 0;
    memset(game->opened_chests, 0, sizeof(game->opened_chests));
    game->opened_chest_count = 0u;
    game->portal_active = game->portal_entering = game->portal_transition_ready = false;
    game->portal_spawn_ticks = game->portal_entry_ticks = 0;
    game->portal_disappear_ticks = 0;
    game->portal_animation_ticks = 0;
    game->portal_entry_rotation = 0.0f;
    game->portal_candidate_delay = 0;
    game->portal_candidate_valid = false;
    game->portal_terrain_tiles_destroyed = 0u;
    game->portal_player_hidden = false;
    game->portal_sucking = false;
}

static void restart_simple_level(NtGame *game)
{
    size_t i;
    NtEntity *player;
    if (!game) return;
    game->restarting_level = true;
    clear_level_transients(game);
    player = nt_entity_get(&game->entities, game->player);
    if (player) {
        player->x = game->level_start_x; player->y = game->level_start_y;
        player->vx = player->vy = 0.0f;
        player->hp = (int16_t)game->player_max_hp;
    }
    game->player_animation_state = NT_GAME_STATE_IDLE;
    game->player_image_index = 0.0f;
    game->player_invulnerability_ticks = 0;
    game->player_death_animation_ticks = 0;
    game->game_over = false;
    game->weapon_index = 0u;
    game->secondary_weapon_id = 0u;
    game->reload_frames = 0u;
    game->secondary_reload_frames = 0u;
    game->primary_cursed = 0u;
    game->secondary_cursed = 0u;
    game->nochest = 0u;
    game->noradch = 0u;
    game->same_weapons_for = 0u;
    game->level_hard = 0u;
    game->last_weapon_sig_a = 0u;
    game->last_weapon_sig_b = 0u;
    memset(game->ammo, 0, sizeof(game->ammo));
    game->ammo[1] = (uint16_t)((nt_base_character.base_bullet_ammo +
        nt_base_character.fish_bullet_bonus) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
    for (i = 0; i < game->initial_enemy_spawn_count; ++i) {
        const NtGameEnemySpawn spawn = game->initial_enemy_spawns[i];
        (void)spawn_enemy_with_flags(game, spawn.name ? spawn.name : "Maggot",
            spawn.x, spawn.y, spawn.seed, spawn.flags);
    }
    game->restarting_level = false;
    ++game->level_restarts;
}

bool nt_game_damage_player(NtGame *game, float damage, float knockback_direction)
{
    NtEntity *player;
    if (!game || game->debug_map_active || game->debug_run_godmode ||
        game->portal_entering || damage <= 0.0f ||
        game->player_invulnerability_ticks) return false;
    player = nt_entity_get(&game->entities, game->player);
    if (!player || player->hp <= 0) return false;
    player->hp = (int16_t)((float)player->hp - damage);
    game->player_animation_state = NT_GAME_STATE_HURT;
    game->player_image_index = 0.0f; /* scr_hit/scr_hit.gml:24-25 */
    game->player_invulnerability_ticks = 6u; /* scr_hit.gml:15-20 */
    player->vx += cosf(knockback_direction * NT_PI / 180.0f) * 4.0f;
    player->vy -= sinf(knockback_direction * NT_PI / 180.0f) * 4.0f;
    if (player->hp <= 0) {
        /* Player/Create_0 image_speed 0.4 + sprMutant1Dead length are generated data. */
        game->player_death_animation_ticks = nt_base_character.death_animation_ticks;
        ++game->player_deaths;
    }
    return true;
}

static void resolve_enemy_player_contacts(NtGame *game)
{
    uint8_t visited[NT_GAME_ENEMY_CAPACITY] = {0};
    int cx, cy, ox, oy;
    NtEntity *player = nt_entity_get(&game->entities, game->player);
    if (!player || !game->map_width || !game->map_height) return;
    if (game->debug_map_active) {
        /* In Debug Map, Exploder & SuperFrog still detonate on contact with the dummy
           (Exploder/Collision_Player.gml:4-5, SuperFrog/Collision_Player.gml:1-2). */
        size_t i;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            NtGameEnemy *enemy = &game->enemy_storage[i];
            NtEntity *entity;
            if (!game->enemy_used[i] || !enemy->active || enemy->dead || !enemy->source) continue;
            if (strcmp(enemy->source->name, "Exploder") != 0 &&
                strcmp(enemy->source->name, "SuperFrog") != 0) continue;
            entity = nt_entity_get(&game->entities, enemy->entity);
            if (!entity) continue;
            if (entity->x + enemy->mask_right >= game->debug_dummy_x - nt_player_mask_extents[0] &&
                entity->x - enemy->mask_left <= game->debug_dummy_x + nt_player_mask_extents[1] &&
                entity->y + enemy->mask_bottom >= game->debug_dummy_y - nt_player_mask_extents[2] &&
                entity->y - enemy->mask_top <= game->debug_dummy_y + nt_player_mask_extents[3]) {
                (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f);
            }
        }
        return;
    }
    cx = (int)floorf(player->x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(player->y / NT_GAME_TILE_SIZE);
    for (oy = -1; oy <= 1; ++oy) for (ox = -1; ox <= 1; ++ox) {
      const int tx = cx + ox, ty = cy + oy;
      int16_t slot;
      if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
      slot = game->enemy_grid_heads[(size_t)ty * game->map_width + (size_t)tx];
      while (slot >= 0) {
        const size_t i = (size_t)slot;
        NtHandle pool_handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        bool overlap;
        slot = game->enemy_grid_next[i];
        if (visited[i] || !game->enemy_used[i]) continue;
        visited[i] = 1u;
        pool_handle.index = (uint16_t)i;
        pool_handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, pool_handle);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!enemy || !entity) continue;
        overlap = entity->x + enemy->mask_right >= player->x - nt_player_mask_extents[0] &&
            entity->x - enemy->mask_left <= player->x + nt_player_mask_extents[1] &&
            entity->y + enemy->mask_bottom >= player->y - nt_player_mask_extents[2] &&
            entity->y - enemy->mask_top <= player->y + nt_player_mask_extents[3];
        if (!overlap) continue;
        if (enemy->source && (strcmp(enemy->source->name, "Exploder") == 0 ||
            strcmp(enemy->source->name, "SuperFrog") == 0)) {
            /* Exploder/Collision_Player.gml:4-5 & SuperFrog/Collision_Player.gml:1-2:
               event_inherited() contact damage, then hp = 0 (instant detonation!). */
            if (enemy->melee_damage > 0.0f && enemy->can_melee &&
                !game->player_invulnerability_ticks) {
                const float angle = atan2f(entity->y - player->y,
                    entity->x - player->x) * 180.0f / NT_PI;
                (void)nt_game_damage_player(game, enemy->melee_damage, angle);
            }
            (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f);
            if (player->hp <= 0) return;
            continue;
        }
        if (enemy->melee_damage > 0.0f && enemy->can_melee &&
            !game->player_invulnerability_ticks) {
            const float angle = atan2f(entity->y - player->y,
                entity->x - player->x) * 180.0f / NT_PI;
            if (!nt_game_damage_player(game, enemy->melee_damage, angle)) return;
            enemy->can_melee = 0u;
            enemy->melee_cooldown_ticks = 30u; /* enemy/Collision_Player.gml:12-13 */
            entity->vx += cosf(angle * NT_PI / 180.0f); /* size<=2 push, same event */
            entity->vy -= sinf(angle * NT_PI / 180.0f);
            if (player->hp <= 0) return;
        }
        if (enemy->melee_damage > 0.0f && !game->player_invulnerability_ticks &&
            player->hp <= 0) return;
      }
    }
}

static bool spawn_enemy_with_flags(NtGame *game, const char *name, float x,
    float y, uint32_t seed, uint16_t flags)
{
    NtGameEnemy *enemy = NULL;
    const NtEnemyData *data = enemy_data_named(name);
    NtHandle pool_handle;
    NtEntityHandle entity_handle;
    NtEntity *entity;
    NtEntityOps ops;
    NtRng local_rng;
    if (!game || !data || (!data->enemy_object && !(flags & NT_SPAWN_FLAG_PROP))) return false;
    pool_handle = nt_pool_alloc(&game->enemy_pool, (void **)&enemy);
    if (pool_handle.index == UINT16_MAX || !enemy) {
        size_t index;
        NtSpawnRequest request;
        if (game->servicing_enemy_queue) return false;
        for (index = 0; index < nt_area1_enemy_count; ++index)
            if (&nt_area1_enemy_data[index] == data) break;
        if (index >= nt_area1_enemy_count || x > INT16_MAX || y > INT16_MAX ||
            x < INT16_MIN || y < INT16_MIN) return false;
        request.kind = (uint16_t)index; request.flags = flags;
        request.x = (int16_t)x; request.y = (int16_t)y; request.seed = seed;
        if (!nt_spawn_queue_push(&game->enemy_spawn_queue, request)) {
            ++game->enemy_spawn_failures;
            return false;
        }
        if (flags & NT_SPAWN_FLAG_PROP)
            nt_spawn_queue_enemy_removed(&game->enemy_spawn_queue);
        return true;
    }
    ops.update = enemy_update; ops.draw = enemy_draw; ops.destroy = enemy_destroy;
    if (!nt_entity_register_type(&game->entities, NT_GAME_ENTITY_TYPE_MAGGOT, ops)) {
        (void)nt_pool_release(&game->enemy_pool, pool_handle);
        return false;
    }
    entity_handle = nt_entity_create(&game->entities, NT_GAME_ENTITY_TYPE_MAGGOT);
    entity = nt_entity_get(&game->entities, entity_handle);
    if (!entity) {
        (void)nt_pool_release(&game->enemy_pool, pool_handle);
        return false;
    }
    memset(enemy, 0, sizeof(*enemy));
    enemy->entity = entity_handle;
    enemy->source = data;
    enemy->drop_seed = seed;
    enemy->max_hp = data->max_hp;
    enemy->melee_damage = data->melee_damage;
    enemy->mask_left = data->mask_left; enemy->mask_right = data->mask_right;
    enemy->mask_top = data->mask_top; enemy->mask_bottom = data->mask_bottom;
    enemy->active = 1u;
    enemy->animation_state = NT_GAME_STATE_IDLE;
    enemy->can_melee = 1u;
    enemy->give_kill = (flags & NT_SPAWN_FLAG_NO_KILL_CREDIT) ? 0u : 1u;
    enemy->is_prop = (flags & NT_SPAWN_FLAG_PROP) ? 1u : 0u;
    memcpy(entity->user.bytes, &pool_handle.index, sizeof(pool_handle.index));
    memcpy(entity->user.bytes + sizeof(pool_handle.index), &pool_handle.generation,
        sizeof(pool_handle.generation));
    entity->x = x; entity->y = y;
    entity->hp = (int16_t)data->max_hp; /* generated Create_0.gml value; loop scaling excluded */
    /* Prevent enemies from spawning directly stacked on top of each other. */
    if (!game->debug_map_active && game->tiles) {
        size_t e_i;
        bool overlaps = false;
        for (e_i = 0; e_i < NT_GAME_ENEMY_CAPACITY; ++e_i) {
            const NtGameEnemy *other = &game->enemy_storage[e_i];
            const NtEntity *oe;
            if (!game->enemy_used[e_i] || other == enemy || !other->active) continue;
            oe = nt_entity_get_const(&game->entities, other->entity);
            if (oe && hypotf(oe->x - entity->x, oe->y - entity->y) < 14.0f) {
                overlaps = true;
                break;
            }
        }
        if (overlaps) {
            static const float radii[2] = { 16.0f, 24.0f };
            size_t r_i, a_i;
            bool placed_free = false;
            for (r_i = 0; r_i < 2u && !placed_free; ++r_i) {
                for (a_i = 0; a_i < 8u && !placed_free; ++a_i) {
                    const float ang = (float)a_i * (NT_PI * 0.25f);
                    const float tx = x + cosf(ang) * radii[r_i];
                    const float ty = y - sinf(ang) * radii[r_i];
                    bool taken = false;
                    if (enemy_blocked(game, enemy, tx, ty)) continue;
                    for (e_i = 0; e_i < NT_GAME_ENEMY_CAPACITY; ++e_i) {
                        const NtGameEnemy *other = &game->enemy_storage[e_i];
                        const NtEntity *oe;
                        if (!game->enemy_used[e_i] || other == enemy || !other->active) continue;
                        oe = nt_entity_get_const(&game->entities, other->entity);
                        if (oe && hypotf(oe->x - tx, oe->y - ty) < 14.0f) { taken = true; break; }
                    }
                    if (!taken) { entity->x = tx; entity->y = ty; placed_free = true; }
                }
            }
        }
    }
    nt_rng_seed(&local_rng, seed);
    enemy->facing = nt_rng_bounded(&local_rng, 2u) ? 1 : -1;
    enemy->weapon_flip = data->weapon_flip ? data->weapon_flip : 1;
    if (data->weapon_angle_min != 0.0f || data->weapon_angle_max != 0.0f)
        enemy->weapon_angle_offset = rng_range(&local_rng, data->weapon_angle_min,
            data->weapon_angle_max);
    if (flags & NT_SPAWN_FLAG_MAGGOT_BURST) {
        const uint32_t child_index = (uint32_t)((flags >> 8) & 7u);
        const uint32_t parent_seed = seed - child_index * 0x9E3779B9u;
        NtRng burst_rng;
        float angle;
        nt_rng_seed(&burst_rng, parent_seed ^ 0xC001D00Du);
        angle = (float)nt_rng_bounded(&burst_rng, 36000u) / 100.0f +
            (float)child_index * 60.0f;
        entity->vx = cosf(angle * NT_PI / 180.0f) * 4.0f;
        entity->vy = -sinf(angle * NT_PI / 180.0f) * 4.0f;
    }
    enemy->alarm_ticks = (uint16_t)(nt_rng_next(&local_rng) % 90u + 90u);
    enemy->wander_angle = (float)(nt_rng_next(&local_rng) % 360u);
    if (strcmp(name, "Maggot") == 0) enemy->alarm_ticks = (uint16_t)(30u + nt_rng_next(&local_rng) % 21u);
    if (strcmp(name, "BigMaggot") == 0) enemy->alarm_ticks = (uint16_t)(45u + nt_rng_next(&local_rng) % 10u); /* BigMaggot/Create_0.gml:19 */
    if (strcmp(name, "JungleFly") == 0) enemy->alarm_ticks = (uint16_t)(50u + nt_rng_next(&local_rng) % 10u); /* Create_0.gml:24 */
    if (strcmp(name, "Mimic") == 0 || strcmp(name, "WepMimic") == 0 ||
        strcmp(name, "SuperMimic") == 0) {
        size_t profile;
        for (profile = 0; profile < nt_chest_data_count; ++profile) {
            if (strcmp(nt_chest_data[profile].name, name) == 0) {
                const uint16_t span = nt_chest_data[profile].reveal_max -
                    nt_chest_data[profile].reveal_min;
                enemy->alarm_ticks = (uint16_t)(nt_chest_data[profile].reveal_min +
                    (span ? nt_rng_bounded(&local_rng, (uint32_t)span + 1u) : 0u));
                break;
            }
        }
    }
    if (strcmp(name, "Bandit") == 0) enemy->alarm_ticks = (uint16_t)(30u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:24 */
    if (strcmp(name, "Sniper") == 0) enemy->alarm_ticks = (uint16_t)(60u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:19 */
    if (strcmp(name, "MeleeBandit") == 0) {
        enemy->alarm_ticks = game->debug_map_active ? 30u : (uint16_t)(90u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:19 */
        if (game->debug_map_active || (nt_rng_next(&local_rng) % 2u == 0u)) enemy->rage = 2u; /* MeleeFake ambush */
    }
    if (strcmp(name, "JungleAssassin") == 0) {
        enemy->alarm_ticks = game->debug_map_active ? 30u : 60u;
        enemy->rage = 2u; /* JungleAssassinHide ambush */
    }
    if (strcmp(name, "Turret") == 0) {
        /* BecomeTurret starts underground (rage=2), pops up with sprTurretAppear (rage=1) -> active (rage=0). */
        enemy->rage = 2u;
        enemy->alarm_ticks = game->debug_map_active ? 15u : (uint16_t)(60u + nt_rng_next(&local_rng) % 60u);
    }
    if (strcmp(name, "Ratking") == 0) enemy->alarm_ticks = (uint16_t)(1u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:22 */
    if (strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0) enemy->ammo = 10u;
    if (strcmp(name, "JungleFly") == 0) enemy->ammo = 3u; /* JungleFly/Create_0.gml: ammo=3 */
    if (strcmp(name, "SnowBotCar") == 0) enemy->ammo = 1u; /* Starts carrying car */
    if (strcmp(name, "Jock") == 0) enemy->ammo = 5u; /* Jock/Create_0.gml:22 */
    if (strcmp(name, "Turtle") == 0) enemy->melee_damage = 0.0f; /* Turtle/Other_10.gml:6-8: 4 only while spinning */
    if (strcmp(name, "PopoFreak") == 0 && !game->debug_map_active)
        clear_walls_radius(game, entity->x, entity->y, 16.0f); /* PopoFreak/Create_0.gml:21: PortalClear */
    if (strcmp(name, "Salamander") == 0) enemy->weapon_angle_offset = rng_range(&game->rng, 0.0f, 6.2f); /* Salamander/Create_0.gml:5 */
    if (!(flags & NT_SPAWN_FLAG_NO_KILL_CREDIT) && !game->restarting_level &&
        game->initial_enemy_spawn_count < NT_GAME_INITIAL_ENEMY_CAPACITY) {
        NtGameEnemySpawn *spawn = &game->initial_enemy_spawns[game->initial_enemy_spawn_count++];
        spawn->name = data->name; spawn->x = x; spawn->y = y; spawn->seed = seed;
        spawn->flags = flags;
    }
    if (!game->servicing_enemy_queue && !enemy->is_prop &&
        !(strcmp(name, "Turret") == 0 && enemy->rage == 2u))
        nt_spawn_queue_enemy_added(&game->enemy_spawn_queue);
    return true;
}

bool nt_game_spawn_enemy(NtGame *game, const char *name, float x, float y,
    uint32_t seed)
{
    /* Barrel, GoldBarrel, RadChest, RadMaggotChest are destructible props/canisters. */
    const bool is_prop = name && (strcmp(name, "Barrel") == 0 ||
        strcmp(name, "GoldBarrel") == 0 || strcmp(name, "ToxicBarrel") == 0 ||
        strcmp(name, "RadChest") == 0 || strcmp(name, "RadChestBig") == 0 ||
        strcmp(name, "RadMaggotChest") == 0 ||
        strcmp(name, "SnowMan") == 0 || strcmp(name, "WaterMine") == 0);
    const uint16_t flags = is_prop ? NT_SPAWN_FLAG_PROP : 0u;
    return spawn_enemy_with_flags(game, name, x, y, seed, flags);
}

bool nt_game_spawn_maggot(NtGame *game, float x, float y, uint32_t seed)
{
    return nt_game_spawn_enemy(game, "Maggot", x, y, seed);
}

size_t nt_game_live_enemies(const NtGame *game)
{
    size_t i, count = 0u;
    if (!game) return 0u;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        if (game->enemy_used[i] && game->enemy_storage[i].active &&
            !game->enemy_storage[i].dead && !game->enemy_storage[i].is_prop)
            ++count;
    }
    return count;
}

uint32_t nt_game_logical_enemies(const NtGame *game)
{
    return game ? game->enemy_spawn_queue.logical_enemies : 0u;
}

size_t nt_game_queued_enemies(const NtGame *game)
{
    return game ? game->enemy_spawn_queue.count : 0u;
}

static void service_enemy_queue(NtGame *game)
{
    NtSpawnRequest request;
    if (!game || !game->enemy_spawn_queue.count ||
        game->enemy_pool.live >= NT_GAME_ENEMY_CAPACITY) return;
    if (!nt_spawn_queue_pop(&game->enemy_spawn_queue, &request)) return;
    if (request.kind >= nt_area1_enemy_count) {
        nt_spawn_queue_enemy_removed(&game->enemy_spawn_queue);
        ++game->enemy_spawn_failures;
        return;
    }
    game->servicing_enemy_queue = true;
    if (!spawn_enemy_with_flags(game, nt_area1_enemy_data[request.kind].name,
            request.x, request.y, request.seed, request.flags)) {
        /* Restore the request without changing the logical total. */
        game->enemy_spawn_queue.head = (game->enemy_spawn_queue.head +
            game->enemy_spawn_queue.capacity - 1u) % game->enemy_spawn_queue.capacity;
        game->enemy_spawn_queue.entries[game->enemy_spawn_queue.head] = request;
        ++game->enemy_spawn_queue.count;
        ++game->enemy_spawn_failures;
    }
    game->servicing_enemy_queue = false;
}

static void service_maggot_bursts(NtGame *game)
{
    size_t i;
    if (!game) return;
    for (i = 0; i < NT_GAME_SPAWN_QUEUE_CAPACITY; ++i) {
        NtGamePendingMaggotBurst *burst = &game->pending_maggot_bursts[i];
        unsigned child;
        if (!burst->active) continue;
        if (burst->ticks) --burst->ticks;
        if (burst->ticks) continue;
        /* MaggotExplosion/Alarm_0.gml:1-12 creates six, +60 degrees each. */
        for (child = 0; child < 6u; ++child)
            (void)spawn_enemy_with_flags(game, "Maggot", burst->x, burst->y,
                burst->seed + child * 0x9E3779B9u,
                NT_SPAWN_FLAG_NO_KILL_CREDIT | NT_SPAWN_FLAG_MAGGOT_BURST |
                (uint16_t)(child << 8));
        burst->active = 0u;
    }
}

bool nt_game_spawn_area1_population(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t width, uint16_t subarea, uint16_t loops,
    uint32_t seed)
{
    size_t placed = 0, used_count = 0, used[8];
    NtRng rng;
    /* hard=0: floor is tested while enemy_count < 3 in scrPopulate:183-190.
       A single scrPopEnemies branch can request three Bandits, so the per-floor
       burst can take the population above that threshold, as in the source. */
    const unsigned cap = 3u;
    unsigned floor_calls = 0;
    if (!game || !flags || !width || !count || subarea < 1u || subarea > 3u)
        return false;
    nt_rng_seed(&rng, seed);
    game->current_subarea = (uint8_t)subarea;
    while (floor_calls < cap && nt_game_logical_enemies(game) < cap) {
        size_t i, valid_count = 0, rank, cell = count;
        int x, y;
        uint32_t branch_roll;
        bool spawn_barrel = false;
        size_t choice_index;
        const NtEnemySpawnChoice *choice = NULL;
        const NtEntity *player = nt_game_player(game);
        for (i = 0; i < count; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t j;
            bool used_cell = false;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || i >= (size_t)game->map_width * game->map_height ||
                game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            for (j = 0; j < used_count; ++j) if (used[j] == i) used_cell = true;
            if (!used_cell) ++valid_count;
        }
        if (!valid_count) break;
        rank = nt_rng_bounded(&rng, (uint32_t)valid_count);
        for (i = 0; i < count; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t j;
            bool used_cell = false;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || i >= (size_t)game->map_width * game->map_height ||
                game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            for (j = 0; j < used_count; ++j) if (used[j] == i) used_cell = true;
            if (used_cell) continue;
            if (!rank--) { cell = i; break; }
        }
        if (cell == count) break;
        if (used_count < sizeof(used) / sizeof(used[0])) used[used_count++] = cell;
        ++floor_calls;
        i = cell;
        x = (int)(i % width); y = (int)(i / width);
        /* GML styleb = !rng_float(...,6), and rng_next_float divides by
           rng_m-1 (2147483647): true only when the generation RNG returns 0.
           C uses an independent RNG and per-candidate sampling because the
           generated map does not retain FloorMaker ownership. */
        if (nt_rng_bounded(&rng, 2147483647u) == 0u) {
            const uint32_t styleb_weight = nt_rng_bounded(&rng, 4u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index)
                if (strstr(nt_area1_spawn_choices[choice_index].condition, "styleb") &&
                    nt_area1_spawn_choices[choice_index].weight_index == styleb_weight) {
                    choice = &nt_area1_spawn_choices[choice_index]; break;
                }
        } else if (loops && nt_rng_bounded(&rng, 1000u) <
                (loops <= 2u ? loops * 250u :
                    (unsigned)(((uint32_t)(loops - 1u) * 1000u) / loops))) {
            const uint32_t loop_weight = nt_rng_bounded(&rng, 9u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index)
                if (nt_area1_spawn_choices[choice_index].branch == 0u &&
                    nt_area1_spawn_choices[choice_index].weight_index == loop_weight) {
                    choice = &nt_area1_spawn_choices[choice_index]; break;
                }
        } else if ((branch_roll = nt_rng_bounded(&rng, 7u)) == 0u) {
            /* GML random(7)<1 branch: MaggotSpawn/Scorpion. */
            {
              uint32_t weighted = nt_rng_bounded(&rng, 2u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index) {
                const NtEnemySpawnChoice *candidate = &nt_area1_spawn_choices[choice_index];
                if (strstr(candidate->condition, "random(7)") &&
                    candidate->weight_index == weighted) {
                    choice = candidate; break;
                }
            }
            }
        } else if (nt_rng_bounded(&rng, 30u) == 0u) {
            /* scrPopEnemies.gml:30-35 creates one Barrel and three Bandits. */
            spawn_barrel = true;
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index)
                if (strcmp(nt_area1_spawn_choices[choice_index].enemy_name, "Bandit") == 0 &&
                    strstr(nt_area1_spawn_choices[choice_index].condition, "random(30)")) {
                    choice = &nt_area1_spawn_choices[choice_index]; break;
                }
        } else {
            /* Default weighted list is generated from scrPopEnemies.gml. */
            const uint32_t weighted = nt_rng_bounded(&rng, 8u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index) {
                const NtEnemySpawnChoice *candidate = &nt_area1_spawn_choices[choice_index];
                if (strcmp(candidate->condition, "else") == 0 &&
                    candidate->weight_index == weighted) { choice = candidate; break; }
            }
        }
        if (!choice || choice->subarea_min > subarea || choice->subarea_max < subarea)
            continue;
        {
            unsigned repeats = choice->calls_per_floor;
            if (spawn_barrel)
                (void)spawn_enemy_with_flags(game, "Barrel",
                    (float)x * NT_GAME_TILE_SIZE + 16.0f,
                    (float)y * NT_GAME_TILE_SIZE + 16.0f,
                    nt_rng_next(&rng), NT_SPAWN_FLAG_PROP | NT_SPAWN_FLAG_NO_KILL_CREDIT);
            while (repeats-- && placed < NT_GAME_INITIAL_ENEMY_CAPACITY) {
                const char *enemy_name = choice->enemy_name;
            const float px = (float)x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
            const float py = (float)y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                if (strcmp(enemy_name, "Scorpion") == 0 && subarea > 1u &&
                    nt_rng_bounded(&rng, 30u) < (1u + (unsigned)loops * 5u)) {
                    size_t variant;
                    for (variant = 0; variant < nt_area1_spawn_choice_count; ++variant)
                        if (strcmp(nt_area1_spawn_choices[variant].enemy_name, "GoldScorpion") == 0 &&
                            nt_area1_spawn_choices[variant].subarea_min <= subarea) {
                            enemy_name = nt_area1_spawn_choices[variant].enemy_name;
                            break;
                        }
                }
                /* __spawn uses bbox_center + orandom(2); xorshift is a documented
                   deterministic approximation, not GameMaker's RNG sequence. */
                if (nt_game_spawn_enemy(game, enemy_name,
                        px + ((int)nt_rng_bounded(&rng, 5u) - 2),
                        py + ((int)nt_rng_bounded(&rng, 5u) - 2),
                        nt_rng_next(&rng) ^ (uint32_t)i)) ++placed;
            }
        }
    }
    return true;
}

static bool spawn_world_branch_at(NtGame *game, int16_t area_id,
    uint16_t subarea, uint16_t max_subarea, uint16_t loops,
    float px, float py, NtRng *rng)
{
    /* Select one matching branch from nt_world_spawn_choices (scrPopEnemies.gml). */
    const bool is_last = (subarea >= max_subarea);
    const bool use_loop = loops > 0u && nt_rng_bounded(rng, 1000u) <
        (loops <= 2u ? (unsigned)loops * 250u :
            (unsigned)(((uint32_t)(loops - 1u) * 1000u) / loops));
    /* FloorMaker/Create_0.gml:3: styleb = !rng_float(Generation, 6 - (area == 104 ? 4 : 0)). */
    const bool use_styleb = nt_rng_bounded(rng, area_id == 104 ? 2u : 6u) == 0u;
    uint16_t branches[16];
    uint16_t branch_weights[16];
    size_t branch_count = 0, i;
    int16_t chosen_branch = -1;
    uint16_t chosen_weight_count = 0;

    if ((area_id == 7 || area_id == 106) && is_last) return false; /* scrPopEnemies.gml:113,171 */
    if (area_id == 7 && nt_rng_next(rng) % 2u == 0u) return false; /* scrPopEnemies.gml:113 random(2) > 1 */
    if (area_id == 106 && nt_rng_bounded(rng, 12u) != 0u &&
        nt_game_logical_enemies(game) > 0u) return false; /* scrPopEnemies.gml:172 random(12) < 1 */
    if (area_id == 3 && (nt_rng_bounded(rng, 5u) >= 4u ||
        (is_last && nt_rng_bounded(rng, 2u) != 0u))) return false; /* scrPopEnemies.gml:57 */
    for (i = 0; i < nt_world_spawn_choice_count; ++i) {
        const NtWorldSpawnChoice *c = &nt_world_spawn_choices[i];
        size_t j;
        bool seen = false;
        if (c->area_id != area_id) continue;
        if (c->not_last && is_last) continue;
        for (j = 0; j < branch_count; ++j) if (branches[j] == c->branch) { seen = true; break; }
        if (!seen && branch_count < 16u) {
            branches[branch_count] = c->branch;
            branch_weights[branch_count] = c->weight_count;
            ++branch_count;
        }
    }
    if (!branch_count) return false;
    /* Match loop / styleb / chance branches in source order. */
    for (i = 0; i < branch_count; ++i) {
        size_t k;
        const NtWorldSpawnChoice *head = NULL;
        for (k = 0; k < nt_world_spawn_choice_count; ++k) {
            if (nt_world_spawn_choices[k].area_id == area_id &&
                nt_world_spawn_choices[k].branch == branches[i]) {
                head = &nt_world_spawn_choices[k];
                break;
            }
        }
        if (!head) continue;
        if (head->is_loop) {
            if (use_loop) { chosen_branch = (int16_t)branches[i]; chosen_weight_count = branch_weights[i]; break; }
            continue;
        }
        if (head->is_styleb) {
            if (use_styleb) { chosen_branch = (int16_t)branches[i]; chosen_weight_count = branch_weights[i]; break; }
            continue;
        }
        if (head->chance_den > 1u) {
            if (nt_rng_bounded(rng, head->chance_den) < head->chance_num) {
                chosen_branch = (int16_t)branches[i];
                chosen_weight_count = branch_weights[i];
                break;
            }
            continue;
        }
        chosen_branch = (int16_t)branches[i];
        chosen_weight_count = branch_weights[i];
        break;
    }
    /* Per scripts/scrPopEnemies/scrPopEnemies.gml, if all probabilistic if (random(...) < 1)
       branches miss and the area has no else branch (Palace, Labs, City, Caves, Scrapyards,
       Oasis, Mansion), NO enemy spawns on this tile. */
    if (chosen_branch < 0 || !chosen_weight_count) return false;
    {
        unsigned rep = 1u;
        bool any = false;
        /* Determine repeat count for this branch (e.g. Labs repeat(10), Mansion/Oasis repeat(3)). */
        for (i = 0; i < nt_world_spawn_choice_count; ++i) {
            const NtWorldSpawnChoice *c = &nt_world_spawn_choices[i];
            if (c->area_id == area_id && c->branch == (uint16_t)chosen_branch) {
                rep = c->calls_per_floor ? c->calls_per_floor : 1u;
                break;
            }
        }
        /* Desert scrPopEnemies.gml:30-35: random(30)<1 spawns 1 Barrel + 3 Bandits together. */
        if (area_id == 1 && chosen_branch == 3) {
            (void)nt_game_spawn_enemy(game, "Barrel", px, py, nt_rng_next(rng));
            for (i = 0; i < 3u; ++i) {
                if (nt_game_spawn_enemy(game, "Bandit",
                    px + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                    py + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                    nt_rng_next(rng))) any = true;
            }
            return any;
        }
        /* Re-roll weight_index on each iteration of repeat(rep) to match GML __spawn(...) inside repeat! */
        while (rep--) {
            const uint32_t pick = nt_rng_bounded(rng, chosen_weight_count);
            const NtWorldSpawnChoice *choice = NULL;
            const char *enemy_name;
            for (i = 0; i < nt_world_spawn_choice_count; ++i) {
                const NtWorldSpawnChoice *c = &nt_world_spawn_choices[i];
                if (c->area_id == area_id && c->branch == (uint16_t)chosen_branch &&
                    c->weight_index == pick) {
                    choice = c;
                    break;
                }
            }
            if (!choice) continue;
            enemy_name = choice->enemy_name;
            if (area_id == 1 && strcmp(enemy_name, "Scorpion") == 0 && subarea > 1u &&
                nt_rng_bounded(rng, 30u) < (1u + (unsigned)loops * 5u))
                enemy_name = "GoldScorpion";
            else if (area_id == 5 && strcmp(enemy_name, "SnowTank") == 0 && loops > 0u &&
                nt_rng_bounded(rng, 20u) == 0u)
                enemy_name = "GoldSnowTank";
            if (area_id == 7 && strcmp(enemy_name, "Grunt") == 0) {
                /* Palace scrPopEnemies.gml:120-122 -> IDPDSpawn blue portal! */
                NtGameShell *ip = (NtGameShell *)nt_ring_push(&game->decor_ring);
                memset(ip, 0, sizeof(*ip));
                ip->x = px; ip->y = py;
                ip->life_frames = 52u; /* 40 charge + 12 close (IDPDSpawn/Create+Alarm_0) */
                ip->bullet_hit = 12u;
                any = true;
            } else if (nt_game_spawn_enemy(game, enemy_name,
                px + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                py + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                nt_rng_next(rng))) any = true;
        }
        return any;
    }
}

static uint32_t area_gml_difficulty(int16_t area_id, uint16_t subarea, uint16_t loops)
{
    /* scripts/scrArea/scrArea.gml:170-178: scrAreaGetDifficulty(area, subarea, loops). */
    static const uint8_t max_sub[8] = {0u, 3u, 1u, 3u, 1u, 3u, 1u, 3u};
    uint32_t result = (uint32_t)(subarea ? subarea : 1u) + (uint32_t)loops * 16u;
    int base_area = area_id % 100;
    int n;
    if (base_area < 1) base_area = 1;
    if (base_area > 7) base_area = 7;
    for (n = 1; n < base_area; ++n) result += max_sub[n];
    return result;
}

bool nt_game_spawn_area_population(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t width, int16_t area_id, uint16_t subarea,
    uint16_t max_subarea, uint16_t loops, uint32_t seed)
{
    /* Follows scripts/scrPopulate/scrPopulate.gml:16-24,183-199 + scrAreaGetDifficulty:
       Pass 1: per-floor roll random(10 + hard) < hard at dist > 176 px (32x32 Floor bbox),
               skipping chest tiles (!place_meeting(x, y, __props)).
       Pass 2: enforce minimum enemy cap = 3 + floor(hard / 1.5). */
    const NtEntity *player;
    NtRng rng;
    const uint32_t hard = area_gml_difficulty(area_id, subarea, loops);
    const uint32_t min_cap = 3u + (hard * 2u) / 3u;
    const size_t limit = game && count < (size_t)game->map_width * game->map_height ?
        count : (game ? (size_t)game->map_width * game->map_height : 0u);
    size_t i, guard = 0;
    if (!game || !flags || !width || !limit) return false;
    /* Vault (100), Campfire (0), Crib (107) and Palace 7-3 / HQ final have no normal enemies. */
    if (area_id == 0 || area_id == 100 || area_id == 107 ||
        ((area_id == 7 || area_id == 106) && subarea >= max_subarea)) return true;
    nt_rng_seed(&rng, seed);
    game->current_subarea = (uint8_t)subarea;
    game->level_hard = (uint16_t)hard;
    player = nt_game_player(game);
    /* Pizza Sewers (102): scrPopulate.gml:259-269 spawns ONLY 4 Turtles + 1 Rat at furthest floor! */
    if (area_id == 102) {
        size_t best_cell = limit;
        float best_d = -1.0f;
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            float d;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            d = player ? hypotf(px - player->x, py - player->y) : 1.0f;
            if (d > best_d) { best_d = d; best_cell = i; }
        }
        if (best_cell < limit) {
            const float bx = (float)(best_cell % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float by = (float)(best_cell / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t t;
            for (t = 0; t < 4u; ++t)
                (void)nt_game_spawn_enemy(game, "Turtle",
                    bx + (float)((int)nt_rng_bounded(&rng, 5u) - 2),
                    by + (float)((int)nt_rng_bounded(&rng, 5u) - 2), nt_rng_next(&rng));
            (void)nt_game_spawn_enemy(game, "Rat", bx, by, nt_rng_next(&rng));
        }
        return true;
    }
    /* Count eligible enemy tiles and apply 3DS-calibrated population model adapted from
       scrPopulate.gml:19 (gradual scaling, >=28px spawn spacing to avoid stacking, and
       per-level 3DS ceiling below NT_GAME_ENEMY_CAPACITY to eliminate NtSpawnQueue pop-up). */
    {
        const size_t gml_eligible_ref = (area_id == 7 || area_id == 101 || area_id == 103) ? 70u : 55u;
        const uint32_t max_cap = (loops == 0u) ?
            (10u + hard < 22u ? 10u + hard : 22u) :
            (16u + hard + (uint32_t)loops * 2u < 28u ? 16u + hard + (uint32_t)loops * 2u : 28u);
        size_t eligible = 0u;
        uint32_t roll_den;
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 176.0f) continue;
            ++eligible;
        }
        roll_den = 20u + hard * 2u;
        if (eligible > gml_eligible_ref)
            roll_den = (uint32_t)(((uint64_t)roll_den * eligible) / gml_eligible_ref);
        /* Pass 1: scrPopulate.gml:19 (adapted for 3DS spacing & ceiling) */
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t pi, ei;
            bool blocked = false;
            if (nt_game_logical_enemies(game) >= max_cap) break;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 176.0f) continue; /* scrPopEnemies.gml:8 */
            for (pi = 0; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
                if (game->pickup_used[pi] && hypotf(game->pickup_storage[pi].x - px,
                    game->pickup_storage[pi].y - py) < 20.0f) { blocked = true; break; }
            }
            if (blocked) continue; /* scrPopulate.gml:21 !place_meeting(__props) */
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtEntity *ent;
                if (!game->enemy_used[ei] || !game->enemy_storage[ei].active ||
                    game->enemy_storage[ei].dead) continue;
                ent = nt_entity_get_const(&game->entities, game->enemy_storage[ei].entity);
                if (ent && hypotf(ent->x - px, ent->y - py) < 28.0f) { blocked = true; break; }
            }
            if (blocked) continue;
            if (nt_rng_bounded(&rng, roll_den) < hard) {
                (void)spawn_world_branch_at(game, area_id, subarea, max_subarea, loops, px, py, &rng);
            }
        }
    }
    /* Pass 2: scrPopulate.gml:183-191 minimum enemy cap (with >=28px spacing). */
    while (nt_game_logical_enemies(game) < min_cap && guard < 128u) {
        size_t valid = 0, pick, chosen = limit, ei;
        bool too_close = false;
        ++guard;
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            ++valid;
        }
        if (!valid) break;
        pick = nt_rng_bounded(&rng, (uint32_t)valid);
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            if (!pick--) { chosen = i; break; }
        }
        if (chosen == limit) break;
        {
            const float cx = (float)(chosen % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float cy = (float)(chosen / width) * NT_GAME_TILE_SIZE + 16.0f;
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtEntity *ent;
                if (!game->enemy_used[ei] || !game->enemy_storage[ei].active ||
                    game->enemy_storage[ei].dead) continue;
                ent = nt_entity_get_const(&game->entities, game->enemy_storage[ei].entity);
                if (ent && hypotf(ent->x - cx, ent->y - cy) < 28.0f) { too_close = true; break; }
            }
            if (too_close) continue;
            (void)spawn_world_branch_at(game, area_id, subarea, max_subarea, loops, cx, cy, &rng);
        }
    }
    /* Pass 3 (Loop only): scrPopulate.gml:288-305 enemy clusters (random(60) < loops -> repeat(3+loops)). */
    if (loops > 0u && area_id != 102) {
        size_t ei, snap_count = 0;
        const char *snap_names[NT_GAME_ENEMY_CAPACITY];
        float snap_x[NT_GAME_ENEMY_CAPACITY];
        float snap_y[NT_GAME_ENEMY_CAPACITY];
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            const NtGameEnemy *e = &game->enemy_storage[ei];
            const NtEntity *ent;
            const char *en;
            if (!game->enemy_used[ei] || !e->active || e->dead || e->is_prop || !e->source) continue;
            en = e->source->name;
            if (is_mimic_name(en) || strcmp(en, "MaggotSpawn") == 0 ||
                (strcmp(en, "Turret") == 0 && e->rage == 2u)) continue;
            ent = nt_entity_get_const(&game->entities, e->entity);
            if (!ent) continue;
            if (strcmp(en, "GoldScorpion") == 0) en = "Scorpion";
            else if (strcmp(en, "GoldSnowTank") == 0) en = "SnowTank";
            else if (strcmp(en, "LightningCrystal") == 0) en = "LaserCrystal";
            else if (strcmp(en, "BuffGator") == 0) en = "Gator";
            snap_names[snap_count] = en;
            snap_x[snap_count] = ent->x;
            snap_y[snap_count] = ent->y;
            ++snap_count;
        }
        for (ei = 0; ei < snap_count; ++ei) {
            unsigned c;
            if (nt_rng_bounded(&rng, 60u) >= (uint32_t)loops) continue;
            for (c = 0; c < 3u + (unsigned)loops; ++c) {
                (void)nt_game_spawn_enemy(game, snap_names[ei],
                    snap_x[ei] + (float)((int)nt_rng_bounded(&rng, 9u) - 4),
                    snap_y[ei] + (float)((int)nt_rng_bounded(&rng, 9u) - 4),
                    nt_rng_next(&rng));
            }
        }
    }
    /* Area 2 (Sewers): spawn 1-2 ToxicBarrel props (ToxicBarrel/Destroy_0 -> Explosion + ToxicGas). */
    if (area_id == 2) {
        size_t tbarrels = 0;
        for (i = 0; i < limit && tbarrels < 2u; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 176.0f) continue;
            if (nt_rng_bounded(&rng, 40u) == 0u) {
                if (spawn_enemy_with_flags(game, "ToxicBarrel", px, py,
                    nt_rng_next(&rng), NT_SPAWN_FLAG_PROP | NT_SPAWN_FLAG_NO_KILL_CREDIT))
                    ++tbarrels;
            }
        }
    }
    /* Area 5 (Frozen City): spawn 1-2 SnowMan props (SnowMan/Destroy_0 spawns 3 SnowBandits). */
    if (area_id == 5) {
        size_t snowmen = 0;
        for (i = 0; i < limit && snowmen < 2u; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 176.0f) continue;
            if (nt_rng_bounded(&rng, 45u) == 0u) {
                if (spawn_enemy_with_flags(game, "SnowMan", px, py,
                    nt_rng_next(&rng), NT_SPAWN_FLAG_PROP | NT_SPAWN_FLAG_NO_KILL_CREDIT))
                    ++snowmen;
            }
        }
    }
    /* Area 101 (Oasis): spawn 1-2 WaterMine props (WaterMine/Destroy_0 -> Explosion + 16 radial EnemyBullet3). */
    if (area_id == 101) {
        size_t mines = 0;
        for (i = 0; i < limit && mines < 2u; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 176.0f) continue;
            if (nt_rng_bounded(&rng, 45u) == 0u) {
                if (spawn_enemy_with_flags(game, "WaterMine", px, py,
                    nt_rng_next(&rng), NT_SPAWN_FLAG_PROP | NT_SPAWN_FLAG_NO_KILL_CREDIT))
                    ++mines;
            }
        }
    }
    return true;
}

size_t nt_game_memory_footprint_bytes(void)
{
    return sizeof(NtGame);
}

size_t nt_game_spawn_stress_area(NtGame *game, int16_t area_id, size_t count, uint32_t seed)
{
    size_t i, requested = 0;
    const char *enemy_name = "Maggot";
    if (!game || !game->map_width || !game->map_height) return 0;
    /* Pick a native enemy for area_id so stress-spawned enemies draw real sprites. */
    for (i = 0; i < nt_world_spawn_choice_count; ++i) {
        if (nt_world_spawn_choices[i].area_id == area_id &&
            !nt_world_spawn_choices[i].is_loop &&
            strcmp(nt_world_spawn_choices[i].enemy_name, "Barrel") != 0 &&
            strcmp(nt_world_spawn_choices[i].enemy_name, "GoldBarrel") != 0) {
            enemy_name = nt_world_spawn_choices[i].enemy_name;
            break;
        }
    }
    for (i = 0; i < count; ++i) {
        const size_t cell = (i * 17u + (seed % (game->map_width * game->map_height))) %
            ((size_t)game->map_width * game->map_height);
        const float x = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float y = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        if (game->tiles[cell] != NT_TILE_FLOOR) continue;
        if (nt_game_spawn_enemy(game, enemy_name, x, y, seed + (uint32_t)i)) ++requested;
    }
    game->enemy_stress_spawn_count += (uint16_t)(requested > UINT16_MAX ? UINT16_MAX : requested);
    return requested;
}

size_t nt_game_spawn_stress(NtGame *game, size_t count, uint32_t seed)
{
    return nt_game_spawn_stress_area(game, 1, count, seed);
}

static int weapon_index_by_id(uint16_t id)
{
    size_t i;
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == id) return (int)i;
    return -1;
}

static NtGamePickup *add_pickup_typed_ptr(NtGame *game, NtPickupType type,
    float x, float y, float interaction_radius, uint16_t weapon_id,
    int16_t amount, uint8_t ammo_type)
{
    NtGamePickup *pickup = NULL;
    NtHandle h;
    if (!game || type < NT_PICKUP_WEAPON || type > NT_PICKUP_GIANT_WEAPON_CHEST ||
        interaction_radius < 0.0f) return NULL;
    h = nt_pool_alloc(&game->pickup_pool, (void **)&pickup);
    if (h.index == UINT16_MAX || !pickup) {
        size_t tail;
        if (game->pending_pickup_count >= NT_GAME_PENDING_PICKUP_CAPACITY) return NULL;
        tail = (game->pending_pickup_head + game->pending_pickup_count) %
            NT_GAME_PENDING_PICKUP_CAPACITY;
        pickup = &game->pending_pickup_storage[tail];
        ++game->pending_pickup_count;
    }
    memset(pickup, 0, sizeof(*pickup));
    pickup->x = x; pickup->y = y; pickup->type = (uint8_t)type;
    pickup->interaction_radius = interaction_radius;
    pickup->weapon_id = weapon_id; pickup->amount = amount; pickup->active = 1u;
    pickup->ammo_type = ammo_type;
    pickup->visible = 1u;
    if (type == NT_PICKUP_AMMO || type == NT_PICKUP_HEALTH) {
        /* AmmoPickup/HPPickup Create + Alarm_0: initial alarm 200..230 at
           loop 0, followed by 31 two-tick blink alarms before destruction.
           Loop/custom-mode multipliers are not active in this build. */
        pickup->lifetime_ticks = (uint16_t)(262u +
            (game->rng.state % 31u));
        pickup->blink_ticks = 2u;
    }
    return pickup;
}

static bool add_pickup_typed(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount, uint8_t ammo_type)
{
    return add_pickup_typed_ptr(game, type, x, y, interaction_radius,
        weapon_id, amount, ammo_type) != NULL;
}

static bool spawn_weapon_pickup(NtGame *game, float x, float y,
    uint16_t weapon_id, bool has_ammo, bool cursed, bool scatter)
{
    NtGamePickup *p = add_pickup_typed_ptr(game, NT_PICKUP_WEAPON, x, y, 0.0f,
        weapon_id, 0, 0u);
    if (!p) return false;
    p->has_ammo = has_ammo ? 1u : 0u;
    p->cursed = cursed ? 1u : 0u;
    /* WepPickup/Create_0.gml:4-8: random angle, rotspeed, and scatter motion. */
    p->angle = rng_range(&game->rng, 0.0f, 360.0f);
    p->rotspeed = (nt_rng_bounded(&game->rng, 2u) ? 1.0f : -1.0f) *
        rng_range(&game->rng, 1.0f, 3.0f);
    if (scatter) {
        const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        const float spd = rng_range(&game->rng, 2.0f, 4.0f);
        p->vx = cosf(dir) * spd;
        p->vy = -sinf(dir) * spd;
    }
    return true;
}

static uint16_t decide_slice_weapon(NtGame *game, int extra)
{
    /* Adapted from scripts/scrDecideWep/scrDecideWep.gml:31-36 for the 7-weapon
       slice: excludes drop_area < 0 (Revolver) and avoids currently held weapons. */
    uint16_t candidates[16];
    size_t count = 0, i;
    const NtWeaponData *primary = current_weapon(game);
    const uint16_t held_a = primary ? primary->id : 0u;
    const uint16_t held_b = game ? game->secondary_weapon_id : 0u;
    const int max_hard = game ? (int)game->level_hard + extra : extra;
    for (i = 0; i < nt_slice_weapon_count && count < 16u; ++i) {
        const NtWeaponData *w = &nt_slice_weapons[i];
        if (w->drop_area < 0) continue;
        if (w->id == held_a || w->id == held_b) continue;
        if (w->drop_area <= max_hard) candidates[count++] = w->id;
    }
    if (!count) {
        for (i = 0; i < nt_slice_weapon_count && count < 16u; ++i) {
            const NtWeaponData *w = &nt_slice_weapons[i];
            if (w->drop_area < 0) continue;
            if (w->id == held_a || w->id == held_b) continue;
            candidates[count++] = w->id;
        }
    }
    if (!count) {
        for (i = 0; i < nt_slice_weapon_count && count < 16u; ++i)
            if (nt_slice_weapons[i].drop_area >= 0)
                candidates[count++] = nt_slice_weapons[i].id;
    }
    if (!count) return nt_slice_weapons[0].id;
    return candidates[nt_rng_bounded(&game->rng, (uint32_t)count)];
}

static uint8_t decide_ammo_type(NtGame *game, bool prioritize_primary)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:34-66 (scrAmmoDecideType). */
    const NtWeaponData *w1 = current_weapon(game);
    const NtWeaponData *w2 = game && game->secondary_weapon_id ?
        nt_weapon_by_id(game->secondary_weapon_id) : NULL;
    const uint8_t t1 = (w1 && w1->ammo_type >= 1u && w1->ammo_type <= 5u) ? w1->ammo_type : 0u;
    const uint8_t t2 = (w2 && w2->ammo_type >= 1u && w2->ammo_type <= 5u) ? w2->ammo_type : 0u;
    if (t1 && t2 && t1 != t2) {
        const float r1 = nt_ammo_type_capacity[t1] ?
            (float)game->ammo[t1] / (float)nt_ammo_type_capacity[t1] : 1.0f;
        const float r2 = nt_ammo_type_capacity[t2] ?
            (float)game->ammo[t2] / (float)nt_ammo_type_capacity[t2] : 1.0f;
        if (prioritize_primary && nt_rng_bounded(&game->rng, 2u) == 0u) return t1;
        return r1 <= r2 ? t1 : t2;
    }
    if (t1) return t1;
    if (t2) return t2;
    return (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
}

static uint8_t decide_ammo_type_mystery(NtGame *game)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:68-82 (scrAmmoDecideTypeMystery). */
    uint8_t types[5];
    size_t count = 0, t;
    for (t = 1u; t <= 5u; ++t)
        if (game->ammo[t] < nt_ammo_type_capacity[t]) types[count++] = (uint8_t)t;
    if (count) return types[nt_rng_bounded(&game->rng, (uint32_t)count)];
    return (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
}

static void grant_ammo_amount(NtGame *game, uint8_t ammo_type, uint16_t amount)
{
    uint16_t capacity;
    unsigned total;
    if (!game || ammo_type < 1u || ammo_type > 5u) return;
    capacity = nt_ammo_type_capacity[ammo_type];
    if (!capacity) return;
    total = (unsigned)game->ammo[ammo_type] + (unsigned)amount;
    game->ammo[ammo_type] = (uint16_t)(total > capacity ? capacity : total);
}

void nt_game_on_level_advance(NtGame *game, uint16_t next_area_id, uint16_t next_subarea)
{
    /* objects/GameCont/Other_5.gml:1-24 tracks nochest, same_weapons_for, hard. */
    size_t i;
    bool unopened_weapon_chest = false;
    const NtWeaponData *primary;
    uint16_t sig_a, sig_b;
    if (!game) return;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const uint8_t t = game->pickup_storage[i].type;
        if (t == NT_PICKUP_WEAPON_CHEST || t == NT_PICKUP_BIG_WEAPON_CHEST ||
            t == NT_PICKUP_CURSED_CHEST || t == NT_PICKUP_CURSED_BIG_CHEST) {
            unopened_weapon_chest = true;
            break;
        }
    }
    if (unopened_weapon_chest && !(next_area_id == 1u && next_subarea == 1u))
        ++game->nochest;
    /* GameCont/Other_5.gml:148-151: unbroken RadChest/RadChestBig/RadMaggotChest increments noradch! */
    {
        bool unbroken_rad = false;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *en = &game->enemy_storage[i];
            if (!game->enemy_used[i] || !en->active || en->dead || !en->source) continue;
            if (strcmp(en->source->name, "RadChest") == 0 ||
                strcmp(en->source->name, "RadChestBig") == 0 ||
                strcmp(en->source->name, "RadMaggotChest") == 0) {
                unbroken_rad = true;
                break;
            }
        }
        if (unbroken_rad) ++game->noradch;
        else game->noradch = 0u;
    }
    primary = current_weapon(game);
    sig_a = primary ? primary->id : 0u;
    sig_b = game->secondary_weapon_id;
    if (sig_a > sig_b) { uint16_t tmp = sig_a; sig_a = sig_b; sig_b = tmp; }
    if (sig_a == game->last_weapon_sig_a && sig_b == game->last_weapon_sig_b)
        ++game->same_weapons_for;
    else {
        game->same_weapons_for = 0u;
        game->last_weapon_sig_a = sig_a;
        game->last_weapon_sig_b = sig_b;
    }
    ++game->level_hard;
}

bool nt_game_add_pickup(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount)
{
    return add_pickup_typed(game, type, x, y, interaction_radius,
        weapon_id, amount, 0u);
}

static bool pick_chest_cell(const NtGame *game, const uint8_t *flags, size_t count,
    const size_t *used_cells, size_t used_count, NtRng *rng, size_t *out_cell)
{
    const NtEntity *player = nt_game_player(game);
    const size_t limit = count < (size_t)game->map_width * game->map_height ?
        count : (size_t)game->map_width * game->map_height;
    int pass;
    for (pass = 0; pass < 3; ++pass) {
        size_t i, best_count = 0, selected = limit;
        uint32_t best_distance = 0u;
        for (i = 0; i < limit; ++i) {
            uint32_t x, y, distance;
            size_t u;
            bool taken = false;
            if (pass == 0 && !(flags[i] & NT_CANDIDATE_CHEST)) continue;
            if (pass == 1 && !(flags[i] & NT_CANDIDATE_PROP)) continue;
            if (pass == 2 && (!game->tiles || game->tiles[i] != NT_TILE_FLOOR)) continue;
            for (u = 0; u < used_count; ++u) if (used_cells[u] == i) { taken = true; break; }
            if (taken) continue;
            x = (uint32_t)(i % game->map_width);
            y = (uint32_t)(i / game->map_width);
            for (u = 0; u < NT_GAME_PICKUP_CAPACITY; ++u) {
                const NtGamePickup *p = &game->pickup_storage[u];
                if (game->pickup_used[u] &&
                    fabsf(p->x - ((float)x * NT_GAME_TILE_SIZE + 16.0f)) < 1.0f &&
                    fabsf(p->y - ((float)y * NT_GAME_TILE_SIZE + 16.0f)) < 1.0f) {
                    taken = true; break;
                }
            }
            if (taken) continue;
            if (player && player->x >= 0.0f && player->y >= 0.0f) {
                const uint32_t px = (uint32_t)(player->x / NT_GAME_TILE_SIZE);
                const uint32_t py = (uint32_t)(player->y / NT_GAME_TILE_SIZE);
                const uint32_t dx = x > px ? x - px : px - x;
                const uint32_t dy = y > py ? y - py : py - y;
                distance = dx + dy;
            } else distance = (uint32_t)(i & 0xffffu);
            if (pass > 0 && distance <= 5u) continue;
            if (pass == 0) {
                if (distance > best_distance) {
                    best_distance = distance;
                    selected = i;
                    best_count = 1u;
                } else if (distance == best_distance &&
                    nt_rng_bounded(rng, (uint32_t)(++best_count)) == 0u) {
                    selected = i;
                }
            } else {
                if (distance >= best_distance) {
                    best_distance = distance;
                    selected = i;
                }
            }
        }
        if (selected < limit) {
            *out_cell = selected;
            return true;
        }
    }
    return false;
}

size_t nt_game_spawn_level_chests(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t area_id, uint16_t subarea, uint16_t max_subarea,
    uint16_t loops, uint32_t seed)
{
    size_t used_cells[4] = {0};
    size_t used_count = 0, spawned = 0, cell = 0;
    NtRng rng;
    const NtEntity *player;
    if (!game || !flags || !game->map_width || !game->map_height) return 0;
    /* scrPopChests.gml:9-23 + GenCont/Alarm_0.gml:21,45-48 suppresses normal chests in
       Vault, Campfire, and HQ final subarea. Palace 7-3 spawns fixed Weapon+Ammo chests below. */
    if (area_id == nt_chest_area_vault || area_id == nt_chest_area_campfire ||
        (area_id == nt_chest_area_hq && subarea >= max_subarea)) return 0;
    nt_rng_seed(&rng, seed);
    player = nt_game_player(game);
    /* GenCont/Destroy_0.gml:141-166: Palace 7-3 spawns WeaponChest at (10016-32, 10000)
       and AmmoChest at (10016+32, 10000) relative to Player spawn (10016, 10016). */
    if (area_id == nt_chest_area_palace && subarea >= max_subarea) {
        const float base_x = player ? player->x - 16.0f :
            (float)(game->map_width / 2u) * NT_GAME_TILE_SIZE;
        const float base_y = player ? player->y - 32.0f :
            (float)(game->map_height / 2u) * NT_GAME_TILE_SIZE;
        if (add_pickup_typed(game, NT_PICKUP_WEAPON_CHEST, base_x - 32.0f, base_y, 0.0f, 0u, 0, 0u))
            ++spawned;
        if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, base_x + 32.0f, base_y, 0.0f, 0u, 0, 0u))
            ++spawned;
        return spawned;
    }
    /* GenCont/Alarm_2.gml:68-69 spawns GiantWeaponChests in area_crib. */
    if (area_id == nt_chest_area_crib) {
        size_t k;
        for (k = 0; k < 2u; ++k) {
            if (!pick_chest_cell(game, flags, count, used_cells, used_count, &rng, &cell))
                break;
            used_cells[used_count++] = cell;
            if (add_pickup_typed(game, NT_PICKUP_GIANT_WEAPON_CHEST,
                (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f,
                (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f,
                0.0f, 0u, 0, 0u)) ++spawned;
        }
        return spawned;
    }
    /* 1) WeaponChest slot (scrPopChests.gml:3-69, 157-189). */
    if (pick_chest_cell(game, flags, count, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if (area_id == nt_chest_area_cursed_caves) {
            if (add_pickup_typed(game, NT_PICKUP_CURSED_BIG_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->nochest > 0u && nt_rng_bounded(&rng, 4u) < game->nochest) {
            if (add_pickup_typed(game, NT_PICKUP_BIG_WEAPON_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->same_weapons_for > 4u &&
            nt_rng_bounded(&rng, 100u) < (uint32_t)(game->same_weapons_for - 4u)) {
            if (nt_game_spawn_enemy(game, "WepMimic", cx, cy, nt_rng_next(&rng)))
                ++spawned;
        } else {
            if (add_pickup_typed(game, NT_PICKUP_WEAPON_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        }
    }
    /* 2) AmmoChest slot (scrPopChests.gml:3-69; AmmoChest/Create_0.gml:10-13). */
    if (pick_chest_cell(game, flags, count, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if ((area_id >= nt_chest_area_sewers || loops > 0u) &&
            nt_rng_bounded(&rng, 11u) == 0u) {
            if (nt_game_spawn_enemy(game, "Mimic", cx, cy, nt_rng_next(&rng)))
                ++spawned;
        } else if (!(area_id == nt_chest_area_palace && subarea == max_subarea) &&
            nt_rng_bounded(&rng, 4u) == 0u) {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST_MYSTERY, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        }
    }
    /* 3) Conditional HealthChest slot (scrPopChests.gml:100-110). */
    if (player && (float)player->hp < game->player_max_hp * 0.5f &&
        nt_rng_bounded(&rng, 2u) == 0u &&
        pick_chest_cell(game, flags, count, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if ((area_id >= nt_chest_area_sewers || loops >= 1u) &&
            nt_rng_bounded(&rng, 51u) == 0u) {
            if (nt_game_spawn_enemy(game, "SuperMimic", cx, cy, nt_rng_next(&rng)))
                ++spawned;
        } else {
            if (add_pickup_typed(game, NT_PICKUP_HEALTH_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        }
    }
    /* 4) RadChest / RadChestBig / RadMaggotChest canister (scrPopChests.gml:82-115). */
    if (pick_chest_cell(game, flags, count, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const char *canister;
        if (game->noradch > 0u) {
            /* scrPopChests.gml:84-95: skipping a RadChest upgrades the next level's canister to RadChestBig! */
            canister = "RadChestBig";
        } else if ((area_id == 1u || area_id == 2u) && nt_rng_bounded(&rng, 4u) == 0u) {
            canister = "RadMaggotChest";
        } else {
            canister = "RadChest";
        }
        (void)nt_game_spawn_enemy(game, canister, cx, cy, nt_rng_next(&rng));
    }
    return spawned;
}

bool nt_game_spawn_enemy_drop(NtGame *game, const char *enemy_name,
    float x, float y, uint32_t seed)
{
    size_t i;
    const NtEnemyDropData *drop = NULL;
    const NtWeaponData *w1, *w2;
    NtRng rng;
    float need = 0.0f, chance;
    uint8_t ammo_type;
    uint16_t ammo_amount, capacity;
    NtEntity *player;
    if (!game || !enemy_name) return false;
    for (i = 0; i < nt_area1_drop_count; ++i)
        if (strcmp(nt_area1_drop_data[i].enemy_name, enemy_name) == 0) {
            drop = &nt_area1_drop_data[i]; break;
        }
    /* Enemies without a scrDrop call (e.g. Maggot) do not use this path. */
    if (!drop) return false;
    player = nt_entity_get(&game->entities, game->player);
    if (!player) return false;
    w1 = current_weapon(game);
    w2 = game->secondary_weapon_id ? nt_weapon_by_id(game->secondary_weapon_id) : NULL;
    /* scrDrop.gml:35-56 sums ammo need across both weapon slots. */
    if (w1 && w1->ammo_type >= 1u && w1->ammo_type <= 5u && nt_ammo_type_capacity[w1->ammo_type]) {
        const float cap = (float)nt_ammo_type_capacity[w1->ammo_type];
        if ((float)game->ammo[w1->ammo_type] < cap * 0.2f) need += 0.75f;
        else if ((float)game->ammo[w1->ammo_type] > cap * 0.6f) need += 0.1f;
        else need += 0.5f;
    } else need += 0.5f;
    if (w2 && w2->ammo_type >= 1u && w2->ammo_type <= 5u && nt_ammo_type_capacity[w2->ammo_type]) {
        const float cap = (float)nt_ammo_type_capacity[w2->ammo_type];
        if ((float)game->ammo[w2->ammo_type] < cap * 0.2f) need += 0.75f;
        else if ((float)game->ammo[w2->ammo_type] > cap * 0.6f) need += 0.1f;
        else need += 0.5f;
    } else need += 0.5f;
    chance = drop->pickup_chance * need; /* scrDrop.gml:58; crowns/mutations excluded. */
    nt_rng_seed(&rng, seed);
    if ((float)(nt_rng_next(&rng) % 100u) < chance) {
        if (rng_unit(&rng) * nt_base_character.max_hp > player->hp &&
            nt_rng_next(&rng) % 3u < 2u && player->hp < (int16_t)nt_base_character.max_hp) {
            return nt_game_add_pickup(game, NT_PICKUP_HEALTH, x, y, 32.0f,
                0u, (int16_t)nt_area1_hp_pickup);
        }
        ammo_type = decide_ammo_type(game, true);
        capacity = ammo_type <= 5u ? nt_ammo_type_capacity[ammo_type] : 0u;
        ammo_amount = ammo_type <= 5u ? nt_ammo_type_pickup_amount[ammo_type] : 0u;
        if (!ammo_amount || !capacity || game->ammo[ammo_type] >= capacity)
            return false;
        return add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 32.0f, 0u,
            (int16_t)ammo_amount, ammo_type);
    }
    /* scrDrop.gml:77-90: enemy weapon drop. */
    if (drop->weapon_chance > 0.0f &&
        (float)(nt_rng_next(&rng) % 100u) < drop->weapon_chance) {
        const uint16_t wep_id = decide_slice_weapon(game, 0);
        return spawn_weapon_pickup(game, x, y, wep_id, true, false, true);
    }
    return false;
}

static void service_pending_pickup(NtGame *game)
{
    NtGamePickup *slot = NULL;
    NtHandle handle;
    if (!game || !game->pending_pickup_count) return;
    handle = nt_pool_alloc(&game->pickup_pool, (void **)&slot);
    if (handle.index == UINT16_MAX || !slot) return;
    *slot = game->pending_pickup_storage[game->pending_pickup_head];
    memset(&game->pending_pickup_storage[game->pending_pickup_head], 0,
        sizeof(game->pending_pickup_storage[game->pending_pickup_head]));
    game->pending_pickup_head = (game->pending_pickup_head + 1u) %
        NT_GAME_PENDING_PICKUP_CAPACITY;
    --game->pending_pickup_count;
}

void nt_game_set_portal_destination(NtGame *game, float x, float y)
{
    if (!game) return;
    /* Retained as a debug destination setter; never creates a portal by itself. */
    game->portal_x = x; game->portal_y = y;
}

static bool collect_pickup(NtGame *game, size_t nearest);

static void update_portal(NtGame *game)
{
    NtEntity *player;
    float dx, dy, distance, step;
    if (!game || game->debug_map_active) return;
    if (game->portal_active) ++game->portal_animation_ticks;
    if (!game->portal_active && game->portal_candidate_valid &&
        nt_game_logical_enemies(game) == 0u) {
        if (game->portal_candidate_corpse_index < NT_GAME_CORPSE_CAPACITY) {
            const NtGameCorpse *corpse = &game->corpse_storage[
                game->portal_candidate_corpse_index];
            if (corpse->active) {
                game->portal_candidate_x = corpse->x;
                game->portal_candidate_y = corpse->y;
            }
        }
        if (game->portal_candidate_delay) {
            --game->portal_candidate_delay;
            return;
        }
        game->portal_x = game->portal_candidate_x;
        game->portal_y = game->portal_candidate_y;
        game->portal_active = true;
        game->portal_spawn_ticks = 8u; /* sprPortalSpawn: 3 frames at image_speed .4. */
        game->portal_animation_ticks = 0u;
        portal_clear_overlapping_walls(game);
        /* Portal/Create_0.gml:14 PortalShock (radius ~72 px): open nearby chests & break RadChests! */
        {
            size_t pi, ei;
            for (pi = 0; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
                if (!game->pickup_used[pi] || !is_chest_pickup(game->pickup_storage[pi].type)) continue;
                if (hypotf(game->pickup_storage[pi].x - game->portal_x,
                    game->pickup_storage[pi].y - game->portal_y) <= 72.0f)
                    (void)collect_pickup(game, pi);
            }
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *ee;
                if (!game->enemy_used[ei] || !en->active || !en->is_prop || !en->source) continue;
                if (strcmp(en->source->name, "RadChest") != 0 &&
                    strcmp(en->source->name, "RadChestBig") != 0 &&
                    strcmp(en->source->name, "RadMaggotChest") != 0) continue;
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (ee && hypotf(ee->x - game->portal_x, ee->y - game->portal_y) <= 72.0f)
                    (void)nt_game_damage_enemy(game, en->entity, 999.0f, 0.0f, 0.0f);
            }
        }
    }
    if (!game->portal_active) return;
    if (game->portal_spawn_ticks) --game->portal_spawn_ticks;
    if (game->portal_spawn_ticks) return; /* Portal/Other_7.gml:1-12 */
    player = nt_entity_get(&game->entities, game->player);
    if (!player) return;
    if (game->portal_entering) {
        if (!game->portal_player_hidden && game->portal_entry_ticks) {
            float suck_dx = game->portal_x - player->x;
            float suck_dy = game->portal_y - player->y;
            float suck_distance = hypotf(suck_dx, suck_dy);
            --game->portal_entry_ticks;
            game->portal_entry_rotation -= 30.0f; /* Portal/Create_0.gml:43 */
            if (suck_distance > 0.0f) {
                const float suck_step = suck_distance > 5.0f ? 5.0f : suck_distance;
                const float next_x = player->x + suck_dx / suck_distance * suck_step;
                const float next_y = player->y + suck_dy / suck_distance * suck_step;
                if (!blocked(game, next_x, player->y)) player->x = next_x;
                if (!blocked(game, player->x, next_y)) player->y = next_y;
            }
            if (!game->portal_entry_ticks) {
                game->portal_player_hidden = true;
                game->portal_sucking = false;
                game->portal_disappear_ticks = 25u; /* sprPortalDisappear: 10 frames / .4 */
            }
            return;
        }
        if (game->portal_player_hidden && game->portal_disappear_ticks) {
            --game->portal_disappear_ticks;
            if (!game->portal_disappear_ticks) game->portal_transition_ready = true;
            return;
        }
        if (game->portal_transition_ready) return;
    }
    dx = game->portal_x - player->x; dy = game->portal_y - player->y;
    distance = hypotf(dx, dy);
    if (distance <= 48.0f) {
        game->portal_sucking = true;
        game->portal_entry_rotation -= 30.0f; /* GML turns Fish while inside half attraction radius. */
    } else {
        game->portal_sucking = false;
        game->portal_entry_rotation = 0.0f;
    }
    if (fabsf(dx) <= 16.0f + nt_player_mask_extents[0] &&
        fabsf(dy) <= 16.0f + nt_player_mask_extents[2]) {
        if (!game->portal_entering) {
            game->portal_entering = true;
            game->portal_entry_ticks = 31u; /* endgame=30 then Step hides only after decrement < 0. */
            game->portal_sucking = true;
        }
        return;
    }
    if (distance > 96.0f || distance == 0.0f ||
        enemy_line_blocked(game, player->x, player->y,
            game->portal_x, game->portal_y)) return;
    step = distance > 48.0f ? 2.0f : 5.0f; /* Portal/Create_0.gml:34-35 */
    player->x += dx / distance * step;
    player->y += dy / distance * step;
    if (fabsf(player->x - game->portal_x) <= 16.0f + nt_player_mask_extents[0] &&
        fabsf(player->y - game->portal_y) <= 16.0f + nt_player_mask_extents[2]) {
        if (!game->portal_entering) {
            game->portal_entering = true;
            game->portal_entry_ticks = 31u; /* endgame=30 then Step hides only after decrement < 0. */
            game->portal_sucking = true;
        }
    }
}

static void portal_clear_overlapping_walls(NtGame *game)
{
    /* Portal sprite source bbox is 32x32, centered (sprPortalSpawn.yy:5-8,20,27,92).
       Portal/Collision_Wall calls scrWallDestroy on each overlapping Wall. */
    int x0, x1, y0, y1, x, y;
    if (!game || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) {
        game->world_on_wall_destroy(game->world_cb_user, game->portal_x, game->portal_y, 28.0f);
    }
    x0 = (int)floorf((game->portal_x - 16.0f) / NT_GAME_TILE_SIZE);
    x1 = (int)floorf((game->portal_x + 15.999f) / NT_GAME_TILE_SIZE);
    y0 = (int)floorf((game->portal_y - 16.0f) / NT_GAME_TILE_SIZE);
    y1 = (int)floorf((game->portal_y + 15.999f) / NT_GAME_TILE_SIZE);
    for (y = y0; y <= y1; ++y) for (x = x0; x <= x1; ++x) {
        size_t tile_index;
        NtGameShell *floor_explosion;
        if (x < 0 || y < 0 || x >= game->map_width || y >= game->map_height) continue;
        tile_index = (size_t)y * game->map_width + (size_t)x;
        if (game->tiles[tile_index] != NT_TILE_WALL) continue;
        game->terrain_storage[tile_index] = NT_TILE_FLOOR;
        ++game->portal_terrain_tiles_destroyed;
        (void)floor_explosion;
    }
}

size_t nt_game_spawn_test_weapons(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t start_x, uint16_t start_y)
{
    static const char *const test_symbols[] = {
        "wep_revolver", "wep_machinegun", "wep_shotgun",
        "wep_crossbow", "wep_grenade_launcher", "wep_plasma_gun", "wep_shovel"
    };
    size_t placed = 0, k, best;
    if (!game || !flags || !game->map_width || !game->map_height) return 0;
    for (k = 0; k < sizeof(test_symbols) / sizeof(test_symbols[0]); ++k) {
        unsigned best_distance = UINT_MAX;
        size_t selected_cell = count;
        const NtWeaponData *fixture_weapon = NULL;
        size_t wi;
        for (wi = 0; wi < nt_slice_weapon_count; ++wi)
            if (strcmp(nt_slice_weapons[wi].symbol, test_symbols[k]) == 0) {
                fixture_weapon = &nt_slice_weapons[wi]; break;
            }
        if (!fixture_weapon) break;
        for (best = 0; best < count && best < (size_t)game->map_width * game->map_height; ++best) {
            unsigned x, y, d;
            bool occupied = false;
            size_t pickup_index;
            if (!(flags[best] & (NT_CANDIDATE_PROP | NT_CANDIDATE_CHEST))) continue;
            x = (unsigned)(best % game->map_width); y = (unsigned)(best / game->map_width);
            d = (x > start_x ? x - start_x : start_x - x) + (y > start_y ? y - start_y : start_y - y);
            for (pickup_index = 0; pickup_index < NT_GAME_PICKUP_CAPACITY; ++pickup_index) {
                const NtGamePickup *placed_pickup = &game->pickup_storage[pickup_index];
                const float px = (float)x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                const float py = (float)y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                if (game->pickup_used[pickup_index] && placed_pickup->type == NT_PICKUP_WEAPON &&
                    fabsf(placed_pickup->x - px) < 0.01f && fabsf(placed_pickup->y - py) < 0.01f) {
                    occupied = true;
                    break;
                }
            }
            if (!occupied && d < best_distance) {
                best_distance = d;
                selected_cell = best;
            }
        }
        if (selected_cell == count) break;
        if (!nt_game_add_pickup(game, NT_PICKUP_WEAPON,
            (float)(selected_cell % game->map_width) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            (float)(selected_cell / game->map_width) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            0.0f, fixture_weapon->id, 0)) break;
        ++placed;
    }
    return placed;
}

static void spawn_pickup_disappear(NtGame *game, const NtGamePickup *pickup)
{
    NtGameShell *effect = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (!effect) return;
    memset(effect, 0, sizeof(*effect));
    effect->x = pickup->x; effect->y = pickup->y;
    /* sprSmallChestFade has 5 frames; SmallChestPickup/Create_0.gml uses 0.4. */
    effect->life_frames = 13u;
    effect->bullet_hit = 2u;
}

static void spawn_chest_open(NtGame *game, const NtGamePickup *pickup)
{
    size_t i;
    const char *profile_name = chest_data_profile_name(pickup->type);
    uint16_t open_frames = 1u;
    NtGameShell *fx;
    for (i = 0; i < nt_chest_data_count; ++i)
        if (strcmp(nt_chest_data[i].name, profile_name) == 0) {
            open_frames = nt_chest_data[i].open_frames ? nt_chest_data[i].open_frames : 1u;
            break;
        }
    /* Persistent ChestOpen instance (objects/ChestOpen/Other_7.gml:1-2). */
    if (game->opened_chest_count < NT_GAME_OPENED_CHEST_CAPACITY) {
        NtGameOpenedChest *oc = &game->opened_chests[game->opened_chest_count++];
        oc->x = pickup->x;
        oc->y = pickup->y;
        oc->image_index = 0.0f;
        oc->frame_count = open_frames;
        oc->type = pickup->type;
        oc->active = 1u;
    }
    /* FXChestOpen burst (objects/FXChestOpen/Create_0.gml:1, 8 frames / 0.4 = 20 ticks). */
    fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (fx) {
        memset(fx, 0, sizeof(*fx));
        fx->x = pickup->x;
        fx->y = pickup->y;
        fx->bullet_hit = 6u;
        fx->life_frames = nt_chest_fx_open_ticks;
    }
}

static bool collect_pickup(NtGame *game, size_t nearest)
{
    if (!game || nearest >= NT_GAME_PICKUP_CAPACITY || !game->pickup_used[nearest]) return false;
    {
        NtGamePickup *p = &game->pickup_storage[nearest];
        if (is_chest_pickup(p->type)) {
            const float x = p->x, y = p->y;
            const uint8_t chest_type = p->type;
            size_t k;
            if (chest_type == NT_PICKUP_WEAPON_CHEST) {
                (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 0),
                    true, false, true);
            } else if (chest_type == NT_PICKUP_CURSED_CHEST) {
                (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 2),
                    true, true, true);
            } else if (chest_type == NT_PICKUP_BIG_WEAPON_CHEST) {
                game->nochest = 0u;
    game->noradch = 0u; /* objects/BigWeaponChest/Destroy_0.gml:1 */
                for (k = 0; k < 3u; ++k)
                    (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 0),
                        true, false, true);
            } else if (chest_type == NT_PICKUP_CURSED_BIG_CHEST) {
                game->nochest = 0u;
    game->noradch = 0u; /* objects/CursedBigChest/Destroy_0.gml:1 */
                for (k = 0; k < 3u; ++k)
                    (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 2),
                        true, true, true);
            } else if (chest_type == NT_PICKUP_GIANT_WEAPON_CHEST) {
                /* Adapted from 10 to 6 weapons to fit NT_GAME_PICKUP_CAPACITY (16). */
                for (k = 0; k < 6u; ++k)
                    (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 1),
                        true, false, true);
            } else if (chest_type == NT_PICKUP_AMMO_CHEST) {
                /* objects/AmmoChest/Destroy_0.gml:10-20 grants 2x scrAmmoDecideType directly. */
                for (k = 0; k < 2u; ++k) {
                    const uint8_t ammo_type = decide_ammo_type(game, true);
                    grant_ammo_amount(game, ammo_type, nt_ammo_type_pickup_amount[ammo_type]);
                }
            } else if (chest_type == NT_PICKUP_AMMO_CHEST_MYSTERY) {
                /* objects/AmmoChestMystery/Destroy_0.gml grants 3x mystery ammo directly. */
                for (k = 0; k < 3u; ++k) {
                    const uint8_t ammo_type = decide_ammo_type_mystery(game);
                    grant_ammo_amount(game, ammo_type, nt_ammo_type_pickup_amount[ammo_type]);
                }
            } else {
                size_t source_index;
                NtEntity *player = nt_entity_get(&game->entities, game->player);
                int16_t heal = 4;
                for (source_index = 0; source_index < nt_chest_data_count; ++source_index)
                    if (strcmp(nt_chest_data[source_index].name, "HealthChest") == 0) {
                        heal = nt_chest_data[source_index].contents_amount;
                        break;
                    }
                if (player && heal > 0) {
                    player->hp = (int16_t)(player->hp + heal);
                    if (player->hp > (int16_t)nt_base_character.max_hp)
                        player->hp = (int16_t)nt_base_character.max_hp;
                }
            }
            spawn_chest_open(game, p);
            {
                NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                (void)nt_pool_release(&game->pickup_pool, collected);
            }
            ++game->pickups_collected;
            return true;
        } else if (p->type == NT_PICKUP_WEAPON) {
            int next = weapon_index_by_id(p->weapon_id);
            const NtWeaponData *old = current_weapon(game);
            const uint8_t new_cursed = p->cursed;
            if (next < 0 || !old) return false;
            /* Cursed weapon lock (objects/Player/Collision_WepPickup.gml:14-18). */
            if (game->primary_cursed && !new_cursed && game->secondary_weapon_id != 0u)
                return false;
            /* First pickup of a fresh weapon grants 2x ammo pickup amount. */
            if (p->has_ammo) {
                const uint8_t ammo_type = nt_slice_weapons[next].ammo_type;
                if (ammo_type >= 1u && ammo_type <= 5u)
                    grant_ammo_amount(game, ammo_type,
                        (uint16_t)(2u * nt_ammo_type_pickup_amount[ammo_type]));
                p->has_ammo = 0u;
            }
            if (game->secondary_weapon_id == 0u) {
                /* Empty secondary slot: move primary to secondary and remove floor pickup. */
                game->secondary_weapon_id = old->id;
                game->secondary_reload_frames = game->reload_frames;
                game->secondary_cursed = game->primary_cursed;
                game->weapon_index = (size_t)next;
                game->reload_frames = 0u;
                game->primary_cursed = new_cursed;
                {
                    NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                    (void)nt_pool_release(&game->pickup_pool, collected);
                }
            } else {
                /* Both slots occupied (Player/Collision_WepPickup.gml:39-48):
                   drop old primary weapon onto the floor with slide + spin (scrWeaponPickupCreate)! */
                const uint8_t old_cursed = game->primary_cursed;
                const float toss_ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float toss_spd = rng_range(&game->rng, 2.0f, 4.0f);
                p->weapon_id = old->id;
                p->cursed = old_cursed;
                p->has_ammo = 0u;
                p->visible = 1u;
                p->active = 1u;
                p->image_index = 0.0f;
                p->vx = cosf(toss_ang) * toss_spd;
                p->vy = -sinf(toss_ang) * toss_spd;
                p->rotspeed = (nt_rng_bounded(&game->rng, 2u) == 0u) ? 1.0f : -1.0f;
                game->weapon_index = (size_t)next;
                game->reload_frames = 0u;
                game->primary_cursed = new_cursed;
            }
            ++game->pickups_collected;
            return true;
        } else if (p->type == NT_PICKUP_AMMO) {
            const NtWeaponData *w = current_weapon(game);
            const uint8_t type = p->ammo_type ? p->ammo_type : (w ? w->ammo_type : 0u);
            uint16_t capacity;
            if (type >= 6u) return false;
            capacity = nt_ammo_type_capacity[type];
            if (!capacity) return false;
            {
                unsigned amount = (unsigned)game->ammo[type] +
                    (p->amount > 0 ? (unsigned)p->amount : 0u);
                game->ammo[type] = (uint16_t)(amount > capacity ? capacity : amount);
            }
        } else if (p->type == NT_PICKUP_HEALTH) {
            NtEntity *mutable_player = nt_entity_get(&game->entities, game->player);
            if (!mutable_player) return false;
            mutable_player->hp += p->amount;
            if (mutable_player->hp > (int16_t)nt_base_character.max_hp)
                mutable_player->hp = (int16_t)nt_base_character.max_hp;
        } else return false;
        ++game->pickups_collected;
        spawn_pickup_disappear(game, p);
        {
            NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
            (void)nt_pool_release(&game->pickup_pool, collected);
        }
        return true;
    }
}

bool nt_game_pickup_nearest(NtGame *game)
{
    const NtEntity *player;
    size_t i, nearest = NT_GAME_PICKUP_CAPACITY;
    float nearest_d2 = 1.0e30f;
    if (!game || !NT_DEBUG_PICKUPS_WITH_B) return false;
    player = nt_game_player(game);
    if (!player) return false;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        float dx, dy, d2;
        if (p->type != NT_PICKUP_WEAPON) continue; /* Drops are automatic in the GML. */
        dx = p->x - player->x; dy = p->y - player->y; d2 = dx * dx + dy * dy;
        if (player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
            player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
            player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
            player->y - nt_player_mask_extents[2] <= p->y + 13.0f && d2 < nearest_d2) {
            nearest = i; nearest_d2 = d2;
        }
    }
    return nearest != NT_GAME_PICKUP_CAPACITY && collect_pickup(game, nearest);
}

static void update_drop_pickups(NtGame *game)
{
    const NtEntity *player = nt_game_player(game);
    size_t i;
    if (!game || !player) return;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        NtGamePickup *p;
        float dx, dy, distance, step_x, step_y;
        if (!game->pickup_used[i]) continue;
        p = &game->pickup_storage[i];
        if (p->type == NT_PICKUP_WEAPON) {
            /* WepPickup/Step_0.gml:4-7: 7-frame glint + sliding motion with friction 0.4. */
            float spd = hypotf(p->vx, p->vy);
            if (p->image_index < 1.0f)
                p->image_index += rng_range(&game->rng, 0.0f, 0.04f);
            else p->image_index += 0.4f;
            if (p->image_index >= 7.0f) p->image_index = 0.0f;
            if (spd > 0.0f) {
                const float nx = p->x + p->vx, ny = p->y + p->vy;
                if (blocked(game, nx, p->y)) p->vx = -p->vx;
                else p->x = nx;
                if (blocked(game, p->x, ny)) p->vy = -p->vy;
                else p->y = ny;
                p->angle += p->rotspeed * spd * 2.0f;
                if (spd <= 0.4f) p->vx = p->vy = 0.0f;
                else {
                    p->vx *= (spd - 0.4f) / spd;
                    p->vy *= (spd - 0.4f) / spd;
                }
            }
            /* Portal/Create_0.gml:47-50 + WepPickup/Collision_Portal.gml:4-6:
               attract WepPickup within 96 px toward Portal and carry absorbed weapons to next level! */
            if (game->portal_active && !game->portal_spawn_ticks) {
                const float pdx = game->portal_x - p->x, pdy = game->portal_y - p->y;
                const float pd = hypotf(pdx, pdy);
                if (pd <= 16.0f) {
                    if (game->persistent_wep_count < NT_GAME_PERSISTENT_WEP_CAPACITY) {
                        NtPersistentWep *pw = &game->persistent_weps[game->persistent_wep_count++];
                        pw->weapon_id = p->weapon_id;
                        pw->has_ammo = p->has_ammo;
                        pw->cursed = p->cursed;
                    }
                    {
                        NtHandle absorbed = { (uint16_t)i, game->pickup_generations[i] };
                        (void)nt_pool_release(&game->pickup_pool, absorbed);
                    }
                    continue;
                }
                if (pd <= 96.0f &&
                    !enemy_line_blocked(game, p->x, p->y, game->portal_x, game->portal_y)) {
                    const float pspd = pd > 48.0f ? 2.0f : 5.0f;
                    const float nx = p->x + (pdx / pd) * pspd;
                    const float ny = p->y + (pdy / pd) * pspd;
                    if (!blocked(game, nx, p->y)) p->x = nx;
                    if (!blocked(game, p->x, ny)) p->y = ny;
                    p->angle -= 15.0f * (p->rotspeed != 0.0f ? p->rotspeed : 1.0f);
                }
            }
            continue;
        }
        if (is_chest_pickup(p->type)) {
            const float cdx = player->x - p->x, cdy = player->y - p->y;
            const float radius = (p->type == NT_PICKUP_BIG_WEAPON_CHEST ||
                p->type == NT_PICKUP_CURSED_BIG_CHEST ||
                p->type == NT_PICKUP_GIANT_WEAPON_CHEST) ? 24.0f : 16.0f;
            if (p->image_index < 1.0f)
                p->image_index += rng_range(&game->rng, 0.0f, 0.04f);
            else p->image_index += 0.4f; /* chestprop/Step_0.gml:4-7 */
            if (p->image_index >= 7.0f) p->image_index = 0.0f;
            /* Chest Collision_Player events are automatic; button B is not used. */
            if (cdx * cdx + cdy * cdy <= radius * radius) (void)collect_pickup(game, i);
            continue;
        }
        if (p->lifetime_ticks) {
            --p->lifetime_ticks;
            if (p->lifetime_ticks <= 62u) {
                if (p->blink_ticks) --p->blink_ticks;
                if (!p->blink_ticks) {
                    p->visible = (uint8_t)!p->visible;
                    p->blink_ticks = 2u;
                }
            }
            if (!p->lifetime_ticks) {
                NtHandle expired = {(uint16_t)i, game->pickup_generations[i]};
                spawn_pickup_disappear(game, p);
                (void)nt_pool_release(&game->pickup_pool, expired);
                continue;
            }
        }
        p->image_index += 0.4f; /* AmmoPickup/HPPickup Step_0.gml:4-9 */
        dx = player->x - p->x; dy = player->y - p->y;
        distance = hypotf(dx, dy);
        /* AmmoPickup/HPPickup Step_0.gml:25-34,41-49: attract within 32,
           move 6 px/tick; a present portal attracts drops at any distance. */
        if (distance < 32.0f || game->portal_active) {
            if (distance > 0.0f) {
                step_x = dx * 6.0f / distance;
                step_y = dy * 6.0f / distance;
                if (!blocked(game, p->x + step_x, p->y)) p->x += step_x;
                if (!blocked(game, p->x, p->y + step_y)) p->y += step_y;
            }
        }
        dx = player->x - p->x; dy = player->y - p->y;
        /* Pickup sprite-mask extents are not generated yet; use a conservative
           contact threshold while preserving the source's collision-driven pickup. */
        if (dx * dx + dy * dy <= 8.0f * 8.0f) (void)collect_pickup(game, i);
    }
}

void nt_game_clear_transients(NtGame *game)
{
    if (game) clear_level_transients(game);
}

static void update_decor(NtGame *game)
{
    size_t i;
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        NtGameShell *shell;
        float speed, next_speed;
        shell = &game->decor_storage[i];
        if (!shell->life_frames || shell->age_frames >= shell->life_frames) continue;
        if (shell->bullet_hit == 3u && shell->age_frames == 0u) {
            size_t enemy_index;
            const NtEntity *player = nt_game_player(game);
            if (player && hypotf(player->x - shell->x, player->y - shell->y) <= 32.0f)
                (void)nt_game_damage_player(game, 5.0f,
                    atan2f(-(player->y - shell->y), player->x - shell->x) * 180.0f / NT_PI);
            for (enemy_index = 0; enemy_index < NT_GAME_ENEMY_CAPACITY; ++enemy_index) {
                NtGameEnemy *enemy = &game->enemy_storage[enemy_index];
                NtEntity *target;
                if (!game->enemy_used[enemy_index] || !enemy->active || enemy->dead) continue;
                target = nt_entity_get(&game->entities, enemy->entity);
                if (target && hypotf(target->x - shell->x, target->y - shell->y) <= 32.0f) {
                    const float angle = atan2f(-(target->y - shell->y), target->x - shell->x) * 180.0f / NT_PI;
                    (void)nt_game_damage_enemy(game, enemy->entity, 5.0f, 6.0f, angle);
                }
            }
        }
        if (shell->bullet_hit == 11u && shell->age_frames == 0u) {
            /* PopoExplosion/Create_0.gml:23: blue IDPD explosion, damage = 8! */
            size_t enemy_index;
            const NtEntity *player = nt_game_player(game);
            if (!game->debug_map_active && player && hypotf(player->x - shell->x, player->y - shell->y) <= 32.0f)
                (void)nt_game_damage_player(game, 8.0f,
                    atan2f(-(player->y - shell->y), player->x - shell->x) * 180.0f / NT_PI);
            for (enemy_index = 0; enemy_index < NT_GAME_ENEMY_CAPACITY; ++enemy_index) {
                NtGameEnemy *enemy = &game->enemy_storage[enemy_index];
                NtEntity *target;
                if (!game->enemy_used[enemy_index] || !enemy->active || enemy->dead) continue;
                target = nt_entity_get(&game->entities, enemy->entity);
                if (target && hypotf(target->x - shell->x, target->y - shell->y) <= 32.0f) {
                    const float angle = atan2f(-(target->y - shell->y), target->x - shell->x) * 180.0f / NT_PI;
                    (void)nt_game_damage_enemy(game, enemy->entity, 8.0f, 6.0f, angle);
                }
            }
        }
        if (shell->bullet_hit == 10u) {
            /* ToxicGas/Create_0.gml:8,20-22: drifts with friction 0.01, intangible first 10 ticks,
               then deals 1 dmg every 10 ticks to player & non-toxic-immune enemies. */
            shell->x += shell->vx; shell->y += shell->vy;
            shell->vx *= 0.98f; shell->vy *= 0.98f;
            if (shell->age_frames >= 10u && (shell->age_frames % 10u) == 0u) {
                const NtEntity *pl = nt_game_player(game);
                size_t ei;
                if (!game->debug_map_active && pl && hypotf(pl->x - shell->x, pl->y - shell->y) <= 14.0f)
                    (void)nt_game_damage_player(game, 1.0f, 0.0f);
                for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                    NtGameEnemy *en = &game->enemy_storage[ei];
                    NtEntity *et;
                    if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
                    et = nt_entity_get(&game->entities, en->entity);
                    if (!et) continue;
                    if (strcmp(en->source->name, "Exploder") == 0) {
                        /* Exploder/Collision_ToxicGas.gml:18-19: transforms into SuperFrog! */
                        if (hypotf(et->x - shell->x, et->y - shell->y) <= 16.0f) {
                            const NtEnemyData *sf = enemy_data_named("SuperFrog");
                            if (sf) {
                                en->source = sf;
                                et->hp = (int16_t)sf->max_hp;
                                en->max_hp = sf->max_hp;
                                en->melee_damage = sf->melee_damage;
                                en->rage = 0u;
                                en->alarm_ticks = 20u;
                                en->alarm2_ticks = 3u;
                            }
                        }
                        continue;
                    }
                    if (strcmp(en->source->name, "SuperFrog") == 0 ||
                        strcmp(en->source->name, "FrogEgg") == 0 ||
                        strcmp(en->source->name, "ToxicBarrel") == 0) continue;
                    if (hypotf(et->x - shell->x, et->y - shell->y) <= 14.0f)
                        (void)nt_game_damage_enemy(game, en->entity, 1.0f, 0.0f, 0.0f);
                }
            }
            shell->age_frames++;
            continue;
        }
        if (shell->bullet_hit == 12u && shell->age_frames + 1u == shell->life_frames) {
            /* IDPDSpawn/Alarm_1.gml:10-48: spawns 2 Grunts (50%), 1 Inspector (25%), or 1 Shielder (25%). */
            const uint32_t roll = nt_rng_bounded(&game->rng, 4u);
            if (roll < 2u) {
                (void)spawn_enemy_with_flags(game, "Grunt", shell->x - 4.0f, shell->y, nt_rng_next(&game->rng), 0u);
                (void)spawn_enemy_with_flags(game, "Grunt", shell->x + 4.0f, shell->y, nt_rng_next(&game->rng), 0u);
            } else if (roll == 2u) {
                (void)spawn_enemy_with_flags(game, "Inspector", shell->x, shell->y, nt_rng_next(&game->rng), 0u);
            } else {
                (void)spawn_enemy_with_flags(game, "Shielder", shell->x, shell->y, nt_rng_next(&game->rng), 0u);
            }
        }
        if (shell->bullet_hit == 7u && shell->age_frames + 1u == shell->life_frames) {
            /* ReviveCircle/Alarm_0.gml:1-16: revive corpse at (x, y) into a Freak! */
            size_t ci;
            for (ci = 0; ci < NT_GAME_CORPSE_CAPACITY; ++ci) {
                if (game->corpse_storage[ci].active &&
                    hypotf(game->corpse_storage[ci].x - shell->x,
                           game->corpse_storage[ci].y - shell->y) <= 24.0f) {
                    game->corpse_storage[ci].active = 0u;
                    break;
                }
            }
            if (game->enemy_pool.live < (game->debug_map_active ? 8u : 48u)) {
                (void)spawn_enemy_with_flags(game, "Freak", shell->x, shell->y,
                    nt_rng_next(&game->rng), NT_SPAWN_FLAG_NO_KILL_CREDIT);
            }
        }
        if ((shell->bullet_hit == 14u || shell->bullet_hit == 15u) &&
            shell->age_frames + 1u == shell->life_frames) {
            /* SnowTankExplode/Alarm_1.gml:1-15: 3x Explosion (+terrain destroy) + SnowTank/GoldTank Corpse! */
            const char *tname = (shell->bullet_hit == 15u) ? "GoldSnowTank" : "SnowTank";
            const NtEnemyData *td = enemy_data_named(tname);
            NtGameCorpse *corpse = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
            int k;
            nt_game_spawn_explosion(game, shell->x, shell->y, 34.0f, 10.0f, 0u);
            for (k = 0; k < 2; ++k) {
                NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                if (ex) {
                    memset(ex, 0, sizeof(*ex));
                    ex->x = shell->x + rng_range(&game->rng, -4.0f, 4.0f);
                    ex->y = shell->y + rng_range(&game->rng, -4.0f, 4.0f);
                    ex->life_frames = 23u;
                    ex->bullet_hit = 3u;
                }
            }
            if (corpse) {
                memset(corpse, 0, sizeof(*corpse));
                corpse->x = shell->x; corpse->y = shell->y;
                corpse->name = tname;
                corpse->frame_count = td ? td->dead_frame_count : 6u;
                corpse->active = 1u;
            }
        }
        if (shell->bullet_hit) {
            shell->age_frames++;
            continue;
        }
        shell->x += shell->vx; shell->y += shell->vy;
        speed = sqrtf(shell->vx * shell->vx + shell->vy * shell->vy);
        next_speed = speed > nt_decor_data.shell_friction
            ? speed - nt_decor_data.shell_friction : 0.0f;
        if (speed > 0.0f) {
            shell->vx *= next_speed / speed;
            shell->vy *= next_speed / speed;
        }
        shell->age_frames++;
    }
}

static bool pool_has_room(const NtGame *game, size_t count)
{
    return game->projectile_pool.live + count <= game->projectile_pool.capacity;
}

static void spawn_shell(NtGame *game, const NtEntity *player)
{
    NtGameShell *shell = (NtGameShell *)nt_ring_push(&game->decor_ring);
    const float theta = (game->aim_degrees + rng_range(&game->rng,
        -nt_decor_data.shell_spread, nt_decor_data.shell_spread)) * NT_PI / 180.0f;
    const float speed = rng_range(&game->rng, nt_decor_data.shell_speed_min,
        nt_decor_data.shell_speed_max);
    memset(shell, 0, sizeof(*shell));
    shell->x = player->x; shell->y = player->y;
    shell->rotation = rng_range(&game->rng, 0.0f, 360.0f);
    shell->vx = cosf(theta) * speed;
    shell->vy = -sinf(theta) * speed;
    shell->life_frames = (uint16_t)(nt_decor_data.shell_lifetime_min +
        nt_rng_bounded(&game->rng, nt_decor_data.shell_lifetime_max -
            nt_decor_data.shell_lifetime_min + 1u));
}

static bool allocate_projectile(NtGame *game, const NtWeaponData *weapon,
    const NtEntity *player, float angle_offset)
{
    void *item = NULL;
    NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
    NtGameProjectile *p = (NtGameProjectile *)item;
    float theta, speed;
    if (h.index == UINT16_MAX || !p) return false;
    memset(p, 0, sizeof(*p));
    p->weapon_id = weapon->id;
    p->ammo_type = weapon->ammo_type;
    p->damage = weapon->damage;
    p->knockback = weapon->knockback;
    p->wallbounce = weapon->initial_wallbounce;
    p->bouncing = strcmp(weapon->projectile_symbol, "Bullet2") == 0;
    p->grenade = strcmp(weapon->projectile_symbol, "Grenade") == 0;
    p->bolt = strcmp(weapon->projectile_symbol, "Bolt") == 0;
    p->plasma = strcmp(weapon->projectile_symbol, "PlasmaBall") == 0;
    if (strcmp(weapon->projectile_symbol, "Slash") == 0) {
        p->lifetime_ticks = 8u; /* Slash/Other_7.gml: 3 frames / 0.4 = 8 ticks */
        p->slash = 1u;
    }
    p->friction = 0.1f; /* Grenade/Create_0.gml:8; Alarm_1 changes it to .4. */
    p->visual_scale = 1.0f;
    theta = (game->aim_degrees + angle_offset + rng_range(&game->rng,
        -weapon->spread_degrees * nt_base_character.accuracy,
        weapon->spread_degrees * nt_base_character.accuracy)) * NT_PI / 180.0f;
    speed = rng_range(&game->rng, weapon->projectile_speed_min,
        weapon->projectile_speed_max);
    p->x = player->x; p->y = player->y;
    {
        const float aim_rad = game->aim_degrees * NT_PI / 180.0f;
        const float muzzle = p->slash ? 14.0f : 8.0f;
        const float mx = p->x + cosf(aim_rad) * muzzle;
        const float my = p->y - sinf(aim_rad) * muzzle;
        if (p->slash || !projectile_wall_at(game, mx, my, nt_bullet_mask_extents[0])) {
            p->x = mx; p->y = my;
        }
    }
    p->vx = cosf(theta) * speed;
    p->vy = -sinf(theta) * speed;
    return true;
}

static void try_fire(NtGame *game)
{
    const NtWeaponData *weapon = current_weapon(game);
    const NtEntity *player = nt_game_player(game);
    size_t i;
    if (!weapon || !player || game->reload_frames) return;
    if (!(game->input.fire_pressed || (weapon->automatic && game->input.fire_held))) return;
    if (!game->debug_map_active && !game->debug_run_godmode && (weapon->ammo_type >= 6 ||
        game->ammo[weapon->ammo_type] < weapon->ammo_cost)) return;
    if (!pool_has_room(game, weapon->pellets)) {
        game->shots_blocked_by_pool++;
        return;
    }
    for (i = 0; i < weapon->pellets; ++i) {
        float angle_offset = 0.0f;
        if (weapon->id == 13u && weapon->pellets == 3u)
            angle_offset = ((float)i - 1.0f) * 60.0f; /* scrFire.gml:199-201 */
        if (!allocate_projectile(game, weapon, player, angle_offset)) {
            /* Preflight above means this can only indicate a corrupt pool. */
            return;
        }
    }
    if (!game->debug_map_active && !game->debug_run_godmode)
        game->ammo[weapon->ammo_type] -= weapon->ammo_cost;
    if (weapon->id == 13u) game->player_melee_flip = game->player_melee_flip < 0 ? 1 : -1;
    game->reload_frames = weapon->reload_frames;
    game->weapon_recoil = weapon->recoil;
    game->shots_fired++;
    /* GML scrFire emits the casing FX for Bullet1 branches; Shotgun/Bullet2 does not. */
    if (strcmp(weapon->projectile_symbol, "Bullet1") == 0)
        spawn_shell(game, player);
}

void nt_game_init(NtGame *game, uint32_t seed)
{
    NtEntityOps ops;
    if (!game) return;
    memset(game, 0, sizeof(*game));
    nt_entity_world_init(&game->entities);
    ops.update = player_update; ops.draw = player_draw; ops.destroy = player_destroy;
    (void)nt_entity_register_type(&game->entities, NT_GAME_ENTITY_TYPE_PLAYER, ops);
    game->player = nt_entity_create(&game->entities, NT_GAME_ENTITY_TYPE_PLAYER);
    if (game->player.index != UINT16_MAX) {
        NtEntity *p = nt_entity_get(&game->entities, game->player);
        p->hp = (int16_t)nt_base_character.max_hp;
        game->player_max_hp = nt_base_character.max_hp;
        game->player_last_hp = nt_base_character.max_hp;
        game->player_melee_flip = 1;
    }
    (void)nt_pool_init(&game->projectile_pool, game->projectile_storage,
        game->projectile_generations, game->projectile_used,
        NT_GAME_PROJECTILE_CAPACITY, sizeof(game->projectile_storage[0]));
    (void)nt_ring_init(&game->decor_ring, game->decor_storage,
        NT_GAME_DECOR_CAPACITY, sizeof(game->decor_storage[0]));
    (void)nt_pool_init(&game->pickup_pool, game->pickup_storage,
        game->pickup_generations, game->pickup_used, NT_GAME_PICKUP_CAPACITY,
        sizeof(game->pickup_storage[0]));
    (void)nt_pool_init(&game->enemy_pool, game->enemy_storage,
        game->enemy_generations, game->enemy_used, NT_GAME_ENEMY_CAPACITY,
        sizeof(game->enemy_storage[0]));
    (void)nt_ring_init(&game->corpse_ring, game->corpse_storage,
        NT_GAME_CORPSE_CAPACITY, sizeof(game->corpse_storage[0]));
    (void)nt_spawn_queue_init(&game->enemy_spawn_queue,
        game->enemy_spawn_storage, NT_GAME_SPAWN_QUEUE_CAPACITY);
    nt_rng_seed(&game->rng, seed);
    game->aim_degrees = 0.0f;
    game->player_animation_state = NT_GAME_STATE_IDLE;
    game->player_race_id = 1u; /* Fish default */
    game->weapon_index = 0u;
    /* Single Fish loadout: primary starts with three pickup amounts (GML loadout path). */
    game->ammo[1] = (uint16_t)((nt_base_character.base_bullet_ammo +
        nt_base_character.fish_bullet_bonus) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
    game->ammo[2] = 0;
}

void nt_game_set_character(NtGame *game, uint8_t race_id)
{
    if (!game) return;
    if (race_id < 1u || race_id > (uint8_t)nt_playable_character_count) race_id = 1u;
    game->player_race_id = race_id;
}

void nt_game_set_level(NtGame *game, const uint8_t *tiles,
    uint16_t width, uint16_t height, uint16_t start_x, uint16_t start_y)
{
    NtEntity *player;
    if (!game || !tiles || !width || !height ||
        (size_t)width * height > NT_GAME_GRID_MAX_CELLS) return;
    game->initial_enemy_spawn_count = 0;
    clear_level_transients(game);
    memmove(game->terrain_storage, tiles, (size_t)width * height);
    game->tiles = game->terrain_storage;
    game->map_width = width; game->map_height = height;
    game->player_invulnerability_ticks = 0;
    game->level_start_x = (float)start_x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    game->level_start_y = (float)start_y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    player = nt_entity_get(&game->entities, game->player);
    game->player_animation_state = NT_GAME_STATE_IDLE;
    game->player_image_index = 0.0f;
    if (player) {
        player->x = (float)start_x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        player->y = (float)start_y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        player->vx = player->vy = 0.0f;
        /* GenCont/Create_0.gml:54-63 + Alarm_1.gml:59-68: spawn weapons carried through Portal! */
        if (!game->debug_map_active && !game->restarting_level && game->persistent_wep_count > 0u) {
            uint8_t k;
            for (k = 0; k < game->persistent_wep_count; ++k) {
                const NtPersistentWep pw = game->persistent_weps[k];
                (void)spawn_weapon_pickup(game, player->x, player->y, pw.weapon_id,
                    pw.has_ammo != 0u, pw.cursed != 0u, true);
            }
            game->persistent_wep_count = 0u;
        }
    }
}

bool nt_game_debug_props_room_start(NtGame *game, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    if (!game) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 2u, 2u);
    game->debug_map_active = 1u;
    game->debug_enemy_name = NULL;
    game->debug_dummy_x = 0.0f;
    game->debug_dummy_y = 0.0f;
    nt_game_reseed(game, seed);
    return true;
}

bool nt_game_debug_cell_start(NtGame *game, const char *enemy_name,
    uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    const char *spawn_name = enemy_name;
    bool is_red_car_variant = false;
    bool is_trap_cell = false;
    if (!game || !enemy_name) return false;
    if (strcmp(enemy_name, "SnowBandit") == 0) spawn_name = "Bandit";
    else if (strcmp(enemy_name, "SnowBotRedCar") == 0) { spawn_name = "SnowBotCar"; is_red_car_variant = true; }
    else if (strcmp(enemy_name, "Trap") == 0) is_trap_cell = true;
    if (!is_trap_cell && !enemy_data_named(spawn_name)) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    /* BigMaggot/Alarm_1.gml:7 requires blocked LOS + hp < max_hp to trigger BigMaggotBurrow:
       place a 3-tile interior wall pillar between dummy (col 2) and BigMaggot (col 8). */
    if (!is_trap_cell && strcmp(spawn_name, "BigMaggot") == 0) {
        for (y = 4u; y <= 8u && y + 1u < height; ++y)
            game->debug_tiles[(size_t)y * width + 5u] = NT_TILE_WALL;
    }
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 4u, 2u);
    game->debug_map_active = 1u;
    game->debug_enemy_name = enemy_name;
    /* JungleFly/Alarm_1.gml:7 requires target distance >96 to fire. */
    game->debug_dummy_x = 2.0f * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    game->debug_dummy_y = 6.0f * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    nt_game_reseed(game, seed);
    if (is_trap_cell) return true;
    {
        const bool close_spawn = strcmp(spawn_name, "MeleeBandit") == 0 ||
            strcmp(spawn_name, "JungleAssassin") == 0 ||
            strcmp(spawn_name, "EliteInspector") == 0 ||
            strcmp(spawn_name, "RatkingRage") == 0 ||
            strcmp(spawn_name, "ExploFreak") == 0 ||
            strcmp(spawn_name, "MaggotSpawn") == 0 ||
            strcmp(spawn_name, "Exploder") == 0 ||
            is_mimic_name(spawn_name);
        const bool mid_spawn = strcmp(spawn_name, "SnowBotCar") == 0 ||
            strcmp(spawn_name, "BigMaggot") == 0;
        const bool far_spawn = strcmp(spawn_name, "Sniper") == 0 ||
            strcmp(spawn_name, "JungleFly") == 0 ||
            strcmp(spawn_name, "SnowTank") == 0 ||
            strcmp(spawn_name, "GoldSnowTank") == 0 ||
            strcmp(spawn_name, "Jock") == 0;
        const bool is_prop = strcmp(spawn_name, "Barrel") == 0 ||
            strcmp(spawn_name, "GoldBarrel") == 0 ||
            strcmp(spawn_name, "ToxicBarrel") == 0 ||
            strcmp(spawn_name, "RadChest") == 0 ||
            strcmp(spawn_name, "RadChestBig") == 0 ||
            strcmp(spawn_name, "RadMaggotChest") == 0 ||
            strcmp(spawn_name, "SnowMan") == 0 ||
            strcmp(spawn_name, "WaterMine") == 0;
        const float spawn_col = close_spawn ? 3.2f : (mid_spawn ? 8.0f : (far_spawn ? 12.0f : 6.0f));
        const bool ok = spawn_enemy_with_flags(game, spawn_name,
            spawn_col * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            game->debug_dummy_y, seed, NT_SPAWN_FLAG_NO_KILL_CREDIT |
            (is_prop ? NT_SPAWN_FLAG_PROP : 0u));
        if (ok && (is_red_car_variant || is_mimic_name(spawn_name) || strcmp(spawn_name, "DogGuardian") == 0)) {
            size_t i;
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game->enemy_used[i] && game->enemy_storage[i].active &&
                    game->enemy_storage[i].source &&
                    strcmp(game->enemy_storage[i].source->name, spawn_name) == 0) {
                    if (is_red_car_variant) game->enemy_storage[i].variant = 1u;
                    else game->enemy_storage[i].alarm_ticks = 15u;
                    break;
                }
        }
        return ok;
    }
}

bool nt_game_debug_cell_status(const NtGame *game, NtDebugCellStatus *out)
{
    size_t i;
    uint16_t hostile_proj = 0u;
    if (!game || !out || !game->debug_map_active) return false;
    memset(out, 0, sizeof(*out));
    out->enemy_name = game->debug_enemy_name ? game->debug_enemy_name : "";
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (!game->projectile_used[i]) continue;
        if (game->projectile_storage[i].hostile != 0u) ++hostile_proj;
    }
    out->hostile_projectiles = hostile_proj;
    if (strcmp(out->enemy_name, "Trap") == 0) {
        out->active = 1u;
        out->state_name = hostile_proj > 0u ? "FIRE" : "TRAP";
        return true;
    }
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        const NtEntity *ent;
        const char *ename;
        if (!game->enemy_used[i] || !en->active || en->dead || !en->source) continue;
        ent = nt_entity_get_const(&game->entities, en->entity);
        ename = en->source->name;
        out->active = 1u;
        out->alarm1_ticks = en->alarm_ticks;
        out->alarm2_ticks = en->alarm2_ticks;
        out->hp = ent ? ent->hp : 0;
        out->max_hp = (int16_t)en->max_hp;
        if (strcmp(ename, "BigMaggot") == 0 && en->flight_phase == 1u)
            out->state_name = "BURROW";
        else if (strcmp(ename, "BigMaggot") == 0 && en->flight_phase == 2u)
            out->state_name = "UNDER";
        else if (strcmp(ename, "BigMaggot") == 0 && en->flight_phase == 3u)
            out->state_name = "APPEAR";
        else if (en->flight_phase > 0u)
            out->state_name = "FLY";
        else if (en->roll_ticks > 0u)
            out->state_name = "ROLL";
        else if (en->hurt_ticks > 0u)
            out->state_name = "HURT";
        else if (en->animation_state == NT_GAME_STATE_TELL)
            out->state_name = "TELL";
        else if (en->animation_state == NT_GAME_STATE_FIRE)
            out->state_name = "FIRE";
        else if (en->animation_state == NT_GAME_STATE_WALK || en->walk_ticks > 0u)
            out->state_name = "WALK";
        else if (en->animation_state == NT_GAME_STATE_DEAD)
            out->state_name = "HIDE";
        else
            out->state_name = "IDLE";
        return true;
    }
    out->state_name = "DEAD";
    return true;
}

size_t nt_game_format_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    NtDebugCellStatus st;
    int written;
    if (!out || !out_size) return 0u;
    out[0] = '\0';
    if (!nt_game_debug_cell_status(game, &st)) return 0u;
    if (english) {
        written = snprintf(out, out_size, "St:%s A1:%u A2:%u Proj:%u",
            st.state_name, (unsigned)st.alarm1_ticks,
            (unsigned)st.alarm2_ticks, (unsigned)st.hostile_projectiles);
    } else {
        written = snprintf(out, out_size, "Est:%s A1:%u A2:%u Proy:%u",
            st.state_name, (unsigned)st.alarm1_ticks,
            (unsigned)st.alarm2_ticks, (unsigned)st.hostile_projectiles);
    }
    return written > 0 ? (size_t)written : 0u;
}

void nt_game_reseed(NtGame *game, uint32_t seed)
{
    if (game) nt_rng_seed(&game->rng, seed);
}

void nt_game_step(NtGame *game, NtGameInput input)
{
    if (!game) return;
    service_maggot_bursts(game);
    service_hostile_projectiles(game);
    update_corpses(game);
    game->input = input;
    {
        const NtEntity *player = nt_game_player(game);
        if (player && player->hp <= 0) {
            if (game->player_death_animation_ticks) {
                --game->player_death_animation_ticks;
                if (!game->player_death_animation_ticks) game->game_over = true;
            } else game->game_over = true;
            /* Build-only restart confirmation; GameOver buttons/menu are not ported. */
            if (game->game_over && input.fire_pressed) restart_simple_level(game);
            return;
        }
    }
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
    nt_entity_update_all(&game->entities, game);
    rebuild_enemy_grid(game);
    resolve_enemy_player_contacts(game);
    update_projectiles(game);
    service_enemy_queue(game);
    service_pending_pickup(game);
    update_portal(game);
    update_drop_pickups(game);
    update_decor(game);
    if (game->weapon_recoil > 0.0f) {
        game->weapon_recoil -= 1.0f; /* Player/Draw_0.gml:138, timescale 1 per logic tick. */
        if (game->weapon_recoil < 0.0f) game->weapon_recoil = 0.0f;
    } else if (game->weapon_recoil < 0.0f) {
        game->weapon_recoil += 1.0f;
        if (game->weapon_recoil > 0.0f) game->weapon_recoil = 0.0f;
    }
    try_fire(game);
    if (game->reload_frames) game->reload_frames--;
    if (game->secondary_reload_frames) game->secondary_reload_frames--;
}

const NtEntity *nt_game_player(const NtGame *game)
{
    return game ? nt_entity_get_const(&game->entities, game->player) : NULL;
}

const NtWeaponData *nt_game_current_weapon(const NtGame *game)
{
    return current_weapon(game);
}

const NtWeaponData *nt_game_secondary_weapon(const NtGame *game)
{
    return (game && game->secondary_weapon_id) ?
        nt_weapon_by_id(game->secondary_weapon_id) : NULL;
}

size_t nt_game_live_projectiles(const NtGame *game)
{
    return game ? game->projectile_pool.live : 0u;
}

size_t nt_game_live_projectiles_outside_level(const NtGame *game)
{
    size_t i, count = 0;
    if (!game || !game->map_width || !game->map_height) return 0;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p;
        NtHandle h;
        if (!game->projectile_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->projectile_generations[i];
        p = (const NtGameProjectile *)nt_pool_get(&game->projectile_pool, h);
        if (p && (p->x < 0.0f || p->y < 0.0f ||
            p->x >= game->map_width * NT_GAME_TILE_SIZE ||
            p->y >= game->map_height * NT_GAME_TILE_SIZE)) ++count;
    }
    return count;
}

void nt_game_draw(const NtGame *game, NtGameDrawFn draw, void *user)
{
    DrawDispatch dispatch;
    size_t i;
    const NtEntity *player;
    if (!game || !draw) return;
    /* Draw corpses (Corpse depth=1) and opened/closed chests BEFORE player and living enemies! */
    for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i) {
        const NtGameCorpse *corpse = &game->corpse_storage[i];
        if (corpse->active) draw(user, NT_GAME_DRAW_CORPSE, corpse->name,
            NT_GAME_STATE_DEAD, corpse->x, corpse->y, 0.0f,
            corpse->animation_done ? 999.0f : corpse->image_index);
    }
    for (i = 0; i < game->opened_chest_count && i < NT_GAME_OPENED_CHEST_CAPACITY; ++i) {
        const NtGameOpenedChest *oc = &game->opened_chests[i];
        if (oc->active)
            draw(user, NT_GAME_DRAW_CHEST_OPEN, chest_open_name(oc->type),
                NT_GAME_STATE_IDLE, oc->x, oc->y, 0.0f, oc->image_index);
    }
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        if (is_chest_pickup(p->type)) {
            if (p->active) draw(user, NT_GAME_DRAW_CHEST, chest_closed_name(p->type),
                NT_GAME_STATE_IDLE, p->x, p->y, 0.0f, p->image_index);
        }
    }
    dispatch.game = game; dispatch.draw = draw; dispatch.user = user;
    nt_entity_draw_all((NtEntityWorld *)&game->entities, &dispatch);
    if (game->debug_map_active && game->debug_dummy_x > 1.0f)
        draw(user, NT_GAME_DRAW_DEBUG_DUMMY, "Dummy", NT_GAME_STATE_IDLE,
            game->debug_dummy_x, game->debug_dummy_y, 0.0f, 0.0f);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p;
        NtHandle h;
        if (!game->projectile_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->projectile_generations[i];
        p = (const NtGameProjectile *)nt_pool_get(&game->projectile_pool, h);
        if (p && !p->area_effect) {
            NtGameDrawKind kind = p->bouncing ? NT_GAME_DRAW_PELLET : NT_GAME_DRAW_BULLET;
            const NtWeaponData *weapon = nt_weapon_by_id(p->weapon_id);
            if (weapon && strcmp(weapon->projectile_symbol, "Bolt") == 0) kind = NT_GAME_DRAW_BOLT;
            else if (weapon && strcmp(weapon->projectile_symbol, "Grenade") == 0) kind = NT_GAME_DRAW_GRENADE;
            else if (weapon && strcmp(weapon->projectile_symbol, "PlasmaBall") == 0) kind = NT_GAME_DRAW_PLASMA;
            else if (weapon && strcmp(weapon->projectile_symbol, "Slash") == 0)
                kind = p->weapon_id == 13u ? NT_GAME_DRAW_HEAVY_SLASH : NT_GAME_DRAW_SLASH;
            {
                const uint8_t hk = p->hostile ? p->hostile : p->visual_kind;
                if (hk == 3u) kind = NT_GAME_DRAW_ENEMY_BULLET1;
                else if (hk == 4u) kind = NT_GAME_DRAW_ENEMY_BULLET2;
                else if (hk == 5u) kind = NT_GAME_DRAW_ENEMY_BULLET4;
                else if (hk == 6u) kind = NT_GAME_DRAW_FIRED_MAGGOT;
                else if (hk == 7u) kind = NT_GAME_DRAW_ENEMY_SLASH;
                else if (hk == 8u) kind = NT_GAME_DRAW_ENEMY_BULLET3;
                else if (hk == 9u) kind = NT_GAME_DRAW_IDPD_BULLET;
                else if (hk == 10u) kind = NT_GAME_DRAW_POPO_SLUG;
                else if (hk == 11u) kind = NT_GAME_DRAW_POPO_PLASMA;
                else if (hk == 12u) kind = NT_GAME_DRAW_JOCK_ROCKET;
                else if (hk == 13u) kind = NT_GAME_DRAW_FIREBALL;
                else if (hk == 14u) kind = NT_GAME_DRAW_GUARDIAN_BULLET;
                else if (hk == 15u) kind = NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET;
                else if (hk == 16u) kind = NT_GAME_DRAW_ENEMY_LASER;
                else if (hk == 17u) kind = NT_GAME_DRAW_CAR_THROW;
                else if (hk == 18u) kind = NT_GAME_DRAW_POPO_SLASH;
                else if (hk == 19u) kind = NT_GAME_DRAW_POPO_NADE;
                else if (hk == 20u) kind = NT_GAME_DRAW_ENEMY_FLAK;
                else if (hk == 21u) kind = NT_GAME_DRAW_BIG_GUARDIAN_BULLET;
                else if (hk == 22u) kind = NT_GAME_DRAW_TRAP_FIRE;
                else if (hk == 23u) kind = NT_GAME_DRAW_POPO_ROCKET;
                else if (hk == 24u) kind = NT_GAME_DRAW_GOLD_ROCKET;
                else if (hk == 25u) kind = NT_GAME_DRAW_RED_CAR_THROW;
            }
            {
                const uint8_t hk = p->hostile ? p->hostile : p->visual_kind;
                float img = 0.0f;
                if (p->hostile == 7u || kind == NT_GAME_DRAW_SLASH || kind == NT_GAME_DRAW_HEAVY_SLASH)
                    img = (float)p->age_frames * 0.4f;
                else if (p->fading)
                    img = p->fade_progress;
                else if (kind == NT_GAME_DRAW_BOLT)
                    img = p->age_frames > 0u ? 1.0f : 0.0f;
                else if (kind == NT_GAME_DRAW_PLASMA)
                    img = p->visual_scale;
                else if (kind == NT_GAME_DRAW_GRENADE)
                    img = (float)(60u > p->age_frames ? 60u - p->age_frames : 0u);
                else if (kind == NT_GAME_DRAW_POPO_NADE)
                    img = (float)(p->lifetime_ticks > p->age_frames ? (unsigned)(p->lifetime_ticks - p->age_frames) : 0u);
                else if (kind == NT_GAME_DRAW_TRAP_FIRE)
                    img = (float)p->age_frames * 0.25f; /* TrapFire/Create_0.gml:2 */
                else if (hk >= 3u)
                    img = p->age_frames > 0u ? (float)(1u + (p->age_frames / 3u)) : 0.0f;
                draw(user, kind, NULL,
                    p->fading ? NT_GAME_STATE_FADE : NT_GAME_STATE_IDLE,
                    p->x, p->y,
                    p->fading ? p->fade_progress : atan2f(-p->vy, p->vx) * 180.0f / NT_PI,
                    img);
            }
        }
    }
    player = nt_game_player(game);
    (void)player;
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        const NtGameShell *shell = &game->decor_storage[i];
        if (shell->bullet_hit == 2u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_PICKUP_FADE, NULL, NT_GAME_STATE_FADE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 1u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_BULLET_HIT, NULL, NT_GAME_STATE_IDLE,
                shell->x, shell->y, floorf((float)shell->age_frames *
                    nt_projectile_visual_data.bullet_hit_speed) +
                    (shell->rotation - floorf(shell->rotation / 360.0f) * 360.0f) / 360.0f,
                    0.0f);
        else if (shell->bullet_hit == 3u || shell->bullet_hit == 4u || shell->bullet_hit == 11u)
            continue; /* Drawn in foreground explosions pass AFTER all sprites and corpses! */
        else if (shell->bullet_hit == 6u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_CHEST_FX_OPEN, "FXChestOpen", NT_GAME_STATE_FIRE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 7u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_REVIVE_CIRCLE, "ReviveCircle", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 8u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ENEMY_LASER_BEAM, "EnemyLaser",
                (NtGameDrawState)(shell->life_frames - shell->age_frames),
                shell->x, shell->y, shell->rotation, shell->vx);
        else if (shell->bullet_hit == 9u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ENEMY_LIGHTNING, "EnemyLightning",
                (NtGameDrawState)(shell->life_frames - shell->age_frames),
                shell->x, shell->y, shell->rotation, shell->vx);
        else if (shell->bullet_hit == 10u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_TOXIC_GAS, "ToxicGas", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.1f);
        else if ((shell->bullet_hit == 12u || shell->bullet_hit == 13u) &&
            shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_IDPD_PORTAL, shell->age_frames < 40u ? "IDPDPortal" : "IDPDPortalClose",
                NT_GAME_STATE_IDLE, shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if ((shell->bullet_hit == 14u || shell->bullet_hit == 15u) &&
            shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ENEMY, shell->bullet_hit == 15u ? "GoldSnowTank" : "SnowTank",
                NT_GAME_STATE_TELL, shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (!shell->bullet_hit && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_SHELL, NULL, NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, 0.0f);
    }
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        if (is_chest_pickup(p->type)) continue; /* Already drawn behind entities! */
        if (p->type == NT_PICKUP_WEAPON) {
            const NtWeaponData *w = nt_weapon_by_id(p->weapon_id);
            if (p->active && p->visible) draw(user, NT_GAME_DRAW_PICKUP,
                w ? w->sprite_symbol : "sprRevolver", NT_GAME_STATE_IDLE,
                p->x, p->y, p->angle, p->image_index);
            continue;
        }
        {
            const char *name = p->type == NT_PICKUP_HEALTH ? "Health" : "Ammo";
            if (p->active && p->visible) draw(user, NT_GAME_DRAW_PICKUP, name,
                NT_GAME_STATE_IDLE, p->x, p->y, (float)p->ammo_type, p->image_index);
        }
    }
    /* Foreground explosions pass: ALWAYS draw explosions ON TOP of all entities, pickups, and corpses! */
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p;
        NtHandle h;
        if (!game->projectile_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->projectile_generations[i];
        p = (const NtGameProjectile *)nt_pool_get(&game->projectile_pool, h);
        if (p && p->area_effect) {
            draw(user, p->plasma_impact ? NT_GAME_DRAW_PLASMA_IMPACT : NT_GAME_DRAW_ENEMY_EXPLOSION,
                p->plasma_impact ? NULL : "Explosion", NT_GAME_STATE_FADE,
                p->x, p->y,
                p->plasma_impact ? 0.0f : (float)p->age_frames / (float)(p->lifetime_ticks ? p->lifetime_ticks : 1u),
                p->plasma_impact ? (float)p->age_frames * nt_projectile_visual_data.explosion_speed : 0.0f);
        }
    }
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        const NtGameShell *shell = &game->decor_storage[i];
        if (!shell->life_frames || shell->age_frames >= shell->life_frames) continue;
        if (shell->bullet_hit == 3u)
            draw(user, NT_GAME_DRAW_ENEMY_EXPLOSION, "Explosion", NT_GAME_STATE_FIRE,
                shell->x, shell->y, (float)shell->age_frames / (float)shell->life_frames, 0.0f);
        else if (shell->bullet_hit == 4u)
            draw(user, NT_GAME_DRAW_FLOOR_EXPLOSION, "FloorExplo", NT_GAME_STATE_FIRE,
                shell->x, shell->y, (float)shell->age_frames / (float)shell->life_frames, 0.0f);
        else if (shell->bullet_hit == 11u)
            draw(user, NT_GAME_DRAW_POPO_EXPLOSION, "PopoExplosion", NT_GAME_STATE_FIRE,
                shell->x, shell->y, (float)shell->age_frames / (float)shell->life_frames, 0.0f);
    }
    /* GML's portal is a foreground transition object; draw after every world entity. */
    if (game->portal_active)
        draw(user, NT_GAME_DRAW_PORTAL, "Portal",
            game->portal_player_hidden ? NT_GAME_STATE_FADE :
                (game->portal_spawn_ticks ? NT_GAME_STATE_FIRE : NT_GAME_STATE_IDLE),
            game->portal_x, game->portal_y,
            game->portal_player_hidden ?
                (float)(25u - game->portal_disappear_ticks) * 0.4f :
                (game->portal_spawn_ticks ?
                    (float)(8u - game->portal_spawn_ticks) * 0.4f :
                    fmodf((float)game->portal_animation_ticks * 0.4f, 5.0f)), 0.0f);
    /* Portal/Collision_Player assigns Player depth=portal.depth-1. Draw Fish
       after the portal while the absorption sequence is visible. */
    if (game->portal_entering && !game->portal_player_hidden) {
        player = nt_entity_get_const(&game->entities, game->player);
        if (player)
            draw(user, NT_GAME_DRAW_PLAYER, NULL,
                player->hp <= 0 ? NT_GAME_STATE_DEAD :
                    (game->portal_sucking ? NT_GAME_STATE_HURT :
                        (NtGameDrawState)game->player_animation_state),
                player->x, player->y, game->aim_degrees,
                game->portal_sucking ? 1.0f : game->player_image_index);
    }
}
