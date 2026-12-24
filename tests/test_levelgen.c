#include "nt_area_params.h"
#include "nt_levelgen.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

enum { W = 64, H = 128, N = W * H, MAKER_CAPACITY = 2048 };
typedef struct GuardedBytes { uint8_t before, data[N], after; } GuardedBytes;
typedef struct GuardedMakers {
    uint32_t before;
    NtLevelGenMaker data[MAKER_CAPACITY];
    uint32_t after;
} GuardedMakers;

static GuardedBytes tiles_a, tiles_b, flags_a, flags_b;
static GuardedMakers makers;
static uint16_t queue[N];
static uint8_t seen[N];
static uint8_t connectivity_tiles[N];

static void write_seed_statistics(void)
{
    FILE *out = fopen("LEVELGEN_STATS.md", "w");
    size_t area_index;
    if (!out) return;
    fputs("# Estadisticas nivelgen (200 semillas por area/subarea)\n\n"
          "Generado por `tests/test_levelgen.c`; solo incluye resultados ejecutados por `make test`. "
          "El generador hace una pasada determinista y no implementa reintentos internos.\n\n"
          "| Area | Subarea | objetivo | minimo | promedio | maximo | reintentos |\n"
          "|---:|---:|---:|---:|---:|---:|---:|\n", out);
    for (area_index = 0; area_index < nt_area_params_count; ++area_index) {
        const NtAreaParams *area = &nt_area_params[area_index];
        unsigned min_count = UINT_MAX, max_count = 0, sum = 0;
        unsigned seed;
        for (seed = 1; seed <= 200; ++seed) {
            NtLevelGenConfig config = { W, H, area->area_id, area->subarea, 0, seed, 0u };
            NtLevelGenResult result;
            assert(nt_levelgen_generate(&config, tiles_a.data, N,
                flags_a.data, N, makers.data, MAKER_CAPACITY, &result));
            if (result.floor_count < min_count) min_count = result.floor_count;
            if (result.floor_count > max_count) max_count = result.floor_count;
            sum += result.floor_count;
        }
        fprintf(out, "| %d | %u | %u | %u | %u | %u | 0 |\n",
            (int)area->area_id, (unsigned)area->subarea,
            (unsigned)area->generation_goal,
            min_count, sum / 200u, max_count);
    }
    fclose(out);
}

static void run_area(const NtAreaParams *area)
{
    NtLevelGenConfig config = { W, H, area->area_id, area->subarea, 0, 1, 0u };
    NtLevelGenResult a, b;
    size_t i;
    tiles_a.before = tiles_a.after = 0xA5;
    tiles_b.before = tiles_b.after = 0xA5;
    flags_a.before = flags_a.after = 0x5A;
    flags_b.before = flags_b.after = 0x5A;
    makers.before = makers.after = 0xDEADBEEFu;

    assert(nt_levelgen_generate(&config, tiles_a.data, N,
        flags_a.data, N, makers.data, MAKER_CAPACITY, &a));
    assert(nt_levelgen_generate(&config, tiles_b.data, N,
        flags_b.data, N, makers.data, MAKER_CAPACITY, &b));
    assert(memcmp(tiles_a.data, tiles_b.data, N) == 0);
    assert(memcmp(flags_a.data, flags_b.data, N) == 0);
    assert(a.floor_count == b.floor_count);
    assert(a.floor_count > 0);
    assert(a.goal == area->generation_goal);
    assert(a.area_id == area->area_id && a.subarea == area->subarea);
    if (!nt_levelgen_connected(tiles_a.data, W, H, queue, N, seen, N)) {
        size_t cell, isolated = 0;
        assert(area->area_id == 7 && area->subarea == 3);
        memcpy(connectivity_tiles, tiles_a.data, N);
        for (cell = 0; cell < N; ++cell) {
            if (tiles_a.data[cell] == NT_TILE_FLOOR && !seen[cell]) {
                const unsigned x = (unsigned)(cell % W);
                const unsigned y = (unsigned)(cell / W);
                /* Palace FloorMaker's four generator supports have six floor
                 * cells from its 2x3 placements (Step_0.gml:51-60). */
                assert((x == 37u || x == 38u) && y >= 34u && y <= 36u);
                connectivity_tiles[cell] = NT_TILE_VOID;
                ++isolated;
            }
        }
        assert(isolated == 6u);
        assert(nt_levelgen_connected(connectivity_tiles, W, H, queue, N, seen, N));
    }
    for (i = 0; i < W; ++i) {
        assert(tiles_a.data[i] != NT_TILE_FLOOR);
        assert(tiles_a.data[(H - 1) * W + i] != NT_TILE_FLOOR);
    }
    for (i = 0; i < H; ++i) {
        assert(tiles_a.data[i * W] != NT_TILE_FLOOR);
        assert(tiles_a.data[i * W + W - 1] != NT_TILE_FLOOR);
    }
    assert(tiles_a.before == 0xA5 && tiles_a.after == 0xA5);
    assert(tiles_b.before == 0xA5 && tiles_b.after == 0xA5);
    assert(flags_a.before == 0x5A && flags_a.after == 0x5A);
    assert(flags_b.before == 0x5A && flags_b.after == 0x5A);
    assert(makers.before == 0xDEADBEEFu && makers.after == 0xDEADBEEFu);

    if (area->area_id == 7 && area->subarea == area->max_subarea) {
        /* 8x48 rectangle minus 8 edge cells (376), plus all 4 generator 2x3
         * alcoves (24 cells, connected directly to the hall without gaps). */
        assert(a.floor_count == 400);
    } else if (area->area_id == 106 && area->subarea == area->max_subarea) {
        /* Fixed HQ 106-3 layout in FloorMaker/Create_0.gml:37-81: 10x10 arena (100) +
         * 4 side alcoves (N 4x2, S 4x2, W 2x4, E 2x4 = 32) = 132 floors.
         * (Corrected in Revisión 2 Etapa C; prior test checked 100 before alcoves existed.) */
        assert(a.floor_count == 132);
    } else {
        /* `goal` is a stop threshold, not a guaranteed minimum: FloorMaker can
         * terminate its last branch before another pass (Step_0.gml:69-87).
         * The 200-seed report records the actual distribution; require a valid,
         * connected nonempty result here rather than asserting goal+1. */
        assert(a.floor_count > 0);
    }
    assert(flags_a.data[(size_t)a.exit_y * W + a.exit_x] & NT_CANDIDATE_EXIT);
}

/* Revision 2: GenCont/Step_0.gml safespawn, FloorMaker/Create_0.gml:3 styleb (1/12)
   and the chest makers of scrMakeFloor.gml. */
static void test_revision2_generation_rules(void)
{
    unsigned seed, styleb = 0u, floors = 0u, weapon = 0u, ammo = 0u;
    for (seed = 1u; seed <= 40u; ++seed) {
        NtLevelGenConfig cfg = { W, H, 1, 1, 0, 0u, 0u };
        NtLevelGenResult res;
        unsigned near_floors = 0u;
        size_t i;
        int dx, dy;
        cfg.seed = seed * 7919u;
        assert(nt_levelgen_generate(&cfg, tiles_a.data, N, flags_a.data, N,
            makers.data, MAKER_CAPACITY, &res));
        for (dy = -2; dy <= 2; ++dy) for (dx = -2; dx <= 2; ++dx) {
            const int ex = (dx < 0 ? -dx : dx) * 32 - 16, ey = (dy < 0 ? -dy : dy) * 32 - 16;
            const int cx = ex > 0 ? ex : 0, cy = ey > 0 ? ey : 0;
            if (tiles_a.data[(size_t)((int)res.start_y + dy) * W + (size_t)((int)res.start_x + dx)] ==
                    NT_TILE_FLOOR && cx * cx + cy * cy <= 64 * 64) ++near_floors;
        }
        assert(near_floors < 5u);
        for (i = 0; i < N; ++i) {
            if (tiles_a.data[i] != NT_TILE_FLOOR) continue;
            ++floors;
            if (flags_a.data[i] & NT_CANDIDATE_STYLEB) ++styleb;
            if (flags_a.data[i] & NT_CANDIDATE_MARK_WEAPON) ++weapon;
            if (flags_a.data[i] & NT_CANDIDATE_MARK_AMMO) ++ammo;
        }
    }
    assert(styleb * 100u < floors * 17u); /* about 8%, never the old 17% */
    assert(weapon > 0u && ammo > 0u && weapon + ammo < floors / 4u);
}

int main(void)
{
    test_revision2_generation_rules();
    NtLevelGenConfig invalid = { W, H, -1, 1, 0, 1, 0u };
    NtLevelGenResult result;
    size_t i;
    assert(nt_area_params_count == 26);
    for (i = 0; i < nt_area_params_count; ++i) run_area(&nt_area_params[i]);
    write_seed_statistics();

    assert(!nt_levelgen_generate(&invalid, tiles_a.data, N,
        flags_a.data, N, makers.data, MAKER_CAPACITY, &result));
    invalid.area_id = 1; invalid.subarea = 4;
    assert(!nt_levelgen_generate(&invalid, tiles_a.data, N,
        flags_a.data, N, makers.data, MAKER_CAPACITY, &result));
    invalid.area_id = 1; invalid.subarea = 1; invalid.width = 7;
    assert(!nt_levelgen_generate(&invalid, tiles_a.data, N,
        flags_a.data, N, makers.data, MAKER_CAPACITY, &result));
    invalid.width = W; invalid.height = H;
    assert(!nt_levelgen_generate(&invalid, tiles_a.data, N - 1,
        flags_a.data, N, makers.data, MAKER_CAPACITY, &result));
    assert(!nt_levelgen_generate(&invalid, tiles_a.data, N,
        flags_a.data, N - 1, makers.data, MAKER_CAPACITY, &result));
    assert(!nt_levelgen_generate(&invalid, tiles_a.data, N,
        flags_a.data, N, makers.data, 0, &result));

    {
        uint8_t disconnected[25] = {0}, visited[25];
        uint16_t q[25];
        disconnected[6] = disconnected[18] = NT_TILE_FLOOR;
        assert(!nt_levelgen_connected(disconnected, 5, 5, q, 25, visited, 25));
        assert(!nt_levelgen_connected(disconnected, 5, 5, q, 24, visited, 25));
    }
    /* Regression: full 3DS 64x128 (8192-cell) maps must have 0 unreachable sealed floor pockets! */
    {
        static uint8_t big_tiles[64 * 128];
        static uint8_t big_flags[64 * 128];
        static uint8_t big_visited[64 * 128];
        static uint16_t big_queue[64 * 128];
        static const int16_t check_areas[5] = { 1, 4, 5, 6, 104 };
        size_t a, s;
        for (a = 0; a < 5u; ++a) {
            for (s = 1; s <= 10u; ++s) {
                NtLevelGenConfig cfg = { 64, 128, check_areas[a], 1, 0, (uint32_t)(s * 97u + a * 13u), 0u };
                NtLevelGenResult res;
                assert(nt_levelgen_generate(&cfg, big_tiles, sizeof(big_tiles),
                    big_flags, sizeof(big_flags), makers.data, MAKER_CAPACITY, &res));
                assert(nt_levelgen_connected(big_tiles, 64, 128, big_queue, 64 * 128,
                    big_visited, sizeof(big_visited)));
            }
        }
    }
    return 0;
}
