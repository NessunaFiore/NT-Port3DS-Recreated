#ifndef NT_AREA_ATLASES_H
#define NT_AREA_ATLASES_H
#include <stddef.h>
#include <stdint.h>
typedef struct NtEnemyAtlasSprite {
    const char *name;
    uint16_t idle_frame, idle_count, walk_frame, walk_count, hurt_frame, hurt_count,
        dead_frame, dead_count, fire_frame, fire_count, tell_frame, tell_count;
    int16_t idle_origin_x, idle_origin_y;
    int16_t walk_origin_x, walk_origin_y;
    int16_t hurt_origin_x, hurt_origin_y;
    int16_t dead_origin_x, dead_origin_y;
    int16_t fire_origin_x, fire_origin_y, tell_origin_x, tell_origin_y;
} NtEnemyAtlasSprite;
typedef struct NtPropAtlasSprite {
    const char *name;
    uint16_t idle_frame, idle_count, hurt_frame, hurt_count, dead_frame, dead_count;
    int16_t idle_origin_x, idle_origin_y, hurt_origin_x, hurt_origin_y, dead_origin_x, dead_origin_y;
} NtPropAtlasSprite;
typedef struct NtAreaAtlas {
    int16_t area_id;
    const char *name;
    const char *romfs_path;
    const char *world_romfs_path;
    uint16_t floor_frame, floor_count;
    uint16_t floor_b_frame, floor_b_count;
    int16_t floor_b_origin_x, floor_b_origin_y;
    uint16_t snow_floor_frame, snow_floor_count;
    int16_t snow_floor_origin_x, snow_floor_origin_y;
    uint16_t detail_frame, detail_count;
    int16_t detail_origin_x, detail_origin_y;
    uint16_t corridor_decal_frame, corridor_decal_count;
    int16_t corridor_decal_origin_x, corridor_decal_origin_y;
    uint16_t top_decal_frame, top_decal_count;
    int16_t top_decal_origin_x, top_decal_origin_y;
    uint16_t scorch_frame, scorch_count;
    int16_t scorch_origin_x, scorch_origin_y;
    uint16_t soda_can_frame, soda_can_count;
    int16_t soda_can_origin_x, soda_can_origin_y;
    uint16_t carpet_frame, carpet_count;
    int16_t carpet_origin_x, carpet_origin_y;
    uint16_t wall_frame, wall_count;
    uint16_t wall_top_frame, wall_top_count;
    uint16_t wall_out_frame, wall_out_count;
    uint16_t wall_trans_frame, wall_trans_count;
    uint16_t floor_explo_frame, floor_explo_count;
    uint16_t debris_frame, debris_count;
    uint16_t player_frame;
    uint16_t bullet1_frame;
    uint16_t bullet2_frame;
    uint16_t bullet2_disappear_frame;
    uint16_t bullet2_disappear_count;
    uint16_t bullet_hit_frame, bullet_hit_count;
    uint16_t shell_casing_frame, shell_casing_count;
    uint16_t pickup_health_frame, pickup_health_count;
    uint16_t pickup_ammo_frame, pickup_ammo_count;
    uint16_t pickup_fade_frame, pickup_fade_count;
    uint16_t portal_spawn_frame, portal_spawn_count;
    uint16_t portal_idle_frame, portal_idle_count;
    uint16_t portal_disappear_frame, portal_disappear_count;
    int16_t shell_casing_origin_x, shell_casing_origin_y;
    int16_t bullet_hit_origin_x, bullet_hit_origin_y;
    int16_t pickup_health_origin_x, pickup_health_origin_y;
    int16_t pickup_ammo_origin_x, pickup_ammo_origin_y;
    uint16_t player_walk_frame;
    uint16_t player_walk_count;
    uint16_t player_hurt_frame;
    uint16_t player_hurt_count;
    uint16_t player_dead_frame;
    uint16_t player_dead_count;
    uint16_t ammo_bullet_frame, ammo_bullet_count, ammo_bullet_bg_frame, ammo_bullet_bg_count;
    uint16_t ammo_shell_frame, ammo_shell_count, ammo_shell_bg_frame, ammo_shell_bg_count;
    uint16_t ammo_bolt_frame, ammo_bolt_count, ammo_bolt_bg_frame, ammo_bolt_bg_count;
    uint16_t ammo_explosive_frame, ammo_explosive_count, ammo_explosive_bg_frame, ammo_explosive_bg_count;
    uint16_t ammo_energy_frame, ammo_energy_count, ammo_energy_bg_frame, ammo_energy_bg_count;
    uint16_t revolver_frame, revolver_count;
    uint16_t machinegun_frame, machinegun_count;
    uint16_t shotgun_frame, shotgun_count;
    uint16_t crossbow_frame, crossbow_count;
    uint16_t grenade_launcher_frame, grenade_launcher_count;
    uint16_t plasma_gun_frame, plasma_gun_count;
    uint16_t shovel_frame, shovel_count;
    int16_t revolver_origin_x, revolver_origin_y;
    int16_t machinegun_origin_x, machinegun_origin_y;
    int16_t shotgun_origin_x, shotgun_origin_y;
    int16_t crossbow_origin_x, crossbow_origin_y;
    int16_t grenade_launcher_origin_x, grenade_launcher_origin_y;
    int16_t plasma_gun_origin_x, plasma_gun_origin_y;
    int16_t shovel_origin_x, shovel_origin_y;
    uint16_t bolt_projectile_frame, bolt_projectile_count;
    uint16_t grenade_projectile_frame, grenade_projectile_count;
    uint16_t plasma_projectile_frame, plasma_projectile_count;
    uint16_t plasma_impact_frame, plasma_impact_count;
    uint16_t slash_projectile_frame, slash_projectile_count;
    uint16_t heavy_slash_projectile_frame, heavy_slash_projectile_count;
    uint16_t enemy_projectile1_frame, enemy_projectile1_count;
    uint16_t enemy_projectile2_frame, enemy_projectile2_count;
    uint16_t enemy_projectile3_frame, enemy_projectile3_count;
    uint16_t enemy_projectile4_frame, enemy_projectile4_count;
    uint16_t enemy_fired_maggot_frame, enemy_fired_maggot_count;
    uint16_t enemy_idpd_bullet_frame, enemy_idpd_bullet_count;
    uint16_t enemy_popo_slug_frame, enemy_popo_slug_count;
    uint16_t enemy_popo_plasma_frame, enemy_popo_plasma_count;
    uint16_t enemy_jock_rocket_frame, enemy_jock_rocket_count;
    uint16_t enemy_gold_rocket_frame, enemy_gold_rocket_count;
    uint16_t enemy_popo_rocket_frame, enemy_popo_rocket_count;
    uint16_t enemy_fireball_frame, enemy_fireball_count;
    uint16_t enemy_guardian_bullet_frame, enemy_guardian_bullet_count;
    uint16_t enemy_explo_guardian_bullet_frame, enemy_explo_guardian_bullet_count;
    uint16_t enemy_laser_frame, enemy_laser_count;
    uint16_t enemy_car_throw_frame, enemy_car_throw_count;
    uint16_t enemy_red_car_throw_frame, enemy_red_car_throw_count;
    uint16_t enemy_popo_shield_frame, enemy_popo_shield_count;
    uint16_t enemy_elite_shield_frame, enemy_elite_shield_count;
    uint16_t enemy_popo_slash_frame, enemy_popo_slash_count;
    uint16_t bandit_gun_frame, bandit_gun_count, sniper_gun_frame, sniper_gun_count;
    uint16_t melee_weapon_frame, melee_weapon_count, melee_warning_frame, melee_warning_count;
    uint16_t sniper_explosion_frame, sniper_explosion_count;
    uint16_t popo_nade_frame, popo_nade_count;
    uint16_t flak_cannon_frame, flak_cannon_count, raven_gun_frame, raven_gun_count;
    uint16_t popo_gun_frame, popo_gun_count, elite_popo_gun_frame, elite_popo_gun_count;
    uint16_t popo_slugger_frame, popo_slugger_count, energy_baton_frame, energy_baton_count;
    uint16_t popo_heavy_gun_frame, popo_heavy_gun_count, popo_plasma_minigun_frame, popo_plasma_minigun_count;
    uint16_t jungle_bandit_gun_frame, jungle_bandit_gun_count;
    uint16_t molefish_gun_frame, molefish_gun_count, molesarge_gun_frame, molesarge_gun_count;
    uint16_t necro_gun_frame, necro_gun_count, revive_circle_frame, revive_circle_count;
    uint16_t raven_lift_frame, raven_lift_count, raven_fly_frame, raven_fly_count, raven_land_frame, raven_land_count;
    uint16_t toxic_gas_frame, toxic_gas_count, popo_explo_frame, popo_explo_count;
    uint16_t idpd_portal_frame, idpd_portal_count, idpd_portal_close_frame, idpd_portal_close_count;
    uint16_t flak_bullet_frame, flak_bullet_count, big_guardian_bullet_frame, big_guardian_bullet_count;
    uint16_t popo_freak_gun_frame, popo_freak_gun_count, inspector_control_frame, inspector_control_count;
    uint16_t health_bar_frame, health_bar_count, health_fill_frame, health_fill_count;
    uint16_t exploder_explo_frame, exploder_explo_count;
    uint16_t enemy_lightning_frame, enemy_lightning_count;
    uint16_t trap_fire_frame, trap_fire_count;
    int16_t popo_freak_gun_origin_x, popo_freak_gun_origin_y;
    int16_t bandit_gun_origin_x, bandit_gun_origin_y;
    int16_t sniper_gun_origin_x, sniper_gun_origin_y;
    int16_t melee_weapon_origin_x, melee_weapon_origin_y;
    int16_t flak_cannon_origin_x, flak_cannon_origin_y, raven_gun_origin_x, raven_gun_origin_y;
    int16_t popo_gun_origin_x, popo_gun_origin_y, elite_popo_gun_origin_x, elite_popo_gun_origin_y;
    int16_t popo_slugger_origin_x, popo_slugger_origin_y, energy_baton_origin_x, energy_baton_origin_y;
    int16_t popo_heavy_gun_origin_x, popo_heavy_gun_origin_y, popo_plasma_minigun_origin_x, popo_plasma_minigun_origin_y;
    int16_t jungle_bandit_gun_origin_x, jungle_bandit_gun_origin_y;
    int16_t molefish_gun_origin_x, molefish_gun_origin_y, molesarge_gun_origin_x, molesarge_gun_origin_y;
    int16_t necro_gun_origin_x, necro_gun_origin_y, revive_circle_origin_x, revive_circle_origin_y;
    uint16_t chest_weapon_frame, chest_weapon_count, chest_weapon_big_frame, chest_weapon_big_count,
        chest_cursed_frame, chest_cursed_count, chest_cursed_big_frame, chest_cursed_big_count,
        chest_ammo_frame, chest_ammo_count, chest_ammo_mystery_frame, chest_ammo_mystery_count,
        chest_health_frame, chest_health_count, chest_giant_weapon_frame, chest_giant_weapon_count,
        mimic_frame, mimic_count, wep_mimic_frame, wep_mimic_count, super_mimic_frame, super_mimic_count,
        chest_weapon_open_frame, chest_weapon_open_count, chest_weapon_big_open_frame, chest_weapon_big_open_count,
        chest_cursed_open_frame, chest_cursed_open_count, chest_cursed_big_open_frame, chest_cursed_big_open_count,
        chest_ammo_open_frame, chest_ammo_open_count, chest_ammo_mystery_open_frame, chest_ammo_mystery_open_count,
        chest_health_open_frame, chest_health_open_count, chest_giant_weapon_open_frame, chest_giant_weapon_open_count,
        chest_fx_open_frame, chest_fx_open_count;
    int16_t chest_weapon_origin_x, chest_weapon_origin_y, chest_weapon_big_origin_x, chest_weapon_big_origin_y,
        chest_cursed_origin_x, chest_cursed_origin_y, chest_cursed_big_origin_x, chest_cursed_big_origin_y,
        chest_ammo_origin_x, chest_ammo_origin_y, chest_ammo_mystery_origin_x, chest_ammo_mystery_origin_y,
        chest_health_origin_x, chest_health_origin_y, chest_giant_weapon_origin_x, chest_giant_weapon_origin_y,
        chest_fx_open_origin_x, chest_fx_open_origin_y,
        mimic_origin_x, mimic_origin_y, wep_mimic_origin_x, wep_mimic_origin_y,
        super_mimic_origin_x, super_mimic_origin_y;
    NtEnemyAtlasSprite mimic_sprites[3];
    uint16_t enemy_sprite_offset, enemy_sprite_count;
    uint16_t prop_sprite_offset, prop_sprite_count;
} NtAreaAtlas;
typedef struct NtCharacterAtlasSprite {
    uint8_t race_id;
    uint16_t idle_frame, idle_count, walk_frame, walk_count, hurt_frame, hurt_count, dead_frame, dead_count;
    int16_t idle_origin_x, idle_origin_y, walk_origin_x, walk_origin_y, hurt_origin_x, hurt_origin_y, dead_origin_x, dead_origin_y;
} NtCharacterAtlasSprite;
typedef struct NtCharSelectAtlas {
    const char *characters_romfs_path;
    const char *charselect_romfs_path;
    uint16_t icon_frame, icon_count;
    uint16_t splat_frame;
    uint16_t portrait_frame, portrait_count;
    uint16_t crosshair_frame, crosshair_count;
    int16_t crosshair_origin_x, crosshair_origin_y;
} NtCharSelectAtlas;
extern const NtAreaAtlas nt_area_atlases[];
extern const size_t nt_area_atlas_count;
extern const NtEnemyAtlasSprite nt_area1_enemy_sprites[];
extern const size_t nt_area1_enemy_sprite_count;
extern const NtEnemyAtlasSprite nt_world_enemy_sprites[];
extern const size_t nt_world_enemy_sprite_count;
extern const NtPropAtlasSprite nt_world_prop_sprites[];
extern const size_t nt_world_prop_sprite_count;
extern const NtCharacterAtlasSprite nt_character_sprites[];
extern const size_t nt_character_sprite_count;
extern const NtCharSelectAtlas nt_charselect_atlas;
const NtAreaAtlas *nt_area_atlas_find(int area_id);
const NtEnemyAtlasSprite *nt_area1_enemy_sprite_find(const char *name);
const NtEnemyAtlasSprite *nt_area_enemy_sprite_find(int area_id, const char *name);
const NtPropAtlasSprite *nt_area_prop_sprite_find(int area_id, const char *name);
const NtEnemyAtlasSprite *nt_area_mimic_sprite_find(int area_id, const char *name);
const NtCharacterAtlasSprite *nt_character_sprite_find(uint8_t race_id);
#endif
