#ifndef NT_PLAYER_SLOT_H
#define NT_PLAYER_SLOT_H

#include "nt_gameplay.h"

/* Hito 12, stage C: swap one player in and out of the NtGame fields (the struct is in nt_gameplay.h). */
void nt_player_slot_save(const NtGame *game, NtPlayerSlot *slot);
void nt_player_slot_load(NtGame *game, const NtPlayerSlot *slot);

#endif
