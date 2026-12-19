#ifndef NT_SECRET_DATA_H
#define NT_SECRET_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "nt_portal_data.h"

typedef enum NtSecretEventKind {
    NT_SEVENT_CAN_OASIS = 0,
    NT_SEVENT_PIZZA_ENTRANCE = 1,
    NT_SEVENT_CAR_VENUS = 2,
    NT_SEVENT_PROTO_STATUE = 3,
    NT_SEVENT_ICE_FLOWER = 4,
    NT_SEVENT_VAN_BOARDING = 5,
    NT_SEVENT_VENUZ_TV = 6,
    NT_SEVENT_THRONE_STATUE = 7,
    NT_SEVENT_COUNT = 8
} NtSecretEventKind;

typedef struct NtSecretRouteDef {
    int16_t area_id;
    const char *gml_macro;
    const char *name_en;
    const char *name_es;
    int16_t entry_area;       /* -1 = any / multiple */
    uint8_t entry_subarea;    /* 0 = any */
    int16_t return_area;      /* -1 = restore last_area_id/last_subarea */
    uint8_t return_subarea;   /* 0 = restore last_subarea */
    uint8_t max_subarea;      /* 1 except HQ=3 */
    uint8_t requires_loop;    /* 1 for HQ (106) */
    NtPortalKind entry_portal;
    NtPortalKind exit_portal;
    const char *source_ref;
} NtSecretRouteDef;

typedef struct NtSecretEventDef {
    NtSecretEventKind kind;
    const char *gml_object;
    const char *name_en;
    const char *name_es;
    int16_t home_area;
    uint8_t home_subarea;
    int16_t target_area;
    const char *trigger_desc_en;
    const char *trigger_desc_es;
    const char *source_ref;
} NtSecretEventDef;

extern const NtSecretRouteDef nt_secret_routes[8];
extern const size_t nt_secret_route_count;
extern const NtSecretEventDef nt_secret_events[NT_SEVENT_COUNT];

const NtSecretRouteDef *nt_secret_route_find_area(int16_t area_id);
const NtSecretRouteDef *nt_secret_route_by_index(size_t index);
const NtSecretEventDef *nt_secret_event_by_kind(uint8_t kind);

#endif
