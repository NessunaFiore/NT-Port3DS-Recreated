#ifndef NT_ULTRA_DATA_H
#define NT_ULTRA_DATA_H

#include <stddef.h>
#include <stdint.h>

/* All 25 Ultra Mutations for the 12 playable characters (11x2 + Horrorx3).
 * Source: scripts/scrUltras/scrUltras.gml:57-168 & objects/UltraIcon/Draw_0.gml:22-38. */
#define NT_ULTRA_COUNT 29u

typedef struct NtUltraData {
    uint8_t race_id;        /* 1..12 matching NtCharacterRaceId */
    uint8_t ultra_num;      /* 1..2 (1..3 for Horror) */
    uint8_t eg_icon_frame;  /* (race_id - 1) * 3 + (ultra_num - 1) in sprEGSkillIcon */
    const char *race_name;
    const char *name_en;
    const char *desc_en;
    const char *name_es;
    const char *desc_es;
    const char *source_ref;
} NtUltraData;

extern const NtUltraData nt_ultra_data[NT_ULTRA_COUNT];
/* The two co-op ultras (race 0): icon frame = sprCoopSkillIcon frame (ultra_num - 1). */
extern const NtUltraData nt_coop_ultras[2];

const NtUltraData *nt_ultra_find(uint8_t race_id, uint8_t ultra_num);
uint8_t nt_ultra_count_for_race(uint8_t race_id);

#endif
