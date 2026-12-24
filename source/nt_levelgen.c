#include "nt_levelgen.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define GML_RNG_MOD 2147483647u
#define GML_RNG_A 1103515245u
#define GML_RNG_C 12345u
#define NT_START_X 10000
#define NT_START_Y 10000
#define NT_MAX_GENERATION_FRAMES 65535u

typedef struct GenContext {
    const NtLevelGenConfig *config;
    uint8_t *tiles;
    uint8_t *flags;
    NtLevelGenMaker *makers;
    size_t maker_capacity;
    size_t cells;
    uint16_t floor_count;
    int origin_x;
    int origin_y;
    uint32_t rng_state;
    uint8_t failed;
    uint8_t styleb;       /* of the maker laying floors now */
    const NtLevelGenMaker *current; /* maker running its step (NULL outside a step) */
    uint32_t makers_made;
} GenContext;

static size_t cell_index(uint16_t x, uint16_t y, uint16_t width)
{
    return (size_t)y * width + x;
}

static uint32_t gml_next(GenContext *ctx)
{
    ctx->rng_state = (uint32_t)(((uint64_t)GML_RNG_A * ctx->rng_state +
                                  GML_RNG_C) % GML_RNG_MOD);
    return ctx->rng_state;
}

static double gml_float(GenContext *ctx, double range)
{
    return ((double)gml_next(ctx) / (double)(GML_RNG_MOD - 1u)) * range;
}

static int gml_choose(GenContext *ctx, const int *values, size_t count)
{
    return count ? values[gml_next(ctx) % count] : 0;
}

static int dir_dx(int direction)
{
    switch ((direction % 360 + 360) % 360) {
    case 0: return 1;
    case 90: return 0;
    case 180: return -1;
    default: return 0;
    }
}

/* GameMaker's y axis points down; lengthdir_y uses negative sine. */
static int dir_dy(int direction)
{
    switch ((direction % 360 + 360) % 360) {
    case 90: return -1;
    case 180: return 0;
    case 270: return 1;
    default: return 0;
    }
}

/* Floor/Create_0.gml: styleb = instance_nearest(x, y, FloorMaker).styleb. The maker running its
   step still counts when it has just destroyed itself, as in GameMaker. */
static uint8_t nearest_maker_styleb(const GenContext *ctx, int x, int y)
{
    size_t k;
    int best = 0x7FFFFFFF;
    uint8_t style = ctx->styleb;
    if (ctx->current) {
        const int dx = ctx->current->x - x, dy = ctx->current->y - y;
        best = dx * dx + dy * dy;
        style = ctx->current->styleb;
    }
    for (k = 0; k < ctx->maker_capacity; ++k) {
        const NtLevelGenMaker *m = &ctx->makers[k];
        int dx, dy, d;
        if (!m->active || m == ctx->current) continue;
        dx = m->x - x; dy = m->y - y; d = dx * dx + dy * dy;
        if (d < best) { best = d; style = m->styleb; }
    }
    return style;
}

static bool add_floor(GenContext *ctx, int x, int y)
{
    uint16_t ux, uy;
    size_t i;
    if (x <= 0 || y <= 0 || x >= ctx->config->width - 1 ||
        y >= ctx->config->height - 1)
        return false;
    ux = (uint16_t)x;
    uy = (uint16_t)y;
    i = cell_index(ux, uy, ctx->config->width);
    if (ctx->tiles[i] == NT_TILE_FLOOR) return true;
    ctx->tiles[i] = NT_TILE_FLOOR;
    /* Floor/Create_0.gml: the first Floor on a cell keeps its maker's style. */
    if (nearest_maker_styleb(ctx, x, y)) ctx->flags[i] |= NT_CANDIDATE_STYLEB;
    if (ctx->floor_count == UINT16_MAX) {
        ctx->failed = 1;
        return false;
    }
    ctx->floor_count++;
    return true;
}

/* FloorMaker/Create_0.gml:3-4. Hashed apart so the layout stream does not move. */
static uint8_t roll_styleb(GenContext *ctx)
{
    uint32_t h = (ctx->config->seed ^ 0x57B1EB00u) + ++ctx->makers_made * 0x9E3779B9u;
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15;
    if (ctx->config->area_id == 100) return 0u;
    /* !rng_float(Generation, 6 - (area == 104 * 4)): `area == 416` is false,
       and GML's ! is true below 0.5, so 1/12 in every area. */
    return (uint8_t)(h % 12u == 0u);
}

static bool add_maker(GenContext *ctx, int x, int y, bool initialize)
{
    static const int directions[] = {0, 90, 180, 270};
    size_t i;
    for (i = 0; i < ctx->maker_capacity; ++i) {
        NtLevelGenMaker *maker = &ctx->makers[i];
        if (!maker->active) {
            maker->x = (int16_t)x;
            maker->y = (int16_t)y;
            maker->direction = (int16_t)gml_choose(ctx, directions,
                sizeof(directions) / sizeof(directions[0]));
            if (ctx->config->area_id == 7 &&
                ctx->config->subarea == nt_area_params_find(7,
                    ctx->config->subarea)->max_subarea)
                maker->direction = 90;
            maker->active = 1;
            maker->styleb = roll_styleb(ctx);
            if (initialize) (void)gml_float(ctx, 6.0);
            if (!(ctx->config->area_id == 7 &&
                  ctx->config->subarea == nt_area_params_find(7,
                      ctx->config->subarea)->max_subarea) &&
                !(ctx->config->area_id == 106 &&
                  nt_area_params_find(106, ctx->config->subarea) &&
                  ctx->config->subarea == nt_area_params_find(106,
                      ctx->config->subarea)->max_subarea))
            {
                const uint8_t parent = ctx->styleb;
                ctx->styleb = maker->styleb;
                (void)add_floor(ctx, x, y);
                ctx->styleb = parent;
            }
            return true;
        }
    }
    ctx->failed = 1;
    return false;
}

static size_t active_makers(const GenContext *ctx)
{
    size_t i, count = 0;
    for (i = 0; i < ctx->maker_capacity; ++i)
        count += ctx->makers[i].active != 0;
    return count;
}

static bool add_chest_marker(GenContext *ctx, int x, int y, uint8_t kind)
{
    uint16_t ux, uy;
    size_t i;
    if (x < 0 || y < 0 || x >= ctx->config->width || y >= ctx->config->height)
        return false;
    ux = (uint16_t)x;
    uy = (uint16_t)y;
    i = cell_index(ux, uy, ctx->config->width);
    if (ctx->tiles[i] == NT_TILE_FLOOR)
        ctx->flags[i] |= (uint8_t)(NT_CANDIDATE_CHEST | kind);
    return true;
}

static void add_square_2(GenContext *ctx, int x, int y)
{
    (void)add_floor(ctx, x, y);
    (void)add_floor(ctx, x + 1, y);
    (void)add_floor(ctx, x + 1, y + 1);
    (void)add_floor(ctx, x, y + 1);
}

static void add_around8(GenContext *ctx, int x, int y)
{
    static const int dx[] = {1, 1, 0, 0, -1, 1, -1, -1};
    static const int dy[] = {0, 1, 1, -1, 0, -1, -1, 1};
    size_t i;
    for (i = 0; i < 8; ++i) (void)add_floor(ctx, x + dx[i], y + dy[i]);
}

static void add_maker_front_floor(GenContext *ctx, NtLevelGenMaker *maker)
{
    (void)ctx;
    maker->x = (int16_t)(maker->x + dir_dx(maker->direction));
    maker->y = (int16_t)(maker->y + dir_dy(maker->direction));
}

static void create_fixed_layout(GenContext *ctx, int area_id, unsigned subarea,
    unsigned max_subarea, int origin_x, int origin_y)
{
    int x, y;
    if (area_id == 106 && subarea == max_subarea) {
        /* FloorMaker/Create_0.gml:37-81: 10x10 central arena + 4 side alcoves (N 4x2, S 4x2, W 2x4, E 2x4). */
        for (y = 0; y < 10; ++y)
            for (x = 0; x < 10; ++x)
                (void)add_floor(ctx, origin_x - 5 + x, origin_y - y);
        /* North alcove (4x2): x in [-2..+1], y in [-11..-10] */
        for (y = -11; y <= -10; ++y)
            for (x = -2; x <= 1; ++x)
                (void)add_floor(ctx, origin_x + x, origin_y + y);
        /* South alcove (4x2): x in [-2..+1], y in [+1..+2] */
        for (y = 1; y <= 2; ++y)
            for (x = -2; x <= 1; ++x)
                (void)add_floor(ctx, origin_x + x, origin_y + y);
        /* West alcove (2x4): x in [-7..-6], y in [-6..-3] */
        for (y = -6; y <= -3; ++y)
            for (x = -7; x <= -6; ++x)
                (void)add_floor(ctx, origin_x + x, origin_y + y);
        /* East alcove (2x4): x in [+5..+6], y in [-6..-3] */
        for (y = -6; y <= -3; ++y)
            for (x = 5; x <= 6; ++x)
                (void)add_floor(ctx, origin_x + x, origin_y + y);
        return;
    }
    if (area_id == 7 && subarea == max_subarea) {
        int row, col, yy, side, xx;
        for (row = 0; row < 48; ++row) {
            int diy = -row;
            for (col = 0; col < 8; ++col) {
                if ((col == 0 || col == 7) && diy < -43) continue;
                (void)add_floor(ctx, origin_x - 4 + col, origin_y + diy);
            }
            if (row > 0 && row % 5 == 0 && row > 9 && row < 34) {
                int left = origin_x - 3;
                int right = origin_x + 3;
                (void)add_chest_marker(ctx, left, origin_y + diy - 1, 0u);
                (void)add_chest_marker(ctx, right, origin_y + diy - 1, 0u);
            }
        }
        /* FloorMaker/Step_0.gml:33-60 creates four BigGeneratorInactive
         * instances, then lays 2x3 Floors under each instance. Derive the
         * snapped columns/rows from the GML expressions and the source
         * sprite mask (sprBigGeneratorInactive.yy: bbox_top=1, yorigin=32).
         * add_floor removes duplicates exactly as Floor/Create_0.gml:1-4. */
        {
            const int generator_y[2] = {
                NT_START_Y - 48 * 32 + 384 + 160 + 64,
                NT_START_Y - 48 * 32 + 384 + 64
            };
            const int base_y_cell = NT_START_Y / 32;
            int y_idx;
            for (y_idx = 0; y_idx < 2; ++y_idx) {
                const int world_y = generator_y[y_idx] - 32 + 1;
                for (side = 0; side < 2; ++side) {
                    const int base_dx = side == 0 ? 4 : -6;
                    for (yy = 0; yy <= 2; ++yy) {
                        const int floor_y = (world_y / 32) + yy - base_y_cell;
                        for (xx = 0; xx <= 1; ++xx) {
                            (void)add_floor(ctx, origin_x + base_dx + xx, origin_y + floor_y);
                        }
                    }
                }
            }
        }
    }
}

static void make_floor_pattern(GenContext *ctx, NtLevelGenMaker *maker,
    int area, unsigned subarea, unsigned max_subarea, int maker_count)
{
    static const int three[] = {1, 2};
    int x, y, offset_x, offset_y, dir, old_direction, trn;
    add_maker_front_floor(ctx, maker);
    x = maker->x;
    y = maker->y;
    switch (area) {
    case 1:
        if (gml_float(ctx, 2) < 1) add_square_2(ctx, x, y);
        else (void)add_floor(ctx, x, y);
        break;
    case 3:
        if (gml_float(ctx, 8) < 1 || subarea == max_subarea) {
            offset_x = offset_y = 0;
            if (subarea == max_subarea) {
                static const int offsets[] = {1, 0, 0, -1};
                offset_x = gml_choose(ctx, offsets, 4);
                offset_y = gml_choose(ctx, offsets, 4);
            }
            x += offset_x; y += offset_y;
            (void)add_floor(ctx, x, y);
            (void)add_floor(ctx, x + 1, y);
            (void)add_floor(ctx, x + 1, y + 1);
            (void)add_floor(ctx, x, y + 1);
            (void)add_floor(ctx, x, y - 1);
            (void)add_floor(ctx, x - 1, y);
            (void)add_floor(ctx, x + 1, y - 1);
            (void)add_floor(ctx, x - 1, y - 1);
            (void)add_floor(ctx, x - 1, y + 1);
        } else (void)add_floor(ctx, x, y);
        break;
    case 5:
        if (gml_float(ctx, 11) < 1) {
            if (gml_float(ctx, 2) < 1) add_around8(ctx, x, y);
            else {
                int dx, dy;
                for (dy = -2; dy <= 2; ++dy) {
                    (void)add_floor(ctx, x - 2, y + dy);
                    (void)add_floor(ctx, x + 2, y + dy);
                }
                for (dx = -1; dx <= 1; ++dx) {
                    (void)add_floor(ctx, x + dx, y - 2);
                    (void)add_floor(ctx, x + dx, y + 2);
                }
            }
        } else (void)add_floor(ctx, x, y);
        break;
    case 7:
        if (gml_float(ctx, 16) < 1) {
            int dx, dy;
            for (dy = -1; dy <= 2; ++dy)
                for (dx = -1; dx <= 2; ++dx)
                    (void)add_floor(ctx, x + dx, y + dy);
        } else add_square_2(ctx, x, y);
        break;
    case 100:
        if (gml_float(ctx, 8) < 1) {
            dir = gml_choose(ctx, three, 2);
            if (dir == 1) {
                int dx;
                for (dx = -2; dx <= 2; ++dx) (void)add_floor(ctx, x + dx, y);
            } else {
                int dy;
                for (dy = -2; dy <= 2; ++dy) (void)add_floor(ctx, x, y + dy);
            }
        } else (void)add_floor(ctx, x, y);
        break;
    case 103:
    case 107:
        if (ctx->floor_count && ctx->floor_count % 12 == 0) {
            add_maker_front_floor(ctx, maker);
            add_around8(ctx, maker->x, maker->y);
        } else (void)add_floor(ctx, x, y);
        break;
    case 106:
        if (ctx->floor_count && ctx->floor_count % 8 == 0) {
            int dx;
            /* scrMakeFloor.gml:148-167: step +64 (2 cells) before and after 5x5 ring */
            add_maker_front_floor(ctx, maker);
            add_maker_front_floor(ctx, maker);
            x = maker->x; y = maker->y;
            for (dx = -2; dx <= 2; ++dx) {
                (void)add_floor(ctx, x - 2, y + dx);
                (void)add_floor(ctx, x + 2, y + dx);
            }
            for (dx = -1; dx <= 1; ++dx) {
                (void)add_floor(ctx, x + dx, y + 2);
                (void)add_floor(ctx, x + dx, y - 2);
            }
            add_maker_front_floor(ctx, maker);
            add_maker_front_floor(ctx, maker);
        } else if (gml_float(ctx, 3) < 1) add_around8(ctx, x, y);
        else {
            int i;
            for (i = 0; i < 4; ++i) {
                (void)add_floor(ctx, maker->x, maker->y);
                maker->x = (int16_t)(maker->x + dir_dx(maker->direction));
                maker->y = (int16_t)(maker->y + dir_dy(maker->direction));
                (void)add_floor(ctx, maker->x, maker->y);
                (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
            }
            if (gml_float(ctx, 3) < 1) add_around8(ctx, maker->x, maker->y);
        }
        break;
    case 101:
        /* scrMakeFloor.gml:197-207: 1x1 + 1/3 cardinal cross (4 neighbors, not 3x3 square) */
        (void)add_floor(ctx, x, y);
        if (gml_float(ctx, 3) < 1) {
            (void)add_floor(ctx, x - 1, y);
            (void)add_floor(ctx, x + 1, y);
            (void)add_floor(ctx, x, y - 1);
            (void)add_floor(ctx, x, y + 1);
        }
        break;
    case 104:
        if (ctx->floor_count < 4) add_around8(ctx, x, y);
        offset_x = gml_choose(ctx, (int[]){2, -2}, 2);
        offset_y = gml_choose(ctx, (int[]){2, -2}, 2);
        maker->x = (int16_t)(x + offset_x);
        maker->y = (int16_t)(y + offset_y);
        add_around8(ctx, maker->x, maker->y);
        break;
    case 105:
        if (gml_float(ctx, 4) < 1) add_square_2(ctx, x, y);
        else (void)add_floor(ctx, x, y);
        break;
    default:
        (void)add_floor(ctx, x, y);
        break;
    }

    /* GML turn distributions, copied from scrMakeFloor.gml:243-284. */
    old_direction = maker->direction;
    switch (area) {
    case 0: {
        static const int v[] = {0, 90, -90, 90, -90, 180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 6) + 360) % 360);
        break;
    }
    case 2: case 102: {
        static const int v[] = {0,0,0,0,0,0,0,0,90,-90,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 13) + 360) % 360);
        break;
    }
    case 3: {
        static const int v[] = {0,0,0,0,90,-90};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 6) + 360) % 360);
        break;
    }
    case 4: {
        static const int v[] = {0,0,0,0,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 7) + 360) % 360);
        break;
    }
    case 5: {
        static const int v[] = {0,0,0,0,0,0,0,0,0,0,0,0,180,180,INT_MIN};
        int turn = gml_choose(ctx, v, 15);
        if (turn == INT_MIN) turn = gml_choose(ctx, (int[]){90,-90}, 2);
        maker->direction = (int16_t)((maker->direction + turn + 360) % 360);
        break;
    }
    case 6: {
        static const int v[] = {0,0,0,0,0,0,0,0,0,0,0,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 14) + 360) % 360);
        break;
    }
    case 7: {
        static const int v[] = {0,0,0,0,0,0,0,0,0,0,0,0,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 15) + 360) % 360);
        break;
    }
    case 100: {
        static const int v[] = {0,0,0,0,0,0,0,0,0,0,90,-90,180,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 14) + 360) % 360);
        break;
    }
    case 101: {
        static const int v[] = {0,0,0,90,-90,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 8) + 360) % 360);
        break;
    }
    case 103: {
        static const int v[] = {0,0,0,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 6) + 360) % 360);
        break;
    }
    case 105: {
        static const int v[] = {0,0,0,0,0,90,-90,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 10) + 360) % 360);
        break;
    }
    case 106: {
        static const int v[] = {0,90,-90,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 6) + 360) % 360);
        break;
    }
    default: {
        static const int v[] = {0,0,0,0,0,0,0,0,0,90,-90,90,-90,180};
        maker->direction = (int16_t)((maker->direction + gml_choose(ctx, v, 14) + 360) % 360);
        break;
    }
    }

    trn = maker->direction - old_direction;
    if (trn > 180) trn -= 360;
    if (trn < -180) trn += 360;

    if (abs(trn) == 90 && area == 6 && gml_float(ctx, 2) < 1) {
        add_around8(ctx, maker->x, maker->y);
        if (gml_float(ctx, 3) < 1) {
            /* scrMakeFloor.gml:297-302: mark up to 4 corner cells for Server props (75% each) */
            int corner;
            for (corner = 0; corner < 4; ++corner) {
                if (gml_float(ctx, 4) < 3) {
                    int sx = maker->x + ((corner & 1) ? 1 : -1);
                    int sy = maker->y + ((corner & 2) ? 1 : -1);
                    if (sx > 0 && sy > 0 && sx < ctx->config->width - 1 && sy < ctx->config->height - 1) {
                        size_t si = cell_index((uint16_t)sx, (uint16_t)sy, ctx->config->width);
                        if (ctx->tiles[si] == NT_TILE_FLOOR)
                            ctx->flags[si] |= NT_CANDIDATE_SERVER;
                    }
                }
            }
        }
    }
    if ((abs(trn) == 180 || (abs(trn) == 90 && (area == 3 || area == 104))) &&
        ((maker->x - ctx->origin_x) * (maker->x - ctx->origin_x) +
         (maker->y - ctx->origin_y) * (maker->y - ctx->origin_y)) > 3) {
        (void)add_floor(ctx, maker->x, maker->y);
        if (area != 107 && area != 0)
            (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_WEAPON);
    }

    /* FloorMaker termination and branching, GML lines 309-458. */
    {
        bool destroy = false;
        int spawn_dx = maker->x - ctx->origin_x;
        int spawn_dy = maker->y - ctx->origin_y;
        bool far_from_spawn = spawn_dx * spawn_dx + spawn_dy * spawn_dy > 3;
        double test;
        switch (area) {
        case 0:
            if (gml_float(ctx, 19 + maker_count) > 22) {
                destroy = true;
                if (far_from_spawn) (void)add_floor(ctx, maker->x, maker->y);
            }
            if (gml_float(ctx, 4) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 106:
            if (gml_float(ctx, 10) < 1 && far_from_spawn) {
                (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                (void)add_floor(ctx, maker->x, maker->y);
            }
            if (ctx->floor_count > (unsigned)maker_count * 28u)
                (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 1: case 101:
            if (gml_float(ctx, 19 + maker_count) > 20) {
                destroy = true;
                if (far_from_spawn) {
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                    (void)add_floor(ctx, maker->x, maker->y);
                }
            }
            if (gml_float(ctx, 8) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 2:
            if (gml_float(ctx, 14 + maker_count) > 15) {
                if (far_from_spawn) {
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                    (void)add_floor(ctx, maker->x, maker->y);
                }
                destroy = true;
            }
            if (gml_float(ctx, 15) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 3:
            if (gml_float(ctx, 39 + maker_count) > 40) {
                if (far_from_spawn) {
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                    (void)add_floor(ctx, maker->x, maker->y);
                }
                destroy = true;
            }
            if (gml_float(ctx, 25) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 4: case 104:
            if (area == 104) {
                test = gml_float(ctx, 4);
                if (test >= 1) break;
            }
            if (gml_float(ctx, 9 + maker_count) > 10) {
                destroy = true;
                if (far_from_spawn) {
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                    (void)add_floor(ctx, maker->x, maker->y);
                }
            }
            if (gml_float(ctx, 4) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 5:
            if (gml_float(ctx, 14 + maker_count) > 15) {
                destroy = true;
                if (far_from_spawn) {
                    (void)add_floor(ctx, maker->x, maker->y);
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                }
            }
            if (gml_float(ctx, 15) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 6:
            if (gml_float(ctx, 21 + maker_count) > 22) {
                destroy = true;
                if (far_from_spawn) {
                    (void)add_floor(ctx, maker->x, maker->y);
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                }
            }
            if (gml_float(ctx, 20) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 7: case 102:
            if (area == 7) {
                if (gml_float(ctx, 8 + maker_count) > 9) {
                    destroy = true;
                    if (far_from_spawn) {
                        (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                        (void)add_floor(ctx, maker->x, maker->y);
                    }
                }
                if (gml_float(ctx, 16) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            }
            if (gml_float(ctx, 9 + maker_count) > 10) {
                if (far_from_spawn) {
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                    (void)add_floor(ctx, maker->x, maker->y);
                }
                destroy = true;
            }
            if (gml_float(ctx, 5) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        case 103: case 107:
            if (gml_float(ctx, 31 + maker_count) > 32) {
                destroy = true;
                if (far_from_spawn) {
                    (void)add_floor(ctx, maker->x, maker->y);
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                }
            }
            if (gml_float(ctx, 20) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
            break;
        default:
            break;
        }
        if (area == 101 || area == 105) {
            if (gml_float(ctx, 19 + maker_count) > 20) {
                destroy = true;
                if (far_from_spawn) {
                    (void)add_chest_marker(ctx, maker->x, maker->y, NT_CANDIDATE_MARK_AMMO);
                    (void)add_floor(ctx, maker->x, maker->y);
                }
            }
            if (gml_float(ctx, 14) < 1) (void)add_maker(ctx, maker->x, maker->y, true);
        }
        if (destroy) maker->active = 0;
    }
}

static uint32_t level_seed(const NtLevelGenConfig *config)
{
    int64_t seed = config->seed;
    int64_t value;
    if (config->area_id == 100) return (uint32_t)(seed % GML_RNG_MOD);
    value = seed + (int64_t)config->area_id * 80687 +
        (int64_t)config->subarea * 56041 + (int64_t)config->loops * 90023;
    value %= GML_RNG_MOD;
    if (value < 0) value += GML_RNG_MOD;
    /* Adapted per user request: GML scrRngStatesReset.gml:12-14 fixed HQ 1-3/2-3 to (subarea + 24),
       making HQ 1-3 and 2-3 identical every run. Keep seed-dependent variation for HQ 1-3 and 2-3
       (HQ 3-3 boss arena remains fixed in create_fixed_layout). */
    return (uint32_t)value;
}

/* GenCont/Step_0.gml + scrArea.gml:139-151: while the floors around the start
   are crowded, push the whole level one cell away and leave a floor behind. */
static void apply_safespawn(GenContext *ctx, unsigned max_subarea)
{
    static const int sx[4] = { 1, 0, -1, 0 }, sy[4] = { 0, -1, 0, 1 };
    const NtLevelGenConfig *cfg = ctx->config;
    const int w = cfg->width, h = cfg->height;
    const float safedis = cfg->loops ? 96.0f : 64.0f;
    const unsigned limit = cfg->loops ? 8u : 5u; /* ceil(safedis / 32 * 2.5) */
    uint32_t mix = (cfg->seed ^ 0x5AFED1A0u) * 0x9E3779B9u;
    int mx, my, pass;
    if (cfg->area_id == 0 || cfg->area_id == 100 || cfg->area_id == 107 ||
        ((cfg->area_id == 7 || cfg->area_id == 106) && cfg->subarea >= max_subarea))
        return;
    mix ^= mix >> 16;
    mx = sx[mix % 4u];
    my = sy[mix % 4u];
    for (pass = 0; pass < 64; ++pass) {
        unsigned near_floors = 0u;
        int x, y, i, j;
        for (y = -4; y <= 4; ++y) for (x = -4; x <= 4; ++x) {
            const float ex = (float)abs(x) * 32.0f - 16.0f, ey = (float)abs(y) * 32.0f - 16.0f;
            const float ddx = ex > 0.0f ? ex : 0.0f, ddy = ey > 0.0f ? ey : 0.0f;
            const int cx = ctx->origin_x + x, cy = ctx->origin_y + y;
            if (cx < 0 || cy < 0 || cx >= w || cy >= h) continue;
            if (ctx->tiles[cell_index((uint16_t)cx, (uint16_t)cy, cfg->width)] == NT_TILE_FLOOR &&
                ddx * ddx + ddy * ddy <= safedis * safedis) ++near_floors;
        }
        if (near_floors < limit) return;
        { /* The GML level is unbounded; here a shift must not push floors off the grid. */
            unsigned turn;
            for (turn = 0u; turn < 4u; ++turn) {
                const int dx = sx[(mix + turn) % 4u], dy = sy[(mix + turn) % 4u];
                bool fits = true;
                for (y = 1; fits && y < h - 1; ++y) for (x = 1; x < w - 1; ++x) {
                    if (ctx->tiles[cell_index((uint16_t)x, (uint16_t)y, cfg->width)] != NT_TILE_FLOOR) continue;
                    if (x + dx < 1 || x + dx > w - 2 || y + dy < 1 || y + dy > h - 2) { fits = false; break; }
                }
                if (fits) { mx = dx; my = dy; break; }
            }
            if (turn == 4u) return; /* no room to move in any direction */
        }
        for (j = 0; j < h; ++j) {
            y = my > 0 ? h - 1 - j : j;
            for (i = 0; i < w; ++i) {
                const int px = (x = mx > 0 ? w - 1 - i : i) - mx, py = y - my;
                const size_t to = cell_index((uint16_t)x, (uint16_t)y, cfg->width);
                uint8_t tile = NT_TILE_VOID, flag = 0u;
                if (px >= 0 && py >= 0 && px < w && py < h && x > 0 && y > 0 &&
                    x < w - 1 && y < h - 1) {
                    const size_t from = cell_index((uint16_t)px, (uint16_t)py, cfg->width);
                    tile = ctx->tiles[from];
                    flag = ctx->flags[from];
                }
                ctx->tiles[to] = tile;
                ctx->flags[to] = flag;
            }
        }
        ctx->styleb = 0u;
        (void)add_floor(ctx, ctx->origin_x, ctx->origin_y);
        ctx->floor_count = 0u;
        for (i = 0; i < w * h; ++i) if (ctx->tiles[i] == NT_TILE_FLOOR) ++ctx->floor_count;
    }
}

static void place_walls_and_candidates(GenContext *ctx, NtLevelGenResult *result)
{
    int x, y, dx, dy;
    size_t i;
    uint16_t width = ctx->config->width, height = ctx->config->height;
    for (y = 1; y < height - 1; ++y) for (x = 1; x < width - 1; ++x) {
        i = cell_index((uint16_t)x, (uint16_t)y, width);
        if (ctx->tiles[i] != NT_TILE_FLOOR) continue;
        for (dy = -1; dy <= 1; ++dy) for (dx = -1; dx <= 1; ++dx) {
            size_t neighbor;
            int nx = x + dx, ny = y + dy;
            if (!dx && !dy) continue;
            neighbor = cell_index((uint16_t)nx, (uint16_t)ny, width);
            if (ctx->tiles[neighbor] == NT_TILE_VOID)
                ctx->tiles[neighbor] = NT_TILE_WALL;
        }
    }
    /* 4-connected BFS flood-fill from player spawn: seal unreachable isolated floor pockets
       so enemies, teleporters, and chests can NEVER spawn in inaccessible rooms.
       Supports full 3DS 64x128 = 8192-cell maps (static BSS, 0 bytes on stack). */
    if ((size_t)width * height <= 8192u &&
        result->start_x < width && result->start_y < height) {
        static uint8_t reachable[8192];
        static uint16_t queue[8192];
        static const int bdx[4] = {1, -1, 0, 0};
        static const int bdy[4] = {0, 0, 1, -1};
        const size_t total = (size_t)width * height;
        size_t head = 0u, tail = 0u;
        const size_t start_i = cell_index(result->start_x, result->start_y, width);
        memset(reachable, 0, total);
        if (ctx->tiles[start_i] == NT_TILE_FLOOR) {
            reachable[start_i] = 1u;
            queue[tail++] = (uint16_t)start_i;
            while (head < tail) {
                const uint16_t cur = queue[head++];
                const int cx = (int)(cur % width);
                const int cy = (int)(cur / width);
                int d;
                for (d = 0; d < 4; ++d) {
                    const int nx = cx + bdx[d], ny = cy + bdy[d];
                    size_t ni;
                    if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                    ni = cell_index((uint16_t)nx, (uint16_t)ny, width);
                    if (!reachable[ni] && ctx->tiles[ni] == NT_TILE_FLOOR) {
                        reachable[ni] = 1u;
                        queue[tail++] = (uint16_t)ni;
                    }
                }
            }
            for (i = 0; i < total; ++i) {
                if (ctx->tiles[i] == NT_TILE_FLOOR && !reachable[i]) {
                    ctx->tiles[i] = NT_TILE_WALL;
                    ctx->flags[i] = 0u;
                    if (ctx->floor_count > 1u) --ctx->floor_count;
                }
            }
            result->floor_count = ctx->floor_count;
        }
    }
    for (y = 0; y < height; ++y) for (x = 0; x < width; ++x) {
        int sx = x - result->start_x, sy = y - result->start_y;
        /* scrPopulate.gml:14,33: _spawndist = 150px in City 5-3 (>21 cells^2), 120px elsewhere (>14 cells^2) */
        const int min_d2 = (ctx->config->area_id == 5 && ctx->config->subarea == 3) ? 21 : 14;
        i = cell_index((uint16_t)x, (uint16_t)y, width);
        if (ctx->tiles[i] == NT_TILE_FLOOR) {
            ctx->flags[i] |= NT_CANDIDATE_PROP;
            if (sx * sx + sy * sy > min_d2) ctx->flags[i] |= NT_CANDIDATE_ENEMY;
        }
    }
    i = cell_index(result->exit_x, result->exit_y, width);
    ctx->flags[i] |= NT_CANDIDATE_EXIT;
}

bool nt_levelgen_generate(const NtLevelGenConfig *config,
    uint8_t *tiles, size_t tile_capacity,
    uint8_t *candidate_flags, size_t candidate_capacity,
    NtLevelGenMaker *makers, size_t maker_capacity,
    NtLevelGenResult *result)
{
    const NtAreaParams *area;
    GenContext ctx;
    uint16_t width, height;
    size_t cells, i, frame;
    int origin_x, origin_y;
    unsigned max_subarea;

    if (!config || !tiles || !candidate_flags || !makers || !maker_capacity || !result)
        return false;
    width = config->width; height = config->height;
    if (width < 8 || height < 8) return false;
    cells = (size_t)width * height;
    if (cells > UINT16_MAX || tile_capacity < cells || candidate_capacity < cells)
        return false;
    area = nt_area_params_find(config->area_id, config->subarea);
    if (!area) return false;

    memset(tiles, 0, cells);
    memset(candidate_flags, 0, cells);
    memset(makers, 0, maker_capacity * sizeof(*makers));
    memset(result, 0, sizeof(*result));
    origin_x = width / 2;
    origin_y = height / 2;
    max_subarea = area->max_subarea;
    if (config->area_id == 7 && config->subarea == max_subarea &&
        origin_y < 52 && height >= 56)
        origin_y = height - 8; /* Fit all 48 Throne Hall rows + 4 generator alcoves in grid. */
    result->start_x = (uint16_t)origin_x;
    result->start_y = (uint16_t)origin_y;
    result->exit_x = (uint16_t)origin_x;
    result->exit_y = (uint16_t)origin_y;
    result->goal = area->generation_goal;
    result->area_id = config->area_id;
    result->subarea = config->subarea;
    ctx.config = config; ctx.tiles = tiles; ctx.flags = candidate_flags;
    ctx.makers = makers; ctx.maker_capacity = maker_capacity; ctx.cells = cells;
    ctx.floor_count = 0; ctx.rng_state = level_seed(config); ctx.failed = 0;
    ctx.origin_x = origin_x; ctx.origin_y = origin_y;
    ctx.styleb = 0u; ctx.makers_made = 0u; ctx.current = NULL;

    if (config->area_id == 0) {
        int dx, dy, n;
        for (dy = -1; dy <= 1; ++dy)
            for (dx = -2; dx <= 2; ++dx)
                (void)add_floor(&ctx, origin_x + dx, origin_y + dy);
        for (n = 0; n < 7; ++n) (void)add_maker(&ctx, origin_x, origin_y, true);
    }
    if (config->area_id == 106 && config->subarea == max_subarea) {
        create_fixed_layout(&ctx, config->area_id, config->subarea,
            max_subarea, origin_x, origin_y);
        result->struct_x0 = (uint16_t)origin_x;
        result->struct_y0 = (uint16_t)origin_y;
    } else {
        if (config->area_id == 7 && config->subarea == max_subarea) {
            (void)add_maker(&ctx, origin_x, origin_y, true);
        } else {
            (void)add_maker(&ctx, origin_x, origin_y, true);
        }
        (void)add_floor(&ctx, origin_x, origin_y);
    }
    if (ctx.failed) return false;

    for (frame = 0; frame < NT_MAX_GENERATION_FRAMES && active_makers(&ctx); ++frame) {
        size_t maker_count_before = active_makers(&ctx);
        size_t processed = 0;
        for (i = 0; i < ctx.maker_capacity && processed < maker_count_before; ++i) {
            NtLevelGenMaker *maker = &makers[i];
            if (!maker->active) continue;
            processed++;
            ctx.styleb = maker->styleb;
            ctx.current = maker;
            if (config->area_id == 7 && config->subarea == max_subarea) {
                create_fixed_layout(&ctx, 7, config->subarea, max_subarea,
                    maker->x, maker->y);
                maker->active = 0;
                continue;
            }
            if (ctx.floor_count > area->generation_goal) {
                int dx = maker->x - origin_x, dy = maker->y - origin_y;
                if (dx * dx + dy * dy > 3) {
                    (void)add_floor(&ctx, maker->x, maker->y);
                    (void)add_chest_marker(&ctx, maker->x, maker->y, 0u);
                }
                maker->active = 0;
                continue;
            }
            /* instance_number(FloorMaker) is read live: a maker that died earlier in this
               frame no longer counts, so the last maker can never roll its own death
               (e.g. desert: rng_float(19 + 1) > 20 is impossible). */
            make_floor_pattern(&ctx, maker, config->area_id,
                config->subarea, max_subarea, (int)active_makers(&ctx));
            if (ctx.failed) return false;
            if (maker->active) { /* the GML room is unbounded; here a maker that reaches the edge turns back */
                const int lo = 2, hi_x = (int)config->width - 3, hi_y = (int)config->height - 3;
                if (maker->x < lo || maker->x > hi_x || maker->y < lo || maker->y > hi_y) {
                    if (maker->x < lo) maker->x = (int16_t)lo;
                    if (maker->x > hi_x) maker->x = (int16_t)hi_x;
                    if (maker->y < lo) maker->y = (int16_t)lo;
                    if (maker->y > hi_y) maker->y = (int16_t)hi_y;
                    maker->direction = (int16_t)((maker->direction + 180) % 360);
                }
            }
        }
        ctx.current = NULL;
        result->frames++;
        if (active_makers(&ctx) > result->maker_peak)
            result->maker_peak = (uint16_t)active_makers(&ctx);
        if (ctx.failed) return false;
    }
    if (active_makers(&ctx)) return false;

    if (config->area_id == 7 && config->subarea == max_subarea) {
        /* GML fixed throne arena is intentionally below its nominal goal. */
        result->struct_x0 = (uint16_t)origin_x;
        result->struct_y0 = (uint16_t)origin_y;
    }
    if (config->area_id == 100) {
        /* GenCont/Alarm_2.gml:7-10 + CrownPickup/Create_0.gml:1-50 + VaultStatue/Create_0.gml:18-51:
           Find furthest Floor from start, carve 5x5 Crown Pedestal sanctuary room, and carve
           2 VaultStatue 5x5 rooms at 128px (4 cells) along two distinct cardinal directions. */
        static const int vdx[4] = { 4, 0, -4, 0 };
        static const int vdy[4] = { 0, -4, 0, 4 };
        int best_x = origin_x, best_y = origin_y;
        int best_d2 = -1;
        int x, y;
        int dir1, dir2, s;
        for (y = 7; y + 7 < (int)config->height; ++y) {
            for (x = 7; x + 7 < (int)config->width; ++x) {
                int dx, dy, d2;
                if (tiles[(size_t)y * config->width + (size_t)x] != NT_TILE_FLOOR) continue;
                dx = x - origin_x;
                dy = y - origin_y;
                d2 = dx * dx + dy * dy;
                if (d2 > best_d2) { best_d2 = d2; best_x = x; best_y = y; }
            }
        }
        /* Carve 5x5 sanctuary around (best_x, best_y) matching CrownPickup/Create_0.gml:3-30 */
        for (y = -2; y <= 2; ++y) {
            for (x = -2; x <= 2; ++x) {
                (void)add_floor(&ctx, best_x + x, best_y + y);
            }
        }
        result->struct_x0 = (uint16_t)best_x;
        result->struct_y0 = (uint16_t)best_y;
        /* CrownPickup/Create_0.gml:37-50: 4 statues from the 3rd visit, 2 on the 2nd
           (or when already crowned), none on the 1st; their rooms exist only with them. */
        dir1 = (int)(gml_next(&ctx) % 4u);
        dir2 = (dir1 + 1 + (int)(gml_next(&ctx) % 3u)) % 4;
        result->vault_statue_count = 0u;
        for (s = 0; s < (config->vault_statues >= 4u ? 4 : (config->vault_statues ? 2 : 0)); ++s) {
            int d = config->vault_statues >= 4u ? s : ((s == 0) ? dir1 : dir2);
            int sx = best_x + vdx[d];
            int sy = best_y + vdy[d];
            if (sx >= 3 && sy >= 3 && sx + 3 < (int)config->width && sy + 3 < (int)config->height) {
                for (y = -2; y <= 2; ++y) {
                    for (x = -2; x <= 2; ++x) {
                        (void)add_floor(&ctx, sx + x, sy + y);
                    }
                }
                result->vault_statue_x[result->vault_statue_count] = (uint16_t)sx;
                result->vault_statue_y[result->vault_statue_count] = (uint16_t)sy;
                result->vault_statue_count++;
            }
        }
    }
    if (config->area_id == 107) {
        /* objects/GenCont/Alarm_2.gml:28-105: append 11x7 lower hall (with symmetric
           GiantWeaponChest markers) and 10x7 upper hall to Y.V.'s Crib. */
        int lowx = origin_x, lowy = -1;
        int highx = origin_x, highy = (int)config->height;
        int x, y;
        for (y = 0; y < (int)config->height; ++y) {
            for (x = 0; x < (int)config->width; ++x) {
                if (tiles[(size_t)y * config->width + (size_t)x] != NT_TILE_FLOOR) continue;
                if (y > lowy) { lowx = x; lowy = y; }
                if (y < highy) { highx = x; highy = y; }
            }
        }
        if (lowy >= 0) {
            for (x = -5; x <= 5; ++x)
                for (y = 1; y <= 7; ++y)
                    (void)add_floor(&ctx, lowx + x, lowy + y);
            result->struct_x0 = (uint16_t)lowx;
            result->struct_y0 = (uint16_t)lowy;
        }
        if (highy < (int)config->height) {
            for (x = -5; x < 5; ++x)
                for (y = 0; y < 7; ++y)
                    (void)add_floor(&ctx, highx + x, highy + 1 - y);
            result->struct_x1 = (uint16_t)highx;
            result->struct_y1 = (uint16_t)highy;
        }
        if (!ctx.floor_count) return false;
        result->floor_count = ctx.floor_count;
        place_walls_and_candidates(&ctx, result);
        /* GenCont/Alarm_2.gml:68-69: exact symmetric GiantWeaponChest spots in lower 11x7 room. */
        for (i = 0; i < (size_t)config->width * config->height; ++i)
            candidate_flags[i] &= (uint8_t)~(NT_CANDIDATE_CHEST |
                NT_CANDIDATE_MARK_WEAPON | NT_CANDIDATE_MARK_AMMO);
        if (lowy >= 0) {
            (void)add_chest_marker(&ctx, lowx - 3, lowy + 2, NT_CANDIDATE_MARK_WEAPON);
            (void)add_chest_marker(&ctx, lowx + 3, lowy + 2, NT_CANDIDATE_MARK_WEAPON);
        }
        return true;
    }
    if (!ctx.floor_count) return false;
    apply_safespawn(&ctx, max_subarea);
    result->floor_count = ctx.floor_count;
    place_walls_and_candidates(&ctx, result);
    return true;
}

bool nt_levelgen_connected(const uint8_t *tiles, uint16_t width,
    uint16_t height, uint16_t *queue, size_t queue_capacity,
    uint8_t *seen, size_t seen_capacity)
{
    size_t cells, total = 0, head = 0, tail = 0, i;
    int x, y;
    if (!tiles || !queue || !seen || width < 3 || height < 3) return false;
    cells = (size_t)width * height;
    if (cells > UINT16_MAX || queue_capacity < cells || seen_capacity < cells)
        return false;
    memset(seen, 0, cells);
    for (i = 0; i < cells; ++i) if (tiles[i] == NT_TILE_FLOOR) total++;
    if (!total) return false;
    for (i = 0; i < cells; ++i) {
        if (tiles[i] == NT_TILE_FLOOR) {
            queue[tail++] = (uint16_t)i;
            seen[i] = 1;
            break;
        }
    }
    while (head < tail) {
        size_t cell = queue[head++];
        x = (int)(cell % width); y = (int)(cell / width);
#define VISIT_CELL(nx, ny) do { \
    size_t _index = cell_index((uint16_t)(nx), (uint16_t)(ny), width); \
    if (tiles[_index] == NT_TILE_FLOOR && !seen[_index]) { \
        seen[_index] = 1; queue[tail++] = (uint16_t)_index; \
    } \
} while (0)
        if (x > 0) VISIT_CELL(x - 1, y);
        if (x + 1 < width) VISIT_CELL(x + 1, y);
        if (y > 0) VISIT_CELL(x, y - 1);
        if (y + 1 < height) VISIT_CELL(x, y + 1);
#undef VISIT_CELL
    }
    return tail == total;
}
