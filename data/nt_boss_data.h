#ifndef NT_BOSS_DATA_H
#define NT_BOSS_DATA_H

#include <stddef.h>
#include <stdint.h>

typedef enum NtBossId {
    NT_BOSS_BANDIT = 0,
    NT_BOSS_SCRAP = 1,
    NT_BOSS_LIL_HUNTER = 2,
    NT_BOSS_FROG_QUEEN = 3,
    NT_BOSS_HYPER_CRYSTAL = 4,
    NT_BOSS_TECHNOMANCER = 5,
    NT_BOSS_NOTHING = 6,
    NT_BOSS_NOTHING2 = 7,
    NT_BOSS_VAN = 8,
    NT_BOSS_HOSTILE_HORROR = 9,
    NT_BOSS_LAST = 10,
    NT_BOSS_COUNT = 11
} NtBossId;

typedef struct NtBossData {
    uint8_t id;
    const char *gml_name;
    const char *name_en;
    const char *name_es;
    int home_area;
    int home_subarea;
    uint8_t loop_only;
    uint8_t is_loop_entity; /* Van / HostileHorror */
    uint16_t base_hp;
    float loop_hp_divisor;  /* ceil(base_hp * (1 + loops / divisor)); 0 = fixed */
    uint16_t raddrop;
    uint8_t contact_damage;
    float hit_radius;
    float bbox_left;
    float bbox_right;
    float bbox_top;
    float bbox_bottom;
    float move_speed;
    uint8_t atlas_sheet;    /* 0 = nt3ds_bosses, 1 = nt3ds_bosses_throne, 2 = nt3ds_bosses_g1 */
} NtBossData;

extern const NtBossData nt_boss_table[NT_BOSS_COUNT];

const NtBossData *nt_boss_by_id(uint8_t id);
const NtBossData *nt_boss_by_gml_name(const char *gml_name);
uint16_t nt_boss_scaled_hp(uint8_t id, uint32_t loops);

#endif
