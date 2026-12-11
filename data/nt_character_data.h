#ifndef NT_CHARACTER_DATA_H
#define NT_CHARACTER_DATA_H
#include <stddef.h>
#include <stdint.h>
typedef struct NtPlayableCharacter {
    uint8_t race_id;
    const char *key;
    const char *name;
    const char *passive_desc;
    const char *active_desc;
    uint16_t portrait_index;
    uint16_t dead_frames;
    uint16_t dead_ticks;
    const char *source_ref;
} NtPlayableCharacter;
extern const NtPlayableCharacter nt_playable_characters[];
extern const size_t nt_playable_character_count;
const NtPlayableCharacter *nt_playable_character_by_id(uint8_t race_id);
#endif
