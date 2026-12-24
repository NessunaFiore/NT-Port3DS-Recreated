#include "nt_gameplay.h"
#include "nt_hud.h"
#include "nt_levelgen.h"
#include "nt_area_params.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { W = 16, H = 16, CELLS = W * H };
static uint8_t tiles[CELLS], flags[CELLS];
static NtLevelGenMaker makers[256];
static uint16_t generations[NT_ENTITY_CAPACITY];
static char hud[1024];

static void check_hud(NtHudData *data)
{
    unsigned lang;
    for (lang = 0; lang < NT_LANGUAGE_COUNT; ++lang)
        assert(nt_hud_format(hud, sizeof(hud), (NtLanguage)lang, data));
}

int main(void)
{
    NtGame game;
    NtLevelGenConfig cfg = { W, H, 1, 1, 0, 0x1234u, 0u };
    NtLevelGenResult level;
    NtHudData data;
    NtGameInput input;
    NtEntityHandle enemy = { UINT16_MAX, 0 };
    unsigned i;
    memset(tiles, NT_TILE_FLOOR, sizeof(tiles));
    for (i = 0; i < W; ++i) tiles[i] = tiles[(H - 1) * W + i] = NT_TILE_WALL;
    for (i = 0; i < H; ++i) tiles[i * W] = tiles[i * W + W - 1] = NT_TILE_WALL;
    assert(nt_levelgen_generate(&cfg, tiles, CELLS, flags, CELLS,
        makers, 256, &level));
    nt_game_init(&game, cfg.seed);
    nt_game_set_level(&game, tiles, W, H, 3, 3);
    assert(nt_game_spawn_maggot(&game, 8.0f * NT_GAME_TILE_SIZE,
        8.0f * NT_GAME_TILE_SIZE, cfg.seed));
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i)
        if (game.entities.entities[i].state == NT_ENTITY_ALIVE &&
            game.entities.entities[i].type == NT_GAME_ENTITY_TYPE_MAGGOT) {
            enemy.index = (uint16_t)i;
            enemy.generation = generations[i] = game.entities.entities[i].generation;
            break;
        }
    assert(enemy.index != UINT16_MAX);
    assert(nt_game_damage_enemy(&game, enemy, 1000.0f, 0.0f, 0.0f));
    memset(&data, 0, sizeof(data));
    data.area = "desert"; data.weapon = "Revolver"; data.ammo = "Bullets";
    data.max_subarea = 3; data.max_hp = 8; data.fps_valid = true; data.fps = 30;
    for (i = 0; i < 30; ++i) {
        memset(&input, 0, sizeof(input));
        nt_game_step(&game, input);
    }
    data.state = NT_HUD_PLAYING; check_hud(&data);
    game.portal_active = true; data.state = NT_HUD_PORTAL; check_hud(&data);
    game.portal_active = false; data.state = NT_HUD_LOADING; check_hud(&data);
    assert(nt_game_damage_player(&game, 1000.0f, 0.0f));
    for (i = 0; i < 256; ++i) { memset(&input, 0, sizeof(input)); nt_game_step(&game, input); }
    data.state = NT_HUD_DEAD; check_hud(&data);
    memset(&input, 0, sizeof(input)); input.fire_pressed = true;
    nt_game_step(&game, input);
    assert(nt_game_player(&game)->hp == 8);
    cfg.seed++;
    assert(nt_levelgen_generate(&cfg, tiles, CELLS, flags, CELLS,
        makers, 256, &level));
    nt_game_set_level(&game, tiles, W, H, 3, 3);
    puts("Headless smoke passed: init, level, 30 ticks, ES/EN HUD states, enemy death, next level, player death/restart.");
    return 0;
}
