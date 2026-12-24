#!/usr/bin/env python3
"""
Generates data/nt_weapon_data.h and data/nt_weapon_data.c directly from
../nt-recreated-public/ (macros_general.gml, scrWeapons.gml, scrFire.gml,
and objects/*/{Create_0,Other_11,*.yy}) for Hito 6 (Arsenal Completo).

ZERO hardcoded numeric weapon IDs: every weapon is keyed by its exact GML
wep_* macro name and parsed directly from scrFire.gml + Burst objects.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GML = ROOT / "ref"
OUT_H = ROOT / "data" / "nt_weapon_data.h"
OUT_C = ROOT / "data" / "nt_weapon_data.c"

STARTERS_OOS = set()  # rusty revolver and frog pistol: Crown Vault ProtoChest
CUT_OOS = {
    "wep_sentry_gun", "wep_ion_cannon", "wep_party_gun",
    "wep_dog_spin_attack", "wep_dog_missile"
}
SLICE_ORDER_MACROS = [
    "wep_revolver", "wep_machinegun", "wep_shotgun", "wep_crossbow",
    "wep_grenade_launcher", "wep_plasma_gun", "wep_shovel"
]

# Burst objects -> (real_proj, burst_count, burst_interval, pellets_per_tick, smin, smax, spread, dmg_ov)
# Verified directly from objects/<Burst>/{Create_0,Other_11}.gml
BURST_PROFILES = {
    "Burst":         ("Bullet1",      3, 2, 1, 16.0, 16.0,  2.0, None),
    "HeavyBurst":    ("HeavyBullet",  3, 2, 1, 16.0, 16.0,  1.0, None),
    "HyperBurst":    ("Bullet1",      6, 1, 1, 20.0, 20.0,  2.0, None),
    "PopBurst":      ("Bullet2",      3, 2, 1, 16.0, 16.0,  8.0, None),
    "SlugBurst":     ("Slug",         3, 3, 1, 18.0, 18.0,  4.0, None),
    "SplinterBurst": ("Splinter",     6, 1, 2, 16.0, 24.0, 16.0, None),
    "NadeBurst":     ("SmallGrenade", 3, 2, 1, 13.0, 15.0,  4.0, None),
    "WaveBurst":     ("Bullet2",      7, 1, 2, 16.0, 16.0,  4.0, None),
    "DragonBurst":   ("Flame",        7, 1, 3, 10.0, 13.0, 12.0, None),
    "FlameBurst":    ("Flame",       12, 1, 2,  6.0,  8.0, 12.0, None),
    "SawBurst":      ("Shank",       12, 1, 1,  2.0,  2.0, 15.0, None),
    "IDPDBurst":     ("Bullet1",      2, 2, 1, 16.0, 16.0,  2.0, None),
    "LaserCannon":   ("Laser",        3, 1, 1,  0.0,  0.0,  2.0, None),
}

# Exact GML overrides keyed ONLY by wep_* symbol (never numeric IDs!) for cases where
# scrFire.gml uses for-loops, helper scripts, or multi-weapon fallthroughs.
SYMBOL_OVERRIDES = {
    "wep_shotgun":                {"proj": "Bullet2", "pellets": 7,  "pat": 1, "smin": 12.0, "smax": 18.0, "spread": 20.0, "recoil": 4.0, "pkb": 0.0},
    "wep_golden_shotgun":         {"proj": "Bullet2", "pellets": 8,  "pat": 1, "smin": 12.0, "smax": 18.0, "spread": 20.0, "recoil": 4.0, "pkb": 0.0},
    "wep_double_shotgun":         {"proj": "Bullet2", "pellets": 14, "pat": 1, "smin": 12.0, "smax": 18.0, "spread": 30.0, "recoil": 8.0, "pkb": 2.0},
    "wep_auto_shotgun":           {"proj": "Bullet2", "pellets": 6,  "pat": 1, "smin": 12.0, "smax": 18.0, "spread": 15.0, "recoil": 4.0, "pkb": 0.0},
    "wep_sawed_off_shotgun":      {"proj": "Bullet2", "pellets": 20, "pat": 1, "smin": 12.0, "smax": 18.0, "spread": 45.0, "recoil": 9.0, "pkb": 2.0},
    "wep_ultra_shotgun":          {"proj": "UltraShell", "pellets": 9, "pat": 1, "smin": 12.0, "smax": 18.0, "spread": 22.0, "pkb": 2.0},
    "wep_bouncer_shotgun":        {"proj": "BouncerBullet", "pellets": 6, "pat": 1, "smin": 6.0, "smax": 6.0, "spread": 3.0},
    "wep_crossbow":               {"proj": "Bolt", "pellets": 1, "pat": 0, "smin": 24.0, "smax": 24.0, "spread": 0.0},
    "wep_auto_crossbow":          {"proj": "Bolt", "pellets": 1, "pat": 0, "smin": 24.0, "smax": 24.0, "spread": 5.0},
    "wep_triple_machinegun":      {"pellets": 3, "fstep": 15.0, "pat": 1, "spread": 3.0},
    "wep_quadruple_machinegun":   {"pellets": 4, "fstep": 10.0, "pat": 1, "spread": 3.0},
    "wep_double_minigun":         {"pellets": 2, "fstep": 6.0,  "pat": 1, "spread": 12.0},
    "wep_shovel":                 {"pellets": 3, "fstep": 60.0, "pat": 4, "spread": 0.0, "pkb": -6.0, "spr": "sprHeavySlash"},
    "wep_ultra_shovel":           {"pellets": 3, "fstep": 60.0, "pat": 4, "spread": 0.0, "pkb": -7.0, "spr": "sprUltraSlash"},
    "wep_super_crossbow":         {"pellets": 5, "fstep": 5.0,  "pat": 1, "spread": 0.0},
    "wep_super_splinter_gun":     {"proj": "Splinter", "pellets": 5, "fstep": 6.0, "pat": 1, "smin": 16.0, "smax": 24.0, "spread": 4.0},
    "wep_splinter_pistol":        {"proj": "Splinter", "pellets": 4, "pat": 1, "smin": 16.0, "smax": 24.0, "spread": 4.0},
    "wep_splinter_gun":           {"proj": "Splinter", "pellets": 3, "pat": 1, "fstep": 6.0, "smin": 16.0, "smax": 20.0, "spread": 10.0},
    "wep_golden_splinter_gun":    {"proj": "Splinter", "pellets": 3, "pat": 1, "fstep": 6.0, "smin": 16.0, "smax": 20.0, "spread": 10.0},
    "wep_super_bazooka":          {"pellets": 3, "fstep": 10.0, "pat": 1, "spread": 6.0},
    "wep_super_disc_gun":         {"pellets": 3, "fstep": 15.0, "pat": 1, "smin": 5.0, "smax": 5.0, "spread": 2.0},
    "wep_seeker_shotgun":         {"pellets": 6, "fstep": 0.0, "pat": 1, "smin": 8.0, "smax": 8.0, "spread": 70.0},
    "wep_grenade_shotgun":        {"pellets": 5, "fstep": 10.0, "pat": 1, "spread": 17.0, "smin": 8.0, "smax": 12.0},
    "wep_auto_grenade_shotgun":   {"pellets": 5, "fstep": 10.0, "pat": 1, "spread": 17.0, "smin": 8.0, "smax": 12.0},
    "wep_super_plasma_cannon":    {"proj": "PlasmaHuge", "pellets": 1, "fstep": 0.0, "pat": 0, "smin": 1.5, "smax": 1.5, "spread": 1.0},
    "wep_eraser":                 {"proj": "Bullet2", "pellets": 17, "fstep": 0.0, "pat": 1, "smin": 10.0, "smax": 18.0, "spread": 1.0},
    "wep_super_slugger":          {"proj": "Slug", "pellets": 5, "fstep": 6.0, "pat": 1, "smin": 18.0, "smax": 18.0, "spread": 4.0},
    "wep_laser_pistol":           {"proj": "Laser", "pat": 3, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 3.0, "dmg": 10.0},
    "wep_golden_laser_pistol":    {"proj": "Laser", "pat": 3, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 3.0, "dmg": 10.0},
    "wep_ultra_laser_pistol":     {"proj": "Laser", "pat": 3, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 1.0, "dmg": 18.0},
    "wep_laser_rifle":            {"proj": "Laser", "pat": 2, "bc": 3, "bi": 2, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 2.0, "dmg": 10.0},
    "wep_laser_minigun":          {"proj": "Laser", "pat": 3, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 3.0, "dmg": 10.0},
    "wep_laser_cannon":           {"proj": "Laser", "pat": 3, "pellets": 5, "fstep": 8.0, "smin": 0.0, "smax": 0.0, "spread": 4.0, "dmg": 10.0},
    "wep_lightning_pistol":       {"proj": "Lightning", "pat": 3, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 6.0, "dmg": 12.0},
    "wep_lightning_rifle":        {"proj": "Lightning", "pat": 2, "bc": 3, "bi": 2, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 6.0, "dmg": 12.0},
    "wep_lightning_smg":          {"proj": "Lightning", "pat": 3, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 12.0, "dmg": 10.0},
    "wep_lightning_shotgun":      {"proj": "Lightning", "pat": 3, "pellets": 8, "fstep": 8.0, "smin": 0.0, "smax": 0.0, "spread": 18.0, "dmg": 10.0},
    "wep_lightning_cannon":       {"proj": "LightningBall", "pat": 0, "pellets": 1, "smin": 3.0, "smax": 3.0, "spread": 5.0, "dmg": 8.0},
    "wep_plasma_rifle":           {"proj": "PlasmaBall", "pat": 2, "bc": 3, "bi": 2, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 5.0},
    "wep_plasma_minigun":         {"proj": "PlasmaBall", "pat": 0, "pellets": 1, "smin": 1.0, "smax": 1.0, "spread": 10.0},
    "wep_flamethrower":           {"proj": "Flame", "pat": 2, "bc": 12, "bi": 1, "pellets": 2, "smin": 6.0, "smax": 8.0, "spread": 12.0, "dmg": 2.0},
    "wep_flame_shotgun":          {"proj": "FlameShell", "pat": 1, "pellets": 6, "smin": 12.0, "smax": 18.0, "spread": 20.0, "dmg": 3.0},
    "wep_double_flame_shotgun":   {"proj": "FlameShell", "pat": 1, "pellets": 14, "smin": 12.0, "smax": 18.0, "spread": 15.0, "dmg": 3.0},
    "wep_auto_flame_shotgun":     {"proj": "FlameShell", "pat": 1, "pellets": 6, "smin": 12.0, "smax": 18.0, "spread": 20.0, "dmg": 3.0},
    "wep_sticky_launcher":        {"proj": "StickyGrenade", "spr": "sprStickyGrenade", "pat": 0, "pellets": 1, "smin": 11.0, "smax": 11.0, "spread": 3.0, "dmg": 15.0},
    "wep_golden_nuke_launcher":   {"proj": "Nuke", "spr": "sprGoldNuke", "pat": 0, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 2.0, "dmg": 30.0},
    "wep_golden_disc_gun":        {"proj": "Disc", "spr": "sprGoldDisc", "pat": 0, "pellets": 1, "smin": 5.0, "smax": 5.0, "spread": 5.0, "dmg": 12.0},
    "wep_golden_crossbow":        {"proj": "Bolt", "spr": "sprBoltGold", "pat": 0, "pellets": 1, "smin": 24.0, "smax": 24.0, "spread": 0.0, "dmg": 20.0},
    "wep_golden_grenade_launcher":{"proj": "Grenade", "spr": "sprGoldGrenade", "pat": 0, "pellets": 1, "smin": 10.0, "smax": 10.0, "spread": 3.0, "dmg": 15.0},
    "wep_golden_bazooka":         {"proj": "Rocket", "spr": "sprGoldRocket", "pat": 0, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 3.0, "dmg": 15.0},
    "wep_rusty_revolver":         {"proj": "Bullet1", "spr": "sprBullet1", "pat": 0, "pellets": 1, "smin": 16.0, "smax": 16.0, "spread": 4.0, "dmg": 3.0, "recoil": 4.0},
    "wep_frog_pistol":            {"proj": "EnemyBullet2", "spr": "sprScorpionBullet", "pat": 1, "pellets": 3, "smin": 10.0, "smax": 14.0, "spread": 6.0, "dmg": 6.0, "recoil": 2.0},
    "wep_golden_frog_pistol":     {"proj": "EnemyBullet2", "spr": "sprScorpionBullet", "pat": 1, "pellets": 3, "smin": 10.0, "smax": 14.0, "spread": 6.0, "dmg": 6.0},
    "wep_electric_guitar":        {"proj": "Slash", "spr": "sprHeavySlash", "pat": 4, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 0.0, "dmg": 26.0, "recoil": -4.0, "pkb": -6.0},
    "wep_wrench":                 {"proj": "Slash", "spr": "sprSlash", "pat": 4, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 0.0, "dmg": 8.0, "recoil": -4.0, "pkb": -6.0},
    "wep_golden_wrench":          {"proj": "Slash", "spr": "sprSlash", "pat": 4, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 0.0, "dmg": 8.0, "recoil": -4.0, "pkb": -6.0},
    "wep_energy_sword":           {"proj": "EnergySlash", "spr": "sprEnergySlash", "pat": 4, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 0.0, "dmg": 22.0, "recoil": -4.0, "pkb": -7.0},
    "wep_jackhammer":             {"proj": "Shank", "spr": "sprShank", "pat": 2, "bc": 12, "bi": 1, "pellets": 1, "smin": 4.0, "smax": 4.0, "spread": 15.0, "dmg": 6.0, "recoil": -8.0, "pkb": 0.0},
    "wep_lightning_hammer":       {"proj": "LightningSlash", "spr": "sprLightningSlash", "pat": 4, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 0.0, "dmg": 14.0, "recoil": -4.0, "pkb": -7.0},
    "wep_black_sword":            {"proj": "Slash", "spr": "sprSlash", "pat": 4, "pellets": 1, "smin": 2.0, "smax": 2.0, "spread": 0.0, "dmg": 12.0, "recoil": -7.0, "pkb": -8.0},
    "wep_chicken_sword":          {"proj": "Slash", "spr": "sprSlash", "pat": 4, "pellets": 1, "smin": 0.0, "smax": 0.0, "spread": 0.0, "dmg": 6.0, "recoil": -6.0, "pkb": -4.0},
    "wep_rogue_rifle":            {"proj": "Bullet1", "spr": "sprRogueBullet", "pat": 2, "bc": 3, "bi": 2, "pellets": 1, "smin": 16.0, "smax": 16.0, "spread": 2.0, "dmg": 3.0, "recoil": 4.0},
    "wep_eggplant":               {"proj": "Slash", "spr": "sprSlash", "pat": 4, "pellets": 0, "smin": 0.0, "smax": 0.0, "spread": 0.0, "dmg": 0.0, "recoil": 0.0, "pkb": 0.0},
    "wep_gun_gun":                {"proj": "Bullet1", "spr": "sprGunGunFire", "pat": 0, "pellets": 1, "smin": 12.0, "smax": 12.0, "spread": 4.0, "dmg": 3.0},
}

# scrFire.gml / burst objects, re-checked weapon by weapon (2026-12-21).
GML_FIXES = {
    "wep_bazooka": {"spread": 3.0}, "wep_gatling_bazooka": {"spread": 12.0},
    "wep_golden_bazooka": {"dmg": 20.0},
    "wep_slugger": {"spread": 5.0}, "wep_golden_slugger": {"spread": 5.0},
    "wep_gatling_slugger": {"spread": 6.0, "smin": 18.0, "smax": 18.0},
    "wep_golden_plasma_gun": {"smin": 3.0, "smax": 3.0},
    "wep_flak_cannon": {"smin": 11.0, "smax": 13.0},
    "wep_super_flak_cannon": {"smin": 10.0, "smax": 11.0},
    "wep_heavy_revolver": {"spread": 1.0}, "wep_heavy_machinegun": {"spread": 3.0},
    "wep_heavy_crossbow": {"spread": 0.0},
    "wep_plasma_rifle": {"pat": 0, "bc": 1, "bi": 0, "spread": 3.0},
    "wep_laser_rifle": {"pat": 3, "bc": 1, "bi": 0},
    "wep_lightning_rifle": {"pat": 3, "bc": 1, "bi": 0},
    "wep_laser_cannon": {"pat": 3, "bc": 1, "bi": 0},
    "wep_golden_nuke_launcher": {"dmg": 50.0},
    "wep_golden_disc_gun": {"smin": 6.0, "smax": 6.0, "dmg": 6.0},
    "wep_flame_shotgun": {"spread": 15.0, "dmg": 2.0},
    "wep_auto_flame_shotgun": {"spread": 10.0, "dmg": 2.0},
    "wep_double_flame_shotgun": {"dmg": 2.0},
    "wep_incinerator": {"pellets": 3, "fstep": 18.0, "pat": 1, "spread": 5.0, "smin": 16.0, "smax": 16.0},
    "wep_grenade_shotgun": {"pellets": 4, "fstep": 0.0, "smin": 10.0, "smax": 15.0},
    "wep_auto_grenade_shotgun": {"pellets": 3, "fstep": 0.0, "smin": 10.0, "smax": 15.0},
    "wep_bouncer_shotgun": {"pellets": 7, "fstep": 10.0},
    "wep_super_bazooka": {"pellets": 5, "fstep": 6.0, "spread": 0.0},
    "wep_super_disc_gun": {"pellets": 5, "fstep": 7.0},
    "wep_super_slugger": {"fstep": 10.0},
    "wep_double_minigun": {"fstep": 14.0},
    "wep_heavy_grenade_launcher": {"smin": 10.0, "smax": 11.0},
    "wep_rogue_rifle": {"bc": 2},
    "wep_splinter_gun": {"pellets": 5, "fstep": 0.0, "smin": 20.0, "smax": 24.0},
    "wep_golden_splinter_gun": {"pellets": 5, "fstep": 0.0, "smin": 20.0, "smax": 24.0},
    "wep_super_splinter_gun": {"pellets": 2, "fstep": 0.0, "pat": 2, "bc": 6, "bi": 1, "spread": 16.0},
    "wep_wave_gun": {"pellets": 2, "spread": 2.0},
    "wep_flamethrower": {"spread": 0.0},
    "wep_dragon": {"pellets": 4, "spread": 0.0, "smin": 10.0, "smax": 13.0},
}
# wkick / knockback of scr_weapon_post (bursts: the burst object's own call).
for _sym, _kick, _pkb in (("wep_laser_pistol", 2, 0), ("wep_golden_laser_pistol", 2, 0),
        ("wep_laser_rifle", 5, 0), ("wep_laser_minigun", 8, 0.6), ("wep_slugger", 8, 0),
        ("wep_golden_slugger", 8, 0), ("wep_gatling_slugger", 10, 0), ("wep_assault_slugger", 8, 0),
        ("wep_wave_gun", 7, 0), ("wep_flamethrower", 2, 0), ("wep_laser_cannon", 5, 0),
        ("wep_super_splinter_gun", 9, 0), ("wep_pop_rifle", 2, 0), ("wep_grenade_rifle", 5, 0),
        ("wep_heavy_assault_rifle", 6, 0), ("wep_ultra_shovel", -6, -8), ("wep_ultra_shotgun", 7, 0)):
    GML_FIXES.setdefault(_sym, {}).update({"recoil": float(_kick), "pkb": float(_pkb)})

for _sym, _fix in GML_FIXES.items():
    SYMBOL_OVERRIDES.setdefault(_sym, {}).update(_fix)

# Canonical projectile sprite list packed into nt3ds_weapons.t3x (index 0 = none/fallback)
PROJ_SPRITE_LIST = [
    "sprBullet1", "sprBullet2", "sprHeavyBullet", "sprUltraBullet", "sprUltraShell",
    "sprBouncerBullet", "sprSlugBullet", "sprHeavySlug", "sprFlakBullet", "sprSuperFlakBullet",
    "sprFireShell", "sprBolt", "sprBoltGold", "sprToxicBolt", "sprHeavyBolt", "sprUltraBolt",
    "sprSplinter", "sprSeeker", "sprDisc", "sprGoldDisc",
    "sprGrenade", "sprGoldGrenade", "sprHeavyNade", "sprPopoNade", "sprUltraGrenade",
    "sprClusterNade", "sprMininade", "sprStickyGrenade", "sprToxicGrenade", "sprBloodGrenade",
    "sprBloodBall", "sprRocket", "sprGoldRocket", "sprNuke", "sprGoldNuke",
    "sprFlare", "sprFlameBall", "sprTrapFire", "sprLaser", "sprLightning",
    "sprLightningBall", "sprPlasmaBall", "sprPlasmaBallBig", "sprPlasmaBallHuge",
    "sprSlash", "sprHeavySlash", "sprMegaSlash", "sprEnergySlash", "sprHeavyEnergySlash",
    "sprBloodSlash", "sprLightningSlash", "sprUltraSlash", "sprShank", "sprEnergyShank",
    "sprScorpionBullet", "sprGunGunFire", "sprRogueBullet",
]
PROJ_SPRITE_ID = {name: i + 1 for i, name in enumerate(PROJ_SPRITE_LIST)}

OBJ_DEFAULT_SPRITE = {
    "Bullet1": "sprBullet1", "Bullet2": "sprBullet2", "HeavyBullet": "sprHeavyBullet",
    "UltraBullet": "sprUltraBullet", "UltraShell": "sprUltraShell",
    "BouncerBullet": "sprBouncerBullet", "Slug": "sprSlugBullet", "HeavySlug": "sprHeavySlug",
    "HyperSlug": "sprSlugBullet", "FlakBullet": "sprFlakBullet", "SuperFlakBullet": "sprSuperFlakBullet",
    "FlameShell": "sprFireShell", "Bolt": "sprBolt", "ToxicBolt": "sprToxicBolt",
    "HeavyBolt": "sprHeavyBolt", "UltraBolt": "sprUltraBolt", "Splinter": "sprSplinter",
    "Seeker": "sprSeeker", "Disc": "sprDisc", "Grenade": "sprGrenade",
    "HeavyGrenade": "sprHeavyNade", "HyperGrenade": "sprPopoNade", "UltraGrenade": "sprUltraGrenade",
    "ClusterNade": "sprClusterNade", "SmallGrenade": "sprMininade",
    "StickyGrenade": "sprStickyGrenade", "ToxicGrenade": "sprToxicGrenade",
    "BloodGrenade": "sprBloodGrenade", "BloodBall": "sprBloodBall",
    "Rocket": "sprRocket", "Nuke": "sprNuke", "Flare": "sprFlare",
    "FlameBall": "sprFlameBall", "Flame": "sprTrapFire", "Laser": "sprLaser",
    "Lightning": "sprLightning", "LightningBall": "sprLightningBall",
    "PlasmaBall": "sprPlasmaBall", "PlasmaBig": "sprPlasmaBallBig",
    "PlasmaHuge": "sprPlasmaBallHuge", "Devastator": "sprPlasmaBall",
    "Slash": "sprSlash", "EnergySlash": "sprEnergySlash", "EnergyHammerSlash": "sprHeavyEnergySlash",
    "BloodSlash": "sprBloodSlash", "LightningSlash": "sprLightningSlash",
    "UltraSlash": "sprUltraSlash", "Shank": "sprShank", "EnergyShank": "sprEnergyShank",
    "EnemyBullet2": "sprScorpionBullet", "ToxicGas": "sprScorpionBullet",
}

def c_str(s: str) -> str:
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'

def parse_macros():
    path = GML / "scripts/macros_general/macros_general.gml"
    id_to_macro, macro_line = {}, {}
    for idx, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        m = re.match(r"^\s*#macro\s+(wep_\w+)\s+(\d+)", line)
        if m:
            id_to_macro[int(m.group(2))] = m.group(1)
            macro_line[m.group(1)] = idx
    return id_to_macro, macro_line

def parse_scr_weapons(id_to_macro, macro_line):
    path = GML / "scripts/scrWeapons/scrWeapons.gml"
    weapons = {}
    for idx, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        m = re.match(r"^\s*(wep_\w+)\[(\d+)\]\s*=\s*(.+?)\s*;?\s*(?://.*)?$", line)
        if m:
            field, wid_s, val = m.group(1), m.group(2), m.group(3).strip().rstrip(";")
            wid = int(wid_s)
            if wid not in weapons:
                mac = id_to_macro.get(wid, f"wep_{wid}")
                weapons[wid] = {
                    "id": wid, "macro": mac, "macro_line": macro_line.get(mac, 0),
                    "first_line": idx, "last_line": idx,
                }
            weapons[wid][field] = val
            weapons[wid]["last_line"] = idx
    return weapons

def parse_scr_fire():
    path = GML / "scripts/scrFire/scrFire.gml"
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    cases = {}
    cur_cases = []
    cur_start = None
    for idx, line in enumerate(lines, 1):
        mc = re.match(r"^\s*case\s+(wep_\w+)\s*:", line)
        if mc:
            if cur_cases and cur_start is not None:
                prev = ""
                for j in range(idx - 2, -1, -1):
                    if lines[j].strip():
                        prev = lines[j].strip()
                        break
                if not prev.startswith("case "):
                    for c in cur_cases:
                        cases[c] = (cur_start, idx - 1)
                    cur_cases = []
                    cur_start = idx
            if cur_start is None:
                cur_start = idx
            cur_cases.append(mc.group(1))
        elif re.match(r"^\s*break\s*;?\s*$", line) and cur_cases:
            for c in cur_cases:
                cases[c] = (cur_start, idx)
            cur_cases = []
            cur_start = None
    if cur_cases and cur_start is not None:
        for c in cur_cases:
            cases[c] = (cur_start, len(lines))
    return lines, cases

def parse_proj_defaults(obj_name: str):
    cf = GML / "objects" / obj_name / "Create_0.gml"
    dmg, kb = 3.0, 4.0
    src = f"objects/{obj_name}/Create_0.gml:1"
    if cf.exists():
        for idx, line in enumerate(cf.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            m = re.match(r"^\s*damage\s*=\s*([0-9.]+)", line)
            if m:
                dmg = float(m.group(1))
                src = f"objects/{obj_name}/Create_0.gml:{idx}"
            mk = re.match(r"^\s*knockback_speed\s*=\s*([0-9.]+)", line)
            if mk:
                kb = float(mk.group(1))
    return dmg, kb, src

def extract_fire_profile(mac, ammo_type, fire_lines, fire_cases):
    f0, f1 = fire_cases.get(mac, (0, 0))
    body = "\n".join(fire_lines[f0 - 1:f1]) if f0 else ""
    proj = "Bullet1"
    bc, bi = 1, 0
    smin, smax = 16.0, 16.0
    spread = 0.0
    pellets = 1
    fstep = 0.0

    # 1. Detect real projectile / burst object created in scrFire.gml
    skip = {"Dust", "Smoke", "Shell", "HeavyShell", "CaveSparkle", "DragonSound", "FlameSound"}
    for m2 in re.finditer(r"(?:scr_projectile_create|scr_damage_create|instance_create)\s*\([^,]+,\s*[^,]+,\s*([A-Z]\w+)", body):
        cand = m2.group(1)
        if cand not in skip:
            proj = cand
            break
    if "scr_lightning_create" in body:
        proj = "Lightning"

    # 2. Expand Burst objects from GML Create_0 + Other_11
    if proj in BURST_PROFILES:
        rproj, bc, bi, pel_b, bsmin, bsmax, bsprd, bdmg = BURST_PROFILES[proj]
        proj = rproj
        pellets = pel_b
        smin, smax = bsmin, bsmax
        spread = bsprd
        dmg, kb, psrc = parse_proj_defaults(proj)
        if bdmg is not None:
            dmg = bdmg
    else:
        dmg, kb, psrc = parse_proj_defaults(proj)
        ms = re.search(r"scr_projectile_create\s*\([^,]+,\s*[^,]+,\s*[A-Z]\w+,\s*[^,]+,\s*([^\)\r\n]+)", body)
        if ms:
            sarg = ms.group(1).strip()
            mr = re.search(r"random_range\s*\(\s*([0-9.]+)\s*,\s*([0-9.]+)\s*\)", sarg)
            if mr:
                smin, smax = float(mr.group(1)), float(mr.group(2))
            else:
                mn = re.match(r"([0-9.]+)", sarg)
                if mn:
                    smin = smax = float(mn.group(1))
        msp = re.search(r"scr_projectile_spread\s*\(\s*([0-9.]+)", body)
        if msp:
            spread = float(msp.group(1))
        mrep = re.search(r"repeat\s*\(?\s*(\d+)\s*\)?", body)
        if mrep:
            pellets = min(int(mrep.group(1)), 32)
        msh = re.search(r"scr_projectile_shift\s*\(\s*(?:i\s*\*\s*)?([0-9.]+)", body)
        if msh:
            fstep = float(msh.group(1))

    # Inline damage override
    md = re.search(r"\bdamage\s*=\s*([0-9.]+)", body)
    if md:
        dmg = float(md.group(1))

    # Recoil & player knockback from scr_weapon_post(dir, shake, recoil, kickback/wkick, pkb)
    recoil, pkb = 4.0, 0.0
    mpost = re.search(r"scr_weapon_post\s*\(([^)]+)\)", body)
    if mpost:
        parts = [p.strip() for p in mpost.group(1).split(",")]
        if len(parts) >= 4:
            mrec = re.match(r"(-?[0-9.]+)", parts[3])
            if mrec: recoil = float(mrec.group(1))
        if len(parts) >= 5:
            mpk = re.match(r"(-?[0-9.]+)", parts[4])
            if mpk: pkb = float(mpk.group(1))
    if mac == "wep_plasma_gun":
        pkb = 3.0

    # Sound
    snd = "sndPistol"
    msnd = re.search(r"snd_play(?:_gun)?\s*\(\s*(snd\w+)", body)
    if msnd:
        snd = msnd.group(1)

    # Projectile sprite: check explicit sprite_index override in scrFire.gml first
    proj_spr = OBJ_DEFAULT_SPRITE.get(proj, "sprBullet1")
    for mspr in re.finditer(r"sprite_index\s*=\s*(spr\w+)", body):
        cand_spr = mspr.group(1)
        if cand_spr in PROJ_SPRITE_ID:
            if "Gold" in cand_spr and "golden" not in mac:
                continue
            proj_spr = cand_spr
            break

    # Pattern classification (BURST takes priority so Jackhammer/Flamethrower/Dragon run their timed bursts!)
    if bc > 1:
        pat = 2  # BURST
    elif ammo_type == 0 or "Slash" in proj or "Shank" in proj:
        pat = 4  # MELEE
    elif proj in ("Laser", "Lightning"):
        pat = 3  # BEAM
    elif proj in ("Flame", "FlameBall", "Flare"):
        pat = 5  # FIELD
    elif pellets > 1 or fstep > 0.0:
        pat = 1  # FAN
    else:
        pat = 0  # DIRECT

    # Apply exact symbol-keyed overrides (for loops/fallthroughs)
    ov = SYMBOL_OVERRIDES.get(mac)
    if ov:
        if "proj" in ov:
            proj = ov["proj"]
            dmg_d, kb_d, psrc = parse_proj_defaults(proj)
            if "dmg" not in ov:
                dmg = dmg_d
            kb = kb_d
            proj_spr = OBJ_DEFAULT_SPRITE.get(proj, proj_spr)
        if "spr" in ov: proj_spr = ov["spr"]
        if "smin" in ov: smin = ov["smin"]
        if "smax" in ov: smax = ov["smax"]
        if "spread" in ov: spread = ov["spread"]
        if "dmg" in ov: dmg = ov["dmg"]
        if "pellets" in ov: pellets = ov["pellets"]
        if "fstep" in ov: fstep = ov["fstep"]
        if "pat" in ov: pat = ov["pat"]
        if "bc" in ov: bc = ov["bc"]
        if "bi" in ov: bi = ov["bi"]
        if "recoil" in ov: recoil = ov["recoil"]
        if "pkb" in ov: pkb = ov["pkb"]

    return {
        "proj": proj, "proj_spr": proj_spr, "proj_spr_id": PROJ_SPRITE_ID.get(proj_spr, 1),
        "smin": smin, "smax": smax, "spread": spread,
        "dmg": dmg, "kb": kb, "pellets": pellets, "wb": 0.0, "recoil": recoil,
        "pkb": pkb, "fstep": fstep, "pat": pat, "bc": bc, "bi": bi,
        "snd": snd, "fire_src": f"scripts/scrFire/scrFire.gml:{f0}" if f0 else "scripts/scrFire/scrFire.gml:1",
        "proj_src": psrc,
    }

def aim_range_for(ammo_type: int, pat: int) -> float:
    if pat == 4 or ammo_type == 0: return 48.0
    if ammo_type == 2: return 176.0
    if pat == 5: return 144.0
    return 320.0

def main():
    id_to_macro, macro_line = parse_macros()
    weapons = parse_scr_weapons(id_to_macro, macro_line)
    fire_lines, fire_cases = parse_scr_fire()

    arsenal = []
    by_mac = {}
    for wid in sorted(weapons.keys()):
        if wid == 0:
            continue
        w = weapons[wid]
        mac = w["macro"]
        if mac in STARTERS_OOS or mac in CUT_OOS:
            continue
        is_gold = w.get("wep_gold", "false") == "true" or "golden" in mac
        name = w.get("wep_name", '""').strip('"')
        ammo_type = int(w.get("wep_type", "0"))
        cost = int(w.get("wep_cost", "0"))
        auto = w.get("wep_auto", "false") == "true"
        load = int(w.get("wep_load", "6"))
        area = int(w.get("wep_area", "-1"))
        rads = int(w.get("wep_rads", "0"))
        is_mele = w.get("wep_mele", "false") == "true" or ammo_type == 0
        no_aim = w.get("wep_naim", "false") == "true"
        spr = w.get("wep_sprt", "sprRevolver")
        fp = extract_fire_profile(mac, ammo_type, fire_lines, fire_cases)
        entry = {
            "id": wid, "symbol": mac, "name": name, "ammo_type": ammo_type,
            "ammo_cost": cost, "automatic": auto, "reload_frames": load,
            "drop_area": area, "sprite_symbol": spr,
            "projectile_symbol": fp["proj"],
            "projectile_sprite": fp["proj_spr"],
            "proj_sprite_id": fp["proj_spr_id"],
            "smin": fp["smin"], "smax": fp["smax"], "spread": fp["spread"],
            "dmg": fp["dmg"], "kb": fp["kb"], "pellets": fp["pellets"],
            "wb": fp["wb"], "recoil": fp["recoil"], "snd": fp["snd"],
            "wep_src": f"scripts/macros_general/macros_general.gml:{w['macro_line']}; scripts/scrWeapons/scrWeapons.gml:{w['first_line']}-{w['last_line']}",
            "fire_src": fp["fire_src"], "proj_src": fp["proj_src"],
            "pkb": fp["pkb"], "fstep": fp["fstep"],
            "aim_range": aim_range_for(ammo_type, fp["pat"]),
            "pat": fp["pat"], "bc": fp["bc"], "bi": fp["bi"],
            "rad_cost": rads, "is_melee": is_mele, "no_aim_assist": no_aim,
            "is_golden": is_gold, "implemented": True,
        }
        arsenal.append(entry)
        by_mac[mac] = entry

    slice_entries = [by_mac[m] for m in SLICE_ORDER_MACROS]
    slice_ids = {e["id"] for e in slice_entries}
    arsenal = list(slice_entries) + [e for e in arsenal if e["id"] not in slice_ids]

    def fmt_entry(e):
        return (
            f" {{{e['id']}u, {c_str(e['symbol'])}, {c_str(e['name'])}, {e['ammo_type']}u, {e['ammo_cost']}u, "
            f"{'true' if e['automatic'] else 'false'}, {e['reload_frames']}u, {e['drop_area']}, {c_str(e['sprite_symbol'])},\n"
            f"  {c_str(e['projectile_symbol'])}, {c_str(e['projectile_sprite'])}, {e['proj_sprite_id']}u, "
            f"{e['smin']:.1f}f, {e['smax']:.1f}f, {e['spread']:.1f}f, "
            f"{e['dmg']:.1f}f, {e['kb']:.1f}f, {e['pellets']}u, {e['wb']:.1f}f, {e['recoil']:.1f}f, {c_str(e['snd'])},\n"
            f"  {c_str(e['wep_src'])}, {c_str(e['fire_src'])}, {c_str(e['proj_src'])},\n"
            f"  {e['pkb']:.1f}f, {e['fstep']:.1f}f, {e['aim_range']:.1f}f, {e['pat']}u, {e['bc']}u, {e['bi']}u, {e['rad_cost']}u, "
            f"{'true' if e['is_melee'] else 'false'}, {'true' if e['no_aim_assist'] else 'false'}, "
            f"{'true' if e['is_golden'] else 'false'}, {'true' if e['implemented'] else 'false'}}}"
        )

    h_text = f"""#ifndef NT_WEAPON_DATA_H
#define NT_WEAPON_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_PROJ_SPRITE_COUNT {len(PROJ_SPRITE_LIST)}u
#define NT_WEAPON_ROOM_COUNT 5u

typedef enum NtWeaponFirePattern {{
    NT_WEP_PAT_DIRECT = 0,
    NT_WEP_PAT_FAN = 1,
    NT_WEP_PAT_BURST = 2,
    NT_WEP_PAT_BEAM = 3,
    NT_WEP_PAT_MELEE = 4,
    NT_WEP_PAT_FIELD = 5
}} NtWeaponFirePattern;

typedef struct NtWeaponData {{
    uint16_t id;
    const char *symbol;
    const char *name;
    uint8_t ammo_type;
    uint8_t ammo_cost;
    bool automatic;
    uint16_t reload_frames;
    int16_t drop_area;
    const char *sprite_symbol;
    const char *projectile_symbol;
    const char *projectile_sprite;
    uint8_t proj_sprite_id;
    float projectile_speed_min, projectile_speed_max, spread_degrees, damage, knockback;
    uint8_t pellets;
    float initial_wallbounce, recoil;
    const char *sound_symbol;
    const char *weapon_source;
    const char *fire_source;
    const char *projectile_source;
    /* Hito 6 + Hito 9 auto-aim metadata (generated from GML). */
    float player_knockback;
    float fan_step_deg;
    float aim_range;
    uint8_t fire_pattern;
    uint8_t burst_count;
    uint8_t burst_interval;
    uint8_t rad_cost;
    bool is_melee;
    bool no_aim_assist;
    bool is_golden;
    bool implemented;
}} NtWeaponData;

typedef struct NtCharacterData {{
    const char *name;
    float max_hp, max_speed, accuracy, friction, acceleration, body_radius;
    uint16_t starter_weapon_id, death_animation_ticks, start_ammo_multiplier;
    uint16_t base_bullet_ammo, base_shell_ammo, fish_bullet_bonus, fish_shell_bonus, max_bullet_ammo, max_shell_ammo;
    const char *source_refs;
}} NtCharacterData;

typedef struct NtDecorData {{
    float shell_friction, shell_speed_min, shell_speed_max, shell_spread;
    uint16_t shell_lifetime_min, shell_lifetime_max;
    const char *source_refs;
}} NtDecorData;

typedef struct NtProjectileVisualData {{
    float bullet2_fade_speed; uint16_t bullet2_fade_frames;
    float bullet_hit_speed; uint16_t bullet_hit_frames;
    float explosion_speed; uint16_t explosion_ticks, plasma_impact_ticks;
    float explosion_left, explosion_right, explosion_top, explosion_bottom;
    float plasma_impact_left, plasma_impact_right, plasma_impact_top, plasma_impact_bottom;
    float bullet1_mask_radius, bullet2_mask_radius;
    const char *source_refs;
}} NtProjectileVisualData;

extern const NtWeaponData nt_slice_weapons[];
extern const size_t nt_slice_weapon_count;
extern const NtWeaponData nt_arsenal_weapons[];
extern const size_t nt_arsenal_weapon_count;
extern const char * const nt_proj_sprite_names[NT_PROJ_SPRITE_COUNT];
extern const NtCharacterData nt_base_character;
extern const NtDecorData nt_decor_data;
extern const NtProjectileVisualData nt_projectile_visual_data;
extern const uint16_t nt_ammo_type_capacity[6];
extern const uint16_t nt_ammo_type_pickup_amount[6];
extern const float nt_special_projectile_mask_extents[3][4];
extern const float nt_bullet_mask_extents[2][4];
extern const float nt_player_mask_extents[4];
extern const unsigned nt_player_mask_dimensions[2];

const NtWeaponData *nt_weapon_by_id(uint16_t id);
const NtWeaponData *nt_arsenal_weapon_by_id(uint16_t id);
size_t nt_arsenal_count_by_ammo(uint8_t ammo_type);
const NtWeaponData *nt_arsenal_get_by_ammo(uint8_t ammo_type, size_t ordinal);
size_t nt_arsenal_count_by_room(uint8_t room_index);
const NtWeaponData *nt_arsenal_get_by_room(uint8_t room_index, size_t ordinal);
#endif
"""

    proj_names_c = ", ".join(c_str(s) for s in PROJ_SPRITE_LIST)
    c_lines = [
        '#include "nt_weapon_data.h"',
        "",
        "/* Auto-generated 1:1 from nt-recreated-public by tools/generate_arsenal_data.py (Hito 6). */",
        f"const char * const nt_proj_sprite_names[NT_PROJ_SPRITE_COUNT] = {{ {proj_names_c} }};",
        "",
        "const NtWeaponData nt_slice_weapons[] = {",
        ",\n".join(fmt_entry(e) for e in slice_entries),
        "};",
        "const size_t nt_slice_weapon_count = sizeof(nt_slice_weapons) / sizeof(nt_slice_weapons[0]);",
        "",
        "const NtWeaponData nt_arsenal_weapons[] = {",
        ",\n".join(fmt_entry(e) for e in arsenal),
        "};",
        "const size_t nt_arsenal_weapon_count = sizeof(nt_arsenal_weapons) / sizeof(nt_arsenal_weapons[0]);",
        "",
        'const NtCharacterData nt_base_character = {',
        ' "Fish", 8.0f, 4.0f, 1.0f, 0.45f, 3.0f, 5.0f, 1, 15, 3, 32, 8, 8, 2, 255, 55,',
        ' "scripts/scrPlayerCreate/scrPlayerCreate.gml:42; scripts/scrPlayerCreate/scrPlayerCreate.gml:43; scripts/scrPlayerCreate/scrPlayerCreate.gml:44; objects/Player/Create_0.gml:130; objects/Player/Step_0.gml:103; objects/Player/Player.yy:56; sprites/mskPlayer/mskPlayer.yy:6-81; sprites/sprMutant1Dead/sprMutant1Dead.yy:57; objects/Player/Create_0.gml:131; scripts/scrRaces/scrRaces.gml:228; scripts/PlayerInstance/PlayerInstance.gml:305; scripts/scrAmmoInit/scrAmmoInit.gml:105-106"',
        '};',
        "",
        'const NtDecorData nt_decor_data = {',
        ' 0.2f, 2.0f, 4.0f, 25.0f, 90u, 120u,',
        ' "objects/Shell/Create_0.gml:4; objects/Shell/Create_0.gml:2; scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml:4-12"',
        '};',
        "",
        'const NtProjectileVisualData nt_projectile_visual_data = {',
        ' 0.4f, 5, 0.4f, 4, 0.4f, 23, 18, 32.0f, 31.0f, 32.0f, 31.0f, 32.0f, 31.0f, 32.0f, 31.0f, 8.0f, 8.0f,',
        ' "objects/Bullet2/Step_0.gml:9; sprites/sprBullet2Disappear/sprBullet2Disappear.yy:56; objects/BulletHit/Create_0.gml:2; sprites/sprBulletHit/sprBulletHit.yy:55; objects/Explosion/Create_0.gml:4; sprites/sprExplosion/sprExplosion.yy:60; objects/PlasmaImpact/Create_0.gml:5; sprites/sprPlasmaImpact/sprPlasmaImpact.yy:58; sprites/mskExplosion/mskExplosion.yy; sprites/mskPlasmaImpact/mskPlasmaImpact.yy"',
        '};',
        "",
        "const NtWeaponData *nt_arsenal_weapon_by_id(uint16_t id) {",
        " size_t i;",
        " for (i = 0; i < nt_arsenal_weapon_count; ++i) if (nt_arsenal_weapons[i].id == id) return &nt_arsenal_weapons[i];",
        " return 0;",
        "}",
        "",
        "const NtWeaponData *nt_weapon_by_id(uint16_t id) {",
        " size_t i;",
        " for (i = 0; i < nt_slice_weapon_count; ++i) if (nt_slice_weapons[i].id == id) return &nt_slice_weapons[i];",
        " return nt_arsenal_weapon_by_id(id);",
        "}",
        "",
        "size_t nt_arsenal_count_by_ammo(uint8_t ammo_type) {",
        " size_t i, c = 0;",
        " for (i = 0; i < nt_arsenal_weapon_count; ++i) if (nt_arsenal_weapons[i].ammo_type == ammo_type) ++c;",
        " return c;",
        "}",
        "",
        "const NtWeaponData *nt_arsenal_get_by_ammo(uint8_t ammo_type, size_t ordinal) {",
        " size_t i, c = 0;",
        " for (i = 0; i < nt_arsenal_weapon_count; ++i) {",
        "  if (nt_arsenal_weapons[i].ammo_type == ammo_type) {",
        "   if (c == ordinal) return &nt_arsenal_weapons[i];",
        "   ++c;",
        "  }",
        " }",
        " return 0;",
        "}",
        "",
        "static bool weapon_in_room(const NtWeaponData *w, uint8_t room_index) {",
        " if (room_index == 4u) return w->is_golden; /* Room 5: Golden Weapons */",
        " if (w->is_golden) return false;",
        " if (room_index == 0u) return w->ammo_type == 1u; /* Bullets */",
        " if (room_index == 1u) return w->ammo_type == 2u || w->ammo_type == 3u; /* Shells + Bolts */",
        " if (room_index == 2u) return w->ammo_type == 4u; /* Explosives */",
        " return w->ammo_type == 5u || w->ammo_type == 0u; /* Energy + Melee */",
        "}",
        "",
        "size_t nt_arsenal_count_by_room(uint8_t room_index) {",
        " size_t i, c = 0;",
        " for (i = 0; i < nt_arsenal_weapon_count; ++i) if (weapon_in_room(&nt_arsenal_weapons[i], room_index)) ++c;",
        " return c;",
        "}",
        "",
        "const NtWeaponData *nt_arsenal_get_by_room(uint8_t room_index, size_t ordinal) {",
        " size_t i, c = 0;",
        " for (i = 0; i < nt_arsenal_weapon_count; ++i) {",
        "  if (weapon_in_room(&nt_arsenal_weapons[i], room_index)) {",
        "   if (c == ordinal) return &nt_arsenal_weapons[i];",
        "   ++c;",
        "  }",
        " }",
        " return 0;",
        "}",
        "",
        "const float nt_bullet_mask_extents[2][4] = {{7.0f, 8.0f, 3.0f, 2.0f}, {8.0f, 7.0f, 4.0f, 3.0f}};",
        "const float nt_special_projectile_mask_extents[3][4] = {{8.0f, 15.0f, 1.0f, 0.0f}, {3.0f, 2.0f, 3.0f, 2.0f}, {5.0f, 4.0f, 5.0f, 4.0f}};",
        "const uint16_t nt_ammo_type_capacity[6] = {0, 255, 55, 55, 55, 55};",
        "const uint16_t nt_ammo_type_pickup_amount[6] = {0, 40, 10, 9, 8, 13};",
        "const float nt_player_mask_extents[4] = {4.0f, 3.0f, 4.0f, 5.0f};",
        "const unsigned nt_player_mask_dimensions[2] = {8, 10};",
        "",
    ]

    OUT_H.write_text(h_text, encoding="utf-8", newline="\n")
    OUT_C.write_text("\n".join(c_lines), encoding="utf-8", newline="\n")
    print(f"Generated {OUT_H.name} and {OUT_C.name}: {len(slice_entries)} slice + {len(arsenal)} arsenal weapons ({sum(1 for e in arsenal if e['is_golden'])} golden).")
    for r in range(5):
        cnt = sum(1 for e in arsenal if ((r == 4 and e["is_golden"]) or (r < 4 and not e["is_golden"] and ((r == 0 and e["ammo_type"] == 1) or (r == 1 and e["ammo_type"] in (2, 3)) or (r == 2 and e["ammo_type"] == 4) or (r == 3 and e["ammo_type"] in (5, 0))))))
        print(f"  Room {r+1}/5: {cnt} weapons")
    # Print spot-check of previously broken weapons + golden weapons
    check_syms = [
        "wep_assault_rifle", "wep_hyper_rifle", "wep_quadruple_machinegun", "wep_smart_gun",
        "wep_pop_gun", "wep_pop_rifle", "wep_nuke_launcher", "wep_golden_nuke_launcher",
        "wep_golden_disc_gun", "wep_golden_assault_rifle", "wep_golden_plasma_gun",
        "wep_flak_cannon", "wep_super_flak_cannon", "wep_cluster_launcher", "wep_sticky_launcher",
    ]
    for s in check_syms:
        e = by_mac[s]
        print(f"  [{e['id']:3d}] {s:28s} ammo={e['ammo_type']} proj={e['projectile_symbol']:16s} spr={e['projectile_sprite']:18s} pel={e['pellets']} bc={e['bc']} bi={e['bi']} spd={e['smin']:.0f}-{e['smax']:.0f} sprd={e['spread']:.0f}")

if __name__ == "__main__":
    main()
