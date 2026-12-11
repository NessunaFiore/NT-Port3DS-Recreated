#ifndef NT_WEAPON_DATA_H
#define NT_WEAPON_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct NtWeaponData {
 uint16_t id; const char *symbol; const char *name; uint8_t ammo_type; uint8_t ammo_cost; bool automatic; uint16_t reload_frames; int16_t drop_area; const char *sprite_symbol;
 const char *projectile_symbol; float projectile_speed_min, projectile_speed_max, spread_degrees, damage, knockback; uint8_t pellets; float initial_wallbounce, recoil; const char *sound_symbol;
 const char *weapon_source; const char *fire_source; const char *projectile_source;
} NtWeaponData;
typedef struct NtCharacterData { const char *name; float max_hp, max_speed, accuracy, friction, acceleration, body_radius; uint16_t starter_weapon_id, death_animation_ticks, start_ammo_multiplier; uint16_t base_bullet_ammo, base_shell_ammo, fish_bullet_bonus, fish_shell_bonus, max_bullet_ammo, max_shell_ammo; const char *source_refs; } NtCharacterData;
typedef struct NtDecorData { float shell_friction, shell_speed_min, shell_speed_max, shell_spread; uint16_t shell_lifetime_min, shell_lifetime_max; const char *source_refs; } NtDecorData;
typedef struct NtProjectileVisualData { float bullet2_fade_speed; uint16_t bullet2_fade_frames; float bullet_hit_speed; uint16_t bullet_hit_frames; float explosion_speed; uint16_t explosion_ticks, plasma_impact_ticks; float explosion_left, explosion_right, explosion_top, explosion_bottom, plasma_impact_left, plasma_impact_right, plasma_impact_top, plasma_impact_bottom; float bullet1_mask_radius, bullet2_mask_radius; const char *source_refs; } NtProjectileVisualData;
extern const NtWeaponData nt_slice_weapons[]; extern const size_t nt_slice_weapon_count;
extern const NtCharacterData nt_base_character; extern const NtDecorData nt_decor_data; extern const NtProjectileVisualData nt_projectile_visual_data;
extern const uint16_t nt_ammo_type_capacity[6];
extern const uint16_t nt_ammo_type_pickup_amount[6];
extern const float nt_special_projectile_mask_extents[3][4];
const NtWeaponData *nt_weapon_by_id(uint16_t id);
#endif
