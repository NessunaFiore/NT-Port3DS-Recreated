#include "nt_unlock.h"
#include "nt_achievement_data.h"
#include <string.h>

/* The mutants of the port: Fish..Rogue, then Skeleton and Frog (Y.C. and BigDog stay out). */
#define ROSTER_LAST 12u
#define RACE_SKELETON 14u
#define RACE_FROG 15u



static void push(NtPopups *out, unsigned kind, unsigned id, unsigned value)
{
    NtPopup *p;
    if (!out || out->count >= NT_POPUP_CAPACITY) return;
    p = &out->items[out->count++];
    p->kind = (uint8_t)kind;
    p->id = (uint8_t)id;
    p->value = (uint16_t)value;
}

bool nt_unlock_has_race(const NtProfile *p, unsigned race)
{
    return race < 32u && (p->races >> race) & 1u;
}

bool nt_unlock_has_skin_b(const NtProfile *p, unsigned race)
{
    return race < 32u && (p->skins_b >> race) & 1u;
}

bool nt_unlock_has_crown(const NtProfile *p, unsigned race, unsigned crown)
{
    if (crown <= 1u) return true; /* crwn_random and crwn_none */
    return race >= 1u && race <= NT_PROFILE_RACES && crown < 16u &&
        (p->crowns[race - 1u] >> crown) & 1u;
}

bool nt_unlock_has_achievement(const NtProfile *p, unsigned id)
{
    return id < 64u && (p->achievements >> id) & 1u;
}

void nt_unlock_achievement(NtProfile *p, unsigned id, NtPopups *out)
{
    if (id >= NT_ACHIEVEMENT_COUNT || nt_unlock_has_achievement(p, id)) return;
    p->achievements |= (uint64_t)1u << id;
    push(out, NT_POP_ACHIEVEMENT, id, 0u);
}

bool nt_unlock_achievement_hidden(const NtProfile *p, unsigned id, bool flag)
{
    unsigned r;
    if (!flag || nt_unlock_has_achievement(p, id) ||
        !nt_unlock_has_achievement(p, NT_ACH_THRONE))
        return flag && !nt_unlock_has_achievement(p, id);
    switch (id) {
    case 7: case 10: case 16: case 17: case 18: case 19: case 20: case 21:
    case 36: case 37: case 38: case 40:
        return false;
    case 25: return !p->hard_unlocked;
    case 27: case 28:
        for (r = 1u; r <= ROSTER_LAST; ++r)
            if (!nt_unlock_has_race(p, r)) return true;
        return false;
    default: return true;
    }
}

/* scrRaceGetUnlockAchievement */
static int race_achievement(unsigned race)
{
    static const int8_t ids[16] = {-1, -1, -1, 1, 0, 2, 3, 4, 5, 6, 7, 8, 9, -1, 27, 28};
    return race < 16u ? ids[race] : -1;
}

void nt_unlock_race(NtProfile *p, unsigned race, NtPopups *out)
{
    if (race < 1u || race > NT_PROFILE_RACES || nt_unlock_has_race(p, race)) return;
    p->races |= 1u << race;
    push(out, NT_POP_RACE, race, 0u);
    if (race_achievement(race) >= 0) nt_unlock_achievement(p, (unsigned)race_achievement(race), out);
}

/* scrRaceGetSkinUnlockAchievement, B skins: 10..21 in race order (Eyes/Plant as the GML). */
static int skin_achievement(unsigned race)
{
    static const int8_t ids[13] = {-1, 10, 11, 13, 12, 14, 15, 16, 17, 18, 19, 20, 21};
    return race < 13u ? ids[race] : -1;
}

void nt_unlock_skin_b(NtProfile *p, unsigned race, NtPopups *out)
{
    if (!nt_unlock_has_race(p, race) || nt_unlock_has_skin_b(p, race) || race >= 32u) return;
    p->skins_b |= 1u << race;
    push(out, NT_POP_SKIN, race, 0u);
    if (skin_achievement(race) >= 0) nt_unlock_achievement(p, (unsigned)skin_achievement(race), out);
}

void nt_unlock_area(NtProfile *p, unsigned race, unsigned area, unsigned loops, bool hard,
    NtPopups *out)
{
    if (hard && loops) --loops;
    switch (area) {
    case 2: /* sewers */
        nt_unlock_race(p, 3u, out);
        if (hard && race == 9u) nt_unlock_skin_b(p, 9u, out);
        break;
    case 102: if (race == 3u) nt_unlock_skin_b(p, 3u, out); break; /* pizza sewers */
    case 3: nt_unlock_race(p, 5u, out); break;                    /* scrapyards */
    case 103: nt_unlock_race(p, 6u, out); break;                  /* mansion */
    case 104: if (race == 2u) nt_unlock_skin_b(p, 2u, out); break; /* cursed caves */
    case 5: nt_unlock_race(p, 8u, out); break;                    /* city */
    case 105: nt_unlock_race(p, 9u, out); break;                  /* jungle */
    case 6: nt_unlock_race(p, 7u, out); break;                    /* labs */
    case 1: if (loops >= 1u) nt_unlock_race(p, 10u, out); break;  /* desert */
    default: break;
    }
}

void nt_unlock_loop(NtProfile *p, unsigned loops, NtPopups *out)
{
    if (loops >= 1u) nt_unlock_achievement(p, NT_ACH_LOOPED, out);
    if (loops >= 2u && !p->hard_unlocked) {
        p->hard_unlocked = 1u;
        push(out, NT_POP_HARD, 0u, 0u);
        nt_unlock_achievement(p, NT_ACH_GO_HARD, out);
    }
}

void nt_unlock_crown(NtProfile *p, unsigned race, unsigned crown, NtPopups *out)
{
    if (crown <= 1u || crown >= 14u || race < 1u || race > NT_PROFILE_RACES ||
        nt_unlock_has_crown(p, race, crown))
        return;
    p->crowns[race - 1u] |= (uint16_t)(1u << crown);
    push(out, NT_POP_CROWN, race, crown);
    nt_unlock_achievement(p, NT_ACH_CROWN_LIFE, out);
    if ((p->crowns[race - 1u] & 0x3FFCu) == 0x3FFCu) /* crowns 2..13 */
        nt_unlock_achievement(p, NT_ACH_VAULT_RAIDER, out);
}

bool nt_unlock_gold(NtProfile *p, unsigned race, uint16_t weapon, uint16_t starter, bool golden,
    bool riddance, NtPopups *out)
{
    if (!golden || !weapon || weapon == starter || race < 1u || race > NT_PROFILE_RACES ||
        p->gold[race - 1u] == weapon)
        return false;
    p->gold[race - 1u] = weapon;
    push(out, NT_POP_GOLD, race, weapon);
    nt_unlock_achievement(p, NT_ACH_GOOD_FIND, out);
    if (riddance) nt_unlock_achievement(p, NT_ACH_GOOD_RIDDANCE, out);
    return true;
}

void nt_unlock_boss(NtProfile *p, unsigned race, unsigned boss_id, NtPopups *out)
{
    /* NtBossId order; HyperCrystal grants Big Bandit's achievement, as the original does. */
    switch (boss_id) {
    case 0: case 4:
        if (boss_id == 4u && race == 11u) nt_unlock_skin_b(p, 11u, out);
        nt_unlock_achievement(p, NT_ACH_BIGBANDIT, out);
        break;
    case 1: nt_unlock_achievement(p, NT_ACH_BIGDOG, out); break;
    case 2: nt_unlock_achievement(p, NT_ACH_LILHUNTER, out); break;
    case 3:
        if (race == 10u) nt_unlock_skin_b(p, 10u, out);
        nt_unlock_achievement(p, NT_ACH_MOM, out);
        break;
    case 5:
        if (race == 7u) nt_unlock_skin_b(p, 7u, out);
        nt_unlock_achievement(p, NT_ACH_TECHNOMANCER, out);
        break;
    case 6: nt_unlock_achievement(p, NT_ACH_THRONE, out); break;
    case 7: nt_unlock_achievement(p, NT_ACH_THRONE2, out); break;
    case 9: nt_unlock_race(p, 11u, out); break; /* HostileHorror/Destroy_0 */
    case 10:
        if (race == 12u) nt_unlock_skin_b(p, 12u, out);
        nt_unlock_achievement(p, NT_ACH_CAPTAIN, out);
        break;
    default: break;
    }
}

void nt_unlock_throne(NtProfile *p, unsigned race, bool rhino_skin, bool strong_spirit,
    uint32_t run_ticks, NtPopups *out)
{
    if (race == 4u && !rhino_skin && !strong_spirit) nt_unlock_skin_b(p, 4u, out);
    else if (race == 5u && run_ticks < 18000u) nt_unlock_skin_b(p, 5u, out);
}

void nt_unlock_sit(NtProfile *p, unsigned race, bool headless, uint32_t golden_starter,
    NtPopups *out)
{
    unsigned r;
    bool all_gold = true, all_looped = true;
    if (race == 9u && headless) nt_unlock_achievement(p, NT_ACH_IMPOSSIBLE, out);
    for (r = 1u; r <= ROSTER_LAST; ++r) {
        if (!p->gold[r - 1u] && !((golden_starter >> r) & 1u)) all_gold = false;
        if (!p->race[r - 1u].loops) all_looped = false;
    }
    if (all_gold) nt_unlock_skin_b(p, 6u, out);
    if (all_looped) nt_unlock_skin_b(p, 1u, out);
}

void nt_unlock_ultra(NtProfile *p, unsigned race, NtPopups *out)
{
    if (race == RACE_SKELETON) {
        nt_unlock_achievement(p, NT_ACH_UNSTOPPABLE, out);
        nt_unlock_race(p, RACE_SKELETON, out);
    }
    nt_unlock_achievement(p, NT_ACH_ULTRA_TIME, out);
}

/* The achievement and unlock texts follow the language setting: EN ES FR IT PT RU. */
unsigned nt_unlock_text_column(unsigned language)
{
    return language < 6u ? language : 0u;
}

void nt_unlock_progress(const NtProfile *p, unsigned race, unsigned *got, unsigned *max)
{
    unsigned r, c, have = 0u, all = 0u;
    for (r = 1u; r <= ROSTER_LAST; ++r) {
        if (race && r != race) continue;
        ++all; if (nt_unlock_has_race(p, r)) ++have;            /* the mutant */
        ++all; if (nt_unlock_has_skin_b(p, r)) ++have;          /* its B skin */
        for (c = 2u; c < 14u; ++c) { ++all; if (nt_unlock_has_crown(p, r, c)) ++have; }
        if (race) { ++all; if (p->gold[r - 1u]) ++have; }       /* race_prog: stored weapon */
    }
    if (!race) { ++all; if (p->hard_unlocked) ++have; }
    if (got) *got = have;
    if (max) *max = all;
}

void nt_unlock_check_complete(NtProfile *p, NtPopups *out)
{
    unsigned got, max;
    nt_unlock_progress(p, 0u, &got, &max);
    if (got >= max) nt_unlock_achievement(p, NT_ACH_ULTRA_MUTANT, out);
}

void nt_unlock_all(NtProfile *p)
{
    unsigned r;
    p->races = 0u; p->skins_b = 0u;
    for (r = 1u; r <= ROSTER_LAST; ++r) {
        p->races |= 1u << r;
        p->skins_b |= 1u << r;
        p->crowns[r - 1u] = 0x3FFCu;
    }
    p->races |= (1u << RACE_SKELETON) | (1u << RACE_FROG);
    p->achievements = ((uint64_t)1u << NT_ACHIEVEMENT_COUNT) - 1u;
    p->hard_unlocked = 1u;
}

void nt_unlock_reset(NtProfile *p)
{
    p->races = (1u << 1) | (1u << 2); /* scrInit.gml:174-176: Fish and Crystal */
    p->skins_b = 0u;
    p->achievements = 0u;
    p->hard_unlocked = 0u;
    p->proto_weapon = NT_PROFILE_RUSTY_REVOLVER;
    p->proto_cursed = 0u;
    memset(p->crowns, 0, sizeof(p->crowns));
    memset(p->gold, 0, sizeof(p->gold));
    memset(p->skin_pick, 0, sizeof(p->skin_pick));
}
