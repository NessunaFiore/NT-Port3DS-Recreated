#include "nt_boss_data.h"
#include <math.h>
#include <string.h>

/* 1:1 GML boss & loop-entity catalog with exact msk* AABB hitboxes (reports/BOSSES_SOURCE_NOTES.md). */
const NtBossData nt_boss_table[NT_BOSS_COUNT] = {
    /* 0: BanditBoss/Create_0.gml:1-7 (meleedamage=0 idle; 10 during dash Alarm_4.gml:3), mskBanditBoss (-13..+12, -13..+12) */
    { NT_BOSS_BANDIT, "BanditBoss", "BIG BANDIT", "BIG BANDIT",
      1, 3, 0u, 0u, 100u, 3.0f, 30u, 0u, 13.0f, -13.0f, 12.0f, -13.0f, 12.0f, 2.2f, 2u },
    /* 1: ScrapBoss/Create_0.gml:1-2, mskScrapBoss (-36..+35, -10..+33) */
    { NT_BOSS_SCRAP, "ScrapBoss", "BIG DOG", "BIG DOG",
      3, 3, 0u, 0u, 300u, 1.2f, 90u, 4u, 35.0f, -36.0f, 35.0f, -10.0f, 33.0f, 1.1f, 2u },
    /* 2: LilHunter/Create_0.gml:1-2, mskLilHunter (-11..+10, -12..+10) */
    { NT_BOSS_LIL_HUNTER, "LilHunter", "LIL HUNTER", "LIL HUNTER",
      5, 3, 0u, 0u, 140u, 3.0f, 20u, 3u, 11.0f, -11.0f, 10.0f, -12.0f, 10.0f, 2.8f, 2u },
    /* 3: FrogQueen/Create_0.gml:1-2, mskFrogQueen (-16..+15, -14..+13) */
    { NT_BOSS_FROG_QUEEN, "FrogQueen", "MOM", "MOM",
      2, 1, 1u, 0u, 490u, 3.0f, 30u, 10u, 16.0f, -16.0f, 15.0f, -14.0f, 13.0f, 1.5f, 0u },
    /* 4: HyperCrystal/Create_0.gml:1-4 (meleedamage=200), mskHyperCrystal (-17..+16, -30..+19) */
    { NT_BOSS_HYPER_CRYSTAL, "HyperCrystal", "HYPER CRYSTAL", "HYPER CRYSTAL",
      4, 1, 1u, 0u, 550u, 3.0f, 150u, 200u, 24.0f, -17.0f, 16.0f, -30.0f, 19.0f, 1.5f, 0u },
    /* 5: TechnoMancer/Create_0.gml, mskTechnoMancer (-51..+50, -2..+30) */
    { NT_BOSS_TECHNOMANCER, "TechnoMancer", "TECHNOMANCER", "TECHNOMANCER",
      6, 1, 1u, 0u, 350u, 3.0f, 50u, 0u, 40.0f, -51.0f, 50.0f, -2.0f, 30.0f, 0.0f, 0u },
    /* 6: Nothing/Create_0.gml:2-13 (Palace 7-3) */
    { NT_BOSS_NOTHING, "Nothing", "NUCLEAR THRONE", "NUCLEAR THRONE",
      7, 3, 0u, 0u, 1500u, 3.0f, 500u, 10u, 44.0f, -44.0f, 44.0f, -44.0f, 44.0f, 0.45f, 1u },
    /* 7: Nothing2/Create_0.gml:2-8 (meleedamage=10, Campfire 0-1 Loop) */
    { NT_BOSS_NOTHING2, "Nothing2", "THRONE II", "THRONE II",
      0, 1, 0u, 0u, 600u, 3.0f, 70u, 10u, 44.0f, -44.0f, 44.0f, -44.0f, 44.0f, 1.8f, 1u },
    /* 8: Van/Create_0.gml:1-25 (drivespeed=8, meleedamage=20 while driving, 0 stopped) */
    { NT_BOSS_VAN, "Van", "IDPD VAN", "FURGONETA IDPD",
      0, 0, 1u, 1u, 250u, 0.0f, 0u, 20u, 30.0f, -32.0f, 32.0f, -20.0f, 20.0f, 8.0f, 0u },
    /* 9: HostileHorror/Create_0.gml:1-19 (noradch >= 2) */
    { NT_BOSS_HOSTILE_HORROR, "HostileHorror", "HOSTILE HORROR", "HORROR HOSTIL",
      0, 0, 0u, 1u, 60u, 0.0f, 90u, 3u, 16.0f, -14.0f, 14.0f, -14.0f, 14.0f, 2.4f, 0u },
    /* 10: Last (IDPD Captain — HQ 106-3, Last/Create_0.gml:1-25) */
    { NT_BOSS_LAST, "Last", "IDPD CAPTAIN", "CAPITAN IDPD",
      106, 3, 1u, 0u, 1100u, 3.0f, 0u, 10u, 22.0f, -18.0f, 18.0f, -20.0f, 20.0f, 3.0f, 2u }
};

const NtBossData *nt_boss_by_id(uint8_t id)
{
    if (id >= (uint8_t)NT_BOSS_COUNT) return 0;
    return &nt_boss_table[id];
}

const NtBossData *nt_boss_by_gml_name(const char *gml_name)
{
    size_t i;
    if (!gml_name) return 0;
    for (i = 0u; i < (size_t)NT_BOSS_COUNT; ++i) {
        if (strcmp(nt_boss_table[i].gml_name, gml_name) == 0)
            return &nt_boss_table[i];
    }
    return 0;
}

uint16_t nt_boss_scaled_hp(uint8_t id, uint32_t loops)
{
    const NtBossData *b = nt_boss_by_id(id);
    if (!b) return 100u;
    if (b->loop_hp_divisor <= 0.0f || loops == 0u)
        return b->base_hp;
    return (uint16_t)ceilf((float)b->base_hp * (1.0f + (float)loops / b->loop_hp_divisor));
}
