#include "nt_gameplay.h"
#include "nt_levelgen.h"

#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { W = 64, H = 128, N = W * H, MAKERS = 2048, SEEDS = 200 };
static uint8_t tiles[N], flags[N];
static NtLevelGenMaker makers[MAKERS];
static NtGame game;
static uint32_t hashes[3][SEEDS];
static uint16_t counts[3][SEEDS];
static unsigned type_counts[3][SEEDS][NT_GAME_INITIAL_ENEMY_CAPACITY];

static uint32_t hash_byte(uint32_t h, unsigned char b)
{
    return (h ^ b) * 16777619u;
}

static uint32_t population_once(unsigned subarea, unsigned seed,
    unsigned *by_type, uint16_t *count)
{
    NtLevelGenConfig config;
    NtLevelGenResult result;
    uint32_t h = 2166136261u;
    size_t i;
    memset(&config, 0, sizeof(config));
    config.width = W; config.height = H; config.area_id = 1;
    config.subarea = (uint8_t)subarea; config.loops = 0;
    config.seed = nt_level_seed(seed, 1, (uint8_t)subarea, 0);
    assert(nt_levelgen_generate(&config, tiles, N, flags, N,
        makers, MAKERS, &result));
    nt_game_init(&game, config.seed);
    nt_game_set_level(&game, tiles, W, H, result.start_x, result.start_y);
    assert(nt_game_spawn_area1_population(&game, flags, N, W,
        (uint16_t)subarea, 0, config.seed));
    *count = (uint16_t)game.initial_enemy_spawn_count;
    for (i = 0; i < game.initial_enemy_spawn_count; ++i) {
        const NtGameEnemySpawn *spawn = &game.initial_enemy_spawns[i];
        const size_t cell = (size_t)(spawn->y / NT_GAME_TILE_SIZE) * W +
            (size_t)(spawn->x / NT_GAME_TILE_SIZE);
        const float floor_x = (float)(cell % W) * NT_GAME_TILE_SIZE + 16.0f;
        const float floor_y = (float)(cell / W) * NT_GAME_TILE_SIZE + 16.0f;
        size_t j;
        assert(cell < N && tiles[cell] == NT_TILE_FLOOR);
        assert(spawn->x >= 0.0f && spawn->y >= 0.0f);
        assert(spawn->x < W * NT_GAME_TILE_SIZE && spawn->y < H * NT_GAME_TILE_SIZE);
        if (!(hypotf(floor_x - game.level_start_x,
                floor_y - game.level_start_y) > 160.0f)) {
            fprintf(stderr, "spawn near start: sub=%u seed=%u name=%s pos=(%.2f,%.2f) "
                "floor=(%.2f,%.2f) start=(%.2f,%.2f) distance=%.2f\n",
                subarea, seed, spawn->name, spawn->x, spawn->y, floor_x, floor_y,
                game.level_start_x, game.level_start_y,
                hypotf(floor_x - game.level_start_x, floor_y - game.level_start_y));
            assert(0);
        }
        for (j = 0; j < strlen(spawn->name); ++j)
            h = hash_byte(h, (unsigned char)spawn->name[j]);
        h = hash_byte(h, 0xffu);
        h = hash_byte(h, (unsigned char)((unsigned)spawn->x & 0xffu));
        h = hash_byte(h, (unsigned char)((unsigned)spawn->y & 0xffu));
        if (by_type) {
            size_t k;
            for (k = 0; k < nt_area1_enemy_count; ++k)
                if (strcmp(spawn->name, nt_area1_enemy_data[k].name) == 0) {
                    ++by_type[k]; break;
                }
        }
    }
    return h;
}

static void write_stats(void)
{
    FILE *out = fopen("ENEMY_POPULATION_STATS.md", "w");
    unsigned sub, seed;
    assert(out != NULL);
    fputs("# Población Desert — simulación del runtime (200 semillas por subárea)\n\n"
          "Generado por `tests/test_population.c` al ejecutar `make test`.\n"
          "C99 usa RNG propio; los branch rolls y la asignación por Floor son adaptaciones, "
          "no una secuencia RNG GameMaker. `scrPopulate.gml:183-199` fija el umbral "
          "3 + difficulty/1.5 con dificultad base 0; una rama de `scrPopEnemies.gml:30-35` "
          "puede solicitar tres Bandits en un solo Floor.\n\n"
          "| Desert subárea | enemigos mínimo | promedio | máximo | Bandit | Maggot | Scorpion | otros |\n"
          "|---:|---:|---:|---:|---:|---:|---:|---:|\n", out);
    for (sub = 0; sub < 3; ++sub) {
        unsigned min = UINT_MAX, max = 0, total = 0, type_total[4] = {0};
        for (seed = 0; seed < SEEDS; ++seed) {
            const unsigned n = counts[sub][seed];
            size_t k;
            if (n < min) min = n;
            if (n > max) max = n;
            total += n;
            for (k = 0; k < nt_area1_enemy_count; ++k) {
                if (strcmp(nt_area1_enemy_data[k].name, "Bandit") == 0) type_total[0] += type_counts[sub][seed][k];
                else if (strcmp(nt_area1_enemy_data[k].name, "Maggot") == 0) type_total[1] += type_counts[sub][seed][k];
                else if (strcmp(nt_area1_enemy_data[k].name, "Scorpion") == 0) type_total[2] += type_counts[sub][seed][k];
                else type_total[3] += type_counts[sub][seed][k];
            }
        }
        fprintf(out, "| 1-%u | %u | %u | %u | %u | %u | %u | %u |\n",
            sub + 1u, min, total / SEEDS, max, type_total[0], type_total[1],
            type_total[2], type_total[3]);
    }
    fclose(out);
}

int main(void)
{
    unsigned sub, seed;
    unsigned distinct[3] = {0};
    for (sub = 1; sub <= 3; ++sub) for (seed = 1; seed <= SEEDS; ++seed) {
        unsigned *counts_for_seed = type_counts[sub - 1u][seed - 1u];
        memset(counts_for_seed, 0, sizeof(type_counts[0][0]));
        hashes[sub - 1u][seed - 1u] = population_once(sub, seed,
            counts_for_seed, &counts[sub - 1u][seed - 1u]);
        assert(counts[sub - 1u][seed - 1u] <= 5u);
    }
    for (sub = 1; sub <= 3; ++sub) for (seed = 1; seed <= SEEDS; ++seed) {
        unsigned actual_types[NT_GAME_INITIAL_ENEMY_CAPACITY] = {0};
        uint16_t actual_count = 0;
        const uint32_t actual = population_once(sub, seed, actual_types, &actual_count);
        assert(actual == hashes[sub - 1u][seed - 1u]);
        assert(actual_count == counts[sub - 1u][seed - 1u]);
        if (seed > 1 && actual != hashes[sub - 1u][seed - 2u])
            ++distinct[sub - 1u];
    }
    assert(distinct[0] >= 190u && distinct[1] >= 190u && distinct[2] >= 190u);
    assert(nt_level_seed(99u, 1, 1, 0) != nt_level_seed(99u, 1, 2, 0));
    assert(nt_level_seed(99u, 1, 1, 0) != nt_level_seed(99u, 5, 1, 0));
    assert(nt_level_seed(99u, 1, 1, 0) != nt_level_seed(99u, 1, 1, 1));
    write_stats();
    puts("Population: 600 generated levels, deterministic replays and seed variation PASS.");
    return 0;
}
