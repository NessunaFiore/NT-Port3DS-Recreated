#ifndef NT_SPIRAL_H
#define NT_SPIRAL_H

/* Loading-screen spiral: SpiralCont/Create_0.gml, Step_0.gml and Spiral/Step_0.gml.
   Visual only and portable. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_SPIRAL_CAPACITY 128u /* a layer lives ~119 ticks and one is born per tick */
#define NT_SPIRAL_DEBRIS_CAPACITY 40u

typedef struct NtSpiralLayer {
    float x, y;     /* offset from the screen centre, GML pixels */
    float scale;    /* Spiral image_xscale; drawn at 10x */
    float grow;
    float angle;    /* degrees */
    bool active;
    bool round_hole; /* frame 1: SpiralCont/Destroy_0.gml */
    float lanim;     /* sprPortalLightning frame while 0 < lanim < 6 */
    float langle;    /* degrees */
    bool sounded;
} NtSpiralLayer;

/* SpiralDebris: bits of the area flying out of the tunnel. */
typedef struct NtSpiralDebris {
    float start_x, start_y, x, y;
    float dist, angle, turn, spin, rotation, scale, grow, frame;
    bool dust;   /* sprDust puff instead of an area chunk */
    bool active;
} NtSpiralDebris;

typedef struct NtSpiral {
    NtSpiralLayer layers[NT_SPIRAL_CAPACITY];
    float angle;
    uint32_t time;
    uint32_t next; /* ring slot: ascending from here is oldest to newest */
    bool proto, centred;
    bool closing; /* SpiralCont destroyed: no new layers, they rush outwards */
    NtSpiralDebris debris[NT_SPIRAL_DEBRIS_CAPACITY];
    uint32_t rng;
    bool lightning_started, debris_flyby; /* sounds requested by the last step */
} NtSpiral;

/* Area 100 uses the proto spiral, 106 the centred IDPD one. Pre-warms 150 ticks like GML. */
void nt_spiral_init(NtSpiral *spiral, int area);
void nt_spiral_step(NtSpiral *spiral);
/* End of loading: the hole in the middle grows and reveals the level. */
void nt_spiral_close(NtSpiral *spiral);
bool nt_spiral_alive(const NtSpiral *spiral);
/* Black blend of a layer: draw_sprite_ext(..., c_black, 0.8 - image_xscale). */
float nt_spiral_shade(const NtSpiralLayer *layer);

#endif
