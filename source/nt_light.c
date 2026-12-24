#include "nt_light.h"
#include <math.h>
#include <stddef.h>

bool nt_area_is_dark(int area)
{
    return area != 0 && area != 106 && area % 2 == 0;
}

void nt_light_reset(NtLightList *list, float base)
{
    if (!list) return;
    list->count = 0u;
    list->base = base;
}

void nt_light_add(NtLightList *list, float x, float y, float inner, float outer)
{
    NtLight *light;
    if (!list || list->count >= NT_LIGHT_CAPACITY) return;
    light = &list->lights[list->count++];
    light->x = x;
    light->y = y;
    light->inner = inner;
    light->outer = outer > inner ? outer : inner;
}

float nt_light_darkness(const NtLightList *list, float x, float y)
{
    float darkness;
    unsigned i;
    if (!list) return 0.0f;
    darkness = list->base;
    for (i = 0u; i < list->count; ++i) {
        const NtLight *l = &list->lights[i];
        const float dx = x - l->x, dy = y - l->y, d2 = dx * dx + dy * dy;
        if (d2 <= l->inner * l->inner) return 0.0f;
        if (d2 <= l->outer * l->outer && darkness > 0.5f) darkness = 0.5f;
    }
    return darkness;
}

typedef struct Edge { float x; int inner, outer; } Edge;

static void push_edge(Edge *edges, unsigned *count, float x, int inner, int outer)
{
    unsigned i = (*count)++;
    while (i && edges[i - 1u].x > x) { /* insertion sort: few circles touch a row */
        edges[i] = edges[i - 1u];
        --i;
    }
    edges[i].x = x;
    edges[i].inner = inner;
    edges[i].outer = outer;
}

unsigned nt_light_row(const NtLightList *list, float y, float width, NtLightSpan *out, unsigned max)
{
    static Edge edges[NT_LIGHT_CAPACITY * 4u]; /* static: too big for the 3DS stack */
    unsigned count = 0u, spans = 0u, i;
    int inner = 0, outer = 0;
    float from = 0.0f;
    if (!list || !out || !max) return 0u;
    for (i = 0u; i < list->count; ++i) {
        const NtLight *l = &list->lights[i];
        const float dy = y - l->y;
        float half;
        if (l->outer <= 0.0f || dy >= l->outer || dy <= -l->outer) continue;
        half = sqrtf(l->outer * l->outer - dy * dy);
        push_edge(edges, &count, l->x - half, 0, 1);
        push_edge(edges, &count, l->x + half, 0, -1);
        if (l->inner <= 0.0f || dy >= l->inner || dy <= -l->inner) continue;
        half = sqrtf(l->inner * l->inner - dy * dy);
        push_edge(edges, &count, l->x - half, 1, 0);
        push_edge(edges, &count, l->x + half, -1, 0);
    }
    for (i = 0u; i <= count && from < width; ++i) {
        float to = i < count ? edges[i].x : width;
        const float darkness = inner > 0 ? 0.0f :
            (outer > 0 && list->base > 0.5f ? 0.5f : list->base);
        if (to > width) to = width;
        if (to > from) {
            if (darkness > 0.0f) {
                if (spans && out[spans - 1u].x1 == from && out[spans - 1u].darkness == darkness) {
                    out[spans - 1u].x1 = to;
                } else if (spans < max) {
                    out[spans].x0 = from;
                    out[spans].x1 = to;
                    out[spans].darkness = darkness;
                    ++spans;
                }
            }
            from = to;
        }
        if (i < count) {
            inner += edges[i].inner;
            outer += edges[i].outer;
        }
    }
    return spans;
}
