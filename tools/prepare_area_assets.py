#!/usr/bin/env python3
"""Build one small floor/wall atlas per GML area; missing frames become placeholders."""
from __future__ import annotations

import re
import struct
import zlib
from pathlib import Path

PORT_DIR = Path(__file__).resolve().parents[1]
WORKSPACE = PORT_DIR.parent
REPO = WORKSPACE / "nt-recreated-public"
MACROS = REPO / "scripts/macros_general/macros_general.gml"
SPRITES = REPO / "sprites"
OUT_SPRITES = PORT_DIR / "gfx/nt3ds_area_sprites"
OUT_GFX = PORT_DIR / "gfx"
OUT_HEADER = PORT_DIR / "include/nt_area_atlases.h"
OUT_SOURCE = PORT_DIR / "source/nt_area_atlases.c"
AUDIT = PORT_DIR / "reports/ASSET_AUDIT.md"
AREA1_POP = REPO / "scripts/scrPopEnemies/scrPopEnemies.gml"


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (struct.pack(">I", len(payload)) + kind + payload +
            struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF))


def placeholder(path: Path, seed: int) -> None:
    width = height = 16
    rows = []
    for y in range(height):
        row = bytearray([0])
        for x in range(width):
            mark = ((x // 4) + (y // 4) + seed) & 1
            row.extend((255, 0 if mark else 30, 255 if mark else 0, 255))
        rows.append(bytes(row))
    payload = (b"\x89PNG\r\n\x1a\n" +
               png_chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 6, 0, 0, 0)) +
               png_chunk(b"IDAT", zlib.compress(b"".join(rows))) +
               png_chunk(b"IEND", b""))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(payload)


def get_areas() -> list[tuple[str, int]]:
    source = MACROS.read_text(encoding="utf-8-sig")
    areas = [(name, int(value)) for name, value in re.findall(
        r"^\s*#macro\s+(area_[A-Za-z0-9_]+)\s+(\d+)\s*$", source, re.M
    )]
    if not areas:
        raise ValueError(f"No area macros in {MACROS}")
    return areas


def first_png(sprite_name: str) -> tuple[Path | None, str]:
    folder = SPRITES / sprite_name
    metadata = folder / f"{sprite_name}.yy"
    if not metadata.is_file():
        return None, f"missing sprite metadata: {metadata.relative_to(REPO)}"
    text = metadata.read_text(encoding="utf-8-sig")
    frames = re.search(r'"frames"\s*:\s*\[(.*?)\]\s*,\s*"gridX"', text, re.S)
    if not frames:
        return None, "metadata has no readable ordered frame list"
    names = re.findall(r'"name"\s*:\s*"([^"]+)"', frames.group(1))
    if not names:
        return None, "metadata frame list is empty"
    png = folder / f"{names[0]}.png"
    return (png, "") if png.is_file() else (None, f"missing extracted PNG frame {sprite_name}/{names[0]}")


def png_frames(sprite_name: str) -> tuple[list[Path], str]:
    folder = SPRITES / sprite_name
    metadata = folder / f"{sprite_name}.yy"
    if not metadata.is_file():
        return [], f"missing sprite metadata: {metadata.relative_to(REPO)}"
    text = metadata.read_text(encoding="utf-8-sig")
    frames = re.search(r'"frames"\s*:\s*\[(.*?)\]\s*,\s*"gridX"', text, re.S)
    names = re.findall(r'"name"\s*:\s*"([^"]+)"', frames.group(1)) if frames else []
    if not names:
        return [], "metadata has no readable ordered frame list"
    paths = []
    for index, frame_name in enumerate(names):
        png = folder / f"{frame_name}.png"
        if not png.is_file():
            png = OUT_SPRITES / f"area_{sprite_name}_{index}_missing.png"
            placeholder(png, index + len(sprite_name))
        paths.append(png)
    return paths, ""


def sprite_origin(sprite_name: str) -> tuple[int, int]:
    metadata = SPRITES / sprite_name / f"{sprite_name}.yy"
    if not metadata.is_file():
        return (0, 0)
    text = metadata.read_text(encoding="utf-8-sig")
    x = re.search(r'"xorigin"\s*:\s*(-?\d+)', text)
    y = re.search(r'"yorigin"\s*:\s*(-?\d+)', text)
    return (int(x.group(1)) if x else 0, int(y.group(1)) if y else 0)


SPAWN_ALIAS = {
    "MeleeFake": "MeleeBandit",
    "JungleAssassinHide": "JungleAssassin",
    "BecomeTurret": "Turret",
    "IDPDSpawn": "Grunt",
    "Car": "Barrel",
}

AREA_EXTRA_ENEMIES = {
    1: ["GoldScorpion", "RadMaggot", "Barrel", "RadChest", "RadChestBig", "RadMaggotChest"],
    2: ["FastRat", "RatkingRage", "SuperFrog", "FrogEgg", "ToxicBarrel", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    3: ["SnowBotRedCar", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    4: ["Gator", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    5: ["SnowBotCar", "GoldSnowTank", "SnowMan", "Bandit", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    6: ["Turret", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    7: ["Grunt", "Inspector", "Shielder", "EliteGrunt", "EliteInspector", "EliteShielder", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    100: ["CrownGuardian", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    101: ["WaterMine", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    102: ["Rat", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    103: ["GoldBarrel", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    104: ["RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    105: ["JungleAssassin", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
    106: ["PopoFreak", "RadChest", "RadMaggotChest", "RadMaggot", "Maggot"],
}

ENEMY_SPRITE_OVERRIDES = {
    "SnowBotCar": {
        "idle": "sprSnowBotCarIdle",
        "walk": "sprSnowBotCarWalk",
        "hurt": "sprSnowBotCarHurt",
        "fire": "sprSnowBotCarThrow",
    },
    "SnowBotRedCar": {
        "idle": "sprSnowBotRedCarIdle",
        "walk": "sprSnowBotRedCarWalk",
        "hurt": "sprSnowBotRedCarHurt",
        "dead": "sprSnowBotDead",
        "fire": "sprSnowBotRedCarThrow",
    },
    "SnowTank": {
        "tell": "sprSnowTankExplode",
    },
    "GoldSnowTank": {
        "tell": "sprGoldTankExplode",
    },
    "RatkingRage": {
        "idle": "sprRatkingRageWait",
        "walk": "sprRatkingRageAttack",
    },
    "DogGuardian": {
        "fire": "sprDogGuardianCharge",
        "tell": "sprDogGuardianJumpUp",
    },
    "Guardian": {
        "tell": "sprGuardianDisappear",
    },
    "CrownGuardian": {
        "tell": "sprGuardianDisappear",
    },
    "ExploGuardian": {
        "tell": "sprExploGuardianCharge",
    },
    "Turret": {
        "idle": "sprTurretIdle",
        "tell": "sprTurretAppear",
    },
    "MeleeBandit": {
        "tell": "sprMeleeFake",
    },
    "JungleAssassin": {
        "tell": "sprJungleAssassinHide",
    },
    "BigMaggot": {
        "tell": "sprBigMaggotBurrow",
        "fire": "sprBigMaggotAppear",
    },
    "MaggotSpawn": {
        "tell": "sprMSpawnChrg",
    },
}


def object_parent(name: str) -> str | None:
    obj = REPO / "objects" / name / f"{name}.yy"
    if not obj.is_file():
        return None
    m = re.search(r'"parentObjectId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"', obj.read_text(encoding="utf-8-sig"))
    return m.group(1) if m else None


def object_chain(name: str) -> list[str]:
    chain = []
    cur: str | None = name
    for _ in range(16):
        if not cur:
            break
        chain.append(cur)
        cur = object_parent(cur)
    return chain


def area_enemy_objects(area_id: int, area_macro: str) -> list[str]:
    source = AREA1_POP.read_text(encoding="utf-8-sig")
    cases = list(re.finditer(r"case\s+(area_[A-Za-z0-9_]+)\s*:", source))
    block = ""
    for i, m in enumerate(cases):
        if m.group(1) == area_macro:
            start = m.end()
            end = cases[i + 1].start() if i + 1 < len(cases) else len(source)
            block = source[start:end]
            break
    names: list[str] = []
    if block:
        for call in re.findall(r"__spawn\(([^)]*)\)", block):
            for raw in re.findall(r"[A-Za-z][A-Za-z0-9_]*", call):
                names.append(SPAWN_ALIAS.get(raw, raw))
    names.extend(AREA_EXTRA_ENEMIES.get(area_id, []))
    if area_id == 1:
        names.extend(("Mimic", "WepMimic", "SuperMimic"))
    filtered = []
    for name in dict.fromkeys(names):
        chain = object_chain(name)
        if not chain:
            if name in ENEMY_SPRITE_OVERRIDES:
                filtered.append(name)
            continue
        if "bossenemy" in chain:
            continue
        if "enemy" in chain or name in ENEMY_SPRITE_OVERRIDES or name in ("Barrel", "GoldBarrel", "ToxicBarrel", "RadChest", "RadChestBig", "RadMaggotChest", "SnowMan", "WaterMine"):
            filtered.append(name)
    return filtered


def enemy_animation_sprites(enemy_name: str) -> dict[str, str]:
    result: dict[str, str] = dict(ENEMY_SPRITE_OVERRIDES.get(enemy_name, {}))
    for cls in object_chain(enemy_name):
        create_path = REPO / "objects" / cls / "Create_0.gml"
        if create_path.is_file():
            create = create_path.read_text(encoding="utf-8-sig")
            for animation in ("idle", "walk", "hurt", "dead", "fire"):
                if animation in result:
                    continue
                found = re.search(rf"\bspr_{animation}\s*=\s*([A-Za-z][A-Za-z0-9_]*)", create)
                if found:
                    result[animation] = found.group(1)
        alarm = REPO / "objects" / cls / "Alarm_1.gml"
        if "tell" not in result and alarm.is_file():
            found_tell = re.search(r"\bspr_idle\s*=\s*([A-Za-z][A-Za-z0-9_]*)", alarm.read_text(encoding="utf-8-sig"))
            if found_tell:
                result["tell"] = found_tell.group(1)
    if "idle" not in result:
        for cls in object_chain(enemy_name):
            yy = REPO / "objects" / cls / f"{cls}.yy"
            if not yy.is_file():
                continue
            sprite = re.search(r'"spriteId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"', yy.read_text(encoding="utf-8-sig"))
            if sprite:
                result["idle"] = sprite.group(1)
                break
    return result


def pack_enemy_entry(area_id: int, enemy_name: str, frames: list[Path],
                     enemy_missing: list[tuple[str, str, str, str]]) -> dict:
    entry: dict = {"name": enemy_name}
    anim_map = enemy_animation_sprites(enemy_name)
    if area_id == 5 and enemy_name == "Bandit":
        # objects/Bandit/Create_0.gml:42-47: SnowBandit sprites in area_city.
        anim_map = {
            "idle": "sprSnowBanditIdle",
            "walk": "sprSnowBanditWalk",
            "hurt": "sprSnowBanditHurt",
            "dead": "sprSnowBanditDead",
        }
    for animation, sprite_name in anim_map.items():
        paths, reason = png_frames(sprite_name)
        if not paths:
            paths = [OUT_SPRITES / f"area_{area_id}_enemy_{enemy_name}_{animation}_placeholder.png"]
            placeholder(paths[0], len(enemy_name) + len(animation))
            enemy_missing.append((enemy_name, animation, sprite_name, reason or "no extracted animation frames"))
        elif any("missing.png" in path.name for path in paths):
            enemy_missing.append((enemy_name, animation, sprite_name, "one or more extracted PNG frames missing; placeholders substituted"))
        entry[f"{animation}_frame"] = len(frames)
        entry[f"{animation}_count"] = len(paths)
        entry[f"{animation}_origin"] = sprite_origin(sprite_name)
        for frame_index, src in enumerate(paths):
            dest = OUT_SPRITES / f"area_{area_id}_enemy_{enemy_name}_{animation}_{frame_index}.png"
            dest.parent.mkdir(parents=True, exist_ok=True)
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            frames.append(dest)
    return entry


def format_enemy_struct_literal(enemy: dict) -> str:
    vals = []
    for animation in ("idle", "walk", "hurt", "dead", "fire", "tell"):
        vals.extend((enemy.get(f"{animation}_frame", 0), enemy.get(f"{animation}_count", 0)))
    for animation in ("idle", "walk", "hurt", "dead", "fire", "tell"):
        origin = enemy.get(f"{animation}_origin", (0, 0))
        vals.extend(origin)
    return f'{{"{enemy["name"]}", ' + ", ".join(map(str, vals)) + "}"


def main() -> None:
    OUT_SPRITES.mkdir(parents=True, exist_ok=True)
    entries = []
    missing = []
    enemy_missing = []
    atlases = []
    AREA_CORRIDOR_DECAL = {
        0: "sprNightBones", 1: "sprBones", 2: "sprSewerDecal", 3: "sprScrapDecal",
        4: "sprCaveDecal", 5: "sprIceDecal", 101: "sprCoral", 104: "sprInvCaveDecal",
        105: "sprJungleDecal",
    }
    AREA_TOP_DECAL = {
        0: "sprNightDesertTopDecal", 1: "sprDesertTopDecal", 2: "sprTopDecalSewers",
        3: "sprTopDecalScrapyard", 4: "sprTopDecalCave", 5: "sprTopDecalCity",
        7: "sprPalaceTopDecal", 102: "sprTopDecalPizzaSewers", 104: "sprTopDecalInvCave",
        105: "sprTopDecalJungle", 106: "sprTopPot",
    }
    # (name, idle_spr, hurt_spr, dead_spr, areas_tuple)
    PROP_SPRITE_DEFS = [
        ("NightCactus",          "sprNightCactus",          "sprNightCactusHurt",      "sprNightCactusDead",      (0,)),
        ("NightCactus2",         "sprNightCactus2",         "sprNightCactus2Hurt",     "sprNightCactus2Dead",     (0,)),
        ("NightCactus3",         "sprNightCactus3",         "sprNightCactus3Hurt",     "sprNightCactus3Dead",     (0,)),
        ("NightBonePile",        "sprNightBonePileIdle",    "sprNightBonePileHurt",    "sprNightBonePileDead",    (0,)),
        ("Cactus",               "sprCactus",               "sprCactusHurt",           "sprCactusDead",           (1,)),
        ("Cactus2",              "sprCactus2",              "sprCactus2Hurt",          "sprCactus2Dead",          (1,)),
        ("Cactus3",              "sprCactus3",              "sprCactus3Hurt",          "sprCactus3Dead",          (1,)),
        ("CactusB",              "sprCactusB",              "sprCactusBHurt",          "sprCactusBDead",          (1,)),
        ("CactusB2",             "sprCactusB2",             "sprCactusB2Hurt",         "sprCactusB2Dead",         (1,)),
        ("CactusB3",             "sprCactusB3",             "sprCactusB3Hurt",         "sprCactusB3Dead",         (1,)),
        ("BonePile",             "sprBonePileIdle",         "sprBonePileHurt",         "sprBonePileDead",         (1, 4, 104)),
        ("BigSkull",             "sprBigSkullOpen",         "sprBigSkullHurt",         "sprBigSkullDead",         (1,)),
        ("Barrel",               "sprBarrel",               "sprBarrelHurt",           "sprBarrelDead",           (1,)),
        ("Pipe",                 "sprSewerPipe",            "sprSewerPipeHurt",        "sprSewerPipeDead",        (2,)),
        ("ToxicBarrel",          "sprToxicBarrel",          "sprToxicBarrelHurt",      "sprToxicBarrelDead",      (2,)),
        ("Tires",                "sprTires",                "sprTiresHurt",            "sprTiresDead",            (3,)),
        ("Car",                  "sprCarIdle",              "sprCarHurt",              "sprScorchmark",           (3, 5)),
        ("CarVenus",             "sprVenusCar",             "sprVenusCarHurt",         "sprScorchmark",           (3,)),
        ("Trap",                 "sprTrap",                 "sprTrap",                 "sprTrap",                 (3,)),
        ("Crystal",              "sprCrystalProp",          "sprCrystalPropHurt",      "sprCrystalPropDead",      (4,)),
        ("Cocoon",               "sprCocoon",               "sprCocoonHurt",           "sprCocoonDead",           (4,)),
        ("SnowMan",              "sprSnowMan",              "sprSnowManHurt",          "sprSnowManDead",          (5,)),
        ("FrozenCar",            "sprFrozenCar",            "sprFrozenCarHurt",        "sprScorchmark",           (5,)),
        ("SodaMachine",          "sprSodaMachine",          "sprSodaMachineHurt",      "sprSodaMachineDead",      (5,)),
        ("StreetLight",          "sprStreetLight",          "sprStreetLightHurt",      "sprStreetLightDead",      (5,)),
        ("Hydrant",              "sprHydrant",              "sprHydrantHurt",          "sprHydrantDead",          (5,)),
        ("Tube",                 "sprTube",                 "sprTubeHurt",             "sprTubeDead",             (6,)),
        ("MutantTube",           "sprMutantTube",           "sprMutantTubeHurt",       "sprMutantTubeDead",       (6,)),
        ("Pillar",               "sprNuclearPillar",        "sprNuclearPillarHurt",    "sprNuclearPillarDead",    (7,)),
        ("SmallGenerator",       "sprSmallGenerator",       "sprSmallGeneratorHurt",   "sprSmallGeneratorDead",   (7,)),
        ("ThroneStatue",         "sprThroneStatue",         "sprThroneStatue",         "sprThroneStatueDead",     (7,)),
        ("BigGeneratorInactive", "sprBigGeneratorInactive", "sprBigGeneratorInactive", "sprBigGeneratorDead",     (7,)),
        ("Torch",                "sprTorch",                "sprTorchHurt",            "sprTorchDead",            (100,)),
        ("CrownPed",             "sprCrownPedIdle",         "sprCrownPedIdle",         "sprCrownPedIdle",         (100,)),
        ("VaultStatue",          "sprVaultStatue",          "sprVaultStatue",          "sprVaultStatue",          (100,)),
        ("ProtoChest",           "sprProtoChest",           "sprProtoChest",           "sprProtoChestOpen",       (100,)),
        ("Anchor",               "sprAnchor",               "sprAnchorHurt",           "sprAnchorDead",           (101,)),
        ("WaterPlant",           "sprWaterPlant",           "sprWaterPlantHurt",       "sprWaterPlantDead",       (101,)),
        ("OasisBarrel",          "sprOasisBarrel",          "sprOasisBarrelHurt",      "sprOasisBarrelDead",      (101,)),
        ("WaterMine",            "sprWaterMine",            "sprWaterMineHurt",        "sprWaterMineDead",        (101,)),
        ("PizzaBox",             "sprPizzaBox",             "sprPizzaBoxHurt",         "sprPizzaBoxDead",         (102,)),
        ("MoneyPile",            "sprMoneyPile",            "sprMoneyPileHurt",        "sprMoneyPileDead",        (103, 107)),
        ("YVStatue",             "sprYVStatue",             "sprYVStatueHurt",         "sprYVStatueDead",         (103,)),
        ("GoldBarrel",           "sprGoldBarrel",           "sprGoldBarrelHurt",       "sprGoldBarrelDead",       (103,)),
        ("BigFlower",            "sprBigFlowerIdle",        "sprBigFlowerHurt",        "sprBigFlowerDead",        (105,)),
        ("Bush",                 "sprBushIdle",             "sprBushHurt",             "sprBushDead",             (105,)),
        ("PlantPot",             "sprPlantPotIdle",         "sprPlantPotHurt",         "sprPlantPotDead",         (106,)),
        ("CarVenusFixed",        "sprVenusCarFixed",        "sprVenusCarFixedHurt",    "sprScorchmark",           (107,)),
        ("VenuzTV",              "sprVenuzTV",              "sprVenuzTVHurt",          "sprVenuzTVDead",          (107,)),
        ("VenuzCouch",           "sprVenuzCouch",           "sprVenuzCouch",           "sprVenuzCouchDead",       (107,)),
    ]
    SPLIT_WORLD_AREAS = {5, 7}  # Only areas empirically exceeding 1024x1024 in tex3ds
    for area_name, area_id in get_areas():
        frames: list[Path] = []
        world_frames: list[Path] = []
        split_world = area_id in SPLIT_WORLD_AREAS
        target_world = world_frames if split_world else frames
        row: dict = {"area_id": area_id, "name": area_name.removeprefix("area_"),
                     "atlas": f"nt3ds_area_{area_id}.t3x",
                     "world_romfs_path": f'"romfs:/gfx/nt3ds_world_{area_id}.t3x"' if split_world else "NULL"}
        for suffix, sprite in (("floor", f"sprFloor{area_id}"),
                               ("floor_b", f"sprFloor{area_id}B" if area_id != 0 else f"sprFloor{area_id}"),
                               ("wall", f"sprWall{area_id}Bot"),
                               ("wall_top", f"sprWall{area_id}Top"),
                               ("wall_out", f"sprWall{area_id}Out"),
                               ("wall_trans", f"sprWall{area_id}Trans"),
                               ("floor_explo", f"sprFloor{area_id}Explo"),
                               ("debris", f"sprDebris{area_id}")):
            paths, reason = png_frames(sprite)
            if not paths:
                paths = [OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"]
                placeholder(paths[0], area_id + len(suffix))
                missing.append((sprite, reason))
            elif any("missing.png" in path.name for path in paths):
                missing.append((sprite, "one or more extracted PNG frames missing; placeholders substituted"))
            row[f"{suffix}_frame"] = len(target_world)
            row[f"{suffix}_count"] = len(paths)
            if suffix == "floor_b":
                row["floor_b_origin"] = sprite_origin(sprite)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                dest.parent.mkdir(parents=True, exist_ok=True)
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                target_world.append(dest)
        # Floor/Create_0.gml:34-39: Frozen City (area 5) spawns sprSnowFloor under sprFloor5B
        if area_id == 5:
            sf_paths, sf_reason = png_frames("sprSnowFloor")
            if not sf_paths:
                sf_paths = [OUT_SPRITES / "area_5_snow_floor_placeholder.png"]
                placeholder(sf_paths[0], 55)
                missing.append(("sprSnowFloor", sf_reason))
            row["snow_floor_frame"] = len(target_world)
            row["snow_floor_count"] = len(sf_paths)
            row["snow_floor_origin"] = sprite_origin("sprSnowFloor")
            for frame_index, src in enumerate(sf_paths):
                dest = OUT_SPRITES / f"area_5_snow_floor_{frame_index}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                target_world.append(dest)
        else:
            row["snow_floor_frame"] = 0
            row["snow_floor_count"] = 0
            row["snow_floor_origin"] = (0, 0)
        # Pack Etapa D area decorations (Detail, corridor Bones/Decal, TopDecal/TopPot) into target_world
        for dec_key, dec_spr in (
            ("detail", f"sprDetail{area_id}" if (area_id <= 6 or area_id in (101, 102, 104)) else None),
            ("corridor_decal", AREA_CORRIDOR_DECAL.get(area_id)),
            ("top_decal", AREA_TOP_DECAL.get(area_id)),
            ("scorch", "sprScorchTop"),
            ("soda_can", "sprSodaCan" if area_id == 5 else None),
            ("carpet", "sprCarpet" if area_id == 7 else ("sprVenuzCarpet" if area_id == 107 else None)),
        ):
            if dec_spr:
                dpaths, dreason = png_frames(dec_spr)
                if dpaths:
                    row[f"{dec_key}_frame"] = len(target_world)
                    row[f"{dec_key}_count"] = len(dpaths)
                    row[f"{dec_key}_origin"] = sprite_origin(dec_spr)
                    for fi, src in enumerate(dpaths):
                        dest = OUT_SPRITES / f"area_{area_id}_{dec_key}_{fi}.png"
                        if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                            dest.write_bytes(src.read_bytes())
                        target_world.append(dest)
                else:
                    row[f"{dec_key}_frame"] = 0
                    row[f"{dec_key}_count"] = 0
                    row[f"{dec_key}_origin"] = (0, 0)
                    missing.append((dec_spr, dreason))
            else:
                row[f"{dec_key}_frame"] = 0
                row[f"{dec_key}_count"] = 0
                row[f"{dec_key}_origin"] = (0, 0)
        # Pack Etapa D area props (idle/hurt/dead) into target_world
        prop_entries = []
        for pname, p_idle, p_hurt, p_dead, pareas in PROP_SPRITE_DEFS:
            if area_id not in pareas:
                continue
            pe: dict = {"name": pname}
            for st_key, spr_name in (("idle", p_idle), ("hurt", p_hurt), ("dead", p_dead)):
                ppaths, preason = png_frames(spr_name)
                if not ppaths:
                    ppaths = [OUT_SPRITES / f"area_{area_id}_prop_{pname}_{st_key}_placeholder.png"]
                    placeholder(ppaths[0], area_id + len(pname) + len(st_key))
                    missing.append((spr_name, preason or "missing prop sprite"))
                pe[f"{st_key}_frame"] = len(target_world)
                pe[f"{st_key}_count"] = len(ppaths)
                pe[f"{st_key}_origin"] = sprite_origin(spr_name)
                for fi, src in enumerate(ppaths):
                    dest = OUT_SPRITES / f"area_{area_id}_prop_{pname}_{st_key}_{fi}.png"
                    if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                        dest.write_bytes(src.read_bytes())
                    target_world.append(dest)
            prop_entries.append(pe)
        row["prop_entries"] = prop_entries
        for suffix, sprite in (("bullet1", "sprBullet1"),
                               ("bullet2", "sprBullet2")):
            bpaths, reason = png_frames(sprite)
            # Frame 0 of sprBullet1/sprBullet2 is the 1-tick muzzle flash; frame 1 is the flying projectile!
            src = bpaths[-1] if bpaths else None
            dest = OUT_SPRITES / f"area_{area_id}_{suffix}.png"
            if src is None:
                placeholder(dest, area_id + 1)
                missing.append((sprite, reason))
            else:
                dest.parent.mkdir(parents=True, exist_ok=True)
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
            row[f"{suffix}_frame"] = len(frames)
            frames.append(dest)
        for suffix, sprite in (("bullet_hit", "sprBulletHit"),
                               ("shell_casing", "sprBulletShell"),
                               ("pickup_health", "sprHP"),
                               ("pickup_ammo", "sprAmmo")):
            paths, reason = png_frames(sprite)
            if not paths:
                paths = [OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"]
                placeholder(paths[0], area_id + len(suffix))
                missing.append((sprite, reason))
            elif any("missing.png" in path.name for path in paths):
                missing.append((sprite, "one or more extracted PNG frames missing; placeholders substituted"))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            row[f"{suffix}_origin"] = sprite_origin(sprite)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                dest.parent.mkdir(parents=True, exist_ok=True)
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                frames.append(dest)
        fade_paths, fade_reason = png_frames("sprSmallChestFade")
        if not fade_paths:
            fade_paths = [OUT_SPRITES / f"area_{area_id}_pickup_fade_placeholder.png"]
            placeholder(fade_paths[0], area_id + 31)
            missing.append(("sprSmallChestFade", fade_reason))
        elif any("missing.png" in path.name for path in fade_paths):
            missing.append(("sprSmallChestFade", "one or more extracted PNG frames missing; placeholders substituted"))
        row["pickup_fade_frame"] = len(frames)
        row["pickup_fade_count"] = len(fade_paths)
        for frame_index, src in enumerate(fade_paths):
            dest = OUT_SPRITES / f"area_{area_id}_pickup_fade_{frame_index}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            frames.append(dest)
        for suffix, sprite in (("portal_spawn", "sprPortalSpawn"),
                               ("portal_idle", "sprPortal"),
                               ("portal_disappear", "sprPortalDisappear")):
            paths, reason = png_frames(sprite)
            if not paths:
                paths = [OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"]
                placeholder(paths[0], area_id + 43 + len(suffix))
                missing.append((sprite, reason))
            elif any("missing.png" in path.name for path in paths):
                missing.append((sprite, "one or more extracted PNG frames missing; placeholders substituted"))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                frames.append(dest)
        disappear_paths, disappear_reason = png_frames("sprBullet2Disappear")
        if not disappear_paths:
            disappear_paths = [OUT_SPRITES / f"area_{area_id}_bullet2_disappear_placeholder.png"]
            placeholder(disappear_paths[0], area_id + 27)
            missing.append(("sprBullet2Disappear", disappear_reason))
        elif any("missing.png" in path.name for path in disappear_paths):
            missing.append(("sprBullet2Disappear", "one or more animation frames absent; placeholders substituted"))
        row["bullet2_disappear_frame"] = len(frames)
        row["bullet2_disappear_count"] = len(disappear_paths)
        for frame_index, src in enumerate(disappear_paths):
            dest = OUT_SPRITES / f"area_{area_id}_bullet2_disappear_{frame_index}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            frames.append(dest)
        for suffix, sprite in (("player", "sprMutant1Idle"),
                               ("player_walk", "sprMutant1Walk"),
                               ("player_hurt", "sprMutant1Hurt"),
                               ("player_dead", "sprMutant1Dead")):
            paths, reason = png_frames(sprite)
            if not paths:
                paths = []
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"
                placeholder(dest, area_id + len(suffix))
                paths.append(dest)
                missing.append((sprite, reason))
            elif any("missing.png" in path.name for path in paths):
                missing.append((sprite, "one or more extracted PNG frames were missing; visible placeholders substituted"))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                frames.append(dest)
        for ammo_type, icon_name, background_name in (
            ("bullet", "sprBulletIcon", "sprBulletIconBG"),
            ("shell", "sprShotIcon", "sprShotIconBG"),
            ("bolt", "sprBoltIcon", "sprBoltIconBG"),
            ("explosive", "sprExploIcon", "sprExploIconBG"),
            ("energy", "sprEnergyIcon", "sprEnergyIconBG"),
        ):
            for suffix, sprite in ((f"ammo_{ammo_type}", icon_name),
                                   (f"ammo_{ammo_type}_bg", background_name)):
                paths, reason = png_frames(sprite)
                if not paths:
                    paths = [OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"]
                    placeholder(paths[0], area_id + len(suffix))
                    missing.append((sprite, reason))
                row[f"{suffix}_frame"] = len(frames)
                row[f"{suffix}_count"] = len(paths)
                for frame_index, src in enumerate(paths):
                    dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                    if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                        dest.write_bytes(src.read_bytes())
                    frames.append(dest)
        weapon_sprites = (("revolver", "sprRevolver"),
                          ("machinegun", "sprMachinegun"),
                          ("shotgun", "sprShotgun"),
                          ("crossbow", "sprCrossbow"),
                          ("grenade_launcher", "sprNader"),
                          ("plasma_gun", "sprPlasmaGun"),
                          ("shovel", "sprShovel"))
        for suffix, sprite in weapon_sprites:
            paths, reason = png_frames(sprite)
            if not paths:
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"
                placeholder(dest, area_id + len(suffix))
                paths = [dest]
                missing.append((sprite, reason))
            elif any("missing.png" in path.name for path in paths):
                missing.append((sprite, "one or more extracted PNG frames missing; placeholders substituted"))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            row[f"{suffix}_origin"] = sprite_origin(sprite)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                if src != dest:
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                        dest.write_bytes(src.read_bytes())
                frames.append(dest)
        for suffix, sprite in (("bolt_projectile", "sprBolt"),
                               ("grenade_projectile", "sprGrenade"),
                               ("plasma_projectile", "sprPlasmaBall"),
                               ("plasma_impact", "sprPlasmaImpact"),
                               ("slash_projectile", "sprSlash"),
                               ("heavy_slash_projectile", "sprHeavySlash")):
            paths, reason = png_frames(sprite)
            if not paths:
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"
                placeholder(dest, area_id + len(suffix))
                paths = [dest]
                missing.append((sprite, reason))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                if src != dest:
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                        dest.write_bytes(src.read_bytes())
                frames.append(dest)
        chest_sprites = (("chest_weapon", "sprWeaponChest"),
                         ("chest_weapon_big", "sprWeaponChestBig"),
                         ("chest_cursed", "sprCursedChest"),
                         ("chest_cursed_big", "sprCursedChestBig"),
                         ("chest_ammo", "sprAmmoChest"),
                         ("chest_ammo_mystery", "sprAmmoChestMystery"),
                         ("chest_health", "sprHealthChest"),
                         ("chest_giant_weapon", "sprGiantWepChest"),
                         ("chest_weapon_open", "sprWeaponChestOpen"),
                         ("chest_weapon_big_open", "sprWeaponChestBigOpen"),
                         ("chest_cursed_open", "sprCursedChestOpen"),
                         ("chest_cursed_big_open", "sprCursedChestBigOpen"),
                         ("chest_ammo_open", "sprAmmoChestOpen"),
                         ("chest_ammo_mystery_open", "sprAmmoChestMysteryOpen"),
                         ("chest_health_open", "sprHealthChestOpen"),
                         ("chest_giant_weapon_open", "sprGiantWepChestOpen"),
                         ("chest_fx_open", "sprFXChestOpen"),
                         ("mimic", "sprMimicIdle"),
                         ("wep_mimic", "sprWepMimicIdle"),
                         ("super_mimic", "sprSuperMimicIdle"))
        for suffix, sprite in chest_sprites:
            paths, reason = png_frames(sprite)
            if not paths:
                paths = [OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"]
                placeholder(paths[0], area_id + len(suffix))
                missing.append((sprite, reason or "sprite frames unavailable"))
            elif any("missing.png" in path.name for path in paths):
                missing.append((sprite, "one or more extracted PNG frames missing; placeholders substituted"))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            row[f"{suffix}_origin"] = sprite_origin(sprite)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                if src != dest:
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                        dest.write_bytes(src.read_bytes())
                frames.append(dest)
        # Pack full Mimic/WepMimic/SuperMimic animations in EVERY area atlas
        # because Mimics spawn in Sewers+ and loop>=1, not just Desert.
        row["mimic_entries"] = [
            pack_enemy_entry(area_id, mname, frames, enemy_missing)
            for mname in ("Mimic", "WepMimic", "SuperMimic")
        ]
        enemy_entries = []
        for enemy_name in area_enemy_objects(area_id, area_name):
            if enemy_name in ("Mimic", "WepMimic", "SuperMimic"):
                entry = next(e for e in row["mimic_entries"] if e["name"] == enemy_name)
            else:
                entry = pack_enemy_entry(area_id, enemy_name, frames, enemy_missing)
            enemy_entries.append(entry)
        extra_enemy_sprites = (
            ("EnemyBullet1", "sprEnemyBullet1"),
            ("EnemyBullet2", "sprScorpionBullet"),
            ("EnemyBullet3", "sprEBullet3"),
            ("EnemyBullet4", "sprEnemyBullet4"),
            ("FiredMaggot", "sprFiredMaggot"),
            ("IDPDBullet", "sprIDPDBullet"),
            ("PopoSlug", "sprPopoSlug"),
            ("PopoPlasma", "sprPopoPlasma"),
            ("JockRocket", "sprJockRocket"),
            ("GoldRocket", "sprGoldRocket"),
            ("PopoRocket", "sprPopoRocket"),
            ("Fireball", "sprFireBall"),
            ("GuardianBullet", "sprGuardianBullet"),
            ("ExploguardianBullet", "sprHorrorBullet"),
            ("EnemyLaser", "sprEnemyLaser"),
            ("CarThrow", "sprFrozenCarThrown"),
            ("PopoShield", "sprShielderShieldAppear"),
            ("EliteShield", "sprEliteShielderShieldAppear"),
            ("PopoSlash", "sprPopoSlash"),
        )
        if area_id in (3, 5):
            extra_enemy_sprites = extra_enemy_sprites + (("RedCarThrow", "sprCarThrown"),)
        for projectile_name, sprite_name in extra_enemy_sprites:
            paths, reason = png_frames(sprite_name)
            if not paths:
                paths = [OUT_SPRITES / f"area_{area_id}_{projectile_name}_placeholder.png"]
                placeholder(paths[0], len(projectile_name))
                enemy_missing.append((projectile_name, "projectile", sprite_name, reason or "projectile sprite metadata unavailable"))
            elif any("missing.png" in path.name for path in paths):
                enemy_missing.append((projectile_name, "projectile", sprite_name, "projectile animation frames absent; visible placeholders substituted"))
            row[f"{projectile_name}_frame"] = len(frames)
            row[f"{projectile_name}_count"] = len(paths)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{projectile_name}_{frame_index}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                frames.append(dest)
        for suffix, sprite in (("bandit_gun", "sprBanditGun"),
                               ("sniper_gun", "sprSniperGun"),
                               ("melee_weapon", "sprPipe"),
                               ("melee_warning", "sprAssassinNotice"),
                               ("sniper_explosion", "sprExplosion"),
                               ("popo_nade", "sprPopoNade"),
                               ("flak_cannon", "sprBuffGatorFlakCannon"),
                               ("raven_gun", "sprRavenGun"),
                               ("popo_gun", "sprPopoGun"),
                               ("elite_popo_gun", "sprElitePopoGun"),
                               ("popo_slugger", "sprPopoSlugger"),
                               ("energy_baton", "sprEnergyBaton"),
                               ("popo_heavy_gun", "sprPopoHeavyGun"),
                               ("popo_plasma_minigun", "sprPopoPlasmaMinigun"),
                               ("jungle_bandit_gun", "sprJungleBanditGun"),
                               ("molefish_gun", "sprMolefishGun"),
                               ("molesarge_gun", "sprMolesargeGun")):
            paths, reason = png_frames(sprite)
            if not paths:
                paths = [OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"]
                placeholder(paths[0], len(sprite))
                enemy_missing.append((suffix, "effect_or_weapon", sprite, reason or "source frames unavailable"))
            elif any("missing.png" in path.name for path in paths):
                enemy_missing.append((suffix, "effect_or_weapon", sprite, "missing source frame replaced by visible placeholder"))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            row[f"{suffix}_origin"] = sprite_origin(sprite)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                frames.append(dest)
        # Pack area-specific enemy ability sprites only into their home area atlases
        # so large atlases (e.g. Area 5 Frozen City) stay comfortably within 1024x1024.
        area_specific_fx = []
        if area_id == 2:
            area_specific_fx.extend((("toxic_gas", "sprToxicGas"), ("flak_bullet", "sprEFlak")))
        if area_id == 4:
            area_specific_fx.append(("enemy_lightning", "sprLightning"))
        if area_id == 6:
            area_specific_fx.extend((("necro_gun", "sprNecrogun"), ("revive_circle", "sprNecroReviveArea")))
        if area_id == 3:
            area_specific_fx.extend((("raven_lift", "sprRavenLift"), ("raven_fly", "sprRavenFly"), ("raven_land", "sprRavenLand"), ("trap_fire", "sprTrapFire")))
        if area_id in (0, 7, 100, 106):
            area_specific_fx.extend((("popo_explo", "sprPopoExplo"), ("idpd_portal", "sprIDPDPortalCharge"), ("idpd_portal_close", "sprIDPDPortalClose")))
        if area_id == 100:
            area_specific_fx.append(("big_guardian_bullet", "sprBigGuardianBullet"))
        if area_id == 106:
            area_specific_fx.extend((("popo_freak_gun", "sprPopoFreakGun"), ("inspector_control", "sprInspectorControl")))
        area_specific_fx.extend((("health_bar", "sprHealthBar"), ("health_fill", "sprHealthFill")))
        if area_id != 5:
            area_specific_fx.append(("exploder_explo", "sprExploderExplo"))
        for suffix, sprite in area_specific_fx:
            paths, reason = png_frames(sprite)
            if suffix == "health_fill" and len(paths) > 3:
                paths = paths[:3]  # frames 0=white flash, 1=HP fill, 2=trailing dmg fill
            if not paths:
                paths = [OUT_SPRITES / f"area_{area_id}_{suffix}_placeholder.png"]
                placeholder(paths[0], len(sprite))
                enemy_missing.append((suffix, "effect_or_weapon", sprite, reason or "source frames unavailable"))
            row[f"{suffix}_frame"] = len(frames)
            row[f"{suffix}_count"] = len(paths)
            row[f"{suffix}_origin"] = sprite_origin(sprite)
            for frame_index, src in enumerate(paths):
                dest = OUT_SPRITES / f"area_{area_id}_{suffix}_{frame_index}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                frames.append(dest)
        row["enemy_entries"] = enemy_entries
        atlas_name = f"nt3ds_area_{area_id}.t3s"
        atlas_path = OUT_GFX / atlas_name
        text = ("--atlas -f rgba4444 -z auto\n" +
                "\n".join(f"nt3ds_area_sprites/{path.name}" for path in frames) + "\n")
        if not atlas_path.is_file() or atlas_path.read_text(encoding="utf-8") != text:
            atlas_path.write_text(text, encoding="utf-8", newline="\n")
        atlases.append(atlas_name)
        if split_world:
            world_atlas_name = f"nt3ds_world_{area_id}.t3s"
            world_atlas_path = OUT_GFX / world_atlas_name
            wtext = ("--atlas -f rgba4444 -z auto\n" +
                     "\n".join(f"nt3ds_area_sprites/{path.name}" for path in world_frames) + "\n")
            if not world_atlas_path.is_file() or world_atlas_path.read_text(encoding="utf-8") != wtext:
                world_atlas_path.write_text(wtext, encoding="utf-8", newline="\n")
            atlases.append(world_atlas_name)
        entries.append(row)

    # Build shared playable character animation atlas (all 12 mutants: Idle/Walk/Hurt/Dead)
    char_frames: list[Path] = []
    char_entries: list[dict] = []
    for race_id in range(1, 13):
        ce: dict = {"race_id": race_id}
        for state_key, suffix in (("idle", "Idle"), ("walk", "Walk"), ("hurt", "Hurt"), ("dead", "Dead")):
            spr_name = f"sprMutant{race_id}{suffix}"
            paths, reason = png_frames(spr_name)
            if not paths:
                paths = [OUT_SPRITES / f"char_{race_id}_{state_key}_placeholder.png"]
                placeholder(paths[0], race_id * 13 + len(state_key))
                missing.append((spr_name, reason or "missing character sprite"))
            ce[f"{state_key}_frame"] = len(char_frames)
            ce[f"{state_key}_count"] = len(paths)
            ce[f"{state_key}_origin"] = sprite_origin(spr_name)
            for idx, src in enumerate(paths):
                dest = OUT_SPRITES / f"char_{race_id}_{state_key}_{idx}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                char_frames.append(dest)
        char_entries.append(ce)
    # Pack original GML sprCrosshair (TopCont/Draw_0.gml:66) into shared characters atlas
    ch_paths, ch_reason = png_frames("sprCrosshair")
    ch_frame = len(char_frames)
    ch_count = 0
    ch_origin = sprite_origin("sprCrosshair")
    if ch_paths:
        src = ch_paths[0]
        dest = OUT_SPRITES / "ui_crosshair_0.png"
        if not dest.is_file() or dest.read_bytes() != src.read_bytes():
            dest.write_bytes(src.read_bytes())
        char_frames.append(dest)
        ch_count = 1
    else:
        missing.append(("sprCrosshair", ch_reason or "missing crosshair sprite"))
    (OUT_GFX / "nt3ds_characters.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in char_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_characters.t3s")

    # Build character select UI atlas (sprCharSelect icons 1..12, sprCharSplat, sprBigPortrait 1..12)
    cs_frames: list[Path] = []
    cs_icons_paths, _ = png_frames("sprCharSelect")
    cs_icon_frame = len(cs_frames)
    cs_icon_count = 0
    for race_id in range(1, 13):
        src = cs_icons_paths[race_id] if race_id < len(cs_icons_paths) else None
        dest = OUT_SPRITES / f"cs_icon_{race_id}.png"
        if src is None:
            placeholder(dest, race_id + 100)
            missing.append(("sprCharSelect", f"missing frame {race_id}"))
        elif not dest.is_file() or dest.read_bytes() != src.read_bytes():
            dest.write_bytes(src.read_bytes())
        cs_frames.append(dest)
        cs_icon_count += 1
    cs_splat_paths, _ = png_frames("sprCharSplat")
    cs_splat_frame = len(cs_frames)
    dest_splat = OUT_SPRITES / "cs_splat_0.png"
    if cs_splat_paths:
        if not dest_splat.is_file() or dest_splat.read_bytes() != cs_splat_paths[0].read_bytes():
            dest_splat.write_bytes(cs_splat_paths[0].read_bytes())
    else:
        placeholder(dest_splat, 200)
        missing.append(("sprCharSplat", "missing frame 0"))
    cs_frames.append(dest_splat)
    cs_port_paths, _ = png_frames("sprBigPortrait")
    cs_portrait_frame = len(cs_frames)
    cs_portrait_count = 0
    for race_id in range(1, 13):
        sub = (race_id - 1) * 2
        src = cs_port_paths[sub] if sub < len(cs_port_paths) else None
        dest = OUT_SPRITES / f"cs_portrait_{race_id}.png"
        if src is None:
            placeholder(dest, race_id + 300)
            missing.append(("sprBigPortrait", f"missing frame {sub}"))
        elif not dest.is_file() or dest.read_bytes() != src.read_bytes():
            dest.write_bytes(src.read_bytes())
        cs_frames.append(dest)
        cs_portrait_count += 1
    (OUT_GFX / "nt3ds_charselect.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in cs_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_charselect.t3s")

    header = """#ifndef NT_AREA_ATLASES_H
#define NT_AREA_ATLASES_H
#include <stddef.h>
#include <stdint.h>
typedef struct NtEnemyAtlasSprite {
    const char *name;
    uint16_t idle_frame, idle_count, walk_frame, walk_count, hurt_frame, hurt_count,
        dead_frame, dead_count, fire_frame, fire_count, tell_frame, tell_count;
    int16_t idle_origin_x, idle_origin_y;
    int16_t walk_origin_x, walk_origin_y;
    int16_t hurt_origin_x, hurt_origin_y;
    int16_t dead_origin_x, dead_origin_y;
    int16_t fire_origin_x, fire_origin_y, tell_origin_x, tell_origin_y;
} NtEnemyAtlasSprite;
typedef struct NtPropAtlasSprite {
    const char *name;
    uint16_t idle_frame, idle_count, hurt_frame, hurt_count, dead_frame, dead_count;
    int16_t idle_origin_x, idle_origin_y, hurt_origin_x, hurt_origin_y, dead_origin_x, dead_origin_y;
} NtPropAtlasSprite;
typedef struct NtAreaAtlas {
    int16_t area_id;
    const char *name;
    const char *romfs_path;
    const char *world_romfs_path;
    uint16_t floor_frame, floor_count;
    uint16_t floor_b_frame, floor_b_count;
    int16_t floor_b_origin_x, floor_b_origin_y;
    uint16_t snow_floor_frame, snow_floor_count;
    int16_t snow_floor_origin_x, snow_floor_origin_y;
    uint16_t detail_frame, detail_count;
    int16_t detail_origin_x, detail_origin_y;
    uint16_t corridor_decal_frame, corridor_decal_count;
    int16_t corridor_decal_origin_x, corridor_decal_origin_y;
    uint16_t top_decal_frame, top_decal_count;
    int16_t top_decal_origin_x, top_decal_origin_y;
    uint16_t scorch_frame, scorch_count;
    int16_t scorch_origin_x, scorch_origin_y;
    uint16_t soda_can_frame, soda_can_count;
    int16_t soda_can_origin_x, soda_can_origin_y;
    uint16_t carpet_frame, carpet_count;
    int16_t carpet_origin_x, carpet_origin_y;
    uint16_t wall_frame, wall_count;
    uint16_t wall_top_frame, wall_top_count;
    uint16_t wall_out_frame, wall_out_count;
    uint16_t wall_trans_frame, wall_trans_count;
    uint16_t floor_explo_frame, floor_explo_count;
    uint16_t debris_frame, debris_count;
    uint16_t player_frame;
    uint16_t bullet1_frame;
    uint16_t bullet2_frame;
    uint16_t bullet2_disappear_frame;
    uint16_t bullet2_disappear_count;
    uint16_t bullet_hit_frame, bullet_hit_count;
    uint16_t shell_casing_frame, shell_casing_count;
    uint16_t pickup_health_frame, pickup_health_count;
    uint16_t pickup_ammo_frame, pickup_ammo_count;
    uint16_t pickup_fade_frame, pickup_fade_count;
    uint16_t portal_spawn_frame, portal_spawn_count;
    uint16_t portal_idle_frame, portal_idle_count;
    uint16_t portal_disappear_frame, portal_disappear_count;
    int16_t shell_casing_origin_x, shell_casing_origin_y;
    int16_t bullet_hit_origin_x, bullet_hit_origin_y;
    int16_t pickup_health_origin_x, pickup_health_origin_y;
    int16_t pickup_ammo_origin_x, pickup_ammo_origin_y;
    uint16_t player_walk_frame;
    uint16_t player_walk_count;
    uint16_t player_hurt_frame;
    uint16_t player_hurt_count;
    uint16_t player_dead_frame;
    uint16_t player_dead_count;
    uint16_t ammo_bullet_frame, ammo_bullet_count, ammo_bullet_bg_frame, ammo_bullet_bg_count;
    uint16_t ammo_shell_frame, ammo_shell_count, ammo_shell_bg_frame, ammo_shell_bg_count;
    uint16_t ammo_bolt_frame, ammo_bolt_count, ammo_bolt_bg_frame, ammo_bolt_bg_count;
    uint16_t ammo_explosive_frame, ammo_explosive_count, ammo_explosive_bg_frame, ammo_explosive_bg_count;
    uint16_t ammo_energy_frame, ammo_energy_count, ammo_energy_bg_frame, ammo_energy_bg_count;
    uint16_t revolver_frame, revolver_count;
    uint16_t machinegun_frame, machinegun_count;
    uint16_t shotgun_frame, shotgun_count;
    uint16_t crossbow_frame, crossbow_count;
    uint16_t grenade_launcher_frame, grenade_launcher_count;
    uint16_t plasma_gun_frame, plasma_gun_count;
    uint16_t shovel_frame, shovel_count;
    int16_t revolver_origin_x, revolver_origin_y;
    int16_t machinegun_origin_x, machinegun_origin_y;
    int16_t shotgun_origin_x, shotgun_origin_y;
    int16_t crossbow_origin_x, crossbow_origin_y;
    int16_t grenade_launcher_origin_x, grenade_launcher_origin_y;
    int16_t plasma_gun_origin_x, plasma_gun_origin_y;
    int16_t shovel_origin_x, shovel_origin_y;
    uint16_t bolt_projectile_frame, bolt_projectile_count;
    uint16_t grenade_projectile_frame, grenade_projectile_count;
    uint16_t plasma_projectile_frame, plasma_projectile_count;
    uint16_t plasma_impact_frame, plasma_impact_count;
    uint16_t slash_projectile_frame, slash_projectile_count;
    uint16_t heavy_slash_projectile_frame, heavy_slash_projectile_count;
    uint16_t enemy_projectile1_frame, enemy_projectile1_count;
    uint16_t enemy_projectile2_frame, enemy_projectile2_count;
    uint16_t enemy_projectile3_frame, enemy_projectile3_count;
    uint16_t enemy_projectile4_frame, enemy_projectile4_count;
    uint16_t enemy_fired_maggot_frame, enemy_fired_maggot_count;
    uint16_t enemy_idpd_bullet_frame, enemy_idpd_bullet_count;
    uint16_t enemy_popo_slug_frame, enemy_popo_slug_count;
    uint16_t enemy_popo_plasma_frame, enemy_popo_plasma_count;
    uint16_t enemy_jock_rocket_frame, enemy_jock_rocket_count;
    uint16_t enemy_gold_rocket_frame, enemy_gold_rocket_count;
    uint16_t enemy_popo_rocket_frame, enemy_popo_rocket_count;
    uint16_t enemy_fireball_frame, enemy_fireball_count;
    uint16_t enemy_guardian_bullet_frame, enemy_guardian_bullet_count;
    uint16_t enemy_explo_guardian_bullet_frame, enemy_explo_guardian_bullet_count;
    uint16_t enemy_laser_frame, enemy_laser_count;
    uint16_t enemy_car_throw_frame, enemy_car_throw_count;
    uint16_t enemy_red_car_throw_frame, enemy_red_car_throw_count;
    uint16_t enemy_popo_shield_frame, enemy_popo_shield_count;
    uint16_t enemy_elite_shield_frame, enemy_elite_shield_count;
    uint16_t enemy_popo_slash_frame, enemy_popo_slash_count;
    uint16_t bandit_gun_frame, bandit_gun_count, sniper_gun_frame, sniper_gun_count;
    uint16_t melee_weapon_frame, melee_weapon_count, melee_warning_frame, melee_warning_count;
    uint16_t sniper_explosion_frame, sniper_explosion_count;
    uint16_t popo_nade_frame, popo_nade_count;
    uint16_t flak_cannon_frame, flak_cannon_count, raven_gun_frame, raven_gun_count;
    uint16_t popo_gun_frame, popo_gun_count, elite_popo_gun_frame, elite_popo_gun_count;
    uint16_t popo_slugger_frame, popo_slugger_count, energy_baton_frame, energy_baton_count;
    uint16_t popo_heavy_gun_frame, popo_heavy_gun_count, popo_plasma_minigun_frame, popo_plasma_minigun_count;
    uint16_t jungle_bandit_gun_frame, jungle_bandit_gun_count;
    uint16_t molefish_gun_frame, molefish_gun_count, molesarge_gun_frame, molesarge_gun_count;
    uint16_t necro_gun_frame, necro_gun_count, revive_circle_frame, revive_circle_count;
    uint16_t raven_lift_frame, raven_lift_count, raven_fly_frame, raven_fly_count, raven_land_frame, raven_land_count;
    uint16_t toxic_gas_frame, toxic_gas_count, popo_explo_frame, popo_explo_count;
    uint16_t idpd_portal_frame, idpd_portal_count, idpd_portal_close_frame, idpd_portal_close_count;
    uint16_t flak_bullet_frame, flak_bullet_count, big_guardian_bullet_frame, big_guardian_bullet_count;
    uint16_t popo_freak_gun_frame, popo_freak_gun_count, inspector_control_frame, inspector_control_count;
    uint16_t health_bar_frame, health_bar_count, health_fill_frame, health_fill_count;
    uint16_t exploder_explo_frame, exploder_explo_count;
    uint16_t enemy_lightning_frame, enemy_lightning_count;
    uint16_t trap_fire_frame, trap_fire_count;
    int16_t popo_freak_gun_origin_x, popo_freak_gun_origin_y;
    int16_t bandit_gun_origin_x, bandit_gun_origin_y;
    int16_t sniper_gun_origin_x, sniper_gun_origin_y;
    int16_t melee_weapon_origin_x, melee_weapon_origin_y;
    int16_t flak_cannon_origin_x, flak_cannon_origin_y, raven_gun_origin_x, raven_gun_origin_y;
    int16_t popo_gun_origin_x, popo_gun_origin_y, elite_popo_gun_origin_x, elite_popo_gun_origin_y;
    int16_t popo_slugger_origin_x, popo_slugger_origin_y, energy_baton_origin_x, energy_baton_origin_y;
    int16_t popo_heavy_gun_origin_x, popo_heavy_gun_origin_y, popo_plasma_minigun_origin_x, popo_plasma_minigun_origin_y;
    int16_t jungle_bandit_gun_origin_x, jungle_bandit_gun_origin_y;
    int16_t molefish_gun_origin_x, molefish_gun_origin_y, molesarge_gun_origin_x, molesarge_gun_origin_y;
    int16_t necro_gun_origin_x, necro_gun_origin_y, revive_circle_origin_x, revive_circle_origin_y;
    uint16_t chest_weapon_frame, chest_weapon_count, chest_weapon_big_frame, chest_weapon_big_count,
        chest_cursed_frame, chest_cursed_count, chest_cursed_big_frame, chest_cursed_big_count,
        chest_ammo_frame, chest_ammo_count, chest_ammo_mystery_frame, chest_ammo_mystery_count,
        chest_health_frame, chest_health_count, chest_giant_weapon_frame, chest_giant_weapon_count,
        mimic_frame, mimic_count, wep_mimic_frame, wep_mimic_count, super_mimic_frame, super_mimic_count,
        chest_weapon_open_frame, chest_weapon_open_count, chest_weapon_big_open_frame, chest_weapon_big_open_count,
        chest_cursed_open_frame, chest_cursed_open_count, chest_cursed_big_open_frame, chest_cursed_big_open_count,
        chest_ammo_open_frame, chest_ammo_open_count, chest_ammo_mystery_open_frame, chest_ammo_mystery_open_count,
        chest_health_open_frame, chest_health_open_count, chest_giant_weapon_open_frame, chest_giant_weapon_open_count,
        chest_fx_open_frame, chest_fx_open_count;
    int16_t chest_weapon_origin_x, chest_weapon_origin_y, chest_weapon_big_origin_x, chest_weapon_big_origin_y,
        chest_cursed_origin_x, chest_cursed_origin_y, chest_cursed_big_origin_x, chest_cursed_big_origin_y,
        chest_ammo_origin_x, chest_ammo_origin_y, chest_ammo_mystery_origin_x, chest_ammo_mystery_origin_y,
        chest_health_origin_x, chest_health_origin_y, chest_giant_weapon_origin_x, chest_giant_weapon_origin_y,
        chest_fx_open_origin_x, chest_fx_open_origin_y,
        mimic_origin_x, mimic_origin_y, wep_mimic_origin_x, wep_mimic_origin_y,
        super_mimic_origin_x, super_mimic_origin_y;
    NtEnemyAtlasSprite mimic_sprites[3];
    uint16_t enemy_sprite_offset, enemy_sprite_count;
    uint16_t prop_sprite_offset, prop_sprite_count;
} NtAreaAtlas;
typedef struct NtCharacterAtlasSprite {
    uint8_t race_id;
    uint16_t idle_frame, idle_count, walk_frame, walk_count, hurt_frame, hurt_count, dead_frame, dead_count;
    int16_t idle_origin_x, idle_origin_y, walk_origin_x, walk_origin_y, hurt_origin_x, hurt_origin_y, dead_origin_x, dead_origin_y;
} NtCharacterAtlasSprite;
typedef struct NtCharSelectAtlas {
    const char *characters_romfs_path;
    const char *charselect_romfs_path;
    uint16_t icon_frame, icon_count;
    uint16_t splat_frame;
    uint16_t portrait_frame, portrait_count;
    uint16_t crosshair_frame, crosshair_count;
    int16_t crosshair_origin_x, crosshair_origin_y;
} NtCharSelectAtlas;
extern const NtAreaAtlas nt_area_atlases[];
extern const size_t nt_area_atlas_count;
extern const NtEnemyAtlasSprite nt_area1_enemy_sprites[];
extern const size_t nt_area1_enemy_sprite_count;
extern const NtEnemyAtlasSprite nt_world_enemy_sprites[];
extern const size_t nt_world_enemy_sprite_count;
extern const NtPropAtlasSprite nt_world_prop_sprites[];
extern const size_t nt_world_prop_sprite_count;
extern const NtCharacterAtlasSprite nt_character_sprites[];
extern const size_t nt_character_sprite_count;
extern const NtCharSelectAtlas nt_charselect_atlas;
const NtAreaAtlas *nt_area_atlas_find(int area_id);
const NtEnemyAtlasSprite *nt_area1_enemy_sprite_find(const char *name);
const NtEnemyAtlasSprite *nt_area_enemy_sprite_find(int area_id, const char *name);
const NtPropAtlasSprite *nt_area_prop_sprite_find(int area_id, const char *name);
const NtEnemyAtlasSprite *nt_area_mimic_sprite_find(int area_id, const char *name);
const NtCharacterAtlasSprite *nt_character_sprite_find(uint8_t race_id);
#endif
"""
    source_lines = ['#include "nt_area_atlases.h"', "#include <string.h>", ""]
    area1_enemies = next((row["enemy_entries"] for row in entries if row["area_id"] == 1), [])
    source_lines.append("const NtEnemyAtlasSprite nt_area1_enemy_sprites[] = {")
    for enemy in area1_enemies:
        source_lines.append(f'    {format_enemy_struct_literal(enemy)},')
    source_lines.extend(("};", "const size_t nt_area1_enemy_sprite_count = sizeof(nt_area1_enemy_sprites) / sizeof(nt_area1_enemy_sprites[0]);",
        "const NtEnemyAtlasSprite *nt_area1_enemy_sprite_find(const char *name)", "{", "    size_t i;",
        "    for (i = 0; i < nt_area1_enemy_sprite_count; ++i)",
        "        if (name && strcmp(nt_area1_enemy_sprites[i].name, name) == 0) return &nt_area1_enemy_sprites[i];",
        "    return 0;", "}"))
    world_offset = 0
    source_lines.append("const NtEnemyAtlasSprite nt_world_enemy_sprites[] = {")
    for row in entries:
        row["enemy_sprite_offset"] = world_offset
        row["enemy_sprite_count"] = len(row["enemy_entries"])
        for enemy in row["enemy_entries"]:
            source_lines.append(f'    {format_enemy_struct_literal(enemy)},')
            world_offset += 1
    source_lines.extend(("};", "const size_t nt_world_enemy_sprite_count = sizeof(nt_world_enemy_sprites) / sizeof(nt_world_enemy_sprites[0]);"))
    prop_offset = 0
    source_lines.append("const NtPropAtlasSprite nt_world_prop_sprites[] = {")
    for row in entries:
        row["prop_sprite_offset"] = prop_offset
        row["prop_sprite_count"] = len(row["prop_entries"])
        for pe in row["prop_entries"]:
            source_lines.append(
                f'    {{"{pe["name"]}", {pe["idle_frame"]}, {pe["idle_count"]}, '
                f'{pe["hurt_frame"]}, {pe["hurt_count"]}, {pe["dead_frame"]}, {pe["dead_count"]}, '
                f'{pe["idle_origin"][0]}, {pe["idle_origin"][1]}, '
                f'{pe["hurt_origin"][0]}, {pe["hurt_origin"][1]}, '
                f'{pe["dead_origin"][0]}, {pe["dead_origin"][1]}}},'
            )
            prop_offset += 1
    source_lines.extend(("};", "const size_t nt_world_prop_sprite_count = sizeof(nt_world_prop_sprites) / sizeof(nt_world_prop_sprites[0]);"))
    source_lines.extend(("", "const NtAreaAtlas nt_area_atlases[] = {"))
    for row in entries:
        mimic_literals = ", ".join(format_enemy_struct_literal(m) for m in row["mimic_entries"])
        source_lines.append(
            f'    {{{row["area_id"]}, "{row["name"]}", "romfs:/gfx/nt3ds_area_{row["area_id"]}.t3x", {row["world_romfs_path"]}, '
            f'{row["floor_frame"]}, {row["floor_count"]}, '
            f'{row["floor_b_frame"]}, {row["floor_b_count"]}, '
            f'{row["floor_b_origin"][0]}, {row["floor_b_origin"][1]}, '
            f'{row["snow_floor_frame"]}, {row["snow_floor_count"]}, '
            f'{row["snow_floor_origin"][0]}, {row["snow_floor_origin"][1]}, '
            f'{row["detail_frame"]}, {row["detail_count"]}, '
            f'{row["detail_origin"][0]}, {row["detail_origin"][1]}, '
            f'{row["corridor_decal_frame"]}, {row["corridor_decal_count"]}, '
            f'{row["corridor_decal_origin"][0]}, {row["corridor_decal_origin"][1]}, '
            f'{row["top_decal_frame"]}, {row["top_decal_count"]}, '
            f'{row["top_decal_origin"][0]}, {row["top_decal_origin"][1]}, '
            f'{row["scorch_frame"]}, {row["scorch_count"]}, '
            f'{row["scorch_origin"][0]}, {row["scorch_origin"][1]}, '
            f'{row["soda_can_frame"]}, {row["soda_can_count"]}, '
            f'{row["soda_can_origin"][0]}, {row["soda_can_origin"][1]}, '
            f'{row["carpet_frame"]}, {row["carpet_count"]}, '
            f'{row["carpet_origin"][0]}, {row["carpet_origin"][1]}, '
            f'{row["wall_frame"]}, {row["wall_count"]}, '
            f'{row["wall_top_frame"]}, {row["wall_top_count"]}, '
            f'{row["wall_out_frame"]}, {row["wall_out_count"]}, '
            f'{row["wall_trans_frame"]}, {row["wall_trans_count"]}, '
            f'{row["floor_explo_frame"]}, {row["floor_explo_count"]}, '
            f'{row["debris_frame"]}, {row["debris_count"]}, '
            f'{row["player_frame"]}, {row["bullet1_frame"]}, {row["bullet2_frame"]}, '
            f'{row["bullet2_disappear_frame"]}, {row["bullet2_disappear_count"]}, '
            f'{row["bullet_hit_frame"]}, {row["bullet_hit_count"]}, '
            f'{row["shell_casing_frame"]}, {row["shell_casing_count"]}, '
            f'{row["pickup_health_frame"]}, {row["pickup_health_count"]}, '
            f'{row["pickup_ammo_frame"]}, {row["pickup_ammo_count"]}, '
            f'{row["pickup_fade_frame"]}, {row["pickup_fade_count"]}, '
            f'{row["portal_spawn_frame"]}, {row["portal_spawn_count"]}, '
            f'{row["portal_idle_frame"]}, {row["portal_idle_count"]}, '
            f'{row["portal_disappear_frame"]}, {row["portal_disappear_count"]}, '
            f'{row["shell_casing_origin"][0]}, {row["shell_casing_origin"][1]}, '
            f'{row["bullet_hit_origin"][0]}, {row["bullet_hit_origin"][1]}, '
            f'{row["pickup_health_origin"][0]}, {row["pickup_health_origin"][1]}, '
            f'{row["pickup_ammo_origin"][0]}, {row["pickup_ammo_origin"][1]}, '
            f'{row["player_walk_frame"]}, {row["player_walk_count"]}, '
            f'{row["player_hurt_frame"]}, {row["player_hurt_count"]}, '
            f'{row["player_dead_frame"]}, {row["player_dead_count"]}, '
            f'{row["ammo_bullet_frame"]}, {row["ammo_bullet_count"]}, {row["ammo_bullet_bg_frame"]}, {row["ammo_bullet_bg_count"]}, '
            f'{row["ammo_shell_frame"]}, {row["ammo_shell_count"]}, {row["ammo_shell_bg_frame"]}, {row["ammo_shell_bg_count"]}, '
            f'{row["ammo_bolt_frame"]}, {row["ammo_bolt_count"]}, {row["ammo_bolt_bg_frame"]}, {row["ammo_bolt_bg_count"]}, '
            f'{row["ammo_explosive_frame"]}, {row["ammo_explosive_count"]}, {row["ammo_explosive_bg_frame"]}, {row["ammo_explosive_bg_count"]}, '
            f'{row["ammo_energy_frame"]}, {row["ammo_energy_count"]}, {row["ammo_energy_bg_frame"]}, {row["ammo_energy_bg_count"]}, '
            f'{row["revolver_frame"]}, {row["revolver_count"]}, '
            f'{row["machinegun_frame"]}, {row["machinegun_count"]}, '
            f'{row["shotgun_frame"]}, {row["shotgun_count"]}, '
            f'{row["crossbow_frame"]}, {row["crossbow_count"]}, '
            f'{row["grenade_launcher_frame"]}, {row["grenade_launcher_count"]}, '
            f'{row["plasma_gun_frame"]}, {row["plasma_gun_count"]}, '
            f'{row["shovel_frame"]}, {row["shovel_count"]}, '
            f'{row["revolver_origin"][0]}, {row["revolver_origin"][1]}, '
            f'{row["machinegun_origin"][0]}, {row["machinegun_origin"][1]}, '
            f'{row["shotgun_origin"][0]}, {row["shotgun_origin"][1]}, '
            f'{row["crossbow_origin"][0]}, {row["crossbow_origin"][1]}, '
            f'{row["grenade_launcher_origin"][0]}, {row["grenade_launcher_origin"][1]}, '
            f'{row["plasma_gun_origin"][0]}, {row["plasma_gun_origin"][1]}, '
            f'{row["shovel_origin"][0]}, {row["shovel_origin"][1]}, '
            f'{row["bolt_projectile_frame"]}, {row["bolt_projectile_count"]}, '
            f'{row["grenade_projectile_frame"]}, {row["grenade_projectile_count"]}, '
            f'{row["plasma_projectile_frame"]}, {row["plasma_projectile_count"]}, '
            f'{row["plasma_impact_frame"]}, {row["plasma_impact_count"]}, '
            f'{row["slash_projectile_frame"]}, {row["slash_projectile_count"]}, '
            f'{row["heavy_slash_projectile_frame"]}, {row["heavy_slash_projectile_count"]}, '
            f'{row.get("EnemyBullet1_frame", 0)}, {row.get("EnemyBullet1_count", 0)}, '
            f'{row.get("EnemyBullet2_frame", 0)}, {row.get("EnemyBullet2_count", 0)}, '
            f'{row.get("EnemyBullet3_frame", 0)}, {row.get("EnemyBullet3_count", 0)}, '
            f'{row.get("EnemyBullet4_frame", 0)}, {row.get("EnemyBullet4_count", 0)}, '
            f'{row.get("FiredMaggot_frame", 0)}, {row.get("FiredMaggot_count", 0)}, '
            f'{row.get("IDPDBullet_frame", 0)}, {row.get("IDPDBullet_count", 0)}, '
            f'{row.get("PopoSlug_frame", 0)}, {row.get("PopoSlug_count", 0)}, '
            f'{row.get("PopoPlasma_frame", 0)}, {row.get("PopoPlasma_count", 0)}, '
            f'{row.get("JockRocket_frame", 0)}, {row.get("JockRocket_count", 0)}, '
            f'{row.get("GoldRocket_frame", 0)}, {row.get("GoldRocket_count", 0)}, '
            f'{row.get("PopoRocket_frame", 0)}, {row.get("PopoRocket_count", 0)}, '
            f'{row.get("Fireball_frame", 0)}, {row.get("Fireball_count", 0)}, '
            f'{row.get("GuardianBullet_frame", 0)}, {row.get("GuardianBullet_count", 0)}, '
            f'{row.get("ExploguardianBullet_frame", 0)}, {row.get("ExploguardianBullet_count", 0)}, '
            f'{row.get("EnemyLaser_frame", 0)}, {row.get("EnemyLaser_count", 0)}, '
            f'{row.get("CarThrow_frame", 0)}, {row.get("CarThrow_count", 0)}, '
            f'{row.get("RedCarThrow_frame", 0)}, {row.get("RedCarThrow_count", 0)}, '
            f'{row.get("PopoShield_frame", 0)}, {row.get("PopoShield_count", 0)}, '
            f'{row.get("EliteShield_frame", 0)}, {row.get("EliteShield_count", 0)}, '
            f'{row.get("PopoSlash_frame", 0)}, {row.get("PopoSlash_count", 0)}, '
            f'{row.get("bandit_gun_frame", 0)}, {row.get("bandit_gun_count", 0)}, '
            f'{row.get("sniper_gun_frame", 0)}, {row.get("sniper_gun_count", 0)}, '
            f'{row.get("melee_weapon_frame", 0)}, {row.get("melee_weapon_count", 0)}, '
            f'{row.get("melee_warning_frame", 0)}, {row.get("melee_warning_count", 0)}, '
            f'{row.get("sniper_explosion_frame", 0)}, {row.get("sniper_explosion_count", 0)}, '
            f'{row.get("popo_nade_frame", 0)}, {row.get("popo_nade_count", 0)}, '
            f'{row.get("flak_cannon_frame", 0)}, {row.get("flak_cannon_count", 0)}, '
            f'{row.get("raven_gun_frame", 0)}, {row.get("raven_gun_count", 0)}, '
            f'{row.get("popo_gun_frame", 0)}, {row.get("popo_gun_count", 0)}, '
            f'{row.get("elite_popo_gun_frame", 0)}, {row.get("elite_popo_gun_count", 0)}, '
            f'{row.get("popo_slugger_frame", 0)}, {row.get("popo_slugger_count", 0)}, '
            f'{row.get("energy_baton_frame", 0)}, {row.get("energy_baton_count", 0)}, '
            f'{row.get("popo_heavy_gun_frame", 0)}, {row.get("popo_heavy_gun_count", 0)}, '
            f'{row.get("popo_plasma_minigun_frame", 0)}, {row.get("popo_plasma_minigun_count", 0)}, '
            f'{row.get("jungle_bandit_gun_frame", 0)}, {row.get("jungle_bandit_gun_count", 0)}, '
            f'{row.get("molefish_gun_frame", 0)}, {row.get("molefish_gun_count", 0)}, '
            f'{row.get("molesarge_gun_frame", 0)}, {row.get("molesarge_gun_count", 0)}, '
            f'{row.get("necro_gun_frame", 0)}, {row.get("necro_gun_count", 0)}, '
            f'{row.get("revive_circle_frame", 0)}, {row.get("revive_circle_count", 0)}, '
            f'{row.get("raven_lift_frame", 0)}, {row.get("raven_lift_count", 0)}, '
            f'{row.get("raven_fly_frame", 0)}, {row.get("raven_fly_count", 0)}, '
            f'{row.get("raven_land_frame", 0)}, {row.get("raven_land_count", 0)}, '
            f'{row.get("toxic_gas_frame", 0)}, {row.get("toxic_gas_count", 0)}, '
            f'{row.get("popo_explo_frame", 0)}, {row.get("popo_explo_count", 0)}, '
            f'{row.get("idpd_portal_frame", 0)}, {row.get("idpd_portal_count", 0)}, '
            f'{row.get("idpd_portal_close_frame", 0)}, {row.get("idpd_portal_close_count", 0)}, '
            f'{row.get("flak_bullet_frame", 0)}, {row.get("flak_bullet_count", 0)}, '
            f'{row.get("big_guardian_bullet_frame", 0)}, {row.get("big_guardian_bullet_count", 0)}, '
            f'{row.get("popo_freak_gun_frame", 0)}, {row.get("popo_freak_gun_count", 0)}, '
            f'{row.get("inspector_control_frame", 0)}, {row.get("inspector_control_count", 0)}, '
            f'{row.get("health_bar_frame", 0)}, {row.get("health_bar_count", 0)}, '
            f'{row.get("health_fill_frame", 0)}, {row.get("health_fill_count", 0)}, '
            f'{row.get("exploder_explo_frame", 0)}, {row.get("exploder_explo_count", 0)}, '
            f'{row.get("enemy_lightning_frame", 0)}, {row.get("enemy_lightning_count", 0)}, '
            f'{row.get("trap_fire_frame", 0)}, {row.get("trap_fire_count", 0)}, '
            f'{row.get("popo_freak_gun_origin", (0, 0))[0]}, {row.get("popo_freak_gun_origin", (0, 0))[1]}, '
            f'{row.get("bandit_gun_origin", (0, 0))[0]}, {row.get("bandit_gun_origin", (0, 0))[1]}, '
            f'{row.get("sniper_gun_origin", (0, 0))[0]}, {row.get("sniper_gun_origin", (0, 0))[1]}, '
            f'{row.get("melee_weapon_origin", (0, 0))[0]}, {row.get("melee_weapon_origin", (0, 0))[1]}, '
            f'{row.get("flak_cannon_origin", (0, 0))[0]}, {row.get("flak_cannon_origin", (0, 0))[1]}, '
            f'{row.get("raven_gun_origin", (0, 0))[0]}, {row.get("raven_gun_origin", (0, 0))[1]}, '
            f'{row.get("popo_gun_origin", (0, 0))[0]}, {row.get("popo_gun_origin", (0, 0))[1]}, '
            f'{row.get("elite_popo_gun_origin", (0, 0))[0]}, {row.get("elite_popo_gun_origin", (0, 0))[1]}, '
            f'{row.get("popo_slugger_origin", (0, 0))[0]}, {row.get("popo_slugger_origin", (0, 0))[1]}, '
            f'{row.get("energy_baton_origin", (0, 0))[0]}, {row.get("energy_baton_origin", (0, 0))[1]}, '
            f'{row.get("popo_heavy_gun_origin", (0, 0))[0]}, {row.get("popo_heavy_gun_origin", (0, 0))[1]}, '
            f'{row.get("popo_plasma_minigun_origin", (0, 0))[0]}, {row.get("popo_plasma_minigun_origin", (0, 0))[1]}, '
            f'{row.get("jungle_bandit_gun_origin", (0, 0))[0]}, {row.get("jungle_bandit_gun_origin", (0, 0))[1]}, '
            f'{row.get("molefish_gun_origin", (0, 0))[0]}, {row.get("molefish_gun_origin", (0, 0))[1]}, '
            f'{row.get("molesarge_gun_origin", (0, 0))[0]}, {row.get("molesarge_gun_origin", (0, 0))[1]}, '
            f'{row.get("necro_gun_origin", (0, 0))[0]}, {row.get("necro_gun_origin", (0, 0))[1]}, '
            f'{row.get("revive_circle_origin", (0, 0))[0]}, {row.get("revive_circle_origin", (0, 0))[1]}, '
            f'{row["chest_weapon_frame"]}, {row["chest_weapon_count"]}, {row["chest_weapon_big_frame"]}, {row["chest_weapon_big_count"]}, '
            f'{row["chest_cursed_frame"]}, {row["chest_cursed_count"]}, {row["chest_cursed_big_frame"]}, {row["chest_cursed_big_count"]}, '
            f'{row["chest_ammo_frame"]}, {row["chest_ammo_count"]}, {row["chest_ammo_mystery_frame"]}, {row["chest_ammo_mystery_count"]}, '
            f'{row["chest_health_frame"]}, {row["chest_health_count"]}, {row["chest_giant_weapon_frame"]}, {row["chest_giant_weapon_count"]}, '
            f'{row["mimic_frame"]}, {row["mimic_count"]}, {row["wep_mimic_frame"]}, {row["wep_mimic_count"]}, {row["super_mimic_frame"]}, {row["super_mimic_count"]}, '
            f'{row["chest_weapon_open_frame"]}, {row["chest_weapon_open_count"]}, '
            f'{row["chest_weapon_big_open_frame"]}, {row["chest_weapon_big_open_count"]}, '
            f'{row["chest_cursed_open_frame"]}, {row["chest_cursed_open_count"]}, '
            f'{row["chest_cursed_big_open_frame"]}, {row["chest_cursed_big_open_count"]}, '
            f'{row["chest_ammo_open_frame"]}, {row["chest_ammo_open_count"]}, '
            f'{row["chest_ammo_mystery_open_frame"]}, {row["chest_ammo_mystery_open_count"]}, '
            f'{row["chest_health_open_frame"]}, {row["chest_health_open_count"]}, '
            f'{row["chest_giant_weapon_open_frame"]}, {row["chest_giant_weapon_open_count"]}, '
            f'{row["chest_fx_open_frame"]}, {row["chest_fx_open_count"]}, '
            f'{row["chest_weapon_origin"][0]}, {row["chest_weapon_origin"][1]}, '
            f'{row["chest_weapon_big_origin"][0]}, {row["chest_weapon_big_origin"][1]}, '
            f'{row["chest_cursed_origin"][0]}, {row["chest_cursed_origin"][1]}, '
            f'{row["chest_cursed_big_origin"][0]}, {row["chest_cursed_big_origin"][1]}, '
            f'{row["chest_ammo_origin"][0]}, {row["chest_ammo_origin"][1]}, '
            f'{row["chest_ammo_mystery_origin"][0]}, {row["chest_ammo_mystery_origin"][1]}, '
            f'{row["chest_health_origin"][0]}, {row["chest_health_origin"][1]}, '
            f'{row["chest_giant_weapon_origin"][0]}, {row["chest_giant_weapon_origin"][1]}, '
            f'{row["chest_fx_open_origin"][0]}, {row["chest_fx_open_origin"][1]}, '
            f'{row["mimic_origin"][0]}, {row["mimic_origin"][1]}, '
            f'{row["wep_mimic_origin"][0]}, {row["wep_mimic_origin"][1]}, '
            f'{row["super_mimic_origin"][0]}, {row["super_mimic_origin"][1]}, '
            f'{{{mimic_literals}}}, {row["enemy_sprite_offset"]}, {row["enemy_sprite_count"]}, {row["prop_sprite_offset"]}, {row["prop_sprite_count"]}}},')
    source_lines.extend((
        "};",
        "const size_t nt_area_atlas_count = sizeof(nt_area_atlases) / sizeof(nt_area_atlases[0]);",
        "const NtAreaAtlas *nt_area_atlas_find(int area_id)",
        "{",
        "    size_t i;",
        "    for (i = 0; i < nt_area_atlas_count; ++i)",
        "        if (nt_area_atlases[i].area_id == area_id) return &nt_area_atlases[i];",
        "    return 0;",
        "}",
        "const NtEnemyAtlasSprite *nt_area_enemy_sprite_find(int area_id, const char *name)",
        "{",
        "    const NtAreaAtlas *atlas = nt_area_atlas_find(area_id);",
        "    size_t i;",
        "    if (!atlas || !name) return 0;",
        "    for (i = 0; i < atlas->enemy_sprite_count; ++i) {",
        "        const NtEnemyAtlasSprite *e = &nt_world_enemy_sprites[atlas->enemy_sprite_offset + i];",
        "        if (e->name && strcmp(e->name, name) == 0) return e;",
        "    }",
        "    return 0;",
        "}",
        "const NtPropAtlasSprite *nt_area_prop_sprite_find(int area_id, const char *name)",
        "{",
        "    const NtAreaAtlas *atlas = nt_area_atlas_find(area_id);",
        "    size_t i;",
        "    if (!atlas || !name) return 0;",
        "    for (i = 0; i < atlas->prop_sprite_count; ++i) {",
        "        const NtPropAtlasSprite *p = &nt_world_prop_sprites[atlas->prop_sprite_offset + i];",
        "        if (p->name && strcmp(p->name, name) == 0) return p;",
        "    }",
        "    return 0;",
        "}",
        "const NtEnemyAtlasSprite *nt_area_mimic_sprite_find(int area_id, const char *name)",
        "{",
        "    const NtAreaAtlas *atlas = nt_area_atlas_find(area_id);",
        "    size_t i;",
        "    if (!atlas || !name) return 0;",
        "    for (i = 0; i < 3u; ++i)",
        "        if (atlas->mimic_sprites[i].name && strcmp(atlas->mimic_sprites[i].name, name) == 0)",
        "            return &atlas->mimic_sprites[i];",
        "    return 0;",
        "}",
        "const NtCharacterAtlasSprite nt_character_sprites[] = {",
        *[f'    {{{c["race_id"]}u, {c["idle_frame"]}, {c["idle_count"]}, {c["walk_frame"]}, {c["walk_count"]}, '
          f'{c["hurt_frame"]}, {c["hurt_count"]}, {c["dead_frame"]}, {c["dead_count"]}, '
          f'{c["idle_origin"][0]}, {c["idle_origin"][1]}, {c["walk_origin"][0]}, {c["walk_origin"][1]}, '
          f'{c["hurt_origin"][0]}, {c["hurt_origin"][1]}, {c["dead_origin"][0]}, {c["dead_origin"][1]}}},'
          for c in char_entries],
        "};",
        "const size_t nt_character_sprite_count = sizeof(nt_character_sprites) / sizeof(nt_character_sprites[0]);",
        f'const NtCharSelectAtlas nt_charselect_atlas = {{"romfs:/gfx/nt3ds_characters.t3x", "romfs:/gfx/nt3ds_charselect.t3x", {cs_icon_frame}, {cs_icon_count}, {cs_splat_frame}, {cs_portrait_frame}, {cs_portrait_count}, {ch_frame}, {ch_count}, {ch_origin[0]}, {ch_origin[1]}}};',
        "const NtCharacterAtlasSprite *nt_character_sprite_find(uint8_t race_id)",
        "{",
        "    size_t i;",
        "    for (i = 0; i < nt_character_sprite_count; ++i)",
        "        if (nt_character_sprites[i].race_id == race_id) return &nt_character_sprites[i];",
        "    return &nt_character_sprites[0];",
        "}",
        "",
    ))
    OUT_HEADER.parent.mkdir(parents=True, exist_ok=True)
    OUT_SOURCE.parent.mkdir(parents=True, exist_ok=True)
    OUT_HEADER.write_text(header, encoding="utf-8", newline="\n")
    OUT_SOURCE.write_text("\n".join(source_lines), encoding="utf-8", newline="\n")
    makefile = "GENERATED_AREA_GFXFILES := " + " ".join(atlases) + "\n"
    (OUT_GFX / "nt3ds_area_assets.mk").write_text(makefile, encoding="utf-8", newline="\n")
    (OUT_GFX / "nt3ds_area_assets.stamp").write_text("generated\n", encoding="utf-8")
    if missing:
        prior = AUDIT.read_text(encoding="utf-8-sig", errors="replace") if AUDIT.exists() else "# Asset audit\n"
        marker = "\n## Hito 2: tilesets ausentes\n"
        prior = prior.split(marker)[0].rstrip()
        lines = [marker.strip(), "", "Se generó placeholder magenta visible; no bloquea este hito porque el atlas de área sigue cargable.", ""]
        lines.extend(f"- `{name}` ({reason}) — tileset, no bloquea Hito 2 gracias al fallback." for name, reason in missing)
        AUDIT.write_text(prior + "\n" + "\n".join(lines) + "\n", encoding="utf-8")
    if enemy_missing:
        prior = AUDIT.read_text(encoding="utf-8-sig", errors="replace") if AUDIT.exists() else "# Asset audit\n"
        marker = "\n## Hito 4B: sprites de enemigos de área 1\n"
        prior = prior.split(marker)[0].rstrip()
        lines = [marker.strip(), "", "Sprites de animación/proyectiles que no se extrajeron; el pipeline inserta placeholder visible en el atlas de área 1.", ""]
        lines.extend(f"- `{enemy}` / {animation}: `{sprite}` — {reason}." for enemy, animation, sprite, reason in enemy_missing)
        AUDIT.write_text(prior + "\n" + "\n".join(lines) + "\n", encoding="utf-8")
    print(f"Generated {len(atlases)} area atlases; {len(missing) + len(enemy_missing)} source sprites replaced by placeholders.")


if __name__ == "__main__":
    main()
