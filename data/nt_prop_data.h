#ifndef NT_PROP_DATA_H
#define NT_PROP_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * GML world props catalog (Hito 5, Etapa D).
 * Sources: objects/prop/Create_0.gml, scripts/scrPopProps/scrPopProps.gml,
 *          and each prop's Create_0.gml / Destroy_0.gml (cited in
 *          reports/WORLD_BUILDING_SOURCE_NOTES.md Section 6).
 */

typedef enum NtPropDestroyEffect {
    NT_PROP_FX_NONE = 0,
    NT_PROP_FX_EXPLOSION = 1,
    NT_PROP_FX_GREEN_EXPLOSION = 2,
    NT_PROP_FX_TOXIC_GAS = 3,
    NT_PROP_FX_DROP_PIZZA_HP = 4,
    NT_PROP_FX_DROP_COCOON = 5,
    NT_PROP_FX_SPAWN_FREAKS = 6,
    NT_PROP_FX_SPAWN_SNOWBANDITS = 7,
    NT_PROP_FX_WATER_MINE = 8,
    NT_PROP_FX_DEBRIS_DUST = 9,
    NT_PROP_FX_DEBRIS_SODA = 10,
    NT_PROP_FX_DEBRIS_MONEY = 11,
    NT_PROP_FX_DEBRIS_LEAVES = 12
} NtPropDestroyEffect;

typedef struct NtPropDef {
    const char *name;
    int16_t primary_area_id;
    bool destructible;
    int32_t max_hp;
    float radius;
    int16_t mask_left;
    int16_t mask_right;
    int16_t mask_top;
    int16_t mask_bottom;
    NtPropDestroyEffect on_destroy;
    const char *idle_sprite;
    const char *hurt_sprite;
    const char *dead_sprite;
} NtPropDef;

extern const NtPropDef nt_prop_defs[];
extern const size_t nt_prop_def_count;

const NtPropDef *nt_prop_def_find(const char *name);

#endif
