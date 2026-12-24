#include "nt_world_tiles.h"
#include "nt_levelgen.h"
#include "nt_rng.h"
#include <string.h>

static uint8_t nt_roll_floor_frame(NtRng *rng) {
    /* Floor/Create_0.gml:8-13: random(500) < 1 -> 3 else choose(0x7, 1, 2) + choose(0, 4) */
    uint32_t r;
    uint8_t base;
    uint8_t off;
    if (nt_rng_bounded(rng, 500u) == 0u) {
        return 3u;
    }
    r = nt_rng_bounded(rng, 9u);
    base = (r < 7u) ? 0u : (r == 7u ? 1u : 2u);
    off = (nt_rng_bounded(rng, 2u) == 0u) ? 0u : 4u;
    return (uint8_t)((base + off) & 7u);
}

static uint8_t nt_roll_wall_frame(NtRng *rng, bool *out_top_hi) {
    /*
     * Wall/Create_0.gml:16-30:
     *   if (random(150) < 1) image_index = 3; else image_index = choose(0x7, 1, 2);
     *   image_index += choose(0, 4);  // -> 0..7 (frame 7 = 3 + 4!)
     *   topindex = (random(200) < 1) ? 3 : choose(0x7, 1, 2) + choose(0, 4, 8);
     * For 12-frame WallTop (Labs 6, Vault 100, Cursed Caves 104), bit 7 encodes +8 tier (1/3).
     */
    uint8_t base;
    uint8_t off;
    if (nt_rng_bounded(rng, 150u) == 0u) {
        base = 3u;
    } else {
        uint32_t r = nt_rng_bounded(rng, 9u);
        base = (r < 7u) ? 0u : (r == 7u ? 1u : 2u);
    }
    off = (nt_rng_bounded(rng, 2u) == 0u) ? 0u : 4u;
    if (out_top_hi) {
        *out_top_hi = (nt_rng_bounded(rng, 3u) == 0u);
    }
    return (uint8_t)((base + off) & 7u);
}

static uint8_t nt_roll_wall_outindex(NtRng *rng) {
    /*
     * Wall/Create_0.gml:19: choose(0, 0, 0, 0, 1, 2, 3, 4) + choose(0, 4)
     * GML wraps image_index modulo sprite_get_number (8 frames -> & 7u).
     */
    uint32_t r = nt_rng_bounded(rng, 8u);
    uint8_t base = (r < 4u) ? 0u : (uint8_t)(r - 3u);
    uint8_t off = (nt_rng_bounded(rng, 2u) == 0u) ? 0u : 4u;
    return (uint8_t)((base + off) & 7u);
}

static bool nt_area_allows_styleb(int16_t area_id, uint8_t subarea) {
    /*
     * Floor/Create_0.gml:30 (area_campfire excluded)
     * FloorMaker/Create_0.gml:4,13,27 (Vault 100, Crib 107, Palace 7-3, HQ 106-3 excluded)
     */
    if (area_id == 0 || area_id == 100) { /* Crib (107) may roll styleb: sprFloor107B exists */
        return false;
    }
    if ((area_id == 7 || area_id == 106) && subarea == 3) {
        return false;
    }
    return true;
}

bool nt_world_sub_is_wall(const NtWorldTiles *wt, int sx, int sy) {
    if (!wt || !wt->sub_kind) {
        return false;
    }
    if (sx < 0 || sy < 0 || sx >= (int)wt->sub_width || sy >= (int)wt->sub_height) {
        return false;
    }
    return wt->sub_kind[(size_t)sy * (size_t)wt->sub_width + (size_t)sx] == NT_SUB_WALL;
}

bool nt_world_sub_is_walkable(const NtWorldTiles *wt, int sx, int sy) {
    uint8_t k;
    if (!wt || !wt->sub_kind) {
        return false;
    }
    if (sx < 0 || sy < 0 || sx >= (int)wt->sub_width || sy >= (int)wt->sub_height) {
        return false;
    }
    k = wt->sub_kind[(size_t)sy * (size_t)wt->sub_width + (size_t)sx];
    return (k == NT_SUB_FLOOR || k == NT_SUB_FLOOR_EXPLO);
}

void nt_world_tiles_refresh_bot_visible(NtWorldTiles *wt, int sx, int sy) {
    size_t idx;
    if (!wt || !wt->sub_kind || !wt->sub_meta) {
        return;
    }
    if (sx < 0 || sy < 0 || sx >= (int)wt->sub_width || sy >= (int)wt->sub_height) {
        return;
    }
    idx = (size_t)sy * (size_t)wt->sub_width + (size_t)sx;
    if (wt->sub_kind[idx] != NT_SUB_WALL) {
        wt->sub_meta[idx] &= (uint8_t)(~NT_SUB_META_BOT_VIS_BIT);
        return;
    }
    /* Wall/Create_0.gml:34 & GenCont/Alarm_1.gml:98: visible = place_meeting(x, y + 16, Floor) */
    if (nt_world_sub_is_walkable(wt, sx, sy + 1)) {
        wt->sub_meta[idx] |= NT_SUB_META_BOT_VIS_BIT;
    } else {
        wt->sub_meta[idx] &= (uint8_t)(~NT_SUB_META_BOT_VIS_BIT);
    }
}

bool nt_world_tiles_build(NtWorldTiles *wt,
    const uint8_t *tiles_32, uint16_t width, uint16_t height,
    int16_t area_id, uint8_t subarea, uint32_t seed,
    uint8_t *floor_meta, size_t floor_meta_cap,
    uint8_t *sub_kind, size_t sub_kind_cap,
    uint8_t *sub_meta, size_t sub_meta_cap) {
    size_t floor_cells;
    size_t sub_cells;
    uint16_t sw, sh;
    uint16_t cx, cy;
    int sx, sy;
    NtRng rng;
    bool allow_styleb;
    uint32_t styleb_denom;
    int32_t min_sx, min_sy, max_sx, max_sy;

    if (!wt || !tiles_32 || !floor_meta || !sub_kind || !sub_meta || width == 0 || height == 0) {
        return false;
    }
    sw = (uint16_t)(width * 2u);
    sh = (uint16_t)(height * 2u);
    floor_cells = (size_t)width * (size_t)height;
    sub_cells = (size_t)sw * (size_t)sh;
    if (floor_meta_cap < floor_cells || sub_kind_cap < sub_cells || sub_meta_cap < sub_cells) {
        return false;
    }

    memset(wt, 0, sizeof(*wt));
    wt->width = width;
    wt->height = height;
    wt->sub_width = sw;
    wt->sub_height = sh;
    wt->area_id = area_id;
    wt->subarea = subarea;
    wt->floor_meta = floor_meta;
    wt->sub_kind = sub_kind;
    wt->sub_meta = sub_meta;

    memset(floor_meta, 0, floor_cells);
    memset(sub_kind, NT_SUB_EMPTY, sub_cells);
    memset(sub_meta, 0, sub_cells);

    nt_rng_seed(&rng, seed ^ 0x574F524Cu ^ ((uint32_t)(uint16_t)area_id << 16) ^ (uint32_t)subarea);
    allow_styleb = nt_area_allows_styleb(area_id, subarea);
    /* FloorMaker/Create_0.gml:3: 1/2 in Cursed Caves (104), 1/6 elsewhere */
    styleb_denom = 12u; /* FloorMaker/Create_0.gml:3 precedence */

    /* Pass 1: mark 32x32 Floor cells -> 2x2 subcells of NT_SUB_FLOOR and roll floor_meta */
    for (cy = 0; cy < height; ++cy) {
        for (cx = 0; cx < width; ++cx) {
            size_t fidx = (size_t)cy * (size_t)width + (size_t)cx;
            if (tiles_32[fidx] != NT_TILE_FLOOR) {
                continue;
            }
            {
                uint8_t frame = nt_roll_floor_frame(&rng);
                uint8_t meta = frame & NT_FLOOR_META_FRAME_MASK;
                if (allow_styleb) {
                    /* Cluster styleb by 4x4 floor-cell blocks to emulate FloorMaker.styleb rooms */
                    NtRng block_rng;
                    uint32_t bx = (uint32_t)(cx / 4u);
                    uint32_t by = (uint32_t)(cy / 4u);
                    nt_rng_seed(&block_rng,
                        seed ^ (bx * 2654435761u) ^ (by * 2246822519u) ^ 0xB571EB01u);
                    if (nt_rng_bounded(&block_rng, styleb_denom) == 0u) {
                        meta |= NT_FLOOR_META_STYLEB_BIT;
                    }
                }
                floor_meta[fidx] = meta;
            }
            {
                int bx = (int)cx * 2;
                int by = (int)cy * 2;
                sub_kind[(size_t)by * (size_t)sw + (size_t)bx] = NT_SUB_FLOOR;
                sub_kind[(size_t)by * (size_t)sw + (size_t)(bx + 1)] = NT_SUB_FLOOR;
                sub_kind[(size_t)(by + 1) * (size_t)sw + (size_t)bx] = NT_SUB_FLOOR;
                sub_kind[(size_t)(by + 1) * (size_t)sw + (size_t)(bx + 1)] = NT_SUB_FLOOR;
            }
        }
    }

    /* Pass 2: mcr_floor_make_walls (macros_general.gml:49-65) — 12 surrounding 16x16 Walls per Floor */
    for (cy = 0; cy < height; ++cy) {
        for (cx = 0; cx < width; ++cx) {
            int dx, dy;
            int bx, by;
            if (tiles_32[(size_t)cy * (size_t)width + (size_t)cx] != NT_TILE_FLOOR) {
                continue;
            }
            bx = (int)cx * 2;
            by = (int)cy * 2;
            for (dy = -1; dy <= 2; ++dy) {
                for (dx = -1; dx <= 2; ++dx) {
                    int nx = bx + dx;
                    int ny = by + dy;
                    size_t sidx;
                    if (dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1) {
                        continue; /* interior 2x2 is Floor */
                    }
                    if (nx < 0 || ny < 0 || nx >= (int)sw || ny >= (int)sh) {
                        continue;
                    }
                    sidx = (size_t)ny * (size_t)sw + (size_t)nx;
                    if (sub_kind[sidx] == NT_SUB_EMPTY) {
                        sub_kind[sidx] = NT_SUB_WALL;
                    }
                }
            }
        }
    }

    /* Pass 3: mcr_floor_create_tops (macros_general.gml:67-80, Top/Create_0.gml:11-16, TopSmall/Create_0.gml:5-8)
     * 8 surrounding 32x32 cells around each Floor -> 4x 16x16 TopSmall subcells wherever Empty. */
    for (cy = 0; cy < height; ++cy) {
        for (cx = 0; cx < width; ++cx) {
            int ox, oy;
            if (tiles_32[(size_t)cy * (size_t)width + (size_t)cx] != NT_TILE_FLOOR) {
                continue;
            }
            for (oy = -1; oy <= 1; ++oy) {
                for (ox = -1; ox <= 1; ++ox) {
                    int ncx = (int)cx + ox;
                    int ncy = (int)cy + oy;
                    int bx, by, dx, dy;
                    if (ox == 0 && oy == 0) {
                        continue;
                    }
                    if (ncx < 0 || ncy < 0 || ncx >= (int)width || ncy >= (int)height) {
                        continue;
                    }
                    if (tiles_32[(size_t)ncy * (size_t)width + (size_t)ncx] == NT_TILE_FLOOR) {
                        continue;
                    }
                    bx = ncx * 2;
                    by = ncy * 2;
                    for (dy = 0; dy < 2; ++dy) {
                        for (dx = 0; dx < 2; ++dx) {
                            size_t sidx = (size_t)(by + dy) * (size_t)sw + (size_t)(bx + dx);
                            if (sub_kind[sidx] == NT_SUB_EMPTY) {
                                sub_kind[sidx] = NT_SUB_TOP_SMALL;
                            }
                        }
                    }
                }
            }
        }
    }

    /* Pass 4: Roll Wall metadata (image_index, outindex, bot_visible) and compute pixel bounds */
    min_sx = (int32_t)sw;
    min_sy = (int32_t)sh;
    max_sx = -1;
    max_sy = -1;
    for (sy = 0; sy < (int)sh; ++sy) {
        for (sx = 0; sx < (int)sw; ++sx) {
            size_t sidx = (size_t)sy * (size_t)sw + (size_t)sx;
            uint8_t k = sub_kind[sidx];
            if (k != NT_SUB_EMPTY) {
                if (sx < min_sx) min_sx = sx;
                if (sy < min_sy) min_sy = sy;
                if (sx > max_sx) max_sx = sx;
                if (sy > max_sy) max_sy = sy;
            }
            if (k == NT_SUB_WALL) {
                bool top_hi = false;
                uint8_t frame = nt_roll_wall_frame(&rng, &top_hi);
                uint8_t out_idx = nt_roll_wall_outindex(&rng);
                sub_meta[sidx] = (uint8_t)((frame & NT_SUB_META_FRAME_MASK) |
                    ((out_idx << NT_SUB_META_OUT_SHIFT) & NT_SUB_META_OUT_MASK) |
                    (top_hi ? NT_SUB_META_TOP_HI_BIT : 0u));
                nt_world_tiles_refresh_bot_visible(wt, sx, sy);
            } else if (k == NT_SUB_TOP_SMALL) {
                /* TopSmall/Create_0.gml:17: image_index = irandom(image_number) */
                sub_meta[sidx] = (uint8_t)(nt_rng_bounded(&rng, 8u) & NT_SUB_META_FRAME_MASK);
            }
        }
    }

    if (max_sx >= min_sx && max_sy >= min_sy) {
        wt->bounds_min_x = min_sx * 16;
        wt->bounds_min_y = min_sy * 16 - 8; /* TopSmall / WallTop extend 8px upward */
        wt->bounds_max_x = (max_sx + 1) * 16;
        wt->bounds_max_y = (max_sy + 1) * 16;
    } else {
        wt->bounds_min_x = 0;
        wt->bounds_min_y = 0;
        wt->bounds_max_x = (int32_t)width * 32;
        wt->bounds_max_y = (int32_t)height * 32;
    }

    return true;
}

void nt_world_tiles_apply_styleb(NtWorldTiles *wt, const uint8_t *candidate_flags) {
    size_t i, cells;
    bool allow;
    if (!wt || !wt->floor_meta || !candidate_flags) return;
    cells = (size_t)wt->width * (size_t)wt->height;
    allow = nt_area_allows_styleb(wt->area_id, wt->subarea);
    for (i = 0; i < cells; ++i) {
        wt->floor_meta[i] &= (uint8_t)~NT_FLOOR_META_STYLEB_BIT;
        if (allow && (candidate_flags[i] & NT_CANDIDATE_STYLEB))
            wt->floor_meta[i] |= NT_FLOOR_META_STYLEB_BIT;
    }
}

NtWallOutlineRect nt_world_wall_lrwh(const NtWorldTiles *wt, int sx, int sy) {
    /*
     * scripts/macros_general/macros_general.gml:108-127:
     *   if (place_free(x - 16, y)) l = 0 else l = 4
     *   if (place_free(x + 16, y)) w = 24 - l else w = 20 - l
     *   if (place_free(x, y - 16)) r = 0 else r = 4
     *   if (place_free(x, y + 16)) h = 24 - r else h = 20 - r
     */
    NtWallOutlineRect rect;
    bool left_free = !nt_world_sub_is_wall(wt, sx - 1, sy);
    bool right_free = !nt_world_sub_is_wall(wt, sx + 1, sy);
    bool up_free = !nt_world_sub_is_wall(wt, sx, sy - 1);
    bool down_free = !nt_world_sub_is_wall(wt, sx, sy + 1);

    rect.l = left_free ? 0u : 4u;
    rect.w = (uint8_t)((right_free ? 24u : 20u) - rect.l);
    rect.r = up_free ? 0u : 4u;
    rect.h = (uint8_t)((down_free ? 24u : 20u) - rect.r);
    return rect;
}

void nt_world_area_bg_color(int16_t area_id, uint8_t *out_r, uint8_t *out_g, uint8_t *out_b) {
    /* scripts/scrArea/scrArea.gml:60-89 (scrAreaGetBackroundColor, GMS2 #RRGGBB hex literals) */
    uint8_t r = 0x6Au, g = 0x7Au, b = 0xAFu;
    switch (area_id) {
        case 0:   r = 0x6Au; g = 0x7Au; b = 0xAFu; break; /* area_campfire (#6a7aaf) */
        case 1:   r = 0xAFu; g = 0x8Fu; b = 0x6Au; break; /* area_desert (#af8f6a) */
        case 2:   r = 0x4Cu; g = 0x59u; b = 0x46u; break; /* area_sewers (#4c5946) */
        case 3:   r = 0x8Au; g = 0x96u; b = 0x9Eu; break; /* area_scrapyards (#8a969e) */
        case 4:   r = 0x81u; g = 0x52u; b = 0xBCu; break; /* area_caves (#8152bc) */
        case 5:   r = 0xB4u; g = 0xBDu; b = 0xC5u; break; /* area_city (#b4bdc5) */
        case 6:   r = 0x09u; g = 0x1Cu; b = 0x20u; break; /* area_labs (#091c20) */
        case 7:   r = 0x61u; g = 0x1Du; b = 0x24u; break; /* area_palace (#611d24) */
        case 100: r = 0x43u; g = 0x35u; b = 0x23u; break; /* area_vault (#433523) */
        case 101: r = 0x51u; g = 0xD1u; b = 0xC8u; break; /* area_oasis (#51d1c8) */
        case 102: r = 0xA0u; g = 0x4Bu; b = 0x63u; break; /* area_pizza_sewers (#a04b63) */
        case 103: r = 0xEEu; g = 0xF0u; b = 0xF2u; break; /* area_mansion (#eef0f2) */
        case 104: r = 0xFFu; g = 0x9Cu; b = 0x23u; break; /* area_cursed_caves (#ff9c23) */
        case 105: r = 0x2Au; g = 0x90u; b = 0x0Cu; break; /* area_jungle (#2a900c) */
        case 106: r = 0xF5u; g = 0xFAu; b = 0xFBu; break; /* area_hq (#f5fafb) */
        case 107: r = 0xEEu; g = 0xF0u; b = 0xF2u; break; /* area_crib (#eef0f2) */
        default:  r = 0x6Au; g = 0x7Au; b = 0xAFu; break;
    }
    if (out_r) *out_r = r;
    if (out_g) *out_g = g;
    if (out_b) *out_b = b;
}

unsigned nt_world_sub_top_frame(uint8_t sub_meta, unsigned top_count) {
    unsigned base = (unsigned)(sub_meta & NT_SUB_META_FRAME_MASK);
    if (top_count == 0u) return 0u;
    if (top_count > 8u && (sub_meta & NT_SUB_META_TOP_HI_BIT)) {
        /* Wall/Create_0.gml:29: +8 tier maps base (0..3) -> (8..11) */
        return (8u + (base & 3u)) % top_count;
    }
    return base % top_count;
}

unsigned nt_world_sub_top_frame_at(int sx, int sy, unsigned top_count) {
    uint32_t v = (uint32_t)sx * 73856093u ^ (uint32_t)sy * 19349663u ^ 0x7F4A7C15u;
    unsigned index, small;
    if (top_count == 0u) return 0u;
    v ^= v >> 15; v *= 0x2C1B3C6Du; v ^= v >> 12; v *= 0x297A2D39u; v ^= v >> 15;
    if (v % 200u == 0u) return 3u % top_count;
    small = (unsigned)((v >> 8) % 9u);
    index = (small < 7u ? 0u : small - 6u) + 4u * (unsigned)((v >> 20) % 3u);
    return index % top_count;
}

unsigned nt_world_tiles_add_small_walls(NtWorldTiles *wt,
    const uint8_t *tiles_32, float start_x, float start_y,
    uint8_t max_subarea, uint16_t loops, uint32_t seed) {
    NtRng rng;
    unsigned placed = 0u;
    uint16_t cx, cy;
    int16_t area;
    bool is_last;
    if (!wt || !wt->sub_kind || !wt->sub_meta || !tiles_32) return 0u;
    area = wt->area_id;
    is_last = (wt->subarea >= max_subarea);
    nt_rng_seed(&rng, seed ^ 0x534D574Cu ^ ((uint32_t)(uint16_t)area << 8) ^ (uint32_t)wt->subarea);

    /* HQ 106-3: 4 fixed interior Wall pillars (FloorMaker/Create_0.gml:85-88) */
    if (area == 106 && is_last) {
        const int ox = (int)(start_x / 32.0f) * 2;
        const int oy = (int)(start_y / 32.0f) * 2;
        static const int px[4] = { -4, -4, 5, 5 };
        static const int py[4] = { -13, -4, -13, -4 };
        int k;
        for (k = 0; k < 4; ++k) {
            int sx = ox + px[k], sy = oy + py[k];
            if (sx > 1 && sy > 1 && sx < (int)wt->sub_width - 2 && sy < (int)wt->sub_height - 2) {
                size_t sidx = (size_t)sy * (size_t)wt->sub_width + (size_t)sx;
                if (wt->sub_kind[sidx] == NT_SUB_FLOOR) {
                    bool top_hi = false;
                    uint8_t frame = nt_roll_wall_frame(&rng, &top_hi);
                    uint8_t out_idx = nt_roll_wall_outindex(&rng);
                    wt->sub_kind[sidx] = NT_SUB_WALL;
                    wt->sub_meta[sidx] = (uint8_t)((frame & NT_SUB_META_FRAME_MASK) |
                        ((out_idx << NT_SUB_META_OUT_SHIFT) & NT_SUB_META_OUT_MASK) |
                        (top_hi ? NT_SUB_META_TOP_HI_BIT : 0u));
                    nt_world_tiles_refresh_bot_visible(wt, sx, sy);
                    nt_world_tiles_refresh_bot_visible(wt, sx, sy - 1);
                    ++placed;
                }
            }
        }
        return placed;
    }

    /* scrPopProps.gml:12-16 exclusions */
    if (area == 106 || area == 100 || (area == 0 && loops == 0u) || area == 107 ||
        area == 6 || area == 102 || (area == 3 && is_last) || (area == 7 && is_last)) {
        return 0u;
    }

    for (cy = 1u; cy + 1u < wt->height; ++cy) {
        for (cx = 1u; cx + 1u < wt->width; ++cx) {
            size_t cidx = (size_t)cy * (size_t)wt->width + (size_t)cx;
            float fx, fy, dx, dy;
            int sx, sy, nx, ny;
            bool blocked_neighbor = false;
            if (tiles_32[cidx] != NT_TILE_FLOOR) continue;
            /* scrPopProps.gml:15: exclude sprFloor2B in Sewers */
            if (area == 2 && wt->floor_meta && (wt->floor_meta[cidx] & NT_FLOOR_META_STYLEB_BIT)) continue;
            fx = (float)cx * 32.0f + 16.0f;
            fy = (float)cy * 32.0f + 16.0f;
            dx = fx - start_x;
            dy = fy - start_y;
            if (dx * dx + dy * dy <= 100.0f * 100.0f) continue; /* _spawn_distance > 100 */
            if (nt_rng_bounded(&rng, 5u) != 0u) continue;        /* random(5) < 1 */
            if (area == 5 && nt_rng_bounded(&rng, 3u) != 0u) continue; /* City extra 1/3 */
            /* Only place inside open 3x3 floor pockets so a 16x16 pillar never blocks a 1-tile corridor */
            for (ny = -1; ny <= 1 && !blocked_neighbor; ++ny) {
                for (nx = -1; nx <= 1; ++nx) {
                    if (tiles_32[(size_t)((int)cy + ny) * (size_t)wt->width + (size_t)((int)cx + nx)] != NT_TILE_FLOOR) {
                        blocked_neighbor = true;
                        break;
                    }
                }
            }
            if (blocked_neighbor) continue;
            sx = (int)cx * 2 + (int)nt_rng_bounded(&rng, 2u);
            sy = (int)cy * 2 + (int)nt_rng_bounded(&rng, 2u);
            /* NOWALLSHEREPLEASE spacing: no existing Wall within 2 subcells (32px) */
            for (ny = -2; ny <= 2 && !blocked_neighbor; ++ny) {
                for (nx = -2; nx <= 2; ++nx) {
                    if (nt_world_sub_is_wall(wt, sx + nx, sy + ny)) {
                        blocked_neighbor = true;
                        break;
                    }
                }
            }
            if (blocked_neighbor) continue;
            {
                size_t sidx = (size_t)sy * (size_t)wt->sub_width + (size_t)sx;
                bool top_hi = false;
                uint8_t frame = nt_roll_wall_frame(&rng, &top_hi);
                uint8_t out_idx = nt_roll_wall_outindex(&rng);
                wt->sub_kind[sidx] = NT_SUB_WALL;
                wt->sub_meta[sidx] = (uint8_t)((frame & NT_SUB_META_FRAME_MASK) |
                    ((out_idx << NT_SUB_META_OUT_SHIFT) & NT_SUB_META_OUT_MASK) |
                    (top_hi ? NT_SUB_META_TOP_HI_BIT : 0u));
                nt_world_tiles_refresh_bot_visible(wt, sx, sy);
                nt_world_tiles_refresh_bot_visible(wt, sx, sy - 1);
                ++placed;
            }
        }
    }
    return placed;
}

void nt_world_clamp_camera(const NtWorldTiles *wt,
    float view_w, float view_h, float *cam_x, float *cam_y) {
    float min_x, max_x, min_y, max_y;
    if (!wt || !cam_x || !cam_y) {
        return;
    }
    min_x = (float)wt->bounds_min_x;
    max_x = (float)wt->bounds_max_x - view_w;
    min_y = (float)wt->bounds_min_y;
    max_y = (float)wt->bounds_max_y - view_h;

    if (max_x < min_x) {
        *cam_x = (float)(wt->bounds_min_x + wt->bounds_max_x) * 0.5f - view_w * 0.5f;
    } else {
        if (*cam_x < min_x) *cam_x = min_x;
        if (*cam_x > max_x) *cam_x = max_x;
    }

    if (max_y < min_y) {
        *cam_y = (float)(wt->bounds_min_y + wt->bounds_max_y) * 0.5f - view_h * 0.5f;
    } else {
        if (*cam_y < min_y) *cam_y = min_y;
        if (*cam_y > max_y) *cam_y = max_y;
    }
}

bool nt_world_tiles_destroy_wall(NtWorldTiles *wt, int sx, int sy, uint32_t seed) {
    NtRng rng;
    size_t sidx;
    int dx, dy;
    if (!wt || !wt->sub_kind || !wt->sub_meta) return false;
    /* Keep outer 1-subcell border intact so sealing never goes out of bounds */
    if (sx <= 0 || sy <= 0 || sx >= (int)wt->sub_width - 1 || sy >= (int)wt->sub_height - 1) {
        return false;
    }
    sidx = (size_t)sy * (size_t)wt->sub_width + (size_t)sx;
    if (wt->sub_kind[sidx] != NT_SUB_WALL) {
        return false;
    }
    nt_rng_seed(&rng, seed ^ ((uint32_t)sx * 2654435761u) ^ ((uint32_t)sy * 2246822519u) ^ 0xE5910001u);

    /* FloorExplo/Create_0.gml:15: sprite sprFloor<area>Explo, image_index = choose(1,2,3,4) */
    wt->sub_kind[sidx] = NT_SUB_FLOOR_EXPLO;
    wt->sub_meta[sidx] = (uint8_t)(nt_rng_bounded(&rng, 4u) & NT_SUB_META_FRAME_MASK);

    /* FloorExplo/Create_0.gml:19-27: seal 8 surrounding 16x16 subcells into Wall so void never opens */
    for (dy = -1; dy <= 1; ++dy) {
        for (dx = -1; dx <= 1; ++dx) {
            int nx = sx + dx;
            int ny = sy + dy;
            size_t nidx;
            if (dx == 0 && dy == 0) continue;
            if (nx < 0 || ny < 0 || nx >= (int)wt->sub_width || ny >= (int)wt->sub_height) continue;
            nidx = (size_t)ny * (size_t)wt->sub_width + (size_t)nx;
            if (wt->sub_kind[nidx] == NT_SUB_EMPTY || wt->sub_kind[nidx] == NT_SUB_TOP_SMALL) {
                bool top_hi = false;
                uint8_t frame = nt_roll_wall_frame(&rng, &top_hi);
                uint8_t out_idx = nt_roll_wall_outindex(&rng);
                wt->sub_kind[nidx] = NT_SUB_WALL;
                wt->sub_meta[nidx] = (uint8_t)((frame & NT_SUB_META_FRAME_MASK) |
                    ((out_idx << NT_SUB_META_OUT_SHIFT) & NT_SUB_META_OUT_MASK) |
                    (top_hi ? NT_SUB_META_TOP_HI_BIT : 0u));
            }
        }
    }

    /* FloorExplo/Create_0.gml:35-44: expand TopSmall ring around newly sealed walls */
    for (dy = -2; dy <= 2; ++dy) {
        for (dx = -2; dx <= 2; ++dx) {
            int nx = sx + dx;
            int ny = sy + dy;
            size_t nidx;
            if (nx < 0 || ny < 0 || nx >= (int)wt->sub_width || ny >= (int)wt->sub_height) continue;
            nidx = (size_t)ny * (size_t)wt->sub_width + (size_t)nx;
            if (wt->sub_kind[nidx] == NT_SUB_EMPTY) {
                wt->sub_kind[nidx] = NT_SUB_TOP_SMALL;
                wt->sub_meta[nidx] = (uint8_t)(nt_rng_bounded(&rng, 8u) & NT_SUB_META_FRAME_MASK);
            }
        }
    }

    /* FloorExplo/Create_0.gml:46-60: refresh bot_visible on all walls within 32px ([-2..2]) */
    for (dy = -2; dy <= 2; ++dy) {
        for (dx = -2; dx <= 2; ++dx) {
            nt_world_tiles_refresh_bot_visible(wt, sx + dx, sy + dy);
        }
    }
    return true;
}

unsigned nt_world_tiles_destroy_radius(NtWorldTiles *wt, uint8_t *tiles_32,
    float world_x, float world_y, float radius, uint32_t seed) {
    int sx0, sx1, sy0, sy1, sx, sy;
    unsigned destroyed = 0u;
    float r2;
    if (!wt || !wt->sub_kind || radius <= 0.0f) return 0u;
    r2 = radius * radius;
    sx0 = (int)((world_x - radius) / 16.0f) - 1;
    sx1 = (int)((world_x + radius) / 16.0f) + 1;
    sy0 = (int)((world_y - radius) / 16.0f) - 1;
    sy1 = (int)((world_y + radius) / 16.0f) + 1;
    if (sx0 < 1) sx0 = 1;
    if (sy0 < 1) sy0 = 1;
    if (sx1 >= (int)wt->sub_width - 1) sx1 = (int)wt->sub_width - 2;
    if (sy1 >= (int)wt->sub_height - 1) sy1 = (int)wt->sub_height - 2;

    for (sy = sy0; sy <= sy1; ++sy) {
        for (sx = sx0; sx <= sx1; ++sx) {
            float dx = ((float)sx * 16.0f + 8.0f) - world_x;
            float dy = ((float)sy * 16.0f + 8.0f) - world_y;
            if (dx * dx + dy * dy <= r2) {
                if (nt_world_tiles_destroy_wall(wt, sx, sy, seed + destroyed)) {
                    ++destroyed;
                    if (tiles_32) {
                        int cx = sx / 2;
                        int cy = sy / 2;
                        if (cx >= 0 && cy >= 0 && cx < (int)wt->width && cy < (int)wt->height) {
                            size_t cidx = (size_t)cy * (size_t)wt->width + (size_t)cx;
                            if (tiles_32[cidx] == NT_TILE_WALL) {
                                tiles_32[cidx] = NT_TILE_FLOOR;
                            }
                        }
                    }
                }
            }
        }
    }
    return destroyed;
}

unsigned nt_world_tiles_portal_clear(NtWorldTiles *wt, uint8_t *tiles_32,
    float world_x, float world_y, float half_extent, uint32_t seed) {
    int sx0, sx1, sy0, sy1, sx, sy;
    unsigned destroyed = 0u;
    float min_x, max_x, min_y, max_y;
    if (!wt || !wt->sub_kind || half_extent <= 0.0f) return 0u;
    min_x = world_x - half_extent;
    max_x = world_x + half_extent;
    min_y = world_y - half_extent;
    max_y = world_y + half_extent;
    sx0 = (int)(min_x / 16.0f) - 1;
    sx1 = (int)(max_x / 16.0f) + 1;
    sy0 = (int)(min_y / 16.0f) - 1;
    sy1 = (int)(max_y / 16.0f) + 1;
    if (sx0 < 1) sx0 = 1;
    if (sy0 < 1) sy0 = 1;
    if (sx1 >= (int)wt->sub_width - 1) sx1 = (int)wt->sub_width - 2;
    if (sy1 >= (int)wt->sub_height - 1) sy1 = (int)wt->sub_height - 2;

    for (sy = sy0; sy <= sy1; ++sy) {
        const float wy0 = (float)(sy * 16);
        const float wy1 = wy0 + 16.0f;
        if (wy1 <= min_y || wy0 >= max_y) continue;
        for (sx = sx0; sx <= sx1; ++sx) {
            const float wx0 = (float)(sx * 16);
            const float wx1 = wx0 + 16.0f;
            if (wx1 <= min_x || wx0 >= max_x) continue;
            if (nt_world_tiles_destroy_wall(wt, sx, sy, seed + destroyed)) {
                ++destroyed;
                if (tiles_32) {
                    int cx = sx / 2;
                    int cy = sy / 2;
                    if (cx >= 0 && cy >= 0 && cx < (int)wt->width && cy < (int)wt->height) {
                        size_t cidx = (size_t)cy * (size_t)wt->width + (size_t)cx;
                        if (tiles_32[cidx] == NT_TILE_WALL) {
                            tiles_32[cidx] = NT_TILE_FLOOR;
                        }
                    }
                }
            }
        }
    }
    return destroyed;
}

float nt_world_tiles_floor_friction(const NtWorldTiles *wt, float world_x, float world_y) {
    /* Player/Step_0.gml:587-605 */
    int cx, cy;
    size_t idx;
    if (!wt || !wt->floor_meta || !wt->width || !wt->height) return 0.45f;
    cx = (int)(world_x / 32.0f);
    cy = (int)(world_y / 32.0f);
    if (cx < 0 || cy < 0 || cx >= (int)wt->width || cy >= (int)wt->height) return 0.45f;
    idx = (size_t)cy * (size_t)wt->width + (size_t)cx;
    if (wt->floor_meta[idx] & NT_FLOOR_META_STYLEB_BIT) {
        if (wt->area_id == 4 || wt->area_id == 104) return 2.0f; /* Spider web slowdown */
        if (wt->area_id == 5) return 0.1f;                       /* Slippery ice */
    }
    return 0.45f;
}
