#ifndef NT_COOP_H
#define NT_COOP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nt_gameplay.h"
#include "nt_input_record.h"

/* Hito 12, stage D. The lockstep layer of co-op: both consoles simulate the whole game, and only the two
   players' inputs cross the link. It has no transport of its own: the platform moves the packets it makes
   (UDS on the console, a lossy test link on the host), so everything here runs on the PC and is tested there.
   Fixed capacity, no allocation. Player 0 is always the host. */
#define NT_COOP_DELAY_TICKS 4u      /* GML CoopController: inputs run 4 ticks late */
#define NT_COOP_RING 64u
#define NT_COOP_INPUTS_PER_PACKET 12u
#define NT_COOP_PACKET_MAX 256u
#define NT_COOP_FP_PERIOD 15u       /* a fingerprint is compared every 15 ticks */
#define NT_COOP_ROLE_HOST 0u
#define NT_COOP_ROLE_GUEST 1u

typedef struct NtCoopHello {
    uint32_t seed;
    uint8_t host_race, guest_race;
    uint8_t host_skin, guest_skin;
    uint8_t hard_mode;
    uint8_t ultra_mode;          /* 0: each player picks their own ultra; 1: co-op ultras, host picks */
    uint8_t loadout_crown;
    uint16_t loadout_weapon;
} NtCoopHello;

typedef struct NtCoop {
    uint8_t role;
    uint8_t desynced;
    uint8_t epoch;               /* one more after every resync; packets of another epoch are dropped */
    uint8_t local_paused;        /* set by the platform; travels in every packet */
    uint8_t peer_paused;         /* what the last packet said: nobody steps while either is set */
    uint32_t tick;               /* the next tick to simulate */
    uint32_t next_local;         /* the next tick whose local input is not recorded yet */
    uint32_t remote_next;        /* the next remote tick not received yet, in order */
    uint32_t peer_next;          /* what the peer says it has of ours */
    uint32_t stall_ticks;        /* how many times a step had to wait for the peer */
    uint8_t step_pickup[2];      /* who pressed pick up in the step just taken (0 host, 1 guest), for the platform routes */
    uint8_t local[NT_COOP_RING][NT_INPUT_PACKET_BYTES];
    uint8_t remote[NT_COOP_RING][NT_INPUT_PACKET_BYTES];
    uint32_t remote_tick[NT_COOP_RING];
    uint8_t remote_valid[NT_COOP_RING];
    uint32_t lfp_tick[4], lfp[4];
    uint32_t pfp_tick[4], pfp[4];
    uint8_t has_lfp[4], has_pfp[4];
    uint32_t last_fp_tick, last_fp;
    uint8_t has_last_fp;
} NtCoop;

void nt_coop_init(NtCoop *coop, uint8_t role);
/* Starts the lockstep over, in the given epoch, after both games were rebuilt. */
void nt_coop_restart(NtCoop *coop, uint8_t epoch);
/* Steps the game one tick if both players' inputs for it are here. `local` is this console's input and is
   taken only when the step needs a new one. Returns true if the game advanced. */
/* True if the next nt_coop_try_step will record `local`. Until it does, keep button presses latched:
   a call that does not record them would lose them (it happens after every wait for the other console). */
bool nt_coop_takes_input(const NtCoop *coop);
bool nt_coop_try_step(NtCoop *coop, NtGame *game, NtGameInput local);
/* Writes the next packet for the peer; returns its size (0 if there is nothing to say yet). */
size_t nt_coop_make_packet(NtCoop *coop, uint8_t out[NT_COOP_PACKET_MAX]);
/* Takes a packet from the peer. False if it is malformed or not for this protocol; nothing is stored then. */
bool nt_coop_receive(NtCoop *coop, const uint8_t *packet, size_t size);

size_t nt_coop_hello_encode(const NtCoopHello *hello, uint8_t out[NT_COOP_PACKET_MAX]);
bool nt_coop_hello_decode(const uint8_t *packet, size_t size, NtCoopHello *out);

#endif
