#ifndef NT_CROWN_DATA_H
#define NT_CROWN_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum NtCrownId {
    NT_CROWN_RANDOM     = 0,
    NT_CROWN_NONE       = 1,
    NT_CROWN_DEATH      = 2,
    NT_CROWN_LIFE       = 3,
    NT_CROWN_HASTE      = 4,
    NT_CROWN_GUNS       = 5,
    NT_CROWN_HATRED     = 6,
    NT_CROWN_BLOOD      = 7,
    NT_CROWN_DESTINY    = 8,
    NT_CROWN_LOVE       = 9,
    NT_CROWN_LUCK       = 10,
    NT_CROWN_CURSES     = 11,
    NT_CROWN_RISK       = 12,
    NT_CROWN_PROTECTION = 13,
    NT_CROWN_COUNT      = 14
} NtCrownId;

typedef struct NtCrownData {
    uint8_t id;
    uint8_t loop_only; /* 0 = L0+ (2..7), 1 = L1+ (8..13) */
    const char *gml_name;
    const char *name_en;
    const char *name_es;
    const char *desc_en;
    const char *desc_es;
} NtCrownData;

extern const NtCrownData nt_crown_table[NT_CROWN_COUNT];

const NtCrownData *nt_crown_by_id(uint8_t id);
bool nt_crown_is_available_for_loop(uint8_t id, uint32_t loops);

#ifdef __cplusplus
}
#endif

#endif
