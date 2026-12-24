#ifndef NT_CHARACTER_DATA_H
#define NT_CHARACTER_DATA_H
#include <stddef.h>
#include <stdint.h>

typedef enum NtRaceId {
    NT_RACE_FISH = 1,
    NT_RACE_CRYSTAL = 2,
    NT_RACE_EYES = 3,
    NT_RACE_MELTING = 4,
    NT_RACE_PLANT = 5,
    NT_RACE_VENUZ = 6,
    NT_RACE_STEROIDS = 7,
    NT_RACE_ROBOT = 8,
    NT_RACE_CHICKEN = 9,
    NT_RACE_REBEL = 10,
    NT_RACE_HORROR = 11,
    NT_RACE_ROGUE = 12,
    NT_RACE_BIGDOG = 13,   /* not playable */
    NT_RACE_SKELETON = 14, /* Melting dying on a ReviveCircle */
    NT_RACE_FROG = 15      /* a run started with the Golden Frog Pistol */
} NtRaceId;

typedef struct NtPlayableCharacter {
    uint8_t race_id;
    const char *key;
    const char *name;
    const char *passive_desc;
    const char *active_desc;
    const char *active_label_es;
    const char *active_label_en;
    uint16_t portrait_index;
    uint16_t dead_frames;
    uint16_t dead_ticks;
    uint8_t max_hp;
    float max_speed;
    float accuracy;
    float reload_scale;
    uint16_t starter_weapon_id;
    uint16_t starter_bwep_id;
    uint8_t ability_is_hold;
    const char *source_ref;
} NtPlayableCharacter;

extern const NtPlayableCharacter nt_playable_characters[];
extern const size_t nt_playable_character_count;
const NtPlayableCharacter *nt_playable_character_by_id(uint8_t race_id);

#endif
