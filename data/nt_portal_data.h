#ifndef NT_PORTAL_DATA_H
#define NT_PORTAL_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Auto-generated from nt-recreated-public by tools/generate_portal_data.py (Revisión 3 Etapa C). */
typedef enum NtPortalKind {
    NT_PORTAL_CLEAR = 0,
    NT_PORTAL_EXIT_NORMAL = 1,
    NT_PORTAL_EXIT_IDPD = 2,
    NT_PORTAL_EXIT_PROTO = 3,
    NT_PORTAL_BIG = 4,
    NT_PORTAL_IDPD_SPAWN = 5,
    NT_PORTAL_VAN_SPAWN = 6,
    NT_PORTAL_KIND_COUNT = 7
} NtPortalKind;

typedef enum NtPortalState {
    NT_PORTAL_STATE_INACTIVE = 0,
    NT_PORTAL_STATE_SPAWNING = 1,
    NT_PORTAL_STATE_IDLE = 2,
    NT_PORTAL_STATE_CLOSING = 3,
    NT_PORTAL_STATE_DISAPPEARING = 4,
    NT_PORTAL_STATE_DONE = 5
} NtPortalState;

typedef struct NtPortalDef {
    NtPortalKind kind;
    const char *name;
    const char *spr_spawn;
    const char *spr_idle;
    const char *spr_disappear;
    uint8_t spawn_frames;
    uint8_t idle_frames;
    uint8_t disappear_frames;
    float anim_speed;
    float clear_half_extent;  /* PortalClear wall destruction half-size (32.0f = 64x64) */
    float shock_half_extent;  /* PortalShock prop/projectile half-size (72.0f = 144x144) */
    float attract_radius;     /* 96.0f normal, -1.0f global LOS (BigPortal), 0.0f none */
    uint16_t lifetime_ticks;  /* 5 PortalClear, 40 IDPD/Van, 0 event-driven */
    bool destroys_props;
    bool active_in_normal_run;
    const char *source_ref;
    const char *todo_note;
} NtPortalDef;

extern const NtPortalDef nt_portal_defs[NT_PORTAL_KIND_COUNT];
extern const size_t nt_portal_def_count;
const NtPortalDef *nt_portal_def_get(NtPortalKind kind);
const NtPortalDef *nt_portal_def_find(const char *name);

#endif
