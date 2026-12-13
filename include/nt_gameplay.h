#ifndef NT_GAMEPLAY_H
#define NT_GAMEPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "nt_entity.h"
#include "nt_pool.h"
#include "nt_rng.h"
#include "nt_weapon_data.h"
#include "nt_enemy_data.h"

/* These capacities are platform budgets, not values copied from game data. */
#define NT_GAME_PROJECTILE_CAPACITY 128u
#define NT_GAME_DECOR_CAPACITY 32u
#define NT_GAME_PICKUP_CAPACITY 16u
#define NT_GAME_OPENED_CHEST_CAPACITY 16u
#define NT_GAME_ENEMY_CAPACITY 64u
#define NT_GAME_CORPSE_CAPACITY 32u
#define NT_GAME_INITIAL_ENEMY_CAPACITY 64u
#define NT_GAME_SPAWN_QUEUE_CAPACITY 512u
#define NT_GAME_GRID_MAX_CELLS (64u * 128u)
#define NT_GAME_PENDING_PICKUP_CAPACITY 576u
#define NT_GAME_PENDING_PROJECTILE_CAPACITY 256u
#define NT_DEBUG_PICKUPS_WITH_B 1 /* Weapons only; GML Ammo/HP/Chests are proximity pickups. */
#define NT_GAME_TILE_SIZE 32u
#define NT_GAME_DEBUG_CELL_W 16u
#define NT_GAME_DEBUG_CELL_H 12u
#define NT_BULLET2_FRICTION 0.6f /* objects/Bullet2/Create_0.gml:2 */
#define NT_GAME_ENTITY_TYPE_PLAYER 10u
#define NT_GAME_ENTITY_TYPE_MAGGOT 11u
#define NT_SPAWN_FLAG_NO_KILL_CREDIT 0x0001u
#define NT_SPAWN_FLAG_MAGGOT_BURST 0x0002u
#define NT_SPAWN_FLAG_PROP 0x0004u

typedef enum NtGameDrawKind {
    NT_GAME_DRAW_PLAYER = 1,
    NT_GAME_DRAW_BULLET = 2,
    NT_GAME_DRAW_PELLET = 3,
    NT_GAME_DRAW_SHELL = 4,
    NT_GAME_DRAW_PICKUP = 5,
    NT_GAME_DRAW_ENEMY = 6,
    NT_GAME_DRAW_CORPSE = 7,
    NT_GAME_DRAW_ENEMY_BULLET1 = 8,
    NT_GAME_DRAW_ENEMY_BULLET2 = 9,
    NT_GAME_DRAW_ENEMY_BULLET4 = 10,
    NT_GAME_DRAW_FIRED_MAGGOT = 11, NT_GAME_DRAW_PORTAL = 12,
    NT_GAME_DRAW_BULLET_HIT = 13, NT_GAME_DRAW_PICKUP_FADE = 14,
    NT_GAME_DRAW_DEBUG_DUMMY = 15, NT_GAME_DRAW_ENEMY_WEAPON = 16,
    NT_GAME_DRAW_ENEMY_SIGHT = 17, NT_GAME_DRAW_ENEMY_EXPLOSION = 18,
    NT_GAME_DRAW_ENEMY_SLASH = 19, NT_GAME_DRAW_FLOOR_EXPLOSION = 20,
    NT_GAME_DRAW_BOLT = 21, NT_GAME_DRAW_GRENADE = 22,
    NT_GAME_DRAW_PLASMA = 23, NT_GAME_DRAW_SLASH = 24,
    NT_GAME_DRAW_HEAVY_SLASH = 25, NT_GAME_DRAW_PLASMA_IMPACT = 26,
    NT_GAME_DRAW_CHEST = 27, NT_GAME_DRAW_CHEST_OPEN = 28,
    NT_GAME_DRAW_CHEST_FX_OPEN = 29,
    NT_GAME_DRAW_ENEMY_BULLET3 = 30,
    NT_GAME_DRAW_IDPD_BULLET = 31,
    NT_GAME_DRAW_POPO_SLUG = 32,
    NT_GAME_DRAW_POPO_PLASMA = 33,
    NT_GAME_DRAW_JOCK_ROCKET = 34,
    NT_GAME_DRAW_FIREBALL = 35,
    NT_GAME_DRAW_GUARDIAN_BULLET = 36,
    NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET = 37,
    NT_GAME_DRAW_ENEMY_LASER = 38,
    NT_GAME_DRAW_CAR_THROW = 39,
    NT_GAME_DRAW_POPO_SLASH = 40,
    NT_GAME_DRAW_POPO_SHIELD = 41,
    NT_GAME_DRAW_ELITE_SHIELD = 42,
    NT_GAME_DRAW_POPO_NADE = 43,
    NT_GAME_DRAW_REVIVE_CIRCLE = 44,
    NT_GAME_DRAW_ENEMY_LASER_BEAM = 45,
    NT_GAME_DRAW_ENEMY_LIGHTNING = 46,
    NT_GAME_DRAW_RAVEN_FLIGHT = 47,
    NT_GAME_DRAW_TOXIC_GAS = 48,
    NT_GAME_DRAW_POPO_EXPLOSION = 49,
    NT_GAME_DRAW_IDPD_PORTAL = 50,
    NT_GAME_DRAW_ENEMY_FLAK = 51,
    NT_GAME_DRAW_BIG_GUARDIAN_BULLET = 52,
    NT_GAME_DRAW_INSPECTOR_CONTROL = 53,
    NT_GAME_DRAW_TRAP_FIRE = 54,
    NT_GAME_DRAW_POPO_ROCKET = 55,
    NT_GAME_DRAW_GOLD_ROCKET = 56,
    NT_GAME_DRAW_RED_CAR_THROW = 57
} NtGameDrawKind;

typedef enum NtGameDrawState { NT_GAME_STATE_IDLE, NT_GAME_STATE_WALK,
    NT_GAME_STATE_HURT, NT_GAME_STATE_DEAD, NT_GAME_STATE_FIRE,
    NT_GAME_STATE_FADE, NT_GAME_STATE_TELL } NtGameDrawState;

typedef struct NtGameInput {
    float move_x, move_y;
    float aim_degrees;
    bool aim_valid;
    bool fire_pressed, fire_held, change_weapon;
} NtGameInput;

typedef struct NtGameProjectile {
    float x, y, vx, vy, damage, knockback, wallbounce, fade_progress, visual_scale;
    float friction, effect_radius;
    uint64_t hit_targets;
    uint16_t weapon_id, age_frames;
    uint16_t lifetime_ticks;
    uint8_t ammo_type, bouncing, fading, hostile, grenade, bolt, plasma, stuck;
    uint8_t area_effect, plasma_impact, slash, visual_kind;
} NtGameProjectile;

typedef struct NtGameShell {
    float x, y, vx, vy;
    float rotation;
    uint16_t age_frames, life_frames;
    uint8_t bullet_hit;
} NtGameShell;

typedef enum NtPickupType {
    NT_PICKUP_WEAPON = 1,
    NT_PICKUP_AMMO = 2,
    NT_PICKUP_HEALTH = 3,
    NT_PICKUP_WEAPON_CHEST = 4,
    NT_PICKUP_AMMO_CHEST = 5,
    NT_PICKUP_HEALTH_CHEST = 6,
    NT_PICKUP_MIMIC_CHEST = 7,
    NT_PICKUP_BIG_WEAPON_CHEST = 8,
    NT_PICKUP_CURSED_CHEST = 9,
    NT_PICKUP_CURSED_BIG_CHEST = 10,
    NT_PICKUP_AMMO_CHEST_MYSTERY = 11,
    NT_PICKUP_GIANT_WEAPON_CHEST = 12
} NtPickupType;

typedef struct NtGamePickup {
    float x, y;
    float vx, vy, angle, rotspeed;
    float interaction_radius;
    float image_index;
    uint16_t weapon_id;
    uint16_t lifetime_ticks, blink_ticks;
    uint16_t mimic_ticks;
    uint8_t type, active, ammo_type;
    uint8_t visible;
    uint8_t opened;
    uint8_t has_ammo;
    uint8_t cursed;
    int16_t amount;
} NtGamePickup;

typedef struct NtGameOpenedChest {
    float x, y, image_index;
    uint16_t frame_count;
    uint8_t type, active;
} NtGameOpenedChest;

typedef struct NtGameEnemy {
    NtEntityHandle entity;
    const NtEnemyData *source;
    float max_hp, melee_damage, mask_left, mask_right, mask_top, mask_bottom;
    float knockback_x, knockback_y, wander_angle, gun_angle, weapon_angle_offset, speed;
    float flight_z, target_x, target_y, body_angle;
    uint16_t alarm_ticks, alarm2_ticks, hurt_ticks, walk_ticks;
    uint16_t melee_cooldown_ticks;
    float image_index;
    uint16_t ammo;
    uint32_t drop_seed;
    int8_t facing, weapon_flip;
    uint8_t active, dead, moving, can_melee, fire_ticks, rage, aiming, cull_state;
    uint8_t animation_state, flight_phase, roll_ticks;
    uint8_t give_kill;
    uint8_t is_prop;
    uint8_t variant;
} NtGameEnemy;

typedef struct NtGameCorpse {
    float x, y, vx, vy, image_index;
    const char *name;
    uint16_t frame_count;
    uint8_t active, animation_done;
} NtGameCorpse;
typedef struct NtGameEnemySpawn { const char *name; float x, y; uint32_t seed; uint16_t flags; } NtGameEnemySpawn;
typedef struct NtGamePendingMaggotBurst { float x, y; uint32_t seed; uint8_t ticks, active; } NtGamePendingMaggotBurst;
typedef struct NtGamePendingProjectile { float x, y, angle, speed, damage; uint8_t kind; } NtGamePendingProjectile;
#define NT_GAME_PERSISTENT_WEP_CAPACITY 8u
typedef struct NtPersistentWep { uint16_t weapon_id; uint8_t has_ammo, cursed; } NtPersistentWep;

typedef void (*NtGameWallDestroyFn)(void *user, float x, float y, float radius);
typedef bool (*NtGameSubCheckFn)(void *user, int sx, int sy);
typedef float (*NtGameFrictionFn)(void *user, float x, float y);

typedef struct NtGame {
    NtEntityWorld entities;
    NtEntityHandle player;
    NtPool projectile_pool;
    NtGameProjectile projectile_storage[NT_GAME_PROJECTILE_CAPACITY];
    uint16_t projectile_generations[NT_GAME_PROJECTILE_CAPACITY];
    uint8_t projectile_used[NT_GAME_PROJECTILE_CAPACITY];
    NtRing decor_ring;
    NtGameShell decor_storage[NT_GAME_DECOR_CAPACITY];
    NtPool pickup_pool;
    NtGamePickup pickup_storage[NT_GAME_PICKUP_CAPACITY];
    uint16_t pickup_generations[NT_GAME_PICKUP_CAPACITY];
    uint8_t pickup_used[NT_GAME_PICKUP_CAPACITY];
    NtGamePickup pending_pickup_storage[NT_GAME_PENDING_PICKUP_CAPACITY];
    size_t pending_pickup_head, pending_pickup_count;
    NtGameOpenedChest opened_chests[NT_GAME_OPENED_CHEST_CAPACITY];
    size_t opened_chest_count;
    NtPersistentWep persistent_weps[NT_GAME_PERSISTENT_WEP_CAPACITY];
    uint8_t persistent_wep_count;
    NtPool enemy_pool;
    NtGameEnemy enemy_storage[NT_GAME_ENEMY_CAPACITY];
    uint16_t enemy_generations[NT_GAME_ENEMY_CAPACITY];
    uint8_t enemy_used[NT_GAME_ENEMY_CAPACITY];
    int16_t enemy_grid_heads[NT_GAME_GRID_MAX_CELLS];
    int16_t enemy_grid_next[NT_GAME_ENEMY_CAPACITY];
    NtRing corpse_ring;
    NtGameCorpse corpse_storage[NT_GAME_CORPSE_CAPACITY];
    NtGameEnemySpawn initial_enemy_spawns[NT_GAME_INITIAL_ENEMY_CAPACITY];
    size_t initial_enemy_spawn_count;
    NtGamePendingMaggotBurst pending_maggot_bursts[NT_GAME_SPAWN_QUEUE_CAPACITY];
    NtGamePendingProjectile pending_hostile_projectiles[NT_GAME_PENDING_PROJECTILE_CAPACITY];
    size_t pending_hostile_projectile_head, pending_hostile_projectile_count;
    NtSpawnQueue enemy_spawn_queue;
    NtSpawnRequest enemy_spawn_storage[NT_GAME_SPAWN_QUEUE_CAPACITY];
    bool servicing_enemy_queue;
    uint32_t enemy_spawn_failures;
    uint16_t enemy_stress_spawn_count;
    uint8_t current_subarea;
    uint16_t nochest, noradch, same_weapons_for, level_hard;
    uint16_t last_weapon_sig_a, last_weapon_sig_b;
    float portal_x, portal_y;
    float portal_candidate_x, portal_candidate_y;
    uint16_t portal_spawn_ticks, portal_entry_ticks, portal_disappear_ticks;
    uint16_t portal_animation_ticks;
    float portal_entry_rotation;
    uint16_t portal_candidate_delay;
    uint8_t portal_candidate_corpse_index;
    uint16_t portal_terrain_tiles_destroyed;
    bool portal_active, portal_entering, portal_transition_ready;
    bool portal_candidate_valid, portal_player_hidden, portal_sucking;
    float player_max_hp, player_last_hp, level_start_x, level_start_y;
    int8_t player_melee_flip;
    uint16_t player_invulnerability_ticks;
    uint16_t player_death_animation_ticks;
    uint32_t player_deaths, level_restarts;
    uint32_t enemies_killed;
    bool clearing_enemies;
    bool restarting_level;
    bool game_over;
    const uint8_t *tiles;
    uint8_t terrain_storage[NT_GAME_GRID_MAX_CELLS];
    uint16_t map_width, map_height;
    float aim_degrees, weapon_recoil;
    float player_image_index;
    uint8_t player_animation_state;
    uint8_t player_race_id;
    uint8_t debug_map_active;
    uint8_t debug_run_godmode; /* Debug run: full normal world with invulnerability + infinite ammo */
    float debug_dummy_x, debug_dummy_y;
    const char *debug_enemy_name;
    uint8_t debug_tiles[NT_GAME_DEBUG_CELL_W * NT_GAME_DEBUG_CELL_H];
    uint16_t ammo[6], reload_frames, secondary_reload_frames;
    uint16_t secondary_weapon_id;
    uint8_t primary_cursed, secondary_cursed;
    size_t weapon_index;
    NtRng rng;
    NtGameInput input;
    uint32_t shots_fired, shots_blocked_by_pool;
    uint32_t pickups_collected, pickups_cleared_on_level;
    uint32_t projectiles_destroyed_wall, projectiles_destroyed_outside;
    uint32_t projectiles_destroyed_lifetime, projectiles_cleared_on_level;
    NtGameWallDestroyFn world_on_wall_destroy;
    NtGameSubCheckFn world_is_walkable;
    NtGameSubCheckFn world_is_wall;
    NtGameFrictionFn world_floor_friction;
    void *world_cb_user;
} NtGame;

typedef void (*NtGameDrawFn)(void *user, NtGameDrawKind kind,
    const char *name, NtGameDrawState state, float x, float y, float angle,
    float image_index);

void nt_game_init(NtGame *game, uint32_t seed);
void nt_game_set_world_callbacks(NtGame *game,
    NtGameWallDestroyFn on_wall_destroy,
    NtGameSubCheckFn is_walkable, NtGameSubCheckFn is_wall, void *user);
void nt_game_set_floor_friction_cb(NtGame *game, NtGameFrictionFn cb);
void nt_game_destroy_projectile(NtGame *game, size_t index);
void nt_game_spawn_explosion(NtGame *game, float x, float y,
    float radius, float damage, uint8_t kind);
void nt_game_spawn_trap_fire(NtGame *game, float x, float y, float angle_degrees);
bool nt_game_debug_props_room_start(NtGame *game, uint32_t seed);
bool nt_game_try_snowbot_pickup_car(NtGame *game, float car_x, float car_y, float radius, bool is_red_car);
void nt_game_set_character(NtGame *game, uint8_t race_id);
void nt_game_reseed(NtGame *game, uint32_t seed);
void nt_game_set_level(NtGame *game, const uint8_t *tiles,
    uint16_t width, uint16_t height, uint16_t start_x, uint16_t start_y);
void nt_game_on_level_advance(NtGame *game, uint16_t next_area_id, uint16_t next_subarea);
typedef struct NtDebugCellStatus {
    const char *enemy_name;
    const char *state_name;
    uint16_t alarm1_ticks;
    uint16_t alarm2_ticks;
    uint16_t hostile_projectiles;
    int16_t hp;
    int16_t max_hp;
    uint8_t active;
} NtDebugCellStatus;

bool nt_game_debug_cell_start(NtGame *game, const char *enemy_name,
    uint32_t seed);
bool nt_game_debug_cell_status(const NtGame *game, NtDebugCellStatus *out);
size_t nt_game_format_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size);
void nt_game_clear_transients(NtGame *game);
size_t nt_game_spawn_test_weapons(NtGame *game, const uint8_t *candidate_flags,
    size_t candidate_count, uint16_t start_x, uint16_t start_y);
size_t nt_game_spawn_level_chests(NtGame *game, const uint8_t *candidate_flags,
    size_t candidate_count, uint16_t area_id, uint16_t subarea,
    uint16_t max_subarea, uint16_t loops, uint32_t seed);
bool nt_game_add_pickup(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount);
bool nt_game_spawn_enemy_drop(NtGame *game, const char *enemy_name,
    float x, float y, uint32_t seed);
bool nt_game_pickup_nearest(NtGame *game);
bool nt_game_spawn_maggot(NtGame *game, float x, float y, uint32_t seed);
bool nt_game_spawn_enemy(NtGame *game, const char *name, float x, float y,
    uint32_t seed);
bool nt_game_damage_enemy(NtGame *game, NtEntityHandle enemy, float damage,
    float knockback, float direction_degrees);
size_t nt_game_live_enemies(const NtGame *game);
uint32_t nt_game_logical_enemies(const NtGame *game);
size_t nt_game_queued_enemies(const NtGame *game);
bool nt_game_spawn_area1_population(NtGame *game, const uint8_t *candidate_flags,
    size_t candidate_count, uint16_t width, uint16_t subarea, uint16_t loops,
    uint32_t seed);
bool nt_game_spawn_area_population(NtGame *game, const uint8_t *candidate_flags,
    size_t candidate_count, uint16_t width, int16_t area_id, uint16_t subarea,
    uint16_t max_subarea, uint16_t loops, uint32_t seed);
size_t nt_game_memory_footprint_bytes(void);
size_t nt_game_spawn_stress(NtGame *game, size_t count, uint32_t seed);
size_t nt_game_spawn_stress_area(NtGame *game, int16_t area_id, size_t count, uint32_t seed);
void nt_game_set_portal_destination(NtGame *game, float x, float y);
bool nt_game_damage_player(NtGame *game, float damage, float knockback_direction);
void nt_game_step(NtGame *game, NtGameInput input);
const NtEntity *nt_game_player(const NtGame *game);
const NtWeaponData *nt_game_current_weapon(const NtGame *game);
const NtWeaponData *nt_game_secondary_weapon(const NtGame *game);
size_t nt_game_live_projectiles(const NtGame *game);
size_t nt_game_live_projectiles_outside_level(const NtGame *game);
void nt_game_draw(const NtGame *game, NtGameDrawFn draw, void *user);

#endif
