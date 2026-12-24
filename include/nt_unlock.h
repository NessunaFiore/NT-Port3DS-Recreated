#ifndef NT_UNLOCK_H
#define NT_UNLOCK_H

/* Unlockables and achievements (scrUnlocks, scrOnBossKill, scrRaces, scrAchievements).
   Pure rules over NtProfile: no file or screen I/O. Race ids follow the GML Race enum. */
#include "nt_profile.h"

#define NT_POPUP_CAPACITY 24u

typedef enum NtUnlockPopupKind {
    NT_POP_RACE, NT_POP_SKIN, NT_POP_ACHIEVEMENT, NT_POP_GOLD, NT_POP_CROWN, NT_POP_HARD
} NtUnlockPopupKind;

typedef struct NtPopup {
    uint8_t kind, id;  /* id: race or achievement */
    uint16_t value;    /* weapon or crown id */
} NtPopup;

typedef struct NtPopups {
    NtPopup items[NT_POPUP_CAPACITY];
    uint8_t count;
} NtPopups;

/* Achievement ids (scrAchievements.gml enum). */
enum {
    NT_ACH_CROWN_LIFE = 22, NT_ACH_ULTRA_TIME = 23, NT_ACH_GOOD_FIND = 24,
    NT_ACH_GOOD_RIDDANCE = 25, NT_ACH_UNSTOPPABLE = 27, NT_ACH_FROG_ZONE = 28,
    NT_ACH_IMPOSSIBLE = 29, NT_ACH_SINCERE = 30, NT_ACH_BIGBANDIT = 31, NT_ACH_BIGDOG = 32,
    NT_ACH_LILHUNTER = 33, NT_ACH_THRONE = 34, NT_ACH_THRONE2 = 35, NT_ACH_MOM = 36,
    NT_ACH_TECHNOMANCER = 38, NT_ACH_VAULT_RAIDER = 39, NT_ACH_GO_HARD = 40,
    NT_ACH_LOOPED = 41, NT_ACH_CAPTAIN = 42, NT_ACH_ULTRA_MUTANT = 43
};

bool nt_unlock_has_race(const NtProfile *profile, unsigned race);
bool nt_unlock_has_skin_b(const NtProfile *profile, unsigned race);
bool nt_unlock_has_crown(const NtProfile *profile, unsigned race, unsigned crown);
bool nt_unlock_has_achievement(const NtProfile *profile, unsigned id);

void nt_unlock_achievement(NtProfile *profile, unsigned id, NtPopups *out);
void nt_unlock_race(NtProfile *profile, unsigned race, NtPopups *out);
void nt_unlock_skin_b(NtProfile *profile, unsigned race, NtPopups *out);

/* scrAchievements: `flag` is the achievement's hidden bit; true while it still reads HIDDEN. */
bool nt_unlock_achievement_hidden(const NtProfile *profile, unsigned id, bool flag);

/* scrUnlocksArea, at every level start. `loops` is GameCont.loops. */
void nt_unlock_area(NtProfile *profile, unsigned race, unsigned area, unsigned loops,
    bool hard, NtPopups *out);
/* GameCont/Other_5.gml: the campfire after the Palace, and Hard Mode at loop 2. */
void nt_unlock_loop(NtProfile *profile, unsigned loops, NtPopups *out);
/* scrUnlocksWinOrLoop's crown half. */
void nt_unlock_crown(NtProfile *profile, unsigned race, unsigned crown, NtPopups *out);
/* scrPlayerTryUnlockGoldenWeapons; returns true when the weapon was stored. */
bool nt_unlock_gold(NtProfile *profile, unsigned race, uint16_t weapon, uint16_t starter,
    bool golden, bool riddance, NtPopups *out);
void nt_unlock_boss(NtProfile *profile, unsigned race, unsigned boss_id, NtPopups *out);
/* scrUnlocksThroneDefeat (the B skins; C skins are not part of the port). */
void nt_unlock_throne(NtProfile *profile, unsigned race, bool rhino_skin, bool strong_spirit,
    uint32_t run_ticks, NtPopups *out);
/* SitDown/Other_7: headless Chicken and scrUnlocksCharacterStats. golden_starter bit n =
   race n's starter weapon is golden. */
void nt_unlock_sit(NtProfile *profile, unsigned race, bool headless, uint32_t golden_starter,
    NtPopups *out);
/* GameCont/Step_0.gml:70-90: level ultra. */
void nt_unlock_ultra(NtProfile *profile, unsigned race, NtPopups *out);

/* scrInitStats: unlocks of one mutant, or of the whole game with race 0. */
unsigned nt_unlock_text_column(unsigned language);
void nt_unlock_progress(const NtProfile *profile, unsigned race, unsigned *got, unsigned *max);
/* Call after a batch of rules: ULTRA_MUTANT at 100 %. */
void nt_unlock_check_complete(NtProfile *profile, NtPopups *out);
/* Debug panel: everything, or a new profile's state (statistics are kept). */
void nt_unlock_all(NtProfile *profile);
void nt_unlock_reset(NtProfile *profile);

#endif
