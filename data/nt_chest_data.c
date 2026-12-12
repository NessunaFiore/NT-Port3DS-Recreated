#include "nt_chest_data.h"
const NtChestData nt_chest_data[] = {
 {"WeaponChest", "sprWeaponChest", "sprWeaponChestOpen", 7, 1, 3, 0.0f, 0.0f, 0, 0, 0, 0, 0, 1, 0, "objects/WeaponChest/Create_0.gml:13; TODO(source): tell animation unavailable; objects/WeaponChest/Create_0.gml:4; objects/ChestOpen/Create_0.gml:1"},
 {"BigWeaponChest", "sprWeaponChestBig", "sprWeaponChestBigOpen", 7, 1, 3, 0.0f, 0.0f, 0, 0, 0, 0, 0, 3, 0, "objects/BigWeaponChest/Create_0.gml:7; TODO(source): tell animation unavailable; objects/BigWeaponChest/Destroy_0.gml:2; objects/ChestOpen/Create_0.gml:1"},
 {"CursedBigChest", "sprCursedChestBig", "sprWeaponChestBigOpen", 7, 1, 3, 0.0f, 0.0f, 0, 0, 0, 0, 0, 3, 0, "objects/CursedBigChest/Create_0.gml:8; TODO(source): tell animation unavailable; objects/CursedBigChest/Destroy_0.gml:2; objects/ChestOpen/Create_0.gml:1"},
 {"AmmoChest", "sprAmmoChest", "sprAmmoChestOpen", 7, 1, 3, 0.0f, 0.0f, 0, 0, 0, 0, 0, 0, 0, "objects/AmmoChest/Create_0.gml:TODO(source); TODO(source): tell animation unavailable; objects/AmmoChest/Create_0.gml:3; objects/ChestOpen/Create_0.gml:1"},
 {"AmmoChestMystery", "sprAmmoChestMystery", "sprAmmoChestMysteryOpen", 7, 5, 13, 0.0f, 0.0f, 0, 0, 0, 0, 0, 0, 0, "objects/AmmoChestMystery/Create_0.gml:TODO(source); TODO(source): tell animation unavailable; objects/AmmoChestMystery/Destroy_0.gml:2; objects/ChestOpen/Create_0.gml:1"},
 {"HealthChest", "sprHealthChest", "sprHealthChestOpen", 7, 1, 3, 0.0f, 0.0f, 0, 0, 0, 0, 0, 4, 0, "objects/HealthChest/Create_0.gml:2; TODO(source): tell animation unavailable; objects/HealthChest/Create_0.gml:10; objects/ChestOpen/Create_0.gml:1"},
 {"GiantWeaponChest", "sprGiantWepChest", "sprGiantWepChestOpen", 7, 1, 3, 0.0f, 0.0f, 0, 0, 0, 0, 0, 0, 0, "objects/GiantWeaponChest/Create_0.gml:TODO(source); TODO(source): tell animation unavailable; objects/GiantWeaponChest/Destroy_0.gml:2; objects/ChestOpen/Create_0.gml:1"},
 {"Mimic", "sprMimicIdle", "sprMimicDead", 1, 6, 15, 4.0f, 3.0f, 90, 240, 90, 240, 11, 0, 30, "objects/Mimic/Create_0.gml:1,2; objects/Mimic/Alarm_1.gml:3; sprites/sprMimicTell/sprMimicTell.yy:63; objects/enemy/Create_0.gml:3; objects/Mimic/Create_0.gml:9; objects/ChestOpen/Create_0.gml:1"},
 {"WepMimic", "sprWepMimicIdle", "sprWepMimicDead", 1, 6, 15, 15.0f, 4.0f, 90, 240, 90, 240, 100, 0, 38, "objects/WepMimic/Create_0.gml:1,2; objects/WepMimic/Alarm_1.gml:3; sprites/sprWepMimicTell/sprWepMimicTell.yy:66; objects/enemy/Create_0.gml:3; objects/WepMimic/Create_0.gml:9; objects/ChestOpen/Create_0.gml:1"},
 {"SuperMimic", "sprSuperMimicIdle", "sprSuperMimicDead", 1, 6, 15, 15.0f, 4.0f, 90, 240, 150, 330, 51, 0, 25, "objects/SuperMimic/Create_0.gml:1,2; objects/SuperMimic/Alarm_1.gml:3; sprites/sprSuperMimicTell/sprSuperMimicTell.yy:61; objects/enemy/Create_0.gml:3; objects/SuperMimic/Create_0.gml:9; objects/ChestOpen/Create_0.gml:1"},
};
const size_t nt_chest_data_count=sizeof(nt_chest_data)/sizeof(nt_chest_data[0]);
const uint16_t nt_chest_default_count=1; /* scripts/scrPopChests/scrPopChests.gml:3 */
const uint16_t nt_chest_fx_open_frames=8; /* sprites/sprFXChestOpen/sprFXChestOpen.yy */
const uint16_t nt_chest_fx_open_ticks=20; /* objects/FXChestOpen/Create_0.gml:1 */
const uint16_t nt_chest_area_sewers=2;
const uint16_t nt_chest_area_campfire=0;
const uint16_t nt_chest_area_palace=7;
const uint16_t nt_chest_area_vault=100;
const uint16_t nt_chest_area_oasis=101;
const uint16_t nt_chest_area_pizza_sewers=102;
const uint16_t nt_chest_area_mansion=103;
const uint16_t nt_chest_area_cursed_caves=104;
const uint16_t nt_chest_area_crib=107;
const uint16_t nt_chest_area_hq=106;
