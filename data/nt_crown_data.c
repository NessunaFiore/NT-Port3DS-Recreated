#include "nt_crown_data.h"

/* 1:1 scripts/scrCrowns/scrCrowns.gml:1-92 & macros_general.gml:522-535 */
const NtCrownData nt_crown_table[NT_CROWN_COUNT] = {
    { NT_CROWN_RANDOM, 0u, "crwn_random",
      "RANDOM", "ALEATORIA",
      "RANDOM CROWN", "CORONA ALEATORIA" },
    { NT_CROWN_NONE, 0u, "crwn_none",
      "NO CROWN", "SIN CORONA",
      "A BARE HEAD IS A FAIR HEAD", "CABEZA DESNUDA, CABEZA JUSTA" },
    { NT_CROWN_DEATH, 0u, "crwn_death",
      "CROWN OF DEATH", "CORONA DE MUERTE",
      "BIGGER EXPLOSIONS / -1 MAX HP", "EXPLOSIONES MAYORES / -1 HP MAX" },
    { NT_CROWN_LIFE, 0u, "crwn_life",
      "CROWN OF LIFE", "CORONA DE VIDA",
      "NO HP DROPS / MORE BIG HP CHESTS", "SIN DROPS HP / MAS COFRES HP" },
    { NT_CROWN_HASTE, 0u, "crwn_haste",
      "CROWN OF HASTE", "CORONA DE PRISA",
      "PICKUPS FADE FAST / WORTH MORE", "DROPS FUGACES / VALEN MAS" },
    { NT_CROWN_GUNS, 0u, "crwn_guns",
      "CROWN OF GUNS", "CORONA DE ARMAS",
      "NO AMMO DROPS / MORE WEAPON DROPS", "SIN DROPS MUNICION / MAS ARMAS" },
    { NT_CROWN_HATRED, 0u, "crwn_hatred",
      "CROWN OF HATRED", "CORONA DE ODIO",
      "TAKE DAMAGE & GAIN RADS ON CHEST", "DANO Y RADS AL ABRIR COFRES" },
    { NT_CROWN_BLOOD, 0u, "crwn_blood",
      "CROWN OF BLOOD", "CORONA DE SANGRE",
      "MORE ENEMIES / FEWER RADS", "MAS ENEMIGOS / MENOS RADS" },
    { NT_CROWN_DESTINY, 1u, "crwn_destiny",
      "CROWN OF DESTINY", "CORONA DE DESTINO",
      "FREE MUTATION / 1 CHOICE ONLY", "MUTACION GRATIS / 1 OPCION" },
    { NT_CROWN_LOVE, 1u, "crwn_love",
      "CROWN OF LOVE", "CORONA DE AMOR",
      "AMMO CHESTS ONLY", "SOLO COFRES DE MUNICION" },
    { NT_CROWN_LUCK, 1u, "crwn_luck",
      "CROWN OF LUCK", "CORONA DE SUERTE",
      "START AT 1 HP / ENEMIES MAY 1 HP", "INICIAS A 1 HP / ENEMIGOS 1 HP" },
    { NT_CROWN_CURSES, 1u, "crwn_curses",
      "CROWN OF CURSES", "CORONA DE MALDICION",
      "A LOT MORE CURSED CHESTS", "MUCHOS MAS COFRES MALDITOS" },
    { NT_CROWN_RISK, 1u, "crwn_risk",
      "CROWN OF RISK", "CORONA DE RIESGO",
      "MORE DROPS AT FULL HP / LESS LOW", "MAS DROPS HP LLENO / MENOS BAJO" },
    { NT_CROWN_PROTECTION, 1u, "crwn_protection",
      "CROWN OF PROTECTION", "CORONA PROTECCION",
      "WEAPONS GIVE HP INSTEAD OF AMMO", "ARMAS DAN HP EN VEZ DE MUNICION" }
};

const NtCrownData *nt_crown_by_id(uint8_t id)
{
    if (id >= (uint8_t)NT_CROWN_COUNT) return 0;
    return &nt_crown_table[id];
}

bool nt_crown_is_available_for_loop(uint8_t id, uint32_t loops)
{
    if (id < (uint8_t)NT_CROWN_DEATH || id >= (uint8_t)NT_CROWN_COUNT) return false;
    if (nt_crown_table[id].loop_only && loops == 0u) return false;
    return true;
}
