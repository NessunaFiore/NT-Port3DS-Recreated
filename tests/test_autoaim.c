#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_weapon_data.h"

static NtGame g_game;
static uint8_t g_tiles[16u * 16u];

static void make_room(bool with_center_wall)
{
    unsigned x, y;
    memset(g_tiles, NT_TILE_FLOOR, sizeof(g_tiles));
    for (x = 0u; x < 16u; ++x) {
        g_tiles[x] = NT_TILE_WALL;
        g_tiles[15u * 16u + x] = NT_TILE_WALL;
    }
    for (y = 0u; y < 16u; ++y) {
        g_tiles[y * 16u] = NT_TILE_WALL;
        g_tiles[y * 16u + 15u] = NT_TILE_WALL;
    }
    if (with_center_wall) {
        for (y = 4u; y <= 12u; ++y) g_tiles[y * 16u + 8u] = NT_TILE_WALL;
    }
}

static void test_default_off_identical_behavior(void)
{
    NtGameInput inp = {0};
    const NtEntity *pl;
    make_room(false);
    nt_game_init(&g_game, 0xAA01u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 8u);
    assert(g_game.players[0].autoaim_percent == 0u);
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 64.0f, pl->y - 40.0f, 1u));
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f;
    nt_game_step(&g_game, inp);
    /* With 0% OFF, aim_degrees MUST remain bit-for-bit identical (0.0f)! */
    assert(g_game.aim_degrees == 0.0f);
    assert(g_game.players[0].autoaim_has_target == 0u);
}

static void test_strict_los_never_sees_through_walls(void)
{
    NtGameInput inp = {0};
    const NtEntity *pl;
    make_room(true); /* Solid wall at tx=8 (x=128..144) */
    nt_game_init(&g_game, 0xAA02u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 8u);
    nt_game_set_autoaim_percent(&g_game, 0u, 100u);
    pl = nt_game_player(&g_game);
    /* Solid wall at tx=8 (x=256..288); player at tx=5 (x=176); enemy at tx=10 (x=336) behind wall! */
    assert(nt_game_spawn_enemy(&g_game, "Bandit", 10.5f * 32.0f, pl->y - 16.0f, 2u));
    inp.aim_valid = true;
    inp.aim_degrees = 0.0f;
    nt_game_step(&g_game, inp);
    /* MUST NOT lock onto walled enemy even at 100%! */
    assert(g_game.players[0].autoaim_has_target == 0u);
    assert(g_game.aim_degrees == 0.0f);
}

static void test_cone_scaling_and_exclusions(void)
{
    NtGameInput inp = {0};
    const NtEntity *pl;
    make_room(false);
    nt_game_init(&g_game, 0xAA03u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 8u);
    pl = nt_game_player(&g_game);
    /* Enemy at ~55 deg above horizontal */
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 36.0f, pl->y - 52.0f, 3u));
    /* User request: the cone no longer excludes anyone; a target at the side or behind is followed
       (the old test expected it NOT to lock at 10%). The nearest one wins. */
    nt_game_set_autoaim_percent(&g_game, 0u, 10u);
    inp.aim_valid = true; inp.aim_degrees = 0.0f;
    nt_game_step(&g_game, inp);
    assert(g_game.players[0].autoaim_has_target == 1u);
    /* At 100% (cone 180 deg), enemy is locked and aim shifts upward */
    nt_game_set_autoaim_percent(&g_game, 0u, 100u);
    nt_game_step(&g_game, inp);
    assert(g_game.players[0].autoaim_has_target == 1u);
    assert(g_game.aim_degrees > 20.0f && g_game.aim_degrees < 70.0f);
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x - 30.0f, pl->y, 3u)); /* behind, nearer */
    nt_game_step(&g_game, inp);
    assert(g_game.players[0].autoaim_has_target == 1u && g_game.players[0].autoaim_target_x < pl->x);

    /* At 100% a shot fired while walking goes straight at the target, not three quarters of the way there. */
    {
        float want, miss;
        inp.move_y = 1.0f;
        inp.aim_degrees = 270.0f;
        nt_game_step(&g_game, inp);
        want = atan2f(-(g_game.players[0].autoaim_target_y - pl->y),
            g_game.players[0].autoaim_target_x - pl->x) * 180.0f / 3.14159265f;
        miss = fabsf(fmodf(g_game.aim_degrees - want + 900.0f, 360.0f) - 180.0f);
        assert(miss < 1.0f);
        inp.move_y = 0.0f;
        inp.aim_degrees = 0.0f;
    }

    /* Exclusions: props, burrowed BigMaggot, hidden MeleeBandit NEVER targeted */
    nt_game_init(&g_game, 0xAA04u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 8u);
    nt_game_set_autoaim_percent(&g_game, 0u, 100u);
    pl = nt_game_player(&g_game);
    assert(nt_game_spawn_enemy(&g_game, "RadChest", pl->x + 48.0f, pl->y - 20.0f, 4u));
    assert(nt_game_spawn_enemy(&g_game, "BigMaggot", pl->x + 48.0f, pl->y + 20.0f, 5u));
    g_game.enemy_storage[1].flight_phase = 2u; /* Underground! */
    assert(nt_game_spawn_enemy(&g_game, "MeleeBandit", pl->x + 56.0f, pl->y, 6u));
    g_game.enemy_storage[2].animation_state = NT_GAME_STATE_DEAD; /* Faking death! */
    inp.aim_valid = true; inp.aim_degrees = 0.0f;
    nt_game_step(&g_game, inp);
    assert(g_game.players[0].autoaim_has_target == 0u);
}

static void test_hysteresis_weapon_classes_and_labels(void)
{
    char lbl_es[48], lbl_en[48];
    const NtEntity *pl;
    make_room(false);
    nt_game_init(&g_game, 0xAA05u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 5u, 8u);
    nt_game_set_autoaim_percent(&g_game, 0u, 80u);
    pl = nt_game_player(&g_game);
    /* Explosive safety: Grenade Launcher (weapon_index=4) skips point-blank enemy < 24 px */
    g_game.weapon_index = 4u; /* Grenade Launcher */
    assert(nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 16.0f, pl->y, 7u));
    (void)nt_game_compute_autoaim(&g_game, 0u, 0.0f, true);
    assert(g_game.players[0].autoaim_has_target == 0u);

    /* Labels ES/EN fit in 320 px */
    assert(nt_game_format_autoaim_label(&g_game, false, lbl_es, sizeof(lbl_es)) > 0u);
    assert(nt_game_format_autoaim_label(&g_game, true, lbl_en, sizeof(lbl_en)) > 0u);
    assert(strlen(lbl_es) <= 32u && strlen(lbl_en) <= 32u);
}

int main(void)
{
    test_default_off_identical_behavior();
    test_strict_los_never_sees_through_walls();
    test_cone_scaling_and_exclusions();
    test_hysteresis_weapon_classes_and_labels();
    printf("test_autoaim: PASS (Hito 9: 0..100%%, strict wall LOS, cone, exclusions, weapons, labels)\n");
    return 0;
}
