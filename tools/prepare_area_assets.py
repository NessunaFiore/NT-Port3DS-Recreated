#!/usr/bin/env python3
"""Build one small floor/wall atlas per GML area; missing frames become placeholders."""
from __future__ import annotations

import json
import re
import struct
import zlib
from pathlib import Path

PORT_DIR = Path(__file__).resolve().parents[1]
WORKSPACE = PORT_DIR.parent
REPO = PORT_DIR / "ref"
MACROS = REPO / "scripts/macros_general/macros_general.gml"
SPRITES = REPO / "sprites"
SPRITES_V100_FALLBACKS = []  # everything comes from ref/sprites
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


def resolve_sprite_folder(sprite_name: str) -> Path:
    """AGENTS.md rule: check V99 (nt-recreated-public) first; if missing or has 0 PNGs, fallback to V100 (nt-recreated-public-rewrite)."""
    primary = SPRITES / sprite_name
    if primary.is_dir() and any(primary.glob("*.png")):
        return primary
    for fb_root in SPRITES_V100_FALLBACKS:
        cand = fb_root / sprite_name
        if cand.is_dir() and any(cand.glob("*.png")):
            return cand
    return primary


def first_png(sprite_name: str) -> tuple[Path | None, str]:
    folder = resolve_sprite_folder(sprite_name)
    metadata = folder / f"{sprite_name}.yy"
    if not metadata.is_file():
        return None, f"missing sprite metadata: {sprite_name}/{sprite_name}.yy"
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
    folder = resolve_sprite_folder(sprite_name)
    metadata = folder / f"{sprite_name}.yy"
    if not metadata.is_file():
        return [], f"missing sprite metadata: {sprite_name}/{sprite_name}.yy"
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
    metadata = resolve_sprite_folder(sprite_name) / f"{sprite_name}.yy"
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
    1: ["GoldScorpion", "RadMaggot", "Barrel", "RadChest", "RadChestBig", "RadMaggotChest", "HostileHorror", "TutorialTarget"],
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
        "extra": "sprSnowBotCarLift",
    },
    "SnowBotRedCar": {
        "idle": "sprSnowBotRedCarIdle",
        "walk": "sprSnowBotRedCarWalk",
        "hurt": "sprSnowBotRedCarHurt",
        "dead": "sprSnowBotDead",
        "fire": "sprSnowBotRedCarThrow",
        "extra": "sprSnowBotRedCarLift",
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
        "extra": "sprDogGuardianLand",
    },
    "Guardian": {
        "tell": "sprGuardianDisappear",
        "extra": "sprGuardianAppear",
    },
    "CrownGuardian": {
        "tell": "sprGuardianDisappear",
        "extra": "sprGuardianAppear",
    },
    "ExploGuardian": {
        "tell": "sprExploGuardianCharge",
        "extra": "sprExploGuardianChargeHurt",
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
        if "enemy" in chain or name in ENEMY_SPRITE_OVERRIDES or name in ("Barrel", "GoldBarrel", "ToxicBarrel", "RadChest", "RadChestBig", "RadMaggotChest", "SnowMan", "WaterMine", "TutorialTarget"):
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


EXTRA_FRAMES: list[Path] = []
EXTRA_SLOTS: dict[str, tuple[int, int]] = {}


def pack_extra(sprite_name: str) -> tuple[int, int]:
    """Add a sprite to the shared nt3ds_extra atlas once; returns (first frame, count)."""
    if sprite_name not in EXTRA_SLOTS:
        paths, _reason = png_frames(sprite_name)
        if not paths:
            paths = [OUT_SPRITES / f"extra_{sprite_name}_placeholder.png"]
            placeholder(paths[0], len(sprite_name))
        EXTRA_SLOTS[sprite_name] = (len(EXTRA_FRAMES), len(paths))
        for index, src in enumerate(paths):
            dest = OUT_SPRITES / f"extra_{sprite_name}_{index}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            EXTRA_FRAMES.append(dest)
    return EXTRA_SLOTS[sprite_name]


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
        if animation == "extra":
            entry["extra_frame"], entry["extra_count"] = pack_extra(sprite_name)
            entry["extra_origin"] = sprite_origin(sprite_name)
            continue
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
    # "extra" (appear / land / car lift / charge hurt) goes last in NtEnemyAtlasSprite.
    vals.extend((enemy.get("extra_frame", 0), enemy.get("extra_count", 0)))
    vals.extend(enemy.get("extra_origin", (0, 0)))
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
        ("TrapScorchMark",       "sprTrapScorchMark",       "sprTrapScorchMark",       "sprTrapScorchMark",       (3,)),
        ("Crystal",              "sprCrystalProp",          "sprCrystalPropHurt",      "sprCrystalPropDead",      (4,)),
        ("Cocoon",               "sprCocoon",               "sprCocoonHurt",           "sprCocoonDead",           (4,)),
        ("SnowMan",              "sprSnowMan",              "sprSnowManHurt",          "sprSnowManDead",          (5,)),
        ("FrozenCar",            "sprFrozenCar",            "sprFrozenCarHurt",        "sprScorchmark",           (5,)),
        ("SodaMachine",          "sprSodaMachine",          "sprSodaMachineHurt",      "sprSodaMachineDead",      (5,)),
        ("NewsStand",            "sprNewsStand",            "sprNewsStandHurt",        "sprNewsStandDead",        (5,)),
        ("StreetLight",          "sprStreetLight",          "sprStreetLightHurt",      "sprStreetLightDead",      (5,)),
        ("Hydrant",              "sprHydrant",              "sprHydrantHurt",          "sprHydrantDead",          (5,)),
        ("Icicle",               "sprIcicle",               "sprIcicleHurt",           "sprIcicleDead",           (5,)),
        ("Tube",                 "sprTube",                 "sprTubeHurt",             "sprTubeDead",             (6,)),
        ("MutantTube",           "sprMutantTube",           "sprMutantTubeHurt",       "sprMutantTubeDead",       (6,)),
        ("Server",               "sprServer",               "sprServerHurt",           "sprServerDead",           (6,)),
        ("Terminal",             "sprTerminal",             "sprTerminalHurt",         "sprTerminalDead",         (6,)),
        ("Pillar",               "sprNuclearPillar",        "sprNuclearPillarHurt",    "sprNuclearPillarDead",    (7,)),
        ("SmallGenerator",       "sprSmallGenerator",       "sprSmallGeneratorHurt",   "sprSmallGeneratorDead",   (7,)),
        ("ThroneStatue",         "sprThroneStatue",         "sprThroneStatue",         "sprThroneStatueDead",     (7,)),
        ("BigGeneratorInactive", "sprBigGeneratorInactive", "sprBigGeneratorInactive", "sprBigGeneratorDead",     (7,)),
        ("BigGenerator",         "sprBigGenerator",         "sprBigGeneratorHurt",     "sprBigGeneratorDead",     (7,)),
        ("Torch",                "sprTorch",                "sprTorchHurt",            "sprTorchDead",            (100,)),
        ("CrownPed",             "sprCrownPedIdle",         "sprCrownPedIdle",         "sprCrownPedIdle",         (100,)),
        ("VaultStatue",          "sprVaultStatue",          "sprVaultStatueHurt",      "sprVaultStatueDead",      (100,)),
        ("ProtoChest",           "sprProtoChest",           "sprProtoChest",           "sprProtoChestOpen",       (100,)),
        ("Anchor",               "sprAnchor",               "sprAnchorHurt",           "sprAnchorDead",           (101,)),
        ("WaterPlant",           "sprWaterPlant",           "sprWaterPlantHurt",       "sprWaterPlantDead",       (101,)),
        ("Coral",                "sprCoral",                "sprCoral",                "sprCoral",                (101,)),
        ("OasisBarrel",          "sprOasisBarrel",          "sprOasisBarrelHurt",      "sprOasisBarrelDead",      (101,)),
        ("WaterMine",            "sprWaterMine",            "sprWaterMineHurt",        "sprWaterMineDead",        (101,)),
        ("PizzaBox",             "sprPizzaBox",             "sprPizzaBoxHurt",         "sprPizzaBoxDead",         (102,)),
        ("MoneyPile",            "sprMoneyPile",            "sprMoneyPileHurt",        "sprMoneyPileDead",        (103, 107)),
        ("YVStatue",             "sprYVStatue",             "sprYVStatueHurt",         "sprYVStatueDead",         (103,)),
        ("GoldBarrel",           "sprGoldBarrel",           "sprGoldBarrelHurt",       "sprGoldBarrelDead",       (103,)),
        ("IceFlower",            "sprIceFlowerIdle",        "sprIceFlowerHurt",        "sprIceFlowerDead",        (5,)),
        ("BigFlower",            "sprBigFlowerIdle",        "sprBigFlowerHurt",        "sprBigFlowerDead",        (105,)),
        ("Bush",                 "sprBushIdle",             "sprBushHurt",             "sprBushDead",             (105,)),
        ("PlantPot",             "sprPlantPotIdle",         "sprPlantPotHurt",         "sprPlantPotDead",         (106,)),
        ("CarVenusFixed",        "sprVenusCarFixed",        "sprVenusCarFixedHurt",    "sprScorchmark",           (107,)),
        ("LastIntro",            "sprDeskIdle",             "sprDeskIdle",             "sprDeskDead",             (106,)),
        ("BigTV",                "sprBigTVOff",             "sprBigTVDead",            "sprBigTVDead",            (106,)),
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
        if area_id in (2, 4, 101, 105):
            extra_enemy_sprites = extra_enemy_sprites + (("EnemyBullet3Disappear", "sprEBullet3Disappear"),)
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
        if area_id in (1, 2, 3, 5):
            area_specific_fx.extend((("ground_flame", "sprGroundFlame"),
                                     ("ground_flame_out", "sprGroundFlameDisappear")))
        if area_id == 2:
            area_specific_fx.append(("flak_bullet", "sprEFlak"))
        if area_id == 4:
            area_specific_fx.append(("enemy_lightning", "sprEnemyLightning"))
        if area_id in (5, 6):
            area_specific_fx.append(("revive_circle", "sprNecroReviveArea"))
        if area_id == 3:
            area_specific_fx.extend((("raven_lift", "sprRavenLift"), ("raven_fly", "sprRavenFly"), ("raven_land", "sprRavenLand"), ("trap_fire", "sprTrapFire")))
        if area_id in (0, 7, 100, 106):
            area_specific_fx.extend((("idpd_portal", "sprIDPDPortalCharge"), ("idpd_portal_close", "sprIDPDPortalClose")))
        if area_id == 100:
            area_specific_fx.append(("big_guardian_bullet", "sprBigGuardianBullet"))
        if area_id == 106:
            area_specific_fx.extend((("inspector_control", "sprInspectorControl"),))
        # Toxic grenades, bolts and barrels leave it in any area.
        area_specific_fx.append(("toxic_gas", "sprToxicGas"))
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
        # rgba5551: same size as rgba4444, closer to the GML colours; these frames have no partial alpha.
        text = ("--atlas -f rgba5551 -z auto\n" +
                "\n".join(f"nt3ds_area_sprites/{path.name}" for path in frames) + "\n")
        if not atlas_path.is_file() or atlas_path.read_text(encoding="utf-8") != text:
            atlas_path.write_text(text, encoding="utf-8", newline="\n")
        atlases.append(atlas_name)
        if split_world:
            world_atlas_name = f"nt3ds_world_{area_id}.t3s"
            world_atlas_path = OUT_GFX / world_atlas_name
            wtext = ("--atlas -f rgba5551 -z auto\n" +
                     "\n".join(f"nt3ds_area_sprites/{path.name}" for path in world_frames) + "\n")
            if not world_atlas_path.is_file() or world_atlas_path.read_text(encoding="utf-8") != wtext:
                world_atlas_path.write_text(wtext, encoding="utf-8", newline="\n")
            atlases.append(world_atlas_name)
        entries.append(row)

    # Build shared playable character animation atlas (all 12 mutants: Idle/Walk/Hurt/Dead)
    char_frames: list[Path] = []
    char_entries: list[dict] = []
    for race_id in (*range(1, 13), 14, 15):  # 14 Skeleton, 15 Frog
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
    # B skins in their own atlas: 12 trimmed portraits, then the animations (race_id + 16).
    from PIL import Image as _Skin
    skin_frames: list[Path] = []
    portraits, _ = png_frames("sprBigPortrait")
    for race_id in range(1, 13):
        dest = OUT_SPRITES / f"skin_portrait_{race_id}.png"
        sub = (race_id - 1) * 2 + 1  # scr_race_get_skin_subimage
        if sub < len(portraits):
            art = _Skin.open(portraits[sub]).convert("RGBA")
            art.crop(art.getchannel("A").getbbox()).save(dest)
        else:
            placeholder(dest, race_id + 500)
            missing.append(("sprBigPortrait", f"missing frame {sub}"))
        skin_frames.append(dest)
    for race_id in range(1, 13):  # the B skins: race_id + 16
        ce = {"race_id": race_id + 16}
        for state_key, suffix in (("idle", "Idle"), ("walk", "Walk"), ("hurt", "Hurt"), ("dead", "Dead")):
            spr_name = f"sprMutant{race_id}B{suffix}"
            paths, reason = png_frames(spr_name)
            if not paths:  # Chicken has no B death animation
                spr_name = f"sprMutant{race_id}{suffix}"
                paths, reason = png_frames(spr_name)
            if not paths:
                paths = [OUT_SPRITES / f"skin_{race_id}_{state_key}_placeholder.png"]
                placeholder(paths[0], race_id * 17 + len(state_key))
                missing.append((spr_name, reason or "missing skin sprite"))
            ce[f"{state_key}_frame"] = len(skin_frames)
            ce[f"{state_key}_count"] = len(paths)
            ce[f"{state_key}_origin"] = sprite_origin(spr_name)
            for idx, src in enumerate(paths):
                dest = OUT_SPRITES / f"skin_{race_id}_{state_key}_{idx}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                skin_frames.append(dest)
        char_entries.append(ce)
    # Player/Other_4.gml: in the Frozen City Rebel B wears sprMutant10C (hood up); race_id 10 + 32.
    ce = {"race_id": 10 + 32}
    for state_key, suffix in (("idle", "Idle"), ("walk", "Walk"), ("hurt", "Hurt"), ("dead", "Dead")):
        spr_name = f"sprMutant10C{suffix}"
        paths, reason = png_frames(spr_name)
        if not paths:
            paths = [OUT_SPRITES / f"skin_hood_{state_key}_placeholder.png"]
            placeholder(paths[0], 793 + len(state_key))
            missing.append((spr_name, reason or "missing hooded Rebel sprite"))
        ce[f"{state_key}_frame"] = len(skin_frames)
        ce[f"{state_key}_count"] = len(paths)
        ce[f"{state_key}_origin"] = sprite_origin(spr_name)
        for idx, src in enumerate(paths):
            dest = OUT_SPRITES / f"skin_hood_{state_key}_{idx}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            skin_frames.append(dest)
    char_entries.append(ce)
    (OUT_GFX / "nt3ds_skins.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in skin_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_skins.t3s")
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
    # Pack original GML sprLaserSight (Sniper/Draw_0.gml:13) into shared characters atlas
    ls_paths, ls_reason = png_frames("sprLaserSight")
    ls_frame = len(char_frames)
    ls_count = 0
    ls_origin = sprite_origin("sprLaserSight")
    if ls_paths:
        src = ls_paths[0]
        dest = OUT_SPRITES / "ui_laser_sight_0.png"
        if not dest.is_file() or dest.read_bytes() != src.read_bytes():
            dest.write_bytes(src.read_bytes())
        char_frames.append(dest)
        ls_count = 1
    else:
        missing.append(("sprLaserSight", ls_reason or "missing laser sight sprite"))
    # Pack Hito 8 Etapa C-D V99 ability sprites into shared characters atlas (0 placeholders)
    def pack_char_ability(spr_name: str, slug: str) -> tuple[int, int]:
        pths, rsn = png_frames(spr_name)
        f0 = len(char_frames)
        cnt = 0
        if pths:
            for idx_p, src in enumerate(pths):
                dest = OUT_SPRITES / f"ab_{slug}_{idx_p}.png"
                if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                char_frames.append(dest)
                cnt += 1
        else:
            missing.append((spr_name, rsn or f"missing {spr_name}"))
        return f0, cnt

    ab_shield_f, ab_shield_c = pack_char_ability("sprShield", "shield")
    ab_shield_dis_f, ab_shield_dis_c = pack_char_ability("sprShieldDisappear", "shield_dis")
    ab_mind_f, ab_mind_c = pack_char_ability("sprMindPower", "mindpower")
    ab_money_f, ab_money_c = pack_char_ability("sprMoney", "money")
    ab_roboteat_f, ab_roboteat_c = pack_char_ability("sprRobotEat", "roboteat")
    ab_rogue_chest_f, ab_rogue_chest_c = pack_char_ability("sprRogueAmmoChest", "rogue_chest")
    ab_rogue_chest_open_f, ab_rogue_chest_open_c = pack_char_ability("sprRogueAmmoChestOpen", "rogue_chest_open")
    ab_rogue_ammo_f, ab_rogue_ammo_c = pack_char_ability("sprRogueAmmo", "rogue_ammo")
    ab_rogue_explo_f, ab_rogue_explo_c = pack_char_ability("sprRogueExplosion", "rogue_explo")
    # Etapa E V99 ability sprites (Plant, Chicken headless, Rebel Ally, Horror Beam, Rogue Strike)
    ab_tangle_seed_f, ab_tangle_seed_c = pack_char_ability("sprTangleSeed", "tangle_seed")
    ab_tangle_f, ab_tangle_c = pack_char_ability("sprTangle", "tangle")
    ab_tangle_kill_f, ab_tangle_kill_c = pack_char_ability("sprTangleKill", "tangle_kill")
    ab_chk_hl_idle_f, ab_chk_hl_idle_c = pack_char_ability("sprMutant9HeadlessIdle", "chk_hl_idle")
    ab_chk_hl_walk_f, ab_chk_hl_walk_c = pack_char_ability("sprMutant9HeadlessWalk", "chk_hl_walk")
    ab_chk_hl_hurt_f, ab_chk_hl_hurt_c = pack_char_ability("sprMutant9HeadlessHurt", "chk_hl_hurt")
    ab_ally_appear_f, ab_ally_appear_c = pack_char_ability("sprAllyAppear", "ally_appear")
    ab_ally_idle_f, ab_ally_idle_c = pack_char_ability("sprAllyIdle", "ally_idle")
    ab_ally_walk_f, ab_ally_walk_c = pack_char_ability("sprAllyWalk", "ally_walk")
    ab_ally_hurt_f, ab_ally_hurt_c = pack_char_ability("sprAllyHurt", "ally_hurt")
    ab_ally_dead_f, ab_ally_dead_c = pack_char_ability("sprAllyDead", "ally_dead")
    ab_ally_gun_f, ab_ally_gun_c = pack_char_ability("sprAllyGun", "ally_gun")
    ab_ally_dmg_f, ab_ally_dmg_c = pack_char_ability("sprAllyDamage", "ally_dmg")
    ab_ally_bullet_f, ab_ally_bullet_c = pack_char_ability("sprAllyBullet", "ally_bullet")
    ab_horror_bullet_f, ab_horror_bullet_c = pack_char_ability("sprHorrorBullet", "horror_bullet")
    ab_rogue_strike_f, ab_rogue_strike_c = pack_char_ability("sprRogueStrike", "rogue_strike")

    (OUT_GFX / "nt3ds_characters.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in char_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_characters.t3s")

    # Build dedicated universal portals atlas (Revisión 3 Etapa C: all 6 visible portal types)
    portal_specs = [
        ("Portal",      "sprPortalSpawn",      "sprPortal",           "sprPortalDisappear"),
        ("PopoPortal",  "sprPopoPortal",       "sprPopoPortal",       "sprPopoPortalDisappear"),
        ("ProtoPortal", "sprProtoPortal",      "sprProtoPortal",      "sprProtoPortalDisappear"),
        ("BigPortal",   "sprBigPortalSpawn",   "sprBigPortal",        "sprBigPortalDisappear"),
        ("IDPDSpawn",   "sprIDPDPortalStart",  "sprIDPDPortalCharge", "sprIDPDPortalClose"),
        ("VanSpawn",    "sprVanPortalStart",   "sprVanPortalStart",   "sprVanPortalClose"),
        # PortalL sparks (objects/PortalL): looked up by name, only the idle range is drawn.
        *[(f"PortalL{n}", f"sprPortalL{n}", f"sprPortalL{n}", f"sprPortalL{n}") for n in range(1, 6)],
        # Loading spiral extras (SpiralCont): lightning and area debris. The tunnel is geometry.
        ("PortalLightning", "sprPortalLightning", "sprPortalLightning", "sprPortalLightning"),
        ("Dust", "sprDust", "sprDust", "sprDust"),
        # Area ambience (objects/BackCont/Alarm_0.gml).
        *[(n, f"spr{n}", f"spr{n}", f"spr{n}") for n in (
            "Wind", "WindNight", "SnowFlake", "RainDrop", "RainSplash", "Drip", "CheeseDrip",
            "CaveSparkle")],
        *[(f"Debris{n}", f"sprDebris{n}", f"sprDebris{n}", f"sprDebris{n}")
          for n in (*range(0, 8), *range(100, 108))],
    ]
    portal_frames: list[Path] = []
    portal_cache: dict[str, tuple[int, int]] = {}
    portal_entries: list[dict] = []

    def pack_portal_sprite(spr_name: str) -> tuple[int, int]:
        if spr_name in portal_cache:
            return portal_cache[spr_name]
        paths, reason = png_frames(spr_name)
        start = len(portal_frames)
        if not paths:
            dest = OUT_SPRITES / f"portal_{spr_name}_0.png"
            placeholder(dest, len(portal_frames) + 300)
            portal_frames.append(dest)
            missing.append((spr_name, reason or "missing portal sprite"))
            portal_cache[spr_name] = (start, 1)
            return (start, 1)
        for fi, src in enumerate(paths):
            dest = OUT_SPRITES / f"portal_{spr_name}_{fi}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            portal_frames.append(dest)
        portal_cache[spr_name] = (start, len(paths))
        return (start, len(paths))

    for pname, s_spawn, s_idle, s_dis in portal_specs:
        sf, sc = pack_portal_sprite(s_spawn)
        id_f, id_c = pack_portal_sprite(s_idle)
        df, dc = pack_portal_sprite(s_dis)
        portal_entries.append({
            "name": pname,
            "spawn_frame": sf, "spawn_count": sc,
            "idle_frame": id_f, "idle_count": id_c,
            "disappear_frame": df, "disappear_count": dc,
        })
    (OUT_GFX / "nt3ds_portals.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in portal_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_portals.t3s")

    # Character select campfire (scripts/scrCampfireMenuCreate:135-162). Per race id:
    # idle = MenuSelected, spawn = MenuSelect (stand up), disappear = MenuDeselect; Sit = Menu.
    camp_frames: list[Path] = []
    camp_cache: dict[str, tuple[int, int]] = {}
    camp_entries: list[dict] = []

    def pack_camp(spr_name: str) -> tuple[int, int]:
        if spr_name not in camp_cache:
            paths, reason = png_frames(spr_name)
            start = len(camp_frames)
            if not paths:
                dest = OUT_SPRITES / f"camp_{spr_name}_0.png"
                placeholder(dest, start + 700)
                paths = [dest]
                missing.append((spr_name, reason or "missing campfire sprite"))
            from PIL import Image
            ox, oy = sprite_origin(spr_name)
            for fi, src in enumerate(paths):
                dest = OUT_SPRITES / f"camp_{spr_name}_{fi}.png"
                # The campfire draws every frame by its centre: pad so the sprite's origin is that centre
                # (Eyes is 72x32 with its origin at 16,18 and sat 20 px into the fire without this).
                with Image.open(src) as opened:
                    im = opened.convert("RGBA")
                half_w, half_h = max(ox, im.width - ox), max(oy, im.height - oy)
                if (ox, oy) != (0, 0) and (half_w * 2, half_h * 2) != im.size:
                    padded = Image.new("RGBA", (half_w * 2, half_h * 2), (0, 0, 0, 0))
                    padded.paste(im, (half_w - ox, half_h - oy))
                    padded.save(dest)
                elif not dest.is_file() or dest.read_bytes() != src.read_bytes():
                    dest.write_bytes(src.read_bytes())
                camp_frames.append(dest)
            camp_cache[spr_name] = (start, len(paths))
        return camp_cache[spr_name]

    camp_specs = [("Campfire", "sprCampfire", "sprCampfire", "sprCampfire")]
    for race, mutant in enumerate(("Fish", "Crystal", "Eyes", "Melting", "Plant", "Venuz",
                                   "Steroids", "Robot", "Chicken", "Rebel", "Horror", "Rogue"), 1):
        camp_specs.append((f"Stand{race}", f"spr{mutant}MenuSelect", f"spr{mutant}MenuSelected",
                           f"spr{mutant}MenuDeselect"))
        camp_specs.append((f"Sit{race}", f"spr{mutant}Menu", f"spr{mutant}Menu", f"spr{mutant}Menu"))
    camp_specs.append(("TV", "sprTV", "sprTV", "sprTV"))
    camp_specs.append(("TVScreen", "sprTV1A", "sprTV1A", "sprTV1A"))
    camp_specs.append(("TVPause", "sprTVPause", "sprTVPause", "sprTVPause"))
    camp_specs.append(("Log", "sprLogMenu", "sprLogMenu", "sprLogMenu"))  # LogMenu: Fish sits on it
    for cname, c_spawn, c_idle, c_dis in camp_specs:
        sf, sc = pack_camp(c_spawn)
        id_f, id_c = pack_camp(c_idle)
        df, dc = pack_camp(c_dis)
        camp_entries.append({"name": cname, "spawn_frame": sf, "spawn_count": sc,
                             "idle_frame": id_f, "idle_count": id_c,
                             "disappear_frame": df, "disappear_count": dc})
    (OUT_GFX / "nt3ds_campfire.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in camp_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_campfire.t3s")

    # Opening screens and main menu. Frame order: Vlambeer art, 8 logo frames,
    # 5 main menu buttons, 4 button splats.
    title_frames = []
    for sprite_name, count in (("sprVlambeer", 1), ("sprLogo", 8),
                               ("sprMainMenuButtons", 5), ("sprMainMenuSplat", 4)):
        frames = png_frames(sprite_name)[0]
        if len(frames) < count:
            missing.append((sprite_name, "missing title sprite"))
            continue
        for index, src in enumerate(frames[:count]):
            dest = OUT_SPRITES / f"title_{sprite_name}_{index}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            title_frames.append(dest.name)
    (OUT_GFX / "nt3ds_title.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{n}" for n in title_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_title.t3s")

    # Big brush font, logo glow and pause icons. Frame order: 75 glyphs, sprLogoGlow,
    # sprKillsIcon, sprMapDot, sprMapCrown, sprScoreSplat, sprMapIcon for races 1..12.
    # The .yy lists the frames in order.
    def complete_frames(sprite_name: str) -> list[Path]:
        folder = SPRITES / sprite_name
        metadata = folder / f"{sprite_name}.yy"
        if not metadata.is_file():
            return png_frames(sprite_name)[0]
        block = re.search(r'"frames"\s*:\s*\[(.*?)\]\s*,\s*"gridX"',
                          metadata.read_text(encoding="utf-8-sig"), re.S)
        paths = [folder / f"{n}.png" for n in
                 re.findall(r'"name"\s*:\s*"([^"]+)"', block.group(1) if block else "")]
        return paths if paths and all(x.is_file() for x in paths) else png_frames(sprite_name)[0]

    ui_sources: list[Path] = []
    for sprite_name, indices in (("sprBigNameFont", range(75)), ("sprLogoGlow", [0]),
                                 ("sprKillsIcon", [0]), ("sprMapDot", [0]),
                                 ("sprMapCrown", [0]), ("sprScoreSplat", [2]),
                                 ("sprMapIcon", [r * 2 for r in range(12)]),
                                 ("sprCharSelect", [0]), ("sprBackButton", range(6)),
                                 ("sprGoButton", range(6)), ("sprOptionSlider", range(2)),
                                 ("sprSliderEnd", [0]), ("sprExplosion", [2]), ("sprPopoExplo", [2]),
                                 ("sprToxicGas", [0]), ("sprDisc", [0]), ("sprBloodHammer", [0]),
                                 ("sprMainMenuSplat", [3]), ("sprSaving", range(31))):
        frames = complete_frames(sprite_name)
        if len(frames) <= max(indices):
            missing.append((sprite_name, "missing UI sprite"))
            continue
        ui_sources.extend(frames[i] for i in indices)
    # Cyrillic brush glyphs (scrLanguages): 40 px cells, in the order of nt_bigfont.c.
    cyrillic_png = REPO / "datafiles" / "lang" / "BigNameFont_Cyrillic.png"
    if cyrillic_png.is_file():
        from PIL import Image as _Cyrillic
        sheet = _Cyrillic.open(cyrillic_png).convert("RGBA")
        for cell in list(range(32)) + [33]:
            glyph = OUT_SPRITES / f"cyr_{cell}.png"
            sheet.crop((cell * 40, 0, cell * 40 + 40, 40)).save(glyph)
            ui_sources.append(glyph)
    else:
        missing.append(("BigNameFont_Cyrillic", "missing UI sprite"))
    # Crosshairs and the loadout arrow and crowns; after the Cyrillic cells.
    for sprite_name, count in (("sprCrosshair", 8), ("sprLoadoutArrow", 2), ("sprLoadoutCrown", 14),
                               ("sprLoadoutSkin", 24)):
        frames = complete_frames(sprite_name)
        if len(frames) < count:
            missing.append((sprite_name, "missing UI sprite"))
        ui_sources.extend(frames[:count])
    # Rogue portal strike charges (scrDrawPlayerHUD): 4 frames, 7 with the ultra.
    for sprite_name, count in (("sprRogueAmmoHUD", 4), ("sprRogueAmmoHUDTB", 7)):
        frames = complete_frames(sprite_name)
        if len(frames) < count:
            missing.append((sprite_name, "missing UI sprite"))
        ui_sources.extend(frames[:count])
    # Loadout art of the starting weapons (wep_lout); same order as main.c.
    for sprite_name in ("sprRevolver", "sprGoldRevolver", "sprGoldWrench", "sprGoldMachinegun",
                        "sprGoldShotgun", "sprGoldCrossbow", "sprGoldGrenadeLauncher",
                        "sprGoldLaserPistol", "sprChickenSword", "sprRustyRevolver",
                        "sprRogueRifle", "sprGoldPlasmaGun", "sprGoldSlugger",
                        "sprGoldSplintergun", "sprGoldScrewdriver", "sprGoldBazooka",
                        "sprGoldAssaultRifle", "sprGoldNukeLauncher", "sprGoldDiscgun",
                        "sprGoldToxicGun"):
        frames = complete_frames(sprite_name + "Loadout")
        if not frames:
            missing.append((sprite_name + "Loadout", "missing UI sprite"))
            continue
        ui_sources.append(frames[0])
    # Switch glyphs of the eight bindable buttons: A, B, X, Y, L, R, ZL, ZR.
    frames = complete_frames("sprSwitchBig")
    if len(frames) < 8:
        missing.append(("sprSwitchBig", "missing UI sprite"))
    ui_sources.extend(frames[:8])
    # Map icons of the B skins (main.c UI_MAP_ICON_B), after the Switch glyphs.
    frames = complete_frames("sprMapIcon")
    if len(frames) < 24:
        missing.append(("sprMapIcon", "missing UI sprite"))
    ui_sources.extend(frames[r * 2 + 1] for r in range(12) if len(frames) > r * 2 + 1)
    # Lock art and unlock popups (main.c UI_LOCKED_*): mutants 1..12, crowns 0..13, B skins,
    # then sprUnlockPopupSplat, the trophy and "UNLOCKED!".
    for sprite_name, indices in (("sprCharSelectLocked", range(1, 13)),
                                 ("sprLockedLoadoutCrown", range(14)),
                                 ("sprLoadoutSkinLocked", [r * 2 + 1 for r in range(12)]),
                                 ("sprUnlockPopupSplat", range(4)),
                                 ("sprButtonAchievements", [0]), ("sprTextUnlocked", [0])):
        frames = complete_frames(sprite_name)
        if len(frames) <= max(indices):
            raise SystemExit(f"missing lock art: {sprite_name}")
        ui_sources.extend(frames[i] for i in indices)
    ui_names = []
    for index, src in enumerate(ui_sources):
        dest = OUT_SPRITES / f"ui_{index}.png"
        if not dest.is_file() or dest.read_bytes() != src.read_bytes():
            dest.write_bytes(src.read_bytes())
        ui_names.append(dest.name)
    (OUT_GFX / "nt3ds_ui.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{n}" for n in ui_names) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_ui.t3s")

    # Secret-route structures, loaded only on their levels. Fixed layout (main.c SECRET_*):
    # frame counts must match even if a source sprite is shorter.
    secret_names = []
    for sprite_name, count in (("sprPStat1Idle", 1), ("sprPStat1Hurt", 3), ("sprPStat2Idle", 1),
                               ("sprPStat2Hurt", 3), ("sprPStatDead", 3), ("sprPStatLights", 40),
                               ("sprPStatLightsCharged", 8), ("sprPizzaEntrance", 2),
                               ("sprIceFlowerIdle", 1), ("sprIceFlowerHurt", 3),
                               ("sprCrown1Idle", 1), ("sprVenusCarFix", 7),
                               ("sprVenusCarFixed", 1), ("sprVenusCarFixedHurt", 3),
                               # Broken floor of each secret destination (main.c secret_area_index).
                               ("sprFloor100Explo", 4), ("sprFloor101Explo", 4),
                               ("sprFloor102Explo", 4), ("sprFloor103Explo", 4),
                               ("sprFloor105Explo", 4), ("sprFloor106Explo", 4),
                               ("sprLastBall", 4)):
        frames = complete_frames(sprite_name)
        if len(frames) < count:
            missing.append((sprite_name, "missing secret structure frames"))
        frames = frames or ui_sources[:1]
        for index in range(count):
            src = frames[min(index, len(frames) - 1)]
            dest = OUT_SPRITES / f"secret_{len(secret_names)}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            secret_names.append(dest.name)
    (OUT_GFX / "nt3ds_secret.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{n}" for n in secret_names) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_secret.t3s")

    fx_slots = [(label, pack_extra(sprite)) for label, sprite in (
        ("ELITE_FLAME", "sprEliteGruntFlame"),
        ("POPO_SHIELD_END", "sprShielderShieldDisappear"),
        ("ELITE_SHIELD_END", "sprEliteShielderShieldDisappear"),
        ("BUBBLE", "sprPlayerBubble"),
        ("CUZ_IDLE", "sprCuzIdle"), ("CUZ_HEYA", "sprCuzInteract"),
        ("CUZ_FROM", "sprCuzInteractFrom"), ("CUZ_TO", "sprCuzInteractTo"),
        ("CUZ_HORN", "sprCuzHorn"), ("CUZ_CRY", "sprCuzCry"),
        ("YV_GAMING", "sprYVBossGamingIdle"),
        ("LIGHTBEAM", "sprLightBeam"),
        ("LAST_CHAIR", "sprLastChair"), ("DESK_DEBRIS", "sprDeskDebris"),
        ("DESK_TRANS", "sprDeskIdleTrans"), ("DESK_WAIT", "sprDeskIdleWait"),
        ("DISC_TRAIL", "sprDiscTrail"), ("LASER_BRAIN", "sprLaserBrain"),
        ("GOLD_SPARKLE", "sprCaveSparkle"),
        ("CURSE", "sprCurse"), ("CURSED_AMMO", "sprCursedAmmo"),
        ("HIT_SHELL", "sprBullet2Disappear"), ("HIT_HEAVY", "sprHeavyBulletHit"),
        ("HIT_ULTRA", "sprUltraBulletHit"), ("HIT_ULTRASHELL", "sprUltraShellDisappear"),
        ("HIT_SLUG", "sprSlugHit"), ("HIT_HEAVYSLUG", "sprHeavySlugHit"),
        ("HIT_SUPERFLAK", "sprSuperFlakHit"), ("HIT_IDPD", "sprIDPDBulletHit"),
        ("HIT_SCORPION", "sprScorpionBulletHit"), ("FADE_SLUG", "sprSlugDisappear"),
        ("FADE_HEAVYSLUG", "sprHeavySlugDisappear"),
        *((f"CROWN{i}_{anim.upper()}", f"sprCrown{i}{anim}")
          for i in range(2, 14) for anim in ("Idle", "Walk")),
        ("ELASER_START", "sprEnemyLaserStart"), ("ELASER_END", "sprEnemyLaserEnd"),
        ("CLAM_CHEST", "sprClamChest"), ("CLAM_CHEST_OPEN", "sprClamChestOpen"),
        ("ULTRA_CHEST", "sprWeaponChestSteroidsUltra"),
        ("ULTRA_CHEST_OPEN", "sprWeaponChestSteroidsUltraOpen"),
        ("BLUE_FLAME", "sprBlueFlame"),
        ("LETTERBOX", "sprLetterbox"), ("CHAR_SPLAT", "sprCharSplat"),
        ("GIANT_AMMO_CHEST", "sprGiantAmmoChest"), ("GIANT_AMMO_CHEST_OPEN", "sprGiantAmmoChestOpen"),
        ("IDPD_CHEST", "sprIDPDChest"), ("IDPD_CHEST_OPEN", "sprIDPDChestOpen"),
        ("FLOOR_MIDDLE", "sprFloorMiddle"), ("DESK_EMPTY", "sprDeskEmpty"),
        ("FLOOR2B_BLOOM", "sprFloor2BBloom"), ("FLOOR102B_BLOOM", "sprFloor102BBloom"),
        ("BUBBLE_POP", "sprPlayerBubblePop"),
        ("INSPECTOR_CONTROL", "sprInspectorControl"),
        ("GROUND_FLAME", "sprGroundFlame"), ("GROUND_FLAME_OUT", "sprGroundFlameDisappear"),
        ("HEAL_FX", "sprHealFX"), ("LASER_CHARGE", "sprLaserCharge"), ("THROW_HIT", "sprThrowHit"),
        ("ENEMY_FLAK", "sprEFlak"),
        ("SHD16", "shd16"), ("SHD24", "shd24"), ("SHD32", "shd32"),
        ("SHD48", "shd48"), ("SHD64", "shd64"), ("SHD96", "shd96"),
        ("DEBRIS100", "sprDebris100"), ("DEBRIS101", "sprDebris101"),
        ("DEBRIS102", "sprDebris102"), ("DEBRIS103", "sprDebris103"),
        ("DEBRIS105", "sprDebris105"), ("DEBRIS106", "sprDebris106"),
        ("PICKUP_KEY", "sprEPickup"), ("MAPICON_HEADLESS", "sprMapIconChickenHeadless"),
        ("MAPICON_HOODED", "sprMapIconRebelBHooded"))]
    # Bandit/Create_0.gml:34-39: Halloween variant.
    spooky = {"name": "SpookyBandit"}
    for animation, suffix in (("idle", "Idle"), ("walk", "Walk"), ("hurt", "Hurt"), ("dead", "Dead")):
        sprite = "sprSpookyBandit" + suffix
        spooky[f"{animation}_frame"], spooky[f"{animation}_count"] = pack_extra(sprite)
        spooky[f"{animation}_origin"] = sprite_origin(sprite)
    (OUT_GFX / "nt3ds_extra.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in EXTRA_FRAMES) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_extra.t3s")
    extra_defines = "".join(
        f"#define NT_EXTRA_{label}_FRAME {first}u\n#define NT_EXTRA_{label}_COUNT {count}u\n"
        for label, (first, count) in fx_slots)
    extra_defines += f"#define NT_EXTRA_SPOOKY_BANDIT_INIT {format_enemy_struct_literal(spooky)}\n"

    # Side art keeps 8 bits per channel: its near-black shades change hue in rgba4444.
    side_names = []
    for index, src in enumerate(complete_frames("sprSideArt")[:10]):
        dest = OUT_SPRITES / f"sideart_{index}.png"
        if not dest.is_file() or dest.read_bytes() != src.read_bytes():
            dest.write_bytes(src.read_bytes())
        side_names.append(dest.name)
    (OUT_GFX / "nt3ds_sideart.t3s").write_text(
        "--atlas -f rgba8888 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{n}" for n in side_names) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_sideart.t3s")

    # Character select brush strokes: loadout panel opening (0..4), the letterbox splat (5) and the
    # fixed loadout corner of the weekly camp (6, sprLoadoutSplat fully spread).
    select_art = (complete_frames("sprLoadoutOpen")[:5] + complete_frames("sprCharSplat")[-1:] +
                  complete_frames("sprLoadoutSplat")[-1:])
    select_names = []
    for index, src in enumerate(select_art):
        dest = OUT_SPRITES / f"select_{index}.png"
        if not dest.is_file() or dest.read_bytes() != src.read_bytes():
            dest.write_bytes(src.read_bytes())
        select_names.append(dest.name)
    (OUT_GFX / "nt3ds_select.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{n}" for n in select_names) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_select.t3s")

    # Boss presentations (objects/UberCont/Draw_0.gml), one atlas per boss, loaded only
    # while it plays. Frame order: back layer, front art, name, four splat frames.
    intro_sprites = [png_frames(n)[0] for n in
                     ("sprBossIntroBackLayer", "sprBossIntro", "sprBossName")]
    splat_frames = png_frames("sprBossNameSplat")[0]
    for art in range(9):
        sources = [frames[art] for frames in intro_sprites if len(frames) > art] + list(splat_frames)
        if len(sources) != 7:
            missing.append((f"sprBossIntro[{art}]", "missing boss intro sprite"))
            continue
        names = []
        for index, src in enumerate(sources):
            dest = OUT_SPRITES / f"intro_{art}_{index}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            names.append(dest.name)
        (OUT_GFX / f"nt3ds_intro_{art}.t3s").write_text(
            "--atlas -f rgba4444 -z auto\n" +
            "\n".join(f"nt3ds_area_sprites/{n}" for n in names) + "\n",
            encoding="utf-8", newline="\n"
        )
        atlases.append(f"nt3ds_intro_{art}.t3s")

    # Build dedicated universal weapons + weapon-FX atlas (Hito 6 Etapa B: all 101 in-scope weapons)
    wep_data_c = (PORT_DIR / "data/nt_weapon_data.c").read_text(encoding="utf-8", errors="replace")
    arsenal_block = wep_data_c.split("const NtWeaponData nt_arsenal_weapons[] = {")[1].split("};")[0]
    arsenal_wep_specs = re.findall(
        r'\{(\d+)u,\s*"([^"]+)",\s*"[^"]*",\s*\d+u,\s*\d+u,\s*(?:true|false),\s*\d+u,\s*-?\d+,\s*"([^"]+)"',
        arsenal_block,
    )
    weapon_frames: list[Path] = []
    weapon_cache: dict[str, tuple[int, int, tuple[int, int]]] = {}
    weapon_atlas_entries: list[dict] = []

    def pack_weapon_sprite(spr_name: str, max_frames: int = 2) -> tuple[int, int, tuple[int, int]]:
        if spr_name in weapon_cache:
            return weapon_cache[spr_name]
        paths, reason = png_frames(spr_name)
        ox, oy = sprite_origin(spr_name)
        start = len(weapon_frames)
        if not paths:
            dest = OUT_SPRITES / f"wep_{spr_name}_0.png"
            placeholder(dest, len(weapon_frames) + 400)
            weapon_frames.append(dest)
            missing.append((spr_name, reason or "missing weapon sprite"))
            weapon_cache[spr_name] = (start, 1, (ox, oy))
            return (start, 1, (ox, oy))
        use_paths = paths[:max_frames] if max_frames > 0 else paths
        for fi, src in enumerate(use_paths):
            dest = OUT_SPRITES / f"wep_{spr_name}_{fi}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            weapon_frames.append(dest)
        weapon_cache[spr_name] = (start, len(use_paths), (ox, oy))
        return (start, len(use_paths), (ox, oy))

    for wid_s, _sym, spr_name in arsenal_wep_specs:
        wf, wc, (wox, woy) = pack_weapon_sprite(spr_name, max_frames=0)
        weapon_atlas_entries.append({
            "id": int(wid_s), "sprite": spr_name,
            "frame": wf, "count": wc, "ox": wox, "oy": woy,
        })

    # Pack weapon-bound FX sprites (Hito 6 Etapa B/C)
    fx_specs = [
        ("bolt_trail", "sprBoltTrail", 0),
        ("plasma_trail", "sprPlasmaTrail", 0),
        ("laser_sight_player", "sprLaserSightPlayer", 1),
        ("melee_hit_wall", "sprMeleeHitWall", 0),
        ("deflect", "sprDeflect", 0),
        ("smoke", "sprSmoke", 0),
        ("dust", "sprDust", 0),
        ("gold_chest", "sprGoldChest", 0),
        ("gold_chest_open", "sprGoldChestOpen", 0),
        ("small_explosion", "sprSmallExplosion", 0),
        ("green_explosion", "sprGreenExplosion", 0),
        ("meat_explosion", "sprMeatExplosion", 0),
        ("blood_streak", "sprBloodStreak", 0),
        ("laser_start", "sprLaserStart", 0),
        ("laser_end", "sprLaserEnd", 0),
        ("lightning_spawn", "sprLightningSpawn", 0),
        ("lightning_hit", "sprLightningHit", 0),
        ("feather", "sprRavenFeather", 0),
        ("leaf", "sprLeaf", 0),
        ("shot_shell", "sprShotShell", 0),
        ("wep_swap", "sprWepSwap", 0),
        ("heavy_shell", "sprHeavyShell", 0),
        ("popo_explosion", "sprPopoExplo", 0),
    ]
    wep_fx = {}
    for key, spr_name, mf in fx_specs:
        ff, fc, (fox, foy) = pack_weapon_sprite(spr_name, max_frames=mf)
        wep_fx[key] = (ff, fc, fox, foy)

    # Pack ALL player projectile sprites (1:1 GML, universal across all areas/modes)
    proj_block = wep_data_c.split("nt_proj_sprite_names[NT_PROJ_SPRITE_COUNT] = {")[1].split("};")[0]
    proj_spr_names = re.findall(r'"([^"]+)"', proj_block)
    proj_atlas_entries: list[dict] = []
    for pi, pspr in enumerate(proj_spr_names, 1):
        pf, pc, (pox, poy) = pack_weapon_sprite(pspr, max_frames=0)
        proj_atlas_entries.append({
            "id": pi, "sprite": pspr, "frame": pf, "count": pc, "ox": pox, "oy": poy,
        })

    (OUT_GFX / "nt3ds_weapons.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in weapon_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_weapons.t3s")

    # Build dedicated universal Rads + Mutations HUD/Gallery atlas (Hito 7 Etapa B/C)
    mut_frames: list[Path] = []
    mut_cache: dict[str, tuple[int, int]] = {}
    def pack_mut_sprite(spr_name: str) -> tuple[int, int]:
        if spr_name in mut_cache:
            return mut_cache[spr_name]
        paths, reason = png_frames(spr_name)
        start = len(mut_frames)
        if not paths:
            dest = OUT_SPRITES / f"mut_{spr_name}_0.png"
            placeholder(dest, len(mut_frames) + 600)
            mut_frames.append(dest)
            missing.append((spr_name, reason or "missing mutation/rad sprite"))
            mut_cache[spr_name] = (start, 1)
            return (start, 1)
        for fi, src in enumerate(paths):
            dest = OUT_SPRITES / f"mut_{spr_name}_{fi}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            mut_frames.append(dest)
        mut_cache[spr_name] = (start, len(paths))
        return (start, len(paths))

    mut_specs = [
        ("rad", "sprRad"),
        ("big_rad", "sprBigRad"),
        ("eat_rad", "sprEatRad"),
        ("eat_big_rad", "sprEatBigRad"),
        ("eat_rad_plut", "sprEatRadPlut"),
        ("eat_big_rad_plut", "sprEatBigRadPlut"),
        ("exp_bar", "sprExpBar"),
        ("exp_bar_level", "sprExpBarLevel"),
        ("ultra_level", "sprUltraLevel"),
        ("level_up", "sprLevelUp"),
        ("level_up_text", "sprLevelUpText"),
        ("pick_crown_text", "sprPickCrownText"),
        ("mutation_splat", "sprMutationSplat"),
        ("skill_icon", "sprSkillIcon"),
        ("skill_icon_hud", "sprSkillIconHUD"),
        ("strong_spirit", "sprStrongSpirit"),
        ("strong_spirit_refill", "sprStrongSpiritRefill"),
        ("hammer_head", "sprHammerHead"),
        ("hammer_head_near", "sprHammerHeadNear"),
        ("gamma_guts", "sprGammaGuts"),
        ("gamma_blast", "sprGammaBlast"),
        # Carried outside their home area too (loops), so kept in the always-loaded sheet.
        ("necro_gun", "sprNecrogun"),
        ("popo_freak_gun", "sprPopoFreakGun"),
        ("blood_lust", "sprBloodLust"),
        ("sharp_teeth", "sprSharpTeeth"),
        ("rabbit_paw", "sprRabbitPaw"),
        ("recycle_gland", "sprRecycleGland"),
        ("lucky_shot", "sprLuckyShot"),
        ("impact_wrists", "sprImpactWrists"),
        ("eg_skill_icon", "sprEGSkillIcon"),
        ("coop_skill_icon", "sprCoopSkillIcon"), # the two co-op ultras (Race.CoopUltra)
        ("level_ultra_text", "sprLevelUltraText"),
        ("eg_icon_hud", "sprEGIconHUD"), # scrDrawMiscHUD: frame race * 3 + ultra - 1
        ("patience_icon_hud", "sprPatienceIconHUD"),
    ]
    mut_atlas = {}
    for key, spr_name in mut_specs:
        mut_atlas[key] = pack_mut_sprite(spr_name)
    (OUT_GFX / "nt3ds_mutations.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in mut_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_mutations.t3s")

    # Build original GML pixel font atlas (fonts/fntM1/fntM1.png + fntM1.yy)
    from PIL import Image as _PilImage
    font_yy_path = REPO / "fonts" / "fntM1" / "fntM1.yy"
    font_png_path = REPO / "fonts" / "fntM1" / "fntM1.png"
    font_frames: list[Path] = []
    font_glyphs: list[dict] = []
    if font_yy_path.is_file() and font_png_path.is_file():
        font_yy_txt = re.sub(r",(\s*[}\]])", r"\1", font_yy_path.read_text(encoding="utf-8", errors="replace"))
        font_yy = json.loads(font_yy_txt)
        glyph_map = font_yy.get("glyphs", {})
        font_img = _PilImage.open(font_png_path).convert("RGBA")
        wanted_codes = list(range(32, 127)) + [
            161, 191, 193, 201, 205, 209, 211, 218, 220,
            225, 233, 237, 241, 243, 250, 252,
        ]
        # French, Italian, Portuguese and Russian menus.
        wanted_codes += [c for c in list(range(161, 256)) + [338, 339, 1025, 1105, 1030, 1110]
                         + list(range(1040, 1104)) if c not in wanted_codes]
        for code in wanted_codes:
            g = glyph_map.get(str(code))
            if not g:
                continue
            gx, gy, gw, gh = int(g["x"]), int(g["y"]), int(g["w"]), int(g["h"])
            if gw <= 0 or gh <= 0:
                continue
            frame_idx = len(font_frames)
            dest = OUT_SPRITES / f"fntM1_{code}.png"
            # One clear pixel around each glyph: scaled text otherwise samples its neighbour in the atlas
            # (stray dots between letters). draw_nt_font_text shifts the sprite back by that pixel.
            crop = _PilImage.new("RGBA", (gw + 2, gh + 2), (0, 0, 0, 0))
            crop.paste(font_img.crop((gx, gy, gx + gw, gy + gh)), (1, 1))
            crop.save(dest)
            font_frames.append(dest)
            font_glyphs.append({
                "code": code,
                "frame": frame_idx,
                "w": gw,
                "h": gh,
                "offset": int(g.get("offset", 0)),
                "shift": int(g.get("shift", gw + 1)),
            })
    (OUT_GFX / "nt3ds_font.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in font_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_font.t3s")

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
    # Skeleton (14) and Frog (15), which the menu never offers: trimmed portraits, then map icons.
    cs_hidden_frame = len(cs_frames)
    from PIL import Image as _Hidden
    for label, paths in (("portrait", cs_port_paths), ("mapicon", png_frames("sprMapIcon")[0])):
        for race_id in (14, 15):
            sub = (race_id - 1) * 2
            dest = OUT_SPRITES / f"cs_hidden_{label}_{race_id}.png"
            if sub < len(paths):
                art = _Hidden.open(paths[sub]).convert("RGBA")
                if label == "portrait":
                    art = art.crop(art.getchannel("A").getbbox())
                art.save(dest)
            else:
                placeholder(dest, race_id + 700)
                missing.append((label, f"missing frame {sub}"))
            cs_frames.append(dest)
    # Headless Chicken's pause portrait (skins A and B), right after the hidden art; then hooded Rebel B.
    headless_paths, _ = png_frames("sprBigPortraitChickenHeadless")
    for skin in (0, 1):
        dest = OUT_SPRITES / f"cs_headless_{skin}.png"
        if headless_paths:
            art = _Hidden.open(headless_paths[min(skin, len(headless_paths) - 1)]).convert("RGBA")
            art.crop(art.getchannel("A").getbbox()).save(dest)
        else:
            placeholder(dest, 790 + skin)
            missing.append(("sprBigPortraitChickenHeadless", "missing frame"))
        cs_frames.append(dest)
    hooded_paths, _ = png_frames("sprBigPortraitRebelBHooded")
    dest = OUT_SPRITES / "cs_hooded.png"
    if hooded_paths:
        art = _Hidden.open(hooded_paths[0]).convert("RGBA")
        art.crop(art.getchannel("A").getbbox()).save(dest)
    else:
        placeholder(dest, 792)
        missing.append(("sprBigPortraitRebelBHooded", "missing frame"))
    cs_frames.append(dest)
    (OUT_GFX / "nt3ds_charselect.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in cs_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_charselect.t3s")

    # Sewer and Pizza Sewers haze (TopCont/Draw_0.gml), in its own sheet: only loaded there.
    fog_frames = []
    for index, sprite in enumerate(("sprFog2", "sprFog102")):
        paths, reason = png_frames(sprite)
        dest = OUT_SPRITES / f"fog_{sprite}.png"
        if paths:
            dest.write_bytes(paths[0].read_bytes())
        else:
            placeholder(dest, 800 + index)
            missing.append((sprite, reason))
        fog_frames.append(dest)
    (OUT_GFX / "nt3ds_fog.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in fog_frames) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_fog.t3s")

    # Build Hito 10 Boss atlases (0 placeholders; 3 sheets all <60% of 1024x1024)
    boss_frames_0: list[Path] = []
    boss_frames_1: list[Path] = []
    boss_frames_2: list[Path] = []
    boss_frames_3: list[Path] = []  # every frame kept, so two bosses moved here
    boss_atlas_entries: list[dict] = []
    # (boss_id, sheet, slug, idle, walk, hurt, dead, fire, sp1, sp2, sp3, gun)
    # Each anim tuple is (spr_name, cap) or None.
    boss_specs = [
        (0, 2, "banditboss",
            ("sprBanditBossIdle", 4), ("sprBanditBossWalk", 4), ("sprBanditBossHurt", 2), ("sprBanditBossDead", 9),
            ("sprBanditBossFire", 2), ("sprBanditBossTell", 2), ("sprBanditBossDash", 3), ("sprBanditBossStop", 2),
            ("sprBanditBossGun", 1)),
        (1, 2, "scrapboss",
            ("sprScrapBossIdle", 4), ("sprScrapBossWalk", 4), ("sprScrapBossHurt", 2), ("sprScrapBossDead", 6),
            ("sprScrapBossFire", 3), ("sprScrapBossSleep", 3), ("sprScrapBossIntro", 4), ("sprScrapBossCharge", 3),
            ("sprScrapBossStop", 2)),
        (2, 2, "lilhunter",
            ("sprLilHunter", 4), ("sprLilHunterWalk", 4), ("sprLilHunterHurt", 2), ("sprLilHunterDead", 3),
            ("sprLilHunterLiftStart", 2), ("sprLilHunterLift", 2), ("sprLilHunterLand", 2), ("sprLilHunterLandEnd", 2),
            ("sprLilHunterGun", 1)),
        (3, 0, "frogqueen",
            ("sprFrogQueenIdle", 6), ("sprFrogQueenWalk", 4), ("sprFrogQueenHurt", 2), ("sprFrogQueenDead", 3),
            ("sprFrogQueenFire", 3), None, None, None, None),
        (4, 3, "hypercrystal",
            ("sprHyperCrystalIdle", 4), None, ("sprHyperCrystalHurt", 2), ("sprHyperCrystalDead", 4),
            None, None, None, None, None),
        (5, 0, "technomancer",
            ("sprTechnoMancerInactive", 1), ("sprTechnoMancer", 1), ("sprTechnoMancerHurt", 1), ("sprTechnoMancerDead", 1),
            ("sprTechnoMancerFire1", 1), ("sprTechnoMancerFire2", 1), None, None, None),
        (6, 1, "nothing",
            ("sprNothingMiddle", 1), ("sprNothingOn", 1), ("sprNothingOff", 1), ("sprNothingDeath", 1),
            None, None, None, None, None),
        (7, 1, "nothing2",
            ("sprNothing2Idle", 1), None, ("sprNothing2Hurt", 1), ("sprNothing2Death", 1),
            None, None, None, None, None),
        (8, 0, "van",
            ("sprVanDrive", 3), None, ("sprVanHurt", 2), ("sprVanDead", 3),
            None, ("sprVanDeactivate", 4), ("sprVanDeactivated", 1), None, None),
        (9, 0, "hostilehorror",
            ("sprEnemyHorrorIdle", 4), ("sprEnemyHorrorWalk", 4), ("sprEnemyHorrorHurt", 2), ("sprEnemyHorrorDead", 4),
            None, None, None, None, None),
        (10, 3, "last",
            ("sprLastIdle", 4), ("sprLastDash", 2), ("sprLastHurt", 2), ("sprLastDeath", 4),
            ("sprLastSpin", 4), ("sprLastDashStart", 2), ("sprLastWarpOut", 3), None, None),
    ]
    def pack_boss_anim(sheet_frames: list[Path], slug: str, state: str, spec: tuple[str, int] | None) -> tuple[int, int, tuple[int, int]]:
        if spec is None:
            return 0, 0, (0, 0)
        spr_name, cap = spec
        pths, rsn = png_frames(spr_name)
        if not pths:
            pths = [OUT_SPRITES / f"boss_{slug}_{state}_placeholder.png"]
            placeholder(pths[0], len(slug) + len(state))
            missing.append((spr_name, rsn or f"missing boss sprite {spr_name}"))
        elif cap == 1 and len(pths) > cap:  # 1:1: only deliberate stills are cut
            step = max(1, len(pths) // cap)
            pths = [pths[min(i * step, len(pths) - 1)] for i in range(cap)]
        f0 = len(sheet_frames)
        for idx_p, src in enumerate(pths):
            dest = OUT_SPRITES / f"boss_{slug}_{state}_{idx_p}.png"
            if not dest.is_file() or dest.read_bytes() != src.read_bytes():
                dest.write_bytes(src.read_bytes())
            sheet_frames.append(dest)
        return f0, len(pths), sprite_origin(spr_name)

    for bid, sh, slug, ispec, wspec, hspec, dspec, fspec, s1spec, s2spec, s3spec, gspec in boss_specs:
        sf = (boss_frames_0, boss_frames_1, boss_frames_2, boss_frames_3)[sh]
        i_f, i_c, i_o = pack_boss_anim(sf, slug, "idle", ispec)
        w_f, w_c, w_o = pack_boss_anim(sf, slug, "walk", wspec) if wspec else (i_f, i_c, i_o)
        h_f, h_c, h_o = pack_boss_anim(sf, slug, "hurt", hspec)
        d_f, d_c, d_o = pack_boss_anim(sf, slug, "dead", dspec)
        fi_f, fi_c, _ = pack_boss_anim(sf, slug, "fire", fspec)
        s1_f, s1_c, _ = pack_boss_anim(sf, slug, "sp1", s1spec)
        s2_f, s2_c, _ = pack_boss_anim(sf, slug, "sp2", s2spec)
        s3_f, s3_c, _ = pack_boss_anim(sf, slug, "sp3", s3spec)
        g_f, g_c, g_o = pack_boss_anim(sf, slug, "gun", gspec)
        boss_atlas_entries.append({
            "boss_id": bid, "sheet": sh,
            "idle_frame": i_f, "idle_count": i_c, "idle_ox": i_o[0], "idle_oy": i_o[1],
            "walk_frame": w_f, "walk_count": w_c, "walk_ox": w_o[0], "walk_oy": w_o[1],
            "hurt_frame": h_f, "hurt_count": h_c, "hurt_ox": h_o[0], "hurt_oy": h_o[1],
            "dead_frame": d_f, "dead_count": d_c, "dead_ox": d_o[0], "dead_oy": d_o[1],
            "fire_frame": fi_f, "fire_count": fi_c,
            "sp1_frame": s1_f, "sp1_count": s1_c,
            "sp2_frame": s2_f, "sp2_count": s2_c,
            "sp3_frame": s3_f, "sp3_count": s3_c,
            "gun_frame": g_f, "gun_count": g_c, "gun_ox": g_o[0], "gun_oy": g_o[1],
        })
    bfire_f, bfire_c, _ = pack_boss_anim(boss_frames_2, "fx", "bluefire", ("sprFireLilHunter", 4))
    bmis_f, bmis_c, _ = pack_boss_anim(boss_frames_2, "fx", "bigdogmissile", ("sprScrapBossMissileIdle", 2))
    bslh_f, bslh_c, _ = pack_boss_anim(boss_frames_2, "fx", "sleephurt", ("sprScrapBossSleepHurt", 2))
    cuz_i_f, cuz_i_c, _ = pack_boss_anim(boss_frames_2, "fx", "cuzidle", ("sprCuzIdle", 6))
    cuz_c_f, cuz_c_c, _ = pack_boss_anim(boss_frames_2, "fx", "cuzcry", ("sprCuzCry", 6))
    (OUT_GFX / "nt3ds_bosses.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in boss_frames_0) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_bosses.t3s")
    (OUT_GFX / "nt3ds_bosses_throne.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in boss_frames_1) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_bosses_throne.t3s")
    (OUT_GFX / "nt3ds_bosses_g1.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in boss_frames_2) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_bosses_g1.t3s")
    (OUT_GFX / "nt3ds_bosses_g2.t3s").write_text(
        "--atlas -f rgba4444 -z auto\n" +
        "\n".join(f"nt3ds_area_sprites/{p.name}" for p in boss_frames_3) + "\n",
        encoding="utf-8", newline="\n"
    )
    atlases.append("nt3ds_bosses_g2.t3s")

    # Revision 7: full Throne / Technomancer animations with their own origins.
    def crop_frames(paths: list[Path], origin: tuple[int, int]) -> tuple[int, int]:
        """Trim the transparent margin shared by all frames; the GML origin moves with it."""
        from PIL import Image
        images = [Image.open(q).convert("RGBA") for q in paths]
        boxes = [box for box in (im.getchannel("A").getbbox() for im in images) if box]
        if not boxes:
            return origin
        x0, y0 = min(b[0] for b in boxes), min(b[1] for b in boxes)
        x1, y1 = max(b[2] for b in boxes), max(b[3] for b in boxes)
        for q, im in zip(paths, images):
            im.crop((x0, y0, x1, y1)).save(q)
        return origin[0] - x0, origin[1] - y0

    fx_sheets = {
        "techno": [("Inactive", "sprTechnoMancerInactive", 0), ("Idle", "sprTechnoMancer", 0),
                   ("Activate", "sprTechnoMancerActivate", 0), ("Fire1", "sprTechnoMancerFire1", 0),
                   ("Fire2", "sprTechnoMancerFire2", 0), ("Appear", "sprTechnoMancerAppear", 0),
                   ("Disappear", "sprTechnoMancerDisappear", 0), ("Dead", "sprTechnoMancerDead", 0),
                   ("Circle", "sprNecroReviveArea", 0), ("Revive", "sprNecroRevive", 0)],
        "throne": [("Back", "sprNothingBack", 0), ("Middle", "sprNothingMiddle", 0),
                   ("Left", "sprNothingLeft", 0), ("Right", "sprNothingRight", 0),
                   ("Leg", "sprNothingLeg", 0), ("FlameIdle", "sprThroneFlameIdle", 0),
                   ("FlameBig", "sprThroneFlameBig", 0), ("Seat", "sprThroneCorpseDead", 0),
                   ("Beam", "sprNothingBeam", 4), ("Stretch", "sprNothingBeamStretch", 2),
                   ("BeamStop", "sprNothingBeamStop", 4), ("Death", "sprNothingDeath", 0), ("BigBall", "sprBigGuardianBullet", 0),
                   ("Volley", "sprHorrorBullet", 0)],
        "hunter": [("Bouncer", "sprLHBouncer", 0)],
        "mom": [("Ball", "sprFrogQueenBall", 0), ("Dying", "sprFrogQueenDying", 0), ("Acid", "sprAcidStreak", 0), ("Heal", "sprFrogHeal", 0)],
        "dog": [("Trail", "sprScrapBossMissileTrail", 0), ("Hurt", "sprScrapBossMissileHurt", 0), ("Explode", "sprBigDogExplode", 0)],
        "camp2": [("Off", "sprCampfireOff", 0), ("Log", "sprLogMenu", 0), ("Floor", "sprBackFloor", 1),
                  ("Floor2", "sprBackFloor2", 1), ("Part", "sprNothing2Part", 0),
                  ("Dead1", "sprMutant1Dead", 0), ("Dead2", "sprMutant2Dead", 0), ("Dead3", "sprMutant3Dead", 0), ("Dead4", "sprMutant4Dead", 0), ("Dead5", "sprMutant5Dead", 0), ("Dead6", "sprMutant6Dead", 0), ("Dead7", "sprMutant7Dead", 0), ("Dead8", "sprMutant8Dead", 0), ("Dead9", "sprMutant9Dead", 0), ("Dead10", "sprMutant10Dead", 0), ("Dead11", "sprMutant11Dead", 0), ("Dead12", "sprMutant12Dead", 0)],
        "nothing2": [("Idle", "sprNothing2Idle", 0), ("Hurt", "sprNothing2Hurt", 0),
                     ("Death", "sprNothing2Death", 0), ("Ball", "sprThrone2Bullet", 0),
                     ("GSpawn", "sprGuardianBulletSpawn", 0), ("BigSpawn", "sprBigGuardianBulletSpawn", 0)],
        "appear": [("All", "sprNothing2Appear", 0)],
        "win": [("Wait", "sprLastDeathWait", 0), ("Collapse", "sprLastDeathCollapse", 0),
                ("MsgIdle", "sprMessengerIdle", 0), ("MsgSigh", "sprMessengerSigh", 0),
                ("MsgWalk", "sprMessengerWalk", 0), ("Desk_Turn", "sprDeskIdleTurn", 0),
                ("Tv_Turn", "sprBigTVTurnOn", 0), ("Tv_On", "sprBigTVOn", 0),
                ("Tv_Lines", "sprBigTVLines", 0), ("Team", "sprCreditsTeam", 0), ("Die", "sprLastDeath", 0),
                ("SitB1", "sprMutant1BSit", 0), ("GositB1", "sprMutant1BGoSit", 0), ("SitB2", "sprMutant2BSit", 0), ("GositB2", "sprMutant2BGoSit", 0), ("SitB3", "sprMutant3BSit", 0), ("GositB3", "sprMutant3BGoSit", 0), ("SitB4", "sprMutant4BSit", 0), ("GositB4", "sprMutant4BGoSit", 0), ("SitB5", "sprMutant5BSit", 0), ("GositB5", "sprMutant5BGoSit", 0), ("SitB6", "sprMutant6BSit", 0), ("GositB6", "sprMutant6BGoSit", 0), ("SitB7", "sprMutant7BSit", 0), ("GositB7", "sprMutant7BGoSit", 0), ("SitB8", "sprMutant8BSit", 0), ("GositB8", "sprMutant8BGoSit", 0), ("SitB9", "sprMutant9BSit", 0), ("GositB9", "sprMutant9BGoSit", 0), ("SitB10", "sprMutant10BSit", 0), ("GositB10", "sprMutant10BGoSit", 0), ("SitB11", "sprMutant11BSit", 0), ("GositB11", "sprMutant11BGoSit", 0), ("SitB12", "sprMutant12BSit", 0), ("GositB12", "sprMutant12BGoSit", 0), ("Sit1", "sprMutant1Sit", 0), ("Gosit1", "sprMutant1GoSit", 0), ("Sit2", "sprMutant2Sit", 0), ("Gosit2", "sprMutant2GoSit", 0), ("Sit3", "sprMutant3Sit", 0), ("Gosit3", "sprMutant3GoSit", 0), ("Sit4", "sprMutant4Sit", 0), ("Gosit4", "sprMutant4GoSit", 0), ("Sit5", "sprMutant5Sit", 0), ("Gosit5", "sprMutant5GoSit", 0), ("Sit6", "sprMutant6Sit", 0), ("Gosit6", "sprMutant6GoSit", 0), ("Sit7", "sprMutant7Sit", 0), ("Gosit7", "sprMutant7GoSit", 0), ("Sit8", "sprMutant8Sit", 0), ("Gosit8", "sprMutant8GoSit", 0), ("Sit9", "sprMutant9Sit", 0), ("Gosit9", "sprMutant9GoSit", 0), ("Sit10", "sprMutant10Sit", 0), ("Gosit10", "sprMutant10GoSit", 0), ("Sit11", "sprMutant11Sit", 0), ("Gosit11", "sprMutant11GoSit", 0), ("Sit12", "sprMutant12Sit", 0), ("Gosit12", "sprMutant12GoSit", 0), ("Sit14", "sprMutant14Sit", 0), ("Gosit14", "sprMutant14GoSit", 0), ("Sit15", "sprMutant15Sit", 0), ("Gosit15", "sprMutant15GoSit", 0)],
        "activate": [("On", "sprNothingOn", 0),
                     ("Off", "sprNothingOff", 1), ("SwitchOn", "sprNothingSwitchOn", 0), ("Pipes", "sprNothingPipes", 0), ("Charge", "sprNothingBeamParticle", 0), ("Particle", "sprNothingBeamParticle", 0), ("BeamHit", "sprNothingBeamHit", 0),
                     ("FlameStart", "sprThroneFlameStart", 0),
                     # Last: its second half goes to the activate2 sheet (main.c draw_bfx).
                     ("Activate", "sprNothingActivate", 0)],
    }
    for sheet_name, specs in fx_sheets.items():
        sheet = []
        for label, spr_name, cap in specs:
            f0, count, origin = pack_boss_anim(sheet, "rv7_" + sheet_name, label.lower(), (spr_name, cap))
            origin = crop_frames(sheet[f0:f0 + count], origin)
            tag = f"NT_BFX_{sheet_name.upper()}_{label.upper()}"
            extra_defines += (f"#define {tag}_FRAME {f0}u\n#define {tag}_COUNT {count}u\n"
                              f"#define {tag}_OX {origin[0]}\n#define {tag}_OY {origin[1]}\n")
        # 27 frames of Nothing2Appear do not fit one 1024x1024 sheet: 14 per sheet.
        parts = [(sheet_name, sheet)]
        if sheet_name == "appear":
            parts = [("appear", sheet[:14]), ("appear2", sheet[14:])]
        if sheet_name == "activate":  # 20 frames of 256x188 need two sheets
            parts = [("activate", sheet[:-10]), ("activate2", sheet[-10:])]
        for part_name, frames in parts:
            (OUT_GFX / f"nt3ds_bfx_{part_name}.t3s").write_text(
                "--atlas -f rgba4444 -z auto\n" +
                "\n".join(f"nt3ds_area_sprites/{q.name}" for q in frames) + "\n",
                encoding="utf-8", newline="\n")
            atlases.append(f"nt3ds_bfx_{part_name}.t3s")

    header = extra_defines + """#ifndef NT_AREA_ATLASES_H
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
    uint16_t extra_frame, extra_count;
    int16_t extra_origin_x, extra_origin_y;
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
    uint16_t ground_flame_frame, ground_flame_count, ground_flame_out_frame, ground_flame_out_count;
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
typedef struct NtAbilityAtlas {
    unsigned shield_frame, shield_count;
    unsigned shield_dis_frame, shield_dis_count;
    unsigned mind_power_frame, mind_power_count;
    unsigned money_frame, money_count;
    unsigned robot_eat_frame, robot_eat_count;
    unsigned rogue_chest_frame, rogue_chest_count;
    unsigned rogue_chest_open_frame, rogue_chest_open_count;
    unsigned rogue_ammo_frame, rogue_ammo_count;
    unsigned rogue_explo_frame, rogue_explo_count;
    unsigned tangle_seed_frame, tangle_seed_count;
    unsigned tangle_frame, tangle_count;
    unsigned tangle_kill_frame, tangle_kill_count;
    unsigned chicken_hl_idle_frame, chicken_hl_idle_count;
    unsigned chicken_hl_walk_frame, chicken_hl_walk_count;
    unsigned chicken_hl_hurt_frame, chicken_hl_hurt_count;
    unsigned ally_appear_frame, ally_appear_count;
    unsigned ally_idle_frame, ally_idle_count;
    unsigned ally_walk_frame, ally_walk_count;
    unsigned ally_hurt_frame, ally_hurt_count;
    unsigned ally_dead_frame, ally_dead_count;
    unsigned ally_gun_frame, ally_gun_count;
    unsigned ally_dmg_frame, ally_dmg_count;
    unsigned ally_bullet_frame, ally_bullet_count;
    unsigned horror_bullet_frame, horror_bullet_count;
    unsigned rogue_strike_frame, rogue_strike_count;
} NtAbilityAtlas;

typedef struct NtCharSelectAtlas {
    const char *characters_romfs_path;
    const char *charselect_romfs_path;
    uint16_t icon_frame, icon_count;
    uint16_t splat_frame;
    uint16_t portrait_frame, portrait_count;
    uint16_t crosshair_frame, crosshair_count;
    int16_t crosshair_origin_x, crosshair_origin_y;
    uint16_t laser_sight_frame, laser_sight_count;
    int16_t laser_sight_origin_x, laser_sight_origin_y;
    uint16_t hidden_frame; /* portraits of Skeleton and Frog, then their map icons */
} NtCharSelectAtlas;
typedef struct NtPortalAtlasEntry {
    const char *name;
    uint16_t spawn_frame, spawn_count;
    uint16_t idle_frame, idle_count;
    uint16_t disappear_frame, disappear_count;
} NtPortalAtlasEntry;
typedef struct NtWeaponAtlasEntry {
    uint16_t weapon_id;
    const char *sprite_symbol;
    uint16_t frame, count;
    int16_t origin_x, origin_y;
} NtWeaponAtlasEntry;
typedef struct NtWeaponFxAtlas {
    const char *romfs_path;
    uint16_t bolt_trail_frame, bolt_trail_count;
    uint16_t plasma_trail_frame, plasma_trail_count;
    uint16_t laser_sight_player_frame, laser_sight_player_count;
    uint16_t melee_hit_wall_frame, melee_hit_wall_count;
    uint16_t deflect_frame, deflect_count;
    uint16_t smoke_frame, smoke_count;
    uint16_t dust_frame, dust_count;
    uint16_t gold_chest_frame, gold_chest_count;
    uint16_t gold_chest_open_frame, gold_chest_open_count;
    uint16_t small_explosion_frame, small_explosion_count;
    uint16_t green_explosion_frame, green_explosion_count;
    uint16_t meat_explosion_frame, meat_explosion_count;
    uint16_t blood_streak_frame, blood_streak_count;
    uint16_t laser_start_frame, laser_start_count;
    uint16_t laser_end_frame, laser_end_count;
    uint16_t lightning_spawn_frame, lightning_spawn_count;
    uint16_t lightning_hit_frame, lightning_hit_count;
    uint16_t feather_frame, feather_count;
    uint16_t leaf_frame, leaf_count;
    uint16_t shot_shell_frame, shot_shell_count;
    uint16_t wep_swap_frame, wep_swap_count;
    uint16_t heavy_shell_frame, heavy_shell_count;
    uint16_t popo_explosion_frame, popo_explosion_count;
} NtWeaponFxAtlas;
typedef struct NtMutationAtlas {
    const char *romfs_path;
    uint16_t rad_frame, rad_count;
    uint16_t big_rad_frame, big_rad_count;
    uint16_t eat_rad_frame, eat_rad_count;
    uint16_t eat_big_rad_frame, eat_big_rad_count;
    uint16_t eat_rad_plut_frame, eat_rad_plut_count;
    uint16_t eat_big_rad_plut_frame, eat_big_rad_plut_count;
    uint16_t exp_bar_frame, exp_bar_count;
    uint16_t exp_bar_level_frame, exp_bar_level_count;
    uint16_t ultra_level_frame, ultra_level_count;
    uint16_t level_up_frame, level_up_count;
    uint16_t level_up_text_frame, level_up_text_count;
    uint16_t pick_crown_text_frame, pick_crown_text_count;
    uint16_t mutation_splat_frame, mutation_splat_count;
    uint16_t skill_icon_frame, skill_icon_count;
    uint16_t skill_icon_hud_frame, skill_icon_hud_count;
    uint16_t strong_spirit_frame, strong_spirit_count;
    uint16_t strong_spirit_refill_frame, strong_spirit_refill_count;
    uint16_t hammer_head_frame, hammer_head_count;
    uint16_t hammer_head_near_frame, hammer_head_near_count;
    uint16_t gamma_guts_frame, gamma_guts_count;
    uint16_t gamma_blast_frame, gamma_blast_count;
    uint16_t necro_gun_frame, necro_gun_count;
    uint16_t popo_freak_gun_frame, popo_freak_gun_count;
    uint16_t blood_lust_frame, blood_lust_count;
    uint16_t sharp_teeth_frame, sharp_teeth_count;
    uint16_t rabbit_paw_frame, rabbit_paw_count;
    uint16_t recycle_gland_frame, recycle_gland_count;
    uint16_t lucky_shot_frame, lucky_shot_count;
    uint16_t impact_wrists_frame, impact_wrists_count;
    uint16_t eg_skill_icon_frame, eg_skill_icon_count;
    uint16_t coop_skill_icon_frame, coop_skill_icon_count;
    uint16_t level_ultra_text_frame, level_ultra_text_count;
    uint16_t eg_icon_hud_frame, eg_icon_hud_count;
    uint16_t patience_icon_hud_frame, patience_icon_hud_count;
} NtMutationAtlas;
typedef struct NtFontGlyph {
    uint16_t code;
    uint16_t frame;
    uint8_t w, h;
    int8_t offset;
    uint8_t shift;
} NtFontGlyph;
typedef struct NtBossAtlasEntry {
    uint8_t boss_id;
    uint8_t sheet;
    uint16_t idle_frame, idle_count;
    uint16_t walk_frame, walk_count;
    uint16_t hurt_frame, hurt_count;
    uint16_t dead_frame, dead_count;
    uint16_t fire_frame, fire_count;
    uint16_t sp1_frame, sp1_count;
    uint16_t sp2_frame, sp2_count;
    uint16_t sp3_frame, sp3_count;
    uint16_t gun_frame, gun_count;
    int16_t idle_origin_x, idle_origin_y;
    int16_t walk_origin_x, walk_origin_y;
    int16_t hurt_origin_x, hurt_origin_y;
    int16_t dead_origin_x, dead_origin_y;
    int16_t gun_origin_x, gun_origin_y;
} NtBossAtlasEntry;
typedef struct NtBossFxAtlas {
    const char *g1_romfs_path;
    uint16_t blue_fire_frame, blue_fire_count;
    uint16_t bigdog_missile_frame, bigdog_missile_count;
    uint16_t sleep_hurt_frame, sleep_hurt_count;
    uint16_t cuz_idle_frame, cuz_idle_count;
    uint16_t cuz_cry_frame, cuz_cry_count;
} NtBossFxAtlas;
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
extern const NtAbilityAtlas nt_ability_atlas;
extern const NtCharSelectAtlas nt_charselect_atlas;
extern const char *const nt_portal_atlas_romfs_path;
extern const NtPortalAtlasEntry nt_portal_atlas_entries[];
extern const size_t nt_portal_atlas_count;
extern const char *const nt_camp_atlas_romfs_path;
extern const NtPortalAtlasEntry nt_camp_atlas_entries[];
extern const size_t nt_camp_atlas_count;
const NtPortalAtlasEntry *nt_camp_atlas_find(const char *name);
extern const NtWeaponAtlasEntry nt_weapon_atlas_entries[];
extern const size_t nt_weapon_atlas_count;
extern const NtWeaponAtlasEntry nt_proj_atlas_entries[];
extern const size_t nt_proj_atlas_count;
extern const NtWeaponFxAtlas nt_weapon_fx_atlas;
extern const NtMutationAtlas nt_mutation_atlas;
extern const char *const nt_font_atlas_romfs_path;
extern const NtFontGlyph nt_font_glyphs[];
extern const size_t nt_font_glyph_count;
extern const char *const nt_boss_atlas_romfs_path;
extern const char *const nt_boss_throne_atlas_romfs_path;
extern const NtBossFxAtlas nt_boss_fx_atlas;
extern const NtBossAtlasEntry nt_boss_atlas_entries[];
extern const size_t nt_boss_atlas_count;
const NtAreaAtlas *nt_area_atlas_find(int area_id);
const NtEnemyAtlasSprite *nt_area1_enemy_sprite_find(const char *name);
const NtEnemyAtlasSprite *nt_area_enemy_sprite_find(int area_id, const char *name);
const NtPropAtlasSprite *nt_area_prop_sprite_find(int area_id, const char *name);
const NtEnemyAtlasSprite *nt_area_mimic_sprite_find(int area_id, const char *name);
const NtCharacterAtlasSprite *nt_character_sprite_find(uint8_t race_id);
const NtPortalAtlasEntry *nt_portal_atlas_find(const char *name);
const NtWeaponAtlasEntry *nt_weapon_atlas_find_id(uint16_t weapon_id);
const NtWeaponAtlasEntry *nt_weapon_atlas_find_sprite(const char *sprite_symbol);
const NtWeaponAtlasEntry *nt_proj_atlas_find_id(uint8_t proj_sprite_id);
const NtFontGlyph *nt_font_glyph_find(uint16_t code);
const NtBossAtlasEntry *nt_boss_atlas_find(uint8_t boss_id);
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
            f'{row.get("ground_flame_frame", 0)}, {row.get("ground_flame_count", 0)}, '
            f'{row.get("ground_flame_out_frame", 0)}, {row.get("ground_flame_out_count", 0)}, '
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
        f'const NtAbilityAtlas nt_ability_atlas = {{{ab_shield_f}, {ab_shield_c}, {ab_shield_dis_f}, {ab_shield_dis_c}, {ab_mind_f}, {ab_mind_c}, {ab_money_f}, {ab_money_c}, {ab_roboteat_f}, {ab_roboteat_c}, {ab_rogue_chest_f}, {ab_rogue_chest_c}, {ab_rogue_chest_open_f}, {ab_rogue_chest_open_c}, {ab_rogue_ammo_f}, {ab_rogue_ammo_c}, {ab_rogue_explo_f}, {ab_rogue_explo_c}, {ab_tangle_seed_f}, {ab_tangle_seed_c}, {ab_tangle_f}, {ab_tangle_c}, {ab_tangle_kill_f}, {ab_tangle_kill_c}, {ab_chk_hl_idle_f}, {ab_chk_hl_idle_c}, {ab_chk_hl_walk_f}, {ab_chk_hl_walk_c}, {ab_chk_hl_hurt_f}, {ab_chk_hl_hurt_c}, {ab_ally_appear_f}, {ab_ally_appear_c}, {ab_ally_idle_f}, {ab_ally_idle_c}, {ab_ally_walk_f}, {ab_ally_walk_c}, {ab_ally_hurt_f}, {ab_ally_hurt_c}, {ab_ally_dead_f}, {ab_ally_dead_c}, {ab_ally_gun_f}, {ab_ally_gun_c}, {ab_ally_dmg_f}, {ab_ally_dmg_c}, {ab_ally_bullet_f}, {ab_ally_bullet_c}, {ab_horror_bullet_f}, {ab_horror_bullet_c}, {ab_rogue_strike_f}, {ab_rogue_strike_c}}};',
        f'const NtCharSelectAtlas nt_charselect_atlas = {{"romfs:/gfx/nt3ds_characters.t3x", "romfs:/gfx/nt3ds_charselect.t3x", {cs_icon_frame}, {cs_icon_count}, {cs_splat_frame}, {cs_portrait_frame}, {cs_portrait_count}, {ch_frame}, {ch_count}, {ch_origin[0]}, {ch_origin[1]}, {ls_frame}, {ls_count}, {ls_origin[0]}, {ls_origin[1]}, {cs_hidden_frame}}};',
        "const NtCharacterAtlasSprite *nt_character_sprite_find(uint8_t race_id)",
        "{",
        "    size_t i;",
        "    for (i = 0; i < nt_character_sprite_count; ++i)",
        "        if (nt_character_sprites[i].race_id == race_id) return &nt_character_sprites[i];",
        "    return &nt_character_sprites[0];",
        "}",
        'const char *const nt_portal_atlas_romfs_path = "romfs:/gfx/nt3ds_portals.t3x";',
        "const NtPortalAtlasEntry nt_portal_atlas_entries[] = {",
        *[f'    {{"{p["name"]}", {p["spawn_frame"]}, {p["spawn_count"]}, {p["idle_frame"]}, {p["idle_count"]}, {p["disappear_frame"]}, {p["disappear_count"]}}},'
          for p in portal_entries],
        "};",
        "const size_t nt_portal_atlas_count = sizeof(nt_portal_atlas_entries) / sizeof(nt_portal_atlas_entries[0]);",
        'const char *const nt_camp_atlas_romfs_path = "romfs:/gfx/nt3ds_campfire.t3x";',
        "const NtPortalAtlasEntry nt_camp_atlas_entries[] = {",
        *[f'    {{"{p["name"]}", {p["spawn_frame"]}, {p["spawn_count"]}, {p["idle_frame"]}, {p["idle_count"]}, {p["disappear_frame"]}, {p["disappear_count"]}}},'
          for p in camp_entries],
        "};",
        "const size_t nt_camp_atlas_count = sizeof(nt_camp_atlas_entries) / sizeof(nt_camp_atlas_entries[0]);",
        "const NtPortalAtlasEntry *nt_camp_atlas_find(const char *name)",
        "{",
        "    size_t i;",
        "    for (i = 0; name && i < nt_camp_atlas_count; ++i)",
        "        if (strcmp(nt_camp_atlas_entries[i].name, name) == 0) return &nt_camp_atlas_entries[i];",
        "    return NULL;",
        "}",
        "const NtPortalAtlasEntry *nt_portal_atlas_find(const char *name)",
        "{",
        "    size_t i;",
        "    if (!name) return &nt_portal_atlas_entries[0];",
        "    for (i = 0; i < nt_portal_atlas_count; ++i)",
        "        if (strcmp(nt_portal_atlas_entries[i].name, name) == 0) return &nt_portal_atlas_entries[i];",
        "    return &nt_portal_atlas_entries[0];",
        "}",
        "const NtWeaponAtlasEntry nt_weapon_atlas_entries[] = {",
        *[f'    {{{w["id"]}u, "{w["sprite"]}", {w["frame"]}, {w["count"]}, {w["ox"]}, {w["oy"]}}},'
          for w in weapon_atlas_entries],
        "};",
        "const size_t nt_weapon_atlas_count = sizeof(nt_weapon_atlas_entries) / sizeof(nt_weapon_atlas_entries[0]);",
        "const NtWeaponAtlasEntry nt_proj_atlas_entries[] = {",
        *[f'    {{{p["id"]}u, "{p["sprite"]}", {p["frame"]}, {p["count"]}, {p["ox"]}, {p["oy"]}}},'
          for p in proj_atlas_entries],
        "};",
        "const size_t nt_proj_atlas_count = sizeof(nt_proj_atlas_entries) / sizeof(nt_proj_atlas_entries[0]);",
        f'const NtWeaponFxAtlas nt_weapon_fx_atlas = {{"romfs:/gfx/nt3ds_weapons.t3x", '
        f'{wep_fx["bolt_trail"][0]}, {wep_fx["bolt_trail"][1]}, '
        f'{wep_fx["plasma_trail"][0]}, {wep_fx["plasma_trail"][1]}, '
        f'{wep_fx["laser_sight_player"][0]}, {wep_fx["laser_sight_player"][1]}, '
        f'{wep_fx["melee_hit_wall"][0]}, {wep_fx["melee_hit_wall"][1]}, '
        f'{wep_fx["deflect"][0]}, {wep_fx["deflect"][1]}, '
        f'{wep_fx["smoke"][0]}, {wep_fx["smoke"][1]}, '
        f'{wep_fx["dust"][0]}, {wep_fx["dust"][1]}, '
        f'{wep_fx["gold_chest"][0]}, {wep_fx["gold_chest"][1]}, '
        f'{wep_fx["gold_chest_open"][0]}, {wep_fx["gold_chest_open"][1]}, '
        f'{wep_fx["small_explosion"][0]}, {wep_fx["small_explosion"][1]}, '
        f'{wep_fx["green_explosion"][0]}, {wep_fx["green_explosion"][1]}, '
        f'{wep_fx["meat_explosion"][0]}, {wep_fx["meat_explosion"][1]}, '
        f'{wep_fx["blood_streak"][0]}, {wep_fx["blood_streak"][1]}, '
        f'{wep_fx["laser_start"][0]}, {wep_fx["laser_start"][1]}, '
        f'{wep_fx["laser_end"][0]}, {wep_fx["laser_end"][1]}, '
        f'{wep_fx["lightning_spawn"][0]}, {wep_fx["lightning_spawn"][1]}, '
        f'{wep_fx["lightning_hit"][0]}, {wep_fx["lightning_hit"][1]}, '
        f'{wep_fx["feather"][0]}, {wep_fx["feather"][1]}, '
        f'{wep_fx["leaf"][0]}, {wep_fx["leaf"][1]}, '
        f'{wep_fx["shot_shell"][0]}, {wep_fx["shot_shell"][1]}, '
        f'{wep_fx["wep_swap"][0]}, {wep_fx["wep_swap"][1]}, '
        f'{wep_fx["heavy_shell"][0]}, {wep_fx["heavy_shell"][1]}, '
        f'{wep_fx["popo_explosion"][0]}, {wep_fx["popo_explosion"][1]}}};',
        f'const NtMutationAtlas nt_mutation_atlas = {{"romfs:/gfx/nt3ds_mutations.t3x", '
        + ", ".join(f'{mut_atlas[k][0]}, {mut_atlas[k][1]}' for k, _ in mut_specs) + "};",
        'const char *const nt_font_atlas_romfs_path = "romfs:/gfx/nt3ds_font.t3x";',
        "const NtFontGlyph nt_font_glyphs[] = {",
        *[f'    {{{g["code"]}u, {g["frame"]}u, {g["w"]}u, {g["h"]}u, {g["offset"]}, {g["shift"]}u}},'
          for g in font_glyphs],
        "};",
        "const size_t nt_font_glyph_count = sizeof(nt_font_glyphs) / sizeof(nt_font_glyphs[0]);",
        "const NtFontGlyph *nt_font_glyph_find(uint16_t code)",
        "{",
        "    size_t i;",
        "    if (code >= 32u && code <= 126u && (size_t)(code - 32u) < nt_font_glyph_count &&",
        "        nt_font_glyphs[code - 32u].code == code) {",
        "        return &nt_font_glyphs[code - 32u];",
        "    }",
        "    for (i = 0; i < nt_font_glyph_count; ++i)",
        "        if (nt_font_glyphs[i].code == code) return &nt_font_glyphs[i];",
        "    return 0;",
        "}",
        "const NtWeaponAtlasEntry *nt_weapon_atlas_find_id(uint16_t weapon_id)",
        "{",
        "    size_t i;",
        "    for (i = 0; i < nt_weapon_atlas_count; ++i)",
        "        if (nt_weapon_atlas_entries[i].weapon_id == weapon_id) return &nt_weapon_atlas_entries[i];",
        "    return 0;",
        "}",
        "const NtWeaponAtlasEntry *nt_weapon_atlas_find_sprite(const char *sprite_symbol)",
        "{",
        "    size_t i;",
        "    if (!sprite_symbol) return 0;",
        "    for (i = 0; i < nt_weapon_atlas_count; ++i)",
        "        if (strcmp(nt_weapon_atlas_entries[i].sprite_symbol, sprite_symbol) == 0) return &nt_weapon_atlas_entries[i];",
        "    return 0;",
        "}",
        "const NtWeaponAtlasEntry *nt_proj_atlas_find_id(uint8_t proj_sprite_id)",
        "{",
        "    if (proj_sprite_id == 0u || (size_t)proj_sprite_id > nt_proj_atlas_count) return 0;",
        "    return &nt_proj_atlas_entries[proj_sprite_id - 1u];",
        "}",
        'const char *const nt_boss_atlas_romfs_path = "romfs:/gfx/nt3ds_bosses.t3x";',
        'const char *const nt_boss_throne_atlas_romfs_path = "romfs:/gfx/nt3ds_bosses_throne.t3x";',
        f'const NtBossFxAtlas nt_boss_fx_atlas = {{"romfs:/gfx/nt3ds_bosses_g1.t3x", {bfire_f}u, {bfire_c}u, {bmis_f}u, {bmis_c}u, {bslh_f}u, {bslh_c}u, {cuz_i_f}u, {cuz_i_c}u, {cuz_c_f}u, {cuz_c_c}u}};',
        "const NtBossAtlasEntry nt_boss_atlas_entries[] = {",
        *[f'    {{{b["boss_id"]}u, {b["sheet"]}u, {b["idle_frame"]}u, {b["idle_count"]}u, {b["walk_frame"]}u, {b["walk_count"]}u, {b["hurt_frame"]}u, {b["hurt_count"]}u, {b["dead_frame"]}u, {b["dead_count"]}u, {b["fire_frame"]}u, {b["fire_count"]}u, {b["sp1_frame"]}u, {b["sp1_count"]}u, {b["sp2_frame"]}u, {b["sp2_count"]}u, {b["sp3_frame"]}u, {b["sp3_count"]}u, {b["gun_frame"]}u, {b["gun_count"]}u, {b["idle_ox"]}, {b["idle_oy"]}, {b["walk_ox"]}, {b["walk_oy"]}, {b["hurt_ox"]}, {b["hurt_oy"]}, {b["dead_ox"]}, {b["dead_oy"]}, {b["gun_ox"]}, {b["gun_oy"]}}},'
          for b in boss_atlas_entries],
        "};",
        "const size_t nt_boss_atlas_count = sizeof(nt_boss_atlas_entries) / sizeof(nt_boss_atlas_entries[0]);",
        "const NtBossAtlasEntry *nt_boss_atlas_find(uint8_t boss_id)",
        "{",
        "    size_t i;",
        "    for (i = 0; i < nt_boss_atlas_count; ++i)",
        "        if (nt_boss_atlas_entries[i].boss_id == boss_id) return &nt_boss_atlas_entries[i];",
        "    return 0;",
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
