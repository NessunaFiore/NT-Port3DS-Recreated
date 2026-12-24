#include "nt_route.h"

void nt_route_update(NtRoute *route, int area, int subarea, unsigned loop, uint32_t run_ticks)
{
    NtRoutePoint *last;
    if (!route) return;
    if (run_ticks < route->last_ticks) route->count = 0u;
    route->last_ticks = run_ticks;
    if (area < 1 || area > 255 || subarea < 0 || subarea > 255) return;
    last = route->count ? &route->point[route->count - 1u] : 0;
    if (last && last->area == area && last->subarea == subarea && last->loop == loop) return;
    if (route->count >= NT_ROUTE_CAPACITY) { /* very long runs forget the oldest */
        unsigned i;
        for (i = 1u; i < route->count; ++i) route->point[i - 1u] = route->point[i];
        --route->count;
    }
    last = &route->point[route->count++];
    last->area = (uint8_t)area;
    last->subarea = (uint8_t)subarea;
    last->loop = (uint16_t)loop;
}

int nt_route_x(int area, int subarea, int previous_x)
{
    /* Areas before this one: the odd ones have three levels, the even ones a single one. */
    const int odd = area / 2, even = (area - 1) / 2;
    if (area >= 100) return previous_x;
    return (odd * 3 + even + (subarea - 1)) * NT_ROUTE_SEGMENT;
}
