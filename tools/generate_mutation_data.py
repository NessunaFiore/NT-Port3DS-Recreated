#!/usr/bin/env python3
"""
Generates data/nt_mutation_data.h and data/nt_mutation_data.c from
../nt-recreated-public/scripts/scrSkills/scrSkills.gml for Hito 7.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GML = ROOT.parent / "nt-recreated-public"
OUT_H = ROOT / "data" / "nt_mutation_data.h"
OUT_C = ROOT / "data" / "nt_mutation_data.c"

WEAPON_MUTS = {13, 14, 15, 16, 17, 21} # scrSkills.gml:157-165

ES_TRANSLATIONS = {
    1:  ("PIEL DE RINOCERONTE", "+4 @rHP@s MAXIMO"),
    2:  ("PIES EXTRA", "MAS VELOCIDAD, SIN HIELO NI REDES"),
    3:  ("HAMBRE DE PLUTONIO", "ATRAE @gRADS@s Y PICKUPS DE LEJOS"),
    4:  ("PATA DE CONEJO", "MAS DROPS DE @yMUNICION@s Y @rHP"),
    5:  ("TRONO TRASERO", "MEJORA HABILIDAD (TODO HITO 8)"),
    6:  ("DISPARO SUERTUDO", "ALGUNAS BAJAS DAN @yMUNICION"),
    7:  ("SED DE SANGRE", "ALGUNAS BAJAS CURAN +1 @rHP"),
    8:  ("TRIPAS GAMMA", "DANA @wENEMIGOS@s AL TOCARLOS"),
    9:  ("SEGUNDO ESTOMAGO", "MAS @rHP@s DE BOTIQUINES"),
    10: ("MUSCULO DORSAL", "MAYOR MAXIMO DE @yMUNICION"),
    11: ("CARA ATERRADORA", "@wENEMIGOS@s CON -20% @rHP"),
    12: ("EUFORIA", "BALAS @wENEMIGAS@s MAS LENTAS"),
    13: ("BRAZOS LARGOS", "MAYOR ALCANCE @wMELEE"),
    14: ("VENAS HIRVIENDO", "INMUNE A FUEGO/EXPLO CON <=4 @rHP"),
    15: ("HOMBROS ESCOPETA", "@wCARTUCHOS@s REBOTAN MAS LEJOS"),
    16: ("GLANDULA RECICLAJE", "@wBALAS@s IMPACTADAS VUELVEN @yMUNICION"),
    17: ("CEREBRO LASER", "ARMAS DE @wENERGIA@s HACEN MAS DANO"),
    18: ("ULTIMO DESEO", "@rHP@s AL MAXIMO Y @yMUNICION@s EXTRA"),
    19: ("OJOS DE AGUILA", "MEJOR PRECISION EN TODAS LAS ARMAS"),
    20: ("MUNECAS IMPACTO", "CADAVERES VUELAN Y GOLPEAN"),
    21: ("MEDULA DE VIROTE", "@wVIROTES@s TELEDIRIGIDOS"),
    22: ("ESTRES", "DISPARAS MAS RAPIDO CON MENOS @rHP"),
    23: ("DEDOS GATILLO", "BAJAS REDUCEN RECARGA"),
    24: ("DIENTES AFILADOS", "DANO RECIBIDO DANA @wENEMIGOS"),
    25: ("PACIENCIA", "@gMUTA@s EN EL SIGUIENTE NIVEL"),
    26: ("CABEZA MARTILLO", "ROMPE MUROS AL EMPUJARLOS"),
    27: ("ESPIRITU FUERTE", "EVITA MORIR UNA VEZ POR NIVEL"),
    28: ("MENTE ABIERTA", "APARECEN @wCOFRES@s EXTRA"),
    29: ("CORAZON PESADO", "MUCHOS MAS DROPS DE @wARMAS"),
}

def clean_gml_text(s: str) -> str:
    s = s.replace("#", " ")
    return " ".join(s.split())

def c_str(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'

def main():
    macros_txt = (GML / "scripts/macros_general/macros_general.gml").read_text(encoding="utf-8", errors="replace")
    skills_txt = (GML / "scripts/scrSkills/scrSkills.gml").read_text(encoding="utf-8", errors="replace")
    id_to_mac = {}
    for m in re.finditer(r"#macro\s+(mut_\w+)\s+(\d+)", macros_txt):
        id_to_mac[int(m.group(2))] = m.group(1)
    names, texts = {}, {}
    for m in re.finditer(r'skill_name\[(\d+)\]\s*=\s*"([^"]*)"', skills_txt):
        names[int(m.group(1))] = m.group(2)
    for m in re.finditer(r'skill_text\[(\d+)\]\s*=\s*"([^"]*)"', skills_txt):
        texts[int(m.group(1))] = clean_gml_text(m.group(2))

    rows = []
    for mid in range(1, 30):
        sym = id_to_mac.get(mid, f"mut_{mid}")
        en_name = names.get(mid, sym.upper())
        en_desc = texts.get(mid, "")
        es_name, es_desc = ES_TRANSLATIONS[mid]
        is_wep = mid in WEAPON_MUTS
        in_hito7 = (mid != 5) # mut_throne_butt is TODO(source) Hito 8
        rows.append((mid, sym, en_name, en_desc, es_name, es_desc, is_wep, in_hito7))

    h_text = """#ifndef NT_MUTATION_DATA_H
#define NT_MUTATION_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_MUTATION_COUNT 29u
#define NT_MUT_RHINO_SKIN 1u
#define NT_MUT_EXTRA_FEET 2u
#define NT_MUT_PLUTONIUM_HUNGER 3u
#define NT_MUT_RABBIT_PAW 4u
#define NT_MUT_THRONE_BUTT 5u
#define NT_MUT_LUCKY_SHOT 6u
#define NT_MUT_BLOODLUST 7u
#define NT_MUT_GAMMA_GUTS 8u
#define NT_MUT_SECOND_STOMACH 9u
#define NT_MUT_BACK_MUSCLE 10u
#define NT_MUT_SCARIER_FACE 11u
#define NT_MUT_EUPHORIA 12u
#define NT_MUT_LONG_ARMS 13u
#define NT_MUT_BOILING_VEINS 14u
#define NT_MUT_SHOTGUN_SHOULDERS 15u
#define NT_MUT_RECYCLE_GLAND 16u
#define NT_MUT_LASER_BRAIN 17u
#define NT_MUT_LAST_WISH 18u
#define NT_MUT_EAGLE_EYES 19u
#define NT_MUT_IMPACT_WRISTS 20u
#define NT_MUT_BOLT_MARROW 21u
#define NT_MUT_STRESS 22u
#define NT_MUT_TRIGGER_FINGERS 23u
#define NT_MUT_SHARP_TEETH 24u
#define NT_MUT_PATIENCE 25u
#define NT_MUT_HAMMERHEAD 26u
#define NT_MUT_STRONG_SPIRIT 27u
#define NT_MUT_OPEN_MIND 28u
#define NT_MUT_HEAVY_HEART 29u

typedef struct NtMutationData {
    uint8_t id;
    const char *symbol;
    const char *name_en;
    const char *desc_en;
    const char *name_es;
    const char *desc_es;
    bool is_weapon_mutation;
    bool in_hito7_scope;
    const char *source_ref;
} NtMutationData;

extern const NtMutationData nt_mutation_data[NT_MUTATION_COUNT];
const NtMutationData *nt_mutation_by_id(uint8_t id);
#endif
"""
    c_lines = [
        '#include "nt_mutation_data.h"',
        "/* Auto-generated from scripts/scrSkills/scrSkills.gml by tools/generate_mutation_data.py (Hito 7). */",
        "const NtMutationData nt_mutation_data[NT_MUTATION_COUNT] = {",
    ]
    for mid, sym, en_n, en_d, es_n, es_d, is_wep, in_h7 in rows:
        c_lines.append(
            f" {{{mid}u, {c_str(sym)}, {c_str(en_n)}, {c_str(en_d)}, {c_str(es_n)}, {c_str(es_d)}, "
            f"{'true' if is_wep else 'false'}, {'true' if in_h7 else 'false'}, "
            f'"scripts/scrSkills/scrSkills.gml:1-155"}},'
        )
    c_lines.extend([
        "};",
        "const NtMutationData *nt_mutation_by_id(uint8_t id) {",
        " if (id == 0u || id > NT_MUTATION_COUNT) return 0;",
        " return &nt_mutation_data[id - 1u];",
        "}",
        "",
    ])
    OUT_H.write_text(h_text, encoding="utf-8", newline="\n")
    OUT_C.write_text("\n".join(c_lines), encoding="utf-8", newline="\n")
    print(f"Generated {OUT_H.name} and {OUT_C.name}: {len(rows)} normal mutations.")

if __name__ == "__main__":
    main()
