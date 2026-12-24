#ifndef NT_CAMP_H
#define NT_CAMP_H

/* Character select area (scripts/scrCampfireMenuCreate + GenCont/Create_0.gml:20-29).
   Portable: floor layout, scattered mutants, decoration and the camera. */
#include <stdbool.h>
#include <stdint.h>

#define NT_CAMP_SIZE 24 /* floor cells of 32x32 px per side */
#define NT_CAMP_CHARS 12
#define NT_CAMP_CHICKEN 8u /* race id 9 */
#define NT_CAMP_CACTI 8
#define NT_CAMP_BONES 12
#define NT_CAMP_FIRE_X 384.0f
#define NT_CAMP_FIRE_Y 384.0f

typedef struct NtCampProp { float x, y; uint8_t variant; } NtCampProp;

typedef struct NtCamp {
    uint8_t floor[NT_CAMP_SIZE * NT_CAMP_SIZE];
    float x[NT_CAMP_CHARS], y[NT_CAMP_CHARS]; /* index = race id - 1 */
    NtCampProp cactus[NT_CAMP_CACTI];
    NtCampProp bones[NT_CAMP_BONES]; /* variant 1 = mirrored */
    unsigned cactus_count, bones_count;
    float fire_x, fire_y; /* moves a little every visit */
    float tv_x, tv_y;     /* Chicken's TV, 32 px in front of them */
    float cam_x, cam_y; /* centre of the view */
    uint32_t rng;
} NtCamp;

void nt_camp_generate(NtCamp *camp, uint32_t seed);
bool nt_camp_is_floor(const NtCamp *camp, float x, float y);
/* Room for a mutant: its whole body stays off the walls (and their tops). */
bool nt_camp_is_clear(const NtCamp *camp, float x, float y);
/* Camera on a character: snap, or one 30 Hz tick of Menu/Step_1's t_lerp(0.1). */
void nt_camp_focus(NtCamp *camp, unsigned index);
void nt_camp_step(NtCamp *camp, unsigned index);

#endif
