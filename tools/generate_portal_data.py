#!/usr/bin/env python3
"""Generate data/nt_portal_data.h and data/nt_portal_data.c from nt-recreated-public GML/.yy."""
from __future__ import annotations

import re
from pathlib import Path

PORT_DIR = Path(__file__).resolve().parents[1]
REPO = PORT_DIR.parent / "nt-recreated-public"
SPRITES = REPO / "sprites"
OUT_H = PORT_DIR / "data/nt_portal_data.h"
OUT_C = PORT_DIR / "data/nt_portal_data.c"


def sprite_info(name: str) -> tuple[int, int, int, int, int]:
    """Return (frames, width, height, xorigin, yorigin) from sprite .yy."""
    if not name:
        return (0, 0, 0, 0, 0)
    yy = SPRITES / name / f"{name}.yy"
    if not yy.is_file():
        return (0, 0, 0, 0, 0)
    txt = yy.read_text(encoding="utf-8-sig")
    w = int(re.search(r'"width"\s*:\s*(\d+)', txt).group(1))
    h = int(re.search(r'"height"\s*:\s*(\d+)', txt).group(1))
    ox = int(re.search(r'"xorigin"\s*:\s*(-?\d+)', txt).group(1))
    oy = int(re.search(r'"yorigin"\s*:\s*(-?\d+)', txt).group(1))
    fr = re.search(r'"frames"\s*:\s*\[(.*?)\]\s*,\s*"gridX"', txt, re.S)
    n = len(re.findall(r'"name"\s*:\s*"([^"]+)"', fr.group(1))) if fr else 0
    return (n, w, h, ox, oy)


PORTALS = [
    {
        "enum": "NT_PORTAL_CLEAR",
        "name": "PortalClear",
        "spr_spawn": "sprPortalClear",
        "spr_idle": "sprPortalClear",
        "spr_disappear": "",
        "anim_speed": 0.0,
        "clear_half": 32.0,
        "shock_half": 0.0,
        "attract_radius": 0.0,
        "lifetime_ticks": 5,
        "destroys_props": False,
        "active_in_normal_run": True,
        "source_ref": "objects/GenCont/Destroy_0.gml:68, objects/PortalClear/Create_0.gml:1, Collision_Wall.gml:4",
        "todo_note": "",
    },
    {
        "enum": "NT_PORTAL_EXIT_NORMAL",
        "name": "Portal",
        "spr_spawn": "sprPortalSpawn",
        "spr_idle": "sprPortal",
        "spr_disappear": "sprPortalDisappear",
        "anim_speed": 0.4,
        "clear_half": 32.0,
        "shock_half": 72.0,
        "attract_radius": 96.0,
        "lifetime_ticks": 0,
        "destroys_props": True,
        "active_in_normal_run": True,
        "source_ref": "objects/Portal/Create_0.gml:1-56, Step_0.gml:9-49, Collision_Player.gml:4-34, Other_7.gml:1-34",
        "todo_note": "",
    },
    {
        "enum": "NT_PORTAL_EXIT_IDPD",
        "name": "PopoPortal",
        "spr_spawn": "sprPortalSpawn",
        "spr_idle": "sprPopoPortal",
        "spr_disappear": "sprPopoPortalDisappear",
        "anim_speed": 0.4,
        "clear_half": 32.0,
        "shock_half": 72.0,
        "attract_radius": 96.0,
        "lifetime_ticks": 0,
        "destroys_props": True,
        "active_in_normal_run": True,
        "source_ref": "objects/Corpse/Alarm_0.gml:26-28, objects/Portal/Other_7.gml:10, Step_0.gml:28",
        "todo_note": "",
    },
    {
        "enum": "NT_PORTAL_EXIT_PROTO",
        "name": "ProtoPortal",
        "spr_spawn": "sprPortalSpawn",
        "spr_idle": "sprProtoPortal",
        "spr_disappear": "sprProtoPortalDisappear",
        "anim_speed": 0.4,
        "clear_half": 32.0,
        "shock_half": 72.0,
        "attract_radius": 96.0,
        "lifetime_ticks": 0,
        "destroys_props": True,
        "active_in_normal_run": False,
        "source_ref": "objects/ProtoStatue/Destroy_0.gml:13-15, objects/CrownPickup/Collision_Player.gml:19",
        "todo_note": "TODO(source): Vault secret route activation deferred to Hito 11",
    },
    {
        "enum": "NT_PORTAL_BIG",
        "name": "BigPortal",
        "spr_spawn": "sprBigPortalSpawn",
        "spr_idle": "sprBigPortal",
        "spr_disappear": "sprBigPortalDisappear",
        "anim_speed": 0.4,
        "clear_half": 48.0,
        "shock_half": 72.0,
        "attract_radius": -1.0,
        "lifetime_ticks": 0,
        "destroys_props": True,
        "active_in_normal_run": False,
        "source_ref": "objects/BigPortal/Step_0.gml:12-62, Other_7.gml:1-25, NothingDeath/Alarm_1.gml:1",
        "todo_note": "TODO(source): Throne/Throne2 boss death trigger deferred to Hito 10",
    },
    {
        "enum": "NT_PORTAL_IDPD_SPAWN",
        "name": "IDPDSpawn",
        "spr_spawn": "sprIDPDPortalCharge",
        "spr_idle": "sprIDPDPortalCharge",
        "spr_disappear": "sprIDPDPortalClose",
        "anim_speed": 0.4,
        "clear_half": 32.0,
        "shock_half": 0.0,
        "attract_radius": 0.0,
        "lifetime_ticks": 40,
        "destroys_props": False,
        "active_in_normal_run": True,
        "source_ref": "objects/IDPDSpawn/Create_0.gml:26-36, Alarm_0.gml:1-3, Alarm_1.gml:1-48",
        "todo_note": "",
    },
    {
        "enum": "NT_PORTAL_VAN_SPAWN",
        "name": "VanSpawn",
        "spr_spawn": "sprVanPortalStart",
        "spr_idle": "sprVanPortalStart",
        "spr_disappear": "sprVanPortalClose",
        "anim_speed": 0.4,
        "clear_half": 64.0,
        "shock_half": 0.0,
        "attract_radius": 0.0,
        "lifetime_ticks": 40,
        "destroys_props": False,
        "active_in_normal_run": False,
        "source_ref": "objects/VanSpawn/Create_0.gml:36-41, Alarm_0.gml:1-3, Alarm_1.gml:1-6",
        "todo_note": "TODO(source): IDPD Van loop entity deferred to Hito 10",
    },
]


def main() -> None:
    h_lines = [
        "#ifndef NT_PORTAL_DATA_H",
        "#define NT_PORTAL_DATA_H",
        "#include <stdbool.h>",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        "/* Auto-generated from nt-recreated-public by tools/generate_portal_data.py (Revisión 3 Etapa C). */",
        "typedef enum NtPortalKind {",
        "    NT_PORTAL_CLEAR = 0,",
        "    NT_PORTAL_EXIT_NORMAL = 1,",
        "    NT_PORTAL_EXIT_IDPD = 2,",
        "    NT_PORTAL_EXIT_PROTO = 3,",
        "    NT_PORTAL_BIG = 4,",
        "    NT_PORTAL_IDPD_SPAWN = 5,",
        "    NT_PORTAL_VAN_SPAWN = 6,",
        "    NT_PORTAL_KIND_COUNT = 7",
        "} NtPortalKind;",
        "",
        "typedef enum NtPortalState {",
        "    NT_PORTAL_STATE_INACTIVE = 0,",
        "    NT_PORTAL_STATE_SPAWNING = 1,",
        "    NT_PORTAL_STATE_IDLE = 2,",
        "    NT_PORTAL_STATE_CLOSING = 3,",
        "    NT_PORTAL_STATE_DISAPPEARING = 4,",
        "    NT_PORTAL_STATE_DONE = 5",
        "} NtPortalState;",
        "",
        "typedef struct NtPortalDef {",
        "    NtPortalKind kind;",
        "    const char *name;",
        "    const char *spr_spawn;",
        "    const char *spr_idle;",
        "    const char *spr_disappear;",
        "    uint8_t spawn_frames;",
        "    uint8_t idle_frames;",
        "    uint8_t disappear_frames;",
        "    float anim_speed;",
        "    float clear_half_extent;  /* PortalClear wall destruction half-size (32.0f = 64x64) */",
        "    float shock_half_extent;  /* PortalShock prop/projectile half-size (72.0f = 144x144) */",
        "    float attract_radius;     /* 96.0f normal, -1.0f global LOS (BigPortal), 0.0f none */",
        "    uint16_t lifetime_ticks;  /* 5 PortalClear, 40 IDPD/Van, 0 event-driven */",
        "    bool destroys_props;",
        "    bool active_in_normal_run;",
        "    const char *source_ref;",
        "    const char *todo_note;",
        "} NtPortalDef;",
        "",
        "extern const NtPortalDef nt_portal_defs[NT_PORTAL_KIND_COUNT];",
        "extern const size_t nt_portal_def_count;",
        "const NtPortalDef *nt_portal_def_get(NtPortalKind kind);",
        "const NtPortalDef *nt_portal_def_find(const char *name);",
        "",
        "#endif",
        "",
    ]

    c_lines = [
        '#include "nt_portal_data.h"',
        "#include <string.h>",
        "",
        "/* Auto-generated from nt-recreated-public by tools/generate_portal_data.py. */",
        "const NtPortalDef nt_portal_defs[NT_PORTAL_KIND_COUNT] = {",
    ]
    for p in PORTALS:
        sf, _, _, _, _ = sprite_info(p["spr_spawn"])
        if_, _, _, _, _ = sprite_info(p["spr_idle"])
        df, _, _, _, _ = sprite_info(p["spr_disappear"])
        c_lines.append(
            f'    {{ {p["enum"]}, "{p["name"]}", "{p["spr_spawn"]}", "{p["spr_idle"]}", "{p["spr_disappear"]}", '
            f'{sf}u, {if_}u, {df}u, {p["anim_speed"]:.1f}f, '
            f'{p["clear_half"]:.1f}f, {p["shock_half"]:.1f}f, {p["attract_radius"]:.1f}f, '
            f'{p["lifetime_ticks"]}u, {"true" if p["destroys_props"] else "false"}, '
            f'{"true" if p["active_in_normal_run"] else "false"}, '
            f'"{p["source_ref"]}", "{p["todo_note"]}" }},'
        )
    c_lines.extend([
        "};",
        "const size_t nt_portal_def_count = sizeof(nt_portal_defs) / sizeof(nt_portal_defs[0]);",
        "",
        "const NtPortalDef *nt_portal_def_get(NtPortalKind kind) {",
        "    if ((unsigned)kind < (unsigned)NT_PORTAL_KIND_COUNT) return &nt_portal_defs[kind];",
        "    return NULL;",
        "}",
        "",
        "const NtPortalDef *nt_portal_def_find(const char *name) {",
        "    size_t i;",
        "    if (!name) return NULL;",
        "    for (i = 0; i < nt_portal_def_count; ++i) {",
        "        if (strcmp(nt_portal_defs[i].name, name) == 0) return &nt_portal_defs[i];",
        "    }",
        "    return NULL;",
        "}",
        "",
    ])
    OUT_H.write_text("\n".join(h_lines), encoding="utf-8", newline="\n")
    OUT_C.write_text("\n".join(c_lines), encoding="utf-8", newline="\n")
    print(f"Generated {OUT_H.name} and {OUT_C.name} ({len(PORTALS)} portal defs).")


if __name__ == "__main__":
    main()
