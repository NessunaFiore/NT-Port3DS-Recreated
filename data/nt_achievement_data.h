#ifndef NT_ACHIEVEMENT_DATA_H
#define NT_ACHIEVEMENT_DATA_H

#include <stdint.h>

#define NT_ACHIEVEMENT_COUNT 44

typedef struct NtAchievementText {
    uint8_t hidden;           /* chiev_hide */
    const char *name[6];      /* EN ES FR IT PT RU */
    const char *text[6];
} NtAchievementText;

typedef struct NtUnlockText { /* skin 0 the mutant, 1 its B skin, 2 Hard Mode */
    uint8_t race, skin;
    const char *title[6];
    const char *text[6];
} NtUnlockText;

extern const NtAchievementText nt_achievements[NT_ACHIEVEMENT_COUNT];
extern const NtUnlockText nt_unlock_texts[];
extern const unsigned nt_unlock_text_count;

#endif
