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
#include "nt_portal_data.h"
#include "nt_mutation_data.h"
#include "nt_boss_data.h"
#include "nt_secret_data.h"
#include "nt_crown_data.h"

/* These capacities are platform budgets, derived from GML worst-case analysis (Hito 6 Etapa A). */
#define NT_MAX_PLAYERS 2u /* Fixed at 2 for Hito 12; active_player_count = 1 in Hito 8. */
#define NT_GAME_BOSS_CAPACITY 8u
#define NT_GAME_ALLY_CAPACITY 16u
#define NT_GAME_SNARE_CAPACITY 4u
#define NT_GAME_STRIKE_CAPACITY 4u
#define NT_GAME_PROJECTILE_CAPACITY 256u
#define NT_GAME_PORTAL_CAPACITY 8u
#define NT_GAME_RAD_CAPACITY 128u
#define NT_GAME_MUTATION_OFFER_MAX 5u /* LevCont/Create_0.gml:71-75: 4 base + 1 Horror */
#define NT_GAME_DECOR_CAPACITY 96u
#define NT_GAME_PICKUP_CAPACITY 40u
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
    NT_GAME_DRAW_RED_CAR_THROW = 57,
    NT_GAME_DRAW_SMOKE = 58,
    NT_GAME_DRAW_BOLT_TRAIL = 59,
    NT_GAME_DRAW_PLASMA_TRAIL = 60,
    NT_GAME_DRAW_DUST = 61,
    NT_GAME_DRAW_MELEE_HIT_WALL = 62,
    NT_GAME_DRAW_DEFLECT = 63,
    NT_GAME_DRAW_PLAYER_PROJ = 64,
    NT_GAME_DRAW_PLAYER_LASER_BEAM = 65,
    NT_GAME_DRAW_RAD = 66,
    NT_GAME_DRAW_BIG_RAD = 67,
    NT_GAME_DRAW_RAD_EAT = 68,
    NT_GAME_DRAW_LEVEL_UP = 69,
    NT_GAME_DRAW_SMALL_EXPLOSION = 70,
    NT_GAME_DRAW_GREEN_EXPLOSION = 71,
    NT_GAME_DRAW_MEAT_EXPLOSION = 72,
    NT_GAME_DRAW_BLOOD_STREAK = 73,
    NT_GAME_DRAW_PLAYER_LIGHTNING_BEAM = 74,
    NT_GAME_DRAW_CRYSTAL_SHIELD = 75,
    NT_GAME_DRAW_MIND_POWER = 76,
    NT_GAME_DRAW_ROBOT_EAT = 77,
    NT_GAME_DRAW_MONEY_FX = 78,
    NT_GAME_DRAW_ROGUE_CHEST = 79,
    NT_GAME_DRAW_ROGUE_AMMO = 80,
    NT_GAME_DRAW_ROGUE_EXPLOSION = 81,
    NT_GAME_DRAW_TANGLE_SEED = 82,
    NT_GAME_DRAW_TANGLE = 83,
    NT_GAME_DRAW_ALLY = 84,
    NT_GAME_DRAW_ALLY_BULLET = 85,
    NT_GAME_DRAW_HORROR_BULLET = 86,
    NT_GAME_DRAW_ROGUE_STRIKE = 87,
    NT_GAME_DRAW_ALLY_GUN = 88,
    NT_GAME_DRAW_ALLY_DAMAGE = 89,
    NT_GAME_DRAW_BOSS = 90,
    NT_GAME_DRAW_BOSS_GUN = 91,
    NT_GAME_DRAW_BOSS_BLUE_FIRE = 92,
    NT_GAME_DRAW_BIGDOG_MISSILE = 93,
    NT_GAME_DRAW_YUNG_CUZ = 94
} NtGameDrawKind;

typedef enum NtExplosionKind {
    NT_EXPLO_NORMAL = 0,       /* Explosion (mskExplosion 48x48, r=24, dmg=5, walls, scorch) */
    NT_EXPLO_SMALL  = 1,       /* SmallExplosion (mskSmallExplosion 24x24, r=12, dmg=5, walls, NO scorch) */
    NT_EXPLO_GREEN  = 2,       /* GreenExplosion (mskExplosion 48x48, r=24, dmg=12, walls, scorch) */
    NT_EXPLO_POPO   = 3,       /* PopoExplosion (mskPopoExplo 48x48, r=24, dmg=8, walls, NO scorch, clears proj) */
    NT_EXPLO_MEAT   = 4,       /* MeatExplosion (sprMeatExplosion 32x32, r=16, dmg=4, NO walls, NO scorch, clears enemy proj) */
    NT_EXPLO_PLASMA = 5,       /* PlasmaImpact (mskPlasmaImpact 24x24, r=12, dmg=10, NO walls, NO scorch) */
    NT_EXPLO_ROGUE_BLAST = 6,  /* Rogue Blast Armor (r=24, dmg=8, walls, NO scorch, hurts_player=0!) */
    NT_EXPLO_ROGUE_STRIKE = 7, /* Rogue Portal Strike (team_none: r=24, dmg=8, walls, NO scorch, hurts_player=1!) */
    NT_EXPLO_COUNT  = 8
} NtExplosionKind;

typedef struct NtExplosionSpec {
    uint8_t kind;
    float radius;
    float damage;
    float knockback;
    uint8_t life_frames;
    uint8_t decor_kind;
    uint8_t destroys_walls;
    uint8_t leaves_scorch;
    uint8_t hurts_player;
    uint8_t clears_enemy_proj;
} NtExplosionSpec;

extern const NtExplosionSpec nt_explosion_data[NT_EXPLO_COUNT];

typedef enum NtGameDrawState { NT_GAME_STATE_IDLE, NT_GAME_STATE_WALK,
    NT_GAME_STATE_HURT, NT_GAME_STATE_DEAD, NT_GAME_STATE_FIRE,
    NT_GAME_STATE_FADE, NT_GAME_STATE_TELL } NtGameDrawState;

typedef enum NtAbilityState {
    NT_ABILITY_READY = 0,
    NT_ABILITY_ACTIVE = 1,
    NT_ABILITY_COOLDOWN = 2,
    NT_ABILITY_EMPTY = 3
} NtAbilityState;

typedef struct NtPlayerState {
    uint8_t active;
    uint8_t race_id;
    uint8_t crown_id;
    uint8_t destiny_used;
    uint8_t max_hp;
    float max_speed;
    float accuracy;
    float reload_scale;
    uint16_t starter_weapon_id;
    uint16_t starter_bwep_id;
    uint8_t ability_state;
    uint8_t ability_is_hold;
    uint16_t ability_timer;
    uint32_t ability_uses;
    uint8_t roll_ticks;
    float roll_dir_x, roll_dir_y, roll_angle;
    uint8_t shield_active;
    uint8_t shield_disappearing;
    float shield_time;
    float reload_accum;
    float secondary_reload_accum;
    uint8_t telekinesis_active;
    uint16_t bleed_ticks;
    uint8_t headloses;
    uint8_t headless;
    uint8_t unarmed; /* Chicken after throwing only weapon (scrPowers.gml:238) */
    uint8_t rogue_ammo;
    uint8_t rogue_ammo_max;
    uint16_t horrornorad_ticks;
    uint16_t horror_beam_ticks;
    uint16_t gun_warrant_ticks; /* Fish Ultra B: Gun Warrant 7s (210 ticks) infinite ammo */
    /* Revision 5 hooks: Throne Butt & Ultra skill per player. */
    uint8_t throne_butt_hook;
    uint8_t ultra_id_hook;
    /* Hito 9 (adapted): per-player deterministic Auto-Aim (0..100%, default 0% OFF). */
    uint8_t autoaim_percent;
    uint8_t autoaim_has_target;
    uint8_t autoaim_debug_overlay;
    NtEntityHandle autoaim_target;
    float autoaim_target_x;
    float autoaim_target_y;
    float autoaim_cone_half_deg;
} NtPlayerState;

typedef struct NtGameInput {
    float move_x, move_y;
    float aim_degrees;
    bool aim_valid;
    bool fire_pressed, fire_held, change_weapon;
    bool ability_pressed, ability_held;
} NtGameInput;

typedef struct NtGameProjectile {
    float x, y, vx, vy, angle_degrees, damage, knockback, wallbounce, fade_progress, visual_scale;
    float friction, effect_radius;
    uint64_t hit_targets;
    uint16_t weapon_id, age_frames;
    uint16_t lifetime_ticks;
    uint8_t ammo_type, bouncing, fading, hostile, grenade, bolt, plasma, stuck;
    uint8_t area_effect, plasma_impact, slash, visual_kind;
    uint8_t bouncer, flak, special_kind, proj_sprite_id;
} NtGameProjectile;

typedef struct NtGameShell {
    float x, y, vx, vy;
    float rotation;
    uint16_t age_frames, life_frames;
    uint8_t bullet_hit;
} NtGameShell;

typedef struct NtGameRad {
    float x, y, vx, vy, image_index, angle_degrees;
    uint16_t alarm_ticks;
    uint8_t value, blink, visible, active;
} NtGameRad;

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
    NT_PICKUP_GIANT_WEAPON_CHEST = 12,
    NT_PICKUP_GOLD_CHEST = 13,
    NT_PICKUP_ROGUE_CHEST = 14,
    NT_PICKUP_ROGUE_AMMO = 15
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
    uint8_t thrown; /* Chicken Throw Weapon (WepPickup/Step_0.gml:10-36) */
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
    uint16_t extra_raddrop; /* HorrorBullet/Collision_hitme.gml:9: raddrop++ per rad beam hit! */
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
#define NT_GAME_BURST_CAPACITY 4u
typedef struct NtGameBurst { uint16_t weapon_id; uint8_t remaining, interval, timer, active; } NtGameBurst;

typedef struct NtGamePortal {
    NtHandle slot;
    NtPortalKind kind;
    NtPortalState state;
    float x, y;
    float image_index;
    uint16_t state_ticks;
    uint16_t lifetime_ticks;
    uint8_t active;
    uint8_t shock_done;
} NtGamePortal;

typedef void (*NtGameWallDestroyFn)(void *user, float x, float y, float radius, bool leave_scorch);
typedef bool (*NtGameSubCheckFn)(void *user, int sx, int sy);
typedef float (*NtGameFrictionFn)(void *user, float x, float y);

#define NT_GAME_PLAYER_FX_CAPACITY 6u
typedef enum NtPlayerFxKind {
    NT_PFX_NONE = 0,
    NT_PFX_STRONG_SPIRIT_REFILL = 1,
    NT_PFX_HAMMERHEAD = 2,
    NT_PFX_GAMMA_GUTS = 3,
    NT_PFX_BLOODLUST = 4,
    NT_PFX_SHARP_TEETH = 5,
    NT_PFX_RECYCLE_GLAND = 6,
    NT_PFX_LUCKY_SHOT = 7,
    NT_PFX_RABBIT_PAW = 8,
    NT_PFX_IMPACT_WRISTS = 9
} NtPlayerFxKind;

typedef struct NtPlayerFx {
    uint8_t kind;
    uint8_t follow_player;
    float x, y;
    float frame;
    uint8_t max_frames;
} NtPlayerFx;

typedef struct NtGameAlly {
    float x, y, vx, vy, image_index, gun_angle;
    int16_t hp, max_hp;
    uint16_t appear_ticks, fire_cd, decay_ticks;
    uint8_t active, moving, hurt_ticks;
} NtGameAlly;

typedef struct NtGameSnare {
    float x, y, vx, vy, image_index;
    uint8_t bloomed, active, owner_player;
} NtGameSnare;

typedef struct NtGameStrike {
    float x, y, dir_deg, anim_index;
    uint8_t remaining, timer, active, aiming;
} NtGameStrike;

typedef struct NtGameBoss {
    uint8_t boss_id;
    uint8_t active;
    uint8_t dead;
    uint8_t phase;
    uint8_t intro_done;
    uint8_t facing_right;
    uint8_t shot;
    uint8_t chargewait;
    uint8_t bounces;
    uint8_t sleeping;    /* BecomeScrapBoss: 1=sleeping (30 HP), 2=intro waking, 0=awake */
    uint8_t anim_slot;   /* 0=idle,1=walk,2=hurt,3=dead,4=fire,5=sp1,6=sp2,7=sp3,8=sleep_hurt */
    uint8_t spawns_left; /* LilHunter IDPD summons (6) / HyperCrystal orbit flag */
    int8_t charge;
    int8_t turn;
    uint16_t ammo;
    uint16_t walk_ticks;
    uint16_t sleep_timer;
    uint16_t fire_ticks;
    int32_t hp;
    int32_t max_hp;
    float x;
    float y;
    float vx;
    float vy;
    float z;          /* Vertical altitude offset (LilHunterFly <= 0) */
    float aim_deg;
    float move_dir;
    float image_index;
    float hit_radius;
    uint16_t alarm0;
    uint16_t alarm1;
    uint16_t alarm2;
    uint16_t alarm3;
    uint16_t alarm4;
    uint16_t alarm5;
    uint16_t hurt_ticks;
    uint16_t dead_ticks;
    uint16_t fastspin;
    uint8_t orbit_count;
    uint8_t attack_mode;
    uint8_t shots_fired;
    uint8_t is_main;
    float orbit_dist;
    float orbit_want_dist;
    NtEntityHandle orbit_children[5];
    uint32_t loops;
} NtGameBoss;

typedef unsigned (*NtGameExplodePropsFn)(void *user, float cx, float cy,
    float hw, float hh, void (*on_ex)(void *ctx, float x, float y), void *ctx);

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
    NtPool portal_pool;
    NtGamePortal portal_storage[NT_GAME_PORTAL_CAPACITY];
    uint16_t portal_generations[NT_GAME_PORTAL_CAPACITY];
    uint8_t portal_used[NT_GAME_PORTAL_CAPACITY];
    NtPool rad_pool;
    NtGameRad rad_storage[NT_GAME_RAD_CAPACITY];
    uint16_t rad_generations[NT_GAME_RAD_CAPACITY];
    uint8_t rad_used[NT_GAME_RAD_CAPACITY];
    uint32_t rad, max_rad;
    uint32_t rads_spawned_enemy, rads_spawned_chest, rads_spawned_prop, rads_collected_total;
    uint8_t level, skillpoints, ultrapoints, heavyheart_count, patience_pending;
    uint8_t debug_rad_source_cursor, trajectory_test_active;
    uint8_t hammerhead_charges, strong_spirit_ready, strong_spirit_can_refill, bloodlust_kills;
    float strong_spirit_anim, strong_spirit_index, hammerhead_hold;
    NtPlayerFx player_fx[NT_GAME_PLAYER_FX_CAPACITY];
    uint16_t level_up_fx_ticks;
    NtRng mutation_rng;
    uint8_t mutations[NT_MUTATION_COUNT + 1u];
    uint8_t mutation_order[NT_MUTATION_COUNT];
    uint8_t mutation_order_count;
    uint8_t mutation_screen_active;
    uint8_t ultra_screen_active;
    uint8_t mutation_offers[NT_GAME_MUTATION_OFFER_MAX];
    uint8_t mutation_offer_count;
    int16_t current_area_id;
    NtGamePickup pending_pickup_storage[NT_GAME_PENDING_PICKUP_CAPACITY];
    size_t pending_pickup_head, pending_pickup_count;
    NtGameOpenedChest opened_chests[NT_GAME_OPENED_CHEST_CAPACITY];
    size_t opened_chest_count;
    NtPersistentWep persistent_weps[NT_GAME_PERSISTENT_WEP_CAPACITY];
    uint8_t persistent_wep_count;
    NtGameBurst weapon_bursts[NT_GAME_BURST_CAPACITY];
    NtPool enemy_pool;
    NtGameEnemy enemy_storage[NT_GAME_ENEMY_CAPACITY];
    uint16_t enemy_generations[NT_GAME_ENEMY_CAPACITY];
    uint8_t enemy_used[NT_GAME_ENEMY_CAPACITY];
    NtPool boss_pool;
    NtGameBoss boss_storage[NT_GAME_BOSS_CAPACITY];
    uint16_t boss_generations[NT_GAME_BOSS_CAPACITY];
    uint8_t boss_used[NT_GAME_BOSS_CAPACITY];
    uint8_t debug_boss_id;
    uint8_t debug_boss_room_active;
    uint8_t throne_active; /* 1 once Nothing (Throne I) activates in 7-3 -> BigGenerators become destructible */
    int16_t last_area_id;
    int16_t secret_portal_area; /* 100..106 when a secret entry portal is active */
    uint8_t last_subarea;
    uint8_t gocrib;
    uint8_t fromcrib;
    uint8_t can_oasis;
    uint8_t van_can_board;
    uint8_t van_boarded;
    uint8_t cuz_active;
    uint8_t cuz_crying;
    float cuz_x;
    float cuz_y;
    float cuz_anim;
    uint8_t debug_event_kind;
    uint8_t debug_event_triggered;
    uint8_t debug_event_room_active;
    /* Revisión 7 Etapa B: Boss Room debug tools */
    uint8_t debug_boss_frozen;
    uint8_t debug_boss_show_hitboxes;
    uint8_t debug_boss_forced_attack;
    /* Hito 11 / Secret Route 1:1 live structure states */
    uint8_t proto_statue_active, proto_statue_opened, proto_statue_charged;
    float proto_statue_x, proto_statue_y, proto_statue_anim;
    int16_t proto_statue_hp, proto_statue_max_hp;
    uint16_t proto_statue_rad;
    uint8_t pizza_grate_active, pizza_grate_open;
    float pizza_grate_x, pizza_grate_y;
    uint8_t venus_car_active, venus_car_repaired;
    float venus_car_x, venus_car_y, venus_car_anim;
    uint8_t ice_flower_active, ice_flower_feed;
    float ice_flower_x, ice_flower_y;
    uint8_t crown_visits, vault_pickup_active, throne_generators_broken;
    float vault_pickup_x, vault_pickup_y;
    /* Prioridad A Etapas B-D: Crowns + Death Screen roadmap/cause */
    uint8_t crown_screen_active, crown_offer_count, crown_points;
    uint8_t crown_offers[12];
    uint8_t hardmode, want_van_remaining;
    int16_t waypoint_area[64];
    uint8_t waypoint_subarea[64];
    uint8_t waypoint_loops[64];
    uint8_t waypoint_count;
    uint32_t run_ticks;
    char death_cause[32];
    uint8_t want_boss_active;
    uint8_t want_boss_count;
    uint8_t want_van_active;
    uint16_t want_boss_initial_enemies;
    uint16_t want_boss_timer;
    uint32_t want_boss_loops;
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
    uint8_t active_player_count;
    NtPlayerState players[NT_MAX_PLAYERS];
    NtGameAlly allies[NT_GAME_ALLY_CAPACITY];
    NtGameSnare snares[NT_GAME_SNARE_CAPACITY];
    NtGameStrike strikes[NT_GAME_STRIKE_CAPACITY];
    uint8_t debug_map_active;
    uint8_t debug_weapon_class; /* 0..4 weapon rooms (5 Desert rooms) */
    uint8_t debug_run_godmode; /* Debug run: full normal world with invulnerability + infinite ammo */
    uint8_t debug_show_explo_overlay; /* Optional damage+wall explosion radius overlay in Weapon Room */
    uint16_t debug_last_shot_proj, debug_last_shot_life, debug_last_shot_children, debug_last_ammo_gained;
    float debug_last_shot_speed;
    float debug_last_explo_x, debug_last_explo_y, debug_last_explo_dmg_rad, debug_last_explo_wall_rad;
    uint16_t debug_last_explo_ticks;
    uint8_t portal_shock_pending;
    float portal_shock_x, portal_shock_y;
    uint8_t explo_prop_pending;
    float explo_prop_x, explo_prop_y, explo_prop_rad, explo_prop_dmg;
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
    NtGameExplodePropsFn world_explode_dead_props;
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
void nt_game_set_explode_props_cb(NtGame *game, NtGameExplodePropsFn cb);
void nt_game_destroy_projectile(NtGame *game, size_t index);
void nt_game_spawn_explosion(NtGame *game, float x, float y,
    float radius, float damage, uint8_t kind);
void nt_game_spawn_explosion_typed(NtGame *game, float x, float y,
    NtExplosionKind kind);
bool nt_game_trigger_projectile_impact(NtGame *game, size_t slot);
void nt_game_spawn_trap_fire(NtGame *game, float x, float y, float angle_degrees);
bool nt_game_debug_props_room_start(NtGame *game, uint32_t seed);
bool nt_game_debug_weapon_room_start(NtGame *game, uint8_t ammo_class, uint32_t seed);
size_t nt_game_format_weapon_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size);
const NtPlayerState *nt_game_player_state(const NtGame *game, uint8_t player_index);
uint16_t nt_game_ammo_pickup_amount(const NtGame *game, uint8_t ammo_type);
size_t nt_game_format_ability_hud(const NtGame *game, bool english,
    char *out, size_t out_size);
uint16_t nt_game_decide_weapon(NtGame *game, int extra, bool curse);
void nt_game_cycle_arsenal_weapon(NtGame *game, int delta);
size_t nt_game_spawn_rads(NtGame *game, float x, float y, uint16_t amount);
size_t nt_game_spawn_rads_ex(NtGame *game, float x, float y, uint16_t amount,
    float src_vx, float src_vy, bool is_prop, bool is_radchest, uint8_t source_kind);
void nt_game_add_rads(NtGame *game, uint32_t amount);
uint8_t nt_game_exp_bar_frame(const NtGame *game);
bool nt_game_begin_mutation_screen(NtGame *game);
bool nt_game_select_mutation_offer(NtGame *game, uint8_t offer_index);
bool nt_game_has_ultra(const NtGame *game, uint8_t race_id, uint8_t ultra_num);
bool nt_game_begin_ultra_screen(NtGame *game);
bool nt_game_select_ultra_offer(NtGame *game, uint8_t offer_index);
bool nt_game_has_mutation(const NtGame *game, uint8_t mut_id);
bool nt_game_apply_mutation_direct(NtGame *game, uint8_t mut_id);
bool nt_game_debug_toggle_mutation(NtGame *game, uint8_t mut_id);
bool nt_game_debug_remove_last_mutation(NtGame *game);
bool nt_game_debug_set_ultra(NtGame *game, uint8_t ultra_id);
bool nt_game_debug_spawn_rad_source(NtGame *game, uint8_t kind);
void nt_game_setup_trajectory_test_scene(NtGame *game);
size_t nt_game_format_rad_debug_hud(const NtGame *game, bool english,
    char *line1, size_t cap1, char *line2, size_t cap2);
void nt_game_set_autoaim_percent(NtGame *game, uint8_t player_index, uint8_t percent);
float nt_game_compute_autoaim(NtGame *game, uint8_t player_index, float raw_aim_deg, bool has_manual_aim);
size_t nt_game_format_autoaim_label(const NtGame *game, bool english, char *out, size_t out_size);
NtHandle nt_game_spawn_boss(NtGame *game, uint8_t boss_id, float x, float y, uint32_t loops);
bool nt_game_damage_boss(NtGame *game, size_t slot, float damage);
size_t nt_game_live_bosses(const NtGame *game);
const NtGameBoss *nt_game_active_boss(const NtGame *game);
bool nt_game_debug_boss_room_start(NtGame *game, uint8_t boss_id, uint32_t seed);
size_t nt_game_format_boss_debug_indicator(const NtGame *game, bool english, char *out, size_t out_size);
void nt_game_resolve_next_stage(NtGame *game, int cur_area, int cur_subarea,
    int max_subarea, uint32_t cur_loops, int *out_area, int *out_subarea, uint32_t *out_loops);
bool nt_game_debug_event_room_start(NtGame *game, uint8_t event_kind, uint32_t seed);
bool nt_game_debug_event_trigger(NtGame *game);
size_t nt_game_format_event_debug_indicator(const NtGame *game, bool english, char *out, size_t out_size);
bool nt_game_try_board_van(NtGame *game);
void nt_game_trigger_secret_event(NtGame *game, NtSecretEventKind kind, float x, float y);
/* Secret-route 1:1 structures (ProtoStatue, PizzaEntrance, CarVenusFixed, IceFlower, Vault, Generators) */
bool nt_game_damage_proto_statue(NtGame *game, float x, float y, float radius, float damage);
bool nt_game_trigger_pizza_grate(NtGame *game, float x, float y, float radius);
bool nt_game_repair_venus_car(NtGame *game, float x, float y, float radius);
bool nt_game_interact_secret_prop(NtGame *game);
void nt_game_on_throne_generator_destroyed(NtGame *game);
/* Revisión 7 Etapa B: Boss Room debug controls & indicator */
void nt_game_debug_boss_toggle_freeze(NtGame *game);
void nt_game_debug_boss_force_attack(NtGame *game, uint8_t attack_slot);
void nt_game_debug_boss_toggle_hitboxes(NtGame *game);
size_t nt_game_format_boss_debug_hud(const NtGame *game, bool english, char *out, size_t out_size);
/* Prioridad A Etapas B-D: Crowns, Golden Weapons, Enhanced Death Screen */
bool nt_game_has_crown(const NtGame *game, uint8_t crown_id);
void nt_game_set_crown(NtGame *game, uint8_t player_index, uint8_t crown_id);
bool nt_game_begin_crown_screen(NtGame *game, uint32_t loops);
bool nt_game_select_crown_offer(NtGame *game, uint8_t offer_index);
bool nt_weapon_is_gold(uint16_t weapon_id);
uint16_t nt_game_decide_wep_gold(NtGame *game, uint32_t loops);
void nt_game_set_death_cause(NtGame *game, const char *cause);
void nt_game_record_waypoint(NtGame *game, int16_t area_id, uint8_t subarea, uint8_t loops);
size_t nt_game_format_death_summary(const NtGame *game, bool english, char *out, size_t out_size);
void nt_game_set_hardmode(NtGame *game, bool enabled);
bool nt_game_is_hardmode(const NtGame *game);
uint16_t nt_game_ammo_cap(const NtGame *game, uint8_t ammo_type);
void nt_game_debug_level_up(NtGame *game);
void nt_game_reset_progression(NtGame *game, uint32_t mutation_seed);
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
const NtWeaponData *nt_game_nearest_weapon_pickup(const NtGame *game);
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
void nt_game_set_area_id(NtGame *game, int16_t area_id);
NtHandle nt_game_portal_spawn(NtGame *game, NtPortalKind kind,
    float x, float y, bool allow_inactive_debug);
const NtGamePortal *nt_game_portal_get(const NtGame *game, NtHandle handle);
const NtGamePortal *nt_game_portal_first_exit(const NtGame *game);
size_t nt_game_live_portals(const NtGame *game);
bool nt_game_damage_player(NtGame *game, float damage, float knockback_direction);
void nt_game_step(NtGame *game, NtGameInput input);
const NtEntity *nt_game_player(const NtGame *game);
const NtWeaponData *nt_game_current_weapon(const NtGame *game);
const NtWeaponData *nt_game_secondary_weapon(const NtGame *game);
size_t nt_game_live_projectiles(const NtGame *game);
size_t nt_game_live_projectiles_outside_level(const NtGame *game);
void nt_game_draw(const NtGame *game, NtGameDrawFn draw, void *user);

#endif
