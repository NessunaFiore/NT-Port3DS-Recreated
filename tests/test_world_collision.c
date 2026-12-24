#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_rng.h"
#include "nt_enemy_data.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string.h>

enum { W = 64, H = 128, CELLS = W * H, MAKERS = 2048, TICKS_PER_SEED = 60 };
extern const float nt_player_mask_extents[4];
static uint8_t tiles[CELLS], flags[CELLS];
static NtLevelGenMaker makers[MAKERS];
static NtGame game;

static bool mask_overlaps_nonfloor(float x, float y, const float e[4])
{
    const int min_x = (int)floorf((x - e[0]) / NT_GAME_TILE_SIZE);
    const int max_x = (int)floorf((x + e[1]) / NT_GAME_TILE_SIZE);
    const int min_y = (int)floorf((y - e[2]) / NT_GAME_TILE_SIZE);
    const int max_y = (int)floorf((y + e[3]) / NT_GAME_TILE_SIZE);
    int tx, ty;
    for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx)
        if (tx < 0 || ty < 0 || tx >= W || ty >= H ||
            tiles[(size_t)ty * W + (size_t)tx] != NT_TILE_FLOOR) return true;
    return false;
}

int main(void)
{
    const NtEnemyData *maggot = NULL;
    float maggot_extent[4];
    size_t data_index;
    unsigned seed;
    for (data_index = 0; data_index < nt_area1_enemy_count; ++data_index)
        if (strcmp(nt_area1_enemy_data[data_index].name, "Maggot") == 0)
            maggot = &nt_area1_enemy_data[data_index];
    assert(maggot);
    maggot_extent[0] = maggot->mask_left; maggot_extent[1] = maggot->mask_right;
    maggot_extent[2] = maggot->mask_top; maggot_extent[3] = maggot->mask_bottom;
    for (seed = 1; seed <= 200; ++seed) {
        NtLevelGenConfig config = { W, H, 1, 1, 0, seed, 0u };
        NtLevelGenResult result;
        NtGameInput input;
        NtEntity *player;
        unsigned tick;
        size_t cell, enemy_index;
        float enemy_extent[4];
        assert(nt_levelgen_generate(&config, tiles, CELLS, flags, CELLS,
            makers, MAKERS, &result));
        nt_game_init(&game, seed);
        nt_game_set_level(&game, tiles, W, H, result.start_x, result.start_y);
        player = nt_entity_get(&game.entities, game.player);
        assert(player && !mask_overlaps_nonfloor(player->x, player->y,
            nt_player_mask_extents));
        for (cell = 0; cell < CELLS; ++cell) {
            const int x = (int)(cell % W), y = (int)(cell / W);
            const float dx = (float)x - result.start_x;
            const float dy = (float)y - result.start_y;
            if (tiles[cell] == NT_TILE_FLOOR &&
                !mask_overlaps_nonfloor((float)x * NT_GAME_TILE_SIZE + 16.0f,
                    (float)y * NT_GAME_TILE_SIZE + 16.0f, maggot_extent) &&
                dx * dx + dy * dy > 25.0f) {
                assert(nt_game_spawn_maggot(&game,
                    (float)x * NT_GAME_TILE_SIZE + 16.0f,
                    (float)y * NT_GAME_TILE_SIZE + 16.0f, seed));
                break;
            }
        }
        assert(cell < CELLS);
        for (tick = 0; tick < TICKS_PER_SEED; ++tick) {
            memset(&input, 0, sizeof(input));
            switch (nt_rng_bounded(&(NtRng){seed + tick}, 4u)) {
            case 0: input.move_x = 1.0f; break;
            case 1: input.move_x = -1.0f; break;
            case 2: input.move_y = 1.0f; break;
            default: input.move_y = -1.0f; break;
            }
            nt_game_step(&game, input);
            player = nt_entity_get(&game.entities, game.player);
            assert(player && !mask_overlaps_nonfloor(player->x, player->y,
                nt_player_mask_extents));
            for (enemy_index = 0; enemy_index < NT_GAME_ENEMY_CAPACITY; ++enemy_index) {
                const NtGameEnemy *enemy = &game.enemy_storage[enemy_index];
                const NtEntity *entity;
                if (!game.enemy_used[enemy_index]) continue;
                entity = nt_entity_get(&game.entities, enemy->entity);
                if (!entity || enemy->dead) continue;
                enemy_extent[0] = enemy->mask_left;
                enemy_extent[1] = enemy->mask_right;
                enemy_extent[2] = enemy->mask_top;
                enemy_extent[3] = enemy->mask_bottom;
                if (mask_overlaps_nonfloor(entity->x, entity->y, enemy_extent)) {
                    fprintf(stderr, "collision seed=%u tick=%u enemy=%s at %.2f,%.2f extent=%.2f/%.2f/%.2f/%.2f\n",
                        seed, tick, enemy->source ? enemy->source->name : "?",
                        entity->x, entity->y, enemy_extent[0], enemy_extent[1],
                        enemy_extent[2], enemy_extent[3]);
                    assert(0);
                }
            }
        }
    }
    return 0;
}
