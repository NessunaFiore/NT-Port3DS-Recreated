#ifndef NT3DS_HUD_H
#define NT3DS_HUD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "language.h"

typedef enum NtHudState {
    NT_HUD_PLAYING, NT_HUD_DEAD, NT_HUD_PORTAL, NT_HUD_LOADING
} NtHudState;

typedef struct NtHudData {
    NtHudState state;
    const char *area;
    const char *weapon;
    const char *secondary_weapon;
    const char *ammo;
    unsigned subarea, max_subarea, loops, hp, max_hp;
    unsigned long seed;
    unsigned floor_count, floor_goal, fps;
    unsigned cpu_avg_us, cpu_max_us, gpu_avg_us, gpu_max_us;
    unsigned enemies_live, enemies_queued, enemies_logical;
    unsigned projectiles_live, projectiles_capacity;
    unsigned long destroyed_wall, destroyed_outside, destroyed_life, destroyed_level;
    unsigned kills, deaths;
    unsigned ammo_count;
    bool fps_valid, mode_60fps;
} NtHudData;

/* Output is newline-separated and intended for a compact 320x240 debug HUD. */
bool nt_hud_format(char *output, size_t output_capacity,
    NtLanguage language, const NtHudData *data);
size_t nt_hud_max_line_chars(const char *output);

#endif
