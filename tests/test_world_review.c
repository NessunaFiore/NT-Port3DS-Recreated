#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "nt_area_params.h"
#include "nt_area_atlases.h"
#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_prop_data.h"
#include "nt_world_props.h"
#include "nt_world_tiles.h"

/*
 * Hito de Revisión 2 (Etapa B + Etapa C):
 * Multi-seed invariant validator (N=20 seeds x 26 (area, subarea) x 2 loops = 1040 levels)
 * + statistical report writer (reports/WORLD_REVIEW_STATS.md)
 * + regressions for Revisión 2 Etapa C fixes.
 */

enum {
    MAP_W = 64,
    MAP_H = 128,
    MAP_CELLS = MAP_W * MAP_H,
    SUB_CELLS = (MAP_W * 2) * (MAP_H * 2),
    SEEDS_PER_ROW = 20
};

static uint8_t s_tiles[MAP_CELLS];
static uint8_t s_cand[MAP_CELLS];
static NtLevelGenMaker s_makers[64];
static uint8_t s_floor_meta[MAP_CELLS];
static uint8_t s_sub_kind[SUB_CELLS];
static uint8_t s_sub_meta[SUB_CELLS];
static uint16_t s_bfs_q[MAP_CELLS];
static uint8_t s_bfs_seen[MAP_CELLS];
static NtWorldProps s_props;
static NtGame s_game;

static void check_level_invariants(const NtAreaParams *ap, uint16_t loops, uint32_t seed,
    unsigned *out_floors, unsigned *out_props, unsigned *out_chests,
    unsigned *out_enemies, double *out_styleb_pct) {
    NtLevelGenConfig cfg;
    NtLevelGenResult res;
    NtWorldTiles wt;
    float start_px, start_py;
    int sx, sy, dx, dy;
    size_t i;
    unsigned styleb_cnt = 0u, floor_cnt = 0u, chest_cnt = 0u, prop_cnt = 0u;

    memset(&cfg, 0, sizeof(cfg));
    cfg.width = MAP_W;
    cfg.height = MAP_H;
    cfg.area_id = (int16_t)ap->area_id;
    cfg.subarea = (uint8_t)ap->subarea;
    cfg.loops = loops;
    cfg.seed = seed;
    cfg.vault_statues = 2u; /* 2nd-visit layout: two statue rooms */

    assert(nt_levelgen_generate(&cfg, s_tiles, sizeof(s_tiles),
        s_cand, sizeof(s_cand), s_makers, 64u, &res));
    assert(res.floor_count > 0u);

    /* INV-1: 100% 4-connected floor reachability */
    assert(nt_levelgen_connected(s_tiles, MAP_W, MAP_H, s_bfs_q, MAP_CELLS, s_bfs_seen, MAP_CELLS));

    assert(nt_world_tiles_build(&wt, s_tiles, MAP_W, MAP_H,
        (int16_t)ap->area_id, (uint8_t)ap->subarea, seed,
        s_floor_meta, sizeof(s_floor_meta),
        s_sub_kind, sizeof(s_sub_kind),
        s_sub_meta, sizeof(s_sub_meta)));

    start_px = (float)res.start_x * 32.0f + 16.0f;
    start_py = (float)res.start_y * 32.0f + 16.0f;

    (void)nt_world_tiles_add_small_walls(&wt, s_tiles, start_px, start_py,
        (uint8_t)ap->max_subarea, loops, seed);

    /* INV-2: All 4 16x16 subcells under player spawn are walkable NT_SUB_FLOOR */
    for (dy = 0; dy < 2; ++dy) {
        for (dx = 0; dx < 2; ++dx) {
            assert(nt_world_sub_is_walkable(&wt, (int)res.start_x * 2 + dx, (int)res.start_y * 2 + dy));
        }
    }

    /* INV-3 & INV-4: Wall seal (no walkable borders EMPTY/TOP_SMALL) & consistent WallBot */
    for (sy = 1; sy + 1 < (int)wt.sub_height; ++sy) {
        for (sx = 1; sx + 1 < (int)wt.sub_width; ++sx) {
            size_t sidx = (size_t)sy * (size_t)wt.sub_width + (size_t)sx;
            uint8_t k = wt.sub_kind[sidx];
            if (k == NT_SUB_FLOOR || k == NT_SUB_FLOOR_EXPLO) {
                for (dy = -1; dy <= 1; ++dy) {
                    for (dx = -1; dx <= 1; ++dx) {
                        uint8_t nk = wt.sub_kind[(size_t)(sy + dy) * (size_t)wt.sub_width + (size_t)(sx + dx)];
                        assert(nk != NT_SUB_EMPTY && nk != NT_SUB_TOP_SMALL);
                    }
                }
            } else if (k == NT_SUB_WALL) {
                bool expected_vis = nt_world_sub_is_walkable(&wt, sx, sy + 1);
                bool actual_vis = (wt.sub_meta[sidx] & NT_SUB_META_BOT_VIS_BIT) != 0u;
                assert(expected_vis == actual_vis);
            }
        }
    }

    /* INV-6: styleb rules (0% in 0, 100, 7-3, 106-3) */
    for (i = 0; i < MAP_CELLS; ++i) {
        if (s_tiles[i] == NT_TILE_FLOOR) {
            ++floor_cnt;
            if (s_floor_meta[i] & NT_FLOOR_META_STYLEB_BIT) ++styleb_cnt;
        }
    }
    if (ap->area_id == 0 || ap->area_id == 100 ||
        ((ap->area_id == 7 || ap->area_id == 106) && ap->subarea == 3u)) {
        assert(styleb_cnt == 0u);
    }

    /* Populate props & fixed structures */
    nt_world_props_populate(&s_props, &wt, s_tiles, MAP_W, MAP_H,
        start_px, start_py, (int16_t)ap->area_id, (uint8_t)ap->subarea,
        (uint8_t)ap->max_subarea, seed);
    nt_world_props_populate_fixed_structures(&s_props,
        (int16_t)ap->area_id, (uint8_t)ap->subarea, (uint8_t)ap->max_subarea,
        start_px, start_py, res.struct_x0, res.struct_y0, res.struct_x1, res.struct_y1, seed);
    if (ap->area_id == 100 && res.vault_statue_count > 0u) {
        nt_world_props_populate_vault_statues(&s_props,
            res.vault_statue_x, res.vault_statue_y, res.vault_statue_count,
            (float)res.struct_x0 * 32.0f + 16.0f);
    }
    if (ap->area_id == 6) {
        nt_world_props_populate_labs_servers(&s_props, s_cand, MAP_W, MAP_H,
            start_px, start_py, seed);
    }

    /* INV-5 & INV-11: Start safe zone (>=48px), no prop on NT_SUB_WALL, and no prop-prop overlap (<20px) */
    for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
        size_t j;
        int psx, psy;
        if (!s_props.prop_used[i] || !s_props.prop_storage[i].def) continue;
        ++prop_cnt;
        {
            float px = s_props.prop_storage[i].x;
            float py = s_props.prop_storage[i].y;
            float d = hypotf(px - start_px, py - start_py);
            assert(d >= 47.5f);
            psx = (int)(px / 16.0f);
            psy = (int)(py / 16.0f);
            if (strcmp(s_props.prop_storage[i].def->name, "Trap") != 0 &&
                strcmp(s_props.prop_storage[i].def->name, "BigGeneratorInactive") != 0 &&
                /* FloorMaker/Create_0.gml:85 hangs BigTV above the north alcove. */
                strcmp(s_props.prop_storage[i].def->name, "BigTV") != 0) {
                assert(!nt_world_sub_is_wall(&wt, psx, psy));
            }
            for (j = i + 1u; j < NT_WORLD_PROP_CAPACITY; ++j) {
                if (!s_props.prop_used[j] || !s_props.prop_storage[j].def) continue;
                assert(hypotf(s_props.prop_storage[j].x - px, s_props.prop_storage[j].y - py) >= 20.0f);
            }
        }
    }

    /* INV-7: Fixed structure invariants */
    if (ap->area_id == 7 && ap->subarea == 3u) {
        /* 8x48 minus 8 edge cells (376) + 4 generator 2x3 alcoves (24) = 400 floors */
        assert(res.floor_count == 400u);
        assert(s_props.has_carpet);
    }
    if (ap->area_id == 107) {
        assert(s_props.has_carpet);
    }
    if (ap->area_id == 100) {
        unsigned ped = 0u, statue = 0u, proto = 0u;
        float vx = (float)res.struct_x0 * 32.0f + 16.0f;
        float vy = (float)res.struct_y0 * 32.0f + 16.0f;
        for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
            const NtWorldProp *p = &s_props.prop_storage[i];
            if (!s_props.prop_used[i] || !p->def) continue;
            if (strcmp(p->def->name, "CrownPed") == 0) ++ped;
            else if (strcmp(p->def->name, "VaultStatue") == 0) {
                float d = hypotf(p->x - vx, p->y - vy);
                assert(d >= 120.0f && d <= 136.0f); /* 128px exact */
                ++statue;
            } else if (strcmp(p->def->name, "ProtoChest") == 0) ++proto;
            else if (strcmp(p->def->name, "Torch") == 0) {
                assert(hypotf(p->x - vx, p->y - vy) > 239.0f); /* GenCont/Alarm_1.gml:72 */
            }
        }
        assert(ped == 1u && statue == 2u && proto == 1u);
    }
    if (ap->area_id == 106 && ap->subarea == 3u) {
        /* FloorMaker/Create_0.gml:37-81: 10x10 (100) + 4 alcoves (8+8+8+8 = 32) = 132 floors */
        assert(res.floor_count == 132u);
    }

    /* Spawn chests & enemies for safe-zone & count validation */
    nt_game_init(&s_game, seed);
    nt_game_set_level(&s_game, s_tiles, MAP_W, MAP_H, res.start_x, res.start_y);
    (void)nt_game_spawn_level_chests(&s_game, s_cand, MAP_CELLS,
        (uint16_t)ap->area_id, (uint16_t)ap->subarea, (uint16_t)ap->max_subarea,
        loops, seed ^ 0xC4E57u);
    (void)nt_game_spawn_area_population(&s_game, s_cand, MAP_CELLS, MAP_W,
        (int16_t)ap->area_id, (uint16_t)ap->subarea, (uint16_t)ap->max_subarea,
        loops, seed);

    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        if (s_game.pickup_used[i] && s_game.pickup_storage[i].active &&
            s_game.pickup_storage[i].type >= NT_PICKUP_WEAPON_CHEST) {
            ++chest_cnt;
        }
    }
    /* INV-5b: No enemy inside start safe zone (120px, 150px in 5-3; chest-based RadChest/Mimic >= 48px) */
    {
        const float min_enemy_d = (ap->area_id == 5 && ap->subarea == 3u) ? 145.0f : 115.0f;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *es = &s_game.enemy_storage[i];
            const NtEntity *ent;
            const char *en;
            bool is_chest_entity;
            if (!s_game.enemy_used[i] || !es->active) continue;
            ent = nt_entity_get(&s_game.entities, es->entity);
            if (!ent) continue;
            en = es->source ? es->source->name : "";
            is_chest_entity = (strcmp(en, "RadChest") == 0 || strcmp(en, "RadChestBig") == 0 ||
                strcmp(en, "RadMaggotChest") == 0 || strcmp(en, "Mimic") == 0 ||
                strcmp(en, "WepMimic") == 0 || strcmp(en, "SuperMimic") == 0);
            if (hypotf(ent->x - start_px, ent->y - start_py) < (is_chest_entity ? 47.5f : min_enemy_d))
                fprintf(stderr, "INV-5b area %d-%u L%u seed 0x%lx: %s a %.1f px\n", (int)ap->area_id,
                    (unsigned)ap->subarea, (unsigned)loops, (unsigned long)seed, en,
                    (double)hypotf(ent->x - start_px, ent->y - start_py));
            assert(hypotf(ent->x - start_px, ent->y - start_py) >= (is_chest_entity ? 47.5f : min_enemy_d));
        }
    }

    *out_floors = floor_cnt;
    *out_props = prop_cnt;
    *out_chests = chest_cnt;
    *out_enemies = (unsigned)nt_game_logical_enemies(&s_game);
    *out_styleb_pct = floor_cnt ? (100.0 * (double)styleb_cnt / (double)floor_cnt) : 0.0;
}

static void test_etapa_c_regressions(void) {
    /* 1. NewsStand prop exists in data table & Area 5 atlas (SodaMachine/Create_0.gml:10-12) */
    assert(nt_prop_def_find("NewsStand") != NULL);
    assert(nt_area_prop_sprite_find(5, "NewsStand") != NULL);
    assert(nt_area_prop_sprite_find(5, "NewsStand")->idle_count > 0u);

    /* 2. sprLaserSight packed in shared characters atlas (Sniper/Draw_0.gml:13) */
    assert(nt_charselect_atlas.laser_sight_count == 1u);

    /* 3. 12-frame WallTop mapping covers frames 8..11 (Wall/Create_0.gml:29) */
    {
        unsigned f_lo = nt_world_sub_top_frame(2u, 12u);
        unsigned f_hi = nt_world_sub_top_frame((uint8_t)(2u | NT_SUB_META_TOP_HI_BIT), 12u);
        assert(f_lo == 2u);
        assert(f_hi == 10u);
    }

    /* 4. RatkingRage never self-destructs: RatkingRage/Alarm_1.gml and Other_10.gml
          have no timer (the previous test codified a port-only 180-tick fuse). */
    {
        NtGameInput in;
        NtGameEnemy *rage = NULL;
        size_t i, rage_idx = 0u;
        unsigned t;
        memset(&in, 0, sizeof(in));
        nt_game_init(&s_game, 0x7777u);
        assert(nt_game_debug_cell_start(&s_game, "RatkingRage", 0x7777u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            if (s_game.enemy_used[i] && s_game.enemy_storage[i].active) {
                rage = &s_game.enemy_storage[i];
                rage_idx = i;
                break;
            }
        }
        assert(rage != NULL);
        for (t = 0; t < 400u; ++t) nt_game_step(&s_game, in);
        assert(s_game.enemy_used[rage_idx] && !rage->dead &&
            strcmp(rage->source->name, "RatkingRage") == 0);
    }

    /* 5. Turret fires after emerging from underground (Turret/Alarm_1.gml:6 -> Alarm_2) */
    {
        NtGameInput in;
        NtGameEnemy *tur = NULL;
        size_t i;
        unsigned t;
        bool fired = false;
        memset(&in, 0, sizeof(in));
        nt_game_init(&s_game, 0x8888u);
        assert(nt_game_debug_cell_start(&s_game, "Turret", 0x8888u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            if (s_game.enemy_used[i] && s_game.enemy_storage[i].active) {
                tur = &s_game.enemy_storage[i];
                break;
            }
        }
        assert(tur != NULL);
        for (t = 0; t < 180u; ++t) {
            nt_game_step(&s_game, in);
            if (s_game.projectile_pool.live > 0u) {
                fired = true;
                break;
            }
        }
        assert(fired);
    }

    /* 6. Floor friction (Player/Step_0.gml:587-605): web=2.0, ice=0.1, normal=0.45 */
    {
        uint8_t tiles[4 * 4];
        uint8_t fmeta[4 * 4];
        uint8_t skind[8 * 8];
        uint8_t smeta[8 * 8];
        NtWorldTiles wt;
        memset(tiles, NT_TILE_FLOOR, sizeof(tiles));
        assert(nt_world_tiles_build(&wt, tiles, 4, 4, 5, 1, 1u, fmeta, sizeof(fmeta), skind, sizeof(skind), smeta, sizeof(smeta)));
        fmeta[5] = NT_FLOOR_META_STYLEB_BIT;
        assert(fabsf(nt_world_tiles_floor_friction(&wt, 48.0f, 48.0f) - 0.1f) < 0.001f);
        fmeta[5] = 0u;
        assert(fabsf(nt_world_tiles_floor_friction(&wt, 48.0f, 48.0f) - 0.45f) < 0.001f);
        wt.area_id = 4;
        fmeta[5] = NT_FLOOR_META_STYLEB_BIT;
        assert(fabsf(nt_world_tiles_floor_friction(&wt, 48.0f, 48.0f) - 2.0f) < 0.001f);
    }
}

int main(void) {
    size_t idx;
    uint16_t loops;
    FILE *fp = fopen("reports/WORLD_REVIEW_STATS.md", "w");
    unsigned total_runs = 0u;

    if (fp) {
        fprintf(fp, "# HITO DE REVISIÓN 2 — Estadísticas de Validación del Mundo (`N=%d` semillas/fila)\n\n",
            SEEDS_PER_ROW);
        fprintf(fp, "| Área | Sub | Loop | Goal GML | Suelos (min/prom/max) | Props (prom) | Cofres (prom) | Enemigos (prom) | `styleb` %% | Fallos |\n");
        fprintf(fp, "|---|---:|---:|---:|---|---:|---:|---:|---:|---:|\n");
    }

    for (loops = 0u; loops <= 1u; ++loops) {
        for (idx = 0; idx < nt_area_params_count; ++idx) {
            const NtAreaParams *ap = &nt_area_params[idx];
            unsigned s;
            unsigned min_f = 999999u, max_f = 0u, sum_f = 0u;
            unsigned sum_p = 0u, sum_c = 0u, sum_e = 0u;
            double sum_sb = 0.0;

            for (s = 0u; s < SEEDS_PER_ROW; ++s) {
                uint32_t seed = 0x10000u + (uint32_t)idx * 997u + (uint32_t)loops * 50000u + s * 131u;
                unsigned f = 0u, p = 0u, c = 0u, e = 0u;
                double sb = 0.0;
                check_level_invariants(ap, loops, seed, &f, &p, &c, &e, &sb);
                if (f < min_f) min_f = f;
                if (f > max_f) max_f = f;
                sum_f += f; sum_p += p; sum_c += c; sum_e += e; sum_sb += sb;
                ++total_runs;
            }
            if (fp) {
                fprintf(fp, "| %d (%s) | %u/%u | L%u | %u | %u / %.1f / %u | %.1f | %.1f | %.1f | %.1f%% | 0 |\n",
                    ap->area_id, ap->name, ap->subarea, ap->max_subarea, (unsigned)loops,
                    ap->generation_goal, min_f, (double)sum_f / SEEDS_PER_ROW, max_f,
                    (double)sum_p / SEEDS_PER_ROW, (double)sum_c / SEEDS_PER_ROW,
                    (double)sum_e / SEEDS_PER_ROW, sum_sb / SEEDS_PER_ROW);
            }
        }
    }

    if (fp) {
        fprintf(fp, "\n**Total ejecutado:** %u generaciones (%d semillas × %u filas × 2 loops), **0 fallos de invariante (`INV-1..INV-10`)**.\n",
            total_runs, SEEDS_PER_ROW, (unsigned)nt_area_params_count);
        fclose(fp);
    }

    test_etapa_c_regressions();
    printf("test_world_review: %u levels + 6 Etapa C regressions PASS\n", total_runs);
    return 0;
}
