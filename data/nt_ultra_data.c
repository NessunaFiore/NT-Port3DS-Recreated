#include "nt_ultra_data.h"

/* 1:1 from scripts/scrUltras/scrUltras.gml:57-168 & objects/UltraIcon/Draw_0.gml:22-38.
 * All ES/EN strings fit comfortably within 320 px on the 3DS bottom screen. */
const NtUltraData nt_ultra_data[NT_ULTRA_COUNT] = {
    /* 1. Fish */
    { 1u, 1u, 0u, "FISH", "CONFISCATE", "ENEMIES SOMETIMES DROP CHESTS",
      "CONFISCAR", "ENEMIGOS SUELTAN COFRES", "scripts/scrDrop/scrDrop.gml:32" },
    { 1u, 2u, 1u, "FISH", "GUN WARRANT", "INFINITE AMMO 7S ON LEVEL START",
      "ORDEN DE ARMAS", "MUNICION INFINITA 7S AL INICIAR", "objects/GenCont/Destroy_0.gml:31" },
    /* 2. Crystal */
    { 2u, 1u, 3u, "CRYSTAL", "FORTRESS", "+6 MAX HP",
      "FORTALEZA", "+6 HP MAXIMO", "scripts/scrUltras/scrUltras.gml:67" },
    { 2u, 2u, 4u, "CRYSTAL", "JUGGERNAUT", "MOVE WHILE SHIELDING",
      "COLOSO", "MUEVETE CON EL ESCUDO", "objects/CrystalShield/Step_2.gml:12" },
    /* 3. Eyes */
    { 3u, 1u, 6u, "EYES", "PROJECTILE STYLE", "TELEKINESIS HOLDS YOUR SHOTS",
      "ESTILO PROYECTIL", "TELEQUINESIS SOSTIENE TUS TIROS", "scripts/scrPowers/scrPowers.gml:53" },
    { 3u, 2u, 7u, "EYES", "MONSTER STYLE", "TELEKINESIS PUSHES ENEMIES AWAY",
      "ESTILO MONSTRUO", "TELEQUINESIS EMPUJA ENEMIGOS", "scripts/scrPowers/scrPowers.gml:71" },
    /* 4. Melting */
    { 4u, 1u, 9u, "MELTING", "BRAIN CAPACITY", "BLOW UP LOW HP ENEMIES",
      "CAPACIDAD MENTAL", "EXPLOTA ENEMIGOS CON <=5 HP", "scripts/scrPowers/scrPowers.gml:107" },
    { 4u, 2u, 10u, "MELTING", "DETACHMENT", "3 MORE MUTATIONS, HALF MAX HP",
      "DESAPEGO", "+3 MUTACIONES, MITAD HP MAX", "scripts/scrUltras/scrUltras.gml:82" },
    /* 5. Plant */
    { 5u, 1u, 12u, "PLANT", "TRAPPER", "HUGE SNARE TRAP",
      "TRAMPERO", "TRAMPA GIGANTE", "objects/Tangle/Create_0.gml:7" },
    { 5u, 2u, 13u, "PLANT", "KILLER", "SNARED KILLS SPAWN SAPLINGS",
      "ASESINO", "BAJAS EN TRAMPA CREAN BROTES", "objects/enemy/Destroy_0.gml:116" },
    /* 6. Y.V. */
    { 6u, 1u, 15u, "Y.V.", "IMA GUN GOD", "HIGHER RATE OF FIRE",
      "DIOS DE ARMAS", "+40% CADENCIA DE FUEGO", "objects/Player/Step_0.gml:475" },
    { 6u, 2u, 16u, "Y.V.", "BACK 2 BIZNIZ", "FREE POP POP UPGRADE",
      "AL NEGOCIO", "RAFAGA EXTRA GRATIS EN POP POP", "scripts/scrPowers/scrPowers.gml:152" },
    /* 7. Steroids */
    { 7u, 1u, 18u, "STEROIDS", "AMBIDEXTROUS", "DOUBLE WEAPONS FROM CHESTS",
      "AMBIDIESTRO", "DOBLE ARMA EN COFRES", "objects/WeaponChest/Collision_Player.gml:16" },
    { 7u, 2u, 19u, "STEROIDS", "GET LOADED", "AMMO CHESTS GIVE ALL AMMO",
      "CARGADO", "COFRES DAN TODA MUNICION", "objects/AmmoChest/Collision_Player.gml:11" },
    /* 8. Robot */
    { 8u, 1u, 21u, "ROBOT", "REFINED TASTE", "HIGHER TIER WEAPONS",
      "GUSTO REFINADO", "ARMAS DE MAYOR NIVEL", "scripts/scrDecideWep/scrDecideWep.gml:20" },
    { 8u, 2u, 22u, "ROBOT", "REGURGITATE", "EATING WEAPONS CAN DROP CHESTS",
      "REGURGITAR", "COMER ARMAS SUELTA COFRES", "scripts/scrPowers/scrPowers.gml:640" },
    /* 9. Chicken */
    { 9u, 1u, 24u, "CHICKEN", "HARDER TO KILL", "KILLS EXTEND HEADLESS TIME",
      "DURO DE MATAR", "BAJAS DAN +2S SIN CABEZA", "objects/Player/Step_0.gml:510" },
    { 9u, 2u, 25u, "CHICKEN", "DETERMINATION", "THROWN WEAPONS RETURN",
      "DETERMINACION", "ARMAS LANZADAS VUELVEN", "scripts/scrPowers/scrPowers.gml:227" },
    /* 10. Rebel */
    { 10u, 1u, 27u, "REBEL", "PERSONAL GUARD", "START LEVELS WITH 2 ALLIES",
      "GUARDIA PERSONAL", "INICIAS NIVEL CON 2 ALIADOS", "objects/GenCont/Destroy_0.gml:36" },
    { 10u, 2u, 28u, "REBEL", "RIOT", "SPAWN DOUBLE ALLIES",
      "MOTIN", "INVOCAS DOBLE DE ALIADOS", "scripts/scrPowers/scrPowers.gml:269" },
    /* 11. Horror */
    { 11u, 1u, 30u, "HORROR", "STALKER", "ENEMIES EXPLODE IN RADIATION",
      "ACECHADOR", "ENEMIGOS EXPLOTAN EN RADS", "scripts/scrRadDrop/scrRadDrop.gml:47" },
    { 11u, 2u, 31u, "HORROR", "ANOMALY", "PORTALS APPEAR EARLIER",
      "ANOMALIA", "PORTALES ABREN ANTES", "objects/GameCont/Step_0.gml:81" },
    { 11u, 3u, 32u, "HORROR", "MELTDOWN", "DOUBLE RAD CAPACITY",
      "FUSION NUCLEAR", "DOBLE CAPACIDAD DE RADS", "objects/GameCont/Step_0.gml:46" },
    /* 12. Rogue */
    { 12u, 1u, 33u, "ROGUE", "SUPER PORTAL STRIKE", "DOUBLE PORTAL STRIKE CAPACITY",
      "SUPER PORTAL STRIKE", "DOBLE CAPACIDAD PORTAL STRIKE", "objects/RogueAmmo/Collision_Player.gml:7" },
    { 12u, 2u, 34u, "ROGUE", "SUPER BLAST ARMOR", "BIGGER BLAST ARMOR",
      "SUPER BLAST ARMOR", "BLAST ARMOR MAS POTENTE", "scripts/scrPlayerProcTakeDamage/scrPlayerProcTakeDamage.gml:39" },
    /* 14. Skeleton, 15. Frog */
    { 14u, 1u, 39u, "SKELETON", "REDEMPTION", "BACK IN THE FLESH",
      "REDEMPTION", "DE VUELTA A LA CARNE", "scripts/scrUltras/scrUltras.gml:295" },
    { 14u, 2u, 40u, "SKELETON", "DAMNATION", "FAST RECHARGE AFTER USING BLOOD GAMBLE",
      "DAMNATION", "RECARGA RAPIDA TRAS BLOOD GAMBLE", "scripts/scrPowers/scrPowers.gml:392" },
    { 15u, 1u, 42u, "FROG", "DISTANCE", "RADIATION CREATES TOXIC GAS",
      "DISTANCE", "LA RADIACION CREA GAS TOXICO", "objects/Rad/Create_0.gml:14" },
    { 15u, 2u, 43u, "FROG", "INTIMACY", "CONTINUOUSLY SPREAD TOXIC GAS",
      "INTIMACY", "EXPULSA GAS TOXICO SIN PARAR", "objects/Player/Step_0.gml:641" }
};

/* Race.CoopUltra = 0 (scrRaces.gml:3). Names and texts are the shipped lang.csv ones ("Races,0:Ultra:N"):
   icon 1 reads BLOOD BOND and icon 2 GUN BOND, although scrUltras.gml names them the other way round. */
const NtUltraData nt_coop_ultras[2] = {
    { 0u, 1u, 0u, "CO-OP", "BLOOD BOND", "HP PICKUPS ARE SHARED",
      "VINCULO DE SANGRE", "LAS RECOMP. DE PS SE COMPARTEN", "lang.csv:Races,0:Ultra:1; AmmoPickup/HPPickup Collision_Player.gml" },
    { 0u, 2u, 1u, "CO-OP", "GUN BOND", "AMMO PICKUPS ARE SHARED",
      "VINCULO DE PISTOLA", "LAS RECOMP. DE MUN. SE COMPARTEN", "lang.csv:Races,0:Ultra:2; scrPlayerCountBlood.gml" }
};

const NtUltraData *nt_ultra_find(uint8_t race_id, uint8_t ultra_num)
{
    size_t i;
    if (race_id == 0u) return ultra_num >= 1u && ultra_num <= 2u ? &nt_coop_ultras[ultra_num - 1u] : 0;
    for (i = 0u; i < NT_ULTRA_COUNT; ++i) {
        if (nt_ultra_data[i].race_id == race_id && nt_ultra_data[i].ultra_num == ultra_num)
            return &nt_ultra_data[i];
    }
    return 0;
}

uint8_t nt_ultra_count_for_race(uint8_t race_id)
{
    uint8_t count = 0u;
    size_t i;
    if (race_id == 0u) return 2u;
    for (i = 0u; i < NT_ULTRA_COUNT; ++i) {
        if (nt_ultra_data[i].race_id == race_id) ++count;
    }
    return count;
}
