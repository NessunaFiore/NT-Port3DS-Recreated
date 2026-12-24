#ifndef NT_LIGHT_H
#define NT_LIGHT_H

/* Darkness of even areas (objects/TopCont/Create_0.gml:7-11, scripts/scrDarkness).
   Portable: hard-edged circles like draw_circle, resolved one screen row at a time. */
#include <stdbool.h>

#define NT_LIGHT_CAPACITY 160u
#define NT_LIGHT_SPAN_CAPACITY 96u

typedef struct NtLight { float x, y, inner, outer; } NtLight;
typedef struct NtLightList {
    NtLight lights[NT_LIGHT_CAPACITY];
    unsigned count;
    float base; /* 1 = black (c_white subtracted), 0.5 = dim (Eyes or no player) */
} NtLightList;
typedef struct NtLightSpan { float x0, x1, darkness; } NtLightSpan;

bool nt_area_is_dark(int area);
void nt_light_reset(NtLightList *list, float base);
/* inner: fully lit radius (black circle, 0 = none); outer: half-lit radius (gray circle). */
void nt_light_add(NtLightList *list, float x, float y, float inner, float outer);
float nt_light_darkness(const NtLightList *list, float x, float y);
/* Dark parts of the row y between 0 and width; returns the number of spans (<= max). */
unsigned nt_light_row(const NtLightList *list, float y, float width, NtLightSpan *out, unsigned max);

#endif
