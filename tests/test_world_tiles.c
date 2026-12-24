#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "nt_levelgen.h"
#include "nt_world_tiles.h"

static uint8_t s_tiles[64 * 128];
static uint8_t s_cand[64 * 128];
static NtLevelGenMaker s_makers[64];
static uint8_t s_floor_meta[64 * 128];
static uint8_t s_sub_kind[128 * 256];
static uint8_t s_sub_meta[128 * 256];

static void test_single_floor_ring_and_lrwh(void) {
    uint8_t tiles[8 * 8];
    uint8_t fmeta[8 * 8];
    uint8_t skind[16 * 16];
    uint8_t smeta[16 * 16];
    NtWorldTiles wt;
    int sx, sy;
    int n_floor = 0, n_wall = 0, n_top = 0, n_bot_vis = 0;
    NtWallOutlineRect rc;

    memset(tiles, NT_TILE_VOID, sizeof(tiles));
    tiles[4 * 8 + 4] = NT_TILE_FLOOR;

    assert(nt_world_tiles_build(&wt, tiles, 8, 8, 1, 1, 12345u,
        fmeta, sizeof(fmeta), skind, sizeof(skind), smeta, sizeof(smeta)));

    for (sy = 0; sy < 16; ++sy) {
        for (sx = 0; sx < 16; ++sx) {
            uint8_t k = skind[sy * 16 + sx];
            if (k == NT_SUB_FLOOR) n_floor++;
            else if (k == NT_SUB_WALL) {
                n_wall++;
                if (smeta[sy * 16 + sx] & NT_SUB_META_BOT_VIS_BIT) {
                    n_bot_vis++;
                    /* Only walls directly above the 2x2 floor (8,7) and (9,7) should have bot_visible */
                    assert(sy == 7 && (sx == 8 || sx == 9));
                }
            } else if (k == NT_SUB_TOP_SMALL) {
                assert((smeta[sy * 16 + sx] & NT_SUB_META_FRAME_MASK) < 8u);
                n_top++;
            }
        }
    }
    assert(n_floor == 4);
    assert(n_wall == 12);
    assert(n_top == 20);
    assert(n_bot_vis == 2);

    /* Top-left wall corner (7,7): neighbors right (8,7) and down (7,8) */
    rc = nt_world_wall_lrwh(&wt, 7, 7);
    assert(rc.l == 0 && rc.r == 0 && rc.w == 20 && rc.h == 20);

    /* Top-middle wall (8,7): neighbors left (7,7) and right (9,7), free up & down */
    rc = nt_world_wall_lrwh(&wt, 8, 7);
    assert(rc.l == 4 && rc.r == 0 && rc.w == 16 && rc.h == 24);

    /* Bottom-right corner (10,10): neighbors left (9,10) and up (10,9) */
    rc = nt_world_wall_lrwh(&wt, 10, 10);
    assert(rc.l == 4 && rc.r == 4 && rc.w == 20 && rc.h == 20);

    /* Isolated wall test */
    memset(skind, NT_SUB_EMPTY, sizeof(skind));
    skind[5 * 16 + 5] = NT_SUB_WALL;
    rc = nt_world_wall_lrwh(&wt, 5, 5);
    assert(rc.l == 0 && rc.r == 0 && rc.w == 24 && rc.h == 24);

    /* Fully surrounded wall test */
    skind[5 * 16 + 4] = NT_SUB_WALL;
    skind[5 * 16 + 6] = NT_SUB_WALL;
    skind[4 * 16 + 5] = NT_SUB_WALL;
    skind[6 * 16 + 5] = NT_SUB_WALL;
    rc = nt_world_wall_lrwh(&wt, 5, 5);
    assert(rc.l == 4 && rc.r == 4 && rc.w == 16 && rc.h == 16);
}

static void test_styleb_rules_by_area(void) {
    uint8_t tiles[16 * 16];
    uint8_t fmeta[16 * 16];
    uint8_t skind[32 * 32];
    uint8_t smeta[32 * 32];
    NtWorldTiles wt;
    int i, styleb_count;

    memset(tiles, NT_TILE_FLOOR, sizeof(tiles));

    /* Excluded areas: Campfire (0), Vault (100), Palace 7-3 */
    {
        const int16_t excl_areas[3] = {0, 100, 7};
        const uint8_t excl_subs[3] = {1, 1, 3};
        int a;
        for (a = 0; a < 3; ++a) {
            assert(nt_world_tiles_build(&wt, tiles, 16, 16, excl_areas[a], excl_subs[a], 99u,
                fmeta, sizeof(fmeta), skind, sizeof(skind), smeta, sizeof(smeta)));
            styleb_count = 0;
            for (i = 0; i < 16 * 16; ++i) {
                if (fmeta[i] & NT_FLOOR_META_STYLEB_BIT) styleb_count++;
            }
            assert(styleb_count == 0);
        }
    }

    /* The Crib (107) does roll styleb: FloorMaker/Create_0.gml only clears it in the Vault and
       in the final arenas, and sprFloor107B exists. */
    assert(nt_world_tiles_build(&wt, tiles, 16, 16, 107, 1, 99u,
        fmeta, sizeof(fmeta), skind, sizeof(skind), smeta, sizeof(smeta)));
    styleb_count = 0;
    for (i = 0; i < 16 * 16; ++i) {
        if (fmeta[i] & NT_FLOOR_META_STYLEB_BIT) styleb_count++;
    }
    assert(styleb_count > 0);

    /* Cursed Caves (104): styleb should appear on ~50% of 4x4 blocks */
    assert(nt_world_tiles_build(&wt, tiles, 16, 16, 104, 1, 42u,
        fmeta, sizeof(fmeta), skind, sizeof(skind), smeta, sizeof(smeta)));
    styleb_count = 0;
    for (i = 0; i < 16 * 16; ++i) {
        if (fmeta[i] & NT_FLOOR_META_STYLEB_BIT) styleb_count++;
    }
    assert(styleb_count > 0 && styleb_count < 16 * 16);
}

/* In the desert the second floor style follows the FloorMakers, not square blocks. */
static void test_styleb_follows_makers(void) {
    static uint8_t tiles[64 * 64], flags[64 * 64], fmeta[64 * 64];
    static uint8_t skind[128 * 128], smeta[128 * 128];
    static NtLevelGenMaker makers[64];
    NtLevelGenConfig config;
    NtLevelGenResult result;
    NtWorldTiles wt;
    uint32_t seed;
    unsigned styled = 0u, total = 0u;
    size_t i;

    memset(&config, 0, sizeof(config));
    config.width = 64; config.height = 64; config.area_id = 1; config.subarea = 1;
    for (seed = 1u; seed <= 20u; ++seed) {
        config.seed = seed;
        if (!nt_levelgen_generate(&config, tiles, sizeof(tiles), flags, sizeof(flags),
                makers, 64u, &result)) continue;
        assert(nt_world_tiles_build(&wt, tiles, 64, 64, 1, 1, seed,
            fmeta, sizeof(fmeta), skind, sizeof(skind), smeta, sizeof(smeta)));
        nt_world_tiles_apply_styleb(&wt, flags);
        for (i = 0; i < sizeof(tiles); ++i) {
            const bool styleb = (fmeta[i] & NT_FLOOR_META_STYLEB_BIT) != 0;
            assert(styleb == (tiles[i] == NT_TILE_FLOOR && (flags[i] & NT_CANDIDATE_STYLEB)));
            styled += styleb;
            total += tiles[i] == NT_TILE_FLOOR;
        }
    }
    assert(styled > 0u && styled < total / 2u);
}

static void test_area_bg_colors(void) {
    uint8_t r, g, b;
    /*
     * Corrected in Revisión 2 Etapa C: prior test encoded scrAreaGetShadowColor (lines 103-123)
     * instead of scrAreaGetBackroundColor (scripts/scrArea/scrArea.gml:60-89).
     */
    nt_world_area_bg_color(0, &r, &g, &b);   assert(r == 0x6A && g == 0x7A && b == 0xAF);
    nt_world_area_bg_color(1, &r, &g, &b);   assert(r == 0xAF && g == 0x8F && b == 0x6A);
    nt_world_area_bg_color(2, &r, &g, &b);   assert(r == 0x4C && g == 0x59 && b == 0x46);
    nt_world_area_bg_color(3, &r, &g, &b);   assert(r == 0x8A && g == 0x96 && b == 0x9E);
    nt_world_area_bg_color(4, &r, &g, &b);   assert(r == 0x81 && g == 0x52 && b == 0xBC);
    nt_world_area_bg_color(5, &r, &g, &b);   assert(r == 0xB4 && g == 0xBD && b == 0xC5);
    nt_world_area_bg_color(6, &r, &g, &b);   assert(r == 0x09 && g == 0x1C && b == 0x20);
    nt_world_area_bg_color(7, &r, &g, &b);   assert(r == 0x61 && g == 0x1D && b == 0x24);
    nt_world_area_bg_color(100, &r, &g, &b); assert(r == 0x43 && g == 0x35 && b == 0x23);
    nt_world_area_bg_color(101, &r, &g, &b); assert(r == 0x51 && g == 0xD1 && b == 0xC8);
    nt_world_area_bg_color(102, &r, &g, &b); assert(r == 0xA0 && g == 0x4B && b == 0x63);
    nt_world_area_bg_color(103, &r, &g, &b); assert(r == 0xEE && g == 0xF0 && b == 0xF2);
    nt_world_area_bg_color(104, &r, &g, &b); assert(r == 0xFF && g == 0x9C && b == 0x23);
    nt_world_area_bg_color(105, &r, &g, &b); assert(r == 0x2A && g == 0x90 && b == 0x0C);
    nt_world_area_bg_color(106, &r, &g, &b); assert(r == 0xF5 && g == 0xFA && b == 0xFB);
    nt_world_area_bg_color(107, &r, &g, &b); assert(r == 0xEE && g == 0xF0 && b == 0xF2);
}

static void test_levelgen_integration_and_camera_clamp(void) {
    const int16_t areas[6] = {1, 5, 7, 101, 104, 107};
    int a;
    for (a = 0; a < 6; ++a) {
        NtLevelGenConfig cfg;
        NtLevelGenResult res;
        NtWorldTiles wt;
        float cx, cy;
        memset(&cfg, 0, sizeof(cfg));
        cfg.width = 64;
        cfg.height = 128;
        cfg.area_id = areas[a];
        cfg.subarea = (areas[a] == 7) ? 3 : 1;
        cfg.loops = 0;
        cfg.seed = 0x12345u + (uint32_t)a * 777u;
        assert(nt_levelgen_generate(&cfg, s_tiles, sizeof(s_tiles),
            s_cand, sizeof(s_cand), s_makers, 64, &res));
        assert(nt_world_tiles_build(&wt, s_tiles, cfg.width, cfg.height,
            cfg.area_id, cfg.subarea, cfg.seed,
            s_floor_meta, sizeof(s_floor_meta),
            s_sub_kind, sizeof(s_sub_kind),
            s_sub_meta, sizeof(s_sub_meta)));
        assert(wt.bounds_max_x > wt.bounds_min_x);
        assert(wt.bounds_max_y > wt.bounds_min_y);

        /* Camera clamp must keep viewport within bounds when level exceeds 400x240 */
        cx = -5000.0f;
        cy = -5000.0f;
        nt_world_clamp_camera(&wt, 400.0f, 240.0f, &cx, &cy);
        if (wt.bounds_max_x - wt.bounds_min_x >= 400) {
            assert(cx >= (float)wt.bounds_min_x);
            assert(cx + 400.0f <= (float)wt.bounds_max_x);
        }
        if (wt.bounds_max_y - wt.bounds_min_y >= 240) {
            assert(cy >= (float)wt.bounds_min_y);
            assert(cy + 240.0f <= (float)wt.bounds_max_y);
        }
    }
}

static void test_terrain_destruction_etapa_e(void) {
    uint8_t tiles[8 * 8];
    uint8_t fmeta[8 * 8];
    uint8_t skind[16 * 16];
    uint8_t smeta[16 * 16];
    NtWorldTiles wt;
    NtWallOutlineRect before_rc, after_rc;

    memset(tiles, NT_TILE_VOID, sizeof(tiles));
    tiles[4 * 8 + 4] = NT_TILE_FLOOR;
    assert(nt_world_tiles_build(&wt, tiles, 8, 8, 1, 1, 999u,
        fmeta, sizeof(fmeta), skind, sizeof(skind), smeta, sizeof(smeta)));

    /* Wall at (8, 7) is directly above Floor (8, 8). Wall at (8, 6) is currently TopSmall. */
    assert(nt_world_sub_is_wall(&wt, 8, 7));
    assert(!nt_world_sub_is_walkable(&wt, 8, 7));
    assert(skind[6 * 16 + 8] == NT_SUB_TOP_SMALL);
    before_rc = nt_world_wall_lrwh(&wt, 7, 7);

    /* Destroy wall (8, 7) -> becomes NT_SUB_FLOOR_EXPLO (walkable!), seals (8, 6) into NT_SUB_WALL! */
    assert(nt_world_tiles_destroy_wall(&wt, 8, 7, 123u));
    assert(skind[7 * 16 + 8] == NT_SUB_FLOOR_EXPLO);
    assert(nt_world_sub_is_walkable(&wt, 8, 7));
    assert(!nt_world_sub_is_wall(&wt, 8, 7));
    /* Newly sealed wall (8, 6) prevents void leak and has bot_visible=1 because (8, 7) is FloorExplo! */
    assert(skind[6 * 16 + 8] == NT_SUB_WALL);
    assert((smeta[6 * 16 + 8] & NT_SUB_META_BOT_VIS_BIT) != 0u);
    /* Neighbor (7, 7) now has right side free -> lrwh width expanded by 4px! */
    after_rc = nt_world_wall_lrwh(&wt, 7, 7);
    assert(after_rc.w == before_rc.w + 4u);
    /* Outer ring at (8, 5) expanded to TopSmall */
    assert(skind[5 * 16 + 8] == NT_SUB_TOP_SMALL);
}

int main(void) {
    test_single_floor_ring_and_lrwh();
    test_styleb_rules_by_area();
    test_styleb_follows_makers();
    test_area_bg_colors();
    test_levelgen_integration_and_camera_clamp();
    test_terrain_destruction_etapa_e();
    printf("test_world_tiles: all checks passed\n");
    return 0;
}
