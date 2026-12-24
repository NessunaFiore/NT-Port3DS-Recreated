#ifndef NT_LEVELGEN_H
#define NT_LEVELGEN_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "nt_area_params.h"

enum {
    NT_TILE_VOID = 0,
    NT_TILE_FLOOR = 1,
    NT_TILE_WALL = 2,
    NT_CANDIDATE_PROP = 1u,
    NT_CANDIDATE_CHEST = 2u,
    NT_CANDIDATE_ENEMY = 4u,
    NT_CANDIDATE_EXIT = 8u,
    NT_CANDIDATE_SERVER = 16u,
    NT_CANDIDATE_STYLEB = 32u, /* Floor laid by a styleb FloorMaker */
    /* scrMakeFloor.gml chest makers. NT_CANDIDATE_CHEST alone marks a RadChest. */
    NT_CANDIDATE_MARK_WEAPON = 64u,
    NT_CANDIDATE_MARK_AMMO = 128u
};

typedef struct NtLevelGenConfig {
    uint16_t width, height;
    int16_t area_id;
    uint8_t subarea;
    uint16_t loops;
    uint32_t seed;
    uint8_t vault_statues; /* Vault (100) only: 0, 2 or 4 statue rooms */
} NtLevelGenConfig;

typedef struct NtLevelGenMaker {
    int16_t x, y;
    int16_t direction;
    uint8_t active;
    uint8_t styleb;
} NtLevelGenMaker;

typedef struct NtLevelGenResult {
    uint16_t start_x, start_y;
    uint16_t exit_x, exit_y;
    uint16_t floor_count, goal;
    uint16_t maker_peak, frames;
    int16_t area_id;
    uint8_t subarea;
    uint16_t struct_x0, struct_y0; /* Crib lowx/lowy, Vault altar cx/cy, Palace 7-3 / HQ 106-3 origin */
    uint16_t struct_x1, struct_y1; /* Crib highx/highy */
    uint16_t vault_statue_x[4];    /* Vault (100): VaultStatue cells at 128px (CrownPickup/Create_0.gml:37-50) */
    uint16_t vault_statue_y[4];
    uint8_t vault_statue_count;
} NtLevelGenResult;

/* Tiles use 0=void, 1=floor, 2=wall; candidate_flags is one byte per cell. */
bool nt_levelgen_generate(const NtLevelGenConfig *config,
    uint8_t *tiles, size_t tile_capacity,
    uint8_t *candidate_flags, size_t candidate_capacity,
    NtLevelGenMaker *makers, size_t maker_capacity,
    NtLevelGenResult *result);

/* Connectivity follows 32-pixel Floor adjacency; caller supplies scratch. */
bool nt_levelgen_connected(const uint8_t *tiles, uint16_t width,
    uint16_t height, uint16_t *queue, size_t queue_capacity,
    uint8_t *seen, size_t seen_capacity);
#endif
