#!/usr/bin/env python3
"""Generate ignored contact sheets from the exact frames packed into the area-1 atlas."""
from __future__ import annotations

import json
import re
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

PORT_DIR = Path(__file__).resolve().parents[1]
REPO = PORT_DIR.parent / "nt-recreated-public"
OUT = PORT_DIR / "gfx/animation_gallery"
SPRITES = REPO / "sprites"
OBJECTS = REPO / "objects"
PACKED_FRAMES = PORT_DIR / "gfx/nt3ds_area_sprites"
ATLAS_C = PORT_DIR / "source/nt_area_atlases.c"
ENEMIES = PORT_DIR / "data/nt_enemy_data.c"
CELL = 96
SCALE = 4


def frame_names(meta: dict) -> list[str]:
    return [str(f.get("name", "")) for f in meta.get("frames", [])]


def read_yy(path: Path) -> dict:
    text = path.read_text(encoding="utf-8-sig")
    # GameMaker .yy is JSON-like and commonly has trailing commas.
    return json.loads(re.sub(r",(\s*[}\]])", r"\1", text))


def sprite_meta(name: str) -> tuple[dict, list[str]]:
    path = SPRITES / name / f"{name}.yy"
    if not path.is_file():
        return {}, []
    data = read_yy(path)
    return data, frame_names(data)


def atlas_starts() -> dict[str, dict[str, tuple[int, int]]]:
    text = ATLAS_C.read_text(encoding="utf-8-sig")
    rows = {}
    for m in re.finditer(r'\{"([A-Za-z0-9_]+)"\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)', text):
        name = m.group(1)
        rows[name] = {"idle": (int(m.group(2)), int(m.group(3))),
                      "walk": (int(m.group(4)), int(m.group(5))),
                      "hurt": (int(m.group(6)), int(m.group(7))),
                      "dead": (int(m.group(8)), int(m.group(9))),
                      "fire": (int(m.group(10)), int(m.group(11)))}
    return rows


def source_speed(enemy: str) -> tuple[float | None, str]:
    own = OBJECTS / enemy
    for path in sorted(own.glob("*.gml")):
        match = re.search(r"\bimage_speed\s*=\s*(-?\d+(?:\.\d+)?)", path.read_text(encoding="utf-8-sig"))
        if match:
            return float(match.group(1)), path.relative_to(REPO).as_posix()
    parent = OBJECTS / "enemy/Create_0.gml"
    match = re.search(r"\bimage_speed\s*=\s*(-?\d+(?:\.\d+)?)", parent.read_text(encoding="utf-8-sig"))
    return (float(match.group(1)), parent.relative_to(REPO).as_posix()) if match else (None, "TODO(source)")


def mask_bounds(enemy: str) -> tuple[tuple[int, int, int, int] | None, str]:
    path = OBJECTS / enemy / f"{enemy}.yy"
    if not path.is_file():
        return None, "TODO(source): object metadata missing"
    data = read_yy(path)
    mask = ((data.get("spriteMaskId") or {}).get("name") or
            (data.get("spriteId") or {}).get("name"))
    if not mask:
        return None, "TODO(source): neither explicit mask nor default sprite mask assigned"
    meta, _ = sprite_meta(mask)
    if not meta:
        return None, f"TODO(source): sprites/{mask}/{mask}.yy missing"
    keys = ("bbox_left", "bbox_top", "bbox_right", "bbox_bottom", "xorigin", "yorigin")
    sequence = meta.get("sequence", {})
    vals = [meta.get(k) for k in keys[:4]] + [sequence.get("xorigin"), sequence.get("yorigin")]
    if not all(isinstance(v, int) for v in vals):
        return None, f"TODO(source): bbox fields unavailable in sprites/{mask}/{mask}.yy"
    left, top, right, bottom, ox, oy = vals
    return (left - ox, top - oy, right - ox + 1, bottom - oy + 1), f"sprites/{mask}/{mask}.yy"


def animations(enemy: str) -> dict[str, str]:
    text = (OBJECTS / enemy / "Create_0.gml").read_text(encoding="utf-8-sig")
    # First assignment is the default profile; later assignments may be event,
    # seasonal or area variants and must not silently replace the base sprite.
    result = {}
    for animation in ("idle", "walk", "hurt", "dead", "fire"):
        match = re.search(rf"\bspr_{animation}\s*=\s*([A-Za-z][A-Za-z0-9_]*)", text)
        if match:
            result[animation] = match.group(1)
    if "idle" not in result:
        meta_path = OBJECTS / enemy / f"{enemy}.yy"
        if meta_path.is_file():
            data = read_yy(meta_path)
            sprite = (data.get("spriteId") or {}).get("name")
            if sprite:
                result["idle"] = sprite
    return result


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    atlas = atlas_starts()
    data_text = ENEMIES.read_text(encoding="utf-8-sig")
    enemy_section = data_text.split("nt_area1_enemy_count")[0]
    names = list(dict.fromkeys(re.findall(
        r'^\s*\{"([A-Za-z0-9_]+)"[^\n]*,\s*true,\s*true,',
        enemy_section, re.M)))
    rows = ["# Inventario de hojas de animación — Desert", "",
            "Generado por `nt3ds/tools/generate_animation_gallery.py`; PNGs bajo `gfx/animation_gallery/` (ignorado por Git). "
            "Origen, bbox y número de frames provienen de metadata GML; atlas start/count viene de `nt_area_atlases.c`.",
            "Velocidad base heredada de `objects/enemy/Create_0.gml` si el objeto no la sobrescribe.", "",
            "| Enemigo | Estado | Sprite | Atlas start/count | Frames fuente | origen | velocidad/tick | máscara relativa |", "|---|---|---|---:|---:|---:|---:|---|"]
    missing = 0
    for enemy in names:
        speed, speed_ref = source_speed(enemy)
        mask, mask_ref = mask_bounds(enemy)
        for state, sprite_name in animations(enemy).items():
            meta, frames = sprite_meta(sprite_name)
            sequence = meta.get("sequence", {})
            origin = (sequence.get("xorigin", 0), sequence.get("yorigin", 0))
            frame_paths = []
            for i, frame in enumerate(frames):
                src = SPRITES / sprite_name / f"{frame}.png"
                packed = PACKED_FRAMES / f"area_1_enemy_{enemy}_{state}_{i}.png"
                if src.is_file(): frame_paths.append(src)
                elif packed.is_file(): frame_paths.append(packed); missing += 1
                else: frame_paths.append(None); missing += 1
            frame_count = len(frames)
            if state not in atlas.get(enemy, {}):
                start, packed_count = "TODO", "TODO"
            else:
                start, packed_count = atlas[enemy][state]
            if isinstance(packed_count, int) and packed_count != frame_count:
                rows.append(f"<!-- TODO(atlas): {enemy}/{state} packs {packed_count} but GML metadata has {frame_count} frames. -->")
            sheet = Image.new("RGBA", (CELL * max(1, frame_count), 140), (30, 34, 46, 255))
            draw = ImageDraw.Draw(sheet)
            for index, path in enumerate(frame_paths):
                cell_x = index * CELL
                if path and path.is_file():
                    frame = Image.open(path).convert("RGBA")
                else:
                    frame = Image.new("RGBA", (16, 16), (210, 0, 210, 255))
                paste_x = cell_x + CELL // 2 - int(origin[0]) * SCALE
                paste_y = 42 + CELL // 2 - int(origin[1]) * SCALE
                frame = frame.resize((frame.width * SCALE, frame.height * SCALE), Image.Resampling.NEAREST)
                sheet.alpha_composite(frame, (paste_x, paste_y))
                ox, oy = cell_x + CELL // 2, 42 + CELL // 2
                draw.line((ox - 6, oy, ox + 6, oy), fill=(255, 50, 50, 255), width=1)
                draw.line((ox, oy - 6, ox, oy + 6), fill=(255, 50, 50, 255), width=1)
                if mask:
                    l, t, r, b = mask
                    draw.rectangle((ox + l * SCALE, oy + t * SCALE,
                                    ox + r * SCALE, oy + b * SCALE), outline=(50, 255, 80, 255), width=1)
                draw.text((cell_x + 3, 116), f"{index + 1}/{frame_count}", fill=(255, 255, 255, 255))
            out = OUT / f"{enemy}_{state}.png"
            sheet.save(out)
            speed_text = "TODO(source)" if speed is None else f"{speed:g}"
            mask_text = "TODO(source)" if mask is None else ",".join(str(v) for v in mask)
            rows.append(f"| {enemy} | {state} | {sprite_name} | {start}/{packed_count} | {frame_count} | {origin[0]},{origin[1]} | {speed_text} (`{speed_ref}`) | {mask_text} (`{mask_ref}`) |")
    (OUT / "ANIMATION_GALLERY_REPORT.md").write_text("\n".join(rows) + f"\n\nFrames que requirieron fallback/placeholder: {missing}.\n", encoding="utf-8")
    print(f"Animation gallery generated: {sum(1 for row in rows if row.startswith('| ')) - 1} states, {missing} source-frame fallback(s), output={OUT}")


if __name__ == "__main__":
    main()
