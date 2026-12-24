#!/usr/bin/env python3
"""Traceability matrix: every GML object, its events, and where the port names it.

Reads ..\\nt-recreated-public\\objects (read-only) and the port's source/, data/, tools/ and
include/. Writes reports/TRACEABILITY_MATRIX.md. An object counts as "referenced" when its exact
name appears as a word in the port; that is evidence of a port, not proof of 1:1 behaviour --
the proof is the regression test or the console check that FIDELITY_AUDIT_FINAL.md cites.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GML = ROOT / "ref" / "objects"
OUT = ROOT / "reports" / "TRACEABILITY_MATRIX.md"
PORT_DIRS = ("source", "data", "include", "tools", "tests")
EXT = {".c", ".h", ".py"}


def port_text() -> tuple[str, str]:
    code, tests = [], []
    for d in PORT_DIRS:
        for f in (ROOT / d).rglob("*"):
            if f.suffix in EXT and f.is_file():
                (tests if d == "tests" else code).append(f.read_text(encoding="utf-8", errors="ignore"))
    return "\n".join(code), "\n".join(tests)


def main() -> int:
    if not GML.is_dir():
        print("GML objects folder not found:", GML)
        return 1
    code, tests = port_text()
    words_code = set(re.findall(r"[A-Za-z_][A-Za-z0-9_]*", code))
    words_tests = set(re.findall(r"[A-Za-z_][A-Za-z0-9_]*", tests))
    rows, missing = [], []
    for obj in sorted(p for p in GML.iterdir() if p.is_dir()):
        events = sorted(f.stem for f in obj.glob("*.gml"))
        in_code = obj.name in words_code
        in_tests = obj.name in words_tests
        rows.append((obj.name, len(events), in_code, in_tests))
        if not in_code and events:
            missing.append((obj.name, events))
    total = len(rows)
    ref = sum(1 for r in rows if r[2])
    tested = sum(1 for r in rows if r[3])
    lines = [
        "# Matriz de trazabilidad GML -> port",
        "",
        "Generada por `tools/audit_gml_coverage.py` (no editar a mano).",
        "",
        f"- Objetos GML: {total}",
        f"- Nombrados en el código del port: {ref}",
        f"- Nombrados además en algún test: {tested}",
        f"- Con eventos y sin ninguna mención en el port: {len(missing)}",
        "",
        "## Objetos con eventos sin mención en el port",
        "",
        "Pueden ser objetos de menú, depuración o de la versión de PC que el port no usa, o una",
        "entidad sin portar. Cada uno se revisa a mano antes de darlo por justificado.",
        "",
        "| Objeto | Eventos |",
        "|---|---|",
    ]
    for name, ev in missing:
        lines.append(f"| {name} | {', '.join(ev)} |")
    lines += ["", "## Todos los objetos", "", "| Objeto | Eventos | En código | En tests |", "|---|---|---|---|"]
    for name, n, c, t in rows:
        lines.append(f"| {name} | {n} | {'sí' if c else 'NO'} | {'sí' if t else 'no'} |")
    OUT.parent.mkdir(exist_ok=True)
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"{total} objetos, {ref} nombrados, {tested} con test, {len(missing)} sin mención -> {OUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
