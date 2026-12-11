#ifndef NT3DS_SLICE_SPRITES_H
#define NT3DS_SLICE_SPRITES_H
#include <stdint.h>
typedef enum Nt3dsSliceSprite {
    NT3DS_SPRITE_FLOOR = 0,
    NT3DS_SPRITE_WALL = 1,
    NT3DS_SPRITE_PLAYER = 2,
    NT3DS_SPRITE_ENEMY = 3,
    NT3DS_SPRITE_COUNT
} Nt3dsSliceSprite;
typedef struct Nt3dsSpriteCoord { uint16_t frame_index, width, height; int16_t origin_x, origin_y; } Nt3dsSpriteCoord;
static const Nt3dsSpriteCoord nt3ds_slice_coords[NT3DS_SPRITE_COUNT] = {
    {0, 32, 32, 0, 0},
    {1, 16, 16, 0, 0},
    {2, 24, 24, 12, 12},
    {3, 24, 24, 12, 12},
};
#endif
