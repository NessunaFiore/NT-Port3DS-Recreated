#include "nt_bigfont.h"
#include <stddef.h>

/* Order is the frame order of the sprite; the first entry is the space. */
static const NtBigGlyph glyphs[] = {
    {0x0020u, 5u, 15u},
    {0x002Eu, 16u, 7u},
    {0x0041u, 7u, 23u},
    {0x0042u, 8u, 20u},
    {0x0043u, 8u, 23u},
    {0x0044u, 9u, 23u},
    {0x0045u, 8u, 23u},
    {0x0046u, 8u, 24u},
    {0x0047u, 6u, 29u},
    {0x0048u, 7u, 27u},
    {0x0049u, 16u, 9u},
    {0x004Au, 5u, 19u},
    {0x004Bu, 8u, 22u},
    {0x004Cu, 10u, 19u},
    {0x004Du, 7u, 25u},
    {0x004Eu, 10u, 19u},
    {0x004Fu, 8u, 23u},
    {0x0050u, 9u, 21u},
    {0x0051u, 8u, 24u},
    {0x0052u, 10u, 19u},
    {0x0053u, 10u, 19u},
    {0x0054u, 8u, 23u},
    {0x0055u, 7u, 24u},
    {0x0056u, 9u, 21u},
    {0x0057u, 5u, 30u},
    {0x0058u, 6u, 28u},
    {0x0059u, 8u, 23u},
    {0x005Au, 7u, 24u},
    {0x0021u, 15u, 8u},
    {0x003Au, 16u, 5u},
    {0x0027u, 7u, 6u},
    {0x002Fu, 9u, 15u},
    {0x003Fu, 11u, 19u},
    {0x00A1u, 15u, 8u},
    {0x00BFu, 10u, 19u},
    {0x00C1u, 7u, 23u},
    {0x00C0u, 7u, 23u},
    {0x00C4u, 7u, 23u},
    {0x00C2u, 7u, 23u},
    {0x00C3u, 7u, 23u},
    {0x0226u, 7u, 23u},
    {0x00C6u, 2u, 36u},
    {0x00C7u, 8u, 23u},
    {0x00C9u, 8u, 23u},
    {0x00C8u, 8u, 23u},
    {0x0401u, 8u, 23u},
    {0x00CAu, 8u, 23u},
    {0x011Eu, 6u, 29u},
    {0x00CDu, 16u, 10u},
    {0x00CCu, 14u, 11u},
    {0x0407u, 11u, 17u},
    {0x00CEu, 14u, 11u},
    {0x00D1u, 10u, 19u},
    {0x00D3u, 8u, 23u},
    {0x00D2u, 8u, 23u},
    {0x00D6u, 8u, 23u},
    {0x00D4u, 8u, 23u},
    {0x0152u, 1u, 38u},
    {0x015Eu, 10u, 19u},
    {0x00DAu, 7u, 24u},
    {0x00D9u, 7u, 24u},
    {0x00DCu, 7u, 24u},
    {0x00DBu, 7u, 24u},
    {0x0178u, 8u, 23u},
    {0x00DFu, 7u, 24u},
    {0x0130u, 15u, 10u},
    {0x015Au, 10u, 19u},
    {0x0104u, 7u, 24u},
    {0x0106u, 8u, 23u},
    {0x0118u, 8u, 23u},
    {0x0141u, 6u, 23u},
    {0x0143u, 10u, 19u},
    {0x0179u, 7u, 24u},
    {0x017Bu, 7u, 24u},
    {0x00D5u, 8u, 23u},
    /* Cyrillic A..YA and the Ukrainian I */
    {0x0410u, 7u, 23u},
    {0x0411u, 8u, 20u},
    {0x0412u, 8u, 20u},
    {0x0413u, 8u, 19u},
    {0x0414u, 7u, 27u},
    {0x0415u, 8u, 23u},
    {0x0416u, 5u, 30u},
    {0x0417u, 10u, 18u},
    {0x0418u, 10u, 19u},
    {0x0419u, 10u, 19u},
    {0x041Au, 8u, 22u},
    {0x041Bu, 5u, 29u},
    {0x041Cu, 7u, 25u},
    {0x041Du, 7u, 27u},
    {0x041Eu, 8u, 23u},
    {0x041Fu, 9u, 25u},
    {0x0420u, 9u, 21u},
    {0x0421u, 8u, 23u},
    {0x0422u, 8u, 23u},
    {0x0423u, 9u, 21u},
    {0x0424u, 6u, 28u},
    {0x0425u, 6u, 28u},
    {0x0426u, 6u, 27u},
    {0x0427u, 8u, 24u},
    {0x0428u, 4u, 32u},
    {0x0429u, 4u, 33u},
    {0x042Au, 0u, 28u},
    {0x042Bu, 5u, 29u},
    {0x042Cu, 7u, 21u},
    {0x042Du, 9u, 26u},
    {0x042Eu, 4u, 32u},
    {0x042Fu, 10u, 19u},
    {0x0406u, 16u, 9u},
};
#define GLYPH_COUNT ((int)(sizeof(glyphs) / sizeof(glyphs[0])))

int nt_bigfont_index(uint32_t code)
{
    int i;
    if ((code >= 'a' && code <= 'z') || (code >= 0xE0u && code <= 0xFEu && code != 0xF7u) ||
        (code >= 0x430u && code <= 0x44Fu)) code -= 32u;
    else if (code == 0x451u || code == 0x456u || code == 0x457u) code -= 80u;
    else if (code == 0x153u) code = 0x152u;
    for (i = 0; i < GLYPH_COUNT; ++i)
        if (glyphs[i].code == code) return i;
    return -1;
}

const NtBigGlyph *nt_bigfont_glyph(int index)
{
    return index >= 0 && index < GLYPH_COUNT ? &glyphs[index] : NULL;
}

uint32_t nt_bigfont_next(const char **text)
{
    const unsigned char *p = (const unsigned char *)*text;
    uint32_t code = *p;
    if (!code) return 0u;
    if ((code & 0xE0u) == 0xC0u && p[1]) {
        code = ((code & 0x1Fu) << 6) | (p[1] & 0x3Fu);
        p += 2;
    } else {
        ++p;
    }
    *text = (const char *)p;
    return code;
}

float nt_bigfont_width(const char *utf8, float scale)
{
    float width = 0.0f;
    uint32_t code;
    while (utf8 && (code = nt_bigfont_next(&utf8)) != 0u) {
        const NtBigGlyph *glyph = nt_bigfont_glyph(nt_bigfont_index(code));
        width += (float)(glyph ? glyph->width + 2u : 12u) * scale;
    }
    return width;
}
