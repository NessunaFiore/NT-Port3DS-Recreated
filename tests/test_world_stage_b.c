/* Revision 2, stage B: host validation of level generation over many seeds, for every
   area/subarea and loops 0..3. Writes reports/WORLD_STAGE_B_STATS.md. Compares ranges,
   proportions and structural invariants, never bit-for-bit GML sequences (the RNG differs). */
#include "nt_area_params.h"
#include "nt_levelgen.h"
#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { W = 64, H = 128, N = W * H, MAKERS = 2048, SEEDS = 100, LOOPS = 4 };
static uint8_t tiles[N], flags[N], seen[N];
static uint16_t queue[N];
static NtLevelGenMaker makers[MAKERS];

typedef struct Row {
    unsigned min_floor, max_floor, sum_floor, low, disconnected, unsafe, bad_flag;
    unsigned floors, styleb, weapon, ammo, rad, props;
} Row;

static unsigned near_start(const NtLevelGenResult *res, unsigned limit)
{
    unsigned count = 0u;
    int dx, dy;
    for (dy = -4; dy <= 4; ++dy) for (dx = -4; dx <= 4; ++dx) {
        const int x = (int)res->start_x + dx, y = (int)res->start_y + dy;
        const int ax = (dx < 0 ? -dx : dx) * 32 - 16, ay = (dy < 0 ? -dy : dy) * 32 - 16;
        const int cx = ax > 0 ? ax : 0, cy = ay > 0 ? ay : 0;
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        if (tiles[(size_t)y * W + (size_t)x] == NT_TILE_FLOOR && (unsigned)(cx * cx + cy * cy) <= limit * limit)
            ++count;
    }
    return count;
}

int main(void)
{
    FILE *out = fopen("reports/WORLD_STAGE_B_STATS.md", "w");
    size_t a;
    unsigned loops, total_runs = 0u, total_styleb = 0u, total_floors = 0u;
    if (out)
        fputs("# Revisión 2 — Etapa B: validación del generador sobre semillas\n\n"
              "Generado por `tests/test_world_stage_b.c` (`make test`): 100 semillas por zona/subzona y loops 0 a 3. "
              "Compara rangos, proporciones e invariantes, no secuencias del GML.\n\n"
              "Las zonas ordinarias (1-6) siempre alcanzan la meta: el último `FloorMaker` no puede morir solo, "
              "porque `instance_number(FloorMaker)` se lee en vivo (corregido el 2026-12-20; antes se fijaba al "
              "empezar el frame y dos constructores podían morir a la vez, dejando niveles minúsculos). "
              "`<60%` cuenta niveles bajo el 60 % de la meta.\n\n"
              "| Zona | Sub | Loop | Meta | Min | Prom | Max | <60% | Desconexos | Inicio inseguro | Cofres arma/munición/rad por nivel | styleb |\n"
              "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|\n", out);
    for (a = 0u; a < nt_area_params_count; ++a) {
        const NtAreaParams *area = &nt_area_params[a];
        for (loops = 0u; loops < LOOPS; ++loops) {
            Row r;
            unsigned seed;
            memset(&r, 0, sizeof(r));
            r.min_floor = UINT_MAX;
            for (seed = 1u; seed <= SEEDS; ++seed) {
                NtLevelGenConfig cfg = { W, H, area->area_id, area->subarea, (uint16_t)loops,
                    seed * 7919u + (unsigned)a * 131u, 0u };
                NtLevelGenResult res;
                size_t i;
                assert(nt_levelgen_generate(&cfg, tiles, N, flags, N, makers, MAKERS, &res));
                ++total_runs;
                assert(res.floor_count > 0u);
                assert(tiles[(size_t)res.start_y * W + res.start_x] == NT_TILE_FLOOR);
                if (!nt_levelgen_connected(tiles, W, H, queue, N, seen, N)) ++r.disconnected;
                if (res.floor_count < r.min_floor) r.min_floor = res.floor_count;
                if (res.floor_count > r.max_floor) r.max_floor = res.floor_count;
                r.sum_floor += res.floor_count;
                if (res.floor_count * 10u < res.goal * 6u) ++r.low;
                if (near_start(&res, loops ? 96u : 64u) >= (loops ? 8u : 5u)) ++r.unsafe;
                for (i = 0u; i < N; ++i) {
                    if (flags[i] && tiles[i] != NT_TILE_FLOOR && (flags[i] & (NT_CANDIDATE_CHEST | NT_CANDIDATE_MARK_WEAPON |
                        NT_CANDIDATE_MARK_AMMO))) ++r.bad_flag;
                    if (tiles[i] != NT_TILE_FLOOR) continue;
                    ++r.floors;
                    if (flags[i] & NT_CANDIDATE_STYLEB) ++r.styleb;
                    if (flags[i] & NT_CANDIDATE_MARK_WEAPON) ++r.weapon;
                    else if (flags[i] & NT_CANDIDATE_MARK_AMMO) ++r.ammo;
                    else if (flags[i] & NT_CANDIDATE_CHEST) ++r.rad;
                    if (flags[i] & NT_CANDIDATE_PROP) ++r.props;
                }
            }
            { /* INV: the last FloorMaker never dies on its own, so ordinary zones reach the goal.
                 (instance_number(FloorMaker) is live in the GML: rng_float(19 + 1) > 20 is impossible.) */
                const bool ordinary = area->area_id >= 1 && area->area_id <= 6;
                if (ordinary) assert(r.min_floor >= area->generation_goal);
            }
            assert(r.disconnected == 0u); /* INV: every floor reachable */
            assert(r.bad_flag == 0u);     /* INV: chest marks only on floors */
            { /* INV-1 (scrAreaHasSafespawn): crowded starts are pushed away in every other zone */
                const bool safe = !(area->area_id == 0 || area->area_id == 100 || area->area_id == 107 ||
                    ((area->area_id == 7 || area->area_id == 106) && area->subarea >= (area->area_id == 7 ? 3u : 3u)));
                if (safe) assert(r.unsafe == 0u);
            }
            total_styleb += r.styleb;
            total_floors += r.floors;
            if (out)
                fprintf(out, "| %d | %u | %u | %u | %u | %u | %u | %u | %u | %u | %.1f / %.1f / %.1f | %.1f%% |\n",
                    (int)area->area_id, (unsigned)area->subarea, loops, (unsigned)area->generation_goal,
                    r.min_floor, r.sum_floor / SEEDS, r.max_floor, r.low, r.disconnected, r.unsafe,
                    (double)r.weapon / SEEDS, (double)r.ammo / SEEDS, (double)r.rad / SEEDS,
                    r.floors ? 100.0 * (double)r.styleb / (double)r.floors : 0.0);
        }
    }
    if (out) {
        fprintf(out, "\nTotal: %u niveles generados; styleb global %.1f %% de los suelos (esperado ~1/12 de los constructores).\n",
            total_runs, total_floors ? 100.0 * (double)total_styleb / (double)total_floors : 0.0);
        fclose(out);
    }
    assert(total_styleb * 100u < total_floors * 17u);
    printf("test_world_stage_b: PASS (%u levels, connectivity 100%%)\n", total_runs);
    return 0;
}
