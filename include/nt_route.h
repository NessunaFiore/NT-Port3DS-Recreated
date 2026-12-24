#ifndef NT_ROUTE_H
#define NT_ROUTE_H

/* Levels visited in this run and their place on the road map (scripts/scrDrawRoadmap). */
#include <stdint.h>

#define NT_ROUTE_CAPACITY 64u
#define NT_ROUTE_SEGMENT 9     /* GML pixels per level */
#define NT_ROUTE_LEVELS 15     /* areas 1..7: three levels in the odd ones */

typedef struct NtRoutePoint { uint8_t area, subarea; uint16_t loop; } NtRoutePoint;

typedef struct NtRoute {
    NtRoutePoint point[NT_ROUTE_CAPACITY];
    unsigned count;
    uint32_t last_ticks; /* run clock: going backwards means a new run */
} NtRoute;

void nt_route_update(NtRoute *route, int area, int subarea, unsigned loop, uint32_t run_ticks);
/* GML pixels from the start of the map; secret areas (>= 100) stay below the previous x. */
int nt_route_x(int area, int subarea, int previous_x);

#endif
