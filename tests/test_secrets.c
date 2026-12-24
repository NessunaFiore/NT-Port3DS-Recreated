#include "nt_character_data.h"
#include "nt_enemy_data.h"
#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_secret_data.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static NtGame g_game;

static void test_secret_table_and_return_routes(void)
{
    int out_a = 0, out_s = 0;
    uint32_t out_l = 0u;
    size_t i;
    assert(nt_secret_route_count == 8u);
    for (i = 0u; i < nt_secret_route_count; ++i) {
        const NtSecretRouteDef *r = nt_secret_route_by_index(i);
        assert(r != NULL);
        assert(nt_secret_route_find_area(r->area_id) == r);
        assert(r->area_id == (int16_t)(100 + (int)i));
    }
    nt_game_init(&g_game, 0x1101u);
    /* 101 Oasis -> 3-3 */
    nt_game_resolve_next_stage(&g_game, 101, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 3 && out_s == 3 && out_l == 0u);
    /* 102 Pizza Sewers -> 3-1 */
    nt_game_resolve_next_stage(&g_game, 102, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 3 && out_s == 1 && out_l == 0u);
    /* 103 Mansion -> 3-3 */
    nt_game_resolve_next_stage(&g_game, 103, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 3 && out_s == 3 && out_l == 0u);
    /* 104 Cursed Caves -> 5-1 */
    nt_game_resolve_next_stage(&g_game, 104, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 5 && out_s == 1 && out_l == 0u);
    /* 105 Jungle -> 5-3 */
    nt_game_resolve_next_stage(&g_game, 105, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 5 && out_s == 3 && out_l == 0u);
    /* 106 HQ: 106-1 -> 106-2 -> 106-3 -> 0-1 (loop+1) */
    nt_game_resolve_next_stage(&g_game, 106, 1, 3, 1u, &out_a, &out_s, &out_l);
    assert(out_a == 106 && out_s == 2 && out_l == 1u);
    nt_game_resolve_next_stage(&g_game, 106, 3, 3, 1u, &out_a, &out_s, &out_l);
    assert(out_a == 0 && out_s == 1 && out_l == 2u);
    /* 100 Vault restores lastarea and then advances past it (CrownPickup/Destroy_0.gml:1-3) */
    g_game.last_area_id = 3;
    g_game.last_subarea = 2u;
    nt_game_resolve_next_stage(&g_game, 100, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 3 && out_s == 3 && out_l == 0u);
}

static void test_cursed_detour_and_yv_crib_roundtrip(void)
{
    int out_a = 0, out_s = 0;
    uint32_t out_l = 0u;
    /* 1. Cursed weapon entering 4-1 -> Cursed Crystal Caves (104-1) */
    nt_game_init(&g_game, 0x1102u);
    g_game.primary_cursed = 1u;
    nt_game_resolve_next_stage(&g_game, 3, 3, 3, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 104 && out_s == 1 && out_l == 0u);

    /* 2. Y.V. Ultra after 5-2 -> 107-1 -> the car returns to the pending 5-3 with fromcrib=1 */
    nt_game_init(&g_game, 0x1103u);
    nt_game_set_character(&g_game, NT_RACE_VENUZ);
    g_game.ultrapoints = 1u;
    assert(nt_game_begin_ultra_screen(&g_game));
    assert(nt_game_select_ultra_offer(&g_game, 0u));
    assert(g_game.gocrib == 1u);
    { /* UltraIcon/Other_10: the ultra has its own voice (sndYVUltraA). */
        bool heard = false;
        uint16_t k;
        for (k = 0u; k < g_game.sfx.count; ++k)
            heard = heard || g_game.sfx.events[k].id == NT_SND_sndYVUltraA;
        assert(heard);
    }
    nt_game_resolve_next_stage(&g_game, 5, 2, 3, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 107 && out_s == 1 && g_game.gocrib == 0u);
    nt_game_resolve_next_stage(&g_game, 107, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 5 && out_s == 3 && g_game.fromcrib == 1u);

    /* Entering the Vault does not drop the Crib: it waits for the next exit. */
    nt_game_init(&g_game, 0x1108u);
    g_game.gocrib = 1u;
    g_game.secret_portal_area = 100;
    nt_game_resolve_next_stage(&g_game, 3, 2, 3, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 100 && g_game.gocrib == 1u);
    nt_game_resolve_next_stage(&g_game, 100, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 107 && g_game.gocrib == 0u);
    nt_game_resolve_next_stage(&g_game, 107, 1, 1, 0u, &out_a, &out_s, &out_l);
    assert(out_a == 3 && out_s == 3);
}

static void test_oasis_event(void)
{
    static uint8_t tiles[32u * 32u];
    NtGameInput inp = {0};
    unsigned x, y, sub, k;
    memset(tiles, NT_TILE_WALL, sizeof(tiles));
    for (y = 1u; y < 31u; ++y)
        for (x = 1u; x < 31u; ++x) tiles[y * 32u + x] = NT_TILE_FLOOR;
    /* WantBoss/Step_0.gml:9-23: works in 1-1 and 1-2; a live rad chest blocks it. */
    for (sub = 1u; sub <= 2u; ++sub) {
        size_t chest;
        nt_game_init(&g_game, 0x1110u + sub);
        nt_game_set_level(&g_game, tiles, 32u, 32u, 4u, 4u);
        g_game.debug_run_godmode = 1u;
        g_game.current_area_id = 1;
        g_game.current_subarea = (uint8_t)sub;
        for (k = 0u; k < 4u; ++k)
            (void)nt_game_spawn_enemy(&g_game, "Bandit", 320.0f + 32.0f * (float)k, 400.0f, k + 1u);
        assert(nt_game_spawn_enemy(&g_game, "RadChest", 400.0f, 300.0f, 9u));
        for (chest = 0u; chest < NT_GAME_ENEMY_CAPACITY; ++chest)
            if (g_game.enemy_used[chest] && strcmp(g_game.enemy_storage[chest].source->name, "RadChest") == 0)
                break;
        assert(chest < NT_GAME_ENEMY_CAPACITY);
        g_game.want_boss_active = 1u;
        g_game.want_boss_count = 1u;
        g_game.want_boss_timer = 120u;
        g_game.want_boss_initial_enemies = (uint16_t)nt_game_live_enemies(&g_game);
        g_game.opened_chest_count = 1u;
        nt_game_step(&g_game, inp);
        assert(g_game.can_oasis == 0u && nt_game_live_bosses(&g_game) == 0u);
        (void)nt_game_damage_enemy(&g_game, g_game.enemy_storage[chest].entity, 9999.0f, 0.0f, 0.0f);
        g_game.want_boss_initial_enemies = (uint16_t)nt_game_live_enemies(&g_game);
        nt_game_step(&g_game, inp);
        assert(g_game.can_oasis == 1u && nt_game_live_bosses(&g_game) == 1u);
        /* BanditBoss/Destroy_0.gml:13-22: every enemy dies and the portal leads to 101. */
        assert(nt_game_live_enemies(&g_game) > 0u);
        assert(nt_game_damage_boss(&g_game, 0u, 9999.0f));
        assert(nt_game_live_enemies(&g_game) == 0u);
        assert(g_game.secret_portal_area == 101 && g_game.portal_active);
    }
}

static void test_crib_car_exit(void)
{
    const NtEntity *pl;
    nt_game_init(&g_game, 0x1120u);
    pl = nt_game_player(&g_game);
    assert(pl != NULL);
    assert(!nt_game_leave_crib_by_car(&g_game, pl->x, pl->y)); /* only inside the Crib */
    g_game.current_area_id = 107;
    assert(!nt_game_leave_crib_by_car(&g_game, pl->x + 100.0f, pl->y));
    assert(nt_game_leave_crib_by_car(&g_game, pl->x + 8.0f, pl->y));
    assert(g_game.portal_active);
}

static void test_debug_event_room_all_8_events(void)
{
    uint8_t k;
    char buf[96];
    nt_game_init(&g_game, 0x1104u);
    for (k = 0u; k < (uint8_t)NT_SEVENT_COUNT; ++k) {
        assert(nt_game_debug_event_room_start(&g_game, k, 0x2000u + k));
        assert(g_game.debug_event_room_active == 1u);
        assert(g_game.debug_event_triggered == 0u);
        assert(nt_game_debug_event_trigger(&g_game));
        assert(g_game.debug_event_triggered == 1u);
        assert(nt_game_format_event_debug_indicator(&g_game, false, buf, sizeof(buf)) > 0u);
        assert(nt_game_format_event_debug_indicator(&g_game, true, buf, sizeof(buf)) > 0u);
    }
}

static void test_etapa_c_van_boarding_cuz_and_events(void)
{
    NtGameInput inp = {0};
    int out_a = 0, out_s = 0;
    uint32_t out_l = 0u;
    unsigned t;
    const NtEntity *pl;
    /* 1. Van drive -> brake -> doors open -> press A near Van -> enters 106-1 HQ! */
    nt_game_init(&g_game, 0x1105u);
    assert(nt_game_debug_event_room_start(&g_game, NT_SEVENT_VAN_BOARDING, 0x1105u));
    assert(nt_game_debug_event_trigger(&g_game));
    /* The Van only exists once VanSpawn finishes (alarm0 50 + alarm1 12), then it parks. */
    assert(nt_game_active_boss(&g_game) == NULL);
    for (t = 0u; t < 200u; ++t) {
        const NtGameBoss *parked = nt_game_active_boss(&g_game);
        if (parked && parked->phase == 2u) break;
        nt_game_step(&g_game, inp);
    }
    assert(t >= 62u && t < 200u);
    pl = nt_game_player(&g_game);
    assert(pl != NULL);
    /* Move player next to open Van */
    {
        NtEntity *pl_mut = nt_entity_get(&g_game.entities, g_game.player);
        const NtGameBoss *vb = nt_game_active_boss(&g_game);
        assert(vb != NULL && vb->boss_id == NT_BOSS_VAN && vb->phase == 2u);
        /* Van/Create_0: the parked van keeps its side when the player walks past it */
        {
            const uint8_t side = vb->facing_right;
            pl_mut->x = vb->x + (side ? -30.0f : 30.0f);
            pl_mut->y = vb->y;
            nt_game_step(&g_game, inp);
            assert(vb->facing_right == side);
        }
        pl_mut->x = vb->x;
        pl_mut->y = vb->y + 12.0f;
    }
    assert(nt_game_try_board_van(&g_game));
    assert(g_game.van_boarded == 1u && g_game.secret_portal_area == 106);
    nt_game_resolve_next_stage(&g_game, 1, 1, 3, 1u, &out_a, &out_s, &out_l);
    assert(out_a == 106 && out_s == 1 && out_l == 1u);

    /* 2. YungCuz in Crib (107) starts idle -> VenuzTV destroy makes Cuz cry! */
    nt_game_init(&g_game, 0x1106u);
    {
        static uint8_t tiles[16u * 12u];
        static uint8_t flags[16u * 12u];
        memset(tiles, 1u, sizeof(tiles));
        memset(flags, 0xFFu, sizeof(flags));
        nt_game_set_level(&g_game, tiles, 16u, 12u, 4u, 6u);
        assert(nt_game_spawn_area_population(&g_game, flags, 16u * 12u, 16u, 107, 1u, 1u, 0u, 0x1106u));
        assert(g_game.cuz_active == 1u && g_game.cuz_crying == 0u);
        nt_game_trigger_secret_event(&g_game, NT_SEVENT_VENUZ_TV, 160.0f, 160.0f);
        assert(g_game.cuz_crying == 1u);
        /* VenuzCouch/Create_0.gml: seated on the couch; Y.V.'s horn makes him celebrate. */
        g_game.player_race_id = NT_RACE_VENUZ;
        nt_game_seat_cuz(&g_game, 500.0f, 600.0f);
        assert(g_game.cuz_x == 488.0f && g_game.cuz_y == 600.0f && !g_game.cuz_mirrored);
        nt_game_press_horn(&g_game);
        assert(g_game.cuz_state == NT_CUZ_HORN);
    }

    /* 3. IceFlower removes Last Wish, grants +1 skillpoint, opens 105 Jungle portal */
    nt_game_init(&g_game, 0x1107u);
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_LAST_WISH));
    nt_game_trigger_secret_event(&g_game, NT_SEVENT_ICE_FLOWER, 160.0f, 160.0f);
    assert(!nt_game_has_mutation(&g_game, NT_MUT_LAST_WISH));
    assert(g_game.skillpoints == 1u);
    assert(g_game.secret_portal_area == 105);
}

static void test_etapa_d_e_f_secret_invariants_and_last(void)
{
    static NtLevelGenMaker makers[64];
    static uint8_t tiles[NT_GAME_GRID_MAX_CELLS];
    static uint8_t flags[NT_GAME_GRID_MAX_CELLS];
    static uint8_t visited[NT_GAME_GRID_MAX_CELLS];
    static uint16_t queue[NT_GAME_GRID_MAX_CELLS];
    static const int secret_areas[8] = { 100, 101, 102, 103, 104, 105, 106, 107 };
    unsigned ai, s;
    NtGameInput inp = {0};

    /* Per-seed levelgen invariants across ALL 8 secret areas (100..107): connectivity + closed borders */
    for (ai = 0u; ai < 8u; ++ai) {
        const int area = secret_areas[ai];
        const uint8_t sub = (area == 106) ? 3u : 1u;
        for (s = 0u; s < 3u; ++s) {
            NtLevelGenConfig cfg;
            NtLevelGenResult res;
            uint16_t w = 64u, h = 64u, sx, sy, x, y;
            size_t total_floors = 0u, reached = 0u, head = 0u, tail = 0u;
            memset(&cfg, 0, sizeof(cfg));
            cfg.width = w; cfg.height = h;
            cfg.area_id = (int16_t)area; cfg.subarea = sub;
            cfg.loops = 0u; cfg.seed = 0x7000u + ai * 31u + s;
            assert(nt_levelgen_generate(&cfg, tiles, (size_t)w * h, flags, (size_t)w * h,
                makers, 64u, &res));
            sx = res.start_x; sy = res.start_y;
            assert((size_t)w * h <= NT_GAME_GRID_MAX_CELLS);
            assert(tiles[(size_t)sy * w + sx] == NT_TILE_FLOOR);
            for (y = 0u; y < h; ++y) {
                for (x = 0u; x < w; ++x) {
                    if (tiles[(size_t)y * w + x] == NT_TILE_FLOOR) {
                        /* No floor on outer border (no open walls to void!) */
                        assert(x > 0u && y > 0u && x + 1u < w && y + 1u < h);
                        ++total_floors;
                    }
                }
            }
            memset(visited, 0, (size_t)w * h);
            visited[(size_t)sy * w + sx] = 1u;
            queue[tail++] = (uint16_t)(sy * w + sx);
            while (head < tail) {
                const uint16_t cur = queue[head++];
                const uint16_t cx = (uint16_t)(cur % w), cy = (uint16_t)(cur / w);
                static const int dx[4] = { 1, -1, 0, 0 };
                static const int dy[4] = { 0, 0, 1, -1 };
                int d;
                ++reached;
                for (d = 0; d < 4; ++d) {
                    const uint16_t nx = (uint16_t)(cx + dx[d]), ny = (uint16_t)(cy + dy[d]);
                    const size_t nidx = (size_t)ny * w + nx;
                    if (nx < w && ny < h && !visited[nidx] && tiles[nidx] == NT_TILE_FLOOR) {
                        visited[nidx] = 1u;
                        queue[tail++] = (uint16_t)nidx;
                    }
                }
            }
            assert(total_floors > 0u && reached == total_floors);
        }
    }

    /* Etapa E: Vault (100) starts with 0 enemies (GenCont/Alarm_2.gml:7-10); Cursed Caves (104) L1 spawns HyperCrystal */
    {
        NtLevelGenConfig cfg = { 64u, 64u, 100, 1u, 0u, 0xE100u, 0u };
        NtLevelGenResult res;
        nt_game_init(&g_game, 0xE100u);
        assert(nt_levelgen_generate(&cfg, tiles, 64u * 64u, flags, 64u * 64u, makers, 64u, &res));
        nt_game_set_level(&g_game, tiles, 64u, 64u, res.start_x, res.start_y);
        assert(nt_game_spawn_area_population(&g_game, flags, 64u * 64u, 64u, 100, 1u, 1u, 0u, 0xE100u));
        assert(nt_game_live_enemies(&g_game) == 0u);
    }

    {
        NtLevelGenConfig cfg = { 64u, 64u, 104, 1u, 1u, 0xE104u, 0u };
        NtLevelGenResult res;
        nt_game_init(&g_game, 0xE104u);
        assert(nt_levelgen_generate(&cfg, tiles, 64u * 64u, flags, 64u * 64u, makers, 64u, &res));
        nt_game_set_level(&g_game, tiles, 64u, 64u, res.start_x, res.start_y);
        assert(nt_game_spawn_area_population(&g_game, flags, 64u * 64u, 64u, 104, 1u, 1u, 1u, 0xE104u));
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_HYPER_CRYSTAL);
    }

    /* Etapa F: HQ (106-3) spawns secret boss Last (1100*(1+1/3)=1467 HP in L1), attacks, spawns BigPortal on death! */
    {
        NtLevelGenConfig cfg = { 64u, 64u, 106, 3u, 1u, 0xF106u, 0u };
        NtLevelGenResult res;
        nt_game_init(&g_game, 0xF106u);
        assert(nt_levelgen_generate(&cfg, tiles, 64u * 64u, flags, 64u * 64u, makers, 64u, &res));
        nt_game_set_level(&g_game, tiles, 64u, 64u, res.start_x, res.start_y);
        assert(nt_game_spawn_area_population(&g_game, flags, 64u * 64u, 64u, 106, 3u, 3u, 1u, 0xF106u));
        /* LastIntro/Destroy_0.gml:7: Last only appears when the desk breaks (the old
           check expected him at level start, which the GML never does). */
        assert(nt_game_active_boss(&g_game) == NULL && g_game.desk_pending);
        {   /* GenCont/Alarm_1.gml:88-93: a Mansion WeaponChest is gold. */
            static NtGame mansion;
            static uint8_t marks[64u * 64u];
            size_t m;
            bool gold = false;
            nt_game_init(&mansion, 11u);
            nt_game_set_level(&mansion, tiles, 64u, 64u, res.start_x, res.start_y);
            for (m = 0; m < 64u * 64u; ++m)
                marks[m] = tiles[m] == NT_TILE_FLOOR ? NT_CANDIDATE_CHEST | NT_CANDIDATE_MARK_WEAPON : 0u;
            (void)nt_game_spawn_level_chests(&mansion, marks, 64u * 64u, 103u, 1u, 1u, 0u, 3u);
            for (m = 0; m < NT_GAME_PICKUP_CAPACITY; ++m)
                if (mansion.pickup_used[m] && mansion.pickup_storage[m].type == NT_PICKUP_GOLD_CHEST) gold = true;
            assert(gold);
        }
        nt_game_break_desk(&g_game);
        assert(nt_game_active_boss(&g_game) != NULL && nt_game_active_boss(&g_game)->boss_id == NT_BOSS_LAST);
        assert(nt_game_active_boss(&g_game)->max_hp == 1540); /* 1100 * (1+1/3) * (1+1/20) */
        for (s = 0u; s < 90u; ++s) nt_game_step(&g_game, inp);
        assert(nt_game_damage_boss(&g_game, 0u, 2000.0f));
        assert(nt_game_live_bosses(&g_game) == 0u);
        /* Last/Destroy_0 -> LastDie: the run is won, no portal opens. */
        assert(nt_game_live_portals(&g_game) == 0u);
        assert(g_game.win_state == NT_WIN_LASTDIE && g_game.win_kind == NT_WIN_CAPTAIN);
    }
}

int main(void)
{
    test_secret_table_and_return_routes();
    test_cursed_detour_and_yv_crib_roundtrip();
    test_debug_event_room_all_8_events();
    test_etapa_c_van_boarding_cuz_and_events();
    test_etapa_d_e_f_secret_invariants_and_last();
    test_oasis_event();
    test_crib_car_exit();
    return 0;
}
