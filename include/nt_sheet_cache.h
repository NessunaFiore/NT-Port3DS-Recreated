#ifndef NT_SHEET_CACHE_H
#define NT_SHEET_CACHE_H

#include <stdbool.h>

/* Slots for the sprite sheets of other areas' enemies (loop floors mix several areas). */
#define NT_SHEET_SLOTS 4u

/* The slot holding `id`, else a free one (when can_grow), else the least recently drawn one.
   A sheet drawn this frame or the last is never chosen: the GPU still reads it, and freeing it
   shows the wrong sprites and reloads from disk every frame. -1: nothing may be replaced. */
static inline int nt_sheet_slot(const int ids[NT_SHEET_SLOTS],
    const unsigned used[NT_SHEET_SLOTS], int id, unsigned frame, bool can_grow)
{
    int lru = -1;
    unsigned i;
    for (i = 0u; i < NT_SHEET_SLOTS; ++i)
        if (ids[i] == id) return (int)i;
    for (i = 0u; i < NT_SHEET_SLOTS && can_grow; ++i)
        if (ids[i] < 0) return (int)i;
    for (i = 0u; i < NT_SHEET_SLOTS; ++i)
        if (ids[i] >= 0 && frame - used[i] > 1u && (lru < 0 || used[i] < used[lru]))
            lru = (int)i;
    return lru;
}

#endif
