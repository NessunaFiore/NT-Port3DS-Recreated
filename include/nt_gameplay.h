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
#include "nt_audio.h"

/* These capacities are platform budgets, derived from GML worst-case analysis (Hito 6 Etapa A). */
#define NT_MAX_PLAYERS 2u /* Fixed at 2 for Hito 12; active_player_count = 1 in Hito 8. */
#define NT_GAME_BOSS_CAPACITY 8u
#define NT_GAME_ALLY_CAPACITY 16u
#define NT_GAME_SNARE_CAPACITY 8u /* seed + 5 Trapper tangles */
#define NT_GAME_STRIKE_CAPACITY 4u
#define NT_GAME_POPUP_CAPACITY 8u

/* PopupText: the line that rises over the mutant (scrPopupCreate). */
#define NT_LEVEL_UP_TICKS 100u /* objects/LevelUp: 20 + 60 + 20 */

typedef enum NtPopupKind {
    NT_POPUP_LEVEL = 1,    /* value = level; 10 reads LEVEL ULTRA! */
    NT_POPUP_WEAPON,       /* value = weapon id: "NAME!" */
    NT_POPUP_AMMO,         /* arg = ammo type, value = amount: "+N TYPE" */
    NT_POPUP_AMMO_MAX,     /* arg = ammo type: "MAX TYPE" */
    NT_POPUP_HP,           /* value = amount: "+N HP" */
    NT_POPUP_HP_MAX,       /* "MAX HP" */
    NT_POPUP_EMPTY,        /* scrEmpty: no ammo of the weapon */
    NT_POPUP_LOW_AMMO,     /* scrEmpty: some ammo, not enough: "NOT ENOUGH TYPE" */
    NT_POPUP_NO_RADS       /* scrEmptyRads */
} NtPopupKind;

typedef struct NtGamePopup {
    float x, y;
    int16_t value;
    uint8_t kind, arg, age, active;
    uint16_t order;
} NtGamePopup;
#define NT_GAME_PROJECTILE_CAPACITY 256u
#define NT_GAME_PORTAL_CAPACITY 16u
#define NT_GAME_RAD_CAPACITY 128u
#define NT_GAME_MUTATION_OFFER_MAX 5u /* LevCont/Create_0.gml:71-75: 4 base + 1 Horror */
#define NT_GAME_DECOR_CAPACITY 96u
#define NT_GAME_PICKUP_CAPACITY 40u
#define NT_GAME_OPENED_CHEST_CAPACITY 16u
#define NT_GAME_ENEMY_CAPACITY 80u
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
    NT_GAME_DRAW_MOM_BALL = 107,
    NT_GAME_DRAW_WIN = 111,
    NT_GAME_DRAW_THRONE2_PROP = 108,
    NT_GAME_DRAW_NOTHING2_APPEAR = 109,
    NT_GAME_DRAW_THRONE2_BALL = 110,
    NT_GAME_DRAW_GUARDIAN_SPAWN = 112,
    NT_GAME_DRAW_ACID_STREAK = 114,
    NT_GAME_DRAW_FROG_HEAL = 115,
    NT_GAME_DRAW_HEAVY_SHELL = 116,
    NT_GAME_DRAW_ZAP = 117,
    NT_GAME_DRAW_ZAP_SPAWN = 118,
    NT_GAME_DRAW_ZAP_HIT = 119,
    NT_GAME_DRAW_LASER_CHARGE = 120,
    NT_GAME_DRAW_ENEMY_ZAP = 121,
    NT_GAME_DRAW_DISC_TRAIL = 122,
    NT_GAME_DRAW_LASER_BRAIN = 123,
    NT_GAME_DRAW_GOLD_SPARKLE = 124,
    NT_GAME_DRAW_CURSE = 125,
    NT_GAME_DRAW_CROWN = 126,
    NT_GAME_DRAW_HEAL_FX = 128, NT_GAME_DRAW_LASER_SPARK = 129, NT_GAME_DRAW_THROW_HIT = 130,
    NT_GAME_DRAW_IMPACT = 127, /* angle = rotation, image_index = variant * 100 + frame */
    NT_GAME_DRAW_BIG_GUARDIAN_SPAWN = 113,
    NT_GAME_DRAW_LH_BOUNCER = 106,
    NT_GAME_DRAW_THRONE_VOLLEY = 105,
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
    NT_GAME_DRAW_YUNG_CUZ = 94,
    NT_GAME_DRAW_TANGLE_KILL = 95,
    NT_GAME_DRAW_GROUND_FLAME = 96,
    NT_GAME_DRAW_FEATHER = 97, NT_GAME_DRAW_LEAF = 98, NT_GAME_DRAW_SHOT_SHELL = 99,
    NT_GAME_DRAW_ELITE_FLAME = 100, NT_GAME_DRAW_POPO_SHIELD_END = 101,
    NT_GAME_DRAW_ELITE_SHIELD_END = 102,
    NT_GAME_DRAW_PLAYER_BUBBLE = 103, NT_GAME_DRAW_BUBBLE_POP = 104,
    /* co-op: the second player; the platform swaps its state in around the draw. The number must be unused:
       105 is THRONE_VOLLEY, and sharing it drew every volley bullet as a second player. */
    NT_GAME_DRAW_PARTNER = 131,
    NT_GAME_DRAW_VAN_FLAME = 132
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
    NT_EXPLO_ROGUE_STRIKE_TB = 8, /* Throne Butt: PortalStrike/Alarm_0.gml keeps the 96x96 mask */
    NT_EXPLO_COUNT  = 9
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
    NT_GAME_STATE_FADE, NT_GAME_STATE_TELL, NT_GAME_STATE_EXTRA,
    NT_GAME_STATE_GHOST /* co-op: a fallen player waiting to be revived (spr_hurt at half alpha) */ } NtGameDrawState;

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

/* End of a run: Captain (LastDie, LastExecute, LastChair) or Throne, then SitDown,
   Credits, Logo and, for the Throne, the HQ Cinematic. */
typedef enum NtWinState {
    NT_WIN_NONE = 0, NT_WIN_LASTDIE, NT_WIN_EXECUTE, NT_WIN_CHAIR, NT_WIN_SEAT, NT_WIN_GOSIT,
    NT_WIN_SIT, NT_WIN_CREDITS, NT_WIN_LOGO, NT_WIN_EPILOGUE_LOAD, NT_WIN_EPILOGUE, NT_WIN_DONE
} NtWinState;
#define NT_WIN_THRONE 1u
#define NT_WIN_CAPTAIN 2u
#define NT_EPI_DESK_TURN 110u
#define NT_EPI_TV_ON 145u
#define NT_EPI_WALK 335u
#define NT_EPI_SIGH 352u

typedef struct NtGameInput {
    float move_x, move_y;
    float aim_degrees;
    bool aim_valid;
    bool fire_pressed, fire_held, change_weapon;
    bool ability_pressed, ability_held;
    bool pickup_pressed; /* co-op only: the pick up button travels with the input; single player reads it in main.c */
} NtGameInput;

#define NT_GAME_ZAP_CAPACITY 192
#define NT_GAME_LASER_CAPACITY 32
/* A live Explosion instance: it damages on every tick of its animation (Explosion/Collision_hitme.gml). */
#define NT_GAME_BLAST_CAPACITY 48
/* fx: 1 + the decor slot that draws it (0 = none), so the picture moves with it. */
typedef struct NtGameBlast { float x, y; uint8_t kind, ticks, hurts_player, fresh, fx; } NtGameBlast;

/* Lightning.gml segment: (x,y) is the new end, (ox,oy) the previous point. */
typedef struct NtGameZap { float x, y, ox, oy; uint8_t life, age, hostile; } NtGameZap;
/* Laser.gml beam: damages every frame it is alive. */
typedef struct NtGameLaser { float x, y, angle, len; uint8_t life, total, hostile; } NtGameLaser;

typedef struct NtGameProjectile {
    const char *source; /* GML object that fired it */
    float x, y, vx, vy, angle_degrees, damage, knockback, wallbounce, fade_progress, visual_scale;
    float friction, effect_radius;
    uint32_t hit_targets[(NT_GAME_ENEMY_CAPACITY + 31u) / 32u]; /* one bit per enemy slot */
    uint16_t weapon_id, age_frames;
    uint16_t lifetime_ticks;
    uint8_t ammo_type, bouncing, fading, hostile, grenade, bolt, plasma, stuck;
    uint8_t area_effect, plasma_impact, slash, visual_kind;
    uint8_t bouncer, flak, special_kind, proj_sprite_id;
    uint8_t walled; /* Slash/Collision_Wall.gml */
    uint8_t wallbreak; /* UltraBolt/Create_0.gml: walls it still goes through */
} NtGameProjectile;

static inline bool nt_projectile_has_hit(const NtGameProjectile *p, size_t slot)
{
    return (p->hit_targets[slot / 32u] & (1u << (slot % 32u))) != 0u;
}
static inline void nt_projectile_add_hit(NtGameProjectile *p, size_t slot)
{
    p->hit_targets[slot / 32u] |= 1u << (slot % 32u);
}
static inline bool nt_projectile_hit_any(const NtGameProjectile *p)
{
    size_t word;
    for (word = 0u; word < sizeof(p->hit_targets) / sizeof(p->hit_targets[0]); ++word)
        if (p->hit_targets[word]) return true;
    return false;
}
static inline void nt_projectile_clear_hits(NtGameProjectile *p)
{
    size_t word;
    for (word = 0u; word < sizeof(p->hit_targets) / sizeof(p->hit_targets[0]); ++word)
        p->hit_targets[word] = 0u;
}

typedef struct NtGameShell {
    float x, y, vx, vy;
    float rotation;
    uint16_t age_frames, life_frames;
    uint8_t bullet_hit;
    uint8_t pin_sprite; /* BoltStick (bullet_hit 63): the shot's sprite */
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
    NT_PICKUP_ROGUE_AMMO = 15,
    NT_PICKUP_IDPD_CHEST = 16,
    NT_PICKUP_GIANT_AMMO_CHEST = 17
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
    uint8_t thrower; /* co-op: 1 when the partner threw it */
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
    uint16_t life_ticks; /* FastRat/Create_0.gml alarm[3] */
    uint16_t freeze;     /* IDPD "freeze" wake-up counter */
    uint8_t grenades;
    uint8_t wkick; /* gun recoil, -1 per frame */
    uint8_t voiced; /* one-shot line already said */
    uint8_t anim_extra_ticks; /* DogGuardian landing / SnowBot car lift */
} NtGameEnemy;

typedef struct NtGameCorpse {
    float x, y, vx, vy, image_index;
    const char *name;
    uint16_t frame_count;
    uint8_t active, animation_done, still;
} NtGameCorpse;
typedef struct NtGameEnemySpawn { const char *name; float x, y; uint32_t seed; uint16_t flags; } NtGameEnemySpawn;
typedef struct NtGamePendingMaggotBurst { float x, y; uint32_t seed; uint8_t ticks, active; } NtGamePendingMaggotBurst;
typedef struct NtGamePendingProjectile { float x, y, angle, speed, damage; uint8_t kind;
    const char *source; } NtGamePendingProjectile;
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

/* PortalL: crackles thrown by an exit portal (visual only). */
#define NT_GAME_PORTAL_SPARK_CAPACITY 64u
#define NT_PORTAL_SPARK_CHARGE 5u /* variant of an IDPDPortalCharge particle */
#define NT_PORTAL_SPARK_BEAM 6u   /* Throne2Ball charge: sprNothingBeamParticle, drawn along its direction */
#define NT_PORTAL_SPARK_FRAMES 5u /* sprPortalL1..L5 */
typedef struct NtPortalSpark {
    float x, y, vx, vy, frame, frame_speed;
    uint8_t variant, active;
} NtPortalSpark;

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
    NT_PFX_IMPACT_WRISTS = 9,
    NT_PFX_GAMMA_BLAST = 10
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
    float walk_dir;
    uint16_t walk_ticks;
    uint8_t owner; /* co-op: 1 when it belongs to the partner */
    uint8_t voice_ticks; /* Personal Guard: Ally/Alarm_5 (weave) or Alarm_6 (bob) */
    uint8_t voice;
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
    float push_x, push_y; /* blast knockback still to travel (scr_explosion_generic_hit motion_add) */
    float addangle; /* Nothing/Alarm_1 addangle: the sweep of the six HorrorBullets (aim_deg is overwritten every tick) */
    uint8_t boss_id;
    uint8_t active;
    uint8_t dead;
    uint8_t phase;
    uint8_t intro_done;
    uint8_t facing_right;
    uint8_t shot;
    uint8_t chargewait;
    uint8_t wkick; /* BanditBoss weapon recoil */
    uint8_t bounces;
    uint8_t voice_flags; /* one-shot lines: 1 intro, 2 half HP, 4 low HP, 8 taunt */
    uint16_t taunt_ticks; /* ticks since the player died */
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
    NtEntityHandle orbit_children[9];
    uint32_t loops;
} NtGameBoss;

typedef unsigned (*NtGameExplodePropsFn)(void *user, float cx, float cy,
    float hw, float hh, void (*on_ex)(void *ctx, float x, float y), void *ctx);

#define NT_EV_ULTRA       1u /* reached level ultra */
#define NT_EV_DISC_DEATH  2u /* killed by one's own Disc */
#define NT_EV_HYPER_EATEN 4u /* Robot ate a hyper weapon */

/* Hito 12, stage C. Everything in NtGame that belongs to ONE player: the entity, health, aim, weapons and
   ammo, the input of the tick, the effects and the ability counters. The game keeps these as plain fields
   (the "player in turn"); the second player lives in `partner` and is swapped in around its own update.
   Shared state (RNG, mutations, rads, level, crown, enemies, projectiles, portal, map) is not here. */
typedef struct NtPlayerSlot {
    NtEntityHandle player;
    NtPlayerState state; /* players[0] */
    NtPlayerFx fx[NT_GAME_PLAYER_FX_CAPACITY];
    NtGameBurst bursts[NT_GAME_BURST_CAPACITY];
    float player_max_hp, player_last_hp;
    int8_t player_melee_flip;
    uint16_t player_invulnerability_ticks, player_death_animation_ticks;
    float aim_degrees, weapon_recoil, secondary_recoil, player_image_index;
    uint8_t player_animation_state, player_race_id;
    uint16_t ammo[6], reload_frames, secondary_reload_frames, secondary_weapon_id;
    uint8_t primary_cursed, secondary_cursed;
    size_t weapon_index;
    NtGameInput input;
    uint8_t hammerhead_charges, strong_spirit_ready, strong_spirit_can_refill, bloodlust_kills;
    float strong_spirit_anim, strong_spirit_index, hammerhead_hold;
    uint16_t skeleton_streak;
} NtPlayerSlot;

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
    /* GameCont.patiencepick / patienceskill */
    uint8_t patience_pick, patience_skill;
    uint8_t debug_rad_source_cursor, trajectory_test_active, ability_test_active;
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
    /* Co-op ultras. coop_ultra_mode: 1 = the shared pair (host picks), 0 = each player picks their own.
       ultra_race is the race whose ultras the screen offers (0 = the co-op pair); ultra_owner who picks (0 host, 1 partner). */
    uint8_t coop_ultra_mode, coop_ultra, ultra_race, ultra_owner, ultra_partner_pending;
    /* Pickups shared by the co-op ultra, noted where they are taken and handed over at the end of the tick. */
    uint8_t share_from;
    uint16_t share_ammo[6];
    int16_t share_hp;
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
    uint8_t halloween; /* UberCont/Other_4.gml:40, set by the platform */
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
    uint8_t cuz_state; /* NtCuzState */
    uint8_t cuz_mirrored;
    /* GameCont.popolevel and the pending WantPopo callers. */
    float popo_level;
    uint8_t popo_waiting;
    uint16_t popo_base;
    float popo_moment[5];
    /* HQ 3: LastIntro waits at his desk; Last only appears once it breaks. */
    uint8_t desk_pending;
    float desk_x, desk_y;
    uint16_t desk_loops;
    uint8_t debug_event_kind;
    uint8_t debug_event_triggered;
    uint8_t debug_event_room_active;
    /* Revisión 7 Etapa B: Boss Room debug tools */
    uint8_t debug_boss_frozen;
    uint8_t debug_boss_show_hitboxes;
    uint8_t debug_boss_forced_attack;
    /* Hito 11 / Secret Route 1:1 live structure states */
    struct { float x, y, r; } statue_break[4]; /* ThroneStatues the Throne wants gone */
    uint8_t statue_break_count;
    uint8_t venuz_ammo_ticks; /* VenuzAmmoSpawn: one AmmoPickup per tick for 25 ticks */
    float venuz_ammo_x, venuz_ammo_y;
    uint8_t venuz_weapon_ticks; /* VenuzWeaponSpawn: one weapon per tick for 25 ticks */
    float venuz_weapon_x, venuz_weapon_y;
    uint8_t throne_debris_pending; /* BecomeNothing/Alarm_1: 20 Debris at this spot */
    float throne_debris_x, throne_debris_y;
    NtGameZap zaps[NT_GAME_ZAP_CAPACITY];
    NtGameLaser lasers[NT_GAME_LASER_CAPACITY];
    NtGameBlast blasts[NT_GAME_BLAST_CAPACITY];
    uint8_t blast_prop_turn; /* which live blast reaches the props this tick */
    uint8_t cannon_charge, cannon_shots; /* LaserCannon.gml */
    struct { /* CrownObject: the crown that walks after the player */
        float x, y, vx, vy, dir, pdir, tx, ty;
        uint16_t think, retarget, walk;
        uint8_t active;
    } crown_pet;
    uint8_t proto_statue_active, proto_statue_opened, proto_statue_charged;
    uint8_t proto_statue_hurt, proto_statue_dead, ice_flower_hurt;
    float proto_statue_canim, proto_statue_dead_anim;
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
    uint8_t vault_statues; /* statues standing around this Vault's pickup */
    uint16_t freeze_ms; /* sleep() of the GML still owed; the platform pays it */
    float vault_pickup_x, vault_pickup_y;
    /* Prioridad A Etapas B-D: Crowns + Death Screen roadmap/cause */
    uint8_t crown_screen_active, crown_offer_count, crown_points;
    uint8_t crown_offers[12];
    uint8_t hardmode, want_van_remaining;
    /* ProtoChest (Crown Vault). proto_wep is what the next chest will hold. */
    uint8_t proto_chest_active, proto_chest_open, proto_curse;
    uint16_t proto_wep;
    float proto_chest_x, proto_chest_y;
    int16_t waypoint_area[64];
    uint8_t waypoint_subarea[64];
    uint8_t waypoint_loops[64];
    uint8_t waypoint_count;
    uint32_t run_ticks;   /* every simulated tick: animations */
    uint32_t play_ticks;  /* the run's clock: stops on death and once the game is beaten */
    char death_cause[32];
    /* GML object names (static strings) for the game over portrait. */
    const char *acting_source; /* enemy or boss currently firing */
    const char *damage_source; /* what is about to hurt the player */
    const char *death_source;  /* what killed them */
    uint8_t want_boss_active;
    uint8_t want_boss_count;
    uint8_t want_van_active, want_van_pct, tried_hq;
    uint8_t black_swords; /* GameCont.blackswords: chicken swords left behind on 1-1 */
    /* Loop campfire: 1 IDPD fight, 2 Nothing2Appear, 3 floating floor (walls invisible). */
    uint8_t throne2_state;
    uint16_t throne2_ticks;
    float throne2_x, throne2_y;
    struct { float x, y; } camp_dead[12];
    float camp_off_x, camp_off_y;
    uint8_t camp_dead_mask;
    uint8_t win_state, win_kind, win_page;
    uint16_t win_ticks, win_scroll;
    float win_x, win_y, win_messenger_y;
    float win_body_x, win_body_y; /* the Captain, from LastDie to the credits */
    uint8_t last_ball_active; /* LastBall: Last fires one at a time */
    float last_ball_x, last_ball_y, last_ball_vx, last_ball_vy;
    uint16_t want_van_enemies;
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
    uint8_t horror_spawned; /* GameCont.horror */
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
    /* One-way bus to the profile (unlocks, achievements, the mutant's own counter): the
       platform reads and clears it every tick. */
    struct {
        uint32_t bosses;     /* bit = NtBossId that died */
        uint32_t uniq;       /* ctot_uniq increments for the current mutant */
        uint16_t allies;     /* Rebel: allies alive right now */
        uint8_t flags;       /* NT_EV_* */
    } events;
    uint16_t skeleton_streak; /* Blood Gamble without paying */
    bool clearing_enemies;
    bool restarting_level;
    bool game_over;
    const uint8_t *tiles;
    uint8_t terrain_storage[NT_GAME_GRID_MAX_CELLS];
    uint16_t map_width, map_height;
    float aim_degrees, weapon_recoil;
    float secondary_recoil; /* Steroids bwkick */
    float player_image_index;
    uint8_t player_animation_state;
    uint8_t player_race_id;
    uint8_t active_player_count;
    NtPlayerSlot partner;   /* the second player while player 0 is in turn (Hito 12) */
    uint8_t partner_in_turn; /* the partner is swapped into the fields right now */
    uint8_t seat_race[2], seat_ultra[2]; /* co-op: each player's mutant and ultra, readable during either turn */
    uint16_t pending_kill_rewards; /* co-op: kills whose per-player mutations are applied next tick */
    uint8_t ai_ref_valid;   /* an enemy is updating: nt_game_player() answers with the nearest player */
    float ai_ref_x, ai_ref_y;
    /* Co-op revive (Revive object): a fallen player stays as a ghost while the other lives. One per player. */
    struct { uint8_t active; uint8_t dmg; uint16_t timer; uint32_t start; } ghost[2];
    NtPlayerState players[NT_MAX_PLAYERS];
    NtGameAlly allies[NT_GAME_ALLY_CAPACITY];
    struct { float x, y; uint8_t ticks; } mines[8]; /* WaterMineExplode: blows at its tenth frame */
    NtGameSnare snares[NT_GAME_SNARE_CAPACITY];
    NtGameStrike strikes[NT_GAME_STRIKE_CAPACITY];
    NtGamePopup popups[NT_GAME_POPUP_CAPACITY];
    uint16_t popup_counter;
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
    struct { float x0, y0, x1, y1, r; int16_t dmg; } beam_props[12]; /* beams that reach props (main loop drains) */
    uint8_t beam_prop_count;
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
    NtSfxQueue sfx;       /* drained by the platform audio layer every frame */
    uint8_t sfx_portal_on;
    uint8_t portal_open_done;  /* Portal/Create_0 already run for the current exit portal */
    uint8_t want_van_canspawn; /* WantVan: only after an IDPD (or Van) dies */
    uint8_t crown_is_new;      /* CrownObject.is_new: one IDPDSpawn on the next arrival */
    /* NecroReviveArea of the TechnoMancer: 15 ticks over a corpse, then a Necromancer. */
    struct { float x, y; uint8_t ticks; } revive_area[8];
    struct { float x, y; uint8_t ticks; } revive_fx[8]; /* ReviveFX */
    uint16_t lil_hunter_wait; /* WantLH.alarm[0] */
    /* WantRevivePopoFreak (800 ticks) then RevivePopoFreak (15 ticks) on the nearest corpse. */
    struct { float x, y; uint16_t ticks; uint8_t phase, active; } popo_revive[4];
    uint16_t sfx_ability_loop;
    /* BackCont: shake, camshift (viewx2/viewy2) and the resulting camera offset in GML pixels. */
    float shake, shake_view_x, shake_view_y, camera_offset_x, camera_offset_y;
    uint32_t shake_rng;
    NtPortalSpark portal_sparks[NT_GAME_PORTAL_SPARK_CAPACITY];
    uint32_t hostile_shots; /* enemy projectiles spawned; used to trigger firing sounds */
    uint8_t tutorial_hold; /* TutCont: the exit waits for the lesson; no melee or explosive drops */
} NtGame;

/* Co-op resync (source/gameplay/resync.inc): where to rebuild the run, and the size of the snapshot. */
typedef struct NtSyncPlace { uint32_t seed; uint16_t area, loops; uint8_t subarea; } NtSyncPlace;
#define NT_GAME_SYNC_SHARED 72u
#define NT_GAME_SYNC_SEAT 43u
#define NT_GAME_SYNC_USED (NT_GAME_SYNC_SHARED + 2u * NT_GAME_SYNC_SEAT)
#define NT_GAME_SYNC_BYTES 240u
size_t nt_game_sync_capture(NtGame *game, const NtSyncPlace *place, uint8_t out[NT_GAME_SYNC_BYTES]);
/* Rebuilds `game` from a snapshot. False (game possibly reset) if it is not a valid one. */
bool nt_game_sync_apply(NtGame *game, const uint8_t *data, size_t size, NtSyncPlace *place);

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
/* A player bolt (mskBolt, turned with it) at this spot would touch a wall. */
bool nt_game_bolt_hits_wall(const NtGame *game, float x, float y, float angle_degrees, bool heavy);
bool nt_game_has_ultra(const NtGame *game, uint8_t race_id, uint8_t ultra_num);
/* PopupText/Create_0.gml: starts 8 px above the player, rises 2 px per tick for 30 ticks and then
   blinks every 2 ticks for 20 more. Returns false while a popup is not visible this tick. */
void nt_game_popup(NtGame *game, uint8_t kind, uint8_t arg, int value);
/* Moves the player, enemies and pickups that ended up inside a wall (small interior walls,
   Scrapyards traps) to the nearest free spot. Returns how many were moved. */
void nt_game_halloween_howl(NtGame *game, unsigned subarea);
/* GenCont/Destroy_0.gml:85-93 and Alarm_0/Alarm_1: effects and IDPD portals of a new level. */
void nt_game_level_arrival(NtGame *game, unsigned subarea);
/* Ticks of an exit portal's opening and closing animations (image_speed 0.4). */
unsigned nt_game_portal_anim_ticks(const NtGame *game, bool closing);
unsigned nt_game_unstick_entities(NtGame *game);
bool nt_game_popup_visible(const NtGamePopup *popup);
bool nt_game_begin_ultra_screen(NtGame *game);
bool nt_game_select_ultra_offer(NtGame *game, uint8_t offer_index);
/* Co-op: 1 = the shared ultra pair, 0 = each player picks the ultra of their own mutant. */
void nt_game_set_coop_ultra_mode(NtGame *game, uint8_t shared);
/* Who may choose on the open level-up screen: 0 the host, 1 the second player (only ultras can be theirs). */
uint8_t nt_game_selection_owner(const NtGame *game);
bool nt_game_has_mutation(const NtGame *game, uint8_t mut_id);
bool nt_game_apply_mutation_direct(NtGame *game, uint8_t mut_id);
bool nt_game_debug_toggle_mutation(NtGame *game, uint8_t mut_id);
bool nt_game_debug_remove_last_mutation(NtGame *game);
bool nt_game_debug_set_ultra(NtGame *game, uint8_t ultra_id);
bool nt_game_debug_spawn_rad_source(NtGame *game, uint8_t kind);
void nt_game_setup_trajectory_test_scene(NtGame *game);
/* Revision 6 Etapa B: ability room (Debug Run) and its one-line indicator. */
void nt_game_setup_ability_test_scene(NtGame *game);
size_t nt_game_format_ability_debug(const NtGame *game, bool english, char *out, size_t out_size);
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
/* Crib (107): drive the CarVenusFixed at (car_x, car_y) out to the pending level. */
bool nt_game_leave_crib_by_car(NtGame *game, float car_x, float car_y);
void nt_game_trigger_secret_event(NtGame *game, NtSecretEventKind kind, float x, float y);
/* Secret-route 1:1 structures (ProtoStatue, PizzaEntrance, CarVenusFixed, IceFlower, Vault, Generators) */
bool nt_game_damage_proto_statue(NtGame *game, float x, float y, float radius, float damage);
bool nt_game_trigger_pizza_grate(NtGame *game, float x, float y, float radius);
bool nt_game_repair_venus_car(NtGame *game, float x, float y, float radius);
/* Shank.canfix: the screwdriver family repairs the Venus car. */
bool nt_game_current_weapon_can_fix(const NtGame *game);
/* CrownPickup/Create_0.gml:37-50: statues of the next Vault visit. */
uint8_t nt_game_vault_statue_count(const NtGame *game);
/* VaultStatue/Destroy_0.gml:1: the CrownGuardian inside a broken statue. */
void nt_game_release_vault_guardian(NtGame *game, float x, float y);
/* scrPopulate.gml:240-258: the sewer entrance sits on a floor showing frame 1 or 5.
   floor_meta holds one NT_FLOOR_META_* byte per map tile. */
void nt_game_place_pizza_grate(NtGame *game, const uint8_t *floor_meta, size_t cells, uint32_t seed);
bool nt_game_interact_secret_prop(NtGame *game);
void nt_game_on_throne_generator_destroyed(NtGame *game);
void nt_game_on_throne_generator_destroyed_at(NtGame *game, float x, float y);
void nt_game_on_throne_statue_destroyed(NtGame *game, float x, float y);
/* ThroneStatue/Step_1: place_meeting(x, y, Nothing). */
bool nt_game_throne_touches(const NtGame *game, float x, float y);
/* A / touch on the credits and logo screens. */
void nt_game_win_advance(NtGame *game);
/* Called once the HQ room of the Cinematic is loaded. */
void nt_game_start_epilogue(NtGame *game, float desk_x, float desk_y);
/* Revisión 7 Etapa B: Boss Room debug controls & indicator */
void nt_game_debug_boss_toggle_freeze(NtGame *game);
void nt_game_debug_boss_force_attack(NtGame *game, uint8_t attack_slot);
void nt_game_debug_boss_toggle_hitboxes(NtGame *game);
size_t nt_game_format_boss_debug_hud(const NtGame *game, bool english, char *out, size_t out_size);
/* Prioridad A Etapas B-D: Crowns, Golden Weapons, Enhanced Death Screen */
bool nt_game_has_crown(const NtGame *game, uint8_t crown_id);
void nt_game_set_crown(NtGame *game, uint8_t player_index, uint8_t crown_id);
/* Character select: starting crown and golden weapon (0 keeps the mutant's own).
 * Call right after nt_game_set_character(). */
void nt_game_set_loadout(NtGame *game, uint8_t crown_id, uint16_t weapon_id);
/* sleep(ms) of the original: adds up, capped at NT_GAME_FREEZE_MAX_MS. */
#define NT_GAME_FREEZE_MAX_MS 100u
void nt_game_add_freeze(NtGame *game, unsigned ms);
/* True when a whole logic tick of the pause is owed; that tick must be skipped. */
bool nt_game_take_freeze_tick(NtGame *game, unsigned tick_ms);
bool nt_game_begin_crown_screen(NtGame *game, uint32_t loops);
bool nt_game_select_crown_offer(NtGame *game, uint8_t offer_index);
bool nt_weapon_is_gold(uint16_t weapon_id);
uint16_t nt_game_decide_wep_gold(NtGame *game, uint32_t loops);
void nt_game_set_death_cause(NtGame *game, const char *cause);
void nt_game_record_waypoint(NtGame *game, int16_t area_id, uint8_t subarea, uint8_t loops);
size_t nt_game_format_death_summary(const NtGame *game, bool english, char *out, size_t out_size);
void nt_game_set_hardmode(NtGame *game, bool enabled);
void nt_game_set_start_weapon(NtGame *game, uint16_t weapon_id);
void nt_game_place_proto_chest(NtGame *game, float x, float y);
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
/* The weapon on the floor the player is standing on, or NULL. */
const NtGamePickup *nt_game_nearest_weapon_drop(const NtGame *game);
bool nt_game_spawn_maggot(NtGame *game, float x, float y, uint32_t seed);
void nt_game_spawn_generator_flames(NtGame *game, float x, float y);
void nt_game_player_motion_add(NtGame *game, float degrees, float amount);
void nt_game_yv_horn(NtGame *game);
void nt_game_push_player_from_props(NtGame *game, const float centres[][2], size_t count);
void nt_game_draw_overlay(const NtGame *game, NtGameDrawFn draw, void *user);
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
void nt_game_water_mine(NtGame *game, float x, float y);
void nt_game_set_area_id(NtGame *game, int16_t area_id);
/* scrAreaGetMapName.gml: "1-2", "1-?" (secret), "???" (Vault), "$$$" (Crib), "HQ1". */
void nt_area_map_name(int area, unsigned subarea, unsigned loops, char *out, size_t size);
NtHandle nt_game_portal_spawn(NtGame *game, NtPortalKind kind,
    float x, float y, bool allow_inactive_debug);
const NtGamePortal *nt_game_portal_get(const NtGame *game, NtHandle handle);
const NtGamePortal *nt_game_portal_first_exit(const NtGame *game);
size_t nt_game_live_portals(const NtGame *game);
bool nt_game_damage_player(NtGame *game, float damage, float knockback_direction);
void nt_game_step(NtGame *game, NtGameInput input);
/* scr_screenshake / scr_weapon_post. Visual only: never changes aim or gameplay RNG. */
void nt_game_add_screenshake(NtGame *game, float amount);
typedef enum NtCuzState {
    NT_CUZ_IDLE, NT_CUZ_FROM, NT_CUZ_HEYA, NT_CUZ_TO, NT_CUZ_HORN
} NtCuzState;
/* VenuzCouch/Create_0.gml:11-19: YungCuz always sits on the couch. */
void nt_game_seat_cuz(NtGame *game, float couch_x, float couch_y);
/* Player/Step_0.gml:755-771: Y.V.'s airhorn, which YungCuz answers. */
void nt_game_press_horn(NtGame *game);
/* LastIntro/Destroy_0.gml: the broken desk releases Last. */
void nt_game_break_desk(NtGame *game);
/* NT_SND_NONE when the enemy has no firing sound. */
uint16_t nt_game_enemy_fire_sound(const char *name);
/* Warning sound when an enemy starts aiming or charging; NT_SND_NONE if it has none. */
uint16_t nt_game_enemy_tell_sound(const char *name);
/* Boss id that has just woken up and was not presented yet, or -1. Call every tick;
   seen holds NT_GAME_BOSS_CAPACITY entries and starts zeroed. */
int nt_game_next_boss_intro(const NtGame *game, uint32_t *seen);
/* Voice of a mutant (race 1..12); NT_SND_NONE outside that range. */
typedef enum NtMutantSound {
    NT_MUTANT_SLCT, NT_MUTANT_CNFM, NT_MUTANT_WRLD, NT_MUTANT_VALT, NT_MUTANT_CHST, NT_MUTANT_LOWH,
    NT_MUTANT_SOUND_COUNT
} NtMutantSound;
uint16_t nt_game_mutant_sound(uint8_t race, NtMutantSound kind);
uint16_t nt_game_reload_sound(const NtWeaponData *weapon);
/* Sound of a mutation when it is picked; NT_SND_NONE for an unknown id. */
uint16_t nt_game_mutation_sound(uint8_t mut_id);
void nt_game_camera_kick(NtGame *game, float angle_degrees, float shift, float shake);
const NtEntity *nt_game_player(const NtGame *game);
/* Hito 12: second player on the same simulation. Both consoles feed the same two inputs every tick. */
bool nt_game_enable_second_player(NtGame *game, uint8_t race_id);
void nt_game_step2(NtGame *game, NtGameInput player0, NtGameInput player1);
const NtEntity *nt_game_player_n(const NtGame *game, unsigned index); /* 0 or 1; NULL if not active */
bool nt_game_player_is_ghost(const NtGame *game, unsigned index);
void nt_game_draw_swap_partner(NtGame *game, bool in); /* platform draw only: swap the partner state in/out */
/* Co-op: runs a platform action (a secret route, a prop push) as the partner. Unlike the draw swap, leaving saves
   what the action changed back into the partner. Both are no-ops without a second player. */
void nt_game_partner_enter(NtGame *game);
void nt_game_partner_leave(NtGame *game);
const NtEntity *nt_game_camera_target(const NtGame *game, unsigned local); /* this console's player, or the other one if down */
const NtWeaponData *nt_game_current_weapon(const NtGame *game);
const NtWeaponData *nt_game_secondary_weapon(const NtGame *game);
size_t nt_game_live_projectiles(const NtGame *game);
size_t nt_game_live_projectiles_outside_level(const NtGame *game);
void nt_game_draw(const NtGame *game, NtGameDrawFn draw, void *user);

#endif
