#ifndef NT_WORLD_TILES_H
#define NT_WORLD_TILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Dual-grid world tile metadata (Hito 5, Etapa B).
 *
 * GML sources:
 * - Floor (32x32): objects/Floor/Create_0.gml:8-43, objects/FloorMaker/Create_0.gml:3
 * - Wall (16x16): scripts/macros_general/macros_general.gml:49-65, objects/Wall/Create_0.gml:6-34
 * - TopSmall (16x16): scripts/macros_general/macros_general.gml:67-80, objects/Top/Create_0.gml:11-16, objects/TopSmall/Create_0.gml:1-18
 * - Wall outline crop (l,r,w,h): scripts/macros_general/macros_general.gml:108-127, objects/SubTopCont/Draw_0.gml:15-28
 * - Area background color: scripts/scrArea/scrArea.gml:103-123
 */

enum {
    NT_SUB_EMPTY = 0,       /* Outside level: only scrAreaGetBackroundColor is shown */
    NT_SUB_FLOOR = 1,       /* Covered by a 32x32 Floor cell */
    NT_SUB_WALL = 2,        /* Solid 16x16 Wall (sprWall*Bot + sprWall*Top + sprWall*Out) */
    NT_SUB_TOP_SMALL = 3,   /* Exterior 16x16 TopSmall ring (sprWall*Trans) */
    NT_SUB_FLOOR_EXPLO = 4  /* Destroyed 16x16 Wall -> walkable FloorExplo (Etapa E) */
};

/* floor_meta bit layout (one byte per 32x32 cell) */
enum {
    NT_FLOOR_META_FRAME_MASK = 0x07u, /* bits 0..2: image_index (0..7) */
    NT_FLOOR_META_STYLEB_BIT = 0x08u  /* bit 3: styleb (1 = sprFloor<area>B) */
};

/* sub_meta bit layout (one byte per 16x16 subcell) */
enum {
    NT_SUB_META_FRAME_MASK = 0x07u,   /* bits 0..2: Wall image_index (0..7) */
    NT_SUB_META_OUT_SHIFT = 3u,       /* bits 3..5: Wall outindex (0..7) */
    NT_SUB_META_OUT_MASK = 0x38u,
    NT_SUB_META_BOT_VIS_BIT = 0x40u,  /* bit 6: Wall visible (Floor/FloorExplo at y+16) */
    NT_SUB_META_TOP_HI_BIT = 0x80u    /* bit 7: +8 tier for 12-frame WallTop (Wall/Create_0.gml:29) */
};

typedef struct NtWorldTiles {
    uint16_t width;      /* 32x32 floor grid width */
    uint16_t height;     /* 32x32 floor grid height */
    uint16_t sub_width;  /* 16x16 subcell grid width (width * 2) */
    uint16_t sub_height; /* 16x16 subcell grid height (height * 2) */
    int16_t area_id;
    uint8_t subarea;
    uint8_t *floor_meta; /* capacity >= width * height */
    uint8_t *sub_kind;   /* capacity >= (width * 2) * (height * 2) */
    uint8_t *sub_meta;   /* capacity >= (width * 2) * (height * 2) */
    /* Tight pixel bounds covering all Floor + Wall + TopSmall subcells */
    int32_t bounds_min_x;
    int32_t bounds_min_y;
    int32_t bounds_max_x;
    int32_t bounds_max_y;
} NtWorldTiles;

typedef struct NtWallOutlineRect {
    uint8_t l; /* source x offset in 24x24 sprWall*Out (0 or 4) */
    uint8_t r; /* source y offset in 24x24 sprWall*Out (0 or 4) */
    uint8_t w; /* cropped width (16, 20, or 24) */
    uint8_t h; /* cropped height (16, 20, or 24) */
} NtWallOutlineRect;

/*
 * Builds floor_meta (32x32), sub_kind (16x16), and sub_meta (16x16) from a
 * levelgen 32x32 tile map (NT_TILE_FLOOR cells). All buffers are caller-owned
 * static memory (no heap allocation).
 */
bool nt_world_tiles_build(NtWorldTiles *wt,
    const uint8_t *tiles_32, uint16_t width, uint16_t height,
    int16_t area_id, uint8_t subarea, uint32_t seed,
    uint8_t *floor_meta, size_t floor_meta_cap,
    uint8_t *sub_kind, size_t sub_kind_cap,
    uint8_t *sub_meta, size_t sub_meta_cap);

/* Replaces the block approximation of styleb with the cells the FloorMakers laid
 * (NT_CANDIDATE_STYLEB). Areas without styleb stay plain. */
void nt_world_tiles_apply_styleb(NtWorldTiles *wt, const uint8_t *candidate_flags);

/* Recomputes NT_SUB_META_BOT_VIS_BIT for a single 16x16 subcell (or whole grid). */
void nt_world_tiles_refresh_bot_visible(NtWorldTiles *wt, int sx, int sy);

/* Returns true if (sx, sy) is in bounds and equals NT_SUB_WALL. */
bool nt_world_sub_is_wall(const NtWorldTiles *wt, int sx, int sy);

/* Returns true if (sx, sy) is walkable (NT_SUB_FLOOR or NT_SUB_FLOOR_EXPLO). */
bool nt_world_sub_is_walkable(const NtWorldTiles *wt, int sx, int sy);

/*
 * Exact GML mcr_wall_update_lrwh (scripts/macros_general/macros_general.gml:108-127)
 * for a 16x16 Wall at subcell (sx, sy).
 * Draw at (sx * 16 - 4 + rect.l, sy * 16 - 12 + rect.r).
 */
NtWallOutlineRect nt_world_wall_lrwh(const NtWorldTiles *wt, int sx, int sy);

/*
 * Exact GML scrAreaGetBackroundColor (scripts/scrArea/scrArea.gml:60-89).
 * Outputs standard 8-bit RGB channels.
 */
void nt_world_area_bg_color(int16_t area_id, uint8_t *out_r, uint8_t *out_g, uint8_t *out_b);

/*
 * Computes WallTop sprite frame index for a 16x16 Wall subcell, supporting
 * 12-frame WallTop sprites (Labs 6, Vault 100, Cursed Caves 104) via
 * NT_SUB_META_TOP_HI_BIT (Wall/Create_0.gml:25-30).
 */
unsigned nt_world_sub_top_frame(uint8_t sub_meta, unsigned top_count);

/*
 * Wall/Create_0.gml:21-27: topindex is rolled on its own (1/200 -> 3, else choose(0 x7, 1, 2) +
 * choose(0, 4, 8)), independent of the front frame. The roll is a hash of the cell so no
 * extra storage is needed; indices past the sprite wrap like GameMaker's image_index.
 */
unsigned nt_world_sub_top_frame_at(int sx, int sy, unsigned top_count);

/*
 * Places GML small interior 16x16 Wall obstacles (scrPopProps.gml:11-32) with
 * NOWALLSHEREPLEASE 1-cell spacing, plus HQ 106-3's 4 interior Wall pillars
 * (FloorMaker/Create_0.gml:85-88). Refreshes NT_SUB_META_BOT_VIS_BIT.
 */
unsigned nt_world_tiles_add_small_walls(NtWorldTiles *wt,
    const uint8_t *tiles_32, float start_x, float start_y,
    uint8_t max_subarea, uint16_t loops, uint32_t seed);

/*
 * Clamps camera top-left (cam_x, cam_y) to the level's Floor/Wall/TopSmall
 * bounds so no unintended empty margin is scrolled into view when the level
 * is larger than the viewport (400x240 on 3DS top screen).
 */
void nt_world_clamp_camera(const NtWorldTiles *wt,
    float view_w, float view_h, float *cam_x, float *cam_y);

/*
 * Exact GML scrWallDestroy + FloorExplo/Create_0.gml:1-60 (Etapa E):
 * - Turns 16x16 NT_SUB_WALL at (sx, sy) into NT_SUB_FLOOR_EXPLO (keeps outer 1-cell border).
 * - Seals any NT_SUB_EMPTY / NT_SUB_TOP_SMALL in the 8 surrounding 16x16 cells into NT_SUB_WALL.
 * - Expands NT_SUB_TOP_SMALL around the newly created walls.
 * - Refreshes NT_SUB_META_BOT_VIS_BIT on all neighbors within [-2..2].
 * Returns true if a wall was destroyed.
 */
bool nt_world_tiles_destroy_wall(NtWorldTiles *wt, int sx, int sy, uint32_t seed);

/*
 * Destroys all 16x16 NT_SUB_WALL subcells within radius of (world_x, world_y).
 * Optionally synchronizes legacy 32x32 tiles_32 (sets NT_TILE_WALL -> NT_TILE_FLOOR
 * if any subcell becomes FloorExplo). Returns count of destroyed 16x16 walls.
 */
unsigned nt_world_tiles_destroy_radius(NtWorldTiles *wt, uint8_t *tiles_32,
    float world_x, float world_y, float radius, uint32_t seed);

/*
 * Exact GML PortalClear (objects/GenCont/Destroy_0.gml:61-69,
 * objects/PortalClear/Collision_Wall.gml:4, sprites/sprPortalClear/sprPortalClear.yy):
 * Destroys every 16x16 NT_SUB_WALL whose AABB intersects the square
 * [world_x - half_extent, world_x + half_extent) x [world_y - half_extent, world_y + half_extent)
 * (default half_extent = 32.0f for 64x64 sprPortalClear), reusing nt_world_tiles_destroy_wall().
 * Keeps outer 1-subcell border sealed so the void can never open.
 */
unsigned nt_world_tiles_portal_clear(NtWorldTiles *wt, uint8_t *tiles_32,
    float world_x, float world_y, float half_extent, uint32_t seed);

/*
 * Exact GML Player/Step_0.gml:587-605 floor friction:
 * - Caves (4) & Cursed Caves (104) styleb spider webs: 2.0f
 * - Frozen City (5) styleb ice: 0.1f
 * - Normal floor: 0.45f
 */
float nt_world_tiles_floor_friction(const NtWorldTiles *wt, float world_x, float world_y);

#endif
