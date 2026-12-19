#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_enemy_data.h"
#include "nt_chest_data.h"
#include "nt_character_data.h"
#include "nt_ultra_data.h"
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
static void grant_ammo_amount(NtGame *game, uint8_t ammo_type, uint16_t amount);
static bool spawn_weapon_pickup(NtGame *game, float x, float y,
    uint16_t weapon_id, bool has_ammo, bool cursed, bool scatter);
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

static int weapon_index_by_id(uint16_t id);
static void spawn_weapon_fx(NtGame *game, uint8_t kind, float x, float y,
    float vx, float vy, float rot, uint16_t life_frames);
static void spawn_blood_streaks(NtGame *game, float x, float y, float base_ang);

static void melting_explode_dead_prop_cb(void *ctx, float x, float y);

static bool is_chest_pickup(uint8_t type)
{
    return type == NT_PICKUP_WEAPON_CHEST || type == NT_PICKUP_AMMO_CHEST ||
        type == NT_PICKUP_HEALTH_CHEST || type == NT_PICKUP_BIG_WEAPON_CHEST ||
        type == NT_PICKUP_CURSED_CHEST || type == NT_PICKUP_CURSED_BIG_CHEST ||
        type == NT_PICKUP_AMMO_CHEST_MYSTERY || type == NT_PICKUP_GIANT_WEAPON_CHEST ||
        type == NT_PICKUP_GOLD_CHEST || type == NT_PICKUP_ROGUE_CHEST;
}

uint16_t nt_game_ammo_pickup_amount(const NtGame *game, uint8_t ammo_type)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:105-128:
       Base typ_ammo = {32, 8, 7, 6, 10}; ONLY Fish adds {+8, +2, +2, +2, +3}. */
    static const uint16_t base_amt[6] = { 0u, 32u, 8u, 7u, 6u, 10u };
    static const uint16_t fish_bonus[6] = { 0u, 8u, 2u, 2u, 2u, 3u };
    if (ammo_type == 0u || ammo_type > 5u) return 0u;
    if (game && game->player_race_id == NT_RACE_FISH)
        return (uint16_t)(base_amt[ammo_type] + fish_bonus[ammo_type]);
    return base_amt[ammo_type];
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
    case NT_PICKUP_GOLD_CHEST: return "GoldChest";
    case NT_PICKUP_ROGUE_CHEST: return "RogueChest";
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
    case NT_PICKUP_GOLD_CHEST: return "GoldChestOpen";
    case NT_PICKUP_ROGUE_CHEST: return "RogueChestOpen";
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
    /* Euphoria (scr_projectile_create.gml:30): hostile projectiles 20% slower! */
    if (nt_game_has_mutation(game, NT_MUT_EUPHORIA)) speed *= 0.8f;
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

static void spawn_player_fx(NtGame *game, NtPlayerFxKind kind, bool follow_player,
    float x, float y, uint8_t max_frames)
{
    size_t i, slot = NT_GAME_PLAYER_FX_CAPACITY;
    if (!game || kind == NT_PFX_NONE || max_frames == 0u) return;
    for (i = 0; i < NT_GAME_PLAYER_FX_CAPACITY; ++i) {
        if (game->player_fx[i].kind == NT_PFX_NONE) { slot = i; break; }
    }
    if (slot == NT_GAME_PLAYER_FX_CAPACITY) slot = 0u;
    game->player_fx[slot].kind = (uint8_t)kind;
    game->player_fx[slot].follow_player = follow_player ? 1u : 0u;
    game->player_fx[slot].x = x;
    game->player_fx[slot].y = y;
    game->player_fx[slot].frame = 0.0f;
    game->player_fx[slot].max_frames = max_frames;
}

static void clear_walls_radius(NtGame *game, float x, float y, float radius, bool leave_scorch)
{
    int tx, ty, cx, cy;
    int min_b, max_bx, max_by;
    if (!game || game->debug_map_active == 1u || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) {
        game->world_on_wall_destroy(game->world_cb_user, x, y, radius, leave_scorch);
    }
    min_b = game->debug_map_active == 2u ? 2 : 1;
    max_bx = (int)game->map_width - min_b;
    max_by = (int)game->map_height - min_b;
    cx = (int)floorf(x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(y / NT_GAME_TILE_SIZE);
    for (ty = cy - 1; ty <= cy + 1; ++ty) {
        for (tx = cx - 1; tx <= cx + 1; ++tx) {
            size_t idx;
            if (tx < min_b || ty < min_b || tx >= max_bx || ty >= max_by) continue;
            idx = (size_t)ty * game->map_width + (size_t)tx;
            if (game->terrain_storage[idx] == NT_TILE_WALL) {
                const float wx = (float)tx * NT_GAME_TILE_SIZE + 16.0f;
                const float wy = (float)ty * NT_GAME_TILE_SIZE + 16.0f;
                if (hypotf(wx - x, wy - y) <= radius) {
                    game->terrain_storage[idx] = NT_TILE_FLOOR;
                    if (game->debug_map_active == 2u) game->debug_tiles[idx] = NT_TILE_FLOOR;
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
    if (strcmp(name, "Mimic") == 0 || strcmp(name, "WepMimic") == 0 || strcmp(name, "SuperMimic") == 0) {
        /* Mimic/Step_0.gml: disguised (rage==0) shows chest idle + periodic tell chomp;
           once awake (rage>0), ALWAYS plays animated walk/attack (never reverts to closed chest)! */
        if (enemy->rage > 0u) {
            enemy->animation_state = NT_GAME_STATE_WALK;
            enemy->image_index += 0.4f;
        } else if (enemy->fire_ticks > 0u) {
            enemy->animation_state = NT_GAME_STATE_TELL;
            enemy->image_index += 0.4f;
        } else {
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
            /* Impact Wrists (CorpseActive/Collision_hitme.gml:4): flying corpses damage enemies! */
            if (speed >= 3.0f && nt_game_has_mutation(game, NT_MUT_IMPACT_WRISTS)) {
                size_t ei;
                for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                    NtGameEnemy *en = &game->enemy_storage[ei];
                    NtEntity *te;
                    if (!game->enemy_used[ei] || !en->active || en->dead) continue;
                    te = nt_entity_get(&game->entities, en->entity);
                    if (te && te->state == NT_ENTITY_ALIVE && hypotf(te->x - corpse->x, te->y - corpse->y) <= 14.0f) {
                        (void)nt_game_damage_enemy(game, en->entity, 4.0f, 4.0f, atan2f(-corpse->vy, corpse->vx) * 180.0f / NT_PI);
                        spawn_player_fx(game, NT_PFX_IMPACT_WRISTS, false, te->x, te->y, 5u);
                    }
                }
            }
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
            /* Horror Ultra B: Anomaly (GameCont/Step_0.gml:81): portal opens early when <= 3 enemies remain! */
        (nt_game_logical_enemies(game) == 0u ||
         (nt_game_has_ultra(game, NT_RACE_HORROR, 2u) && nt_game_logical_enemies(game) <= 3u))) {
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
            (!game->debug_map_active && visible && distance < 80.0f) ||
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
    /* RatkingRage self-destruct timer: explodes into 5 FastRats ONLY while charging (WALK, walk_ticks > 0). */
    if (strcmp(name, "RatkingRage") == 0 && enemy->walk_ticks > 0u) {
        if (enemy->ammo > 0u) {
            --enemy->ammo;
            if (enemy->ammo == 0u) {
                (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f);
                return;
            }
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
                clear_walls_radius(game, entity->x, entity->y, 28.0f, false); /* ExploGuardian/Alarm_2.gml:15 (PortalClear) */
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
                        enemy->ammo = 180u; /* Self-destruct timer (~6s) -> bursts into 5 FastRats */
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
                clear_walls_radius(game, entity->x, entity->y, 28.0f, false);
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
            /* Scorpion/Alarm_1.gml:15-26 & GoldScorpion/Alarm_1.gml:4-16:
               stop walking while firing (ammo > 0); only retreat/walk when ammo == 0! */
            const bool gold = strcmp(name, "GoldScorpion") == 0;
            enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 40.0f);
            if (visible && distance <= 210.0f && nt_rng_next(&game->rng) % 2u == 0u) {
                enemy->gun_angle = target_angle;
                enemy->ammo = gold ? 20u : 10u;
                enemy->fire_ticks = 1u;
                enemy->alarm2_ticks = 1u;
                enemy->walk_ticks = 0u;
                entity->vx = entity->vy = 0.0f;
                enemy->alarm_ticks = (uint16_t)rng_range(&game->rng, 30.0f, 35.0f);
            } else if (visible && !enemy->ammo) {
                enemy->wander_angle = distance < 64.0f ? target_angle + 180.0f :
                    target_angle + 180.0f + rng_range(&game->rng, -60.0f, 60.0f);
                enemy->walk_ticks = (uint16_t)(distance < 64.0f ? 20u : 10u);
            } else if (!enemy->ammo) {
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
            /* FrogEgg/Alarm_1.gml:12-16: hatches into Exploder AND leaves sprFrogEggDead corpse! */
            enemy->alarm_ticks = 60u;
            ++enemy->rage;
            if (enemy->rage >= 2u && game->enemy_pool.live < (game->debug_map_active ? 8u : 48u)) {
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
                if (distance > 48.0f && enemy->ammo > 0u &&
                    nt_rng_bounded(&game->rng, enemy->ammo < 8u ? (8u - enemy->ammo) : 1u) == 0u) {
                    enemy->ammo--;
                    enemy->fire_ticks = 1u;
                    enemy->alarm_ticks = 8u;
                    (void)spawn_enemy_projectile(game, entity->x, entity->y,
                        target_angle, /* Jock/Alarm_1.gml:18: exact gunangle */
                        2.0f, 4.0f, 4.0f, 12u);
                } else if (distance > 64.0f && nt_rng_bounded(&game->rng, 3u) < 2u) {
                    enemy->wander_angle = target_angle + rng_range(&game->rng, -40.0f, 40.0f);
                    enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 10.0f, 20.0f);
                } else {
                    enemy->wander_angle = (enemy->ammo > 0u ? target_angle + 180.0f : target_angle) +
                        rng_range(&game->rng, -20.0f, 20.0f);
                    enemy->walk_ticks = (uint16_t)rng_range(&game->rng, 15.0f, 25.0f);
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
                enemy->fire_ticks = 1u;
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
            clear_walls_radius(game, entity->x, entity->y, 24.0f, false); /* RatkingRage/Collision_Wall.gml:4 */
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
        enemy->cull_state == NT_CULL_FROZEN) return;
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
            clear_walls_radius(game, entity->x, entity->y, 28.0f, true);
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
                clear_walls_radius(game, entity->x, entity->y, 28.0f, false); /* SuperFrog/Destroy_0.gml:32 (PortalClear) */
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
            /* WaterMine/Destroy_0.gml + WaterMineExplode/Step_0.gml:9-24:
               Explosion at (x, y-8) + 16 radial EnemyBullet3 (sprEBullet3, y-12, spd 5..12, friction 0.6). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            nt_game_spawn_explosion_typed(game, entity->x, entity->y - 8.0f, NT_EXPLO_NORMAL);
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
            clear_walls_radius(game, entity->x, entity->y, 32.0f, false);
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
            clear_walls_radius(game, entity->x, entity->y, 28.0f, true);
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
        if (enemy->give_kill && !enemy->is_prop) {
            ++game->enemies_killed;
            /* Trigger Fingers (enemy/Destroy_0.gml:76): kills cut current reload_frames by 40%! */
            if (nt_game_has_mutation(game, NT_MUT_TRIGGER_FINGERS) && game->reload_frames > 0u)
                game->reload_frames = (uint16_t)(game->reload_frames * 0.6f);
            /* Lucky Shot (enemy/Destroy_0.gml:45): 10% chance to grant 1 pickup pack of random ammo */
            if (nt_game_has_mutation(game, NT_MUT_LUCKY_SHOT) && nt_rng_bounded(&game->rng, 10u) == 0u) {
                const uint8_t at = (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
                const NtEntity *pl_ls = nt_entity_get_const(&game->entities, game->player);
                grant_ammo_amount(game, at, nt_game_ammo_pickup_amount(game, at));
                if (pl_ls) spawn_player_fx(game, NT_PFX_LUCKY_SHOT, true, pl_ls->x, pl_ls->y, 7u);
            }
            /* Bloodlust (enemy/Destroy_0.gml:62): incremental chance on kill to heal +1 HP */
            if (nt_game_has_mutation(game, NT_MUT_BLOODLUST)) {
                NtEntity *pl = nt_entity_get(&game->entities, game->player);
                const uint32_t denom = game->bloodlust_kills >= 10u ? 3u : (uint32_t)(13u - game->bloodlust_kills);
                if (pl && pl->hp > 0 && pl->hp < (int16_t)game->player_max_hp) {
                    if (nt_rng_bounded(&game->rng, denom) == 0u) {
                        ++pl->hp;
                        game->bloodlust_kills = 0u;
                        spawn_player_fx(game, NT_PFX_BLOODLUST, true, pl->x, pl->y, 11u);
                    } else if (game->bloodlust_kills < 10u) {
                        ++game->bloodlust_kills;
                    }
                }
            }
            /* Fish Ultra A: Confiscate (scrDrop.gml:32): 20% chance to drop an extra chest! */
            if (!game->debug_map_active && nt_game_has_ultra(game, NT_RACE_FISH, 1u) &&
                nt_rng_bounded(&game->rng, 5u) == 0u) {
                const NtPickupType ct = (nt_rng_bounded(&game->rng, 2u) == 0u) ?
                    NT_PICKUP_AMMO_CHEST : NT_PICKUP_WEAPON_CHEST;
                (void)add_pickup_typed(game, ct, entity->x, entity->y, 16.0f, 0u, 0, 0u);
            }
            /* Chicken Ultra A: Harder to Kill (Player/Step_0.gml:510): kills extend headless time +2s (60 ticks)! */
            if (game->players[0].active && game->players[0].headless &&
                nt_game_has_ultra(game, NT_RACE_CHICKEN, 1u)) {
                game->players[0].bleed_ticks = game->players[0].bleed_ticks > 60u ?
                    (uint16_t)(game->players[0].bleed_ticks - 60u) : 0u;
            }
            /* Plant Ultra B: Killer (enemy/Destroy_0.gml:116): snared kills spawn friendly Saplings! */
            if (nt_game_has_ultra(game, NT_RACE_PLANT, 2u)) {
                size_t si, ai;
                for (si = 0; si < NT_GAME_SNARE_CAPACITY; ++si) {
                    if (game->snares[si].active && game->snares[si].bloomed &&
                        hypotf(entity->x - game->snares[si].x, entity->y - game->snares[si].y) <= 56.0f) {
                        for (ai = 0; ai < NT_GAME_ALLY_CAPACITY; ++ai) {
                            if (!game->allies[ai].active) {
                                NtGameAlly *al = &game->allies[ai];
                                memset(al, 0, sizeof(*al));
                                al->x = entity->x; al->y = entity->y;
                                al->hp = 12; al->max_hp = 12;
                                al->appear_ticks = 8u; al->fire_cd = 6u; al->decay_ticks = 140u;
                                al->active = 1u;
                                break;
                            }
                        }
                        break;
                    }
                }
            }
        }
        /* RadChest (25, _high=26), RadChestBig (45, _high=26), RadMaggotChest (0 direct, 20x2 via RadMaggots!) */
        if (enemy->source && !game->debug_map_active) {
            uint16_t rdrop = (uint16_t)(enemy->source->rad_drop > 0 ? enemy->source->rad_drop : 0);
            bool is_radchest = false;
            uint8_t src_kind = enemy->is_prop ? 2u : 0u;
            if (strcmp(enemy->source->name, "RadChest") == 0) {
                rdrop = 25u; /* RadChest/Create_0.gml:20 */
                is_radchest = true; src_kind = 1u;
            } else if (strcmp(enemy->source->name, "RadChestBig") == 0) {
                rdrop = 45u; /* RadChestBig/Create_0.gml:19 */
                is_radchest = true; src_kind = 1u;
            } else if (strcmp(enemy->source->name, "RadMaggotChest") == 0) {
                rdrop = 0u; /* RadMaggotChest/Create_0.gml: no direct raddrop; Destroy_0.gml spawns 20 RadMaggots (2 rads each). */
                src_kind = 1u;
            } else if (!enemy->is_prop && game->player_race_id == NT_RACE_MELTING) {
                rdrop += 1u; /* objects/enemy/Destroy_0.gml:34: Melting +1 rad per enemy kill */
            }
            rdrop = (uint16_t)(rdrop + enemy->extra_raddrop); /* HorrorBullet/Collision_hitme.gml:9 */
            if (rdrop > 0u) {
                (void)nt_game_spawn_rads_ex(game, entity->x, entity->y, rdrop,
                    entity->vx, entity->vy, enemy->is_prop != 0u || is_radchest,
                    is_radchest, src_kind);
            }
        }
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
                /* WepMimic/Destroy_0.gml:4: scrWeaponPickupCreate(x, y, scrDecideWep(1), true) */
                const uint16_t wid = nt_game_decide_weapon(game, 1, false);
                (void)spawn_weapon_pickup(game, entity->x, entity->y, wid, true, false, true);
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
    if (!game || game->weapon_index >= nt_arsenal_weapon_count) return NULL;
    return &nt_arsenal_weapons[game->weapon_index];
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
    {
        const float base_spd = (game->players[0].active && game->players[0].max_speed > 0.0f) ?
            game->players[0].max_speed : nt_base_character.max_speed;
        const float max_spd = base_spd +
            (nt_game_has_mutation(game, NT_MUT_EXTRA_FEET) ? 0.5f : 0.0f); /* scrSkills.gml:265 */
        speed = sqrtf(player->vx * player->vx + player->vy * player->vy);
        if (speed > max_spd && speed > 0.0f) {
            const float scale = max_spd / speed;
            player->vx *= scale; player->vy *= scale;
            speed = max_spd;
        }
    }
    if (speed > 0.0f) {
        /* Extra Feet (Player/Step_0.gml:587) ignores ice & web friction! */
        const float fric = (!nt_game_has_mutation(game, NT_MUT_EXTRA_FEET) &&
            game->world_floor_friction && !game->debug_map_active) ?
            game->world_floor_friction(game->world_cb_user, player->x, player->y) :
            nt_base_character.friction;
        const float reduced = speed > fric ? speed - fric : 0.0f;
        const float scale = reduced / speed;
        player->vx *= scale; player->vy *= scale;
    }
    /* Strong Spirit animation & dynamic refill (Player/Step_0.gml:37-46,569-571; scrStrongSpiritRefill.gml:1-12) */
    if (game->strong_spirit_ready) {
        game->strong_spirit_anim += 0.1f;
        if (game->strong_spirit_anim >= 6.2f) game->strong_spirit_anim = 0.0f;
        game->strong_spirit_index = 0.0f;
    } else if (nt_game_has_mutation(game, NT_MUT_STRONG_SPIRIT)) {
        if (game->strong_spirit_index < 8.0f) game->strong_spirit_index += 0.4f;
        if (game->strong_spirit_can_refill && player->hp >= (int16_t)game->player_max_hp &&
            game->player_max_hp > 1.0f) {
            game->strong_spirit_ready = 1u;
            game->strong_spirit_can_refill = 0u;
            game->strong_spirit_index = 0.0f;
            spawn_player_fx(game, NT_PFX_STRONG_SPIRIT_REFILL, true, player->x, player->y, 12u);
        }
    }
    /* Hammerhead hold decay (Player/Step_0.gml:630) & transient player mutation FX advance */
    if (game->hammerhead_hold > 0.0f) {
        game->hammerhead_hold -= 1.0f;
        if (game->hammerhead_hold < 0.0f) game->hammerhead_hold = 0.0f;
    }
    if (game->debug_last_explo_ticks > 0u) --game->debug_last_explo_ticks;
    /* Hito 8 Etapa B/C/D: per-player active-ability state machine + first wave (Fish..Robot) + Chicken bleed. */
    if (game->players[0].active) {
        NtPlayerState *ps = &game->players[0];
        /* Chicken headless bleed & head regeneration (Player/Step_0.gml:205-219,285-286) */
        if (ps->race_id == NT_RACE_CHICKEN && ps->headless) {
            if (player->hp > 0) {
                ps->headless = 0u;
                ps->bleed_ticks = 0u;
            } else {
                ++ps->bleed_ticks;
                if (ps->bleed_ticks >= 150u) {
                    const NtPlayableCharacter *ch = nt_playable_character_by_id(ps->race_id);
                    ps->headless = 0u;
                    game->player_death_animation_ticks = ch ? ch->dead_ticks : 15u;
                    ++game->player_deaths;
                }
            }
        }
        /* Fish Roll trigger + active motion (scrPowers.gml:13-27, Player/Step_0.gml:142-182) */
        if (ps->race_id == NT_RACE_FISH && game->input.ability_pressed && ps->roll_ticks == 0u) {
            float rdx = mx, rdy = my, rlen = hypotf(rdx, rdy);
            if (rlen < 0.1f) {
                const float rad = game->aim_degrees * NT_PI / 180.0f;
                rdx = cosf(rad); rdy = -sinf(rad);
            } else { rdx /= rlen; rdy /= rlen; }
            ps->roll_dir_x = rdx; ps->roll_dir_y = rdy;
            ps->roll_ticks = 9u;
            ps->roll_angle = 0.0f;
            ps->ability_state = NT_ABILITY_ACTIVE;
            ++ps->ability_uses;
            spawn_weapon_fx(game, 19u, player->x, player->y, 0.0f, 0.0f, 0.0f, 10u);
        }
        if (ps->roll_ticks > 0u) {
            const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
            const float rspd = ps->max_speed + (tb ? 0.5f : 1.0f); /* Player/Step_0.gml:143 */
            if (tb && ps->race_id == NT_RACE_FISH && game->input.ability_held) {
                /* Fish Throne Butt: Water Boost (Player/Step_0.gml:577,603) continuous boost! */
                if (fabsf(game->input.move_x) > 0.1f || fabsf(game->input.move_y) > 0.1f) {
                    const float ml = hypotf(game->input.move_x, game->input.move_y);
                    ps->roll_dir_x = game->input.move_x / ml;
                    ps->roll_dir_y = game->input.move_y / ml;
                }
                ps->roll_ticks = 2u;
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
        if (ps->gun_warrant_ticks > 0u) --ps->gun_warrant_ticks;
        /* Crystal Shield active duration, deflection & enemy push (CrystalShield/Step_2.gml:28,83-94, Collision_projectile.gml:4-17) */
        if (ps->shield_active) {
            size_t pi, ei;
            /* Crystal Ultra B: Juggernaut (CrystalShield/Step_2.gml:12): slow move while shielding! */
            if (nt_game_has_ultra(game, NT_RACE_CRYSTAL, 2u)) {
                player->vx *= 0.45f;
                player->vy *= 0.45f;
            } else {
                player->vx = 0.0f;
                player->vy = 0.0f;
            }
            ps->shield_time += 1.0f; /* Extended duration (~2.0s total; shakes at >= 38.0f) */
            for (pi = 0; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
                NtGameProjectile *pr;
                if (!game->projectile_used[pi]) continue;
                pr = &game->projectile_storage[pi];
                if (!pr->hostile || pr->area_effect) continue;
                if (hypotf(pr->x - player->x, pr->y - player->y) <= 22.0f) {
                    if (pr->hostile == 4u || pr->hostile == 14u || pr->hostile == 15u || pr->hostile == 19u) {
                        nt_game_destroy_projectile(game, pi); /* typ == 2 destroyed */
                    } else {
                        const float out_ang = atan2f(-(pr->y - player->y), pr->x - player->x);
                        const float spd = hypotf(pr->vx, pr->vy);
                        const float rspd = spd > 1.0f ? spd : 6.0f;
                        pr->vx = cosf(out_ang) * rspd;
                        pr->vy = -sinf(out_ang) * rspd;
                        pr->visual_kind = pr->hostile;
                        pr->hostile = 0u;
                        pr->damage = pr->damage > 0.0f ? pr->damage * 2.0f : 6.0f;
                        spawn_weapon_fx(game, 21u, pr->x, pr->y, 0.0f, 0.0f, out_ang * 180.0f / NT_PI, 8u);
                    }
                }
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
            if (!game->input.ability_held || ps->shield_time >= 60.0f) {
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
                ps->shield_disappearing = 8u;
                ps->ability_state = NT_ABILITY_COOLDOWN;
            }
        } else if (ps->shield_disappearing > 0u) {
            --ps->shield_disappearing;
            if (ps->shield_disappearing == 0u) {
                ps->shield_time = 0.0f;
                ps->ability_state = NT_ABILITY_READY;
            }
        }
        /* Eyes Telekinesis (scrEyesTelekinesis.gml:1-42): push projectiles, pull enemies/pickups/rads */
        ps->telekinesis_active = (ps->race_id == NT_RACE_EYES && game->input.ability_held) ? 1u : 0u;
        if (ps->telekinesis_active) {
            size_t k;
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
                dx = pr->x - player->x; dy = pr->y - player->y;
                d = hypotf(dx, dy);
                if (!pr->hostile && nt_game_has_ultra(game, NT_RACE_EYES, 1u) && d <= 96.0f) {
                    /* Eyes Ultra A: Projectile Style (scrPowers.gml:53): hold own shots around Eyes! */
                    pr->x -= pr->vx * 0.85f;
                    pr->y -= pr->vy * 0.85f;
                } else if (d > 0.5f && fabsf(dx) <= 160.0f && fabsf(dy) <= 96.0f) {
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
                ee = nt_entity_get(&game->entities, en->entity);
                if (!ee) continue;
                dx = player->x - ee->x; dy = player->y - ee->y;
                d = hypotf(dx, dy);
                if (d > 4.0f && fabsf(dx) <= 160.0f && fabsf(dy) <= 96.0f) {
                    /* Eyes Ultra B: Monster Style (scrPowers.gml:71): push enemies away! */
                    const float sign = nt_game_has_ultra(game, NT_RACE_EYES, 2u) ? -2.5f : 1.0f;
                    const float lx = (dx / d) * str * sign, ly = (dy / d) * str * sign;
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
                if (d > 2.0f && fabsf(dx) <= 160.0f && fabsf(dy) <= 96.0f) {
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
                if (d > 2.0f && fabsf(dx) <= 160.0f && fabsf(dy) <= 96.0f) {
                    const float lx = (dx / d) * str, ly = (dy / d) * str;
                    if (!blocked(game, rd->x + lx, rd->y)) rd->x += lx;
                    if (!blocked(game, rd->x, rd->y + ly)) rd->y += ly;
                }
            }
        } else if (ps->race_id == NT_RACE_EYES && ps->ability_state == NT_ABILITY_ACTIVE) {
            ps->ability_state = NT_ABILITY_READY;
        }
        /* Triggered actives & generic Etapa B state machine */
        if (ps->race_id == NT_RACE_CRYSTAL) {
            /* scrPowers.gml:28-40: Shield starts ONLY on fresh press (no infinite re-trigger while held),
               plus shield_disappearing cooldown fade (CrystalShield/Step_2.gml:83-94). */
            if (game->input.ability_pressed && !ps->shield_active && ps->shield_disappearing == 0u) {
                ps->shield_active = 1u;
                ps->shield_time = 0.0f;
                ps->ability_state = NT_ABILITY_ACTIVE;
                ++ps->ability_uses;
                spawn_weapon_fx(game, 19u, player->x, player->y, 0.0f, 0.0f, 0.0f, 10u);
            }
        } else if (ps->race_id == NT_RACE_FISH) {
            /* Triggered and stepped above in roll_ticks block (zero 1-frame latency). */
        } else if (ps->race_id == NT_RACE_MELTING) {
            if (ps->ability_timer > 0u) {
                --ps->ability_timer;
                if (ps->ability_timer == 0u) ps->ability_state = NT_ABILITY_READY;
            }
            if (game->input.ability_pressed) {
                /* scrPowers.gml:87-115,464-510: explode ALL corpses on screen immediately! */
                size_t ci;
                bool exploded_any = false;
                for (ci = 0; ci < NT_GAME_CORPSE_CAPACITY; ++ci) {
                    NtGameCorpse *c = &game->corpse_storage[ci];
                    if (!c->active) continue;
                    if (fabsf(c->x - player->x) > 160.0f || fabsf(c->y - player->y) > 96.0f) continue;
                    spawn_blood_streaks(game, c->x, c->y, 0.0f);
                    nt_game_spawn_explosion_typed(game, c->x, c->y, NT_EXPLO_MEAT);
                    /* Melting Throne Butt (scrPowers.gml:10,95-115): double corpse explosion! */
                    if (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT))
                        nt_game_spawn_explosion_typed(game, c->x, c->y, NT_EXPLO_MEAT);
                    c->active = 0u;
                    exploded_any = true;
                }
                if (game->world_explode_dead_props &&
                    game->world_explode_dead_props(game->world_cb_user, player->x, player->y,
                        160.0f, 96.0f, melting_explode_dead_prop_cb, game) > 0u) {
                    exploded_any = true;
                }
                /* Melting Ultra A: Brain Capacity (scrPowers.gml:107): explode live enemies with <= 5 HP! */
                if (nt_game_has_ultra(game, NT_RACE_MELTING, 1u)) {
                    size_t ei;
                    for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                        NtGameEnemy *en = &game->enemy_storage[ei];
                        const NtEntity *ee;
                        if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
                        ee = nt_entity_get_const(&game->entities, en->entity);
                        if (!ee || ee->hp <= 0 || ee->hp > 5) continue;
                        if (fabsf(ee->x - player->x) > 160.0f || fabsf(ee->y - player->y) > 96.0f) continue;
                        spawn_blood_streaks(game, ee->x, ee->y, 0.0f);
                        nt_game_spawn_explosion_typed(game, ee->x, ee->y, NT_EXPLO_MEAT);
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
        } else if (ps->race_id == NT_RACE_EYES) {
            /* Handled above in telekinesis_active block. */
        } else if (ps->race_id == NT_RACE_PLANT) {
            /* Plant Snare (scrPowers.gml:116-131): replace previous snare, launch TangleSeed at speed 12! */
            if (ps->ability_timer > 0u) {
                --ps->ability_timer;
                if (ps->ability_timer == 0u) ps->ability_state = NT_ABILITY_READY;
            }
            if (game->input.ability_pressed) {
                size_t si;
                const float rad = game->aim_degrees * NT_PI / 180.0f;
                for (si = 0; si < NT_GAME_SNARE_CAPACITY; ++si)
                    if (game->snares[si].active && game->snares[si].owner_player == 0u)
                        game->snares[si].active = 0u;
                for (si = 0; si < NT_GAME_SNARE_CAPACITY; ++si) {
                    if (!game->snares[si].active) {
                        NtGameSnare *sn = &game->snares[si];
                        memset(sn, 0, sizeof(*sn));
                        sn->x = player->x; sn->y = player->y;
                        sn->vx = cosf(rad) * 12.0f;
                        sn->vy = -sinf(rad) * 12.0f;
                        sn->active = 1u;
                        sn->owner_player = 0u;
                        ps->ability_state = NT_ABILITY_ACTIVE;
                        ps->ability_timer = 10u;
                        ++ps->ability_uses;
                        break;
                    }
                }
            }
        } else if (ps->race_id == NT_RACE_CHICKEN) {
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
                        pk->active = 1u; pk->visible = 1u; pk->thrown = 1u;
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
        } else if (ps->race_id == NT_RACE_REBEL) {
            /* Rebel Spawn Ally (scrPowers.gml:244-276, Ally/Create_0.gml:5,32): 1 HP first, 2 HP extra; heals all! */
            if (ps->ability_timer > 0u) {
                --ps->ability_timer;
                if (ps->ability_timer == 0u) ps->ability_state = NT_ABILITY_READY;
            }
            if (game->input.ability_pressed) {
                size_t ai, live_allies = 0u;
                int16_t cost;
                for (ai = 0; ai < NT_GAME_ALLY_CAPACITY; ++ai)
                    if (game->allies[ai].active) ++live_allies;
                cost = live_allies > 0u ? 2 : 1;
                if (game->debug_run_godmode || player->hp > cost) {
                    if (!game->debug_run_godmode) player->hp = (int16_t)(player->hp - cost);
                    for (ai = 0; ai < NT_GAME_ALLY_CAPACITY; ++ai)
                        if (game->allies[ai].active) game->allies[ai].hp = game->allies[ai].max_hp;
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
                                al->fire_cd = 10u;
                                al->decay_ticks = 160u; /* Ally/Create_0.gml:32 */
                                al->gun_angle = game->aim_degrees;
                                al->active = 1u;
                                spawn_weapon_fx(game, 19u, al->x, al->y, 0.0f, 0.0f, 0.0f, 10u);
                                ps->ability_state = NT_ABILITY_ACTIVE;
                                ps->ability_timer = 10u;
                                ++ps->ability_uses;
                                --to_spawn;
                            }
                        }
                    }
                }
            }
        } else if (ps->race_id == NT_RACE_HORROR) {
            /* Horror Rad Beam (scrPowers.gml:277-344): continuous HorrorBullet (special_kind=25u) costing rads! */
            if (ps->horrornorad_ticks > 0u) --ps->horrornorad_ticks;
            if (game->input.ability_held && (game->debug_run_godmode || game->rad >= 1u)) {
                ++ps->horror_beam_ticks;
                ps->horrornorad_ticks = 40u;
                /* Horror Throne Butt (scrPowers.gml:532-560): sustained beam heals +1 HP every 60 ticks! */
                if (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) &&
                    (ps->horror_beam_ticks % 60u) == 0u &&
                    player->hp > 0 && player->hp < (int16_t)game->player_max_hp) {
                    ++player->hp;
                }
                if (ps->ability_state != NT_ABILITY_ACTIVE) {
                    ps->ability_state = NT_ABILITY_ACTIVE;
                    ++ps->ability_uses;
                }
                if ((ps->horror_beam_ticks % 2u) == 1u) {
                    void *slot = NULL;
                    NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
                    NtGameProjectile *pr = (NtGameProjectile *)slot;
                    if (ph.index != UINT16_MAX && pr) {
                        const float rad = (game->aim_degrees + rng_range(&game->rng, -4.0f, 4.0f)) * NT_PI / 180.0f;
                        memset(pr, 0, sizeof(*pr));
                        pr->x = player->x + cosf(rad) * 8.0f;
                        pr->y = player->y - sinf(rad) * 8.0f;
                        pr->vx = cosf(rad) * 12.0f;
                        pr->vy = -sinf(rad) * 12.0f;
                        pr->angle_degrees = game->aim_degrees;
                        pr->damage = 3.0f;
                        pr->knockback = 2.0f;
                        pr->special_kind = 25u; /* HorrorBullet */
                        pr->lifetime_ticks = 26u;
                        if (!game->debug_run_godmode && game->rad > 0u) --game->rad;
                    }
                }
            } else {
                ps->horror_beam_ticks = 0u;
                if (ps->ability_state == NT_ABILITY_ACTIVE)
                    ps->ability_state = (game->rad == 0u && !game->debug_run_godmode) ?
                        NT_ABILITY_EMPTY : NT_ABILITY_READY;
            }
        } else if (ps->race_id == NT_RACE_ROGUE) {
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
                            aim_st->x = player->x + cosf(rad) * 96.0f;
                            aim_st->y = player->y - sinf(rad) * 96.0f;
                            aim_st->dir_deg = cur_aim;
                            aim_st->anim_index = 0.0f;
                            aim_st->active = 1u;
                            aim_st->aiming = 1u;
                            aim_st->remaining = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 10u : 5u; /* PortalStrike/Create_0.gml:9 */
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
        } else if (ps->ability_is_hold) {
            if (game->input.ability_held) {
                if (ps->ability_state != NT_ABILITY_ACTIVE) {
                    ps->ability_state = NT_ABILITY_ACTIVE;
                    ++ps->ability_uses;
                }
            } else if (ps->ability_state == NT_ABILITY_ACTIVE) {
                ps->ability_state = NT_ABILITY_READY;
            }
        } else {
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
    }
    {
        size_t fi;
        for (fi = 0; fi < NT_GAME_PLAYER_FX_CAPACITY; ++fi) {
            NtPlayerFx *fx = &game->player_fx[fi];
            if (fx->kind == NT_PFX_NONE) continue;
            if (fx->follow_player) { fx->x = player->x; fx->y = player->y; }
            fx->frame += 0.4f;
            if (fx->frame >= (float)fx->max_frames) fx->kind = NT_PFX_NONE;
        }
    }
    nx = player->x + player->vx;
    if (blocked(game, nx, player->y)) {
        /* Hammerhead (Player/Collision_Wall.gml:1-14): hold against wall >6 ticks, then break (no Scorch!) */
        if (nt_game_has_mutation(game, NT_MUT_HAMMERHEAD) && game->hammerhead_charges > 0u &&
            (fabsf(mx) > 0.35f || fabsf(my) > 0.35f)) {
            if (game->hammerhead_hold > 6.0f) {
                game->hammerhead_hold = 12.0f;
                --game->hammerhead_charges;
                spawn_player_fx(game, NT_PFX_HAMMERHEAD, false, nx, player->y, 5u);
                clear_walls_radius(game, nx, player->y, 20.0f, false);
            } else {
                game->hammerhead_hold += 2.0f;
            }
        }
        if (blocked(game, nx, player->y)) {
            player->vx *= 0.5f;
            nx = player->x + player->vx;
            if (blocked(game, nx, player->y)) player->vx = 0.0f;
        }
    }
    player->x += player->vx;
    ny = player->y + player->vy;
    if (blocked(game, player->x, ny)) {
        if (nt_game_has_mutation(game, NT_MUT_HAMMERHEAD) && game->hammerhead_charges > 0u &&
            (fabsf(mx) > 0.35f || fabsf(my) > 0.35f)) {
            if (game->hammerhead_hold > 6.0f) {
                game->hammerhead_hold = 12.0f;
                --game->hammerhead_charges;
                spawn_player_fx(game, NT_PFX_HAMMERHEAD, false, player->x, ny, 5u);
                clear_walls_radius(game, player->x, ny, 20.0f, false);
            } else {
                game->hammerhead_hold += 2.0f;
            }
        }
        if (blocked(game, player->x, ny)) {
            player->vy *= 0.5f;
            ny = player->y + player->vy;
            if (blocked(game, player->x, ny)) player->vy = 0.0f;
        }
    }
    player->y += player->vy;
    if (game->input.aim_valid) game->aim_degrees = game->input.aim_degrees;
    if (game->players[0].active && game->players[0].autoaim_percent > 0u) {
        game->aim_degrees = nt_game_compute_autoaim(game, 0u, game->aim_degrees, game->input.aim_valid);
    } else if (game->players[0].active) {
        game->players[0].autoaim_has_target = 0u;
    }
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
            (player->hp <= 0 && !(dispatch->game->players[0].active && dispatch->game->players[0].headless)) ?
                NT_GAME_STATE_DEAD :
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

static int weapon_index_by_id(uint16_t id);
static void spawn_weapon_fx(NtGame *game, uint8_t kind, float x, float y,
    float vx, float vy, float rotation, uint16_t life_frames)
{
    NtGameShell *fx;
    if (!game) return;
    fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (!fx) return;
    memset(fx, 0, sizeof(*fx));
    fx->x = x; fx->y = y;
    fx->vx = vx; fx->vy = vy;
    fx->rotation = rotation;
    fx->life_frames = life_frames;
    fx->bullet_hit = kind;
}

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

void nt_game_set_explode_props_cb(NtGame *game, NtGameExplodePropsFn cb)
{
    if (!game) return;
    game->world_explode_dead_props = cb;
}

static void melting_explode_dead_prop_cb(void *ctx, float x, float y)
{
    NtGame *game = (NtGame *)ctx;
    if (!game) return;
    spawn_blood_streaks(game, x, y, 0.0f);
    nt_game_spawn_explosion_typed(game, x, y, NT_EXPLO_MEAT);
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

const NtExplosionSpec nt_explosion_data[NT_EXPLO_COUNT] = {
    /* kind,            rad,   dmg,  kb,   life, decor, walls, scorch, hurts_pl, clr_proj */
    { NT_EXPLO_NORMAL, 24.0f,  5.0f, 6.0f, 23u,   3u,    1u,    1u,     1u,       0u },
    { NT_EXPLO_SMALL,  12.0f,  5.0f, 4.0f, 18u,  25u,    1u,    0u,     1u,       0u },
    { NT_EXPLO_GREEN,  24.0f, 12.0f, 6.0f, 23u,  26u,    1u,    1u,     1u,       0u },
    { NT_EXPLO_POPO,   24.0f,  8.0f, 6.0f, 22u,  11u,    1u,    0u,     1u,       1u },
    { NT_EXPLO_MEAT,   16.0f,  4.0f, 4.0f, 18u,  27u,    0u,    0u,     0u,       1u },
    { NT_EXPLO_PLASMA,      16.0f, 10.0f, 2.0f, 18u,  30u,    0u,    0u,     0u,       0u },
    { NT_EXPLO_ROGUE_BLAST,  30.0f,  8.0f, 6.0f, 18u,  33u,    1u,    1u,     0u,       1u },
    { NT_EXPLO_ROGUE_STRIKE, 30.0f,  8.0f, 6.0f, 18u,  33u,    1u,    1u,     1u,       1u }
};

static void spawn_blood_streaks(NtGame *game, float x, float y, float base_ang)
{
    /* BloodGrenade/Destroy_0.gml:11 & BloodBall/Destroy_0.gml:18-22: 3x BloodStreak at 120 deg */
    unsigned k;
    for (k = 0; k < 3u; ++k) {
        NtGameShell *bs = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!bs) break;
        memset(bs, 0, sizeof(*bs));
        bs->x = x; bs->y = y;
        bs->rotation = base_ang + (float)k * 120.0f;
        bs->life_frames = 14u;
        bs->bullet_hit = 28u; /* BloodStreak */
    }
}

static bool boss_point_in_hitbox(const NtGameBoss *b, float px, float py, float pad)
{
    const NtBossData *bd = b ? nt_boss_by_id(b->boss_id) : NULL;
    if (!b || !bd) return false;
    return px >= b->x + bd->bbox_left - pad && px <= b->x + bd->bbox_right + pad &&
           py >= b->y + bd->bbox_top - pad && py <= b->y + bd->bbox_bottom + pad;
}

void nt_game_spawn_explosion_typed(NtGame *game, float x, float y, NtExplosionKind kind)
{
    const NtExplosionSpec *spec;
    NtGameShell *ex;
    const NtEntity *pl;
    size_t ei, pi;
    if (!game || (unsigned)kind >= (unsigned)NT_EXPLO_COUNT) return;
    spec = &nt_explosion_data[kind];
    {
        const float crown_rad_scale = nt_game_has_crown(game, NT_CROWN_DEATH) ? 1.5f : 1.0f;
        const float eff_radius = spec->radius * crown_rad_scale;
        game->debug_last_explo_x = x;
        game->debug_last_explo_y = y;
        game->debug_last_explo_dmg_rad = eff_radius;
        game->debug_last_explo_wall_rad = spec->destroys_walls ? eff_radius : 0.0f;
        game->debug_last_explo_ticks = 30u;
        game->explo_prop_pending = 1u;
        game->explo_prop_x = x;
        game->explo_prop_y = y;
        game->explo_prop_rad = eff_radius + 6.0f;
        game->explo_prop_dmg = spec->damage;
        /* PizzaEntrance/Collision_Explosion.gml: explosion on 2-1 grate opens Pizza Sewers (102)! */
        (void)nt_game_trigger_pizza_grate(game, x, y, eff_radius + 8.0f);
        (void)nt_game_damage_proto_statue(game, x, y, eff_radius + 8.0f, spec->damage);
    }
    ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (ex) {
        memset(ex, 0, sizeof(*ex));
        ex->x = x; ex->y = y;
        ex->life_frames = spec->life_frames;
        ex->bullet_hit = spec->decor_kind;
    }
    if (spec->destroys_walls) {
        clear_walls_radius(game, x, y, spec->radius + 4.0f, spec->leaves_scorch != 0u);
    }
    pl = nt_game_player(game);
    if (spec->hurts_player && !game->debug_map_active && pl &&
        hypotf(pl->x - x, pl->y - y) <= spec->radius + 4.0f) {
        if (!(nt_game_has_mutation(game, NT_MUT_BOILING_VEINS) && pl->hp <= 4)) {
            (void)nt_game_damage_player(game, spec->damage,
                atan2f(-(pl->y - y), pl->x - x) * 180.0f / NT_PI);
        }
    }
    for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
        NtGameEnemy *en = &game->enemy_storage[ei];
        const NtEntity *ee;
        if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
        if (kind == NT_EXPLO_POPO && is_idpd_enemy(en->source->name)) continue;
        ee = nt_entity_get_const(&game->entities, en->entity);
        if (ee && hypotf(ee->x - x, ee->y - y) <= spec->radius + 6.0f) {
            (void)nt_game_damage_enemy(game, en->entity, spec->damage, spec->knockback,
                atan2f(-(ee->y - y), ee->x - x) * 180.0f / NT_PI);
        }
    }
    for (ei = 0; ei < NT_GAME_BOSS_CAPACITY; ++ei) {
        const NtGameBoss *bs = &game->boss_storage[ei];
        if (!game->boss_used[ei] || !bs->active || bs->dead) continue;
        if (bs->z < -24.0f) continue;
        if (boss_point_in_hitbox(bs, x, y, spec->radius)) {
            (void)nt_game_damage_boss(game, ei, spec->damage);
        }
    }
    if (spec->clears_enemy_proj) {
        /* MeatExplosion/Collision_projectile.gml:1-3 & PopoExplosion/Collision_projectile.gml:7-9 */
        for (pi = 0; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
            NtGameProjectile *pr;
            if (!game->projectile_used[pi]) continue;
            pr = &game->projectile_storage[pi];
            if (!pr->hostile || pr->area_effect || pr->slash) continue;
            if (kind == NT_EXPLO_POPO && pr->grenade) continue;
            if (hypotf(pr->x - x, pr->y - y) <= spec->radius + 4.0f) {
                release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
            }
        }
    }
}

void nt_game_spawn_explosion(NtGame *game, float x, float y,
    float radius, float damage, uint8_t kind)
{
    if (!game) return;
    if (kind == 4u) {
        const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
        unsigned b;
        nt_game_spawn_explosion_typed(game, x, y - 8.0f, NT_EXPLO_NORMAL);
        for (b = 0; b < 16u; ++b) {
            float ang = base_ang + (float)b * 22.5f;
            float rad = ang * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 5.0f, 12.0f);
            void *slot = NULL;
            NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
            NtGameProjectile *p = (NtGameProjectile *)slot;
            if (ph.index == UINT16_MAX || !p) break;
            game->projectile_generations[ph.index] = ph.generation;
            memset(p, 0, sizeof(*p));
            p->x = x; p->y = y - 12.0f;
            p->vx = cosf(rad) * spd;
            p->vy = -sinf(rad) * spd;
            p->angle_degrees = ang;
            p->damage = 1.0f;
            p->friction = 0.6f;
            p->bouncing = 1u;
            p->hostile = 8u;
            p->lifetime_ticks = 45u;
        }
        return;
    }
    if (kind == 3u) {
        unsigned g;
        nt_game_spawn_explosion_typed(game, x, y, NT_EXPLO_NORMAL);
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
        return;
    }
    (void)radius; (void)damage;
    nt_game_spawn_explosion_typed(game, x, y,
        kind == 2u ? NT_EXPLO_POPO : (kind == 1u ? NT_EXPLO_GREEN : NT_EXPLO_NORMAL));
}

static void trigger_projectile_destroy_fx(NtGame *game, const NtGameProjectile *snap)
{
    /* Unified 1:1 GML Destroy_0 for player projectiles (wall, enemy, fuse, AND prop impact!). */
    const float sx_e = snap->x, sy_e = snap->y;
    const uint8_t sk = snap->special_kind;
    const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
    unsigned k;
    if (!game || snap->hostile) return;
    if (sk == 16u) {
        /* Nuke/Destroy_0.gml:7-9: 8x Explosion at 12 px (_ang += 60) */
        for (k = 0; k < 8u; ++k) {
            float a = (base_ang + (float)k * 60.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 12.0f, sy_e - sinf(a) * 12.0f, NT_EXPLO_NORMAL);
        }
        game->debug_last_shot_children = 8u;
    } else if (sk == 1u) {
        /* Rocket/Destroy_0.gml:5-19: 1x Explosion center + 3x SmallExplosion at 16 px (120 deg) */
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_NORMAL);
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_SMALL);
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 3u) {
        /* Grenade/Destroy_0.gml:1-7 (sticky=1): 3x Explosion at 16 px (120 deg) */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_NORMAL);
        }
        game->debug_last_shot_children = 3u;
    } else if (sk == 22u) {
        /* HeavyGrenade/Destroy_0.gml:2: GreenExplosion (dmg 12) */
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_GREEN);
    } else if (sk == 2u) {
        /* ClusterNade/Destroy_0.gml:1-12: 8x SmallGrenade (spd 3..5, friction 0.4) */
        const float pdir = atan2f(-snap->vy, snap->vx);
        for (k = 0; k < 8u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cg = (NtGameProjectile *)it;
            float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 3.0f, 5.0f);
            if (ch.index == UINT16_MAX || !cg) break;
            memset(cg, 0, sizeof(*cg));
            cg->weapon_id = 7u; cg->proj_sprite_id = 27u; cg->ammo_type = 4u; cg->damage = 5.0f; cg->knockback = 4.0f;
            cg->grenade = 1u; cg->friction = 0.4f; cg->x = sx_e; cg->y = sy_e;
            cg->vx = cosf(a) * spd + cosf(pdir) * 2.0f; cg->vy = -sinf(a) * spd - sinf(pdir) * 2.0f;
            cg->lifetime_ticks = 24u;
        }
        game->debug_last_shot_children = 8u;
    } else if (sk == 4u) {
        nt_game_spawn_explosion(game, sx_e, sy_e, 24.0f, 5.0f, 3u);
    } else if (sk == 18u) {
        /* BloodGrenade/Destroy_0.gml:6-11: 3x MeatExplosion at 24 px (120 deg) + 3x BloodStreak */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 24.0f, sy_e - sinf(a) * 24.0f, NT_EXPLO_MEAT);
        }
        spawn_blood_streaks(game, sx_e, sy_e, base_ang);
        game->debug_last_shot_children = 3u;
    } else if (sk == 12u) {
        /* BloodBall/Destroy_0.gml:5-22: PortalClear (no scorch) + 6x MeatExplosion at 24 px + 3x BloodStreak */
        clear_walls_radius(game, sx_e, sy_e, 32.0f, false);
        for (k = 0; k < 6u; ++k) {
            float a = (base_ang + (float)k * 60.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 24.0f, sy_e - sinf(a) * 24.0f, NT_EXPLO_MEAT);
        }
        spawn_blood_streaks(game, sx_e, sy_e, base_ang);
        game->debug_last_shot_children = 6u;
    } else if (sk == 17u) {
        /* PlasmaHuge/Destroy_0.gml:7-17: 4x PlasmaBig (90 deg) + PortalClear (r=48, no scorch) */
        clear_walls_radius(game, sx_e, sy_e, 48.0f, false);
        for (k = 0; k < 4u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cp = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 90.0f) * NT_PI / 180.0f;
            if (ch.index == UINT16_MAX || !cp) break;
            memset(cp, 0, sizeof(*cp));
            cp->weapon_id = 35u; cp->ammo_type = 5u; cp->damage = 12.0f; cp->knockback = 6.0f;
            cp->plasma = 1u; cp->special_kind = 9u; cp->proj_sprite_id = 43u;
            cp->x = sx_e; cp->y = sy_e; cp->vx = cosf(a) * 3.0f; cp->vy = -sinf(a) * 3.0f;
            cp->visual_scale = 1.4f;
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 9u) {
        /* PlasmaBig/Destroy_0.gml:8-16: 10x PlasmaBall (spd=2, 36 deg) + PortalClear (no scorch) */
        clear_walls_radius(game, sx_e, sy_e, 32.0f, false);
        for (k = 0; k < 10u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cp = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 36.0f) * NT_PI / 180.0f;
            if (ch.index == UINT16_MAX || !cp) break;
            memset(cp, 0, sizeof(*cp));
            cp->weapon_id = 34u; cp->ammo_type = 5u; cp->damage = 4.0f; cp->knockback = 4.0f;
            cp->plasma = 1u; cp->proj_sprite_id = 42u;
            cp->x = sx_e; cp->y = sy_e; cp->vx = cosf(a) * 2.0f; cp->vy = -sinf(a) * 2.0f;
            cp->visual_scale = 1.0f;
        }
        game->debug_last_shot_children = 10u;
    } else if (sk == 19u) {
        /* FlakBullet/Destroy_0.gml:1-6: 16x Bullet2 (spd 8..16) */
        for (k = 0; k < 16u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cb = (NtGameProjectile *)it;
            float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 8.0f, 16.0f);
            if (ch.index == UINT16_MAX || !cb) break;
            memset(cb, 0, sizeof(*cb));
            cb->weapon_id = 5u; cb->ammo_type = 2u; cb->damage = 2.0f; cb->knockback = 2.0f;
            cb->bouncing = 1u; cb->friction = NT_BULLET2_FRICTION; cb->proj_sprite_id = 2u; cb->x = sx_e; cb->y = sy_e;
            cb->vx = cosf(a) * spd; cb->vy = -sinf(a) * spd;
        }
        game->debug_last_shot_children = 16u;
    } else if (sk == 20u) {
        /* SuperFlakBullet/Destroy_0.gml:5-10: 5x FlakBullet (spd 12..16, 72 deg) */
        for (k = 0; k < 5u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cf = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 72.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 12.0f, 16.0f);
            if (ch.index == UINT16_MAX || !cf) break;
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 38u; cf->ammo_type = 2u; cf->damage = 6.0f; cf->knockback = 4.0f;
            cf->special_kind = 19u; cf->proj_sprite_id = 9u; cf->x = sx_e; cf->y = sy_e;
            cf->vx = cosf(a) * spd; cf->vy = -sinf(a) * spd; cf->lifetime_ticks = 14u;
        }
        game->debug_last_shot_children = 5u;
    } else if (sk == 11u) {
        /* Devastator/Destroy_0.gml:4-8: PortalClear + 4x PlasmaImpact (+-24 px) */
        clear_walls_radius(game, sx_e, sy_e, 32.0f, false);
        for (k = 0; k < 4u; ++k) {
            nt_game_spawn_explosion_typed(game,
                sx_e + rng_range(&game->rng, -24.0f, 24.0f),
                sy_e + rng_range(&game->rng, -24.0f, 24.0f), NT_EXPLO_PLASMA);
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 10u) {
        /* LightningBall/Destroy_0.gml:4-6: PortalClear + 9x Lightning bolts */
        clear_walls_radius(game, sx_e, sy_e, 32.0f, false);
        for (k = 0; k < 9u; ++k) {
            float a = rng_range(&game->rng, 0.0f, 360.0f);
            float len = rng_range(&game->rng, 60.0f, 120.0f);
            spawn_weapon_fx(game, 29u, sx_e, sy_e, len, 0.0f, a, 8u);
        }
        game->debug_last_shot_children = 9u;
    } else if (sk == 8u) {
        for (k = 0; k < 8u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cf = (NtGameProjectile *)it;
            float a = (float)k * 45.0f * NT_PI / 180.0f;
            if (ch.index == UINT16_MAX || !cf) break;
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 50u; cf->proj_sprite_id = 38u; cf->ammo_type = 4u; cf->damage = 2.0f;
            cf->special_kind = 7u; cf->lifetime_ticks = 24u; cf->x = sx_e; cf->y = sy_e;
            cf->vx = cosf(a) * 5.0f; cf->vy = -sinf(a) * 5.0f;
        }
        game->debug_last_shot_children = 8u;
    } else if (snap->grenade) {
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_NORMAL);
    } else if (snap->plasma) {
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_PLASMA);
    }
}

bool nt_game_trigger_projectile_impact(NtGame *game, size_t slot)
{
    NtGameProjectile snap;
    if (!game || slot >= NT_GAME_PROJECTILE_CAPACITY || !game->projectile_used[slot]) return false;
    snap = game->projectile_storage[slot];
    release_projectile(game, slot, PROJECTILE_DESTROY_HIT);
    trigger_projectile_destroy_fx(game, &snap);
    return true;
}

void nt_game_destroy_projectile(NtGame *game, size_t index)
{
    NtGameProjectile *p;
    if (!game || index >= NT_GAME_PROJECTILE_CAPACITY || !game->projectile_used[index]) return;
    p = &game->projectile_storage[index];
    /* Explosive projectiles (allied or enemy) detonate on prop impact! */
    if (p->grenade) {
        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 5.0f, 0u); /* Explosion/Create_0.gml:3 dmg=5 */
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
    static const float slash_extent[4] = { 22.0f, 22.0f, 22.0f, 22.0f };
    static const float shank_extent[4] = { 12.0f, 12.0f, 12.0f, 12.0f };
    const float *projectile_extent = projectile->slash ?
        (projectile->special_kind == 13u ? shank_extent : slash_extent) :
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
            (!projectile->plasma && (projectile->hit_targets & (UINT64_C(1) << i)))) continue;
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
            /* Bullet2/Create_0.gml:12-13 + Alarm_2.gml:1 + scr_hit.gml:123: point-blank +1 bonus damage for 2 ticks! */
            if (!projectile->hostile && projectile->bouncing && !projectile->grenade && projectile->age_frames <= 2u)
                damage += 1.0f;
            if (!projectile->hostile && projectile->special_kind == 25u)
                ++enemy->extra_raddrop; /* HorrorBullet/Collision_hitme.gml:9: raddrop++ per hit */
            hit = nt_game_damage_enemy(game, enemy->entity, damage,
                projectile->knockback, atan2f(-projectile->vy, projectile->vx) *
                180.0f / NT_PI);
            /* Recycle Gland (scr_hit.gml:103): 60% of hit Bullet1/HeavyBullet/BouncerBullet refund +1 bullet! */
            if (hit && !projectile->hostile && projectile->ammo_type == 1u &&
                nt_game_has_mutation(game, NT_MUT_RECYCLE_GLAND) &&
                nt_rng_bounded(&game->rng, 100u) < 60u) {
                const NtEntity *pl_rg = nt_entity_get_const(&game->entities, game->player);
                grant_ammo_amount(game, 1u, 1u);
                if (pl_rg) spawn_player_fx(game, NT_PFX_RECYCLE_GLAND, true, pl_rg->x, pl_rg->y, 8u);
            }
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
    p->knockback = plasma ? 2.0f : 6.0f; /* PlasmaImpact/Collision_hitme.gml:2 kb=2; Explosion kb=6 */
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
            game->world_on_wall_destroy(game->world_cb_user, p->x, p->y, 32.0f, true);
        }
        if (!game->debug_map_active) {
            const NtEntity *pl = nt_game_player(game);
            if (pl && hypotf(pl->x - p->x, pl->y - p->y) <= 32.0f) {
                (void)nt_game_damage_player(game, 5.0f,
                    atan2f(-(pl->y - p->y), pl->x - p->x) * 180.0f / NT_PI);
            }
        }
        /* Grenade/Collision_Explosion.gml:4: explosions detonate nearby grenades in chain reaction! */
        {
            size_t gi;
            for (gi = 0; gi < NT_GAME_PROJECTILE_CAPACITY; ++gi) {
                NtGameProjectile *gp;
                if (!game->projectile_used[gi]) continue;
                gp = &game->projectile_storage[gi];
                if (gp != p && gp->grenade && !gp->area_effect &&
                    hypotf(gp->x - p->x, gp->y - p->y) <= 36.0f) {
                    activate_area_effect(gp, false);
                }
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

static void spawn_flak_burst(NtGame *game, float x, float y, uint8_t flak_tier)
{
    /* FlakBullet/Destroy_0.gml: 12 Bullet2 radial; SuperFlakBullet: 2 FlakBullet + 12 Bullet2! */
    unsigned k;
    for (k = 0; k < 12u; ++k) {
        void *item = NULL;
        NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
        NtGameProjectile *c = (NtGameProjectile *)item;
        float ang, spd;
        if (h.index == UINT16_MAX || !c) break;
        memset(c, 0, sizeof(*c));
        ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        spd = rng_range(&game->rng, 10.0f, 16.0f);
        c->weapon_id = 5u;
        c->proj_sprite_id = 2u; /* sprBullet2 */
        c->ammo_type = 2u;
        c->damage = 2.0f;
        c->knockback = 2.0f;
        c->bouncing = 1u;
        c->x = x; c->y = y;
        c->vx = cosf(ang) * spd;
        c->vy = -sinf(ang) * spd;
        c->angle_degrees = ang * 180.0f / NT_PI;
        c->visual_scale = 1.0f;
    }
    if (flak_tier >= 2u) {
        for (k = 0; k < 2u; ++k) {
            void *item = NULL;
            NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
            NtGameProjectile *c = (NtGameProjectile *)item;
            float ang, spd;
            if (h.index == UINT16_MAX || !c) break;
            memset(c, 0, sizeof(*c));
            ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            spd = rng_range(&game->rng, 8.0f, 11.0f);
            c->weapon_id = 38u;
            c->proj_sprite_id = 9u; /* sprFlakBullet */
            c->ammo_type = 2u;
            c->damage = 5.0f;
            c->knockback = 6.0f;
            c->flak = 1u;
            c->friction = 0.4f;
            c->angle_degrees = ang * 180.0f / NT_PI;
            c->x = x; c->y = y;
            c->vx = cosf(ang) * spd;
            c->vy = -sinf(ang) * spd;
            c->visual_scale = 1.0f;
        }
    }
}

static void update_projectiles(NtGame *game)
{
    size_t i;
    /* Pre-pass: player melee slashes deflect/bat incoming projectiles BEFORE hostile projectiles
       move into a lunging player (matches GML Slash/Collision_projectile priority). */
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        NtGameProjectile *p;
        size_t j;
        if (!game->projectile_used[i]) continue;
        p = &game->projectile_storage[i];
        if (!p->slash || p->hostile || p->area_effect) continue;
        /* Slash/Collision_projectile.gml:4 + ToxicGas/Alarm_0.gml:2 (typ=2 after 10 ticks): Slash destroys ToxicGas! */
        for (j = 0; j < NT_GAME_DECOR_CAPACITY; ++j) {
            NtGameShell *tg = &game->decor_storage[j];
            if (tg->bullet_hit == 10u && tg->life_frames && tg->age_frames >= 10u &&
                tg->age_frames < tg->life_frames && hypotf(tg->x - p->x, tg->y - p->y) <= 28.0f) {
                tg->life_frames = 0u;
            }
        }
        for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
            NtGameProjectile *other;
            if (j == i || !game->projectile_used[j]) continue;
            other = &game->projectile_storage[j];
            if (other->slash || other->area_effect) continue;
            if (!other->hostile && !other->grenade && other->special_kind != 7u) continue;
            if (other->hostile == 16u || other->hostile == 7u || other->hostile == 18u) continue;
            if (hypotf(other->x - p->x, other->y - p->y) <= 26.0f) {
                const float ref_rad = game->aim_degrees * NT_PI / 180.0f;
                if (other->special_kind == 7u) {
                    /* Flame/Create_0.gml:2 (typ=2) + Slash/Collision_projectile.gml:4: Slash destroys Flame! */
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (p->special_kind == 13u) {
                    /* Slash/Collision_projectile.gml:4-6: Shank/EnergyShank destroys ALL projectiles (no deflect)! */
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                } else if (other->grenade || other->hostile == 19u ||
                    other->hostile == 17u || other->hostile == 25u) {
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
                    spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                } else if (other->hostile == 12u || other->hostile == 23u || other->hostile == 24u) {
                    NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (ex) {
                        memset(ex, 0, sizeof(*ex));
                        ex->x = other->x; ex->y = other->y;
                        ex->life_frames = 23u; ex->bullet_hit = other->hostile == 23u ? 11u : 3u;
                    }
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (other->hostile == 21u) {
                    if (!game->debug_map_active)
                        (void)nt_game_spawn_enemy_drop(game, "Guardian",
                            other->x, other->y, nt_rng_next(&game->rng));
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (other->hostile == 4u || other->hostile == 6u ||
                    other->hostile == 14u || other->hostile == 15u || other->hostile == 22u) {
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else {
                    const float rspd = fmaxf(5.0f, hypotf(other->vx, other->vy) * 1.2f);
                    other->vx = cosf(ref_rad) * rspd;
                    other->vy = -sinf(ref_rad) * rspd;
                    other->visual_kind = other->hostile;
                    other->hostile = 0u;
                    other->damage = other->damage > 0.0f ? other->damage * 2.0f : 6.0f;
                    spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                }
            }
        }
    }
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
            /* Bolt/Collision_Wall.gml:11-12 + Alarm_1.gml:2: 1 tick of wall-stick damage, then 30-tick dwell. */
            if (p->age_frames == 0u && !p->hostile) {
                (void)projectile_hit_enemy(game, p);
            }
            if (++p->age_frames >= 30u)
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue;
        }
        p->age_frames++;
        if (p->special_kind == 16u) {
            /* objects/Nuke/Step_0.gml:5-17: guided steering via live aim (Touch / C-Stick / CPP). */
            const float aim_rad = game->aim_degrees * NT_PI / 180.0f;
            float spd;
            p->vx += cosf(aim_rad) * 0.5f;
            p->vy -= sinf(aim_rad) * 0.5f;
            spd = hypotf(p->vx, p->vy);
            if (spd > 0.01f) {
                p->vx += (p->vx / spd) * 0.5f;
                p->vy += (p->vy / spd) * 0.5f;
            }
            spd = hypotf(p->vx, p->vy);
            if (spd > 5.0f) {
                p->vx = (p->vx / spd) * 5.0f;
                p->vy = (p->vy / spd) * 5.0f;
            }
            if ((p->age_frames & 1u) == 0u && spd > 0.01f) {
                spawn_weapon_fx(game, 16u, p->x - (p->vx / spd) * 6.0f,
                    p->y - (p->vy / spd) * 6.0f, 0.0f, 0.0f, 0.0f, 10u);
            }
        } else if (p->special_kind == 1u) {
            /* Rocket: accelerates +1/tick up to 12 px/tick (Rocket/Step_0.gml). */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f && spd < 12.0f) {
                const float ns = spd + 1.0f > 12.0f ? 12.0f : spd + 1.0f;
                p->vx *= ns / spd;
                p->vy *= ns / spd;
            }
            if ((p->age_frames & 1u) == 0u)
                spawn_weapon_fx(game, 16u, p->x, p->y, 0.0f, 0.0f, 0.0f, 10u);
        } else if (p->special_kind == 5u && !p->hostile) {
            /* Seeker (Seeker/Create_0.gml:4, Step_0.gml:4-18): steers ONLY toward enemies with clear LOS! */
            size_t ei;
            float best_d2 = 160.0f * 160.0f;
            float best_x = 0.0f, best_y = 0.0f;
            bool found = false;
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *te;
                float dx, dy, d2;
                if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (!te || te->state != NT_ENTITY_ALIVE) continue;
                dx = te->x - p->x; dy = te->y - p->y; d2 = dx * dx + dy * dy;
                if (d2 >= best_d2) continue;
                if (enemy_line_blocked(game, p->x, p->y, te->x, te->y)) continue; /* scrTargetIsVisible */
                best_d2 = d2; best_x = te->x; best_y = te->y; found = true;
            }
            if (found) {
                const float boost = nt_game_has_mutation(game, NT_MUT_BOLT_MARROW) ? 1.0f : 0.0f;
                const float accel = 1.0f + boost;
                const float max_spd = 6.0f + boost;
                const float tgt_ang = atan2f(-(best_y - p->y), best_x - p->x);
                float nspd;
                p->vx += cosf(tgt_ang) * accel;
                p->vy -= sinf(tgt_ang) * accel;
                nspd = hypotf(p->vx, p->vy);
                if (nspd > max_spd && nspd > 0.001f) {
                    p->vx *= max_spd / nspd;
                    p->vy *= max_spd / nspd;
                }
                p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
            }
        } else if (p->bolt && !p->stuck && !p->hostile && nt_game_has_mutation(game, NT_MUT_BOLT_MARROW)) {
            /* Bolt Marrow (Bolt/Step_0.gml:1-12, Bolt/Create_0.gml:7, Splinter/Create_0.gml:10,
               HeavyBolt/Create_0.gml:2): NEVER rotates (vx,vy)! Only snaps position when < 24 px
               (16 px for HeavyBolt) of nearest live enemy, preserving exact flight direction & angle! */
            size_t ei;
            const float marrow_dist = (p->damage >= 40.0f) ? 16.0f : 24.0f;
            float best_d2 = marrow_dist * marrow_dist;
            float best_x = 0.0f, best_y = 0.0f;
            bool found = false;
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *te;
                float dx, dy, d2;
                if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (!te || te->state != NT_ENTITY_ALIVE) continue;
                dx = te->x - p->x; dy = te->y - p->y; d2 = dx * dx + dy * dy;
                if (d2 < best_d2) { best_d2 = d2; best_x = te->x; best_y = te->y; found = true; }
            }
            if (found) {
                p->x = best_x - p->vx;
                p->y = best_y - p->vy;
            }
        } else if (p->special_kind == 6u && !p->hostile) {
            /* Disc (Disc/Step_0.gml:8-15): with Bolt Marrow, nudges 1 px/tick toward enemy within 32 px. */
            if (nt_game_has_mutation(game, NT_MUT_BOLT_MARROW)) {
                size_t ei;
                float best_d2 = 32.0f * 32.0f;
                float best_x = 0.0f, best_y = 0.0f;
                bool found = false;
                for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                    const NtGameEnemy *en = &game->enemy_storage[ei];
                    const NtEntity *te;
                    float dx, dy, d2;
                    if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
                    te = nt_entity_get_const(&game->entities, en->entity);
                    if (!te || te->state != NT_ENTITY_ALIVE) continue;
                    dx = te->x - p->x; dy = te->y - p->y; d2 = dx * dx + dy * dy;
                    if (d2 < best_d2) { best_d2 = d2; best_x = te->x; best_y = te->y; found = true; }
                }
                if (found && best_d2 > 0.01f) {
                    const float d = sqrtf(best_d2);
                    p->x += (best_x - p->x) / d;
                    p->y += (best_y - p->y) / d;
                }
            }
            /* Disc (Disc/Collision_Player.gml): can damage player after leaving hands! */
            if (p->age_frames >= 12u) {
                const NtEntity *pl = nt_game_player(game);
                if (!game->debug_map_active && pl && hypotf(pl->x - p->x, pl->y - p->y) <= 10.0f) {
                    (void)nt_game_damage_player(game, 4.0f, atan2f(-p->vy, p->vx) * 180.0f / NT_PI);
                    release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                    continue;
                }
            }
        } else if (p->special_kind == 7u) {
            /* Flame: slows down by friction 0.25 and flickers out. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.25f) {
                p->vx *= (spd - 0.25f) / spd;
                p->vy *= (spd - 0.25f) / spd;
            }
        } else if (p->special_kind == 10u && !p->hostile && (p->age_frames % 6u) == 0u) {
            /* LightningBall: zaps nearest enemy within 96 px every 6 ticks! */
            size_t ei;
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *te;
                if (!game->enemy_used[ei] || !en->active || en->dead) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (te && te->state == NT_ENTITY_ALIVE && hypotf(te->x - p->x, te->y - p->y) <= 96.0f) {
                    (void)nt_game_damage_enemy(game, en->entity, 8.0f, 2.0f,
                        atan2f(-(te->y - p->y), te->x - p->x) * 180.0f / NT_PI);
                    spawn_weapon_fx(game, 9u, p->x, p->y, hypotf(te->x - p->x, te->y - p->y), 0.0f,
                        atan2f(-(te->y - p->y), te->x - p->x) * 180.0f / NT_PI, 6u);
                    break;
                }
            }
        } else if (p->special_kind == 11u && !p->hostile) {
            /* Devastator/Step_0.gml:1-5: PlasmaImpact(x+orandom(16), y+orandom(16)) + jitter */
            nt_game_spawn_explosion_typed(game,
                p->x + rng_range(&game->rng, -16.0f, 16.0f),
                p->y + rng_range(&game->rng, -16.0f, 16.0f), NT_EXPLO_PLASMA);
            p->x += rng_range(&game->rng, -1.0f, 1.0f);
            p->y += rng_range(&game->rng, -1.0f, 1.0f);
        }
        if (p->bolt && !p->hostile && !p->stuck) {
            /* Bolt/Step_2.gml:2 + scrBoltTrail.gml:17-20: BoltTrail along flight segment. */
            spawn_weapon_fx(game, 17u, p->x, p->y, 0.0f, 0.0f,
                atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 8u);
        }
        if (p->plasma && !p->hostile) {
            /* PlasmaBall/Other_7.gml:1-3: after 2-frame spawn anim (image_speed=0.5 -> 4 ticks), speed jumps 2 -> 7! */
            if (p->age_frames == 4u) {
                const float spd = hypotf(p->vx, p->vy);
                if (spd > 0.0f) {
                    p->vx = (p->vx / spd) * 7.0f;
                    p->vy = (p->vy / spd) * 7.0f;
                }
            }
            /* PlasmaBall/Step_0.gml:10-11: PlasmaTrail every ~2 ticks. */
            if ((p->age_frames & 1u) == 0u) {
                spawn_weapon_fx(game, 18u,
                    p->x + rng_range(&game->rng, -4.0f, 4.0f),
                    p->y + rng_range(&game->rng, -4.0f, 4.0f),
                    0.0f, 0.0f, 0.0f, 10u);
            }
        }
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
                /* PopoExplosion/Collision_Wall.gml: IDPD grenades destroy terrain (Explosion/Create_0.gml:36: no Scorch)! */
                clear_walls_radius(game, p->x, p->y, 28.0f, false);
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
                for (ei = 0; ei < NT_GAME_BOSS_CAPACITY; ++ei) {
                    const NtGameBoss *bs = &game->boss_storage[ei];
                    if (!game->boss_used[ei] || !bs->active || bs->dead || bs->z < -24.0f) continue;
                    if (boss_point_in_hitbox(bs, p->x, p->y, 36.0f))
                        (void)nt_game_damage_boss(game, ei, player_batted ? 16.0f : 8.0f);
                }
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                continue;
            }
        }
        if (p->lifetime_ticks && p->age_frames >= p->lifetime_ticks) {
            NtGameProjectile snap = *p;
            /* BloodSlash/Other_7.gml:2: missing with Blood Hammer costs 1 HP! */
            if (snap.special_kind == 14u && snap.hit_targets == 0u && !snap.hostile) {
                (void)nt_game_damage_player(game, 1.0f, 0.0f);
            }
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            if (!snap.hostile && (snap.special_kind == 10u || snap.special_kind == 19u ||
                snap.special_kind == 20u || snap.special_kind == 12u || snap.special_kind == 18u ||
                snap.special_kind == 3u || snap.special_kind == 2u || snap.special_kind == 22u)) {
                trigger_projectile_destroy_fx(game, &snap);
            }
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
        if (p->hostile == 26u) {
            /* ScrapBossMissile (BigDogMissile): homing speed=2.0, HP=22 in knockback, explodes on wall/death! */
            const NtEntity *pl_m = nt_game_player(game);
            if (pl_m) {
                const float mdir = atan2f(-(pl_m->y - p->y), pl_m->x - p->x);
                float spd;
                p->vx += cosf(mdir) * 0.12f;
                p->vy -= sinf(mdir) * 0.12f;
                spd = hypotf(p->vx, p->vy);
                if (spd > 0.01f) { p->vx = (p->vx / spd) * 2.0f; p->vy = (p->vy / spd) * 2.0f; }
                p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
            }
            if (p->age_frames >= 160u || p->knockback <= 0.0f) {
                const float mx = p->x, my = p->y;
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                nt_game_spawn_explosion_typed(game, mx, my, NT_EXPLO_NORMAL);
                continue;
            }
        }
        if (p->hostile == 28u && p->age_frames >= 55u) {
            /* MomProjectile expiry -> ToxicGas cloud */
            const float mx = p->x, my = p->y;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            nt_game_spawn_explosion(game, mx, my, 24.0f, 0.0f, 3u);
            continue;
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
                            spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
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
                            spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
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
                if (!(game->debug_map_active == 1u && !p->hostile) &&
                    projectile_wall_at(game, p->x + p->vx * t, p->y, extent)) { hit_x = true; break; }
            }
            for (sample = 1; sample <= samples; ++sample) {
                const float t = (float)sample / (float)samples;
                const float sx = hit_x ? p->x : nx;
                if (!(game->debug_map_active == 1u && !p->hostile) &&
                    projectile_wall_at(game, sx, p->y + p->vy * t, extent)) { hit_y = true; break; }
            }
            if (!hit_x && !hit_y) { p->x = nx; p->y = ny; }
            else {
                if (hit_x) p->vx = -p->vx; else p->x = nx;
                if (hit_y) p->vy = -p->vy; else p->y = ny;
                old_speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
                new_speed = p->bouncer ? old_speed :
                    (p->grenade ? old_speed * 0.6f : old_speed * 0.8f + p->wallbounce);
                if (new_speed > 16.0f) new_speed = 16.0f;
                if (!p->grenade && !p->bouncer) p->wallbounce *= 0.95f;
                if (old_speed > 0.0f) {
                    p->vx *= new_speed / old_speed;
                    p->vy *= new_speed / old_speed;
                }
                /* Bullet2/Collision_Wall.gml:53 & Grenade/Collision_Wall.gml:20: Dust on wall bounce! */
                spawn_weapon_fx(game, 19u, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
            }
        } else {
            bool wall = false;
            for (sample = 1; sample <= samples; ++sample) {
                const float t = (float)sample / (float)samples;
                if (!(game->debug_map_active == 1u && !p->hostile) && projectile_wall_at(game, p->x + p->vx * t,
                    p->y + p->vy * t, extent)) { wall = true; break; }
            }
            if (wall) {
                const float contact = (float)(sample > 0u ? sample - 1u : 0u) /
                    (float)samples;
                p->x += p->vx * contact;
                p->y += p->vy * contact;
                if (p->slash) {
                    /* Slash/Collision_Wall.gml: stops at wall, spawns MeleeHitWall; EnergyHammerSlash destroys walls! */
                    if (p->special_kind == 21u && !p->hostile) {
                        clear_walls_radius(game, p->x, p->y, 20.0f, false);
                    }
                    if (p->vx != 0.0f || p->vy != 0.0f) {
                        spawn_weapon_fx(game, 20u, p->x, p->y, 0.0f, 0.0f,
                            atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 10u);
                    }
                    p->vx = p->vy = 0.0f;
                    continue;
                }
                if (p->bolt) {
                    /* Bolt/Collision_Wall.gml:8-12: Dust, speed=0, keep impact angle_degrees, alarm[0]=30, alarm[1]=1. */
                    if (fabsf(p->vx) > 0.001f || fabsf(p->vy) > 0.001f)
                        p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
                    spawn_weapon_fx(game, 19u, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
                    p->vx = p->vy = 0.0f;
                    p->stuck = 1u;
                    p->age_frames = 0u;
                    continue;
                }
                if (p->plasma) {
                    if (p->special_kind == 17u || p->special_kind == 9u) {
                        NtGameProjectile snap = *p;
                        release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                        trigger_projectile_destroy_fx(game, &snap);
                        continue;
                    }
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
                    clear_walls_radius(game, p->x, p->y, 28.0f, p->hostile != 23u);
                }
                if (p->special_kind == 3u) {
                    /* StickyGrenade/Collision_Wall.gml:11: sticks to wall until fuse! */
                    p->vx = p->vy = 0.0f;
                    continue;
                }
                if (p->special_kind == 1u || p->special_kind == 16u || p->special_kind == 2u ||
                    p->special_kind == 4u || p->special_kind == 8u || p->special_kind == 12u ||
                    p->special_kind == 18u || p->special_kind == 19u || p->special_kind == 20u ||
                    p->special_kind == 10u || p->special_kind == 22u) {
                    NtGameProjectile snap = *p;
                    release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                    trigger_projectile_destroy_fx(game, &snap);
                    continue;
                }
                if (p->flak) {
                    const float fx = p->x, fy = p->y;
                    const uint8_t ft = p->flak;
                    release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                    spawn_flak_burst(game, fx, fy, ft);
                    continue;
                }
                if (!p->hostile) spawn_weapon_fx(game, 19u, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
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
            if (!hit_any) {
                size_t bi;
                const float prad = p->slash ? 14.0f : (p->plasma ? 8.0f : 3.0f);
                for (bi = 0u; bi < NT_GAME_BOSS_CAPACITY; ++bi) {
                    const NtGameBoss *bs = &game->boss_storage[bi];
                    if (!game->boss_used[bi] || !bs->active || bs->dead) continue;
                    if (bs->z < -24.0f) continue; /* LilHunterFly airborne: untargetable while high in air */
                    if (boss_point_in_hitbox(bs, p->x, p->y, prad)) {
                        const float dmg = p->damage > 0.0f ? p->damage : 3.0f;
                        if (nt_game_damage_boss(game, bi, dmg)) {
                            hit_any = true;
                            if (!p->slash) break;
                        }
                    }
                }
            }
            if (!hit_any) {
                /* Shootable ScrapBossMissile (hostile == 26u, 22 HP in knockback): explodes & damages Big Dog! */
                size_t mi;
                for (mi = 0u; mi < NT_GAME_PROJECTILE_CAPACITY; ++mi) {
                    NtGameProjectile *mp = &game->projectile_storage[mi];
                    if (!game->projectile_used[mi] || mp->hostile != 26u) continue;
                    if (hypotf(mp->x - p->x, mp->y - p->y) <= (p->slash ? 18.0f : 10.0f)) {
                        const float dmg = p->damage > 0.0f ? p->damage : 3.0f;
                        mp->knockback -= dmg;
                        hit_any = true;
                        if (mp->knockback <= 0.0f) {
                            const float mx = mp->x, my = mp->y;
                            release_projectile(game, mi, PROJECTILE_DESTROY_HIT);
                            nt_game_spawn_explosion_typed(game, mx, my, NT_EXPLO_NORMAL);
                        }
                        if (!p->slash) break;
                    }
                }
            }
            if (hit_any) {
            if (p->plasma) {
                p->visual_scale -= 0.1f; /* scr_projectile_generic_plasma_hit (scr_hit.gml:139-145) */
                spawn_weapon_fx(game, 16u, p->x, p->y, 0.0f, 0.0f, 0.0f, 14u);
                p->x -= p->vx;
                p->y -= p->vy;
                if (p->visual_scale > 0.5f) continue;
                if (p->special_kind == 17u || p->special_kind == 9u) {
                    NtGameProjectile snap = *p;
                    release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                    trigger_projectile_destroy_fx(game, &snap);
                    continue;
                }
                activate_area_effect(p, true);
                continue;
            }
            if (p->special_kind == 1u || p->special_kind == 16u || p->special_kind == 2u ||
                p->special_kind == 4u || p->special_kind == 8u || p->special_kind == 12u ||
                p->special_kind == 18u || p->special_kind == 19u || p->special_kind == 20u ||
                p->special_kind == 10u || p->special_kind == 22u) {
                NtGameProjectile snap = *p;
                release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                trigger_projectile_destroy_fx(game, &snap);
                continue;
            }
            if (p->special_kind == 14u) {
                /* BloodSlash/Collision_hitme.gml:10: spawns MeatExplosion (dmg=4, clears enemy proj)! */
                nt_game_spawn_explosion_typed(game, p->x, p->y, NT_EXPLO_MEAT);
                continue;
            }
            if (p->flak) {
                const float fx = p->x, fy = p->y;
                const uint8_t ft = p->flak;
                release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                spawn_flak_burst(game, fx, fy, ft);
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
        if (p->flak) {
            const float spd = sqrtf(p->vx * p->vx + p->vy * p->vy);
            if (spd <= 1.2f) {
                const float fx = p->x, fy = p->y;
                const uint8_t ft = p->flak;
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                spawn_flak_burst(game, fx, fy, ft);
                continue;
            } else {
                const float reduced = spd > 0.4f ? spd - 0.4f : 0.0f;
                p->vx *= reduced / spd;
                p->vy *= reduced / spd;
            }
        }
        if ((p->bouncing && !p->bouncer) || p->grenade) {
            float speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
            /* GML built-in friction is applied each simulation frame. */
            if (speed > 0.0f) {
                if (p->grenade && p->age_frames == 6u) {
                    /* Grenade/Alarm_1.gml:1-7: friction=0.4 + 4 Smoke! */
                    unsigned sk;
                    p->friction = 0.4f;
                    for (sk = 0; sk < 4u; ++sk) {
                        const float sang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                        const float sspd = rng_range(&game->rng, 0.2f, 2.0f);
                        spawn_weapon_fx(game, 16u, p->x, p->y, cosf(sang) * sspd, -sinf(sang) * sspd, 0.0f, 15u);
                    }
                } else if (p->grenade && p->age_frames > 6u) {
                    p->friction = 0.4f;
                }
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
    for (i = 0; i < NT_GAME_BOSS_CAPACITY; ++i) {
        if (game->boss_used[i]) {
            NtHandle bh = { (uint16_t)i, game->boss_generations[i] };
            game->boss_storage[i].active = 0u;
            (void)nt_pool_release(&game->boss_pool, bh);
        }
    }
    game->debug_boss_room_active = 0u;
    game->debug_event_room_active = 0u;
    game->debug_event_triggered = 0u;
    game->throne_active = 0u;
    game->can_oasis = 0u;
    game->secret_portal_area = 0;
    game->van_can_board = 0u;
    game->van_boarded = 0u;
    game->cuz_active = 0u;
    game->cuz_crying = 0u;
    game->want_boss_active = 0u;
    game->want_van_active = 0u;
    game->want_boss_count = 0u;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        NtHandle h = { (uint16_t)i, game->pickup_generations[i] };
        if (nt_pool_release(&game->pickup_pool, h)) ++game->pickups_cleared_on_level;
    }
    memset(game->decor_storage, 0, sizeof(game->decor_storage));
    game->decor_ring.next = 0;
    game->decor_ring.count = 0;
    memset(game->pending_pickup_storage, 0, sizeof(game->pending_pickup_storage));
    game->pending_pickup_head = game->pending_pickup_count = 0;
    /* All ability room entities have persistent:false in GML .yy -> cleared on area/level change. */
    memset(game->allies, 0, sizeof(game->allies));
    memset(game->snares, 0, sizeof(game->snares));
    memset(game->strikes, 0, sizeof(game->strikes));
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
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) if (game->portal_used[i]) {
        NtHandle h = { (uint16_t)i, game->portal_generations[i] };
        (void)nt_pool_release(&game->portal_pool, h);
    }
    memset(game->portal_storage, 0, sizeof(game->portal_storage));
    memset(game->weapon_bursts, 0, sizeof(game->weapon_bursts));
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
    nt_game_reset_progression(game, game->rng.state ^ 0x51A7BEEFu);
    nt_game_set_character(game, game->player_race_id);
    if (player) player->hp = (int16_t)game->player_max_hp;
    game->player_last_hp = game->player_max_hp;
    memset(game->ammo, 0, sizeof(game->ammo));
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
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
        game->player_invulnerability_ticks ||
        (game->players[0].active && game->players[0].shield_active)) return false;
    player = nt_entity_get(&game->entities, game->player);
    if (!player || player->hp <= 0) return false;
    player->hp = (int16_t)((float)player->hp - damage);
    /* Rogue Blast Armor (scrPlayerProcTakeDamage.gml:31-39): PopoExplosion on damage (hurts_player=0!).
       Super Blast Armor (Ultra B) triggers 4 extra ring blasts! */
    if (game->player_race_id == NT_RACE_ROGUE) {
        nt_game_spawn_explosion_typed(game, player->x, player->y, NT_EXPLO_ROGUE_BLAST);
        if (nt_game_has_ultra(game, NT_RACE_ROGUE, 2u)) {
            nt_game_spawn_explosion_typed(game, player->x + 22.0f, player->y, NT_EXPLO_ROGUE_BLAST);
            nt_game_spawn_explosion_typed(game, player->x - 22.0f, player->y, NT_EXPLO_ROGUE_BLAST);
            nt_game_spawn_explosion_typed(game, player->x, player->y + 22.0f, NT_EXPLO_ROGUE_BLAST);
            nt_game_spawn_explosion_typed(game, player->x, player->y - 22.0f, NT_EXPLO_ROGUE_BLAST);
        }
    }
    /* Strong Spirit (Player/Step_0.gml:44,56): prevent lethal damage once per level! */
    if (player->hp <= 0 && game->strong_spirit_ready) {
        player->hp = 1;
        game->strong_spirit_ready = 0u;
        game->strong_spirit_can_refill = 0u;
        game->strong_spirit_index = 0.0f;
        game->player_invulnerability_ticks = 30u;
    } else {
        game->player_invulnerability_ticks = 6u; /* scr_hit.gml:15-20 */
    }
    game->player_animation_state = NT_GAME_STATE_HURT;
    game->player_image_index = 0.0f; /* scr_hit/scr_hit.gml:24-25 */
    player->vx += cosf(knockback_direction * NT_PI / 180.0f) * 4.0f;
    player->vy -= sinf(knockback_direction * NT_PI / 180.0f) * 4.0f;
    /* Sharp Teeth (scrPlayerProcTakeDamage.gml:6): deal 2x damage taken to all enemies on screen! */
    if (nt_game_has_mutation(game, NT_MUT_SHARP_TEETH)) {
        size_t ei;
        spawn_player_fx(game, NT_PFX_SHARP_TEETH, true, player->x, player->y, 7u);
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            NtGameEnemy *en = &game->enemy_storage[ei];
            NtEntity *te;
            if (!game->enemy_used[ei] || !en->active || en->dead) continue;
            te = nt_entity_get(&game->entities, en->entity);
            if (te && te->state == NT_ENTITY_ALIVE && hypotf(te->x - player->x, te->y - player->y) <= 240.0f) {
                (void)nt_game_damage_enemy(game, en->entity, damage * 2.0f, 2.0f, 0.0f);
            }
        }
    }
    if (player->hp <= 0) {
        NtPlayerState *ps = &game->players[0];
        if (game->player_race_id == NT_RACE_CHICKEN && ps->active && ps->bleed_ticks < 150u) {
            /* Chicken Hard to Kill (Player/Step_0.gml:232-276): headless bleed 0..150, -2 max_hp into headloses! */
            if (!ps->headless) {
                uint8_t loss = ps->max_hp >= 2u ? 2u : ps->max_hp;
                ps->headless = 1u;
                ps->bleed_ticks = 1u;
                ps->headloses = (uint8_t)(ps->headloses + loss);
                ps->max_hp = (uint8_t)(ps->max_hp - loss);
                game->player_max_hp = (float)ps->max_hp +
                    (nt_game_has_mutation(game, NT_MUT_RHINO_SKIN) ? 4.0f : 0.0f);
                spawn_blood_streaks(game, player->x, player->y, 0.0f);
            }
            player->hp = 0;
        } else {
            const NtPlayableCharacter *ch = nt_playable_character_by_id(game->player_race_id);
            game->player_death_animation_ticks = ch ? ch->dead_ticks : nt_base_character.death_animation_ticks;
            ++game->player_deaths;
        }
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
        /* Gamma Guts (enemy/Collision_Player.gml:3): enemies touching player take 6 dmg first! */
        if (nt_game_has_mutation(game, NT_MUT_GAMMA_GUTS) && !enemy->is_prop) {
            spawn_player_fx(game, NT_PFX_GAMMA_GUTS, true, player->x, player->y, 8u);
            (void)nt_game_damage_enemy(game, enemy->entity, 6.0f, 3.0f, 0.0f);
            if (enemy->dead || entity->hp <= 0) continue;
        }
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
    if (!(flags & NT_SPAWN_FLAG_PROP) && nt_game_has_mutation(game, NT_MUT_SCARIER_FACE)) {
        /* scrEnemyApplyCreationEffects.gml:18: Scarier Face reduces enemy HP by 20%! */
        const float sf = ceilf(enemy->max_hp * 0.8f);
        enemy->max_hp = sf < 1.0f ? 1.0f : sf;
    }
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
    entity->hp = (int16_t)enemy->max_hp; /* generated Create_0.gml value (+ Scarier Face if active) */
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
        enemy->alarm_ticks = game->debug_map_active ? 60u : (uint16_t)(90u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:19 */
        if (game->debug_map_active || (nt_rng_next(&local_rng) % 5u != 0u)) enemy->rage = 2u; /* MeleeFake ambush (80% in levels, 100% in Debug) */
    }
    if (strcmp(name, "RatkingRage") == 0) {
        enemy->ammo = 180u; /* Self-destruct timer (~6s) -> explodes into 5 FastRats */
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
        clear_walls_radius(game, entity->x, entity->y, 16.0f, false); /* PopoFreak/Create_0.gml:21: PortalClear */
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
    if (!game) return 0u;
    return game->enemy_spawn_queue.logical_enemies +
        (uint32_t)nt_game_live_bosses(game) +
        ((game->want_boss_active && game->current_subarea == 3u) ? (uint32_t)game->want_boss_count : 0u);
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
        /* scrPopEnemies.gml:57: Scrapyards 3-3 halves spawn chance (already rolled above) but STILL spawns normal enemies alongside Big Dog! */
        if (c->not_last && is_last && area_id != 3) continue;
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
    /* Vault (100), Campfire (0), Crib (107) and Palace 7-3 / HQ final have no normal enemies.
       Spawn Palace 7-3 Throne I and Loop 0-1 Throne II BEFORE returning early! */
    if (area_id == 7 && subarea >= max_subarea) {
        const float tx = (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        const float ty = 3.5f * (float)NT_GAME_TILE_SIZE;
        (void)nt_game_spawn_boss(game, NT_BOSS_NOTHING, tx, ty, (uint32_t)loops);
        return true;
    }
    if (area_id == 0) {
        if (loops > 0u) {
            const float tx = (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
            const float ty = (float)(game->map_height / 2u) * (float)NT_GAME_TILE_SIZE - 64.0f;
            (void)nt_game_spawn_boss(game, NT_BOSS_NOTHING2, tx, ty, (uint32_t)loops);
        }
        return true;
    }
    if (area_id == 107) {
        /* Crib (107-1): YungCuz sits on the couch (sprCuzIdle -> sprCuzCry when VenuzTV is destroyed!). */
        const NtEntity *pl_c = nt_game_player(game);
        game->cuz_active = 1u;
        game->cuz_crying = 0u;
        game->cuz_x = pl_c ? pl_c->x : (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        game->cuz_y = (pl_c ? pl_c->y : (float)(game->map_height / 2u) * (float)NT_GAME_TILE_SIZE) - 72.0f;
        game->cuz_anim = 0.0f;
        return true;
    }
    if (area_id == 100) {
        /* Crown Vault (100): GenCont/Alarm_2.gml:7-10 starts with 0 enemies;
           place CrownPickup at far sanctuary; 1st visit has NO CrownGuardians, 2nd+ awakens 2! */
        game->current_area_id = 100;
        game->vault_pickup_active = 1u;
        game->vault_pickup_x = (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        game->vault_pickup_y = (float)(game->map_height / 2u) * (float)NT_GAME_TILE_SIZE - 48.0f;
        return true;
    }
    if (area_id == 106 && subarea >= max_subarea) {
        /* IDPD HQ (106-3): Secret boss Last (IDPD Captain, 1100*(1+loops/3) HP)! */
        const float lx = (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        const float ly = 4.5f * (float)NT_GAME_TILE_SIZE;
        (void)nt_game_spawn_boss(game, NT_BOSS_LAST, lx, ly, (uint32_t)loops);
        return true;
    }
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
        const uint32_t base_cap = (loops == 0u) ?
            (10u + hard < 22u ? 10u + hard : 22u) :
            (16u + hard + (uint32_t)loops * 2u < 28u ? 16u + hard + (uint32_t)loops * 2u : 28u);
        const uint32_t max_cap = nt_game_has_crown(game, NT_CROWN_BLOOD) ?
            (base_cap + 6u < 34u ? base_cap + 6u : 34u) : base_cap;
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
    /* Secret-route 1:1 structures (GenCont/Alarm_2.gml:11-25, scrPopulate.gml:215,245, GenCont/Destroy_0.gml:115):
       - ProtoStatue: X-2 ONLY (in L0 ONLY 3-2 & 5-2; in L1+ 1-2, 3-2, 5-2, 7-2; max crown_visits < 3).
       - PizzaEntrance: 2-1 (1 instance).
       - CarVenus: 3-1 (1 instance).
       - IceFlower: 5-1 when player has Last Wish. */
    game->proto_statue_active = 0u; game->proto_statue_opened = 0u; game->proto_statue_charged = 0u; game->proto_statue_rad = 0u;
    game->pizza_grate_active = 0u; game->pizza_grate_open = 0u;
    game->venus_car_active = 0u; game->venus_car_repaired = 0u; game->venus_car_anim = 0.0f;
    game->ice_flower_active = 0u; game->ice_flower_feed = 0u;
    game->vault_pickup_active = 0u;
    {
        float sf_x = player ? player->x : 160.0f, sf_y = player ? player->y : 160.0f;
        float best_d = -1.0f;
        for (i = 0u; i < limit; ++i) {
            float px, py, d;
            if (game->tiles[i] != NT_TILE_FLOOR) continue;
            px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            d = player ? hypotf(px - player->x, py - player->y) : 160.0f;
            if (d >= 120.0f && d > best_d) { best_d = d; sf_x = px; sf_y = py; }
        }
        /* GenCont/Alarm_2.gml:11-25: ProtoStatue in X-2 (L0: ONLY 3-2 & 5-2; L1+: 1-2, 3-2, 5-2, 7-2) */
        if (game->crown_visits < 3u && max_subarea >= 3u && subarea == 2u &&
            ((loops > 0u && (area_id == 1 || area_id == 7)) || area_id == 3 || area_id == 5)) {
            game->proto_statue_active = 1u;
            game->proto_statue_x = sf_x;
            game->proto_statue_y = sf_y;
            game->proto_statue_max_hp = (int16_t)ceilf(120.0f * (1.0f + (float)loops / 10.0f));
            game->proto_statue_hp = game->proto_statue_max_hp;
            clear_walls_radius(game, sf_x, sf_y, 36.0f, false);
        }
        if (area_id == 2 && subarea == 1u) {
            game->pizza_grate_active = 1u;
            game->pizza_grate_x = sf_x;
            game->pizza_grate_y = sf_y;
        }
        if (area_id == 3 && subarea == 1u) {
            game->venus_car_active = 1u;
            game->venus_car_x = sf_x;
            game->venus_car_y = sf_y;
        }
        if (area_id == 5 && subarea == 1u && nt_game_has_mutation(game, NT_MUT_LAST_WISH)) {
            game->ice_flower_active = 1u;
            game->ice_flower_x = sf_x;
            game->ice_flower_y = sf_y;
        }
    }
    /* Hito 10 Etapa D+E+F: Natural boss spawns:
       1-3 WantBoss (Big Bandit), 3-3 BecomeScrapBoss (Big Dog), 5-3 LilHunter,
       L1+ 2-1 FrogQueen (Mom), 4-1 HyperCrystal, 6-1 TechnoMancer (3 consoles),
       7-3 Nothing (Throne I), 0-1 L1+ Nothing2 (Throne II). */
    if (area_id == 1 && (subarea == 1u || subarea == 3u)) {
        /* 1-1: WantBoss watches CanOasis (>98% enemies + all chests); 1-3: Big Bandit (>=10% killed). */
        game->want_boss_active = 1u;
        game->want_boss_initial_enemies = (uint16_t)nt_game_live_enemies(game);
        game->want_boss_count = loops > 0u ? (uint8_t)(loops * 2u > 3u ? 3u : loops * 2u) : 1u;
        game->want_boss_timer = (subarea == 1u) ? 1u : 120u;
        game->want_boss_loops = (uint32_t)loops;
    } else if (area_id == 7 && subarea == 3u) {
        /* Palace 7-3: Nuclear Throne I at top center of the red carpet! */
        const float tx = (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        const float ty = 3.5f * (float)NT_GAME_TILE_SIZE;
        (void)nt_game_spawn_boss(game, NT_BOSS_NOTHING, tx, ty, (uint32_t)loops);
    } else if (area_id == 0 && loops > 0u) {
        /* Campfire 0-1 (Loop): Nuclear Throne II! */
        const float tx = (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        const float ty = (float)(game->map_height / 2u) * (float)NT_GAME_TILE_SIZE - 64.0f;
        (void)nt_game_spawn_boss(game, NT_BOSS_NOTHING2, tx, ty, (uint32_t)loops);
    } else if ((area_id == 3 && subarea == 3u) || (area_id == 5 && subarea == 3u) ||
        (loops > 0u && subarea == 1u && (area_id == 2 || area_id == 4 || area_id == 6 || area_id == 104))) {
        const uint8_t bid = (area_id == 3) ? (uint8_t)NT_BOSS_SCRAP :
            ((area_id == 5) ? (uint8_t)NT_BOSS_LIL_HUNTER :
            ((area_id == 2) ? (uint8_t)NT_BOSS_FROG_QUEEN :
            ((area_id == 4 || area_id == 104) ? (uint8_t)NT_BOSS_HYPER_CRYSTAL : (uint8_t)NT_BOSS_TECHNOMANCER)));
        const unsigned spawn_n = (bid == NT_BOSS_TECHNOMANCER) ? (2u + (unsigned)loops) : 1u;
        unsigned sn;
        for (sn = 0u; sn < spawn_n; ++sn) {
            float best_d = -1.0f, bx = 0.0f, by = 0.0f;
            for (i = 0u; i < limit; ++i) {
                float px, py, d;
                if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
                px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
                py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
                d = player ? hypotf(px - player->x, py - player->y) : 200.0f;
                if (sn > 0u) d -= (float)sn * 40.0f;
                if (d > best_d) { best_d = d; bx = px; by = py; }
            }
            if (best_d > 0.0f) {
                NtHandle bh = nt_game_spawn_boss(game, bid,
                    bx + (float)sn * 64.0f, by, (uint32_t)loops);
                if (bh.index != UINT16_MAX) {
                    if (bid == NT_BOSS_LIL_HUNTER) {
                        game->boss_storage[bh.index].phase = 2u;
                        game->boss_storage[bh.index].z = -160.0f;
                    } else if (bid == NT_BOSS_TECHNOMANCER) {
                        game->boss_storage[bh.index].is_main = (sn == 0u) ? 1u : 0u;
                    }
                }
            }
        }
    }
    /* WantVan (L1+): scrPopulate.gml:284 repeat(_actual_loops) where _actual_loops = loops - hardmode! */
    if (loops > (uint16_t)game->hardmode && area_id >= 1 && area_id <= 7 && !(area_id == 7 && subarea >= max_subarea)) {
        const uint16_t actual_loops = (uint16_t)(loops - (uint16_t)game->hardmode);
        game->want_van_active = 1u;
        game->want_van_remaining = (uint8_t)(actual_loops > 4u ? 4u : actual_loops);
        game->want_boss_initial_enemies = (uint16_t)nt_game_live_enemies(game);
        game->want_boss_loops = (uint32_t)loops;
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
    for (i = 0; i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].id == id) return (int)i;
    return -1;
}

static NtGamePickup *add_pickup_typed_ptr(NtGame *game, NtPickupType type,
    float x, float y, float interaction_radius, uint16_t weapon_id,
    int16_t amount, uint8_t ammo_type)
{
    NtGamePickup *pickup = NULL;
    NtHandle h;
    if (!game || type < NT_PICKUP_WEAPON || type > NT_PICKUP_ROGUE_AMMO ||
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

uint16_t nt_game_decide_weapon(NtGame *game, int extra, bool curse)
{
    /* scripts/scrDecideWep/scrDecideWep.gml:1-60: full 117-weapon GML drop table
       filtered by drop_area <= level_hard + extra, curse tier_min, held-weapon avoidance,
       and Mansion (103) / Crib (107) Golden weapon drops. */
    uint16_t candidates[128];
    size_t count = 0, i;
    const NtWeaponData *primary = game ? current_weapon(game) : NULL;
    const uint16_t held_a = primary ? primary->id : 0u;
    const uint16_t held_b = game ? game->secondary_weapon_id : 0u;
    const int area_id = game ? (int)game->current_area_id : 1;
    const bool allow_gold = (area_id == 103 || area_id == 107);
    const bool is_loop = game && game->level_hard >= 14u;
    int tier_max = (game ? (int)game->level_hard + extra : extra) +
        (game && game->player_race_id == NT_RACE_ROBOT ? 1 : 0) +
        (game && nt_game_has_ultra(game, NT_RACE_ROBOT, 1u) ? 3 : 0); /* scrDecideWep.gml:15,20: Robot +1 / Refined Taste +3 */
    int tier_min = curse ? (tier_max < 3 ? (tier_max > 1 ? tier_max : 1) : 3) :
        (game && nt_game_has_ultra(game, NT_RACE_ROBOT, 1u) ? (tier_max > 4 ? tier_max - 3 : 1) : 0);
    const bool allow_dup = (game && game->player_race_id == NT_RACE_STEROIDS); /* scrDecideWep.gml:34 */
    if (tier_min > tier_max) tier_max = tier_min + 1;
    for (i = 0; i < nt_arsenal_weapon_count && count < 128u; ++i) {
        const NtWeaponData *w = &nt_arsenal_weapons[i];
        if (!w->implemented) continue;
        if (w->is_golden) {
            if (!allow_gold) continue;
            if ((w->id == 122u || w->id == 123u) && !is_loop) continue;
        } else {
            if (w->drop_area < 0) continue;
            if (w->drop_area < tier_min || w->drop_area > tier_max) continue;
            if (w->id == 104u && !curse) continue; /* wep_super_disc_gun: cursed only */
        }
        if (!allow_dup && (w->id == held_a || w->id == held_b)) continue;
        candidates[count++] = w->id;
    }
    if (!count) {
        for (i = 0; i < nt_arsenal_weapon_count && count < 128u; ++i) {
            const NtWeaponData *w = &nt_arsenal_weapons[i];
            if (!w->implemented || w->drop_area < 0 || w->is_golden) continue;
            if (w->id == held_a || w->id == held_b) continue;
            candidates[count++] = w->id;
        }
    }
    if (!count) return nt_slice_weapons[0].id;
    return candidates[game ? nt_rng_bounded(&game->rng, (uint32_t)count) : 0u];
}

void nt_game_cycle_arsenal_weapon(NtGame *game, int delta)
{
    size_t n;
    if (!game || nt_arsenal_weapon_count == 0u) return;
    n = nt_arsenal_weapon_count;
    if (delta >= 0) game->weapon_index = (game->weapon_index + (size_t)delta) % n;
    else game->weapon_index = (game->weapon_index + n - ((size_t)(-delta) % n)) % n;
    game->reload_frames = 0u;
}

static uint16_t decide_slice_weapon(NtGame *game, int extra)
{
    return nt_game_decide_weapon(game, extra, false);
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

uint16_t nt_game_ammo_cap(const NtGame *game, uint8_t ammo_type)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:131: Back Muscle raises cap (255->555 Bullets, 55->99 others). */
    if (ammo_type < 1u || ammo_type > 5u) return 0u;
    if (game && nt_game_has_mutation(game, NT_MUT_BACK_MUSCLE))
        return ammo_type == 1u ? 555u : 99u;
    return nt_ammo_type_capacity[ammo_type];
}

static void grant_ammo_amount(NtGame *game, uint8_t ammo_type, uint16_t amount)
{
    uint16_t capacity;
    unsigned total;
    if (!game || ammo_type < 1u || ammo_type > 5u) return;
    capacity = nt_game_ammo_cap(game, ammo_type);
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
    if (game->current_area_id == 100 && next_area_id != 100u) {
        ++game->crown_visits;
    }
    nt_game_record_waypoint(game, (int16_t)next_area_id, (uint8_t)next_subarea, (uint8_t)game->want_boss_loops);
    game->current_area_id = (int16_t)next_area_id;
    /* GameCont/Other_5.gml:136: hard += scrGameIsHardmode() ? 2 : 1 */
    game->level_hard = (uint16_t)(game->level_hard + (game->hardmode ? 2u : 1u));
    /* Crown of Luck (scrCrowns.gml:71-73): start every area at 1 HP! */
    if (nt_game_has_crown(game, NT_CROWN_LUCK)) {
        NtEntity *pl_lk = nt_entity_get(&game->entities, game->player);
        if (pl_lk && pl_lk->hp > 1) { pl_lk->hp = 1; game->player_last_hp = 1.0f; }
    }
    /* Fish Ultra B: Gun Warrant (GenCont/Destroy_0.gml:31): 7s (210 ticks) infinite ammo on level start! */
    if (nt_game_has_ultra(game, NT_RACE_FISH, 2u)) {
        game->players[0].gun_warrant_ticks = 210u;
    }
    /* Rebel Ultra A: Personal Guard (GenCont/Destroy_0.gml:36, Ally/Create_0.gml:11): start with 2 allies of 30 HP! */
    if (nt_game_has_ultra(game, NT_RACE_REBEL, 1u)) {
        const NtEntity *pl_pg = nt_game_player(game);
        if (pl_pg) {
            uint8_t gi, spawned_pg = 0u;
            for (gi = 0u; gi < NT_GAME_ALLY_CAPACITY && spawned_pg < 2u; ++gi) {
                if (!game->allies[gi].active) {
                    NtGameAlly *al = &game->allies[gi];
                    memset(al, 0, sizeof(*al));
                    al->x = pl_pg->x + (spawned_pg == 0u ? -14.0f : 14.0f);
                    al->y = pl_pg->y;
                    al->hp = 30; al->max_hp = 30;
                    al->appear_ticks = 12u; al->fire_cd = 10u; al->decay_ticks = 220u;
                    al->active = 1u;
                    ++spawned_pg;
                }
            }
        }
    }
    /* Rebel passive (Player/Other_4.gml:54-55): portals heal half of missing HP! */
    if (game->player_race_id == NT_RACE_REBEL) {
        NtEntity *pl_reb = nt_entity_get(&game->entities, game->player);
        if (pl_reb && pl_reb->hp > 0 && pl_reb->hp < (int16_t)game->player_max_hp) {
            int16_t heal = (int16_t)(((int16_t)game->player_max_hp - pl_reb->hp) / 2);
            pl_reb->hp = (int16_t)(pl_reb->hp + heal);
            if (pl_reb->hp > (int16_t)game->player_max_hp) pl_reb->hp = (int16_t)game->player_max_hp;
        }
    }
    /* Hito 7 Etapa D: Patience (+1 skillpoint next level), Hammerhead (25 walls), Strong Spirit (recharge at full HP). */
    if (game->patience_pending) {
        ++game->skillpoints;
        game->patience_pending = 0u;
    }
    if (nt_game_has_mutation(game, NT_MUT_HAMMERHEAD)) {
        game->hammerhead_charges = 25u;
        game->hammerhead_hold = 0.0f;
    }
        if (nt_game_has_mutation(game, NT_MUT_STRONG_SPIRIT)) {
        const NtEntity *pl = nt_game_player(game);
        game->strong_spirit_can_refill = 1u; /* GenCont/Destroy_0.gml: can_spirit = 1 on new level */
        if (pl && !game->strong_spirit_ready && pl->hp >= (int16_t)game->player_max_hp &&
            game->player_max_hp > 1.0f) {
            game->strong_spirit_ready = 1u;
            game->strong_spirit_can_refill = 0u;
            game->strong_spirit_index = 0.0f;
            spawn_player_fx(game, NT_PFX_STRONG_SPIRIT_REFILL, true, pl->x, pl->y, 12u);
        }
    }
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
    /* 3b) Open Mind (scrPopChests.gml:25): +1 extra Weapon/Ammo chest per level! */
    if (nt_game_has_mutation(game, NT_MUT_OPEN_MIND) &&
        pick_chest_cell(game, flags, count, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if (add_pickup_typed(game, (nt_rng_bounded(&rng, 2u) == 0u) ? NT_PICKUP_WEAPON_CHEST : NT_PICKUP_AMMO_CHEST,
            cx, cy, 0.0f, 0u, 0, 0u))
            ++spawned;
    }
    /* 4) RadChest / RadChestBig / RadMaggotChest canister (scrPopChests.gml:75-115).
       For Rogue, RadChest is replaced by RogueChest (Portal Strike canister, NO rad canisters). */
    if (pick_chest_cell(game, flags, count, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        if (game->player_race_id == NT_RACE_ROGUE) {
            if (add_pickup_typed(game, NT_PICKUP_ROGUE_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else {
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
    chance = drop->pickup_chance * need; /* scrDrop.gml:58 */
    if (nt_game_has_mutation(game, NT_MUT_RABBIT_PAW)) chance *= 1.4f; /* scrDrop.gml:27-28 */
    nt_rng_seed(&rng, seed);
    if ((float)(nt_rng_next(&rng) % 100u) < chance) {
        if (nt_game_has_mutation(game, NT_MUT_RABBIT_PAW))
            spawn_player_fx(game, NT_PFX_RABBIT_PAW, false, x, y, 8u);
        if (rng_unit(&rng) * game->player_max_hp > player->hp &&
            nt_rng_next(&rng) % 3u < 2u && player->hp < (int16_t)game->player_max_hp) {
            return nt_game_add_pickup(game, NT_PICKUP_HEALTH, x, y, 32.0f,
                0u, (int16_t)nt_area1_hp_pickup);
        }
        ammo_type = decide_ammo_type(game, true);
        capacity = ammo_type <= 5u ? nt_game_ammo_cap(game, ammo_type) : 0u;
        ammo_amount = ammo_type <= 5u ? nt_game_ammo_pickup_amount(game, ammo_type) : 0u;
        if (!ammo_amount || !capacity || game->ammo[ammo_type] >= capacity)
            return false;
        return add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 32.0f, 0u,
            (int16_t)ammo_amount, ammo_type);
    }
    /* scrDrop.gml:77-90: enemy weapon drop. */
    {
        /* Heavy Heart (scrDrop.gml): 2.5x enemy weapon drop chance! */
        const float wchance = drop->weapon_chance *
            (nt_game_has_mutation(game, NT_MUT_HEAVY_HEART) ? 2.5f : 1.0f);
        if (wchance > 0.0f && (float)(nt_rng_next(&rng) % 100u) < wchance) {
            const uint16_t wep_id = decide_slice_weapon(game, 0);
            return spawn_weapon_pickup(game, x, y, wep_id, true, false, true);
        }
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

void nt_game_set_area_id(NtGame *game, int16_t area_id)
{
    if (!game) return;
    game->current_area_id = area_id;
}

NtHandle nt_game_portal_spawn(NtGame *game, NtPortalKind kind,
    float x, float y, bool allow_inactive_debug)
{
    const NtHandle invalid = { UINT16_MAX, 0u };
    const NtPortalDef *def;
    NtHandle h;
    NtGamePortal *p;
    void *slot_ptr = NULL;
    if (!game) return invalid;
    def = nt_portal_def_get(kind);
    if (!def) return invalid;
    if (!def->active_in_normal_run && !allow_inactive_debug) return invalid;
    h = nt_pool_alloc(&game->portal_pool, &slot_ptr);
    if (h.index == UINT16_MAX || !slot_ptr) return invalid;
    p = (NtGamePortal *)slot_ptr;
    memset(p, 0, sizeof(*p));
    p->slot = h;
    p->kind = kind;
    p->x = x;
    p->y = y;
    p->image_index = 0.0f;
    p->state_ticks = 0u;
    p->lifetime_ticks = def->lifetime_ticks;
    p->active = 1u;
    p->shock_done = 0u;
    if (kind == NT_PORTAL_CLEAR) {
        /* PortalClear/Create_0.gml:1 + Collision_Wall.gml:1-6: clear 64x64 (+-32 px), live 5 ticks. */
        p->state = NT_PORTAL_STATE_IDLE;
        if (def->clear_half_extent > 0.0f)
            clear_walls_radius(game, x, y, def->clear_half_extent, false);
    } else if (def->spawn_frames > 0u) {
        p->state = NT_PORTAL_STATE_SPAWNING;
    } else {
        p->state = NT_PORTAL_STATE_IDLE;
    }
    return h;
}

const NtGamePortal *nt_game_portal_get(const NtGame *game, NtHandle handle)
{
    if (!game || handle.index >= NT_GAME_PORTAL_CAPACITY) return NULL;
    if (!game->portal_used[handle.index] ||
        game->portal_generations[handle.index] != handle.generation) return NULL;
    return &game->portal_storage[handle.index];
}

const NtGamePortal *nt_game_portal_first_exit(const NtGame *game)
{
    size_t i;
    if (!game) return NULL;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        const NtGamePortal *p = &game->portal_storage[i];
        if (!game->portal_used[i] || !p->active) continue;
        if (p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD ||
            p->kind == NT_PORTAL_EXIT_PROTO)
            return p;
    }
    return NULL;
}

size_t nt_game_live_portals(const NtGame *game)
{
    size_t i, count = 0u;
    if (!game) return 0u;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i)
        if (game->portal_used[i] && game->portal_storage[i].active) ++count;
    return count;
}

static void step_portal_pool(NtGame *game)
{
    size_t i;
    if (!game) return;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        NtGamePortal *p = &game->portal_storage[i];
        const NtPortalDef *def;
        if (!game->portal_used[i] || !p->active) continue;
        def = nt_portal_def_get(p->kind);
        if (!def) {
            p->active = 0u;
            (void)nt_pool_release(&game->portal_pool, p->slot);
            continue;
        }
        ++p->state_ticks;
        if (p->kind == NT_PORTAL_CLEAR) {
            if (p->lifetime_ticks > 0u) --p->lifetime_ticks;
            if (p->lifetime_ticks == 0u) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            }
            continue;
        }
        if (p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD) {
            const float idle_mod = (float)(def->idle_frames ? def->idle_frames : 4u);
            p->x = game->portal_x;
            p->y = game->portal_y;
            if (!game->portal_active) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            } else if (game->portal_transition_ready) {
                p->state = NT_PORTAL_STATE_DONE;
                p->image_index = (float)(def->disappear_frames ? def->disappear_frames - 1u : 0u);
            } else if (game->portal_player_hidden) {
                p->state = NT_PORTAL_STATE_DISAPPEARING;
                p->image_index = (float)(25u - game->portal_disappear_ticks) * def->anim_speed;
            } else if (game->portal_spawn_ticks > 0u) {
                p->state = NT_PORTAL_STATE_SPAWNING;
                p->image_index = (float)(8u - game->portal_spawn_ticks) * def->anim_speed;
            } else if (game->portal_entering) {
                p->state = NT_PORTAL_STATE_CLOSING;
                p->image_index = fmodf((float)game->portal_animation_ticks * def->anim_speed, idle_mod);
            } else {
                p->state = NT_PORTAL_STATE_IDLE;
                p->image_index = fmodf((float)game->portal_animation_ticks * def->anim_speed, idle_mod);
            }
            continue;
        }
        /* Generic state machine for ProtoPortal, BigPortal, IDPDSpawn, VanSpawn (Etapa C/D). */
        p->image_index += def->anim_speed;
        if (p->state == NT_PORTAL_STATE_SPAWNING) {
            if (p->image_index >= (float)(def->spawn_frames ? def->spawn_frames : 1u)) {
                p->state = NT_PORTAL_STATE_IDLE;
                p->image_index = 0.0f;
                p->state_ticks = 0u;
            }
        } else if (p->state == NT_PORTAL_STATE_IDLE || p->state == NT_PORTAL_STATE_CLOSING) {
            if (def->idle_frames > 0u)
                p->image_index = fmodf(p->image_index, (float)def->idle_frames);
            if (p->lifetime_ticks > 0u) {
                --p->lifetime_ticks;
                if (p->lifetime_ticks == 0u) {
                    p->state = NT_PORTAL_STATE_DISAPPEARING;
                    p->image_index = 0.0f;
                    p->state_ticks = 0u;
                }
            }
        } else if (p->state == NT_PORTAL_STATE_DISAPPEARING) {
            if (p->image_index >= (float)(def->disappear_frames ? def->disappear_frames : 1u)) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            }
        }
    }
}

static bool collect_pickup(NtGame *game, size_t nearest);

static void update_portal(NtGame *game)
{
    NtEntity *player;
    float dx, dy, distance, step;
    if (!game) return;
    if (game->debug_map_active) {
        step_portal_pool(game);
        return;
    }
    if (game->portal_active) ++game->portal_animation_ticks;
    if (!game->portal_active && game->portal_candidate_valid &&
        /* Horror Ultra B: Anomaly (GameCont/Step_0.gml:81): portal opens early when <= 3 enemies remain! */
        (nt_game_logical_enemies(game) == 0u ||
         (nt_game_has_ultra(game, NT_RACE_HORROR, 2u) && nt_game_logical_enemies(game) <= 3u))) {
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
            step_portal_pool(game);
            return;
        }
        game->portal_x = game->portal_candidate_x;
        game->portal_y = game->portal_candidate_y;
        game->portal_active = true;
        game->portal_spawn_ticks = 8u; /* sprPortalSpawn: 3 frames at image_speed .4. */
        game->portal_animation_ticks = 0u;
        /* Register exit portal in unified NtPool (Portal/Create_0.gml:17-20: HQ uses PopoPortal). */
        (void)nt_game_portal_spawn(game,
            (game->current_area_id == 106) ? NT_PORTAL_EXIT_IDPD : NT_PORTAL_EXIT_NORMAL,
            game->portal_x, game->portal_y, false);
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
    if (!game->portal_active) { step_portal_pool(game); return; }
    if (game->portal_spawn_ticks) --game->portal_spawn_ticks;
    if (game->portal_spawn_ticks) { step_portal_pool(game); return; } /* Portal/Other_7.gml:1-12 */
    player = nt_entity_get(&game->entities, game->player);
    if (!player) { step_portal_pool(game); return; }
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
            step_portal_pool(game);
            return;
        }
        if (game->portal_player_hidden && game->portal_disappear_ticks) {
            --game->portal_disappear_ticks;
            if (!game->portal_disappear_ticks) game->portal_transition_ready = true;
            step_portal_pool(game);
            return;
        }
        if (game->portal_transition_ready) { step_portal_pool(game); return; }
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
        step_portal_pool(game);
        return;
    }
    if (distance > 96.0f || distance == 0.0f ||
        enemy_line_blocked(game, player->x, player->y,
            game->portal_x, game->portal_y)) { step_portal_pool(game); return; }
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
    step_portal_pool(game);
}

static void portal_clear_overlapping_walls(NtGame *game)
{
    /* Portal sprite source bbox is 32x32, centered (sprPortalSpawn.yy:5-8,20,27,92).
       Portal/Collision_Wall calls scrWallDestroy on each overlapping Wall. */
    int x0, x1, y0, y1, x, y;
    if (!game || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) {
        game->world_on_wall_destroy(game->world_cb_user, game->portal_x, game->portal_y, 28.0f, false);
    }
    /* Portal/Create_0.gml:14 + PortalShock/Collision_prop.gml:4: destroy props in 44px radius (explosives detonate!) */
    game->portal_shock_pending = 1u;
    game->portal_shock_x = game->portal_x;
    game->portal_shock_y = game->portal_y;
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
                /* Steroids Ultra A: Ambidextrous (WeaponChest/Collision_Player.gml:16): drops 2 weapons! */
                const size_t wcnt = nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 2u : 1u;
                for (k = 0; k < wcnt; ++k)
                    (void)spawn_weapon_pickup(game, x + (float)k * 8.0f, y,
                        decide_slice_weapon(game, 0), true, false, true);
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
            } else if (chest_type == NT_PICKUP_GOLD_CHEST) {
                /* Prioridad A Etapa C (GoldChest/Collision_Player.gml:7-8): exact scrDecideWepGold()! */
                const uint16_t gw = nt_game_decide_wep_gold(game, game->want_boss_loops);
                if (gw != 0u) {
                    (void)spawn_weapon_pickup(game, x, y, gw, true, false, true);
                }
            } else if (chest_type == NT_PICKUP_GIANT_WEAPON_CHEST) {
                /* Adapted from 10 to 6 weapons to fit NT_GAME_PICKUP_CAPACITY (16). */
                for (k = 0; k < 6u; ++k)
                    (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 1),
                        true, false, true);
            } else if (chest_type == NT_PICKUP_ROGUE_CHEST) {
                /* objects/RogueChest/Collision_Player.gml:12: drops RogueAmmo canister! */
                (void)add_pickup_typed(game, NT_PICKUP_ROGUE_AMMO, x, y, 16.0f, 0u, 1, 0u);
            } else if (chest_type == NT_PICKUP_AMMO_CHEST) {
                /* Steroids Ultra B: Get Loaded (AmmoChest/Collision_Player.gml:11): ammo for ALL 5 types! */
                if (nt_game_has_ultra(game, NT_RACE_STEROIDS, 2u)) {
                    uint8_t at;
                    for (at = 1u; at <= 5u; ++at)
                        grant_ammo_amount(game, at, nt_game_ammo_pickup_amount(game, at));
                } else {
                    for (k = 0; k < 2u; ++k) {
                        const uint8_t ammo_type = decide_ammo_type(game, true);
                        grant_ammo_amount(game, ammo_type, nt_game_ammo_pickup_amount(game, ammo_type));
                    }
                }
            } else if (chest_type == NT_PICKUP_AMMO_CHEST_MYSTERY) {
                /* objects/AmmoChestMystery/Destroy_0.gml grants 3x mystery ammo directly. */
                for (k = 0; k < 3u; ++k) {
                    const uint8_t ammo_type = decide_ammo_type_mystery(game);
                    grant_ammo_amount(game, ammo_type, nt_game_ammo_pickup_amount(game, ammo_type));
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
                /* HealthChest/Collision_Player.gml:10-11: restores 1 lost Chicken max_hp (headloses). */
                if (game->players[0].active && game->players[0].headloses > 0u) {
                    --game->players[0].headloses;
                    ++game->players[0].max_hp;
                    game->player_max_hp += 1.0f;
                }
                if (player && heal > 0) {
                    player->hp = (int16_t)(player->hp + heal);
                    if (player->hp > (int16_t)game->player_max_hp)
                        player->hp = (int16_t)game->player_max_hp;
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
            if (!nt_arsenal_weapons[next].implemented) return false; /* Pending weapons cannot be equipped yet */
            /* Cursed weapon lock (objects/Player/Collision_WepPickup.gml:14-18). */
            if (game->primary_cursed && !new_cursed && game->secondary_weapon_id != 0u)
                return false;
            /* First pickup of a fresh weapon grants 2x ammo pickup amount. */
            if (p->has_ammo) {
                const uint8_t ammo_type = nt_arsenal_weapons[next].ammo_type;
                if (ammo_type >= 1u && ammo_type <= 5u) {
                    const uint16_t gain = (uint16_t)(2u * nt_game_ammo_pickup_amount(game, ammo_type));
                    grant_ammo_amount(game, ammo_type, gain);
                    game->debug_last_ammo_gained = gain;
                }
                p->has_ammo = 0u;
            }
            if (game->players[0].active && game->players[0].unarmed) {
                /* Chicken unarmed pickup: equip directly into primary without dropping old weapon! */
                game->weapon_index = (size_t)next;
                game->primary_cursed = new_cursed;
                game->reload_frames = 0u;
                game->players[0].unarmed = 0u;
                {
                    NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                    (void)nt_pool_release(&game->pickup_pool, collected);
                }
                ++game->pickups_collected;
                return true;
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
            /* Second Stomach (HPPickup/Collision_Player.gml:18): +2 HP extra from medkits! */
            mutable_player->hp += (int16_t)(p->amount + (nt_game_has_mutation(game, NT_MUT_SECOND_STOMACH) ? 2 : 0));
            if (mutable_player->hp > (int16_t)game->player_max_hp)
                mutable_player->hp = (int16_t)game->player_max_hp;
        } else if (p->type == NT_PICKUP_ROGUE_AMMO) {
            /* RogueAmmo/Collision_Player.gml:7-15: +1 (+2 with Super Portal Strike!) up to rogue_ammo_max. */
            NtPlayerState *ps = &game->players[0];
            if (ps->active && ps->rogue_ammo < ps->rogue_ammo_max) {
                const uint8_t add = nt_game_has_ultra(game, NT_RACE_ROGUE, 1u) ? 2u : 1u;
                ps->rogue_ammo = (uint8_t)(ps->rogue_ammo + add);
                if (ps->rogue_ammo > ps->rogue_ammo_max) ps->rogue_ammo = ps->rogue_ammo_max;
                if (ps->ability_state == NT_ABILITY_EMPTY) ps->ability_state = NT_ABILITY_READY;
            }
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

const NtWeaponData *nt_game_nearest_weapon_pickup(const NtGame *game)
{
    const NtEntity *player;
    size_t i, nearest = NT_GAME_PICKUP_CAPACITY;
    float nearest_d2 = 1.0e30f;
    if (!game) return NULL;
    player = nt_game_player(game);
    if (!player) return NULL;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        float dx, dy, d2;
        if (p->type != NT_PICKUP_WEAPON || !p->active || !p->visible) continue;
        dx = p->x - player->x; dy = p->y - player->y; d2 = dx * dx + dy * dy;
        if (player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
            player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
            player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
            player->y - nt_player_mask_extents[2] <= p->y + 13.0f && d2 < nearest_d2) {
            nearest = i; nearest_d2 = d2;
        }
    }
    if (nearest == NT_GAME_PICKUP_CAPACITY) return NULL;
    return nt_weapon_by_id(game->pickup_storage[nearest].weapon_id);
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
            /* Chicken Throw Weapon (WepPickup/Step_0.gml:10-36, Collision_hitme.gml:1-18, Collision_Wall.gml:4-8) */
            if (p->thrown) {
                const float tspd = hypotf(p->vx, p->vy);
                if (tspd < 1.0f) {
                    p->thrown = 0u;
                } else {
                    const float nx = p->x + p->vx, ny = p->y + p->vy;
                    bool bounced = false;
                    if (blocked(game, nx, p->y)) { p->vx = -p->vx * 0.4f; p->vy *= 0.4f; bounced = true; }
                    else p->x = nx;
                    if (blocked(game, p->x, ny)) { p->vy = -p->vy * 0.4f; p->vx *= 0.4f; bounced = true; }
                    else p->y = ny;
                    if (bounced) p->thrown = 2u; /* WepPickup/Collision_Wall.gml:7: friction = 0.5 after wall bounce */
                    p->angle += p->rotspeed * tspd * 2.0f;
                    if (p->thrown == 2u) {
                        const float ns = hypotf(p->vx, p->vy);
                        if (nt_game_has_ultra(game, NT_RACE_CHICKEN, 2u) && player) {
                            /* Chicken Ultra B: Determination (scrPowers.gml:227): thrown weapon returns! */
                            const float rdx = player->x - p->x, rdy = player->y - p->y;
                            const float rd = hypotf(rdx, rdy);
                            if (rd > 12.0f) {
                                p->vx = (rdx / rd) * 7.0f;
                                p->vy = (rdy / rd) * 7.0f;
                            } else {
                                p->vx = p->vy = 0.0f; p->thrown = 0u;
                            }
                        } else if (ns > 0.5f) {
                            p->vx *= (ns - 0.5f) / ns; p->vy *= (ns - 0.5f) / ns;
                        } else {
                            p->vx = p->vy = 0.0f; p->thrown = 0u;
                        }
                    }
                    if (tspd > 4.0f) {
                        size_t ei;
                        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                            NtGameEnemy *en = &game->enemy_storage[ei];
                            const NtEntity *ee;
                            if (!game->enemy_used[ei] || !en->active || en->dead) continue;
                            ee = nt_entity_get_const(&game->entities, en->entity);
                            if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 16.0f) {
                                const float ang = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
                                const float dmg = 22.0f + 2.0f * (float)game->level; /* WepPickup/Collision_hitme.gml:4 */
                                (void)nt_game_damage_enemy(game, en->entity, dmg, 6.0f, ang);
                                /* Chicken Throne Butt (WepPickup/Collision_hitme.gml:9): thrown weapon pierces enemies! */
                                if (!nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)) {
                                    p->vx = -p->vx * 0.35f; p->vy = -p->vy * 0.35f;
                                    p->thrown = 2u;
                                }
                                break;
                            }
                        }
                    }
                    continue;
                }
            }
            /* Player/Collision_WepPickup.gml:90-105: walking over a fresh WepPickup grants 2x ammo immediately! */
            if (p->has_ammo && p->visible &&
                player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
                player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
                player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
                player->y - nt_player_mask_extents[2] <= p->y + 13.0f) {
                const NtWeaponData *wd = nt_weapon_by_id(p->weapon_id);
                if (wd && wd->ammo_type >= 1u && wd->ammo_type <= 5u) {
                    const uint16_t gain = (uint16_t)(2u * nt_game_ammo_pickup_amount(game, wd->ammo_type));
                    grant_ammo_amount(game, wd->ammo_type, gain);
                    game->debug_last_ammo_gained = gain;
                }
                p->has_ammo = 0u;
            }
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
            /* Chicken Throw Weapon (WepPickup/Step_0.gml:10-36, Collision_hitme.gml:1-18, Collision_Wall.gml:4-8) */
            if (p->thrown) {
                const float tspd = hypotf(p->vx, p->vy);
                if (tspd < 1.0f) {
                    p->thrown = 0u;
                } else {
                    const float nx = p->x + p->vx, ny = p->y + p->vy;
                    bool bounced = false;
                    if (blocked(game, nx, p->y)) { p->vx = -p->vx * 0.4f; p->vy *= 0.4f; bounced = true; }
                    else p->x = nx;
                    if (blocked(game, p->x, ny)) { p->vy = -p->vy * 0.4f; p->vx *= 0.4f; bounced = true; }
                    else p->y = ny;
                    if (bounced) p->thrown = 2u; /* WepPickup/Collision_Wall.gml:7: friction = 0.5 after wall bounce */
                    p->angle += p->rotspeed * tspd * 2.0f;
                    if (p->thrown == 2u) {
                        const float ns = hypotf(p->vx, p->vy);
                        if (nt_game_has_ultra(game, NT_RACE_CHICKEN, 2u) && player) {
                            /* Chicken Ultra B: Determination (scrPowers.gml:227): thrown weapon returns! */
                            const float rdx = player->x - p->x, rdy = player->y - p->y;
                            const float rd = hypotf(rdx, rdy);
                            if (rd > 12.0f) {
                                p->vx = (rdx / rd) * 7.0f;
                                p->vy = (rdy / rd) * 7.0f;
                            } else {
                                p->vx = p->vy = 0.0f; p->thrown = 0u;
                            }
                        } else if (ns > 0.5f) {
                            p->vx *= (ns - 0.5f) / ns; p->vy *= (ns - 0.5f) / ns;
                        } else {
                            p->vx = p->vy = 0.0f; p->thrown = 0u;
                        }
                    }
                    if (tspd > 4.0f) {
                        size_t ei;
                        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                            NtGameEnemy *en = &game->enemy_storage[ei];
                            const NtEntity *ee;
                            if (!game->enemy_used[ei] || !en->active || en->dead) continue;
                            ee = nt_entity_get_const(&game->entities, en->entity);
                            if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 16.0f) {
                                const float ang = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
                                const float dmg = 22.0f + 2.0f * (float)game->level; /* WepPickup/Collision_hitme.gml:4 */
                                (void)nt_game_damage_enemy(game, en->entity, dmg, 6.0f, ang);
                                /* Chicken Throne Butt (WepPickup/Collision_hitme.gml:9): thrown weapon pierces enemies! */
                                if (!nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)) {
                                    p->vx = -p->vx * 0.35f; p->vy = -p->vy * 0.35f;
                                    p->thrown = 2u;
                                }
                                break;
                            }
                        }
                    }
                    continue;
                }
            }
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
        /* AmmoPickup/HPPickup Step_0.gml:25-34,41-49 + Plutonium Hunger (+64 px attraction)! */
        if (distance < (32.0f + (nt_game_has_mutation(game, NT_MUT_PLUTONIUM_HUNGER) ? 64.0f : 0.0f)) || game->portal_active) {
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

void nt_game_reset_progression(NtGame *game, uint32_t mutation_seed)
{
    uint8_t pi;
    if (!game) return;
    game->rad = 0u;
    game->level = 1u;
    game->max_rad = 60u; /* GameCont/Create_0.gml:24-25 */
    game->skillpoints = 0u;
    game->ultrapoints = 0u;
    game->rads_spawned_enemy = 0u;
    game->rads_spawned_chest = 0u;
    game->rads_spawned_prop = 0u;
    game->rads_collected_total = 0u;
    game->trajectory_test_active = 0u;
    game->heavyheart_count = 0u;
    game->patience_pending = 0u;
    game->level_up_fx_ticks = 0u;
    memset(game->mutations, 0, sizeof(game->mutations));
    memset(game->mutation_order, 0, sizeof(game->mutation_order));
    game->mutation_order_count = 0u;
    game->mutation_screen_active = 0u;
    game->ultra_screen_active = 0u;
    game->mutation_offer_count = 0u;
    for (pi = 0u; pi < NT_MAX_PLAYERS; ++pi) {
        game->players[pi].ultra_id_hook = 0u;
        game->players[pi].throne_butt_hook = 0u;
    }
    nt_rng_seed(&game->mutation_rng, mutation_seed ? mutation_seed : 0x51A7BEEFu);
}

bool nt_game_has_mutation(const NtGame *game, uint8_t mut_id)
{
    if (!game || mut_id == 0u || mut_id > NT_MUTATION_COUNT) return false;
    return game->mutations[mut_id] != 0u;
}

uint8_t nt_game_exp_bar_frame(const NtGame *game)
{
    /* scripts/scrDrawPlayerHUD/scrDrawPlayerHUD.gml:190: min(1, rad / max_rad) * 16 */
    float ratio;
    int frame;
    if (!game || game->max_rad == 0u) return 0u;
    ratio = (float)game->rad / (float)game->max_rad;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    frame = (int)floorf(ratio * 16.0f);
    if (frame < 0) frame = 0;
    if (frame > 16) frame = 16;
    return (uint8_t)frame;
}

void nt_game_add_rads(NtGame *game, uint32_t amount)
{
    /* objects/GameCont/Step_0.gml:42-98: max_rad = max(1, level) * 60, PLAYER_LEVEL_MAX = 10.
       Horror Ultra C (Meltdown, Step_0.gml:46): doubles level-10 rad cap (600 -> 1200)! */
    if (!game || amount == 0u) return;
    if (game->level == 0u) game->level = 1u;
    if (game->max_rad == 0u) game->max_rad = (uint32_t)game->level * 60u;
    if (game->level >= 10u && nt_game_has_ultra(game, NT_RACE_HORROR, 3u) && game->max_rad < 1200u)
        game->max_rad = 1200u;
    game->rads_collected_total += amount;
    game->rad += amount;
    while (game->rad >= game->max_rad) {
        if (game->level < 10u) {
            game->rad -= game->max_rad;
            ++game->level;
            game->max_rad = (uint32_t)game->level * 60u;
            if (game->level < 10u) ++game->skillpoints;
            else ++game->ultrapoints; /* GameCont/Step_0.gml:55-65: Level 10 triggers Ultra! */
            game->level_up_fx_ticks = 32u;
        } else {
            game->rad = game->max_rad;
            break;
        }
    }
}

size_t nt_game_spawn_rads_ex(NtGame *game, float x, float y, uint16_t amount,
    float src_vx, float src_vy, bool is_prop, bool is_radchest, uint8_t source_kind)
{
    /* scripts/scrRadDrop/scrRadDrop.gml:7-60 + objects/Rad/Create_0.gml:1-12.
       _high = instance_is(self, RadChest) ? 26 : 15; while (_amount > _high) BigRad (+10), else Rad (+1).
       Props share ONE random_angle at speed 16; enemies inherit (direction, speed).
       Each rad adds motion_add(random_angle, random(_amount * 0.5) + 5) and repeat(speed) speed *= 0.9. */
    size_t spawned = 0u;
    uint16_t rem = amount;
    const uint16_t high = is_radchest ? 26u : 15u;
    float base_dir = 0.0f, base_spd = 0.0f;
    uint8_t stalker_bolts = 0u;
    const bool stalker = (game && !is_prop && nt_game_has_ultra(game, NT_RACE_HORROR, 1u));
    if (!game || amount == 0u) return 0u;
    if (is_prop) {
        base_dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        base_spd = 16.0f;
    } else {
        base_spd = hypotf(src_vx, src_vy);
        base_dir = (base_spd > 0.01f) ? atan2f(-src_vy, src_vx) : 0.0f;
    }
    if (source_kind == 1u) game->rads_spawned_chest += amount;
    else if (source_kind == 2u) game->rads_spawned_prop += amount;
    else game->rads_spawned_enemy += amount;
    while (rem > 0u) {
        void *item = NULL;
        NtHandle h = nt_pool_alloc(&game->rad_pool, &item);
        NtGameRad *r = (NtGameRad *)item;
        float ang, add_spd, vx, vy, spd, dspd;
        int k, steps;
        uint8_t val = (rem > high) ? 10u : 1u;
        if (h.index == UINT16_MAX || !r) break;
        memset(r, 0, sizeof(*r));
        ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        add_spd = rng_range(&game->rng, 0.0f, (float)rem * 0.5f) + 5.0f;
        vx = cosf(base_dir) * base_spd + cosf(ang) * add_spd;
        vy = -sinf(base_dir) * base_spd - sinf(ang) * add_spd;
        spd = hypotf(vx, vy);
        dspd = spd;
        steps = (int)floorf(spd);
        if (steps > 32) steps = 32;
        for (k = 0; k < steps; ++k) dspd *= 0.9f;
        if (spd > 0.001f) {
            vx *= dspd / spd;
            vy *= dspd / spd;
        }
        r->x = x; r->y = y;
        r->vx = vx;
        r->vy = vy;
        r->angle_degrees = rng_range(&game->rng, 0.0f, 360.0f); /* Rad/Create_0.gml:2 */
        r->value = val;
        r->image_index = rng_range(&game->rng, 0.0f, 7.0f);
        r->blink = 30u;
        r->visible = 1u;
        r->active = 1u;
        {
            const uint32_t loops = game->level_hard >= 14u ? (game->level_hard - 14u) / 14u + 1u : 0u;
            const float base_t = 150.0f + rng_range(&game->rng, 0.0f, 30.0f);
            r->alarm_ticks = (uint16_t)ceilf(base_t / ((4.0f + (float)loops) * 0.25f));
        }
        game->rad_generations[h.index] = h.generation;
        /* Horror Ultra A: Stalker (scrRadDrop.gml:46-60): enemies explode in HorrorBullets! */
        if (stalker && stalker_bolts < 4u) {
            void *pslot = NULL;
            NtHandle ph = nt_pool_alloc(&game->projectile_pool, &pslot);
            NtGameProjectile *pr = (NtGameProjectile *)pslot;
            if (ph.index != UINT16_MAX && pr) {
                const float bang = atan2f(-vy, vx);
                memset(pr, 0, sizeof(*pr));
                pr->x = x; pr->y = y;
                pr->vx = cosf(bang) * 9.0f;
                pr->vy = -sinf(bang) * 9.0f;
                pr->angle_degrees = bang * 180.0f / NT_PI;
                pr->damage = 3.0f;
                pr->knockback = 1.0f;
                pr->special_kind = 25u; /* HorrorBullet */
                pr->lifetime_ticks = 45u;
                ++stalker_bolts;
            }
        }
        rem = (uint16_t)(rem - val);
        ++spawned;
    }
    return spawned;
}

size_t nt_game_spawn_rads(NtGame *game, float x, float y, uint16_t amount)
{
    return nt_game_spawn_rads_ex(game, x, y, amount, 0.0f, 0.0f, false, false, 0u);
}

static void update_rads(NtGame *game)
{
    /* objects/Rad/Step_0.gml:4-45 & Alarm_0.gml:1-6. */
    size_t i;
    const NtEntity *player = nt_game_player(game);
    const float attract_dist = 80.0f + (nt_game_has_mutation(game, NT_MUT_PLUTONIUM_HUNGER) ? 60.0f : 0.0f);
    const bool no_rad_attract = (game->players[0].active && game->players[0].horrornorad_ticks > 0u);
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i) {
        NtGameRad *r = &game->rad_storage[i];
        float spd;
        if (!game->rad_used[i] || !r->active) continue;
        r->image_index += (r->image_index < 1.0f) ? rng_range(&game->rng, 0.0f, 0.04f) : 0.4f;
        if (r->image_index >= 7.0f) r->image_index -= 7.0f;
        if (r->alarm_ticks > 0u) {
            --r->alarm_ticks;
        } else {
            if (r->blink > 0u) {
                r->visible ^= 1u;
                --r->blink;
                r->alarm_ticks = 2u;
            } else {
                NtHandle h = {(uint16_t)i, game->rad_generations[i]};
                r->active = 0u;
                (void)nt_pool_release(&game->rad_pool, h);
                continue;
            }
        }
        spd = hypotf(r->vx, r->vy);
        if (spd > 0.01f) {
            const float nx = r->x + r->vx, ny = r->y + r->vy;
            if (!blocked(game, nx, r->y)) r->x = nx; else r->vx = -r->vx;
            if (!blocked(game, r->x, ny)) r->y = ny; else r->vy = -r->vy;
            if (spd > 0.2f) {
                const float ns = spd - 0.2f;
                r->vx *= ns / spd;
                r->vy *= ns / spd;
            } else {
                r->vx = r->vy = 0.0f;
            }
        } else if (player && player->hp > 0) {
            const float dx = player->x - r->x, dy = player->y - r->y;
            const float dist = hypotf(dx, dy);
            if ((dist < attract_dist && !no_rad_attract) || game->portal_active) {
                if (dist > 0.01f) {
                    const float step = dist < 12.0f ? dist : 12.0f;
                    const float nx = r->x + (dx / dist) * step;
                    const float ny = r->y + (dy / dist) * step;
                    if (game->portal_active || !blocked(game, nx, ny)) {
                        r->x = nx;
                        r->y = ny;
                    } else {
                        /* Light mp_potential_step wall-corner steering (Rad/Step_0.gml:27). */
                        const float base_a = atan2f(-dy, dx);
                        const float a1 = base_a + 0.785398f;
                        const float a2 = base_a - 0.785398f;
                        if (!blocked(game, r->x + cosf(a1) * step, r->y - sinf(a1) * step)) {
                            r->x += cosf(a1) * step; r->y -= sinf(a1) * step;
                        } else if (!blocked(game, r->x + cosf(a2) * step, r->y - sinf(a2) * step)) {
                            r->x += cosf(a2) * step; r->y -= sinf(a2) * step;
                        } else {
                            r->x = nx; r->y = ny;
                        }
                    }
                }
            }
        }
        if ((player && player->hp > 0 && hypotf(player->x - r->x, player->y - r->y) <= 12.0f) ||
            (game->portal_active && hypotf(game->portal_x - r->x, game->portal_y - r->y) <= 20.0f)) {
            NtHandle h = {(uint16_t)i, game->rad_generations[i]};
            const float jx = rng_range(&game->rng, -3.0f, 3.0f);
            const float jy = rng_range(&game->rng, -3.0f, 3.0f);
            nt_game_add_rads(game, r->value);
            spawn_weapon_fx(game, r->value >= 10u ? 24u : 23u, r->x + jx, r->y + jy, 0.0f, 0.0f, 0.0f, 12u);
            r->active = 0u;
            (void)nt_pool_release(&game->rad_pool, h);
        }
    }
}

bool nt_game_has_ultra(const NtGame *game, uint8_t race_id, uint8_t ultra_num)
{
    if (!game || !game->players[0].active || ultra_num == 0u) return false;
    return game->players[0].race_id == race_id && game->players[0].ultra_id_hook == ultra_num;
}

bool nt_game_begin_ultra_screen(NtGame *game)
{
    /* objects/UltraIcon/Create_0.gml + LevCont/Create_0.gml:105-130: offers 2 Ultras (3 for Horror). */
    uint8_t count, i;
    if (!game || game->ultrapoints == 0u) return false;
    count = nt_ultra_count_for_race(game->player_race_id);
    if (count == 0u) return false;
    game->mutation_offer_count = count;
    for (i = 0u; i < count && i < NT_GAME_MUTATION_OFFER_MAX; ++i)
        game->mutation_offers[i] = (uint8_t)(i + 1u);
    game->ultra_screen_active = 1u;
    game->mutation_screen_active = 1u;
    return true;
}

bool nt_game_select_ultra_offer(NtGame *game, uint8_t offer_index)
{
    /* objects/UltraIcon/Other_10.gml:1-20 + scripts/scrUltras/scrUltras.gml:57-168. */
    uint8_t ultra_num;
    NtPlayerState *ps;
    NtEntity *pl;
    if (!game || !game->ultra_screen_active || offer_index >= game->mutation_offer_count) return false;
    ultra_num = game->mutation_offers[offer_index];
    ps = &game->players[0];
    pl = nt_entity_get(&game->entities, game->player);
    ps->ultra_id_hook = ultra_num;
    /* GameCont/Other_5.gml:30-43: choosing an Ultra as Y.V. sets gocrib = true -> enters 107-1 Crib! */
    if (ps->race_id == NT_RACE_VENUZ) {
        game->gocrib = 1u;
    }
    if (game->ultrapoints > 0u) --game->ultrapoints;
    /* Immediate one-time Ultra effects */
    if (ps->race_id == NT_RACE_CRYSTAL && ultra_num == 1u) {
        /* Fortress (scrUltras.gml:67): +6 max_hp and +6 hp */
        game->player_max_hp += 6.0f;
        if (pl) { pl->hp += 6; game->player_last_hp = (float)pl->hp; }
    } else if (ps->race_id == NT_RACE_MELTING && ultra_num == 2u) {
        /* Detachment (scrUltras.gml:82): +3 mutations, half max_hp (ceil) */
        const float half = ceilf(game->player_max_hp * 0.5f);
        game->player_max_hp = half < 1.0f ? 1.0f : half;
        if (pl && pl->hp > (int16_t)game->player_max_hp) {
            pl->hp = (int16_t)game->player_max_hp;
            game->player_last_hp = game->player_max_hp;
        }
        game->skillpoints = (uint8_t)(game->skillpoints + 3u);
    } else if (ps->race_id == NT_RACE_HORROR && ultra_num == 3u) {
        /* Meltdown (GameCont/Step_0.gml:46): double level-10 rad cap (600 -> 1200) */
        if (game->level >= 10u) game->max_rad = 1200u;
    } else if (ps->race_id == NT_RACE_ROGUE && ultra_num == 1u) {
        /* Super Portal Strike (RogueAmmo/Collision_Player.gml:7): double capacity (3 -> 6) */
        ps->rogue_ammo_max = 6u;
        ps->rogue_ammo = (uint8_t)(ps->rogue_ammo + 3u);
        if (ps->rogue_ammo > ps->rogue_ammo_max) ps->rogue_ammo = ps->rogue_ammo_max;
    } else if (ps->race_id == NT_RACE_FISH && ultra_num == 2u) {
        ps->gun_warrant_ticks = 210u;
    }
    game->ultra_screen_active = 0u;
    game->mutation_screen_active = 0u;
    game->mutation_offer_count = 0u;
    if (game->skillpoints > 0u) (void)nt_game_begin_mutation_screen(game);
    return true;
}

bool nt_game_begin_mutation_screen(NtGame *game)
{
    /* objects/LevCont/Create_0.gml:68-130 + scripts/scrDecideSkill/scrDecideSkill.gml:1-17.
       Uses dedicated game->mutation_rng (separate from combat rng & levelgen seed). */
    uint8_t count = 0u;
    unsigned slot, tries;
    const unsigned max_offers = nt_game_has_crown(game, NT_CROWN_DESTINY) ? 1u :
        (4u + (game && game->player_race_id == NT_RACE_HORROR ? 1u : 0u));
    if (!game) return false;
    if (game->skillpoints == 0u && game->ultrapoints > 0u)
        return nt_game_begin_ultra_screen(game);
    if (game->skillpoints == 0u) return false;
    game->ultra_screen_active = 0u;
    game->mutation_offer_count = 0u;
    for (slot = 0u; slot < max_offers && slot < NT_GAME_MUTATION_OFFER_MAX; ++slot) {
        uint8_t chosen = 0u;
        for (tries = 0u; tries < 100u; ++tries) {
            const uint8_t cand = (uint8_t)(1u + nt_rng_bounded(&game->mutation_rng, NT_MUTATION_COUNT));
            bool dup = false;
            unsigned j;
            if (cand == NT_MUT_HEAVY_HEART || game->mutations[cand]) continue;
            for (j = 0u; j < count; ++j) if (game->mutation_offers[j] == cand) { dup = true; break; }
            if (!dup) { chosen = cand; break; }
        }
        if (!chosen && slot == 0u) chosen = NT_MUT_LAST_WISH;
        if (!chosen) break;
        game->mutation_offers[count++] = chosen;
    }
    if (!game->mutations[NT_MUT_HEAVY_HEART] && game->heavyheart_count >= 3u && count > 0u) {
        game->mutation_offers[0] = NT_MUT_HEAVY_HEART; /* LevCont/Create_0.gml:91-99 */
    }
    game->mutation_offer_count = count;
    game->mutation_screen_active = count > 0u ? 1u : 0u;
    return game->mutation_screen_active != 0u;
}

bool nt_game_apply_mutation_direct(NtGame *game, uint8_t mid)
{
    const NtMutationData *md = nt_mutation_by_id(mid);
    NtEntity *player;
    if (!game || !md) return false;
    if (!game->mutations[mid]) {
        game->mutations[mid] = 1u;
        if (game->mutation_order_count < NT_MUTATION_COUNT)
            game->mutation_order[game->mutation_order_count++] = mid;
        if (md->is_weapon_mutation) ++game->heavyheart_count;
    }
    player = nt_entity_get(&game->entities, game->player);
    if (mid == NT_MUT_RHINO_SKIN) {
        /* scrSkills.gml:255-262: max_hp += 4, hp += 4 */
        game->player_max_hp += 4.0f;
        if (player) { player->hp += 4; game->player_last_hp = (float)player->hp; }
    } else if (mid == NT_MUT_LAST_WISH) {
        /* scrSkills.gml:275-302: full HP, +200 Bullets, +20 Shells/Bolts/Explo/Energy, uncurse */
        uint8_t at;
        if (player) { player->hp = (int16_t)game->player_max_hp; game->player_last_hp = game->player_max_hp; }
        grant_ammo_amount(game, 1u, 200u);
        for (at = 2u; at <= 5u; ++at) grant_ammo_amount(game, at, 20u);
        game->primary_cursed = 0u;
        game->secondary_cursed = 0u;
    } else if (mid == NT_MUT_THRONE_BUTT) {
        game->players[0].throne_butt_hook = 1u;
    } else if (mid == NT_MUT_PATIENCE) {
        game->patience_pending = 1u;
    } else if (mid == NT_MUT_HAMMERHEAD) {
        game->hammerhead_charges = 25u;
    } else if (mid == NT_MUT_STRONG_SPIRIT) {
        game->strong_spirit_ready = 1u;
        game->strong_spirit_can_refill = 0u;
        game->strong_spirit_index = 0.0f;
        if (player) spawn_player_fx(game, NT_PFX_STRONG_SPIRIT_REFILL, true, player->x, player->y, 12u);
    }
    return true;
}

void nt_game_debug_level_up(NtGame *game)
{
    if (!game) return;
    if (game->level < 10u) {
        nt_game_add_rads(game, game->max_rad - game->rad);
    } else {
        ++game->skillpoints;
    }
    if ((game->skillpoints > 0u || game->ultrapoints > 0u) && !game->mutation_screen_active)
        (void)nt_game_begin_mutation_screen(game);
}

bool nt_game_debug_toggle_mutation(NtGame *game, uint8_t mut_id)
{
    uint8_t i, j;
    if (!game || mut_id == 0u || mut_id > NT_MUTATION_COUNT) return false;
    if (!game->mutations[mut_id]) {
        return nt_game_apply_mutation_direct(game, mut_id);
    }
    game->mutations[mut_id] = 0u;
    for (i = 0u; i < game->mutation_order_count; ++i) {
        if (game->mutation_order[i] == mut_id) {
            for (j = i; (uint8_t)(j + 1u) < game->mutation_order_count; ++j)
                game->mutation_order[j] = game->mutation_order[j + 1u];
            --game->mutation_order_count;
            break;
        }
    }
    if (mut_id == NT_MUT_RHINO_SKIN && game->player_max_hp > 4.0f) {
        NtEntity *pl = nt_entity_get(&game->entities, game->player);
        game->player_max_hp -= 4.0f;
        if (pl && pl->hp > (int16_t)game->player_max_hp) {
            pl->hp = (int16_t)game->player_max_hp;
            game->player_last_hp = game->player_max_hp;
        }
    } else if (mut_id == NT_MUT_STRONG_SPIRIT) {
        game->strong_spirit_ready = 0u;
    } else if (mut_id == NT_MUT_HAMMERHEAD) {
        game->hammerhead_charges = 0u;
    }
    return true;
}

bool nt_game_debug_remove_last_mutation(NtGame *game)
{
    if (!game || game->mutation_order_count == 0u) return false;
    return nt_game_debug_toggle_mutation(game, game->mutation_order[game->mutation_order_count - 1u]);
}

bool nt_game_debug_set_ultra(NtGame *game, uint8_t ultra_id)
{
    uint8_t max_u;
    if (!game) return false;
    max_u = (game->player_race_id == NT_RACE_HORROR) ? 3u : 2u;
    if (ultra_id > max_u) ultra_id = 0u;
    game->players[0].ultra_id_hook = ultra_id;
    return true;
}

bool nt_game_debug_spawn_rad_source(NtGame *game, uint8_t kind)
{
    static const char *const k_sources[6] = {
        "RadChest", "RadChestBig", "RadMaggotChest", "Bandit", "Scorpion", "GoldScorpion"
    };
    const NtEntity *pl;
    float sx, sy;
    if (!game) return false;
    pl = nt_game_player(game);
    if (!pl) return false;
    sx = pl->x + 36.0f;
    sy = pl->y;
    if (blocked(game, sx, sy)) { sx = pl->x - 36.0f; }
    if (blocked(game, sx, sy)) { sx = pl->x; sy = pl->y + 36.0f; }
    if (blocked(game, sx, sy)) { sx = pl->x; sy = pl->y; }
    return nt_game_spawn_enemy(game, k_sources[kind % 6u], sx, sy,
        nt_rng_next(&game->rng));
}

void nt_game_setup_trajectory_test_scene(NtGame *game)
{
    /* Revision 5 Etapa B: deterministic 16x12 arena (32 px/tile) with 4 trajectory test scenarios:
       1) Wall between player (tx=5,ty=8 -> x=176,y=272) and enemy (tx=8,ty=8 -> x=272,y=272) -> wall at tx=7
       2) Side enemy at (x=224,y=192) (+48 px right) while firing straight UP (90 deg)
       3) Corner enemy behind L-wall at (tx=11,ty=4) (no LOS from player)
       4) Low-HP Maggot target at (tx=5,ty=4) directly above player for mid-flight kill test */
    static uint8_t s_traj_tiles[16u * 12u];
    uint16_t tx, ty;
    int widx;
    if (!game) return;
    memset(s_traj_tiles, NT_TILE_WALL, sizeof(s_traj_tiles));
    for (ty = 1u; ty < 11u; ++ty) {
        for (tx = 1u; tx < 15u; ++tx) s_traj_tiles[ty * 16u + tx] = NT_TILE_FLOOR;
    }
    for (ty = 6u; ty <= 10u; ++ty) s_traj_tiles[ty * 16u + 7u] = NT_TILE_WALL;
    for (tx = 9u; tx <= 12u; ++tx) s_traj_tiles[5u * 16u + tx] = NT_TILE_WALL;
    for (ty = 3u; ty <= 5u; ++ty) s_traj_tiles[ty * 16u + 9u] = NT_TILE_WALL;
    nt_game_set_level(game, s_traj_tiles, 16u, 12u, 5u, 8u);
    game->trajectory_test_active = 1u;
    widx = weapon_index_by_id(6u); /* wep_crossbow (Bolt) */
    if (widx >= 0) {
        game->weapon_index = (size_t)widx;
    }
    if (!nt_game_has_mutation(game, NT_MUT_BOLT_MARROW))
        (void)nt_game_apply_mutation_direct(game, NT_MUT_BOLT_MARROW);
    (void)spawn_enemy_with_flags(game, "Bandit", 8.5f * 32.0f, 8.5f * 32.0f, 101u, 0u);
    (void)spawn_enemy_with_flags(game, "Bandit", 5.5f * 32.0f + 48.0f, 6.0f * 32.0f, 102u, 0u);
    (void)spawn_enemy_with_flags(game, "Bandit", 11.5f * 32.0f, 4.0f * 32.0f, 103u, 0u);
    (void)spawn_enemy_with_flags(game, "Maggot", 5.5f * 32.0f, 4.0f * 32.0f, 104u, 0u);
}

size_t nt_game_format_rad_debug_hud(const NtGame *game, bool english,
    char *line1, size_t cap1, char *line2, size_t cap2)
{
    int n1 = 0, n2 = 0;
    const uint8_t ult = game ? game->players[0].ultra_id_hook : 0u;
    if (!game || !line1 || !cap1 || !line2 || !cap2) return 0u;
    if (english) {
        n1 = snprintf(line1, cap1, "L%u RAD %lu/%lu COL:%lu M:%u U:%u",
            (unsigned)game->level, (unsigned long)game->rad, (unsigned long)game->max_rad,
            (unsigned long)game->rads_collected_total,
            (unsigned)game->mutation_order_count, (unsigned)ult);
        n2 = snprintf(line2, cap2, "SRC E:%lu C:%lu P:%lu%s",
            (unsigned long)game->rads_spawned_enemy,
            (unsigned long)game->rads_spawned_chest,
            (unsigned long)game->rads_spawned_prop,
            game->trajectory_test_active ? " [TRAJ]" : "");
    } else {
        n1 = snprintf(line1, cap1, "N%u RAD %lu/%lu REC:%lu M:%u U:%u",
            (unsigned)game->level, (unsigned long)game->rad, (unsigned long)game->max_rad,
            (unsigned long)game->rads_collected_total,
            (unsigned)game->mutation_order_count, (unsigned)ult);
        n2 = snprintf(line2, cap2, "ORG E:%lu C:%lu P:%lu%s",
            (unsigned long)game->rads_spawned_enemy,
            (unsigned long)game->rads_spawned_chest,
            (unsigned long)game->rads_spawned_prop,
            game->trajectory_test_active ? " [TRAY]" : "");
    }
    return (n1 > 0 ? (size_t)n1 : 0u) + (n2 > 0 ? (size_t)n2 : 0u);
}

void nt_game_set_autoaim_percent(NtGame *game, uint8_t player_index, uint8_t percent)
{
    if (!game || player_index >= NT_MAX_PLAYERS) return;
    if (percent > 100u) percent = 100u;
    game->players[player_index].autoaim_percent = percent;
    if (percent == 0u) {
        game->players[player_index].autoaim_has_target = 0u;
        game->players[player_index].autoaim_target.index = UINT16_MAX;
        game->players[player_index].autoaim_target.generation = 0u;
    }
}

float nt_game_compute_autoaim(NtGame *game, uint8_t player_index, float raw_aim_deg, bool has_manual_aim)
{
    /* Hito 9 (adapted from objects/JoystickAttack/Other_10.gml:11-70):
       Pure deterministic function of game state (zero RNG, zero clock).
       Strict FOV (+-200x120 px) and wall LOS (!enemy_line_blocked). Never sees through walls! */
    NtPlayerState *ps;
    const NtEntity *pl;
    const NtWeaponData *wep;
    uint8_t pct;
    float cone_half, best_score = 1.0e30f, best_dir = raw_aim_deg;
    float best_tx = 0.0f, best_ty = 0.0f;
    NtEntityHandle best_handle;
    bool found = false;
    size_t i;
    if (!game || player_index >= NT_MAX_PLAYERS) return raw_aim_deg;
    ps = &game->players[player_index];
    pct = ps->autoaim_percent;
    if (pct == 0u) {
        ps->autoaim_has_target = 0u;
        ps->autoaim_cone_half_deg = 0.0f;
        return raw_aim_deg;
    }
    pl = nt_game_player(game);
    if (!pl || pl->hp <= 0) {
        ps->autoaim_has_target = 0u;
        return raw_aim_deg;
    }
    wep = current_weapon(game);
    cone_half = (pct >= 100u) ? 180.0f : (18.0f + 1.62f * (float)pct);
    ps->autoaim_cone_half_deg = cone_half;
    best_handle.index = UINT16_MAX;
    best_handle.generation = 0u;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        const NtEntity *te;
        float dx, dy, dist, dir, diff, score;
        bool is_prev;
        if (!game->enemy_used[i] || !en->active || en->dead || en->is_prop) continue;
        /* Exclude hidden/burrowed/faking-death enemies! */
        if (en->animation_state == NT_GAME_STATE_DEAD) continue;
        if (en->source && strcmp(en->source->name, "BigMaggot") == 0 && en->flight_phase == 2u) continue;
        te = nt_entity_get_const(&game->entities, en->entity);
        if (!te || te->state != NT_ENTITY_ALIVE || te->hp <= 0) continue;
        dx = te->x - pl->x;
        dy = te->y - pl->y;
        /* Strict field-of-view check (400x240 top screen half-extents) */
        if (fabsf(dx) > 200.0f || fabsf(dy) > 120.0f) continue;
        dist = hypotf(dx, dy);
        if (dist < 1.0f) continue;
        /* Weapon-class rules: explosives avoid point-blank snap (<24 px); melee assists <=72 px */
        if (wep && wep->ammo_type == 4u && dist < 24.0f) continue;
        if (wep && wep->ammo_type == 0u && dist > 72.0f) continue;
        /* Strict wall line-of-sight check: NEVER see through walls! */
        if (enemy_line_blocked(game, pl->x, pl->y, te->x, te->y)) continue;
        dir = atan2f(-dy, dx) * 180.0f / NT_PI;
        if (dir < 0.0f) dir += 360.0f;
        diff = dir - raw_aim_deg;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        if (has_manual_aim && pct < 100u && fabsf(diff) > cone_half) continue;
        is_prev = (en->entity.index == ps->autoaim_target.index &&
            en->entity.generation == ps->autoaim_target.generation);
        score = fabsf(diff) + dist * 0.15f - (is_prev ? 12.0f : 0.0f);
        if (score < best_score) {
            best_score = score;
            best_dir = dir;
            best_tx = te->x;
            best_ty = te->y;
            best_handle = en->entity;
            found = true;
        }
    }
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *bs = &game->boss_storage[i];
        float dx, dy, dist, dir, diff, score;
        if (!game->boss_used[i] || !bs->active || bs->dead) continue;
        if (bs->z < -24.0f) continue;
        if (bs->boss_id == NT_BOSS_NOTHING && !game->throne_active) continue; /* Rev 7: ignore inactive Throne! */
        dx = bs->x - pl->x;
        dy = bs->y - pl->y;
        if (fabsf(dx) > 200.0f || fabsf(dy) > 120.0f) continue;
        dist = hypotf(dx, dy);
        if (dist < 1.0f) continue;
        if (wep && wep->ammo_type == 4u && dist < 24.0f) continue;
        if (wep && wep->ammo_type == 0u && dist > 72.0f) continue;
        if (enemy_line_blocked(game, pl->x, pl->y, bs->x, bs->y)) continue;
        dir = atan2f(-dy, dx) * 180.0f / NT_PI;
        if (dir < 0.0f) dir += 360.0f;
        diff = dir - raw_aim_deg;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        if (has_manual_aim && pct < 100u && fabsf(diff) > cone_half) continue;
        score = fabsf(diff) + dist * 0.15f;
        if (score < best_score) {
            best_score = score;
            best_dir = dir;
            best_tx = bs->x;
            best_ty = bs->y;
            best_handle.index = UINT16_MAX;
            best_handle.generation = 0u;
            found = true;
        }
    }
    if (!found) {
        ps->autoaim_has_target = 0u;
        ps->autoaim_target.index = UINT16_MAX;
        ps->autoaim_target.generation = 0u;
        return raw_aim_deg;
    }
    ps->autoaim_has_target = 1u;
    ps->autoaim_target = best_handle;
    ps->autoaim_target_x = best_tx;
    ps->autoaim_target_y = best_ty;
    {
        float diff = best_dir - raw_aim_deg;
        float blend = 0.75f * ((float)pct / 100.0f); /* JoystickAttack/Other_10.gml:63 scaled 0..100% */
        float out_deg;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        out_deg = raw_aim_deg + diff * blend;
        while (out_deg >= 360.0f) out_deg -= 360.0f;
        while (out_deg < 0.0f) out_deg += 360.0f;
        return out_deg;
    }
}

size_t nt_game_format_autoaim_label(const NtGame *game, bool english, char *out, size_t out_size)
{
    const unsigned pct = (game && game->players[0].active) ? (unsigned)game->players[0].autoaim_percent : 0u;
    int n;
    if (!out || !out_size) return 0u;
    if (english)
        n = snprintf(out, out_size, "AUTO-AIM: %u%%  (< / >)", pct);
    else
        n = snprintf(out, out_size, "AUTO-AIM: %u%%  (< / >)", pct);
    return n > 0 ? (size_t)n : 0u;
}

bool nt_game_select_mutation_offer(NtGame *game, uint8_t offer_index)
{
    /* objects/SkillIcon/Other_10.gml:3-7 + scripts/scrSkills/scrSkills.gml:207-250. */
    uint8_t mid;
    if (!game || !game->mutation_screen_active || offer_index >= game->mutation_offer_count) return false;
    if (game->ultra_screen_active) return nt_game_select_ultra_offer(game, offer_index);
    mid = game->mutation_offers[offer_index];
    if (!nt_game_apply_mutation_direct(game, mid)) return false;
    if (game->skillpoints > 0u) --game->skillpoints;
    if (game->skillpoints > 0u) {
        (void)nt_game_begin_mutation_screen(game);
    } else {
        game->mutation_screen_active = 0u;
        game->mutation_offer_count = 0u;
    }
    return true;
}

void nt_game_clear_transients(NtGame *game)
{
    if (game) {
        size_t ri;
        clear_level_transients(game);
        for (ri = 0; ri < NT_GAME_RAD_CAPACITY; ++ri) {
            if (game->rad_used[ri]) {
                NtHandle h = {(uint16_t)ri, game->rad_generations[ri]};
                game->rad_storage[ri].active = 0u;
                (void)nt_pool_release(&game->rad_pool, h);
            }
        }
        game->level_up_fx_ticks = 0u;
    }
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
            /* Boiling Veins (scr_hit.gml:174,192): immune to explosions/fire when hp <= 4! */
            if (player && hypotf(player->x - shell->x, player->y - shell->y) <= 32.0f &&
                !(nt_game_has_mutation(game, NT_MUT_BOILING_VEINS) && player->hp <= 4))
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
        if (shell->bullet_hit == 10u && (shell->age_frames % 10u) == 0u) {
            /* FrogQueen/Collision_ToxicGas.gml:4-11: ToxicGas HEALS Mom (+1 HP) instead of hurting! */
            size_t bi;
            for (bi = 0u; bi < NT_GAME_BOSS_CAPACITY; ++bi) {
                NtGameBoss *bs = &game->boss_storage[bi];
                if (!game->boss_used[bi] || !bs->active || bs->dead || bs->boss_id != NT_BOSS_FROG_QUEEN) continue;
                if (bs->hp < bs->max_hp && boss_point_in_hitbox(bs, shell->x, shell->y, 12.0f)) {
                    ++bs->hp;
                    shell->age_frames = shell->life_frames;
                    break;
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
    /* scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml:4-12: gunangle + right * 100 + orandom(25). */
    NtGameShell *shell = (NtGameShell *)nt_ring_push(&game->decor_ring);
    const float aim_rad = game->aim_degrees * NT_PI / 180.0f;
    const float right = cosf(aim_rad) >= 0.0f ? 1.0f : -1.0f;
    const float theta = (game->aim_degrees + right * 100.0f + rng_range(&game->rng,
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
    p->proj_sprite_id = weapon->proj_sprite_id;
    p->ammo_type = weapon->ammo_type;
    p->damage = weapon->damage;
    p->knockback = weapon->knockback;
    p->wallbounce = weapon->initial_wallbounce;
    p->bouncing = (strcmp(weapon->projectile_symbol, "Bullet2") == 0 ||
                   strcmp(weapon->projectile_symbol, "UltraShell") == 0 ||
                   strcmp(weapon->projectile_symbol, "FlameShell") == 0 ||
                   strcmp(weapon->projectile_symbol, "BouncerBullet") == 0 ||
                   strcmp(weapon->projectile_symbol, "Disc") == 0);
    p->bouncer = (strcmp(weapon->projectile_symbol, "BouncerBullet") == 0 ||
                  strcmp(weapon->projectile_symbol, "Disc") == 0);
    if (p->bouncer) p->lifetime_ticks = strcmp(weapon->projectile_symbol, "Disc") == 0 ? 120u : 90u;
    if (strcmp(weapon->projectile_symbol, "FlakBullet") == 0) { p->flak = 1u; p->friction = 0.4f; }
    else if (strcmp(weapon->projectile_symbol, "SuperFlakBullet") == 0) { p->flak = 2u; p->friction = 0.4f; }
    p->grenade = (strcmp(weapon->projectile_symbol, "Grenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "SmallGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "HeavyGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "HyperGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "UltraGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "StickyGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "ClusterNade") == 0 ||
                  strcmp(weapon->projectile_symbol, "ToxicGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "BloodGrenade") == 0);
    p->bolt = (strcmp(weapon->projectile_symbol, "Bolt") == 0 ||
               strcmp(weapon->projectile_symbol, "HeavyBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "UltraBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "ToxicBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "Splinter") == 0 ||
               strcmp(weapon->projectile_symbol, "Seeker") == 0);
    p->plasma = (strcmp(weapon->projectile_symbol, "PlasmaBall") == 0 ||
                 strcmp(weapon->projectile_symbol, "PlasmaBig") == 0 ||
                 strcmp(weapon->projectile_symbol, "PlasmaHuge") == 0);
    p->visual_scale = 1.0f;
    if (strcmp(weapon->projectile_symbol, "Nuke") == 0) p->special_kind = 16u;
    else if (strcmp(weapon->projectile_symbol, "Rocket") == 0) p->special_kind = 1u;
    else if (strcmp(weapon->projectile_symbol, "ClusterNade") == 0) p->special_kind = 2u;
    else if (strcmp(weapon->projectile_symbol, "StickyGrenade") == 0) p->special_kind = 3u;
    else if (strcmp(weapon->projectile_symbol, "HeavyGrenade") == 0) p->special_kind = 22u;
    else if (strcmp(weapon->projectile_symbol, "ToxicGrenade") == 0 ||
             strcmp(weapon->projectile_symbol, "ToxicBolt") == 0 ||
             strcmp(weapon->projectile_symbol, "ToxicGas") == 0) p->special_kind = 4u;
    else if (strcmp(weapon->projectile_symbol, "Seeker") == 0) p->special_kind = 5u;
    else if (strcmp(weapon->projectile_symbol, "Disc") == 0) p->special_kind = 6u;
    else if (strcmp(weapon->projectile_symbol, "Flame") == 0) { p->special_kind = 7u; p->lifetime_ticks = 26u; }
    else if (strcmp(weapon->projectile_symbol, "Flare") == 0 ||
             strcmp(weapon->projectile_symbol, "FlameBall") == 0) p->special_kind = 8u;
    else if (strcmp(weapon->projectile_symbol, "PlasmaHuge") == 0) { p->special_kind = 17u; p->visual_scale = 1.8f; }
    else if (strcmp(weapon->projectile_symbol, "PlasmaBig") == 0) { p->special_kind = 9u; p->visual_scale = 1.4f; }
    else if (strcmp(weapon->projectile_symbol, "LightningBall") == 0) { p->special_kind = 10u; p->lifetime_ticks = 90u; }
    else if (strcmp(weapon->projectile_symbol, "Devastator") == 0) {
        /* Devastator/Create_0.gml:6-12: PortalClear (0.5x), alarm[1]=180 */
        p->special_kind = 11u;
        p->lifetime_ticks = 180u;
        clear_walls_radius(game, player->x, player->y, 16.0f, false);
    }
    else if (strcmp(weapon->projectile_symbol, "BloodBall") == 0) { p->special_kind = 12u; p->lifetime_ticks = 120u; }
    else if (strcmp(weapon->projectile_symbol, "BloodGrenade") == 0) { p->special_kind = 18u; p->lifetime_ticks = 30u; }
    else if (strcmp(weapon->projectile_symbol, "FlakBullet") == 0) { p->special_kind = 19u; p->lifetime_ticks = 14u; }
    else if (strcmp(weapon->projectile_symbol, "SuperFlakBullet") == 0) { p->special_kind = 20u; p->lifetime_ticks = 14u; }
    if (strstr(weapon->projectile_symbol, "Slash") != NULL ||
        strstr(weapon->projectile_symbol, "Shank") != NULL) {
        const bool lb = nt_game_has_mutation(game, NT_MUT_LASER_BRAIN);
        p->lifetime_ticks = 8u; /* Slash/Other_7.gml: 3 frames / 0.4 = 8 ticks */
        p->slash = 1u;
        if (strcmp(weapon->projectile_symbol, "EnergyShank") == 0) {
            p->special_kind = 13u;
            p->lifetime_ticks = lb ? 5u : 3u; /* EnergyShank/Create_0.gml:2 */
        } else if (strstr(weapon->projectile_symbol, "Shank") != NULL) {
            p->special_kind = 13u;
            p->lifetime_ticks = 5u; /* Shank: 2 frames / 0.4 = 5 ticks */
        } else if (strcmp(weapon->projectile_symbol, "BloodSlash") == 0) {
            p->special_kind = 14u;
        } else if (strcmp(weapon->projectile_symbol, "LightningSlash") == 0) {
            p->special_kind = 15u;
            p->lifetime_ticks = 10u; /* sprLightningSlash: 4 frames / 0.4 = 10 ticks */
        } else if (strcmp(weapon->projectile_symbol, "EnergySlash") == 0) {
            p->lifetime_ticks = lb ? 15u : 8u; /* EnergySlash/Create_0.gml:2 */
        } else if (strcmp(weapon->projectile_symbol, "EnergyHammerSlash") == 0) {
            p->special_kind = 21u;
            p->lifetime_ticks = lb ? 15u : 8u; /* EnergyHammerSlash/Create_0.gml:2 */
        }
    }
    p->friction = 0.1f; /* Grenade/Create_0.gml:8; Alarm_1 changes it to .4. */
    if (weapon->ammo_type == 5u && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN))
        p->damage *= 1.4f; /* Laser Brain: energy weapons deal more damage */
    if (p->bouncing && weapon->ammo_type == 2u && nt_game_has_mutation(game, NT_MUT_SHOTGUN_SHOULDERS))
        p->wallbounce += 2.0f; /* Shotgun Shoulders (Bullet2/Create_0.gml:8) */
    {
        const float base_acc = (game->players[0].active && game->players[0].accuracy > 0.0f) ?
            game->players[0].accuracy : nt_base_character.accuracy;
        const float acc = base_acc *
            (nt_game_has_mutation(game, NT_MUT_EAGLE_EYES) ? 0.4f : 1.0f); /* scrSkills.gml:308 */
        theta = (game->aim_degrees + angle_offset + rng_range(&game->rng,
            -weapon->spread_degrees * acc,
            weapon->spread_degrees * acc)) * NT_PI / 180.0f;
    }
    speed = rng_range(&game->rng, weapon->projectile_speed_min,
        weapon->projectile_speed_max);
    if (p->special_kind == 11u && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN))
        speed *= 0.6f; /* Devastator/Alarm_0.gml:2 */
    if (p->slash && nt_game_has_mutation(game, NT_MUT_LONG_ARMS)) {
        /* scr_projectile_create.gml:69-70 + SawBurst/Other_11.gml:10-13 */
        if (weapon->id != 45u) speed += 3.0f; /* Jackhammer already has speed=4 with Long Arms */
    }
    p->x = player->x; p->y = player->y;
    /* 1:1 GML center-forward offset: (width*0.5 - xorigin) + (LongArms ? 20 : 0). */
    {
        float off = 8.0f;
        const float off_rad = p->slash ? theta : (game->aim_degrees * NT_PI / 180.0f);
        if (p->slash) {
            if (p->special_kind == 13u) off = 21.0f; /* sprShank/sprEnergyShank 32x16 origin=(-5,8) */
            else if (strcmp(weapon->projectile_symbol, "EnergySlash") == 0 ||
                     p->special_kind == 21u || p->special_kind == 15u) off = 32.0f; /* 48x48 origin=(-8,24) */
            else off = 24.0f; /* sprSlash/HeavySlash/BloodSlash/UltraSlash 48x48 origin=(0,24) */
            if (nt_game_has_mutation(game, NT_MUT_LONG_ARMS)) off += 20.0f;
        }
        {
            const float ox = player->x + cosf(off_rad) * off;
            const float oy = player->y - sinf(off_rad) * off;
            if (p->slash || !projectile_wall_at(game, ox, oy, nt_bullet_mask_extents[0])) {
                p->x = ox;
                p->y = oy;
            }
        }
    }
    p->vx = cosf(theta) * speed;
    p->vy = -sinf(theta) * speed;
    p->angle_degrees = theta * 180.0f / NT_PI;
    return true;
}

static void fire_player_beam(NtGame *game, const NtEntity *player,
    const NtWeaponData *weapon, float angle_deg, bool is_lightning)
{
    /* Laser / Lightning hitscan ray (Etapa F): raycast to first wall, damage enemies along beam, emit beam FX. */
    const float rad = angle_deg * NT_PI / 180.0f;
    const float dx = cosf(rad), dy = -sinf(rad);
    const float max_dist = (is_lightning ? 200.0f : 340.0f) +
        (nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 80.0f : 0.0f);
    const float beam_dmg = weapon->damage * (nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 1.4f : 1.0f);
    float dist = 0.0f;
    uint64_t hit_mask = 0u;
    while (dist < max_dist) {
        const float px = player->x + dx * dist;
        const float py = player->y + dy * dist;
        size_t ei;
        if (game->debug_map_active != 1u && projectile_wall_at(game, px, py, nt_bullet_mask_extents[0])) break;
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            const NtGameEnemy *en = &game->enemy_storage[ei];
            const NtEntity *te;
            if ((hit_mask & (UINT64_C(1) << ei)) || !game->enemy_used[ei] || !en->active || en->dead) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE) continue;
            if (hypotf(te->x - px, te->y - py) <= (is_lightning ? 28.0f : 14.0f)) {
                hit_mask |= (UINT64_C(1) << ei);
                (void)nt_game_damage_enemy(game, en->entity, beam_dmg, weapon->knockback, angle_deg);
                spawn_weapon_fx(game, 16u, te->x, te->y, 0.0f, 0.0f, 0.0f, 10u);
            }
        }
        dist += 8.0f;
    }
    spawn_weapon_fx(game, is_lightning ? 29u : 22u, player->x + dx * 8.0f, player->y + dy * 8.0f,
        dist > 8.0f ? dist - 8.0f : dist, 0.0f, angle_deg, 8u);
}

static void fire_weapon_volley(NtGame *game, const NtWeaponData *weapon, NtEntity *player)
{
    size_t i;
    if (strcmp(weapon->projectile_symbol, "Laser") == 0 ||
        strcmp(weapon->projectile_symbol, "Lightning") == 0) {
        const bool is_light = (strcmp(weapon->projectile_symbol, "Lightning") == 0);
        for (i = 0; i < weapon->pellets; ++i) {
            float off = 0.0f;
            if (weapon->fan_step_deg > 0.0f && weapon->pellets > 1u) {
                const float half = (float)(weapon->pellets - 1u) * 0.5f;
                off = ((float)i - half) * weapon->fan_step_deg;
            }
            off += rng_range(&game->rng, -weapon->spread_degrees, weapon->spread_degrees);
            fire_player_beam(game, player, weapon, game->aim_degrees + off, is_light);
        }
        if (weapon->player_knockback != 0.0f) {
            const float back_rad = (game->aim_degrees + 180.0f) * NT_PI / 180.0f;
            player->vx += cosf(back_rad) * weapon->player_knockback;
            player->vy -= sinf(back_rad) * weapon->player_knockback;
        }
        game->weapon_recoil = weapon->recoil;
        game->shots_fired++;
        game->debug_last_shot_proj = weapon->pellets;
        game->debug_last_shot_speed = 0.0f;
        game->debug_last_shot_life = 6u;
        game->debug_last_shot_children = 0u;
        return;
    }
    if (!pool_has_room(game, weapon->pellets)) {
        game->shots_blocked_by_pool++;
        return;
    }
    for (i = 0; i < weapon->pellets; ++i) {
        float angle_offset = 0.0f;
        if (weapon->fan_step_deg > 0.0f && weapon->pellets > 1u) {
            const float half = (float)(weapon->pellets - 1u) * 0.5f;
            angle_offset = ((float)i - half) * weapon->fan_step_deg;
        }
        if (!allocate_projectile(game, weapon, player, angle_offset)) return;
    }
    game->debug_last_shot_proj = weapon->pellets;
    game->debug_last_shot_speed = (weapon->projectile_speed_min + weapon->projectile_speed_max) * 0.5f;
    game->debug_last_shot_life = weapon->is_melee ? 8u : 120u;
    game->debug_last_shot_children = 0u;
    if (weapon->is_melee) {
        game->player_melee_flip = game->player_melee_flip < 0 ? 1 : -1;
        spawn_weapon_fx(game, 19u, player->x, player->y, 0.0f, 0.0f, 0.0f, 12u); /* Dust */
    }
    if (weapon->player_knockback != 0.0f) {
        const float back_rad = (game->aim_degrees + 180.0f) * NT_PI / 180.0f;
        player->vx += cosf(back_rad) * weapon->player_knockback;
        player->vy -= sinf(back_rad) * weapon->player_knockback;
    }
    game->weapon_recoil = weapon->recoil;
    game->shots_fired++;
    if (strcmp(weapon->projectile_symbol, "Bullet1") == 0 ||
        strcmp(weapon->projectile_symbol, "HeavyBullet") == 0 ||
        strcmp(weapon->projectile_symbol, "UltraBullet") == 0 ||
        strcmp(weapon->projectile_symbol, "Bullet2") == 0 ||
        strcmp(weapon->projectile_symbol, "UltraShell") == 0 ||
        strcmp(weapon->projectile_symbol, "Slug") == 0 ||
        strcmp(weapon->projectile_symbol, "HeavySlug") == 0 ||
        strcmp(weapon->projectile_symbol, "HyperSlug") == 0)
        spawn_shell(game, player);
}

static void update_weapon_bursts(NtGame *game)
{
    size_t i;
    NtEntity *player;
    if (!game) return;
    player = nt_entity_get(&game->entities, game->player);
    if (!player || player->hp <= 0) return;
    for (i = 0; i < NT_GAME_BURST_CAPACITY; ++i) {
        NtGameBurst *b = &game->weapon_bursts[i];
        if (!b->active || !b->remaining) continue;
        if (b->timer > 0u) { --b->timer; continue; }
        {
            const NtWeaponData *w = nt_weapon_by_id(b->weapon_id);
            if (w) fire_weapon_volley(game, w, player);
        }
        --b->remaining;
        if (b->remaining == 0u) b->active = 0u;
        else b->timer = b->interval;
    }
}

static void try_fire(NtGame *game)
{
    const NtWeaponData *weapon = current_weapon(game);
    NtEntity *player = nt_entity_get(&game->entities, game->player);
    NtPlayerState *ps = &game->players[0];
    bool auto_fire;
    if (!player) return;
    /* Crystal cannot fire while Shield is active; Chicken cannot fire while unarmed. */
    if (ps->active && (ps->shield_active || ps->unarmed)) return;
    /* Y.V. Pop-Pop (scrPowers.gml:132-173): fire 2x primary volley, double reload, spawn Money FX! */
    if (ps->active && ps->race_id == NT_RACE_VENUZ && game->input.ability_pressed &&
        weapon && !game->reload_frames) {
        const unsigned tb_add = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 2u : 0u;
        const uint16_t cost2 = (uint16_t)(weapon->ammo_cost * (2u + tb_add));
        if (game->debug_map_active || game->debug_run_godmode ||
            (weapon->ammo_type < 6u && game->ammo[weapon->ammo_type] >= weapon->ammo_cost)) {
            if (pool_has_room(game, (size_t)(weapon->pellets * 2u))) {
                /* Y.V. Throne Butt (Brrap! scrPowers.gml:150-165: +2 volleys) + Back 2 Bizniz (+2 free volleys)! */
                const unsigned volleys = 2u + tb_add + (nt_game_has_ultra(game, NT_RACE_VENUZ, 2u) ? 2u : 0u);
                unsigned vi;
                for (vi = 0u; vi < volleys; ++vi) fire_weapon_volley(game, weapon, player);
                if (!game->debug_map_active && !game->debug_run_godmode && weapon->ammo_type < 6u) {
                    game->ammo[weapon->ammo_type] = game->ammo[weapon->ammo_type] > cost2 ?
                        (uint16_t)(game->ammo[weapon->ammo_type] - cost2) : 0u;
                }
                game->reload_frames = (uint16_t)(weapon->reload_frames * 2u);
                if (nt_game_has_ultra(game, NT_RACE_VENUZ, 1u))
                    game->reload_frames = (uint16_t)(game->reload_frames * 0.7f); /* Ima Gun God */
                ps->ability_state = NT_ABILITY_ACTIVE;
                ps->ability_timer = 10u;
                ++ps->ability_uses;
                spawn_weapon_fx(game, 32u, player->x, player->y, 0.0f, 0.0f, 0.0f, 16u); /* sprMoney */
                return;
            }
        }
    }
    /* Robot Eat Weapon (scrPowers.gml:174-217,621-660): consume primary if secondary exists! */
    if (ps->active && ps->race_id == NT_RACE_ROBOT && game->input.ability_pressed &&
        weapon && game->secondary_weapon_id != 0u) {
        const bool was_gold = weapon->is_golden;
        /* Robot Throne Butt (scrPowers.gml:632-645): double drops from eating weapons! */
        const unsigned drops = (was_gold ? 5u : 1u) * (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 2u : 1u);
        unsigned di;
        int next_idx = weapon_index_by_id(game->secondary_weapon_id);
        if (next_idx >= 0) {
            game->weapon_index = (size_t)next_idx;
            game->secondary_weapon_id = 0u;
            game->primary_cursed = game->secondary_cursed;
            game->secondary_cursed = 0u;
            game->reload_frames = 0u;
            game->secondary_reload_frames = 0u;
            ps->ability_state = NT_ABILITY_ACTIVE;
            ps->ability_timer = 12u;
            ++ps->ability_uses;
            spawn_weapon_fx(game, 31u, player->x, player->y, 0.0f, 0.0f, 0.0f, 15u); /* sprRobotEat */
            spawn_weapon_fx(game, 16u, player->x, player->y, 0.0f, 0.0f, 0.0f, 10u); /* Smoke */
            for (di = 0u; di < drops; ++di) {
                const bool drop_hp = (game->player_max_hp > 0.0f) &&
                    (rng_range(&game->rng, 0.0f, game->player_max_hp) > (float)player->hp);
                if (drop_hp) {
                    (void)add_pickup_typed(game, NT_PICKUP_HEALTH,
                        player->x + rng_range(&game->rng, -8.0f, 8.0f),
                        player->y + rng_range(&game->rng, -8.0f, 8.0f),
                        14.0f, 0u, 2, 0u);
                } else {
                    const uint8_t at = decide_ammo_type(game, true);
                    (void)add_pickup_typed(game, NT_PICKUP_AMMO,
                        player->x + rng_range(&game->rng, -8.0f, 8.0f),
                        player->y + rng_range(&game->rng, -8.0f, 8.0f),
                        14.0f, 0u, (int16_t)nt_game_ammo_pickup_amount(game, at), at);
                }
            }
            /* Robot Ultra B: Regurgitate (scrPowers.gml:640): 43% chance to spawn an extra chest! */
            if (nt_game_has_ultra(game, NT_RACE_ROBOT, 2u) && nt_rng_bounded(&game->rng, 100u) < 43u) {
                const NtPickupType ct = (nt_rng_bounded(&game->rng, 2u) == 0u) ?
                    NT_PICKUP_AMMO_CHEST : NT_PICKUP_HEALTH_CHEST;
                (void)add_pickup_typed(game, ct, player->x, player->y, 16.0f, 0u, 0, 0u);
            }
            return;
        }
    }
    /* Steroids Dual Wield (Player/Step_0.gml:418-440): fire secondary weapon on L hold! */
    if (ps->active && ps->race_id == NT_RACE_STEROIDS &&
        (game->input.ability_pressed || game->input.ability_held) &&
        game->secondary_weapon_id != 0u && !game->secondary_reload_frames) {
        const NtWeaponData *sec = nt_weapon_by_id(game->secondary_weapon_id);
        if (sec && (game->debug_map_active || game->debug_run_godmode ||
            (sec->ammo_type < 6u && game->ammo[sec->ammo_type] >= sec->ammo_cost)) &&
            pool_has_room(game, sec->pellets)) {
            fire_weapon_volley(game, sec, player);
            if (!game->debug_map_active && !game->debug_run_godmode && sec->ammo_type < 6u)
                game->ammo[sec->ammo_type] -= sec->ammo_cost;
            game->secondary_reload_frames = sec->reload_frames;
        }
    }
    if (!weapon || game->reload_frames) return;
    /* Steroids passive (scrPlayerFiring.gml:39): all weapons fire automatically while held! */
    auto_fire = weapon->automatic || (game->player_race_id == NT_RACE_STEROIDS);
    if (!(game->input.fire_pressed || (auto_fire && game->input.fire_held))) return;
    {
        const bool free_ammo = game->debug_map_active || game->debug_run_godmode ||
            (ps->active && ps->gun_warrant_ticks > 0u); /* Fish Gun Warrant (GenCont/Destroy_0.gml:31) */
        if (!free_ammo && (weapon->ammo_type >= 6 ||
            game->ammo[weapon->ammo_type] < weapon->ammo_cost)) return;
        if (!pool_has_room(game, weapon->pellets)) {
            game->shots_blocked_by_pool++;
            return;
        }
        fire_weapon_volley(game, weapon, player);
        if (!free_ammo)
            game->ammo[weapon->ammo_type] -= weapon->ammo_cost;
        /* Steroids Throne Butt (scrFire.gml:22): firing has 35% chance to grant ammo to other weapon! */
        if (game->player_race_id == NT_RACE_STEROIDS &&
            nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) &&
            game->secondary_weapon_id != 0u && nt_rng_bounded(&game->rng, 100u) < 35u) {
            const NtWeaponData *sw = nt_weapon_by_id(game->secondary_weapon_id);
            if (sw && sw->ammo_type >= 1u && sw->ammo_type <= 5u)
                grant_ammo_amount(game, sw->ammo_type, sw->ammo_cost > 0u ? sw->ammo_cost : 1u);
        }
    }
    game->reload_frames = weapon->reload_frames;
    /* Y.V. Ultra A: Ima Gun God (Player/Step_0.gml:475): +40% fire rate! */
    if (nt_game_has_ultra(game, NT_RACE_VENUZ, 1u) && game->reload_frames > 1u)
        game->reload_frames = (uint16_t)(game->reload_frames * 0.71f);
    /* Timed bursts (Assault Rifle, Pop Rifle, Heavy Assault, Hyper Rifle, Assault Slugger). */
    if (weapon->fire_pattern == NT_WEP_PAT_BURST && weapon->burst_count > 1u) {
        size_t bi;
        for (bi = 0; bi < NT_GAME_BURST_CAPACITY; ++bi) {
            if (!game->weapon_bursts[bi].active) {
                game->weapon_bursts[bi].weapon_id = weapon->id;
                game->weapon_bursts[bi].remaining = (uint8_t)(weapon->burst_count - 1u);
                game->weapon_bursts[bi].interval = weapon->burst_interval ? weapon->burst_interval : 2u;
                game->weapon_bursts[bi].timer = game->weapon_bursts[bi].interval;
                game->weapon_bursts[bi].active = 1u;
                break;
            }
        }
    }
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
    (void)nt_pool_init(&game->portal_pool, game->portal_storage,
        game->portal_generations, game->portal_used, NT_GAME_PORTAL_CAPACITY,
        sizeof(game->portal_storage[0]));
    (void)nt_pool_init(&game->rad_pool, game->rad_storage,
        game->rad_generations, game->rad_used, NT_GAME_RAD_CAPACITY,
        sizeof(game->rad_storage[0]));
    nt_game_reset_progression(game, seed ^ 0x51A7BEEFu);
    game->current_area_id = 1;
    (void)nt_pool_init(&game->enemy_pool, game->enemy_storage,
        game->enemy_generations, game->enemy_used, NT_GAME_ENEMY_CAPACITY,
        sizeof(game->enemy_storage[0]));
    (void)nt_pool_init(&game->boss_pool, game->boss_storage,
        game->boss_generations, game->boss_used, NT_GAME_BOSS_CAPACITY,
        sizeof(game->boss_storage[0]));
    (void)nt_ring_init(&game->corpse_ring, game->corpse_storage,
        NT_GAME_CORPSE_CAPACITY, sizeof(game->corpse_storage[0]));
    (void)nt_spawn_queue_init(&game->enemy_spawn_queue,
        game->enemy_spawn_storage, NT_GAME_SPAWN_QUEUE_CAPACITY);
    nt_rng_seed(&game->rng, seed);
    game->aim_degrees = 0.0f;
    game->player_animation_state = NT_GAME_STATE_IDLE;
    nt_game_set_character(game, 1u); /* Fish default + populates players[0], active_player_count=1 */
    /* Starting bullets: 3x pickup amount (120 for Fish, 96 for non-Fish; scrAmmoInit.gml:105-128). */
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
    game->ammo[2] = 0;
}

static size_t find_weapon_index_by_id(uint16_t weapon_id)
{
    size_t i;
    for (i = 0; i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].id == weapon_id) return i;
    return 0u;
}

void nt_game_set_character(NtGame *game, uint8_t race_id)
{
    const NtPlayableCharacter *ch;
    NtPlayerState *ps;
    NtEntity *player;
    if (!game) return;
    if (race_id < 1u || race_id > (uint8_t)nt_playable_character_count) race_id = 1u;
    ch = nt_playable_character_by_id(race_id);
    if (!ch) return;
    game->player_race_id = ch->race_id;
    game->active_player_count = 1u;
    memset(game->players, 0, sizeof(game->players));
    ps = &game->players[0];
    ps->active = 1u;
    ps->race_id = ch->race_id;
    ps->max_hp = ch->max_hp;
    ps->max_speed = ch->max_speed;
    ps->accuracy = ch->accuracy;
    ps->reload_scale = ch->reload_scale;
    ps->starter_weapon_id = ch->starter_weapon_id;
    ps->starter_bwep_id = ch->starter_bwep_id;
    ps->ability_is_hold = ch->ability_is_hold;
    ps->ability_state = NT_ABILITY_READY;
    ps->rogue_ammo = (ch->race_id == NT_RACE_ROGUE) ? 1u : 0u;
    ps->rogue_ammo_max = (ch->race_id == NT_RACE_ROGUE) ? 3u : 0u;
    game->player_max_hp = (float)ch->max_hp +
        (nt_game_has_mutation(game, NT_MUT_RHINO_SKIN) ? 4.0f : 0.0f);
    game->player_last_hp = game->player_max_hp;
    player = nt_entity_get(&game->entities, game->player);
    if (player) player->hp = (int16_t)game->player_max_hp;
    game->weapon_index = find_weapon_index_by_id(ch->starter_weapon_id);
    game->secondary_weapon_id = ch->starter_bwep_id;
    game->primary_cursed = 0u;
    game->secondary_cursed = 0u;
    game->reload_frames = 0u;
    game->secondary_reload_frames = 0u;
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
}

const NtPlayerState *nt_game_player_state(const NtGame *game, uint8_t player_index)
{
    if (!game || player_index >= NT_MAX_PLAYERS) return NULL;
    return &game->players[player_index];
}

size_t nt_game_format_ability_hud(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtPlayerState *ps;
    const NtPlayableCharacter *ch;
    const char *label;
    const char *state_txt;
    int n;
    if (!out || !out_size) return 0u;
    out[0] = '\0';
    if (!game) return 0u;
    ps = &game->players[0];
    ch = nt_playable_character_by_id(game->player_race_id);
    if (!ch) return 0u;
    label = english ? ch->active_label_en : ch->active_label_es;
    if (ch->race_id == NT_RACE_ROGUE) {
        n = snprintf(out, out_size, "L: %s %u/%u",
            label, (unsigned)ps->rogue_ammo, (unsigned)ps->rogue_ammo_max);
    } else {
        if (ps->ability_state == NT_ABILITY_ACTIVE)
            state_txt = english ? "ACTIVE" : "ACTIVA";
        else if (ps->ability_state == NT_ABILITY_COOLDOWN)
            state_txt = english ? "WAIT" : "ESPERA";
        else if (ps->ability_state == NT_ABILITY_EMPTY)
            state_txt = english ? "EMPTY" : "VACIA";
        else
            state_txt = english ? "READY" : "LISTA";
        n = snprintf(out, out_size, "L: %s [%s]", label, state_txt);
    }
    return (n > 0 && (size_t)n < out_size) ? (size_t)n : strlen(out);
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

bool nt_game_debug_weapon_room_start(NtGame *game, uint8_t room_index, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    size_t count, idx;
    if (!game) return false;
    room_index = (uint8_t)(room_index % NT_WEAPON_ROOM_COUNT); /* 5 Desert rooms: Bullets, Shells+Bolts, Explosives, Energy+Melee, Golden */
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    /* Solid interior test walls for bounce/stick/destruction testing (keeping firing lane at y=6 clear). */
    game->debug_tiles[2u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[3u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[4u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[7u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[8u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[9u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[5u * width + 10u] = NT_TILE_WALL;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 1u, 6u);
    game->debug_map_active = 2u; /* Weapon Room isolated mode: infinite ammo, zero damage, pickup enabled */
    game->debug_weapon_class = room_index;
    game->debug_enemy_name = NULL;
    game->debug_dummy_x = 13.8f * (float)NT_GAME_TILE_SIZE;
    game->debug_dummy_y = 6.0f * (float)NT_GAME_TILE_SIZE;
    nt_game_reseed(game, seed);
    /* Place every weapon of this room in a clean 6x6 grid (x=2.6..8.9, clear of test walls at x>=10). */
    count = nt_arsenal_count_by_room(room_index);
    for (idx = 0; idx < count && idx < NT_GAME_PICKUP_CAPACITY; ++idx) {
        const NtWeaponData *w = nt_arsenal_get_by_room(room_index, idx);
        const unsigned col = (unsigned)(idx % 6u);
        const unsigned row = (unsigned)(idx / 6u);
        const float wx = (2.6f + (float)col * 1.25f) * (float)NT_GAME_TILE_SIZE;
        const float wy = (1.8f + (float)row * 1.55f) * (float)NT_GAME_TILE_SIZE;
        if (!w) continue;
        (void)spawn_weapon_pickup(game, wx, wy, w->id, true, false, false);
    }
    if (room_index == 4u) {
        /* Place the small Golden Chest right in Room 5/5 (Golden Weapons) for immediate testing! */
        (void)add_pickup_typed(game, NT_PICKUP_GOLD_CHEST,
            10.5f * (float)NT_GAME_TILE_SIZE, 8.5f * (float)NT_GAME_TILE_SIZE, 18.0f, 0u, 0, 0u);
    }
    return true;
}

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
    b->max_hp = (int32_t)nt_boss_scaled_hp(boss_id, loops);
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
        b->alarm1 = (uint16_t)(30u + nt_rng_bounded(&game->rng, 60u));
        b->alarm2 = 30u;
    } else if (boss_id == NT_BOSS_FROG_QUEEN) {
        /* FrogQueen/Create_0.gml:22 */
        b->alarm1 = 60u;
    } else if (boss_id == NT_BOSS_HYPER_CRYSTAL) {
        /* HyperCrystal/Create_0.gml:6-9,19-20: 4 PortalClear (+-48,0 / 0,+-48) */
        clear_walls_radius(game, x - 48.0f, y, 32.0f, false);
        clear_walls_radius(game, x + 48.0f, y, 32.0f, false);
        clear_walls_radius(game, x, y - 48.0f, 32.0f, false);
        clear_walls_radius(game, x, y + 48.0f, 32.0f, false);
        b->alarm1 = (uint16_t)(30u + nt_rng_bounded(&game->rng, 60u));
        b->alarm2 = 75u;
    } else if (boss_id == NT_BOSS_TECHNOMANCER) {
        /* TechnoMancer/Create_0.gml:17-21: destroys overlapping walls */
        clear_walls_radius(game, x, y, 48.0f, false);
        b->is_main = 1u;
        b->alarm1 = 90u;
    } else if (boss_id == NT_BOSS_NOTHING) {
        /* Nothing/Create_0.gml:1-25 (Palace 7-3) */
        b->alarm1 = 60u;
        b->attack_mode = 2u;
    } else if (boss_id == NT_BOSS_NOTHING2) {
        /* Nothing2/Create_0.gml:1-28 (Campfire 0-1 Loop) */
        b->alarm1 = 45u;
        b->attack_mode = 1u;
    } else if (boss_id == NT_BOSS_VAN) {
        /* Van/Create_0.gml + Alarm_0..4: drives fast breaking walls, opens door (can_hq), deploys IDPD! */
        const NtEntity *pl_v = nt_game_player(game);
        b->phase = 0u; /* driving */
        b->facing_right = (pl_v && pl_v->x >= x) ? 1u : 0u;
        b->vx = b->facing_right ? 8.0f : -8.0f; /* Van/Create_0.gml:24 drivespeed = 8 */
        b->vy = 0.0f;
        b->alarm0 = 28u; /* drive duration before braking */
        b->bounces = 6u; /* wallbreak budget */
        (void)nt_game_portal_spawn(game, NT_PORTAL_VAN_SPAWN, x, y, false);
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
    p->wallbounce = 6;
    p->hostile = 26u; /* NT_GAME_DRAW_BIGDOG_MISSILE */
    p->lifetime_ticks = 170u;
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
    p->bouncing = 1u;
    p->bouncer = 1u;
    p->wallbounce = 1;
    p->hostile = 3u; /* EnemyBullet1 visual (LHBouncer) */
    p->lifetime_ticks = 90u;
}

bool nt_game_damage_boss(NtGame *game, size_t slot, float damage)
{
    NtGameBoss *b;
    const NtBossData *bd;
    int32_t dmg;
    if (!game || slot >= NT_GAME_BOSS_CAPACITY || !game->boss_used[slot]) return false;
    b = &game->boss_storage[slot];
    if (!b->active || b->dead) return false;
    dmg = (int32_t)ceilf(damage);
    if (dmg < 1) dmg = 1;
    b->hp -= dmg;
    b->hurt_ticks = 6u;
    if (b->boss_id == NT_BOSS_SCRAP && b->sleeping == 1u) {
        /* BecomeScrapBoss/Destroy_0.gml: taking 30 dmg wakes Big Dog into ScrapBossIntro -> ScrapBoss! */
        if (b->hp <= 0) {
            b->sleeping = 2u;
            b->sleep_timer = 24u;
            b->max_hp = (int32_t)nt_boss_scaled_hp(NT_BOSS_SCRAP, b->loops);
            b->hp = b->max_hp;
            b->image_index = 0.0f;
            b->anim_slot = 6u; /* sprScrapBossIntro */
            clear_walls_radius(game, b->x, b->y, 36.0f, false);
        }
        return true;
    }
    if (b->hp <= 0) {
        b->hp = 0;
        b->dead = 1u;
        b->dead_ticks = 90u;
        b->image_index = 0.0f;
        b->z = 0.0f;
        bd = nt_boss_by_id(b->boss_id);
        if (bd && bd->raddrop > 0u)
            (void)nt_game_spawn_rads_ex(game, b->x, b->y, bd->raddrop, 0.0f, 0.0f, false, false, 0u);
        if (b->boss_id == NT_BOSS_BANDIT) {
            /* BanditBoss/Destroy_0.gml:1,13-22: 2 drops + if CanOasis alive -> direct Portal to 101 Oasis! */
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x - 8.0f, b->y, nt_rng_next(&game->rng));
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x + 8.0f, b->y, nt_rng_next(&game->rng));
            if (game->can_oasis) {
                game->can_oasis = 0u;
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
            for (vk = 0u; vk < 7u; ++vk) {
                (void)queue_hostile_projectile(game, b->x, b->y,
                    rng_range(&game->rng, 0.0f, 360.0f), 2.0f, 2.0f, 27u);
            }
            if (!game->debug_map_active && nt_game_live_enemies(game) < 24u) {
                /* Van/Destroy_0.gml:17: spawn PopoFreak on destroy */
                (void)nt_game_spawn_enemy(game, "PopoFreak", b->x, b->y, nt_rng_next(&game->rng));
            }
        } else if (b->boss_id == NT_BOSS_SCRAP) {
            /* ScrapBoss/Destroy_0.gml:3-7 -> BigDogExplo (alarm[0]=50 pre-death explosion pulsing state!) */
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x, b->y, nt_rng_next(&game->rng));
            b->dead_ticks = 50u;
        } else if (b->boss_id == NT_BOSS_LIL_HUNTER) {
            /* LilHunter/Destroy_0.gml:9-35: PortalClear + Explosion + 24 TrapFire (3DS budget) + LilHunterDie bounce */
            unsigned fk;
            const float f0 = rng_range(&game->rng, 0.0f, 360.0f);
            clear_walls_radius(game, b->x, b->y, 24.0f, false);
            nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_NORMAL);
            for (fk = 0u; fk < 24u; ++fk) {
                const float fa = f0 + (float)fk * (360.0f / 24.0f);
                (void)queue_hostile_projectile(game, b->x, b->y, fa,
                    rng_range(&game->rng, 2.0f, 2.2f), 2.0f, 27u); /* sprFireLilHunter BLUE FIRE */
            }
            b->bounces = 0u;
            b->move_dir = b->aim_deg;
            b->vx = cosf(b->move_dir * NT_PI / 180.0f) * 2.0f;
            b->vy = -sinf(b->move_dir * NT_PI / 180.0f) * 2.0f;
        } else if (b->boss_id == NT_BOSS_FROG_QUEEN) {
            /* FrogQueen/Destroy_0.gml + FrogQueenDeath: drops + ToxicGas + radial green bullets + 3 Frogs! */
            unsigned fk;
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x - 8.0f, b->y, nt_rng_next(&game->rng));
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x + 8.0f, b->y, nt_rng_next(&game->rng));
            nt_game_spawn_explosion(game, b->x, b->y, 28.0f, 0.0f, 3u);
            for (fk = 0u; fk < 16u; ++fk) {
                (void)queue_hostile_projectile(game, b->x, b->y,
                    (float)fk * 22.5f, rng_range(&game->rng, 3.0f, 6.0f), 2.0f, 4u);
            }
            if (!game->debug_map_active) {
                for (fk = 0u; fk < 3u && nt_game_live_enemies(game) < 16u; ++fk) {
                    (void)nt_game_spawn_enemy(game, "Frog",
                        b->x + rng_range(&game->rng, -16.0f, 16.0f),
                        b->y + rng_range(&game->rng, -16.0f, 16.0f), nt_rng_next(&game->rng));
                }
            }
        } else if (b->boss_id == NT_BOSS_TECHNOMANCER) {
            /* TechnoMancer/Destroy_0.gml:13: promote nearest surviving TechnoMancer to main! */
            size_t ti;
            nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_NORMAL);
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x, b->y, nt_rng_next(&game->rng));
            for (ti = 0u; ti < NT_GAME_BOSS_CAPACITY; ++ti) {
                if (game->boss_used[ti] && game->boss_storage[ti].active && !game->boss_storage[ti].dead &&
                    game->boss_storage[ti].boss_id == NT_BOSS_TECHNOMANCER) {
                    game->boss_storage[ti].is_main = 1u;
                    game->boss_storage[ti].alarm1 = 30u;
                    break;
                }
            }
        } else if (b->boss_id == NT_BOSS_LAST) {
            /* Last/Destroy_0.gml + LastDie: clear hostile projectiles, 3 PopoExplosions, BigPortal to next loop! */
            size_t pi;
            unsigned ek;
            for (pi = 0u; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
                if (game->projectile_used[pi] && game->projectile_storage[pi].hostile)
                    release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
            }
            for (ek = 0u; ek < 3u; ++ek) {
                const float ea = (float)ek * 120.0f * NT_PI / 180.0f;
                nt_game_spawn_explosion_typed(game,
                    b->x + cosf(ea) * 18.0f, b->y - sinf(ea) * 18.0f, NT_EXPLO_POPO);
            }
            if (!game->debug_map_active) {
                (void)nt_game_portal_spawn(game, NT_PORTAL_BIG, b->x, b->y, false);
                game->portal_active = true;
                game->portal_x = b->x;
                game->portal_y = b->y;
            }
        } else if (b->boss_id == NT_BOSS_NOTHING || b->boss_id == NT_BOSS_NOTHING2) {
            /* Nothing/Nothing2 Destroy_0: clear hostile projectiles, big explosion chain, spawn BigPortal! */
            size_t pi;
            unsigned ek;
            for (pi = 0u; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
                if (game->projectile_used[pi] && game->projectile_storage[pi].hostile)
                    release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
            }
            for (ek = 0u; ek < 4u; ++ek) {
                const float ea = (float)ek * 90.0f * NT_PI / 180.0f;
                nt_game_spawn_explosion_typed(game,
                    b->x + cosf(ea) * 24.0f, b->y - sinf(ea) * 24.0f, NT_EXPLO_GREEN);
            }
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x - 10.0f, b->y, nt_rng_next(&game->rng));
            (void)nt_game_spawn_enemy_drop(game, "Bandit", b->x + 10.0f, b->y, nt_rng_next(&game->rng));
            if (!game->debug_map_active) {
                (void)nt_game_portal_spawn(game, NT_PORTAL_BIG, b->x, b->y, false);
            }
        } else {
            nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_NORMAL);
        }
        ++game->enemies_killed;
        game->portal_candidate_valid = true;
        game->portal_candidate_x = b->x;
        game->portal_candidate_y = b->y;
        game->portal_candidate_delay = 15u;
    }
    return true;
}

size_t nt_game_live_bosses(const NtGame *game)
{
    size_t i, count = 0u;
    if (!game) return 0u;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        if (game->boss_used[i] && game->boss_storage[i].active && !game->boss_storage[i].dead)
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
            b->alarm1 = (uint16_t)(60u + nt_rng_bounded(&game->rng, 10u));
        }
    }
    if (b->fire_ticks > 0u) --b->fire_ticks;
    if (b->alarm3 > 0u && --b->alarm3 == 0u) {
        /* Alarm_3.gml:1-16: charge tell */
        b->walk_ticks = 0u;
        b->phase = 1u;
        b->alarm4 = 15u;
    }
    if (b->alarm4 > 0u && --b->alarm4 == 0u) {
        /* Alarm_4.gml:1-18: dash speed=10 (capped 5), destroys walls */
        if (b->charge == 0) {
            const float rad = tdir * NT_PI / 180.0f;
            b->charge = 1;
            b->phase = 2u;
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
    if (b->charge > 0) {
        const float rad = b->aim_deg * NT_PI / 180.0f;
        float spd;
        b->vx += cosf(rad) * 2.0f;
        b->vy -= sinf(rad) * 2.0f;
        spd = hypotf(b->vx, b->vy);
        if (spd > 5.0f) { b->vx *= 5.0f / spd; b->vy *= 5.0f / spd; }
        if (pl && !game->debug_map_active && dist <= b->hit_radius + 10.0f) {
            (void)nt_game_damage_player(game, 10.0f, tdir); /* meleedamage = 10 during charge */
        }
    } else {
        float spd;
        if (b->walk_ticks > 0u) {
            const float mrad = b->move_dir * NT_PI / 180.0f;
            b->vx += cosf(mrad) * 0.8f;
            b->vy -= sinf(mrad) * 0.8f;
            --b->walk_ticks;
        }
        b->vx *= 0.8f;
        b->vy *= 0.8f;
        spd = hypotf(b->vx, b->vy);
        if (spd > 3.0f) { b->vx *= 3.0f / spd; b->vy *= 3.0f / spd; }
    }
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
            if (dist < 160.0f && b->sleep_timer > 150u) {
                b->sleeping = 2u;
                b->sleep_timer = 24u;
                b->max_hp = (int32_t)nt_boss_scaled_hp(NT_BOSS_SCRAP, b->loops);
                b->hp = b->max_hp;
                b->image_index = 0.0f;
                clear_walls_radius(game, b->x, b->y, 36.0f, false);
            }
        }
        b->anim_slot = b->hurt_ticks > 0u ? 8u : 5u; /* sprScrapBossSleepHurt : sprScrapBossSleep */
        return;
    }
    if (b->sleeping == 2u) {
        /* ScrapBossIntro animation before waking */
        b->anim_slot = 6u; /* sprScrapBossIntro */
        if (b->sleep_timer > 0u && --b->sleep_timer == 0u) {
            b->sleeping = 0u;
            b->alarm0 = 30u;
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
            b->vx = 0.0f; b->vy = 0.0f;
        } else if (nt_rng_bounded(&game->rng, 3u) == 0u && pl) {
            /* Missile salvo: 3 real homing destructible ScrapBossMissiles (Alarm_0.gml:16-24) */
            unsigned mk;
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
    if (b->walk_ticks > 0u) {
        const float mrad = b->move_dir * NT_PI / 180.0f;
        const float trad = tdir * NT_PI / 180.0f;
        float spd;
        --b->walk_ticks;
        b->vx += cosf(mrad) * 0.35f + (pl ? cosf(trad) * 0.45f : 0.0f);
        b->vy -= sinf(mrad) * 0.35f + (pl ? sinf(trad) * 0.45f : 0.0f);
        spd = hypotf(b->vx, b->vy);
        if (spd > 2.0f) { b->vx *= 2.0f / spd; b->vy *= 2.0f / spd; }
    } else if (b->ammo > 0u) {
        float spd = hypotf(b->vx, b->vy);
        if (spd > 1.0f) { b->vx *= 1.0f / spd; b->vy *= 1.0f / spd; }
    } else {
        b->vx *= 0.82f; b->vy *= 0.82f;
    }
    boss_move_with_walls(game, b, false);
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->phase == 1u) b->anim_slot = 7u; /* sprScrapBossCharge */
    else if (b->phase == 2u) b->anim_slot = 4u; /* sprScrapBossFire */
    else if (b->phase == 3u) b->anim_slot = 9u; /* sprScrapBossStop (gun slot) */
    else if (b->walk_ticks > 0u) b->anim_slot = 1u;
    else b->anim_slot = 0u;
}

static void update_boss_lilhunter(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* LilHunter/Alarm_1..2 + LilHunterFly/Step_0.gml */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 0.0f;
    const float dist = pl ? hypotf(dx, dy) : 999.0f;
    const float tdir = pl ? atan2f(-dy, dx) * 180.0f / NT_PI : b->aim_deg;

    if (b->phase == 1u) {
        /* LilHunterFly ascending (sprLilHunterLiftStart -> sprLilHunterLift, z -= 8 until <= -160) */
        b->z -= 8.0f;
        b->vx = 0.0f; b->vy = 0.0f;
        b->anim_slot = (b->z > -32.0f) ? 4u : 5u;
        if (b->z <= -160.0f) {
            if (pl) {
                float lx = pl->x + rng_range(&game->rng, -48.0f, 48.0f);
                float ly = pl->y + rng_range(&game->rng, -48.0f, 48.0f);
                if (!blocked(game, lx, ly)) { b->x = lx; b->y = ly; }
                else { b->x = pl->x; b->y = pl->y; }
            }
            b->phase = 2u;
        }
        return;
    }
    if (b->phase == 2u) {
        /* Diving back down (sprLilHunterLand, z += 12) -> blue-fire landing slam! */
        b->z += 12.0f;
        b->anim_slot = 6u; /* sprLilHunterLand */
        if (b->z >= 0.0f) {
            unsigned fk;
            const float f0 = rng_range(&game->rng, 0.0f, 360.0f);
            b->z = 0.0f;
            b->phase = 0u;
            b->fire_ticks = 10u; /* sprLilHunterLandEnd */
            clear_walls_radius(game, b->x, b->y, 24.0f, false);
            nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_NORMAL);
            for (fk = 0u; fk < 12u; ++fk) {
                (void)queue_hostile_projectile(game, b->x, b->y,
                    f0 + (float)fk * 30.0f, 2.2f, 2.0f, 27u); /* BLUE FIRE */
            }
            b->alarm1 = (uint16_t)(25u + nt_rng_bounded(&game->rng, 10u));
        }
        return;
    }
    if (b->fire_ticks > 0u) --b->fire_ticks;
    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        uint16_t cd = (uint16_t)(20u + nt_rng_bounded(&game->rng, 6u));
        if (b->loops > 0u) cd = (uint16_t)(cd / (1u + (unsigned)b->loops * 2u));
        if (cd < 6u) cd = 6u;
        b->alarm1 = cd;
        if (pl && (nt_rng_bounded(&game->rng, 30u) == 0u ||
            (dist < 64.0f && nt_rng_bounded(&game->rng, 3u) < 2u) ||
            (dist > 160.0f && nt_rng_bounded(&game->rng, 16u) == 0u))) {
            b->phase = 1u;
            b->z = 0.0f;
            b->anim_slot = 4u; /* sprLilHunterLiftStart */
            return;
        }
        if (pl && !enemy_line_blocked(game, b->x, b->y, pl->x, pl->y)) {
            if (nt_rng_bounded(&game->rng, 4u) < 3u) {
                if (dist < 140.0f) {
                    /* LHBouncer fan (Alarm_1.gml:21-40): 11 + loops bouncers */
                    const float g = tdir + rng_range(&game->rng, -25.0f, 25.0f);
                    const unsigned cnt = 11u + (unsigned)b->loops;
                    float addang = -50.0f - (float)b->loops * 10.0f;
                    unsigned k;
                    for (k = 0u; k < cnt; ++k) {
                        spawn_boss_bouncer(game, b->x, b->y, g + addang, 3.0f, 3.0f);
                        addang += 10.0f;
                    }
                    b->move_dir = atan2f(dy, -dx) * 180.0f / NT_PI + rng_range(&game->rng, -10.0f, 10.0f);
                    b->walk_ticks = 20u;
                } else {
                    /* Sniper burst (Alarm_1.gml:48-59): 10 + 2*loops fast EnemyBullet1 (speed 7..13) */
                    const float g = tdir + rng_range(&game->rng, -15.0f, 15.0f);
                    const unsigned cnt = 10u + (unsigned)b->loops * 2u;
                    unsigned k;
                    b->alarm1 = (uint16_t)(5u + nt_rng_bounded(&game->rng, 6u));
                    for (k = 0u; k < cnt; ++k) {
                        (void)queue_hostile_projectile(game, b->x, b->y,
                            g, rng_range(&game->rng, 7.0f, 13.0f), 3.0f, 3u);
                    }
                }
            } else {
                b->move_dir = atan2f(dy, -dx) * 180.0f / NT_PI + rng_range(&game->rng, -10.0f, 10.0f);
                b->walk_ticks = (uint16_t)(8u + nt_rng_bounded(&game->rng, 4u));
                b->alarm1 = b->walk_ticks;
            }
        } else if (pl && b->spawns_left > 0u &&
            (float)b->hp / (float)(b->max_hp > 0 ? b->max_hp : 1) < (float)b->spawns_left / 6.0f &&
            nt_rng_bounded(&game->rng, 2u) == 0u) {
            /* Alarm_1.gml:70-87: summon IDPD from visible IDPDPortal when player hides behind wall! */
            static const char *const idpd_units[3] = { "Grunt", "Inspector", "Shielder" };
            const char *unit = idpd_units[nt_rng_bounded(&game->rng, 3u)];
            --b->spawns_left;
            (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, b->x, b->y, false);
            if (!game->debug_map_active && nt_game_live_enemies(game) < 16u) {
                (void)nt_game_spawn_enemy(game, unit, b->x, b->y, nt_rng_next(&game->rng));
            }
            b->alarm1 += 45u;
        } else {
            b->move_dir = tdir + rng_range(&game->rng, -20.0f, 20.0f);
            b->walk_ticks = 30u;
        }
    }
    if (b->walk_ticks > 0u) {
        const float mrad = b->move_dir * NT_PI / 180.0f;
        --b->walk_ticks;
        b->vx = cosf(mrad) * 2.4f;
        b->vy = -sinf(mrad) * 2.4f;
    } else {
        b->vx *= 0.8f; b->vy *= 0.8f;
    }
    boss_move_with_walls(game, b, false);
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->fire_ticks > 0u) b->anim_slot = 7u; /* sprLilHunterLandEnd */
    else if (b->walk_ticks > 0u) b->anim_slot = 1u; /* sprLilHunterWalk */
    else b->anim_slot = 0u; /* sprLilHunter */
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
            /* FrogQueen/Alarm_2.gml:3: spawns FrogEgg (which hatches into Frog!) */
            if (!game->debug_map_active && nt_game_live_enemies(game) < 12u) {
                (void)nt_game_spawn_enemy(game, "FrogEgg", b->x, b->y, nt_rng_next(&game->rng));
            }
            --b->ammo;
            if (b->ammo > 0u) b->alarm2 = 10u;
        } else if (pl) {
            /* MomProjectile -> ToxicGas (speed 4, +-30 deg) */
            (void)queue_hostile_projectile(game, b->x, b->y,
                tdir + rng_range(&game->rng, -30.0f, 30.0f), 4.0f, 3.0f, 28u);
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

static void update_boss_hyper_crystal(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* HyperCrystal — Loop L1+ Caves 4-1 (Alarm_1, Alarm_2 -> child LaserCrystal orbit + Alarm_4 detonation!) */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 0.0f;
    const float tdir = pl ? atan2f(-dy, dx) * 180.0f / NT_PI : b->aim_deg;
    unsigned k, alive_orbit = 0u;

    /* Other_10.gml:4-17: orbit distance interpolation + spin angle */
    if (b->orbit_dist < b->orbit_want_dist) { b->orbit_dist += 3.0f; if (b->orbit_dist > b->orbit_want_dist) b->orbit_dist = b->orbit_want_dist; }
    else if (b->orbit_dist > b->orbit_want_dist) { b->orbit_dist -= 3.0f; if (b->orbit_dist < b->orbit_want_dist) b->orbit_dist = b->orbit_want_dist; }
    b->aim_deg = fmodf(b->aim_deg + (b->fastspin > 0u ? 18.0f : 2.5f), 360.0f);
    if (b->fastspin > 0u) --b->fastspin;

    /* Physically position orbiting LaserCrystal children around HyperCrystal! */
    for (k = 0u; k < b->orbit_count && k < 5u; ++k) {
        NtEntity *ce = nt_entity_get(&game->entities, b->orbit_children[k]);
        if (ce && ce->state == NT_ENTITY_ALIVE && ce->hp > 0) {
            const float ang = (b->aim_deg + (float)k * (360.0f / (float)b->orbit_count)) * NT_PI / 180.0f;
            const float ox = b->x + cosf(ang) * b->orbit_dist;
            const float oy = b->y - sinf(ang) * b->orbit_dist;
            if (!blocked(game, ox, oy)) { ce->x = ox; ce->y = oy; }
            ++alive_orbit;
        }
    }

    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = 50u;
        if (pl && (b->orbit_count == 0u || alive_orbit <= b->orbit_count / 2u)) {
            /* Spawn orbiting LaserCrystal children (3 + 2*loops, capped 5 for 3DS budget) */
            const unsigned cnt = 3u + (unsigned)b->loops * 2u > 5u ? 5u : 3u + (unsigned)b->loops * 2u;
            b->orbit_count = (uint8_t)cnt;
            b->orbit_dist = 8.0f;
            b->orbit_want_dist = 36.0f;
            b->fastspin = 40u;
            for (k = 0u; k < cnt; ++k) {
                const float a = (float)k * (360.0f / (float)cnt) * NT_PI / 180.0f;
                b->orbit_children[k].index = UINT16_MAX;
                b->orbit_children[k].generation = 0u;
                if (nt_game_live_enemies(game) < 16u &&
                    nt_game_spawn_enemy(game, "LaserCrystal",
                        b->x + cosf(a) * 28.0f, b->y - sinf(a) * 28.0f, nt_rng_next(&game->rng))) {
                    size_t ei;
                    for (ei = NT_GAME_ENEMY_CAPACITY; ei > 0u; --ei) {
                        const NtGameEnemy *en = &game->enemy_storage[ei - 1u];
                        if (game->enemy_used[ei - 1u] && en->active && !en->dead &&
                            en->source && strcmp(en->source->name, "LaserCrystal") == 0) {
                            b->orbit_children[k] = en->entity;
                            break;
                        }
                    }
                }
            }
        }
        b->move_dir = tdir + rng_range(&game->rng, -45.0f, 45.0f);
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u) {
        /* Alarm_2.gml:1-11: expand orbit to 60 px & detonate radial burst + PortalClear (closes TODO!) */
        b->alarm2 = 70u;
        b->orbit_want_dist = 60.0f;
        clear_walls_radius(game, b->x, b->y, 32.0f, false);
        for (k = 0u; k < 8u; ++k) {
            (void)queue_hostile_projectile(game, b->x, b->y,
                b->aim_deg + (float)k * 45.0f, 5.0f, 4.0f, 5u);
        }
    }
    {
        const float mrad = b->move_dir * NT_PI / 180.0f;
        float spd;
        b->vx += cosf(mrad) * 0.4f;
        b->vy -= sinf(mrad) * 0.4f;
        spd = hypotf(b->vx, b->vy);
        if (spd > 1.5f) { b->vx *= 1.5f / spd; b->vy *= 1.5f / spd; }
    }
    boss_move_with_walls(game, b, false);
    b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u;
}

static void update_boss_technomancer(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* TechnoMancer — Loop L1+ Labs 6-1 (only is_main attacks; inactive consoles show sprTechnoMancerInactive) */
    b->vx = 0.0f; b->vy = 0.0f;
    if (!b->is_main) {
        b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u; /* sprTechnoMancerInactive */
        return;
    }
    if (b->fire_ticks > 0u) --b->fire_ticks;
    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = 90u;
        if (pl && !enemy_line_blocked(game, b->x, b->y, pl->x, pl->y)) {
            b->intro_done = 1u;
        }
        if (nt_rng_bounded(&game->rng, 2u) == 0u) {
            /* Alarm_2: Revive corpse / summon Freak (sprTechnoMancerFire1) */
            b->fire_ticks = 30u;
            b->phase = 1u;
            if (!game->debug_map_active && nt_game_live_enemies(game) < 16u) {
                (void)nt_game_spawn_enemy(game, "Freak",
                    b->x + rng_range(&game->rng, -48.0f, 48.0f),
                    b->y + rng_range(&game->rng, -48.0f, 48.0f), nt_rng_next(&game->rng));
            }
        } else {
            /* Alarm_6: Spawn Turret (sprTechnoMancerFire2) + radial EnemyBullet4 */
            unsigned k;
            b->fire_ticks = 30u;
            b->phase = 2u;
            if (!game->debug_map_active && nt_game_live_enemies(game) < 16u) {
                (void)nt_game_spawn_enemy(game, "Turret",
                    b->x + rng_range(&game->rng, -64.0f, 64.0f),
                    b->y + rng_range(&game->rng, -64.0f, 64.0f), nt_rng_next(&game->rng));
            }
            for (k = 0u; k < 6u; ++k) {
                (void)queue_hostile_projectile(game, b->x, b->y,
                    (float)k * 60.0f, 4.0f, 3.0f, 5u);
            }
        }
    }
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->fire_ticks > 0u) b->anim_slot = (b->phase == 2u) ? 5u : 4u;
    else b->anim_slot = 1u; /* sprTechnoMancer (active main console) */
}

static void update_boss_nothing(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* Nothing (Nuclear Throne I — Palace 7-3, Alarm_1..3) */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 120.0f;
    const float dist = hypotf(dx, dy);
    const float tdir = atan2f(-dy, dx) * 180.0f / NT_PI;
    if (!b->intro_done && (b->hp < b->max_hp || (pl && dist < 240.0f))) {
        /* Nothing activates -> BigGenerators in 7-3 become destructible! */
        b->intro_done = 1u;
        game->throne_active = 1u;
    }
    if (!b->intro_done) {
        b->anim_slot = 0u; /* sprNothingMiddle inactive until approached/damaged */
        return;
    }

    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        const bool low_hp = (b->max_hp > 0 && b->hp <= (b->max_hp * 2) / 5);
        b->alarm1 = low_hp ? 70u : 130u;
        if (pl && (dist > 290.0f || pl->y < b->y + 48.0f)) {
            /* Advance along the red carpet */
            b->walk_ticks = 40u;
            b->alarm1 = 40u;
        } else {
            b->attack_mode = (uint8_t)(1u + nt_rng_bounded(&game->rng, 3u));
            if (b->attack_mode == 1u) {
                /* Central segmented NothingBeam (Alarm_3.gml:1-25, adapted for 3DS pool budget) */
                b->ammo = 30u;
                b->alarm3 = 1u;
            } else if (b->attack_mode == 2u) {
                /* Lateral 6-bullet green fan (Alarm_2.gml:1-30) */
                b->ammo = (uint16_t)(8u + b->loops);
                b->alarm2 = 1u;
            } else {
                /* Twin BigGuardianBullet orbs toward player */
                (void)queue_hostile_projectile(game, b->x - 36.0f, b->y + 40.0f, tdir - 10.0f, 5.0f, 3.0f, 21u);
                (void)queue_hostile_projectile(game, b->x + 36.0f, b->y + 40.0f, tdir + 10.0f, 5.0f, 3.0f, 21u);
            }
        }
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u && b->ammo > 0u) {
        /* 6 green EnemyBullet2 (3 left, 3 right) every 5 ticks */
        int side;
        --b->ammo;
        if (b->ammo > 0u) b->alarm2 = 5u;
        for (side = -1; side <= 1; side += 2) {
            const float base_a = 270.0f + (float)(side * 12);
            (void)queue_hostile_projectile(game, b->x - (float)(40 * side), b->y + 44.0f, base_a + 20.0f, 6.0f, 2.0f, 4u);
            (void)queue_hostile_projectile(game, b->x - (float)(56 * side), b->y + 44.0f, base_a, 6.0f, 2.0f, 4u);
            (void)queue_hostile_projectile(game, b->x - (float)(72 * side), b->y + 44.0f, base_a - 20.0f, 6.0f, 2.0f, 4u);
        }
    }
    if (b->alarm3 > 0u && --b->alarm3 == 0u && b->ammo > 0u) {
        /* Central NothingBeam: 2 fast green bolts/tick straight down + wall clear (stays well within 256 pool!) */
        --b->ammo;
        if (b->ammo > 0u) b->alarm3 = 2u;
        clear_walls_radius(game, b->x, b->y + 64.0f, 20.0f, false);
        (void)queue_hostile_projectile(game, b->x - 8.0f, b->y + 48.0f, 270.0f, 14.0f, 5.0f, 4u);
        (void)queue_hostile_projectile(game, b->x + 8.0f, b->y + 48.0f, 270.0f, 14.0f, 5.0f, 4u);
    }
    if (b->walk_ticks > 0u) {
        --b->walk_ticks;
        b->vy = (pl && pl->y < b->y) ? -0.45f : 0.45f;
        b->y += b->vy;
        clear_walls_radius(game, b->x, b->y, 44.0f, false);
    }
    b->anim_slot = b->hurt_ticks > 0u ? 2u : 1u; /* sprNothingOn */
}

static void update_boss_nothing2(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* Nothing2 (Nuclear Throne II — Campfire 0-1 Loop, Alarm_1.gml:1-71) */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 0.0f;
    const float tdir = pl ? atan2f(-dy, dx) * 180.0f / NT_PI : b->aim_deg;

    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = 10u;
        if (pl) {
            if (b->attack_mode == 1u) {
                /* BigGuardianBullet alternating +-35 deg */
                const float adir = tdir + (float)b->turn * rng_range(&game->rng, 30.0f, 40.0f);
                (void)queue_hostile_projectile(game, b->x, b->y, adir, rng_range(&game->rng, 5.0f, 6.0f), 3.0f, 21u);
                b->turn = (int8_t)(-b->turn);
                ++b->shots_fired;
                if (b->shots_fired >= 2u + b->loops) {
                    b->shots_fired = 0u;
                    b->alarm1 += 80u;
                    b->attack_mode = (uint8_t)(1u + nt_rng_bounded(&game->rng, 3u));
                }
            } else if (b->attack_mode == 2u) {
                /* Fan of 10 + loops GuardianBullets (speed 8) while chasing player */
                const unsigned cnt = 10u + (unsigned)b->loops;
                unsigned k;
                for (k = 0u; k < cnt; ++k) {
                    (void)queue_hostile_projectile(game, b->x, b->y,
                        tdir + ((float)k - (float)cnt * 0.5f) * 14.0f, 8.0f, 3.0f, 14u);
                }
                b->alarm1 += 65u;
                b->attack_mode = (uint8_t)(1u + nt_rng_bounded(&game->rng, 3u));
            } else {
                /* 4 + loops Throne2Ball explosive green orbs */
                const unsigned cnt = 4u + (unsigned)b->loops;
                unsigned k;
                for (k = 0u; k < cnt; ++k) {
                    (void)queue_hostile_projectile(game, b->x, b->y,
                        (float)k * (360.0f / (float)cnt) + tdir, 4.5f, 3.0f, 21u);
                }
                b->alarm1 += 75u;
                b->attack_mode = (uint8_t)(1u + nt_rng_bounded(&game->rng, 3u));
            }
            /* Nothing2/Alarm_1.gml:71: alarm[1] /= (2 - (hp / max_hp)) (speeds up to 2x at low HP) */
            if (b->max_hp > 0) {
                const float denom = 2.0f - ((float)b->hp / (float)b->max_hp);
                if (denom > 1.0f) b->alarm1 = (uint16_t)ceilf((float)b->alarm1 / denom);
            }
        }
    }
    /* Throne II flies freely over walls toward/around player */
    if (pl) {
        const float trad = tdir * NT_PI / 180.0f;
        const float max_x = (float)(game->map_width > 2u ? game->map_width - 2u : 10u) * (float)NT_GAME_TILE_SIZE;
        const float max_y = (float)(game->map_height > 2u ? game->map_height - 2u : 8u) * (float)NT_GAME_TILE_SIZE;
        b->x += cosf(trad) * 1.1f;
        b->y -= sinf(trad) * 1.1f;
        if (b->x < 48.0f) b->x = 48.0f;
        if (b->y < 48.0f) b->y = 48.0f;
        if (b->x > max_x) b->x = max_x;
        if (b->y > max_y) b->y = max_y;
    }
    b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u;
}

static void update_boss_van(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* Van/Step_0 + Alarm_0..3 + Collision_Wall:
       phase 0 = driving & breaking walls (meleedamage 20)
       phase 1 = decelerating (sprVanDeactivate, meleedamage 0)
       phase 2 = doors open (can_hq = 1 for 45 ticks, deploys 3+loops Grunt + Shielder, press A near Van -> 106-1!)
       phase 3 = deactivated (sprVanDeactivated, can_hq = 0) */
    if (b->phase == 0u) {
        const float nx = b->x + b->vx;
        b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u; /* sprVanDrive */
        if (blocked(game, nx, b->y)) {
            clear_walls_radius(game, nx, b->y, 28.0f, false);
            if (b->bounces > 0u) --b->bounces;
            if (b->bounces == 0u) {
                b->phase = 1u;
                b->alarm1 = 10u;
            }
        }
        b->x = nx;
        if (pl && !game->debug_map_active && boss_point_in_hitbox(b, pl->x, pl->y, 8.0f)) {
            (void)nt_game_damage_player(game, 20.0f, b->facing_right ? 0.0f : 180.0f);
        }
        if (b->alarm0 > 0u && --b->alarm0 == 0u) {
            b->phase = 1u;
            b->alarm1 = 10u;
        }
    } else if (b->phase == 1u) {
        b->vx *= 0.72f;
        b->x += b->vx;
        b->anim_slot = b->hurt_ticks > 0u ? 2u : 5u; /* sprVanDeactivate */
        if (b->alarm1 > 0u && --b->alarm1 == 0u) {
            /* Van/Alarm_1.gml:15-17: deploy 3 + loops Grunts + 1 Shielder, open boarding window! */
            unsigned g, gcnt = 3u + (unsigned)b->loops;
            const float dx_back = b->facing_right ? -36.0f : 36.0f;
            b->vx = 0.0f;
            b->phase = 2u;
            b->alarm2 = 45u; /* boarding window (can_hq = 1) */
            if (!game->debug_map_active) {
                for (g = 0u; g < gcnt && nt_game_live_enemies(game) < 24u; ++g) {
                    (void)nt_game_spawn_enemy(game, "Grunt",
                        b->x + dx_back, b->y + rng_range(&game->rng, -12.0f, 12.0f), nt_rng_next(&game->rng));
                }
                if (nt_game_live_enemies(game) < 24u) {
                    (void)nt_game_spawn_enemy(game, "Shielder",
                        b->x + dx_back, b->y, nt_rng_next(&game->rng));
                }
            }
        }
    } else if (b->phase == 2u) {
        b->anim_slot = b->hurt_ticks > 0u ? 2u : 5u; /* doors open */
        if (pl && hypotf(pl->x - b->x, pl->y - b->y) <= 64.0f) {
            game->van_can_board = 1u;
        }
        if (b->alarm2 > 0u && --b->alarm2 == 0u) {
            b->phase = 3u;
        }
    } else {
        b->anim_slot = b->hurt_ticks > 0u ? 2u : 6u; /* sprVanDeactivated */
    }
}

bool nt_game_try_board_van(NtGame *game)
{
    size_t i;
    const NtEntity *pl;
    if (!game) return false;
    pl = nt_game_player(game);
    if (!pl) return false;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *b = &game->boss_storage[i];
        if (!game->boss_used[i] || !b->active || b->dead || b->boss_id != NT_BOSS_VAN) continue;
        if (b->phase == 2u && hypotf(pl->x - b->x, pl->y - b->y) <= 64.0f) {
            game->van_boarded = 1u;
            game->secret_portal_area = 106; /* IDPD HQ 106-1 */
            game->portal_transition_ready = true;
            return true;
        }
    }
    return false;
}

void nt_game_trigger_secret_event(NtGame *game, NtSecretEventKind kind, float x, float y)
{
    if (!game) return;
    switch (kind) {
    case NT_SEVENT_CAN_OASIS:
        game->can_oasis = 1u;
        (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, x, y, 0u);
        break;
    case NT_SEVENT_PIZZA_ENTRANCE:
        game->secret_portal_area = 102;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        break;
    case NT_SEVENT_CAR_VENUS:
        game->secret_portal_area = 103;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        break;
    case NT_SEVENT_PROTO_STATUE:
        game->secret_portal_area = 100;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, x - 24.0f, y, false);
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, x + 24.0f, y, false);
        break;
    case NT_SEVENT_ICE_FLOWER:
        /* IceFlower/Step_0.gml:4-18: removes Last Wish, +1 skillpoint, opens Portal to 105 Jungle! */
        game->mutations[NT_MUT_LAST_WISH] = 0u;
        ++game->skillpoints;
        game->secret_portal_area = 105;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        break;
    case NT_SEVENT_VENUZ_TV:
        /* VenuzTV/Destroy_0.gml:16-20: YungCuz starts crying (sprCuzCry)! */
        game->cuz_crying = 1u;
        break;
    case NT_SEVENT_THRONE_STATUE:
        /* ThroneStatue/Destroy_0.gml:5-7: repeat(1 + loops) spawn Guardian! */
        (void)nt_game_spawn_enemy(game, "Guardian", x, y, nt_rng_next(&game->rng));
        break;
    default:
        break;
    }
}

static void update_boss_last(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* Last (IDPD Captain — HQ 106-3, Last/Alarm_1..6):
       Dash (sprLastDashStart -> sprLastDash), Warp (sprLastWarpOut), and 2x 30-shot patterns (sprLastSpin). */
    const float dx = pl ? (pl->x - b->x) : 0.0f;
    const float dy = pl ? (pl->y - b->y) : 0.0f;
    const float dist = pl ? hypotf(dx, dy) : 999.0f;
    const float tdir = pl ? atan2f(-dy, dx) * 180.0f / NT_PI : b->aim_deg;

    if (b->alarm1 > 0u && --b->alarm1 == 0u && pl) {
        b->facing_right = (pl->x >= b->x) ? 1u : 0u;
        if (!b->intro_done || (nt_rng_bounded(&game->rng, 3u) == 0u &&
            (enemy_line_blocked(game, b->x, b->y, pl->x, pl->y) || dist > 90.0f))) {
            /* Dash charge (Alarm_1.gml:5-10) */
            b->intro_done = 1u;
            b->phase = 1u;
            b->aim_deg = tdir;
            b->alarm4 = 10u; /* dash start */
            b->alarm5 = 26u; /* dash end */
        } else if ((dist > 120.0f && nt_rng_bounded(&game->rng, 2u) == 0u) ||
            nt_rng_bounded(&game->rng, 4u) == 0u) {
            /* Warp (Alarm_1.gml:11-14) */
            b->phase = 2u;
            b->alarm3 = 17u;
        } else {
            /* 30-shot spin patterns 0, 1, or 2 (radial burst, Alarm_1.gml:16-24 + Alarm_6/7) */
            b->phase = 3u;
            b->attack_mode = (uint8_t)nt_rng_bounded(&game->rng, 3u);
            b->aim_deg = tdir + (b->turn > 0 ? 15.0f : -15.0f);
            b->ammo = 30u;
            b->alarm2 = 6u;
            b->alarm5 = 64u;
        }
    }
    if (b->alarm4 > 0u && --b->alarm4 == 0u) {
        const float r = b->aim_deg * NT_PI / 180.0f;
        b->charge = 1;
        b->vx = cosf(r) * 8.5f;
        b->vy = -sinf(r) * 8.5f;
    }
    if (b->alarm3 > 0u && --b->alarm3 == 0u && pl) {
        /* Warp near player */
        float wx = pl->x + rng_range(&game->rng, -80.0f, 80.0f);
        float wy = pl->y + rng_range(&game->rng, -80.0f, 80.0f);
        if (!blocked(game, wx, wy)) { b->x = wx; b->y = wy; }
        nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_POPO);
        b->phase = 0u;
        b->alarm1 = 25u;
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u && b->ammo > 0u) {
        --b->ammo;
        if (b->ammo > 0u) b->alarm2 = 2u;
        if (b->attack_mode == 0u) {
            /* Pattern 0: aimed PopoPlasma stream */
            (void)queue_hostile_projectile(game, b->x, b->y,
                b->aim_deg + rng_range(&game->rng, -10.0f, 10.0f), 7.0f, 3.0f, 11u);
            b->aim_deg += (float)b->turn * 4.0f;
        } else if (b->attack_mode == 1u) {
            /* Pattern 1: sweeping IDPDBullet fan */
            (void)queue_hostile_projectile(game, b->x, b->y,
                b->aim_deg, 6.0f, 3.0f, 9u);
            b->aim_deg += (float)b->turn * 12.0f;
        } else {
            /* Pattern 2 (Alarm_6/7): 360-degree radial PopoPlasma wave */
            (void)queue_hostile_projectile(game, b->x, b->y,
                (float)(30u - b->ammo) * 12.0f, 5.5f, 3.0f, 11u);
        }
    }
    if (b->alarm5 > 0u && --b->alarm5 == 0u) {
        b->charge = 0;
        b->phase = 0u;
        b->vx = 0.0f; b->vy = 0.0f;
        b->alarm1 = 30u;
    }
    if (b->charge > 0) {
        boss_move_with_walls(game, b, false);
        if (pl && !game->debug_map_active && boss_point_in_hitbox(b, pl->x, pl->y, 10.0f)) {
            (void)nt_game_damage_player(game, 10.0f, b->aim_deg);
        }
    }
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->phase == 1u) b->anim_slot = b->charge ? 1u : 5u; /* sprLastDash : sprLastDashStart */
    else if (b->phase == 2u) b->anim_slot = 6u; /* sprLastWarpOut */
    else if (b->phase == 3u) b->anim_slot = 4u; /* sprLastSpin */
    else b->anim_slot = 0u; /* sprLastIdle */
}

static bool find_open_boss_floor(const NtGame *game, float ref_x, float ref_y,
    float min_d, float max_d, float *out_x, float *out_y)
{
    uint16_t gx, gy;
    float best_in_range_score = 1.0e30f, bx = ref_x, by = ref_y;
    bool found = false;
    if (!game || !game->tiles || !game->map_width || !game->map_height || !out_x || !out_y) return false;
    for (gy = 1u; gy + 1u < game->map_height; ++gy) {
        for (gx = 1u; gx + 1u < game->map_width; ++gx) {
            float fx, fy, d, score;
            if (game->tiles[(size_t)gy * game->map_width + gx] != NT_TILE_FLOOR) continue;
            fx = (float)gx * NT_GAME_TILE_SIZE + 16.0f;
            fy = (float)gy * NT_GAME_TILE_SIZE + 16.0f;
            d = hypotf(fx - ref_x, fy - ref_y);
            if (d < 48.0f) continue;
            score = (d >= min_d && d <= max_d) ? fabsf(d - 0.5f * (min_d + max_d)) : (1000.0f + fabsf(d - min_d));
            if (score < best_in_range_score) {
                best_in_range_score = score;
                bx = fx; by = fy;
                found = true;
            }
        }
    }
    *out_x = bx; *out_y = by;
    return found;
}

static void update_want_boss(NtGame *game, const NtEntity *pl)
{
    /* WantBoss/Step_0.gml:9-23 + Alarm_0.gml:
       1-1: threshold 0.98 + all chests opened -> CanOasis -> BanditBoss immediately!
       1-3: threshold 0.90 -> BanditBoss after 120 ticks! */
    size_t live;
    if (!game || !game->want_boss_active) return;
    live = nt_game_live_enemies(game);
    if (live == 0u && game->want_boss_initial_enemies == 0u) {
        game->want_boss_active = 0u;
        return;
    }
    if (game->current_area_id == 1 && game->current_subarea == 1u) {
        size_t pi;
        bool unopened_chest = false;
        if ((float)live <= (float)game->want_boss_initial_enemies * 0.98f) {
            game->want_boss_active = 0u; /* Lost hope for Oasis */
            return;
        }
        for (pi = 0u; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
            if (game->pickup_used[pi] && game->pickup_storage[pi].active &&
                is_chest_pickup(game->pickup_storage[pi].type)) {
                unopened_chest = true;
                break;
            }
        }
        if (!unopened_chest && game->opened_chest_count > 0u && pl) {
            float sx = pl->x + 112.0f, sy = pl->y;
            (void)find_open_boss_floor(game, pl->x, pl->y, 96.0f, 160.0f, &sx, &sy);
            game->can_oasis = 1u;
            game->want_boss_active = 0u;
            clear_walls_radius(game, sx, sy, 36.0f, false);
            (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, sx, sy, game->want_boss_loops);
        }
        return;
    }
    if ((float)live <= (float)game->want_boss_initial_enemies * 0.90f || live == 0u) {
        if (game->want_boss_timer > 0u) --game->want_boss_timer;
        if (game->want_boss_timer == 0u && pl) {
            float sx = pl->x + 112.0f, sy = pl->y;
            (void)find_open_boss_floor(game, pl->x, pl->y, 96.0f, 160.0f, &sx, &sy);
            clear_walls_radius(game, sx, sy, 36.0f, false);
            (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, sx, sy, game->want_boss_loops);
            if (game->want_boss_count > 1u) {
                --game->want_boss_count;
                game->want_boss_timer = 15u;
            } else {
                game->want_boss_active = 0u;
                game->want_boss_count = 0u;
            }
        }
    }
}

static void update_bosses(NtGame *game)
{
    size_t i;
    const NtEntity *pl = nt_game_player(game);
    if (!game) return;
    game->van_can_board = 0u;
    if (game->cuz_active) game->cuz_anim += 0.25f;
    if (game->want_van_active && pl && nt_game_live_enemies(game) <= (size_t)((float)game->want_boss_initial_enemies * 0.45f)) {
        float vx = pl->x + 128.0f, vy = pl->y;
        (void)find_open_boss_floor(game, pl->x, pl->y, 96.0f, 160.0f, &vx, &vy);
        (void)nt_game_spawn_boss(game, NT_BOSS_VAN, vx, vy, game->want_boss_loops);
        if (game->want_van_remaining > 1u) {
            --game->want_van_remaining;
            game->want_boss_initial_enemies = (uint16_t)(nt_game_live_enemies(game) / 2u);
        } else {
            game->want_van_active = 0u;
            game->want_van_remaining = 0u;
        }
    }
    update_want_boss(game, pl);
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        NtGameBoss *b = &game->boss_storage[i];
        const NtBossData *bd;
        if (!game->boss_used[i] || !b->active) continue;
        bd = nt_boss_by_id(b->boss_id);
        if (b->dead) {
            b->image_index += 0.25f;
            b->anim_slot = (b->boss_id == NT_BOSS_SCRAP && b->dead_ticks > 1u) ? 2u : 3u;
            if (b->boss_id == NT_BOSS_SCRAP && b->dead_ticks > 0u) {
                /* BigDogExplo/Step_0 + Alarm_0: 50-tick pre-death pulsing explosions, then big final blast! */
                if ((b->dead_ticks % 6u) == 0u) {
                    nt_game_spawn_explosion_typed(game,
                        b->x + rng_range(&game->rng, -24.0f, 24.0f),
                        b->y + rng_range(&game->rng, -24.0f, 24.0f), NT_EXPLO_SMALL);
                }
                if (b->dead_ticks == 1u) {
                    unsigned ek;
                    for (ek = 0u; ek < 4u; ++ek) {
                        const float ea = (float)ek * 90.0f * NT_PI / 180.0f;
                        nt_game_spawn_explosion_typed(game,
                            b->x + cosf(ea) * 24.0f, b->y - sinf(ea) * 24.0f, NT_EXPLO_NORMAL);
                    }
                }
            }
            if (b->boss_id == NT_BOSS_LIL_HUNTER && b->bounces <= 3u && b->dead_ticks > 0u) {
                float spd = hypotf(b->vx, b->vy);
                float nx, ny;
                if (spd < 6.0f) spd += 0.5f;
                b->move_dir += (float)b->turn * 7.0f;
                b->vx = cosf(b->move_dir * NT_PI / 180.0f) * spd;
                b->vy = -sinf(b->move_dir * NT_PI / 180.0f) * spd;
                nx = b->x + b->vx; ny = b->y + b->vy;
                if (blocked(game, nx, ny)) {
                    clear_walls_radius(game, nx, ny, 16.0f, false);
                    b->move_dir += 150.0f;
                    ++b->bounces;
                    if (b->bounces > 3u) {
                        unsigned ek;
                        const float a0 = rng_range(&game->rng, 0.0f, 360.0f);
                        for (ek = 0u; ek < 3u; ++ek) {
                            const float r = (a0 + (float)ek * 120.0f) * NT_PI / 180.0f;
                            nt_game_spawn_explosion_typed(game,
                                b->x + cosf(r) * 12.0f, b->y - sinf(r) * 12.0f, NT_EXPLO_NORMAL);
                        }
                    }
                } else {
                    b->x = nx; b->y = ny;
                }
            }
            if (b->dead_ticks > 0u) --b->dead_ticks;
            continue;
        }
        if (b->hurt_ticks > 0u) --b->hurt_ticks;
        if (game->debug_map_active && game->debug_boss_frozen) continue;
        b->image_index += 0.25f;
        if (pl) {
            const float dx = pl->x - b->x;
            const float dy = pl->y - b->y;
            b->facing_right = (dx >= 0.0f) ? 1u : 0u;
            if (b->boss_id != NT_BOSS_SCRAP && b->boss_id != NT_BOSS_BANDIT && b->boss_id != NT_BOSS_HYPER_CRYSTAL)
                b->aim_deg = atan2f(-dy, dx) * 180.0f / NT_PI;
            if (bd && bd->contact_damage > 0u && !game->debug_map_active &&
                b->boss_id != NT_BOSS_BANDIT && !(b->boss_id == NT_BOSS_VAN && b->phase != 0u) &&
                !b->sleeping && b->z >= -8.0f &&
                boss_point_in_hitbox(b, pl->x, pl->y, 6.0f)) {
                nt_game_set_death_cause(game, bd->name_en);
                (void)nt_game_damage_player(game, (float)bd->contact_damage,
                    atan2f(-dy, dx) * 180.0f / NT_PI);
            }
        }
        if (b->boss_id == NT_BOSS_BANDIT) {
            update_boss_bandit(game, b, pl);
        } else if (b->boss_id == NT_BOSS_SCRAP) {
            update_boss_scrap(game, b, pl);
        } else if (b->boss_id == NT_BOSS_LIL_HUNTER) {
            update_boss_lilhunter(game, b, pl);
        } else if (b->boss_id == NT_BOSS_FROG_QUEEN) {
            update_boss_frog_queen(game, b, pl);
        } else if (b->boss_id == NT_BOSS_HYPER_CRYSTAL) {
            update_boss_hyper_crystal(game, b, pl);
        } else if (b->boss_id == NT_BOSS_TECHNOMANCER) {
            update_boss_technomancer(game, b, pl);
        } else if (b->boss_id == NT_BOSS_NOTHING) {
            update_boss_nothing(game, b, pl);
        } else if (b->boss_id == NT_BOSS_NOTHING2) {
            update_boss_nothing2(game, b, pl);
        } else if (b->boss_id == NT_BOSS_VAN) {
            update_boss_van(game, b, pl);
        } else if (b->boss_id == NT_BOSS_LAST) {
            update_boss_last(game, b, pl);
        } else {
            b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u;
            if (b->alarm0 > 0u) --b->alarm0;
            if (b->alarm1 > 0u) --b->alarm1;
            if (b->alarm2 > 0u) --b->alarm2;
            if (b->alarm3 > 0u) --b->alarm3;
        }
    }
}

bool nt_game_debug_boss_room_start(NtGame *game, uint8_t boss_id, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    const NtBossData *bd;
    if (!game) return false;
    boss_id = (uint8_t)(boss_id % (uint8_t)NT_BOSS_COUNT);
    bd = nt_boss_by_id(boss_id);
    if (!bd) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 3u, 6u);
    game->debug_map_active = 1u;
    game->debug_boss_room_active = 1u;
    game->debug_boss_id = boss_id;
    game->debug_enemy_name = bd->gml_name;
    game->debug_dummy_x = 0.0f;
    game->debug_dummy_y = 0.0f;
    nt_game_reseed(game, seed);
    (void)nt_game_spawn_boss(game, boss_id, 11.5f * (float)NT_GAME_TILE_SIZE,
        6.0f * (float)NT_GAME_TILE_SIZE, 0u);
    return true;
}

size_t nt_game_format_boss_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtBossData *bd;
    const NtGameBoss *b;
    int written;
    if (!game || !out || !out_size) return 0u;
    out[0] = '\0';
    bd = nt_boss_by_id(game->debug_boss_id);
    if (!bd) return 0u;
    b = nt_game_active_boss(game);
    written = snprintf(out, out_size, "%s %u/%u HP:%ld/%ld",
        english ? bd->name_en : bd->name_es,
        (unsigned)(game->debug_boss_id + 1u), (unsigned)NT_BOSS_COUNT,
        (long)(b ? b->hp : 0), (long)(b ? b->max_hp : bd->base_hp));
    return written > 0 ? (size_t)written : 0u;
}

void nt_game_resolve_next_stage(NtGame *game, int cur_area, int cur_subarea,
    int max_subarea, uint32_t cur_loops, int *out_area, int *out_subarea, uint32_t *out_loops)
{
    /* 1:1 GameCont/Other_5.gml:30-116 stage & secret-area transition router. */
    int target = 1;
    int next_sub = 1;
    uint32_t next_loops = cur_loops;
    if (!out_area || !out_subarea || !out_loops) return;
    if (game) game->fromcrib = 0u;
    if (game && game->secret_portal_area >= 100) {
        const int dst = (int)game->secret_portal_area;
        game->secret_portal_area = 0;
        if (cur_area < 100) {
            game->last_area_id = (int16_t)cur_area;
            game->last_subarea = (uint8_t)(cur_subarea > 0 ? cur_subarea : 1);
        }
        *out_area = dst;
        *out_subarea = 1;
        *out_loops = next_loops;
        return;
    }
    if (game && game->gocrib) {
        game->gocrib = 0u;
        if (cur_area != 107) {
            game->last_area_id = (int16_t)cur_area;
            game->last_subarea = (uint8_t)(cur_subarea > 0 ? cur_subarea : 1);
        }
        *out_area = 107;
        *out_subarea = 1;
        *out_loops = next_loops;
        return;
    }
    if (cur_area >= 100) {
        if (cur_area == 100 || cur_area == 107) {
            target = (game && game->last_area_id >= 0) ? (int)game->last_area_id : 1;
            next_sub = (game && game->last_subarea > 0u) ? (int)game->last_subarea : 1;
            if (game && cur_area == 107) game->fromcrib = 1u;
        } else if (cur_area == 101 || cur_area == 103) {
            target = 3; next_sub = 3; /* Oasis / Mansion -> 3-3 */
        } else if (cur_area == 102) {
            target = 3; next_sub = 1; /* Pizza Sewers -> 3-1 */
        } else if (cur_area == 104) {
            target = 5; next_sub = 1; /* Cursed Caves -> 5-1 */
        } else if (cur_area == 105) {
            target = 5; next_sub = 3; /* Jungle -> 5-3 */
        } else if (cur_area == 106) {
            if (cur_subarea < 3) { target = 106; next_sub = cur_subarea + 1; }
            else { target = 0; next_sub = 1; ++next_loops; } /* Adapted: BigPortal to next loop (TODO credits Prioridad B) */
        }
    } else {
        if (game) {
            game->last_area_id = (int16_t)cur_area;
            game->last_subarea = (uint8_t)(cur_subarea > 0 ? cur_subarea : 1);
        }
        if (cur_area == 0) {
            target = 1; next_sub = 1;
        } else if (cur_subarea < max_subarea) {
            target = cur_area; next_sub = cur_subarea + 1;
        } else if (cur_area < 7) {
            target = cur_area + 1; next_sub = 1;
            /* GameCont/Other_5.gml:110-111: cursed weapon entering Caves (4-1) -> Cursed Crystal Caves (104-1)! */
            if (target == 4 && game && (game->primary_cursed || game->secondary_cursed)) {
                target = 104; next_sub = 1;
            }
        } else {
            target = 0; next_sub = 1; ++next_loops;
        }
    }
    *out_area = target;
    *out_subarea = next_sub;
    *out_loops = next_loops;
}

bool nt_game_debug_event_room_start(NtGame *game, uint8_t event_kind, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    const NtSecretEventDef *ev;
    if (!game) return false;
    event_kind = (uint8_t)(event_kind % (uint8_t)NT_SEVENT_COUNT);
    ev = nt_secret_event_by_kind(event_kind);
    if (!ev) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 3u, 6u);
    game->debug_map_active = 1u;
    game->debug_event_room_active = 1u;
    game->debug_event_kind = event_kind;
    game->debug_event_triggered = 0u;
    game->debug_enemy_name = ev->gml_object;
    game->debug_dummy_x = 0.0f;
    game->debug_dummy_y = 0.0f;
    nt_game_reseed(game, seed);
    return true;
}

bool nt_game_debug_event_trigger(NtGame *game)
{
    const float ex = 10.5f * (float)NT_GAME_TILE_SIZE;
    const float ey = 6.0f * (float)NT_GAME_TILE_SIZE;
    if (!game || !game->debug_event_room_active) return false;
    game->debug_event_triggered = 1u;
    switch ((NtSecretEventKind)game->debug_event_kind) {
    case NT_SEVENT_CAN_OASIS:
        game->can_oasis = 1u;
        (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, ex, ey, 0u);
        break;
    case NT_SEVENT_PIZZA_ENTRANCE:
        nt_game_spawn_explosion_typed(game, ex, ey, NT_EXPLO_NORMAL);
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_CAR_VENUS:
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_PROTO_STATUE:
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, ex, ey, false);
        (void)nt_game_spawn_enemy(game, "CrownGuardian", ex - 24.0f, ey, nt_rng_next(&game->rng));
        (void)nt_game_spawn_enemy(game, "CrownGuardian", ex + 24.0f, ey, nt_rng_next(&game->rng));
        break;
    case NT_SEVENT_ICE_FLOWER:
        ++game->skillpoints;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_VAN_BOARDING:
        (void)nt_game_portal_spawn(game, NT_PORTAL_VAN_SPAWN, ex, ey, false);
        (void)nt_game_spawn_boss(game, NT_BOSS_VAN, ex, ey, 1u);
        break;
    case NT_SEVENT_VENUZ_TV:
        nt_game_spawn_explosion_typed(game, ex, ey, NT_EXPLO_NORMAL);
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, ex, ey, false);
        break;
    case NT_SEVENT_THRONE_STATUE:
        (void)nt_game_spawn_enemy(game, "Guardian", ex, ey, nt_rng_next(&game->rng));
        break;
    default:
        return false;
    }
    return true;
}

size_t nt_game_format_event_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtSecretEventDef *ev;
    int written;
    if (!game || !out || !out_size) return 0u;
    out[0] = '\0';
    ev = nt_secret_event_by_kind(game->debug_event_kind);
    if (!ev) return 0u;
    written = snprintf(out, out_size, "%s %u/%u [%s] E:%u P:%u",
        english ? ev->name_en : ev->name_es,
        (unsigned)(game->debug_event_kind + 1u), (unsigned)NT_SEVENT_COUNT,
        game->debug_event_triggered ? (english ? "ACTIVE" : "ACTIVO") : "IDLE",
        (unsigned)(nt_game_live_enemies(game) + nt_game_live_bosses(game)),
        (unsigned)nt_game_live_portals(game));
    return written > 0 ? (size_t)written : 0u;
}

size_t nt_game_format_weapon_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtWeaponData *w;
    int written;
    if (!game || !out || !out_size) return 0u;
    out[0] = '\0';
    w = current_weapon(game);
    if (!w) return 0u;
    if (english) {
        written = snprintf(out, out_size, "%s P:%u V:%.0f E:%.0f A:+%u",
            w->name,
            (unsigned)(game->debug_last_shot_proj ? game->debug_last_shot_proj : w->pellets),
            (double)(game->debug_last_shot_speed > 0.0f ? game->debug_last_shot_speed : w->projectile_speed_min),
            (double)game->debug_last_explo_dmg_rad,
            (unsigned)game->debug_last_ammo_gained);
    } else {
        written = snprintf(out, out_size, "%s P:%u V:%.0f E:%.0f M:+%u",
            w->name,
            (unsigned)(game->debug_last_shot_proj ? game->debug_last_shot_proj : w->pellets),
            (double)(game->debug_last_shot_speed > 0.0f ? game->debug_last_shot_speed : w->projectile_speed_min),
            (double)game->debug_last_explo_dmg_rad,
            (unsigned)game->debug_last_ammo_gained);
    }
    return written > 0 ? (size_t)written : 0u;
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

static void update_ability_entities(NtGame *game)
{
    const NtEntity *player = nt_game_player(game);
    size_t i, j;
    if (!game || !player) return;
    /* 1. Plant TangleSeed -> Tangle (scrPowers.gml:116-131, Tangle/Collision_enemy.gml) */
    for (i = 0; i < NT_GAME_SNARE_CAPACITY; ++i) {
        NtGameSnare *sn = &game->snares[i];
        if (!sn->active) continue;
        sn->image_index += 0.4f;
        if (!sn->bloomed) {
            const float nx = sn->x + sn->vx, ny = sn->y + sn->vy;
            bool hit_enemy = false;
            for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j) {
                const NtGameEnemy *en = &game->enemy_storage[j];
                const NtEntity *ee;
                if (!game->enemy_used[j] || !en->active || en->dead) continue;
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (ee && hypotf(ee->x - nx, ee->y - ny) <= 16.0f) { hit_enemy = true; break; }
            }
            if (blocked(game, nx, ny) || hit_enemy) {
                sn->vx = sn->vy = 0.0f;
                sn->bloomed = 1u;
                sn->image_index = 0.0f;
            } else {
                sn->x = nx; sn->y = ny;
                sn->vx *= 0.9f; sn->vy *= 0.9f;
                if (hypotf(sn->vx, sn->vy) < 1.5f) {
                    sn->vx = sn->vy = 0.0f;
                    sn->bloomed = 1u;
                    sn->image_index = 0.0f;
                }
            }
        } else {
            for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j) {
                NtGameEnemy *en = &game->enemy_storage[j];
                NtEntity *ee;
                if (!game->enemy_used[j] || !en->active || en->dead) continue;
                ee = nt_entity_get(&game->entities, en->entity);
                const float srad = nt_game_has_ultra(game, NT_RACE_PLANT, 1u) ? 52.0f : 24.0f; /* Trapper */
                if (ee && hypotf(ee->x - sn->x, ee->y - sn->y) <= srad) {
                    ee->vx = 0.0f; ee->vy = 0.0f;
                    /* Plant Throne Butt (Tangle/Collision_enemy.gml:13): execute snared enemies <= 33% HP! */
                    if (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) &&
                        ee->hp > 0 && (float)ee->hp <= en->max_hp * 0.33f) {
                        (void)nt_game_damage_enemy(game, en->entity, 999.0f, 0.0f, 0.0f);
                    }
                }
            }
        }
    }
    /* 2. Rebel Allies (Ally/Step_0.gml, Alarm_1.gml, Alarm_2.gml, Destroy_0.gml) */
    for (i = 0; i < NT_GAME_ALLY_CAPACITY; ++i) {
        NtGameAlly *al = &game->allies[i];
        const NtEntity *target = NULL;
        float best_d2 = 240.0f * 240.0f;
        if (!al->active) continue;
        al->image_index += 0.4f;
        al->moving = 0u;
        if (al->hurt_ticks > 0u) --al->hurt_ticks;
        if (al->appear_ticks > 0u) { --al->appear_ticks; continue; }
        if (al->decay_ticks > 0u) {
            --al->decay_ticks;
        } else {
            /* Ally/Alarm_2.gml:1-4: hp--, AllyDamage bleed FX, alarm[2] = 30 */
            al->decay_ticks = 30u;
            --al->hp;
            al->hurt_ticks = 5u;
            spawn_weapon_fx(game, 34u, al->x, al->y, 0.0f, 0.0f, 0.0f, 10u); /* sprAllyDamage */
            if (al->hp <= 0) {
                /* Ally/Destroy_0.gml:2-20,36: 14 radial AllyBullets (spd=4), 5 Rads, sprAllyDead corpse! */
                unsigned bi;
                const float base_a = rng_range(&game->rng, 0.0f, 360.0f);
                for (bi = 0u; bi < 14u; ++bi) {
                    void *slot = NULL;
                    NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
                    NtGameProjectile *pr = (NtGameProjectile *)slot;
                    if (ph.index != UINT16_MAX && pr) {
                        const float rad = (base_a + (float)bi * (360.0f / 14.0f)) * NT_PI / 180.0f;
                        memset(pr, 0, sizeof(*pr));
                        pr->x = al->x; pr->y = al->y;
                        pr->vx = cosf(rad) * 4.0f;
                        pr->vy = -sinf(rad) * 4.0f;
                        pr->angle_degrees = rad * 180.0f / NT_PI;
                        pr->damage = 3.0f;
                        pr->knockback = 1.0f;
                        pr->special_kind = 24u; /* AllyBullet (non-explosive!) */
                        pr->lifetime_ticks = 45u;
                    }
                }
                (void)nt_game_spawn_rads(game, al->x, al->y, 5u);
                {
                    NtGameCorpse *cp = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
                    if (cp) {
                        memset(cp, 0, sizeof(*cp));
                        cp->x = al->x; cp->y = al->y;
                        cp->name = "AllyDead";
                        cp->frame_count = 6u;
                        cp->active = 1u;
                    }
                }
                al->active = 0u;
                continue;
            }
        }
        for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j) {
            const NtGameEnemy *en = &game->enemy_storage[j];
            const NtEntity *ee;
            float d2;
            if (!game->enemy_used[j] || !en->active || en->dead) continue;
            ee = nt_entity_get_const(&game->entities, en->entity);
            if (!ee) continue;
            d2 = (ee->x - al->x) * (ee->x - al->x) + (ee->y - al->y) * (ee->y - al->y);
            if (d2 < best_d2) { best_d2 = d2; target = ee; }
        }
        {
            const float gx = target ? target->x : player->x;
            const float gy = target ? target->y : player->y;
            const float dx = gx - al->x, dy = gy - al->y;
            const float d = hypotf(dx, dy);
            if (d > 28.0f) {
                const float mx = (dx / d) * 2.2f, my = (dy / d) * 2.2f;
                if (!blocked(game, al->x + mx, al->y)) { al->x += mx; al->moving = 1u; }
                if (!blocked(game, al->x, al->y + my)) { al->y += my; al->moving = 1u; }
            }
            if (target) al->gun_angle = atan2f(-(target->y - al->y), target->x - al->x) * 180.0f / NT_PI;
            else if (d > 4.0f) al->gun_angle = atan2f(-dy, dx) * 180.0f / NT_PI;
        }
        if (al->fire_cd > 0u) {
            --al->fire_cd;
        } else if (target) {
            void *slot = NULL;
            NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
            NtGameProjectile *pr = (NtGameProjectile *)slot;
            if (ph.index != UINT16_MAX && pr) {
                const float ang = al->gun_angle + rng_range(&game->rng, -10.0f, 10.0f);
                const float rad = ang * NT_PI / 180.0f;
                memset(pr, 0, sizeof(*pr));
                pr->x = al->x; pr->y = al->y;
                pr->vx = cosf(rad) * 6.0f; /* Ally/Alarm_1.gml:16: speed=6, spread=+-10 */
                pr->vy = -sinf(rad) * 6.0f;
                pr->angle_degrees = ang;
                pr->damage = 3.0f; /* AllyBullet/Create_0.gml:5 */
                pr->knockback = 1.0f;
                pr->special_kind = 24u; /* AllyBullet (non-explosive!) */
                pr->lifetime_ticks = 60u;
            }
            /* Rebel Throne Butt (Ally/Create_0.gml:7, Alarm_1.gml): allies fire twice as fast! */
            al->fire_cd = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 4u : 8u;
        }
    }
    /* 3. Rogue Portal Strike (PortalStrike/Alarm_0.gml:1-35: 5 sequential explosions, CAN hurt Rogue!) */
    for (i = 0; i < NT_GAME_STRIKE_CAPACITY; ++i) {
        NtGameStrike *st = &game->strikes[i];
        if (!st->active || st->aiming) continue;
        if (st->timer > 0u) {
            --st->timer;
            continue;
        }
        nt_game_spawn_explosion_typed(game, st->x, st->y, NT_EXPLO_ROGUE_STRIKE);
        /* Rogue Ultra A: Super Portal Strike: wider blast! */
        if (nt_game_has_ultra(game, NT_RACE_ROGUE, 1u)) {
            nt_game_spawn_explosion_typed(game, st->x + 14.0f, st->y, NT_EXPLO_ROGUE_STRIKE);
            nt_game_spawn_explosion_typed(game, st->x - 14.0f, st->y, NT_EXPLO_ROGUE_STRIKE);
        }
        --st->remaining;
        if (st->remaining == 0u) {
            st->active = 0u;
        } else {
            const float rad = st->dir_deg * NT_PI / 180.0f;
            st->x += cosf(rad) * 28.0f;
            st->y -= sinf(rad) * 28.0f;
            st->timer = 3u;
        }
    }
    /* 4. HorrorBullet (special_kind==25) destroys hostile typ==1 projectiles on contact */
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *hb;
        if (!game->projectile_used[i]) continue;
        hb = &game->projectile_storage[i];
        if (hb->hostile || hb->special_kind != 25u) continue;
        for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
            const NtGameProjectile *ep;
            if (!game->projectile_used[j]) continue;
            ep = &game->projectile_storage[j];
            if (!ep->hostile || ep->area_effect) continue;
            if (hypotf(ep->x - hb->x, ep->y - hb->y) <= 12.0f)
                nt_game_destroy_projectile(game, j);
        }
    }
}

void nt_game_step(NtGame *game, NtGameInput input)
{
    if (!game) return;
    if (game->mutation_screen_active || game->crown_screen_active) return; /* Paused while choosing mutation/crown. */
    ++game->run_ticks;
    /* ProtoStatue/Step_0.gml: absorb nearby rads when opened (hp < 70% max_hp) -> charged at rad > 24! */
    if (game->proto_statue_active && game->proto_statue_opened) {
        size_t ri;
        if (game->proto_statue_charged) game->proto_statue_anim += 0.4f;
        for (ri = 0u; ri < NT_GAME_RAD_CAPACITY; ++ri) {
            NtGameRad *rd = &game->rad_storage[ri];
            if (!game->rad_used[ri] || !rd->active) continue;
            if (hypotf(rd->x - game->proto_statue_x, rd->y - game->proto_statue_y) <= 64.0f) {
                const uint16_t val = rd->value ? (uint16_t)rd->value : 1u;
                NtHandle rh = { (uint16_t)ri, game->rad_generations[ri] };
                rd->active = 0u;
                (void)nt_pool_release(&game->rad_pool, rh);
                game->proto_statue_rad = (uint16_t)(game->proto_statue_rad + val);
                if (game->proto_statue_rad > 24u && !game->proto_statue_charged) {
                    game->proto_statue_charged = 1u;
                    game->proto_statue_hp = (int16_t)(game->proto_statue_hp / 2);
                    if (game->proto_statue_hp < 1) game->proto_statue_hp = 1;
                    (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
                        game->proto_statue_x - 24.0f, game->proto_statue_y, false);
                    (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
                        game->proto_statue_x + 24.0f, game->proto_statue_y, false);
                }
            }
        }
    }
    service_maggot_bursts(game);
    service_hostile_projectiles(game);
    update_corpses(game);
    update_rads(game);
    if (game->level_up_fx_ticks > 0u) --game->level_up_fx_ticks;
    game->input = input;
    {
        const NtEntity *player = nt_game_player(game);
        /* Chicken Hard to Kill (Player/Step_0.gml:232-286): do NOT trigger game_over while headless! */
        const bool chicken_headless = game->players[0].active && game->players[0].headless != 0u;
        if (player && player->hp <= 0 && !chicken_headless) {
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
    update_bosses(game);
    rebuild_enemy_grid(game);
    resolve_enemy_player_contacts(game);
    update_projectiles(game);
    service_enemy_queue(game);
    service_pending_pickup(game);
    update_portal(game);
    update_drop_pickups(game);
    update_ability_entities(game);
    update_decor(game);
    if (game->weapon_recoil > 0.0f) {
        game->weapon_recoil -= 1.0f; /* Player/Draw_0.gml:138, timescale 1 per logic tick. */
        if (game->weapon_recoil < 0.0f) game->weapon_recoil = 0.0f;
    } else if (game->weapon_recoil < 0.0f) {
        game->weapon_recoil += 1.0f;
        if (game->weapon_recoil > 0.0f) game->weapon_recoil = 0.0f;
    }
    try_fire(game);
    update_weapon_bursts(game);
    if (game->reload_frames) {
        /* Y.V. (+20% reload speed, Player/Step_0.gml:472-473) + Stress (:482) */
        NtPlayerState *ps = &game->players[0];
        float rate = (ps->active && ps->reload_scale > 0.0f) ? ps->reload_scale : 1.0f;
        unsigned dec;
        if (nt_game_has_mutation(game, NT_MUT_STRESS)) {
            const NtEntity *pl = nt_game_player(game);
            if (pl && game->player_max_hp > 0.0f && (float)pl->hp < game->player_max_hp) {
                const float missing = (game->player_max_hp - (float)pl->hp) / game->player_max_hp;
                if (missing >= 0.45f) rate += 1.0f;
            }
        }
        ps->reload_accum += rate;
        dec = (unsigned)floorf(ps->reload_accum);
        ps->reload_accum -= (float)dec;
        if (dec > 0u)
            game->reload_frames = game->reload_frames > dec ? (uint16_t)(game->reload_frames - dec) : 0u;
    }
    if (game->secondary_reload_frames) {
        NtPlayerState *ps = &game->players[0];
        float rate = (ps->active && ps->reload_scale > 0.0f) ? ps->reload_scale : 1.0f;
        unsigned dec;
        ps->secondary_reload_accum += rate;
        dec = (unsigned)floorf(ps->secondary_reload_accum);
        ps->secondary_reload_accum -= (float)dec;
        if (dec > 0u)
            game->secondary_reload_frames = game->secondary_reload_frames > dec ?
                (uint16_t)(game->secondary_reload_frames - dec) : 0u;
    }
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
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i) {
        const NtGameRad *r = &game->rad_storage[i];
        if (!game->rad_used[i] || !r->active || !r->visible) continue;
        draw(user, r->value >= 10u ? NT_GAME_DRAW_BIG_RAD : NT_GAME_DRAW_RAD,
            r->value >= 10u ? "BigRad" : "Rad", NT_GAME_STATE_IDLE,
            r->x, r->y, r->angle_degrees, r->image_index);
    }
    if (game->level_up_fx_ticks > 0u) {
        const NtEntity *pl = nt_game_player(game);
        if (pl) draw(user, NT_GAME_DRAW_LEVEL_UP, "LevelUp", NT_GAME_STATE_IDLE,
            pl->x, pl->y, 0.0f, (float)(32u - game->level_up_fx_ticks) * 0.5f);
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
    /* Hito 10 Etapa C: Bosses and Van are ALWAYS drawn regardless of distance (never culled). */
    for (i = 0; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *bs = &game->boss_storage[i];
        const NtBossData *bd;
        if (!game->boss_used[i] || !bs->active) continue;
        bd = nt_boss_by_id(bs->boss_id);
        if (!bd) continue;
        /* Pass anim_slot directly in state + facing in angle; draw boss weapon for Big Bandit / Lil' Hunter! */
        draw(user, NT_GAME_DRAW_BOSS, bd->gml_name, (NtGameDrawState)bs->anim_slot,
            bs->x, bs->y + bs->z, bs->facing_right ? 0.0f : 180.0f, bs->image_index);
        if (!bs->dead && (bs->boss_id == NT_BOSS_BANDIT || bs->boss_id == NT_BOSS_LIL_HUNTER)) {
            draw(user, NT_GAME_DRAW_BOSS_GUN, bd->gml_name, NT_GAME_STATE_IDLE,
                bs->x, bs->y + bs->z, bs->aim_deg, bs->facing_right ? 1.0f : -1.0f);
        }
    }
    if (game->cuz_active) {
        draw(user, NT_GAME_DRAW_YUNG_CUZ, game->cuz_crying ? "CuzCry" : "CuzIdle",
            game->cuz_crying ? NT_GAME_STATE_HURT : NT_GAME_STATE_IDLE,
            game->cuz_x, game->cuz_y, 0.0f, game->cuz_anim);
    }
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
            if (p->bolt) kind = NT_GAME_DRAW_BOLT;
            else if (p->special_kind == 1u) kind = NT_GAME_DRAW_JOCK_ROCKET;
            else if (p->special_kind == 7u || p->special_kind == 8u) kind = NT_GAME_DRAW_TRAP_FIRE;
            else if (p->grenade || p->special_kind == 2u || p->special_kind == 3u ||
                     p->special_kind == 4u || p->special_kind == 11u || p->special_kind == 12u)
                kind = NT_GAME_DRAW_GRENADE;
            else if (p->plasma || p->special_kind == 9u || p->special_kind == 10u)
                kind = NT_GAME_DRAW_PLASMA;
            else if (p->slash)
                kind = (p->weapon_id == 13u || p->weapon_id == 27u || p->weapon_id == 107u) ?
                    NT_GAME_DRAW_HEAVY_SLASH : NT_GAME_DRAW_SLASH;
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
                else if (hk == 26u) kind = NT_GAME_DRAW_BIGDOG_MISSILE;
                else if (hk == 27u) kind = NT_GAME_DRAW_BOSS_BLUE_FIRE;
                else if (hk == 28u) kind = NT_GAME_DRAW_ENEMY_BULLET2;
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
                const float draw_ang = (fabsf(p->vx) > 0.001f || fabsf(p->vy) > 0.001f) ?
                    atan2f(-p->vy, p->vx) * 180.0f / NT_PI : p->angle_degrees;
                if (!p->hostile && p->special_kind == 24u) {
                    draw(user, NT_GAME_DRAW_ALLY_BULLET, "AllyBullet",
                        NT_GAME_STATE_IDLE, p->x, p->y, draw_ang, (float)p->age_frames * 0.4f);
                } else if (!p->hostile && p->special_kind == 25u) {
                    draw(user, NT_GAME_DRAW_HORROR_BULLET, "HorrorBullet",
                        NT_GAME_STATE_IDLE, p->x, p->y, draw_ang, (float)p->age_frames * 0.4f);
                } else if (!p->hostile && p->visual_kind == 0u && !p->fading &&
                    p->proj_sprite_id > 0u && p->proj_sprite_id <= NT_PROJ_SPRITE_COUNT) {
                    float pimg = p->age_frames > 0u ? 1.0f : 0.0f;
                    if (p->slash) pimg = (float)p->age_frames * 0.4f;
                    else if (p->special_kind == 7u || p->special_kind == 8u) pimg = (float)p->age_frames * 0.25f;
                    else if (p->plasma || p->special_kind == 9u || p->special_kind == 10u) pimg = (float)(p->age_frames / 2u);
                    draw(user, NT_GAME_DRAW_PLAYER_PROJ,
                        nt_proj_sprite_names[p->proj_sprite_id - 1u],
                        NT_GAME_STATE_IDLE, p->x, p->y, draw_ang, pimg);
                } else {
                    draw(user, kind, NULL,
                        p->fading ? NT_GAME_STATE_FADE : NT_GAME_STATE_IDLE,
                        p->x, p->y,
                        p->fading ? p->fade_progress : draw_ang,
                        img);
                }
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
        else if (shell->bullet_hit == 3u || shell->bullet_hit == 4u || shell->bullet_hit == 11u || shell->bullet_hit == 30u || shell->bullet_hit == 33u)
            continue; /* Drawn in foreground explosions pass AFTER all sprites and corpses! */
        else if (shell->bullet_hit == 31u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ROBOT_EAT, "RobotEat", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 32u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_MONEY_FX, "Money", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 34u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_ALLY_DAMAGE, "AllyDamage", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 6u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_CHEST_FX_OPEN, "FXChestOpen", NT_GAME_STATE_FIRE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 7u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_REVIVE_CIRCLE, "ReviveCircle", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if ((shell->bullet_hit == 23u || shell->bullet_hit == 24u) && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_RAD_EAT, shell->bullet_hit == 24u ? "BigRadEat" : "RadEat",
                nt_game_has_mutation(game, NT_MUT_PLUTONIUM_HUNGER) ? NT_GAME_STATE_FIRE : NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.5f);
        else if (shell->bullet_hit == 25u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_SMALL_EXPLOSION, "SmallExplosion", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 26u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_GREEN_EXPLOSION, "GreenExplosion", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 27u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_MEAT_EXPLOSION, "MeatExplosion", NT_GAME_STATE_IDLE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 28u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_BLOOD_STREAK, "BloodStreak", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 29u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_PLAYER_LIGHTNING_BEAM, "PlayerLightning",
                (NtGameDrawState)(shell->life_frames - shell->age_frames),
                shell->x, shell->y, shell->rotation, shell->vx);
        else if (shell->bullet_hit == 22u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_PLAYER_LASER_BEAM, "PlayerLaser",
                (NtGameDrawState)(shell->life_frames - shell->age_frames),
                shell->x, shell->y, shell->rotation, shell->vx);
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
        else if (shell->bullet_hit == 16u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_SMOKE, "Smoke", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 17u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_BOLT_TRAIL, "BoltTrail", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 18u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_PLASMA_TRAIL, "PlasmaTrail", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 19u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_DUST, "Dust", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 20u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_MELEE_HIT_WALL, "MeleeHitWall", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 21u && shell->life_frames && shell->age_frames < shell->life_frames)
            draw(user, NT_GAME_DRAW_DEFLECT, "Deflect", NT_GAME_STATE_IDLE,
                shell->x, shell->y, shell->rotation, (float)shell->age_frames * 0.4f);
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
                w ? w->sprite_symbol : "sprRevolver",
                p->has_ammo ? NT_GAME_STATE_FIRE : NT_GAME_STATE_IDLE,
                p->x, p->y, p->angle, p->image_index);
            continue;
        }
        if (p->type == NT_PICKUP_ROGUE_AMMO) {
            if (p->active && p->visible) draw(user, NT_GAME_DRAW_ROGUE_AMMO, "RogueAmmo",
                NT_GAME_STATE_IDLE, p->x, p->y, 0.0f, p->image_index);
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
        else if (shell->bullet_hit == 30u)
            draw(user, NT_GAME_DRAW_PLASMA_IMPACT, "PlasmaImpact", NT_GAME_STATE_FIRE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
        else if (shell->bullet_hit == 33u)
            draw(user, NT_GAME_DRAW_ROGUE_EXPLOSION, "RogueExplosion", NT_GAME_STATE_FIRE,
                shell->x, shell->y, 0.0f, (float)shell->age_frames * 0.4f);
    }
    /* Hito 8 Etapa D: Crystal Shield & Eyes MindPower overlays on active player */
    if (player && game->players[0].active) {
        const NtPlayerState *ps = &game->players[0];
        if (ps->shield_active || ps->shield_disappearing > 0u) {
            draw(user, NT_GAME_DRAW_CRYSTAL_SHIELD,
                ps->shield_disappearing > 0u ? "ShieldDisappear" : "Shield",
                ps->shield_disappearing > 0u ? NT_GAME_STATE_FADE : NT_GAME_STATE_IDLE,
                player->x, player->y - 2.0f, 0.0f,
                ps->shield_disappearing > 0u ? (float)(8u - ps->shield_disappearing) * 0.6f : ps->shield_time * 0.2f);
        }
        if (ps->telekinesis_active) {
            draw(user, NT_GAME_DRAW_MIND_POWER, "MindPower", NT_GAME_STATE_IDLE,
                player->x, player->y, 0.0f, (float)game->player_image_index);
        }
    }
    /* Hito 8 Etapa E: Plant Snare, Rebel Allies, and Rogue Portal Strike telegraph */
    for (i = 0; i < NT_GAME_SNARE_CAPACITY; ++i) {
        const NtGameSnare *sn = &game->snares[i];
        if (!sn->active) continue;
        draw(user, sn->bloomed ? NT_GAME_DRAW_TANGLE : NT_GAME_DRAW_TANGLE_SEED,
            sn->bloomed ? "Tangle" : "TangleSeed", NT_GAME_STATE_IDLE,
            sn->x, sn->y, 0.0f, sn->image_index);
    }
    for (i = 0; i < NT_GAME_ALLY_CAPACITY; ++i) {
        const NtGameAlly *al = &game->allies[i];
        NtGameDrawState ast;
        if (!al->active) continue;
        ast = al->appear_ticks > 0u ? NT_GAME_STATE_TELL :
            (al->hurt_ticks > 0u ? NT_GAME_STATE_HURT :
            (al->moving ? NT_GAME_STATE_WALK : NT_GAME_STATE_IDLE));
        draw(user, NT_GAME_DRAW_ALLY, "Ally", ast, al->x, al->y, al->gun_angle, al->image_index);
        if (al->appear_ticks == 0u)
            draw(user, NT_GAME_DRAW_ALLY_GUN, "AllyGun", NT_GAME_STATE_IDLE, al->x, al->y, al->gun_angle, 0.0f);
    }
    for (i = 0; i < NT_GAME_STRIKE_CAPACITY; ++i) {
        const NtGameStrike *st = &game->strikes[i];
        if (!st->active || !st->aiming) continue; /* PortalStrike/Other_10.gml:5: visible=false on launch */
        draw(user, NT_GAME_DRAW_ROGUE_STRIKE, "RogueStrike", NT_GAME_STATE_IDLE,
            st->x, st->y, st->dir_deg, st->anim_index);
    }
    /* GML's portal is a foreground transition object; draw after every world entity. */
    if (game->portal_active) {
        const char *exit_name = (game->current_area_id == 106) ? "PopoPortal" :
            ((game->secret_portal_area == 100 || game->current_area_id == 100) ? "ProtoPortal" : "Portal");
        draw(user, NT_GAME_DRAW_PORTAL, exit_name,
            game->portal_player_hidden ? NT_GAME_STATE_FADE :
                (game->portal_spawn_ticks ? NT_GAME_STATE_FIRE : NT_GAME_STATE_IDLE),
            game->portal_x, game->portal_y,
            game->portal_player_hidden ?
                (float)(25u - game->portal_disappear_ticks) * 0.4f :
                (game->portal_spawn_ticks ?
                    (float)(8u - game->portal_spawn_ticks) * 0.4f :
                    fmodf((float)game->portal_animation_ticks * 0.4f, 5.0f)), 0.0f);
    }
    /* Also draw any non-exit visible portals in portal_pool (ProtoPortal, BigPortal, VanSpawn, etc.). */
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        const NtGamePortal *p = &game->portal_storage[i];
        const NtPortalDef *def;
        NtGameDrawState pstate;
        if (!game->portal_used[i] || !p->active) continue;
        if (p->kind == NT_PORTAL_CLEAR ||
            p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD) continue;
        def = nt_portal_def_get(p->kind);
        if (!def) continue;
        pstate = (p->state == NT_PORTAL_STATE_SPAWNING) ? NT_GAME_STATE_FIRE :
                 (p->state == NT_PORTAL_STATE_DISAPPEARING) ? NT_GAME_STATE_FADE :
                 NT_GAME_STATE_IDLE;
        draw(user, NT_GAME_DRAW_PORTAL, def->name, pstate, p->x, p->y, p->image_index, 0.0f);
    }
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

/* =========================================================================
 * Secret-Route 1:1 Structures (ProtoStatue, PizzaEntrance, CarVenus, IceFlower, Vault)
 * ========================================================================= */
static void kill_all_enemies_for_secret_portal(NtGame *game)
{
    size_t ei;
    if (!game) return;
    for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
        NtGameEnemy *en = &game->enemy_storage[ei];
        if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
        (void)nt_game_damage_enemy(game, en->entity, 9999.0f, 0.0f, 0.0f);
    }
}

bool nt_game_damage_proto_statue(NtGame *game, float x, float y, float radius, float damage)
{
    if (!game || !game->proto_statue_active || damage <= 0.0f) return false;
    if (hypotf(game->proto_statue_x - x, game->proto_statue_y - y) > radius + 16.0f) return false;
    game->proto_statue_hp = (int16_t)(game->proto_statue_hp - (int16_t)ceilf(damage));
    if (!game->proto_statue_opened && game->proto_statue_hp > 0 &&
        (float)game->proto_statue_hp < (float)game->proto_statue_max_hp * 0.7f) {
        /* ProtoStatue/Step_0.gml:14-21: switches to sprPStat2Idle + spawns 2 IDPDSpawn! */
        game->proto_statue_opened = 1u;
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
            game->proto_statue_x - 20.0f, game->proto_statue_y, false);
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
            game->proto_statue_x + 20.0f, game->proto_statue_y, false);
    }
    if (game->proto_statue_hp <= 0) {
        const float px = game->proto_statue_x, py = game->proto_statue_y;
        game->proto_statue_active = 0u;
        if (game->proto_statue_rad > 24u || game->proto_statue_charged) {
            /* ProtoStatue/Destroy_0.gml:14-23: green ProtoPortal -> 100 Vault! */
            game->secret_portal_area = 100;
            (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, px, py, false);
            game->portal_active = true;
            game->portal_x = px;
            game->portal_y = py;
        } else if (game->proto_statue_rad > 0u) {
            (void)nt_game_spawn_rads(game, px, py, game->proto_statue_rad);
        }
    }
    return true;
}

bool nt_game_trigger_pizza_grate(NtGame *game, float x, float y, float radius)
{
    size_t bi;
    if (!game || !game->pizza_grate_active || game->pizza_grate_open) return false;
    if (hypotf(game->pizza_grate_x - x, game->pizza_grate_y - y) > radius + 16.0f) return false;
    /* PizzaEntrance/Collision_Explosion.gml:1: blocked if FrogQueen is alive! */
    for (bi = 0u; bi < NT_GAME_BOSS_CAPACITY; ++bi) {
        if (game->boss_used[bi] && game->boss_storage[bi].active && !game->boss_storage[bi].dead &&
            game->boss_storage[bi].boss_id == NT_BOSS_FROG_QUEEN)
            return false;
    }
    game->pizza_grate_open = 1u;
    kill_all_enemies_for_secret_portal(game);
    game->secret_portal_area = 102;
    (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, game->pizza_grate_x, game->pizza_grate_y, false);
    game->portal_active = true;
    game->portal_x = game->pizza_grate_x;
    game->portal_y = game->pizza_grate_y;
    return true;
}

bool nt_game_repair_venus_car(NtGame *game, float x, float y, float radius)
{
    if (!game || !game->venus_car_active || game->venus_car_repaired) return false;
    if (hypotf(game->venus_car_x - x, game->venus_car_y - y) > radius + 18.0f) return false;
    /* CarVenus/Collision_Shank.gml:7-8: repairs into CarVenusFixed (sprVenusCarFix -> sprVenusCarFixed) */
    game->venus_car_repaired = 1u;
    game->venus_car_anim = 0.0f;
    return true;
}

bool nt_game_interact_secret_prop(NtGame *game)
{
    const NtEntity *pl;
    if (!game) return false;
    pl = nt_game_player(game);
    if (!pl) return false;
    /* 1. Repaired CarVenusFixed in 3-1 -> kills all enemies & opens portal to 103 Y.V.'s Mansion! */
    if (game->venus_car_active && game->venus_car_repaired &&
        hypotf(pl->x - game->venus_car_x, pl->y - game->venus_car_y) <= 44.0f) {
        game->venus_car_active = 0u;
        kill_all_enemies_for_secret_portal(game);
        game->secret_portal_area = 103;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, game->venus_car_x, game->venus_car_y, false);
        game->portal_active = true;
        game->portal_x = game->venus_car_x;
        game->portal_y = game->venus_car_y;
        return true;
    }
    /* 2. IceFlower in 5-1 (with Last Wish): feed 4 times -> kills all enemies, removes Last Wish, +1 skillpoint, opens 105 Jungle! */
    if (game->ice_flower_active &&
        hypotf(pl->x - game->ice_flower_x, pl->y - game->ice_flower_y) <= 44.0f) {
        NtEntity *pl_m = nt_entity_get(&game->entities, game->player);
        ++game->ice_flower_feed;
        if (pl_m && pl_m->hp > 1 && !game->debug_run_godmode) --pl_m->hp;
        if (game->ice_flower_feed >= 4u) {
            const float fx = game->ice_flower_x, fy = game->ice_flower_y;
            game->ice_flower_active = 0u;
            kill_all_enemies_for_secret_portal(game);
            nt_game_trigger_secret_event(game, NT_SEVENT_ICE_FLOWER, fx, fy);
        }
        return true;
    }
    /* 3. Vault CrownPickup in 100: 1st visit (crown_visits == 0) -> NO CrownGuardians; 2nd+ -> awakens 2 CrownGuardians! */
    if (game->vault_pickup_active &&
        hypotf(pl->x - game->vault_pickup_x, pl->y - game->vault_pickup_y) <= 44.0f) {
        const float vx = game->vault_pickup_x, vy = game->vault_pickup_y;
        game->vault_pickup_active = 0u;
        ++game->crown_points;
        game->primary_cursed = 0u;
        game->secondary_cursed = 0u;
        if (game->crown_visits >= 1u) {
            (void)nt_game_spawn_enemy(game, "CrownGuardian", vx - 40.0f, vy, nt_rng_next(&game->rng));
            (void)nt_game_spawn_enemy(game, "CrownGuardian", vx + 40.0f, vy, nt_rng_next(&game->rng));
        } else {
            /* 1st Vault visit: no guardians, green ProtoPortal opens immediately! */
            (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, vx, vy, false);
            game->portal_active = true;
            game->portal_x = vx;
            game->portal_y = vy;
        }
        return true;
    }
    return false;
}

void nt_game_on_throne_generator_destroyed(NtGame *game)
{
    size_t i;
    if (!game) return;
    ++game->throne_generators_broken;
    if (game->throne_generators_broken >= 4u) {
        for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
            NtGameBoss *b = &game->boss_storage[i];
            if (game->boss_used[i] && b->active && !b->dead && b->boss_id == NT_BOSS_NOTHING) {
                b->hp = b->hp > 2 ? (b->hp / 2) : 1; /* BigGenerator/Destroy_0.gml: halves Throne HP! */
            }
        }
    }
}

/* =========================================================================
 * Revisión 7 Etapa B: Boss Room Debug Controls & HUD Indicator (<= 320 px)
 * ========================================================================= */
void nt_game_debug_boss_toggle_freeze(NtGame *game)
{
    if (!game) return;
    game->debug_boss_frozen = (uint8_t)(!game->debug_boss_frozen);
}

void nt_game_debug_boss_force_attack(NtGame *game, uint8_t attack_slot)
{
    size_t i;
    if (!game) return;
    game->debug_boss_forced_attack = (uint8_t)(attack_slot % 4u);
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        NtGameBoss *b = &game->boss_storage[i];
        if (!game->boss_used[i] || !b->active || b->dead) continue;
        b->attack_mode = (uint8_t)(1u + (attack_slot % 3u));
        b->alarm1 = 1u;
        b->sleeping = 0u;
    }
}

void nt_game_debug_boss_toggle_hitboxes(NtGame *game)
{
    if (!game) return;
    game->debug_boss_show_hitboxes = (uint8_t)(!game->debug_boss_show_hitboxes);
}

size_t nt_game_format_boss_debug_hud(const NtGame *game, bool english, char *out, size_t out_size)
{
    const NtGameBoss *b;
    const NtBossData *bd;
    int w;
    if (!game || !out || !out_size) return 0u;
    b = nt_game_active_boss(game);
    bd = b ? nt_boss_by_id(b->boss_id) : NULL;
    if (!b || !bd) {
        w = snprintf(out, out_size, "%s", english ? "BOSS: NONE" : "JEFE: NINGUNO");
        return w > 0 ? (size_t)w : 0u;
    }
    w = snprintf(out, out_size, "%s P%u A1:%u PRJ:%u %s",
        english ? bd->name_en : bd->name_es,
        (unsigned)b->phase,
        (unsigned)b->alarm1,
        (unsigned)nt_game_live_projectiles(game),
        game->debug_boss_frozen ? (english ? "[FRZ]" : "[CONG]") : "");
    return w > 0 ? (size_t)w : 0u;
}

/* =========================================================================
 * Prioridad A Etapas B-D: Crowns, Golden Weapons, Enhanced Death Screen
 * ========================================================================= */
bool nt_game_has_crown(const NtGame *game, uint8_t crown_id)
{
    if (!game || crown_id < (uint8_t)NT_CROWN_DEATH || crown_id >= (uint8_t)NT_CROWN_COUNT) return false;
    return game->players[0].active && game->players[0].crown_id == crown_id;
}

void nt_game_set_crown(NtGame *game, uint8_t player_index, uint8_t crown_id)
{
    NtPlayerState *ps;
    NtEntity *pl;
    uint8_t old_crown;
    if (!game || player_index >= NT_MAX_PLAYERS || crown_id >= (uint8_t)NT_CROWN_COUNT) return;
    ps = &game->players[player_index];
    pl = nt_entity_get(&game->entities, game->player);
    old_crown = ps->crown_id;
    if (old_crown == crown_id) return;
    /* scrCrownApplyEquipEffect (scrCrowns.gml:97-125): unequip old Death -> restore +1 max_hp */
    if (old_crown == NT_CROWN_DEATH) {
        ++ps->max_hp;
        game->player_max_hp += 1.0f;
    }
    ps->crown_id = crown_id;
    if (crown_id == NT_CROWN_DEATH) {
        if (ps->max_hp > 1u) --ps->max_hp;
        if (game->player_max_hp > 1.0f) game->player_max_hp -= 1.0f;
        if (pl && pl->hp > (int16_t)game->player_max_hp) {
            pl->hp = (int16_t)game->player_max_hp;
            if (pl->hp < 1) pl->hp = 1;
            game->player_last_hp = (float)pl->hp;
        }
    } else if (crown_id == NT_CROWN_DESTINY && !ps->destiny_used) {
        ps->destiny_used = 1u;
        ++game->skillpoints;
    }
}

bool nt_game_begin_crown_screen(NtGame *game, uint32_t loops)
{
    uint8_t id, cnt = 0u;
    if (!game) return false;
    game->crown_offer_count = 0u;
    for (id = (uint8_t)NT_CROWN_DEATH; id < (uint8_t)NT_CROWN_COUNT && cnt < 12u; ++id) {
        if (nt_crown_is_available_for_loop(id, loops)) {
            game->crown_offers[cnt++] = id;
        }
    }
    game->crown_offer_count = cnt;
    game->crown_screen_active = cnt > 0u ? 1u : 0u;
    return game->crown_screen_active != 0u;
}

bool nt_game_select_crown_offer(NtGame *game, uint8_t offer_index)
{
    if (!game || !game->crown_screen_active || offer_index >= game->crown_offer_count) return false;
    nt_game_set_crown(game, 0u, game->crown_offers[offer_index]);
    if (game->crown_points > 0u) --game->crown_points;
    game->crown_screen_active = 0u;
    game->crown_offer_count = 0u;
    return true;
}

bool nt_weapon_is_gold(uint16_t weapon_id)
{
    const NtWeaponData *w = nt_weapon_by_id(weapon_id);
    return w != NULL && w->is_golden != 0u;
}

uint16_t nt_game_decide_wep_gold(NtGame *game, uint32_t loops)
{
    /* 1:1 scripts/scrDecideWepGold/scrDecideWepGold.gml:1-25 */
    static const uint16_t l0_pool[6] = { 40u, 41u, 42u, 43u, 44u, 45u };
    static const uint16_t l1_pool[6] = { 98u, 99u, 100u, 101u, 102u, 103u };
    static const uint16_t hard_pool[8] = { 98u, 99u, 100u, 101u, 102u, 103u, 122u, 123u };
    const uint16_t *pool = (game && game->hardmode) ? hard_pool : ((loops > 0u) ? l1_pool : l0_pool);
    const uint32_t pool_n = (game && game->hardmode) ? 8u : 6u;
    const NtWeaponData *cur;
    unsigned tries;
    if (!game) return l0_pool[0];
    cur = current_weapon(game);
    for (tries = 0u; tries < 24u; ++tries) {
        const uint16_t cand = pool[nt_rng_bounded(&game->rng, pool_n)];
        if (game->player_race_id == NT_RACE_STEROIDS) return cand;
        if ((!cur || cur->id != cand) && game->secondary_weapon_id != cand) return cand;
    }
    return pool[0];
}

void nt_game_set_death_cause(NtGame *game, const char *cause)
{
    if (!game || !cause || !cause[0]) return;
    snprintf(game->death_cause, sizeof(game->death_cause), "%.31s", cause);
}

void nt_game_record_waypoint(NtGame *game, int16_t area_id, uint8_t subarea, uint8_t loops)
{
    if (!game || game->waypoint_count >= 64u) return;
    game->waypoint_area[game->waypoint_count] = area_id;
    game->waypoint_subarea[game->waypoint_count] = subarea;
    game->waypoint_loops[game->waypoint_count] = loops;
    ++game->waypoint_count;
}

size_t nt_game_format_death_summary(const NtGame *game, bool english, char *out, size_t out_size)
{
    const char *cause;
    const NtCrownData *cr;
    int w;
    if (!game || !out || !out_size) return 0u;
    cause = game->death_cause[0] ? game->death_cause : (english ? "UNKNOWN" : "DESCONOCIDO");
    cr = nt_crown_by_id(game->players[0].crown_id);
    w = snprintf(out, out_size, "%s %s | K:%lu LV:%u %s",
        english ? "BY:" : "POR:",
        cause,
        (unsigned long)game->enemies_killed,
        (unsigned)game->level,
        (cr && cr->id >= NT_CROWN_DEATH) ? (english ? cr->name_en : cr->name_es) : "");
    return w > 0 ? (size_t)w : 0u;
}

void nt_game_set_hardmode(NtGame *game, bool enabled)
{
    if (!game) return;
    game->hardmode = enabled ? 1u : 0u;
    if (enabled && game->want_boss_loops == 0u) {
        game->want_boss_loops = 1u; /* GameCont/Create_0.gml:84-86: Hardmode starts at Loop 1! */
    }
}

bool nt_game_is_hardmode(const NtGame *game)
{
    return game != NULL && game->hardmode != 0u;
}
