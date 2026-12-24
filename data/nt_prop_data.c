#include "nt_prop_data.h"
#include <string.h>

/*
 * Exact GML prop attributes and msk* bounding boxes (bbox - origin) audited from
 * nt-recreated-public/objects/<Prop>/<Prop>.yy and sprites/<msk>/<msk>.yy.
 * Ordered by area so the Sprite Gallery groups each biome's props together.
 */
const NtPropDef nt_prop_defs[] = {
    /* Area 0: Campfire (NightCactus/Create_0.gml: 3 variants) */
    { "NightCactus",          0,   true,   2,  8.0f,  -9,   8,  -9,   9, NT_PROP_FX_NONE,            "sprNightCactus",        "sprNightCactusHurt",    "sprNightCactusDead" },
    { "NightCactus2",         0,   true,   2,  8.0f,  -9,   8,  -9,   9, NT_PROP_FX_NONE,            "sprNightCactus2",       "sprNightCactus2Hurt",   "sprNightCactus2Dead" },
    { "NightCactus3",         0,   true,   2,  8.0f,  -9,   8,  -9,   9, NT_PROP_FX_NONE,            "sprNightCactus3",       "sprNightCactus3Hurt",   "sprNightCactus3Dead" },
    { "NightBonePile",        0,   true,   2,  8.0f,  -9,  15,  -3,  12, NT_PROP_FX_NONE,            "sprNightBonePileIdle",  "sprNightBonePileHurt",  "sprNightBonePileDead" },
    /* Area 1: Desert (Cactus/Create_0.gml:4-39: 3 normal + 3 styleb variants) */
    { "Cactus",               1,   true,   2,  8.0f,  -9,   8,  -7,   9, NT_PROP_FX_NONE,            "sprCactus",             "sprCactusHurt",         "sprCactusDead" },
    { "Cactus2",              1,   true,   2,  8.0f,  -9,   8,  -7,   9, NT_PROP_FX_NONE,            "sprCactus2",            "sprCactus2Hurt",        "sprCactus2Dead" },
    { "Cactus3",              1,   true,   2,  8.0f,  -9,   8,  -7,   9, NT_PROP_FX_NONE,            "sprCactus3",            "sprCactus3Hurt",        "sprCactus3Dead" },
    { "CactusB",              1,   true,   2,  8.0f,  -9,   8,  -7,   9, NT_PROP_FX_NONE,            "sprCactusB",            "sprCactusBHurt",        "sprCactusBDead" },
    { "CactusB2",             1,   true,   2,  8.0f,  -9,   8,  -7,   9, NT_PROP_FX_NONE,            "sprCactusB2",           "sprCactusB2Hurt",       "sprCactusB2Dead" },
    { "CactusB3",             1,   true,   2,  8.0f,  -9,   8,  -7,   9, NT_PROP_FX_NONE,            "sprCactusB3",           "sprCactusB3Hurt",       "sprCactusB3Dead" },
    { "BonePile",             1,   true,   2,  8.0f,  -9,  15,  -3,  12, NT_PROP_FX_NONE,            "sprBonePileIdle",       "sprBonePileHurt",       "sprBonePileDead" },
    { "BigSkull",             1,   true,  50, 14.0f, -17,  15, -12,  10, NT_PROP_FX_DEBRIS_DUST,     "sprBigSkullOpen",       "sprBigSkullHurt",       "sprBigSkullDead" },
    { "Barrel",               1,   true,   1,  8.0f,  -6,   5,  -9,   9, NT_PROP_FX_EXPLOSION,       "sprBarrel",             "sprBarrelHurt",         "sprBarrelDead" },
    /* Area 2: Sewers */
    { "Pipe",                 2,   true,   1,  8.0f,  -6,   5,  -7,   9, NT_PROP_FX_NONE,            "sprSewerPipe",          "sprSewerPipeHurt",      "sprSewerPipeDead" },
    { "ToxicBarrel",          2,   true,   1,  8.0f,  -6,   5,  -7,   9, NT_PROP_FX_TOXIC_GAS,       "sprToxicBarrel",        "sprToxicBarrelHurt",    "sprToxicBarrelDead" },
    /* Area 3: Scrapyards */
    { "Tires",                3,   true,   6, 10.0f,  -8,   7,  -7,   9, NT_PROP_FX_NONE,            "sprTires",              "sprTiresHurt",          "sprTiresDead" },
    { "Car",                  3,   true,  20, 13.0f, -16,  15, -11,   9, NT_PROP_FX_EXPLOSION,       "sprCarIdle",            "sprCarHurt",            "sprScorchmark" },
    { "CarVenus",             3,   true,  25, 13.0f, -16,  15, -11,   9, NT_PROP_FX_EXPLOSION,       "sprVenusCar",           "sprVenusCarHurt",       "sprScorchmark" },
    { "Trap",                 3,   false,  0,  8.0f,  -3,  18,   0,  15, NT_PROP_FX_NONE,            "sprTrap",               "sprTrap",               "sprTrap" },
    /* Area 4: Crystal Caves */
    { "Crystal",              4,   true,   2,  8.0f,  -9,   6,  -9,  10, NT_PROP_FX_NONE,            "sprCrystalProp",        "sprCrystalPropHurt",    "sprCrystalPropDead" },
    { "Cocoon",               4,   true,   8, 10.0f, -10,   7,  -9,   9, NT_PROP_FX_DROP_COCOON,     "sprCocoon",             "sprCocoonHurt",         "sprCocoonDead" },
    /* Area 5: Frozen City */
    { "SnowMan",              5,   true,  10, 10.0f, -14,  15, -14,  15, NT_PROP_FX_SPAWN_SNOWBANDITS,"sprSnowMan",           "sprSnowManHurt",        "sprSnowManDead" },
    { "FrozenCar",            5,   true,  20, 13.0f, -16,  15, -11,   9, NT_PROP_FX_EXPLOSION,       "sprFrozenCar",          "sprFrozenCarHurt",      "sprScorchmark" },
    { "SodaMachine",          5,   true,  24, 11.0f, -15,  13, -15,  15, NT_PROP_FX_DEBRIS_SODA,     "sprSodaMachine",        "sprSodaMachineHurt",    "sprSodaMachineDead" },
    { "NewsStand",            5,   true,  24, 11.0f, -15,  13, -15,  15, NT_PROP_FX_DEBRIS_SODA,     "sprNewsStand",          "sprNewsStandHurt",      "sprNewsStandDead" },
    { "StreetLight",          5,   true,   5,  7.0f, -12,  11, -12,  11, NT_PROP_FX_NONE,            "sprStreetLight",        "sprStreetLightHurt",    "sprStreetLightDead" },
    { "Hydrant",              5,   true,   5,  7.0f,  -8,   8, -10,  10, NT_PROP_FX_NONE,            "sprHydrant",            "sprHydrantHurt",        "sprHydrantDead" },
    { "Icicle",               5,   true,   5,  7.0f,  -8,   8, -10,  10, NT_PROP_FX_DEBRIS_DUST,     "sprIcicle",             "sprIcicleHurt",         "sprIcicleDead" },
    /* Area 6: Labs */
    { "Tube",                 6,   true,   2,  8.0f, -11,  11, -16,  15, NT_PROP_FX_NONE,            "sprTube",               "sprTubeHurt",           "sprTubeDead" },
    { "MutantTube",           6,   true,  24, 10.0f, -11,  11, -16,  15, NT_PROP_FX_SPAWN_FREAKS,    "sprMutantTube",         "sprMutantTubeHurt",     "sprMutantTubeDead" },
    { "Server",               6,   true,  10, 10.0f, -10,   9, -15,  12, NT_PROP_FX_DEBRIS_DUST,     "sprServer",             "sprServerHurt",         "sprServerDead" },
    { "Terminal",             6,   true,   6,  9.0f,  -9,   8, -14,  10, NT_PROP_FX_DEBRIS_DUST,     "sprTerminal",           "sprTerminalHurt",       "sprTerminalDead" },
    /* Area 7: Palace */
    { "Pillar",               7,   true,  70, 11.0f, -16,  15, -26,  12, NT_PROP_FX_NONE,            "sprNuclearPillar",      "sprNuclearPillarHurt",  "sprNuclearPillarDead" },
    { "SmallGenerator",       7,   true,  40, 11.0f, -16,  13, -16,  15, NT_PROP_FX_GREEN_EXPLOSION, "sprSmallGenerator",     "sprSmallGeneratorHurt", "sprSmallGeneratorDead" },
    { "ThroneStatue",         7,   false, 1000, 14.0f, -8,  7, -18,  13, NT_PROP_FX_NONE,            "sprThroneStatue",       "sprThroneStatue",       "sprThroneStatueDead" },
    { "BigGeneratorInactive", 7,   true,  230, 14.0f,-28, 55, -31,  63, NT_PROP_FX_GREEN_EXPLOSION, "sprBigGenerator",         "sprBigGeneratorHurt",    "sprBigGeneratorDead" },
    /* Area 100: Crown Vault */
    { "Torch",               100,  true,  20,  8.0f,  -6,   5,  -8,   8, NT_PROP_FX_NONE,            "sprTorch",              "sprTorchHurt",          "sprTorchDead" },
    { "CrownPed",            100,  false, 1000, 16.0f,-31, 30, -31,  30, NT_PROP_FX_NONE,            "sprCrownPedIdle",       "sprCrownPedIdle",       "sprCrownPedIdle" },
    { "VaultStatue",         100,  true,    50, 12.0f, -8,  7, -18,  13, NT_PROP_FX_DEBRIS_DUST,            "sprVaultStatue",        "sprVaultStatueHurt",    "sprVaultStatueDead" },
    { "ProtoChest",          100,  false, 1000, 10.0f,-12, 11,  -7,   7, NT_PROP_FX_NONE,            "sprProtoChest",         "sprProtoChest",         "sprProtoChestOpen" },
    /* Area 101: Oasis */
    { "Anchor",              101,  true,  50, 14.0f, -20,  19, -17,  18, NT_PROP_FX_DEBRIS_DUST,     "sprAnchor",             "sprAnchorHurt",         "sprAnchorDead" },
    { "WaterPlant",          101,  true,   2,  8.0f,  -5,   4,  -9,   7, NT_PROP_FX_NONE,            "sprWaterPlant",         "sprWaterPlantHurt",     "sprWaterPlantDead" },
    { "Coral",               101,  true,   2,  8.0f,  -8,   7,  -8,   7, NT_PROP_FX_NONE,            "sprCoral",              "sprCoral",              "sprCoral" },
    { "OasisBarrel",         101,  true,   2,  8.0f,  -7,   7,  -2,  10, NT_PROP_FX_NONE,            "sprOasisBarrel",        "sprOasisBarrelHurt",    "sprOasisBarrelDead" },
    { "WaterMine",           101,  true,  20, 10.0f, -10,  10, -22,  11, NT_PROP_FX_WATER_MINE,      "sprWaterMine",          "sprWaterMineHurt",      "sprWaterMineDead" },
    /* Area 102: Pizza Sewers */
    { "PizzaBox",            102,  true,   4,  9.0f, -10,   9,  -5,  11, NT_PROP_FX_DROP_PIZZA_HP,   "sprPizzaBox",           "sprPizzaBoxHurt",       "sprPizzaBoxDead" },
    /* Area 103: Y.V.'s Mansion */
    { "MoneyPile",           103,  true,   1,  8.0f, -13,  12,  -9,   8, NT_PROP_FX_DEBRIS_MONEY,    "sprMoneyPile",          "sprMoneyPileHurt",      "sprMoneyPileDead" },
    { "YVStatue",            103,  true,  15, 10.0f,  -9,   7, -17,   9, NT_PROP_FX_NONE,            "sprYVStatue",           "sprYVStatueHurt",       "sprYVStatueDead" },
    { "GoldBarrel",          103,  true,   1,  8.0f,  -6,   5,  -7,   9, NT_PROP_FX_EXPLOSION,       "sprGoldBarrel",         "sprGoldBarrelHurt",     "sprGoldBarrelDead" },
    /* 5-1 with Last Wish (IceFlower/Create_0.gml: max_hp 450) */
    { "IceFlower",             5,  true, 450, 12.0f, -15,  14, -14,  13, NT_PROP_FX_NONE,            "sprIceFlowerIdle",      "sprIceFlowerHurt",      "sprIceFlowerDead" },
    /* Area 105: Jungle */
    { "BigFlower",           105,  true,   8, 12.0f, -15,  14, -14,  13, NT_PROP_FX_NONE,            "sprBigFlowerIdle",      "sprBigFlowerHurt",      "sprBigFlowerDead" },
    { "Bush",                105,  true,   1,  8.0f, -10,   9,  -8,   8, NT_PROP_FX_DEBRIS_LEAVES,   "sprBushIdle",           "sprBushHurt",           "sprBushDead" },
    /* Area 106: IDPD HQ */
    { "PlantPot",            106,  true,   3,  8.0f,  -8,   7, -12,  11, NT_PROP_FX_NONE,            "sprPlantPotIdle",       "sprPlantPotHurt",       "sprPlantPotDead" },
    { "LastIntro",           106,  true,   1, 12.0f, -18,  17, -49, -13, NT_PROP_FX_NONE,            "sprDeskIdle",           "sprDeskIdle",           "sprDeskDead" },
    { "BigTV",               106,  true,   1, 24.0f, -56,  56, -43,  41, NT_PROP_FX_NONE,            "sprBigTVOff",           "sprBigTVDead",          "sprBigTVDead" },
    /* Area 107: Y.V.'s Crib */
    { "CarVenusFixed",       107,  true,  25, 13.0f, -16,  15, -13,  14, NT_PROP_FX_EXPLOSION,       "sprVenusCarFixed",      "sprVenusCarFixedHurt",  "sprScorchmark" },
    { "VenuzTV",             107,  true, 1000, 14.0f,-58,  47, -70,  -9, NT_PROP_FX_NONE,            "sprVenuzTV",            "sprVenuzTVHurt",        "sprVenuzTVDead" },
    { "VenuzCouch",          107,  false,1000, 16.0f,-49,  48, -18,  16, NT_PROP_FX_NONE,            "sprVenuzCouch",         "sprVenuzCouch",         "sprVenuzCouchDead" }
};

const size_t nt_prop_def_count = sizeof(nt_prop_defs) / sizeof(nt_prop_defs[0]);

const NtPropDef *nt_prop_def_find(const char *name) {
    size_t i;
    if (!name) return NULL;
    for (i = 0; i < nt_prop_def_count; ++i) {
        if (strcmp(nt_prop_defs[i].name, name) == 0) {
            return &nt_prop_defs[i];
        }
    }
    return NULL;
}
