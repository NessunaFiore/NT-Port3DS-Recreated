#ifndef NT_ENEMY_DATA_H
#define NT_ENEMY_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef enum NtEnemyFamily {
    NT_ENEMY_FAMILY_BANDIT = 0,
    NT_ENEMY_FAMILY_MAGGOT = 1,
    NT_ENEMY_FAMILY_MAGGOT_SPAWNER = 2,
    NT_ENEMY_FAMILY_FLY = 3,
    NT_ENEMY_FAMILY_SCORPION = 4,
    NT_ENEMY_FAMILY_SNIPER = 5,
    NT_ENEMY_FAMILY_MELEE = 6,
    NT_ENEMY_FAMILY_MIMIC = 7,
    NT_ENEMY_FAMILY_CHARGER = 8,
    NT_ENEMY_FAMILY_SHOTGUNNER = 9,
    NT_ENEMY_FAMILY_EXPLODER = 10,
    NT_ENEMY_FAMILY_SPAWNER = 11,
    NT_ENEMY_FAMILY_CRYSTAL = 12,
    NT_ENEMY_FAMILY_HEAVY = 13,
    NT_ENEMY_FAMILY_TURRET = 14,
    NT_ENEMY_FAMILY_PROP = 15
} NtEnemyFamily;
typedef struct NtEnemyData {
    const char *name;
    float max_hp, melee_damage, rad_drop;
    float mask_left, mask_right, mask_top, mask_bottom;
    float weapon_angle_min, weapon_angle_max;
    float max_speed;
    int16_t primary_area_id;
    int8_t weapon_flip;
    uint8_t behavior_family;
    uint16_t dead_frame_count;
    bool selected_for_slice;
    bool enemy_object;
    const char *source_refs;
} NtEnemyData;
typedef struct NtEnemyDropData { const char *enemy_name; float pickup_chance, weapon_chance; const char *source_ref; } NtEnemyDropData;
typedef struct NtEnemySpawnChoice { const char *enemy_name; const char *condition; uint16_t branch, weight_index, weight_count, calls_per_floor; uint8_t subarea_min, subarea_max; const char *source_ref; } NtEnemySpawnChoice;
typedef struct NtWorldSpawnChoice {
    int16_t area_id;
    const char *enemy_name;
    uint16_t branch, weight_index, weight_count, calls_per_floor;
    uint8_t is_loop, is_styleb, not_last;
    uint16_t chance_num, chance_den;
    const char *source_ref;
} NtWorldSpawnChoice;
extern const uint16_t nt_area1_fish_bullet_pickup, nt_area1_fish_shell_pickup, nt_area1_hp_pickup;
extern const NtEnemyData nt_area1_enemy_data[]; extern const size_t nt_area1_enemy_count;
extern const NtEnemyDropData nt_area1_drop_data[]; extern const size_t nt_area1_drop_count;
extern const NtEnemySpawnChoice nt_area1_spawn_choices[]; extern const size_t nt_area1_spawn_choice_count;
extern const NtWorldSpawnChoice nt_world_spawn_choices[]; extern const size_t nt_world_spawn_choice_count;
#endif
