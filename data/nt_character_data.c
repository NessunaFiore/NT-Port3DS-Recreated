#include "nt_character_data.h"
const NtPlayableCharacter nt_playable_characters[] = {
 {1u, "Fish", "FISH", "GETS MORE AMMO", "CAN ROLL", 0u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:203,254,280"},
 {2u, "Crystal", "CRYSTAL", "MORE MAX HP", "CAN SHIELD", 2u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:204,255,281"},
 {3u, "Eyes", "EYES", "SEES IN THE DARK", "TELEKINESIS", 4u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:205,256,282"},
 {4u, "Melting", "MELTING", "LESS MAX HP / MORE RADS", "EXPLODE CORPSES", 6u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:206,257,283"},
 {5u, "Plant", "PLANT", "IS FASTER", "SNARE ENEMIES", 8u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:207,258,284"},
 {6u, "Venuz", "Y.V.", "HIGHER RATE OF FIRE", "POP POP", 10u, 19u, 48u, "scripts/scrRaces/scrRaces.gml:208,259,285"},
 {7u, "Steroids", "STEROIDS", "INACCURATE / AUTOMATIC WEAPONS", "DUAL WIELDING", 12u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:209,260,286"},
 {8u, "Robot", "ROBOT", "FINDS BETTER TECH", "CAN EAT WEAPONS", 14u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:210,261,287"},
 {9u, "Chicken", "CHICKEN", "HARD TO KILL", "CAN THROW WEAPONS", 16u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:211,262,288"},
 {10u, "Rebel", "REBEL", "PORTALS HEAL", "CAN SPAWN ALLIES", 18u, 7u, 18u, "scripts/scrRaces/scrRaces.gml:212,263,289"},
 {11u, "Horror", "HORROR", "EXTRA MUTATION CHOICE", "RADIATION BEAM", 20u, 7u, 18u, "scripts/scrRaces/scrRaces.gml:213,264,290"},
 {12u, "Rogue", "ROGUE", "BLAST ARMOR, HEAT", "PORTAL STRIKE", 22u, 6u, 15u, "scripts/scrRaces/scrRaces.gml:214,265,291"},
};
const size_t nt_playable_character_count = sizeof(nt_playable_characters) / sizeof(nt_playable_characters[0]);
const NtPlayableCharacter *nt_playable_character_by_id(uint8_t race_id) {
    size_t i;
    for (i = 0; i < nt_playable_character_count; ++i)
        if (nt_playable_characters[i].race_id == race_id) return &nt_playable_characters[i];
    return &nt_playable_characters[0];
}
