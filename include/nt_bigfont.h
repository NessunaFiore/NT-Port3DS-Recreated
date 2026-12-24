#ifndef NT_BIGFONT_H
#define NT_BIGFONT_H

/* sprBigNameFont as scrLanguages.gml adds it (proportional, separation 2). Portable. */
#include <stdint.h>

#define NT_BIGFONT_SCALE 0.65f /* draw_text_bigname default */

typedef struct NtBigGlyph {
    uint16_t code;
    uint8_t left, width; /* opaque columns of the 40x40 frame */
} NtBigGlyph;

/* Frame index of the glyph in the UI atlas, or -1. Lowercase is folded. */
int nt_bigfont_index(uint32_t code);
const NtBigGlyph *nt_bigfont_glyph(int index);
float nt_bigfont_width(const char *utf8, float scale);
/* Next code point of an UTF-8 string (1 and 2 byte sequences). */
uint32_t nt_bigfont_next(const char **text);

#endif
