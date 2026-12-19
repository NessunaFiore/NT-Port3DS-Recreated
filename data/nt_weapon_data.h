#ifndef NT_WEAPON_DATA_H
#define NT_WEAPON_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_PROJ_SPRITE_COUNT 57u
#define NT_WEAPON_ROOM_COUNT 5u

typedef enum NtWeaponFirePattern {
    NT_WEP_PAT_DIRECT = 0,
    NT_WEP_PAT_FAN = 1,
    NT_WEP_PAT_BURST = 2,
    NT_WEP_PAT_BEAM = 3,
    NT_WEP_PAT_MELEE = 4,
    NT_WEP_PAT_FIELD = 5
} NtWeaponFirePattern;

typedef struct NtWeaponData {
    uint16_t id;
    const char *symbol;
    const char *name;
    uint8_t ammo_type;
    uint8_t ammo_cost;
    bool automatic;
    uint16_t reload_frames;
    int16_t drop_area;
    const char *sprite_symbol;
    const char *projectile_symbol;
    const char *projectile_sprite;
    uint8_t proj_sprite_id;
    float projectile_speed_min, projectile_speed_max, spread_degrees, damage, knockback;
    uint8_t pellets;
    float initial_wallbounce, recoil;
    const char *sound_symbol;
    const char *weapon_source;
    const char *fire_source;
    const char *projectile_source;
    /* Hito 6 + Hito 9 auto-aim metadata (generated from GML). */
    float player_knockback;
    float fan_step_deg;
    float aim_range;
    uint8_t fire_pattern;
    uint8_t burst_count;
    uint8_t burst_interval;
    uint8_t rad_cost;
    bool is_melee;
    bool no_aim_assist;
    bool is_golden;
    bool implemented;
} NtWeaponData;

typedef struct NtCharacterData {
    const char *name;
    float max_hp, max_speed, accuracy, friction, acceleration, body_radius;
    uint16_t starter_weapon_id, death_animation_ticks, start_ammo_multiplier;
    uint16_t base_bullet_ammo, base_shell_ammo, fish_bullet_bonus, fish_shell_bonus, max_bullet_ammo, max_shell_ammo;
    const char *source_refs;
} NtCharacterData;

typedef struct NtDecorData {
    float shell_friction, shell_speed_min, shell_speed_max, shell_spread;
    uint16_t shell_lifetime_min, shell_lifetime_max;
    const char *source_refs;
} NtDecorData;

typedef struct NtProjectileVisualData {
    float bullet2_fade_speed; uint16_t bullet2_fade_frames;
    float bullet_hit_speed; uint16_t bullet_hit_frames;
    float explosion_speed; uint16_t explosion_ticks, plasma_impact_ticks;
    float explosion_left, explosion_right, explosion_top, explosion_bottom;
    float plasma_impact_left, plasma_impact_right, plasma_impact_top, plasma_impact_bottom;
    float bullet1_mask_radius, bullet2_mask_radius;
    const char *source_refs;
} NtProjectileVisualData;

extern const NtWeaponData nt_slice_weapons[];
extern const size_t nt_slice_weapon_count;
extern const NtWeaponData nt_arsenal_weapons[];
extern const size_t nt_arsenal_weapon_count;
extern const char * const nt_proj_sprite_names[NT_PROJ_SPRITE_COUNT];
extern const NtCharacterData nt_base_character;
extern const NtDecorData nt_decor_data;
extern const NtProjectileVisualData nt_projectile_visual_data;
extern const uint16_t nt_ammo_type_capacity[6];
extern const uint16_t nt_ammo_type_pickup_amount[6];
extern const float nt_special_projectile_mask_extents[3][4];
extern const float nt_bullet_mask_extents[2][4];
extern const float nt_player_mask_extents[4];
extern const unsigned nt_player_mask_dimensions[2];

const NtWeaponData *nt_weapon_by_id(uint16_t id);
const NtWeaponData *nt_arsenal_weapon_by_id(uint16_t id);
size_t nt_arsenal_count_by_ammo(uint8_t ammo_type);
const NtWeaponData *nt_arsenal_get_by_ammo(uint8_t ammo_type, size_t ordinal);
size_t nt_arsenal_count_by_room(uint8_t room_index);
const NtWeaponData *nt_arsenal_get_by_room(uint8_t room_index, size_t ordinal);
#endif
