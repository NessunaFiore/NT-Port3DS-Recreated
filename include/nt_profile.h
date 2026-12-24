#ifndef NT_PROFILE_H
#define NT_PROFILE_H

/* Persistent player profile (NuclearThrone.sav in the original). Portable: no file I/O. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_PROFILE_VERSION 4u
#define NT_PROFILE_V1_BYTES 16u
#define NT_PROFILE_V2_RACES 12u
#define NT_PROFILE_V2_RECORD 56u /* ten u32 and two 8-byte best runs */
#define NT_PROFILE_V2_BYTES (16u + NT_PROFILE_V2_RACES * NT_PROFILE_V2_RECORD)
#define NT_PROFILE_RACES 16u     /* GML Race ids 1..16 */
#define NT_PROFILE_RECORD 60u    /* version 2 record plus the mutant's own counter */
/* header 12, base 4, records, then unlocks (92 bytes) */
#define NT_PROFILE_V3_BYTES (16u + NT_PROFILE_RACES * NT_PROFILE_RECORD + 92u)
/* version 4 appends the daily and weekly counts and best runs */
#define NT_PROFILE_SPECIAL_RECORD 24u
#define NT_PROFILE_BYTES (NT_PROFILE_V3_BYTES + NT_PROFILE_RACES * NT_PROFILE_SPECIAL_RECORD)
#define NT_PROFILE_RUSTY_REVOLVER 39u

typedef struct NtBestRun { /* cbst_* / hbst_* */
    uint32_t kills;
    uint8_t area, sub;
    uint16_t loop;
} NtBestRun;

typedef struct NtRaceStats { /* ctot_* and cbst_* of one mutant */
    uint32_t kills, loops, runs, deaths, wins, time_ticks, hard_runs;
    uint32_t streak, best_streak, fast_ticks;
    NtBestRun best, hard_best;
    uint32_t uniq; /* ctot_uniq */
    uint32_t days, weeks;           /* ctot_days; weekly runs are the port's own addition */
    NtBestRun day_best, week_best;  /* dbst_* */
} NtRaceStats;

typedef struct NtRunEnd {
    uint32_t kills, ticks;
    uint8_t area, sub;
    uint16_t loop;
    bool hard, won, died; /* neither won nor died: the run was abandoned */
    uint8_t special;      /* 0 normal, 1 daily, 2 weekly */
} NtRunEnd;

typedef struct NtProfile {
    uint8_t hard_unlocked;  /* etc_hard: GameCont/Other_5.gml:158 (loops >= 2) */
    uint16_t proto_weapon;  /* etc_protowep: ProtoChest/Other_5.gml */
    uint8_t proto_cursed;
    NtRaceStats race[NT_PROFILE_RACES]; /* index = race_id - 1 */
    uint32_t races, skins_b;            /* unlocked, bit = race_id */
    uint64_t achievements;              /* bit = achievement id */
    uint32_t bandit_kills;              /* tot_banditkills */
    uint16_t crowns[NT_PROFILE_RACES];  /* unlocked, bit = crown id */
    uint16_t gold[NT_PROFILE_RACES];    /* stored golden weapon */
    uint8_t skin_pick[NT_PROFILE_RACES]; /* cskin: 0 A, 1 B */
} NtProfile;

void nt_profile_default(NtProfile *profile);
/* Writes NT_PROFILE_BYTES; returns 0 if `size` is too small. */
size_t nt_profile_encode(const NtProfile *profile, uint8_t *out, size_t size);
/* False (profile left at defaults) on a short, corrupt or unknown-version file. */
bool nt_profile_decode(NtProfile *profile, const uint8_t *data, size_t size);
/* GameCont/Other_5.gml:158-163: true when this call unlocks Hard Mode. */
bool nt_profile_reach_loop(NtProfile *profile, unsigned loops);

/* Statistics (scrPlayerUpdateBestRunStats). race_id is 1..NT_PROFILE_RACES. */
void nt_profile_run_start(NtProfile *profile, unsigned race_id, bool hard);
/* A daily (1) or weekly (2) run started; 0 does nothing. */
void nt_profile_run_special(NtProfile *profile, unsigned race_id, unsigned special);
void nt_profile_add_loops(NtProfile *profile, unsigned race_id, unsigned loops);
void nt_profile_run_end(NtProfile *profile, unsigned race_id, const NtRunEnd *run);
/* scrAreaGetMapName: "1-2", "HQ1", "3-?", with " L2" or " H1" after a loop. */
void nt_profile_map_name(char *out, size_t size, const NtBestRun *run, bool hard);

#endif
