#ifndef NT_REPLAY_SELFTEST_H
#define NT_REPLAY_SELFTEST_H

#include <stdint.h>

#include "nt_gameplay.h"

/* Hito 12, stage B: the scripted run that the console replays twice and compares with the PC. */
#define NT_REPLAY_SELFTEST_TICKS 150u
#define NT_REPLAY_SELFTEST_HOST_HASH 0x2DDBE9C8u /* the same run on the host, -O1 and -O2 */

/* The input of one tick of the script (movement circle, spinning aim, a shot every other second). */
NtGameInput nt_replay_script_input(uint32_t tick);

/* Runs the script on `game` (it is re-initialised: call it where no run is in progress) and returns one
   hash that folds in the fingerprint of every 15th tick. Same seed and inputs give the same hash. */
uint32_t nt_replay_selftest_run(NtGame *game);

#endif
