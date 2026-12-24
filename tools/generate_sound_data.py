#!/usr/bin/env python3
"""Generate data/nt_sound_data.{h,c} from the GML project (ids, weapon/enemy sounds)."""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GML = ROOT / "ref"

# snd_play* script -> NtSfxMode
MODES = {
    "snd_play": "NT_SFX_PLAY",
    "snd_play_gun": "NT_SFX_GUN",
    "snd_play_gun_big": "NT_SFX_GUN_BIG",
    "snd_play_gun_small": "NT_SFX_GUN_SMALL",
    "snd_play_hit": "NT_SFX_HIT",
    "snd_play_hit_big": "NT_SFX_HIT_BIG",
    "snd_play_pitch": "NT_SFX_PITCH",
    "snd_play_pitchvol": "NT_SFX_PITCH",
}


def read(path):
    return path.read_text(encoding="utf-8", errors="replace")


def yy_field(text, key, default):
    m = re.search(r'"%s"\s*:\s*([-0-9.]+)' % key, text)
    return float(m.group(1)) if m else default


def sounds():
    out = []
    for folder in sorted((GML / "sounds").iterdir()):
        yy = folder / (folder.name + ".yy")
        if not folder.is_dir() or not yy.exists():
            continue
        text = read(yy)
        out.append((folder.name, yy_field(text, "volume", 1.0), yy_field(text, "duration", 0.0)))
    return out


# Grouped scrFire cases that pick the sound with `if _wep == ...` (scrFire.gml:127-150,706,844).
OVERRIDES = {
    "wep_shotgun": [("sndShotgun", "snd_play")],
    "wep_auto_shotgun": [("sndShotgun", "snd_play")],
    "wep_golden_shotgun": [("sndGoldShotgun", "snd_play")],
    "wep_double_shotgun": [("sndDoubleShotgun", "snd_play")],
    "wep_sawed_off_shotgun": [("sndSawedOffShotgun", "snd_play")],
    "wep_guitar": [("sndGuitar", "snd_play_gun")],
    "wep_electric_guitar": [("sndElectricGuitar", "snd_play_gun")],
}


def split_first_arg(text, start):
    """First argument of a call whose '(' is at text[start - 1]; handles multi-line ternaries."""
    depth = 0
    for i in range(start, len(text)):
        c = text[i]
        if c == "(":
            depth += 1
        elif c == ")":
            if depth == 0:
                return text[start:i]
            depth -= 1
        elif c == "," and depth == 0:
            return text[start:i]
    return text[start:]


def pick_variant(expr, golden, known):
    names = [n for n in re.findall(r"\bsnd[A-Z0-9]\w*", expr) if n in known and not n.startswith("sndOasis")]
    if not names:
        return None
    gold = [n for n in names if n.startswith("sndGold")]
    pool = (gold if golden else [n for n in names if n not in gold]) or names
    # Laser Brain "...Upg" variants are chosen at runtime.
    base = [n for n in pool if not n.endswith("Upg")]
    return (base or pool)[-1] if "?" in expr else pool[0]


def weapon_calls(symbol, block, known):
    if symbol in OVERRIDES:
        return OVERRIDES[symbol]
    golden = "golden" in symbol
    burst = re.search(r"\b(\w*Burst)\b", block)
    if burst:
        shot = GML / "objects" / burst.group(1) / "Other_11.gml"
        if shot.exists():
            block = block + "\n" + read(shot)
    calls = []
    for call in re.finditer(r"\b(snd_play\w*)\s*\(", block):
        func = call.group(1)
        if func not in MODES:
            continue
        line = block[block.rfind("\n", 0, call.start()) + 1:call.start()]
        if "_wep == wep_heavy_machinegun" in line and symbol != "wep_heavy_machinegun":
            continue
        name = pick_variant(split_first_arg(block, call.end()), golden, known)
        if name and (name, func) not in calls:
            calls.append((name, func))
    return calls[:3]


# scr_weapon_post(dir, camshift, screenshake); grouped shotguns from scrFire.gml:129-150.
KICK_OVERRIDES = {
    "wep_shotgun": (12, 1), "wep_golden_shotgun": (12, 1), "wep_auto_shotgun": (12, 1),
    "wep_double_shotgun": (15, 8), "wep_sawed_off_shotgun": (18, 10),
}


def weapon_kick(symbol, block):
    if symbol in KICK_OVERRIDES:
        return KICK_OVERRIDES[symbol]
    burst = re.search(r"\b(\w*Burst)\b", block)
    if burst:
        shot = GML / "objects" / burst.group(1) / "Other_11.gml"
        if shot.exists():
            block = block + "\n" + read(shot)
    m = re.search(r"scr_weapon_post\(\s*[\w.]+\s*,\s*(-?\d+)\s*,\s*(-?\d+)", block)
    return (int(m.group(1)), int(m.group(2))) if m else (0, 0)


def weapon_rows(known):
    macros = {m.group(1): int(m.group(2)) for m in re.finditer(
        r"#macro\s+(wep_\w+)\s+(\d+)", read(GML / "scripts/macros_general/macros_general.gml"))}
    weps = read(GML / "scripts/scrWeapons/scrWeapons.gml")
    swap = {int(m.group(1)): m.group(2) for m in re.finditer(r"wep_swap\[(\d+)\]\s*=\s*(snd\w+)", weps)}
    fire = read(GML / "scripts/scrFire/scrFire.gml")
    blocks = {}
    labels = []
    body = []
    for line in fire.splitlines():
        m = re.match(r"\s*case\s+(wep_\w+)\s*:", line)
        if m:
            if body:
                labels, body = [], []
            labels.append(m.group(1))
            continue
        if labels:
            body.append(line)
            if re.match(r"\s*break\b", line):
                for label in labels:
                    blocks[label] = "\n".join(body)
                labels, body = [], []
    data = read(ROOT / "data/nt_weapon_data.c")
    rows = []
    seen = set()
    for m in re.finditer(r'\{(\d+)u,\s*"(wep_\w+)"', data):
        wid, symbol = int(m.group(1)), m.group(2)
        if symbol in seen:
            continue
        seen.add(symbol)
        calls = weapon_calls(symbol, blocks.get(symbol, ""), known)
        swap_name = swap.get(macros.get(symbol, -1), "")
        rows.append((wid, symbol, calls[:3], swap_name if swap_name in known else "",
                     weapon_kick(symbol, blocks.get(symbol, ""))))
    return rows


def object_sounds(name, known, depth=0):
    result = {}
    folder = GML / "objects" / name
    create = folder / "Create_0.gml"
    if create.exists():
        text = read(create)
        for key in ("snd_hurt", "snd_dead", "snd_mele"):
            m = re.search(r"^[ \t]*%s\s*=\s*(snd\w+)" % key, text, re.M)
            if m and m.group(1) in known:
                result[key] = m.group(1)
    yy = folder / (name + ".yy")
    if depth < 4 and yy.exists() and len(result) < 3:
        m = re.search(r'"parentObjectId"\s*:\s*\{\s*"name"\s*:\s*"(\w+)"', read(yy))
        if m:
            for key, value in object_sounds(m.group(1), known, depth + 1).items():
                result.setdefault(key, value)
    return result


def main():
    table = sounds()
    known = {name for name, _, _ in table}
    ident = lambda n: "NT_SND_" + n if n else "NT_SND_NONE"
    weapons = weapon_rows(known)
    enemies = []
    for folder in sorted((GML / "objects").iterdir()):
        if folder.is_dir():
            s = object_sounds(folder.name, known)
            if "snd_hurt" in s or "snd_dead" in s:
                enemies.append((folder.name, s))
    enemies.sort(key=lambda e: e[0])

    header = ["/* Generated by tools/generate_sound_data.py from nt-recreated-public. Do not edit. */",
              "#ifndef NT_SOUND_DATA_H", "#define NT_SOUND_DATA_H", "#include <stdint.h>", "",
              "typedef enum NtSoundId {", "    NT_SND_NONE = 0,"]
    header += ["    NT_SND_%s," % name for name, _, _ in table]
    header += ["    NT_SND_COUNT", "} NtSoundId;", "",
               "typedef struct NtSoundInfo { const char *name; float volume; float seconds; } NtSoundInfo;",
               "typedef struct NtWeaponSound { uint16_t weapon_id; uint16_t swap; uint16_t sound[3]; uint8_t mode[3]; int8_t shift, shake; } NtWeaponSound;",
               "typedef struct NtObjectSound { const char *object; uint16_t hurt, dead, melee; } NtObjectSound;", "",
               "extern const NtSoundInfo nt_sound_info[NT_SND_COUNT];",
               "const NtWeaponSound *nt_weapon_sound(uint16_t weapon_id);",
               "const NtObjectSound *nt_object_sound(const char *object);", "#endif", ""]

    code = ["/* Generated by tools/generate_sound_data.py from nt-recreated-public. Do not edit. */",
            '#include "nt_sound_data.h"', '#include "nt_audio.h"', "#include <stddef.h>", "#include <string.h>", "",
            "const NtSoundInfo nt_sound_info[NT_SND_COUNT] = {", '    {"", 0.0f, 0.0f},']
    code += ['    {"%s", %.4ff, %.4ff},' % (n, v, d) for n, v, d in table]
    code += ["};", "", "static const NtWeaponSound weapon_sounds[] = {"]
    for wid, symbol, calls, swap, kick in weapons:
        snd = [ident(c[0]) for c in calls] + ["NT_SND_NONE"] * (3 - len(calls))
        mode = [MODES[c[1]] for c in calls] + ["NT_SFX_PLAY"] * (3 - len(calls))
        code.append("    {%du, %s, {%s}, {%s}, %d, %d}, /* %s */" % (
            wid, ident(swap), ", ".join(snd), ", ".join(mode), kick[0], kick[1], symbol))
    code += ["};", "", "/* Sorted by strcmp order for bsearch. */", "static const NtObjectSound object_sounds[] = {"]
    for name, s in enemies:
        code.append('    {"%s", %s, %s, %s},' % (name, ident(s.get("snd_hurt")), ident(s.get("snd_dead")), ident(s.get("snd_mele"))))
    code += ["};", "",
             "const NtWeaponSound *nt_weapon_sound(uint16_t weapon_id)", "{",
             "    size_t i;",
             "    for (i = 0u; i < sizeof(weapon_sounds) / sizeof(weapon_sounds[0]); ++i)",
             "        if (weapon_sounds[i].weapon_id == weapon_id) return &weapon_sounds[i];",
             "    return NULL;", "}", "",
             "const NtObjectSound *nt_object_sound(const char *object)", "{",
             "    size_t lo = 0u, hi = sizeof(object_sounds) / sizeof(object_sounds[0]);",
             "    if (!object) return NULL;",
             "    while (lo < hi) {",
             "        const size_t mid = lo + (hi - lo) / 2u;",
             "        const int cmp = strcmp(object, object_sounds[mid].object);",
             "        if (cmp == 0) return &object_sounds[mid];",
             "        if (cmp < 0) hi = mid; else lo = mid + 1u;",
             "    }",
             "    return NULL;", "}", ""]
    (ROOT / "data/nt_sound_data.h").write_text("\n".join(header), encoding="utf-8", newline="\n")
    (ROOT / "data/nt_sound_data.c").write_text("\n".join(code), encoding="utf-8", newline="\n")
    silent = [s for _, s, c, _, _ in weapons if not c]
    print("sounds=%d weapons=%d objects=%d silent_weapons=%d" % (len(table), len(weapons), len(enemies), len(silent)))
    print(" ".join(silent))
    print(json.dumps({s: [c[0] for c in calls] for _, s, calls, _, _ in weapons[:8]}))


if __name__ == "__main__":
    main()
