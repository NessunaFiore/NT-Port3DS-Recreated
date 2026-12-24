#ifndef NT3DS_LANGUAGE_H
#define NT3DS_LANGUAGE_H

#include <stdbool.h>
#include <stddef.h>

typedef enum NtLanguage { NT_LANGUAGE_ES = 0, NT_LANGUAGE_EN = 1,
    NT_LANGUAGE_FR = 2, NT_LANGUAGE_IT = 3, NT_LANGUAGE_PT = 4, NT_LANGUAGE_RU = 5,
    NT_LANGUAGE_COUNT = 6 } NtLanguage;
/* This table is Spanish/English: every other language reads the English column.
   Translated menu texts live in data/nt_strings.c. */
typedef enum NtLanguageText {
    NT_TEXT_PICK_LANGUAGE = 0,
    NT_TEXT_SPANISH,
    NT_TEXT_ENGLISH,
    NT_TEXT_CONFIRM,
    NT_TEXT_SELECTOR_HINT,
    NT_TEXT_GALLERY_HINT,
    NT_TEXT_DEATH_RESTART,
    NT_TEXT_START_MODE_TITLE,
    NT_TEXT_START_GAME,
    NT_TEXT_DEBUG_MAP,
    NT_TEXT_DEBUG_CELL_HINT,
    NT_TEXT_DEBUG_RESET_HINT,
    NT_TEXT_DEBUG_TITLE,
    NT_TEXT_DEBUG_FIRE_HINT,
    NT_TEXT_SPRITE_GALLERY,
    NT_TEXT_DEBUG_RUN,
    NT_TEXT_PAUSED,
    NT_TEXT_CONTROLS_NORMAL,
    NT_TEXT_CONTROLS_DEBUG,
    NT_TEXT_COUNT
} NtLanguageText;

typedef struct NtLanguageTextEntry {
    const char *es;
    const char *en;
} NtLanguageTextEntry;

/* UI-only build localization; this table is not sourced from the GML. */
extern const NtLanguageTextEntry nt_language_text[NT_TEXT_COUNT];
const char *nt_language_get(NtLanguage language, NtLanguageText key);
NtLanguage nt_language_move(NtLanguage current, int direction);
size_t nt_language_max_line_chars(const char *text);
const char *nt_language_ammo_label(NtLanguage language, unsigned type);

#endif
