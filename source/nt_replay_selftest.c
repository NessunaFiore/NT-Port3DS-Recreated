#include "nt_replay_selftest.h"

#include <math.h>
#include <string.h>

#include "nt_fingerprint.h"
#include "nt_input_record.h"

NtGameInput nt_replay_script_input(uint32_t tick)
{
    NtGameInput in;
    const float a = (float)tick * 0.07f;
    memset(&in, 0, sizeof(in));
    in.move_x = cosf(a);
    in.move_y = sinf(a);
    in.aim_valid = true;
    in.aim_degrees = fmodf((float)tick * 3.1f, 360.0f);
    in.fire_held = (tick / 20u) % 2u == 0u;
    in.fire_pressed = in.fire_held && tick % 20u == 0u;
    in.change_weapon = tick % 150u == 149u;
    in.ability_pressed = tick % 90u == 45u;
    in.ability_held = in.ability_pressed;
    return in;
}

uint32_t nt_replay_selftest_run(NtGame *game)
{
    static uint8_t tiles[48u * 48u];
    const uint32_t seed = 0xA001u;
    uint32_t tick, acc = 2166136261u;
    const NtEntity *pl;
    if (!game) return 0u;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(game, seed);
    nt_game_set_level(game, tiles, 48u, 48u, 3u, 6u);
    nt_game_set_character(game, 1u);
    game->ammo[1] = game->ammo[2] = game->ammo[3] = game->ammo[4] = game->ammo[5] = 200u;
    game->debug_run_godmode = 1u;
    pl = nt_game_player(game);
    if (!pl || !nt_game_spawn_enemy(game, "Bandit", pl->x + 90.0f, pl->y - 40.0f, seed ^ 1u)) return 0u;
    for (tick = 0u; tick < NT_REPLAY_SELFTEST_TICKS; ++tick) {
        nt_game_step(game, nt_input_quantize(nt_replay_script_input(tick)));
        if (tick % 15u == 14u) acc = (acc ^ nt_game_fingerprint(game)) * 16777619u;
    }
    return acc;
}
