#!/usr/bin/env python3
"""
Generates data/nt_character_data.h and data/nt_character_data.c directly from
../nt-recreated-public/ (scrPlayerCreate.gml, scrRaces.gml, macros_general.gml)
for Hito 8 (Habilidades de personajes, estadisticas y armas iniciales).
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GML = ROOT.parent / "nt-recreated-public"
OUT_H = ROOT / "data" / "nt_character_data.h"
OUT_C = ROOT / "data" / "nt_character_data.c"

CHARACTERS = [
    (1,  "Fish",     "FISH",     0,  6, 15, "RODAR",        "ROLL",          False, "scripts/scrRaces/scrRaces.gml:203,228,254,280; scripts/scrPlayerCreate/scrPlayerCreate.gml:42-44"),
    (2,  "Crystal",  "CRYSTAL",  2,  6, 15, "ESCUDO",       "SHIELD",        True,  "scripts/scrRaces/scrRaces.gml:204,229,255,281; scripts/scrPlayerCreate/scrPlayerCreate.gml:78"),
    (3,  "Eyes",     "EYES",     4,  6, 15, "TELEQUINESIS", "TELEKINESIS",   True,  "scripts/scrRaces/scrRaces.gml:205,230,256,282; scripts/scrPlayerCreate/scrPlayerCreate.gml:42-44"),
    (4,  "Melting",  "MELTING",  6,  6, 15, "EXPLOTAR",     "CORPSE EXPLO",  False, "scripts/scrRaces/scrRaces.gml:206,231,257,283; scripts/scrPlayerCreate/scrPlayerCreate.gml:80"),
    (5,  "Plant",    "PLANT",    8,  6, 15, "TRAMPA",       "SNARE",         False, "scripts/scrRaces/scrRaces.gml:207,232,258,284; scripts/scrPlayerCreate/scrPlayerCreate.gml:82"),
    (6,  "Venuz",    "Y.V.",     10, 19, 48, "POP POP",     "POP POP",       False, "scripts/scrRaces/scrRaces.gml:208,233,259,285; objects/Player/Step_0.gml:472-473"),
    (7,  "Steroids", "STEROIDS", 12, 6, 15, "DOBLE ARMA",   "DUAL WIELD",    True,  "scripts/scrRaces/scrRaces.gml:209,234,260,286; scripts/scrPlayerCreate/scrPlayerCreate.gml:84-90"),
    (8,  "Robot",    "ROBOT",    14, 6, 15, "COMER ARMA",   "EAT WEAPON",    False, "scripts/scrRaces/scrRaces.gml:210,235,261,287; scripts/scrPowers/scrPowers.gml:174-217"),
    (9,  "Chicken",  "CHICKEN",  16, 6, 15, "LANZAR ARMA",  "THROW WEAPON",  False, "scripts/scrRaces/scrRaces.gml:211,236,262,288; objects/Player/Step_0.gml:205-286"),
    (10, "Rebel",    "REBEL",    18, 7, 18, "ALIADO",       "SPAWN ALLY",    False, "scripts/scrRaces/scrRaces.gml:212,237,263,289; objects/Player/Other_4.gml:54-55"),
    (11, "Horror",   "HORROR",   20, 7, 18, "RAYO RAD",     "RAD BEAM",      True,  "scripts/scrRaces/scrRaces.gml:213,238,264,290; objects/LevCont/Create_0.gml:71-75"),
    (12, "Rogue",    "ROGUE",    22, 6, 15, "ATAQUE PORTAL","PORTAL STRIKE", True,  "scripts/scrRaces/scrRaces.gml:214,239,265,291; objects/PortalStrike/Create_0.gml:1-18"),
]


def c_str(s: str) -> str:
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def clean_gml_text(s: str) -> str:
    s = re.sub(r"@\([a-zA-Z]\)|@[a-zA-Z]", "", s)
    return s.replace("#", " / ").strip()


def parse_macros():
    path = GML / "scripts/macros_general/macros_general.gml"
    res = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(r"^\s*#macro\s+(wep_\w+)\s+(\d+)", line)
        if m:
            res[m.group(1)] = int(m.group(2))
    return res


def parse_scr_races(macros):
    text = (GML / "scripts/scrRaces/scrRaces.gml").read_text(encoding="utf-8", errors="replace")
    swep, passive, active = {}, {}, {}
    lines = text.splitlines()
    for i, line in enumerate(lines, 1):
        m = re.match(r"^\s*case\s+Race\.(\w+)\s*:\s*return\s+(.+?)\s*$", line)
        if not m:
            continue
        race, val = m.group(1), m.group(2).strip()
        if 225 <= i <= 245 and val.startswith("wep_"):
            swep[race] = macros[val]
        elif 250 <= i <= 272 and val.startswith('"'):
            passive[race] = clean_gml_text(val.strip('"'))
        elif 276 <= i <= 298 and val.startswith('"'):
            active[race] = clean_gml_text(val.strip('"'))
    return swep, passive, active


def parse_player_create(macros):
    text = (GML / "scripts/scrPlayerCreate/scrPlayerCreate.gml").read_text(encoding="utf-8", errors="replace")
    base_hp = float(re.search(r"max_hp\s*=\s*([0-9.]+)", text).group(1))
    base_spd = float(re.search(r"maxspeed\s*=\s*([0-9.]+)", text).group(1))
    base_acc = float(re.search(r"accuracy\s*=\s*([0-9.]+)", text).group(1))
    hp_ov = {
        "Crystal": float(re.search(r"race\s*==\s*Race\.Crystal\s+max_hp\s*=\s*([0-9.]+)", text).group(1)),
        "Melting": float(re.search(r"race\s*==\s*Race\.Melting\s+max_hp\s*=\s*([0-9.]+)", text).group(1)),
    }
    spd_ov = {
        "Plant": float(re.search(r"race\s*==\s*Race\.Plant\s+maxspeed\s*=\s*([0-9.]+)", text).group(1)),
    }
    acc_ov = {
        "Steroids": float(re.search(r"Race\.Steroids[\s\S]*?accuracy\s*=\s*([0-9.]+)", text).group(1)),
    }
    bwep_ov = {
        "Steroids": macros["wep_revolver"],
    }
    return base_hp, base_spd, base_acc, hp_ov, spd_ov, acc_ov, bwep_ov


def main():
    macros = parse_macros()
    swep, passive, active = parse_scr_races(macros)
    base_hp, base_spd, base_acc, hp_ov, spd_ov, acc_ov, bwep_ov = parse_player_create(macros)

    rows = []
    for rid, key, name, port_idx, dframes, dticks, act_es, act_en, is_hold, src in CHARACTERS:
        hp = int(hp_ov.get(key, base_hp))
        spd = spd_ov.get(key, base_spd)
        acc = acc_ov.get(key, base_acc)
        rel = 1.2 if key == "Venuz" else 1.0
        wep_id = swep[key]
        bwep_id = bwep_ov.get(key, 0)
        pdesc = passive[key]
        adesc = active[key]
        rows.append(
            f" {{{rid}u, {c_str(key)}, {c_str(name)}, {c_str(pdesc)}, {c_str(adesc)}, "
            f"{c_str(act_es)}, {c_str(act_en)}, {port_idx}u, {dframes}u, {dticks}u, "
            f"{hp}u, {spd:.1f}f, {acc:.1f}f, {rel:.1f}f, {wep_id}u, {bwep_id}u, "
            f"{1 if is_hold else 0}u, {c_str(src)}}}"
        )

    h_text = """#ifndef NT_CHARACTER_DATA_H
#define NT_CHARACTER_DATA_H
#include <stddef.h>
#include <stdint.h>

typedef enum NtRaceId {
    NT_RACE_FISH = 1,
    NT_RACE_CRYSTAL = 2,
    NT_RACE_EYES = 3,
    NT_RACE_MELTING = 4,
    NT_RACE_PLANT = 5,
    NT_RACE_VENUZ = 6,
    NT_RACE_STEROIDS = 7,
    NT_RACE_ROBOT = 8,
    NT_RACE_CHICKEN = 9,
    NT_RACE_REBEL = 10,
    NT_RACE_HORROR = 11,
    NT_RACE_ROGUE = 12
} NtRaceId;

typedef struct NtPlayableCharacter {
    uint8_t race_id;
    const char *key;
    const char *name;
    const char *passive_desc;
    const char *active_desc;
    const char *active_label_es;
    const char *active_label_en;
    uint16_t portrait_index;
    uint16_t dead_frames;
    uint16_t dead_ticks;
    uint8_t max_hp;
    float max_speed;
    float accuracy;
    float reload_scale;
    uint16_t starter_weapon_id;
    uint16_t starter_bwep_id;
    uint8_t ability_is_hold;
    const char *source_ref;
} NtPlayableCharacter;

extern const NtPlayableCharacter nt_playable_characters[];
extern const size_t nt_playable_character_count;
const NtPlayableCharacter *nt_playable_character_by_id(uint8_t race_id);

#endif
"""

    c_text = (
        '#include "nt_character_data.h"\n\n'
        '/* Auto-generated by tools/generate_character_data.py from nt-recreated-public (V99). */\n'
        'const NtPlayableCharacter nt_playable_characters[] = {\n'
        + ",\n".join(rows)
        + "\n};\n"
        'const size_t nt_playable_character_count = sizeof(nt_playable_characters) / sizeof(nt_playable_characters[0]);\n\n'
        'const NtPlayableCharacter *nt_playable_character_by_id(uint8_t race_id)\n{\n'
        '    size_t i;\n'
        '    for (i = 0; i < nt_playable_character_count; ++i)\n'
        '        if (nt_playable_characters[i].race_id == race_id) return &nt_playable_characters[i];\n'
        '    return &nt_playable_characters[0];\n'
        '}\n'
    )

    OUT_H.write_text(h_text, encoding="utf-8")
    OUT_C.write_text(c_text, encoding="utf-8")
    print(f"Generated nt_character_data.h and nt_character_data.c: {len(rows)} playable characters.")


if __name__ == "__main__":
    main()
