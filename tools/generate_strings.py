#!/usr/bin/env python3
"""Writes data/nt_strings.c/.h: UI texts in the six port languages.

Official translations come from nt-recreated-public/datafiles/lang/lang.csv; texts that
only the port has are written here. Run from the port folder:
    python tools/generate_strings.py
"""
import csv
import re
from pathlib import Path

PORT = Path(__file__).resolve().parent.parent
CSV = PORT / "ref" / "datafiles" / "lang" / "lang.csv"
LANGS = ["en", "es", "fr", "it", "pt", "ru"]  # order of the language setting
COLUMNS = {"en": "Text", "es": "European Spanish", "fr": "French", "it": "Italian",
           "pt": "Brazilian Portuguese", "ru": "Russian"}

# id -> (group, key) of lang.csv, or the six texts for port-only strings
STRINGS = [
    ("PRESS", ["PRESS", "PULSA", "APPUIE", "PREMI", "APERTE", "ЖМИ"]),
    ("PLAY", ("MainMenu", "Play")),
    ("COOP", ("MainMenu", "Coop")),
    ("SETTINGS", ("Options", "Header")),
    ("STATS", ("MainMenu", "Stats")),
    ("QUIT", ("MainMenu", "Quit")),
    ("PAUSED", ("PauseMenu", "Paused")),
    ("PAUSE_MENU", ("PauseMenu", "BackToMenu")),
    ("RETRY", ("GameOver", "Retry")),
    ("RESUME", ("PauseMenu", "Continue")),
    ("AUDIO", ("Options", "AudioOptions")),
    ("VIDEO", ("Options", "VideoOptions")),
    ("GAME", ("Options", "GameOptions")),
    ("CONTROLS", ("Options", "ControlOptions")),
    ("LANGUAGE", ("Options", "LANGUAGE")),
    ("CREDITS", ["CREDITS", "CRÉDITOS", "CRÉDITS", "CREDITI", "CRÉDITOS", "АВТОРЫ"]),
    ("MASTER_VOLUME", ("AudioOptions", "MasterVolume")),
    ("SOUND_VOLUME", ("AudioOptions", "SoundVolume")),
    ("MUSIC_VOLUME", ("AudioOptions", "MusicVolume")),
    ("AMBIENT_VOLUME", ("AudioOptions", "AmbienceVolume")),
    ("SCREENSHAKE", ("VideoOptions", "Screenshake")),
    ("BOSS_INTROS", ("GameOptions", "BossIntros")),
    ("SHOW_TIMER", ("GameOptions", "Timer")),
    ("SHOW_AREA", ("GameOptions", "Area")),
    ("AUTO_PAUSE", ("GameOptions", "AutoPause")),
    ("AUTO_AIM", ["AUTO-AIM", "AUTO-APUNTADO", "VISÉE AUTO", "MIRA AUTOMATICA",
                  "MIRA AUTOMÁTICA", "АВТОПРИЦЕЛ"]),
    ("VIEW_CREDITS", ("GameOptions", "ViewCredits")),
    ("FIRE", ("ControlOptions", "ButtonFire")),
    ("ACTIVE", ("ControlOptions", "ButtonActive")),
    ("SWAP", ("ControlOptions", "ButtonSwap")),
    ("PICK_UP", ("ControlOptions", "ButtonPick")),
    ("YES", ["YES", "SÍ", "OUI", "SÌ", "SIM", "ДА"]),
    ("NO", ["NO", "NO", "NON", "NO", "NÃO", "НЕТ"]),
    ("KILLED_BY", ("GameOver", "KilledBy")),
    ("DID_NOT_REACH", ("GameOver", "Text:0")),
    ("ALMOST_REACHED", ("GameOver", "Text:1")),
    ("STRUGGLE_CONTINUES", ("GameOver", "Text:3")),
    ("SAVE_NOTE", ["DO NOT TURN OFF THE CONSOLE\nWHILE THIS SAVING ICON IS DISPLAYED.",
                   "NO APAGUES LA CONSOLA MIENTRAS\nSE MUESTRE ESTE ICONO DE GUARDADO.",
                   "N'ÉTEIGNEZ PAS LA CONSOLE\nTANT QUE CETTE ICÔNE EST AFFICHÉE.",
                   "NON SPEGNERE LA CONSOLE\nFINCHÉ QUESTA ICONA È VISIBILE.",
                   "NÃO DESLIGUE O CONSOLE\nENQUANTO ESTE ÍCONE APARECER.",
                   "НЕ ВЫКЛЮЧАЙТЕ КОНСОЛЬ,\nПОКА ОТОБРАЖАЕТСЯ ЭТОТ ЗНАЧОК."]),
    ("RANDOM", ("Races", "0:Name")),
    ("CROSSHAIR", ("VideoOptions", "Crosshair")),
    ("SIDE_ART", ("VideoOptions", "SideArt")),
    ("FREEZE_FRAMES", ("VideoOptions", "FreezeFrames")),
    ("NONE", ("VideoOptions", "SideName:0")),
    ("PRESS_KEY", ["PRESS A BUTTON", "ASIGNA TECLA", "APPUIE SUR UN BOUTON", "PREMI UN TASTO",
                   "APERTE UM BOTÃO", "НАЖМИ КНОПКУ"]),
]
STRINGS += [("PASSIVE_%d" % r, ("Races", "%d:Passive" % r)) for r in range(1, 13)]
STRINGS += [("ACTIVE_%d" % r, ("Races", "%d:Active" % r)) for r in range(1, 13)]

PUNCT = {"’": "'", "‘": "'", "“": '"', "”": '"', "…": "...", "—": "-", "–": "-", "\u00a0": " "}


def clean(text: str, one_line: bool) -> str:
    for bad, good in PUNCT.items():
        text = text.replace(bad, good)
    text = text.replace("#", " " if one_line else "\n")
    text = re.sub(r"@\d\([^)]*\)", "", text)
    parts = re.split(r"(@[a-z])", text)
    out = []
    for part in parts:
        if re.fullmatch(r"@[a-z]", part):
            out.append(part if part[1] in "rgywsbp" else "")
        else:
            out.append(part.upper())
    text = re.sub(r" +", " ", "".join(out)).strip()
    return re.sub(r"@[ws]$", "", text)


def c_string(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def main() -> None:
    with CSV.open(encoding="utf-8-sig", newline="") as handle:
        rows = list(csv.reader(handle))
    header = rows[0]
    table = {(row[0], row[1]): row for row in rows[1:] if len(row) > 1}
    values = []
    for name, source in STRINGS:
        one_line = name.startswith(("PASSIVE_", "ACTIVE_"))
        if isinstance(source, list):
            texts = source
        else:
            row = table[source]
            texts = []
            for lang in LANGS:
                column = header.index(COLUMNS[lang])
                text = row[column] if column < len(row) else ""
                texts.append(clean(text or row[header.index("Text")], one_line))
        values.append((name, texts))

    head = ["/* Generated by tools/generate_strings.py; do not edit. */",
            "#ifndef NT_STRINGS_H", "#define NT_STRINGS_H", "",
            "#define NT_STRING_LANGUAGES %du /* %s */" % (len(LANGS), " ".join(LANGS)), "",
            "typedef enum NtStr {"]
    head += ["    NT_STR_%s," % name for name, _ in values]
    head += ["    NT_STR_COUNT", "} NtStr;", "",
             "/* Unknown languages fall back to English. */",
             "const char *nt_str(NtStr id, unsigned language);", "", "#endif", ""]
    body = ["/* Generated by tools/generate_strings.py; do not edit. */",
            '#include "nt_strings.h"', "",
            "static const char *const texts[NT_STR_COUNT][NT_STRING_LANGUAGES] = {"]
    for name, texts in values:
        body.append("    { /* %s */" % name)
        body += ["        %s," % c_string(t) for t in texts]
        body.append("    },")
    body += ["};", "",
             "const char *nt_str(NtStr id, unsigned language)", "{",
             "    if ((unsigned)id >= NT_STR_COUNT) return \"\";",
             "    return texts[id][language < NT_STRING_LANGUAGES ? language : 0u];", "}", ""]
    (PORT / "data" / "nt_strings.h").write_text("\n".join(head), encoding="utf-8", newline="\n")
    (PORT / "data" / "nt_strings.c").write_text("\n".join(body), encoding="utf-8", newline="\n")
    print("%d strings in %d languages" % (len(values), len(LANGS)))
    write_names(header, table)


def write_names(header, table) -> None:
    """Official weapon and mutation names, keyed by the GML ids the port data keeps."""
    def port(data_file: str, pattern: str):
        text = (PORT / "data" / data_file).read_text(encoding="utf-8-sig")
        return re.findall(pattern, text)

    def translated(group: str, key: str, english: str, one_line: bool):
        row = table.get((group, key))
        # Only trust the row when its English is the text the port already shows.
        if not row or (english and clean(row[header.index("Text")], True) != english):
            return None
        out = []
        for lang in LANGS[1:]:
            column = header.index(COLUMNS[lang])
            text = row[column] if column < len(row) else ""
            out.append(clean(text, one_line) if text else "")
        return out

    weapons, mutations, ultras = [], [], []
    for wid, name in port("nt_weapon_data.c", r'\{\s*(\d+)u, "wep_\w+", "([^"]*)"'):
        texts = translated("Weapons", wid + ":Name", name, True)
        if texts and int(wid) not in dict(weapons):
            weapons.append((int(wid), texts))
    for mid, name in port("nt_mutation_data.c", r'\{(\d+)u, "mut_\w+", "([^"]*)"'):
        names = translated("Skills", mid + ":Name", name, True)
        desc = translated("Skills", mid + ":Text", "", False)
        if names and desc:
            mutations.append((int(mid), names, desc))
    for race, num, name in port("nt_ultra_data.c", r'\{ (\d+)u, (\d+)u, \d+u, "[^"]*", "([^"]*)"'):
        names = translated("Races", "%s:Ultra:%s:Name" % (race, num), name, True)
        desc = translated("Races", "%s:Ultra:%s:Text" % (race, num), "", False)
        if names and desc:
            ultras.append((int(race) * 4 + int(num), names, desc))

    crowns = []
    for cid in range(1, 14):  # NtCrownId follows the GML crown ids
        names = translated("Crowns", "%d:Name" % cid, "", True)
        desc = translated("Crowns", "%d:Text" % cid, "", False)
        if names and desc:
            crowns.append((cid, names, desc))

    head = """/* Generated by tools/generate_strings.py; do not edit. */
#ifndef NT_NAMES_H
#define NT_NAMES_H

/* Official names and descriptions for language 1..5 (es fr it pt ru). NULL means
 * there is none (language 0, unknown id): the caller keeps its own text. */
const char *nt_weapon_name(unsigned id, unsigned language);
const char *nt_mutation_text(unsigned id, unsigned language, int description);
const char *nt_ultra_text(unsigned race, unsigned number, unsigned language, int description);
const char *nt_crown_text(unsigned id, unsigned language, int description);

#endif
"""
    body = ["/* Generated by tools/generate_strings.py; do not edit. */",
            '#include "nt_names.h"', "#include <stddef.h>", "",
            "typedef struct Name { unsigned short id; const char *name[5]; } Name;",
            "typedef struct Card { unsigned short id; const char *name[5]; const char *desc[5]; } Card;", ""]
    quoted = lambda texts: "{%s}" % ", ".join(c_string(t) if t else "NULL" for t in texts)
    body.append("static const Name weapons[] = {")
    body += ["    {%du, %s}," % (i, quoted(n)) for i, n in weapons]
    body.append("};")
    for label, rows in (("mutations", mutations), ("ultras", ultras), ("crowns", crowns)):
        body.append("static const Card %s[] = {" % label)
        body += ["    {%du, %s,\n        %s}," % (i, quoted(n), quoted(d)) for i, n, d in rows]
        body.append("};")
    body.append("""
const char *nt_weapon_name(unsigned id, unsigned language)
{
    size_t i;
    if (language < 1u || language > 5u) return NULL;
    for (i = 0u; i < sizeof(weapons) / sizeof(weapons[0]); ++i)
        if (weapons[i].id == id) return weapons[i].name[language - 1u];
    return NULL;
}

static const char *card(const Card *cards, size_t count, unsigned id, unsigned language,
    int description)
{
    size_t i;
    if (language < 1u || language > 5u) return NULL;
    for (i = 0u; i < count; ++i)
        if (cards[i].id == id)
            return description ? cards[i].desc[language - 1u] : cards[i].name[language - 1u];
    return NULL;
}

const char *nt_mutation_text(unsigned id, unsigned language, int description)
{
    return card(mutations, sizeof(mutations) / sizeof(mutations[0]), id, language, description);
}

const char *nt_ultra_text(unsigned race, unsigned number, unsigned language, int description)
{
    return card(ultras, sizeof(ultras) / sizeof(ultras[0]), race * 4u + number, language,
        description);
}

const char *nt_crown_text(unsigned id, unsigned language, int description)
{
    return card(crowns, sizeof(crowns) / sizeof(crowns[0]), id, language, description);
}
""")
    (PORT / "data" / "nt_names.h").write_text(head, encoding="utf-8", newline="\n")
    (PORT / "data" / "nt_names.c").write_text("\n".join(body), encoding="utf-8", newline="\n")
    print("%d weapons, %d mutations, %d ultras" % (len(weapons), len(mutations), len(ultras)))


if __name__ == "__main__":
    main()
