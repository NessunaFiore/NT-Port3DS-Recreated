#!/usr/bin/env python3
"""Generate the ordinary-run area/subarea generation-goal table from GML."""
from __future__ import annotations

import re
from pathlib import Path

PORT_DIR = Path(__file__).resolve().parents[1]
REPO = PORT_DIR.parent / "nt-recreated-public"
MACROS = REPO / "scripts/macros_general/macros_general.gml"
AREA_SCRIPT = REPO / "scripts/scrArea/scrArea.gml"
OUT_H = PORT_DIR / "include/nt_area_params.h"
OUT_C = PORT_DIR / "source/nt_area_params.c"


def function_body(source: str, function_name: str) -> str:
    match = re.search(r"function\s+" + re.escape(function_name) + r"\s*\([^)]*\)\s*\{", source)
    if not match:
        raise ValueError(f"Missing GML function: {function_name}")
    start = match.end()
    depth = 1
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index]
    raise ValueError(f"Unclosed GML function: {function_name}")


def parse_areas(source: str) -> list[tuple[str, int]]:
    result = [(name, int(value)) for name, value in re.findall(
        r"^\s*#macro\s+(area_[A-Za-z0-9_]+)\s+(\d+)\s*$", source, re.M
    )]
    if not result:
        raise ValueError("No numeric area macros found in macros_general.gml")
    return result


def parse_max_subareas(body: str) -> set[str]:
    switch = re.search(r"switch\s*\(_area\)\s*\{(.*?)\n\s*\}", body, re.S)
    if not switch:
        raise ValueError("Could not parse scrAreaGetMaxSubarea switch")
    cases: list[str] = []
    for line in switch.group(1).splitlines():
        case = re.match(r"\s*case\s+(area_[A-Za-z0-9_]+)\s*:", line)
        if case:
            cases.append(case.group(1))
        if re.search(r"return\s+3\s*", line):
            break
    if not cases:
        raise ValueError("No area cases with maxSubarea=3 were found")
    return set(cases)


def parse_goal_rules(body: str) -> tuple[dict[str, int], dict[str, int], int]:
    by_area: dict[str, int] = {}
    last_subarea: dict[str, int] = {}
    fallback = None
    for line in body.splitlines():
        line = line.split("//", 1)[0].strip()
        conditional = re.search(r"if\s*\((.*?)\)\s*return\s+(.+?)\s*;?$", line)
        if conditional:
            condition, expression = conditional.groups()
            names = re.findall(r"area\s*==\s*(area_[A-Za-z0-9_]+)", condition)
            if not names:
                continue
            ternary = re.search(r"subarea\s*==\s*maxsubarea\s*\?\s*(\d+)\s*:\s*(\d+)", expression)
            if ternary:
                final_goal, normal_goal = map(int, ternary.groups())
                for name in names:
                    by_area[name] = normal_goal
                    last_subarea[name] = final_goal
                continue
            if not expression.isdigit():
                continue
            goal = int(expression)
            destination = last_subarea if "subarea == maxsubarea" in condition else by_area
            for name in names:
                destination[name] = goal
            continue
        default = re.search(r"^return\s+(\d+)\s*$", line)
        if default:
            fallback = int(default.group(1))
    if fallback is None:
        raise ValueError("No numeric fallback generation goal found")
    return by_area, last_subarea, fallback


def main() -> None:
    macro_text = MACROS.read_text(encoding="utf-8-sig")
    area_text = AREA_SCRIPT.read_text(encoding="utf-8-sig")
    areas = parse_areas(macro_text)
    max_subareas = parse_max_subareas(function_body(area_text, "scrAreaGetMaxSubarea"))
    per_area, last_subarea, fallback = parse_goal_rules(
        function_body(area_text, "scrAreaGetGenerationGoal")
    )
    rows = []
    for name, area_id in areas:
        maximum = 3 if name in max_subareas else 1
        for subarea in range(1, maximum + 1):
            normal_goal = per_area.get(name, fallback)
            goal = (last_subarea.get(name, normal_goal)
                    if subarea == maximum else normal_goal)
            rows.append((area_id, subarea, maximum, goal, name.removeprefix("area_")))

    header = """#ifndef NT_AREA_PARAMS_H
#define NT_AREA_PARAMS_H
#include <stddef.h>
#include <stdint.h>
typedef struct NtAreaParams {
    int16_t area_id;
    uint8_t subarea;
    uint8_t max_subarea;
    uint16_t generation_goal;
    const char *name;
} NtAreaParams;
extern const NtAreaParams nt_area_params[];
extern const size_t nt_area_params_count;
const NtAreaParams *nt_area_params_find(int area_id, unsigned subarea);
#endif
"""
    c_lines = ['#include "nt_area_params.h"', "", "const NtAreaParams nt_area_params[] = {"]
    for area_id, subarea, maximum, goal, name in rows:
        c_lines.append(f'    {{{area_id}, {subarea}, {maximum}, {goal}, "{name}"}},')
    c_lines.extend(("};", "const size_t nt_area_params_count = sizeof(nt_area_params) / sizeof(nt_area_params[0]);", ""))
    c_lines.extend((
        "const NtAreaParams *nt_area_params_find(int area_id, unsigned subarea)",
        "{",
        "    size_t i;",
        "    for (i = 0; i < nt_area_params_count; ++i)",
        "        if (nt_area_params[i].area_id == area_id && nt_area_params[i].subarea == subarea)",
        "            return &nt_area_params[i];",
        "    return 0;",
        "}",
        "",
    ))
    OUT_H.parent.mkdir(parents=True, exist_ok=True)
    OUT_C.parent.mkdir(parents=True, exist_ok=True)
    OUT_H.write_text(header, encoding="utf-8", newline="\n")
    OUT_C.write_text("\n".join(c_lines), encoding="utf-8", newline="\n")
    print(f"Generated {len(rows)} area/subarea rows from GML.")


if __name__ == "__main__":
    main()
