#ifndef NT_FINGERPRINT_H
#define NT_FINGERPRINT_H

#include <stdint.h>

#include "nt_gameplay.h"

/* Hito 12, stage B. A 32-bit fingerprint of the simulation state, for the lockstep co-op (two consoles
   running the same inputs must report the same value) and for replays. It covers the clock, both RNG
   streams, every live entity, projectile, pickup and rad, and the run counters. It never hashes a
   pointer, padding or anything the player only sees (particles, screenshake, decor), so a drawing
   difference between an Old and a New 3DS cannot change it. */
uint32_t nt_game_fingerprint(const NtGame *game);

#endif
