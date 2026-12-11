#include "nt_weapon_data.h"

const NtWeaponData nt_slice_weapons[] = {
 {1, "wep_revolver", "REVOLVER", 1, 1, false, 6, -1, "sprRevolver",
  "Bullet1", 16.0f, 16.0f, 4.0f, 3.0f, 7.0f, 1, 0.0f, 4.0f, "sndPistol",
  "scripts/macros_general/macros_general.gml:361; scripts/scrWeapons/scrWeapons.gml:50-53", "scripts/scrFire/scrFire.gml:77", "objects/Bullet1/Create_0.gml:4"},
 {4, "wep_machinegun", "MACHINEGUN", 1, 1, true, 5, 0, "sprMachinegun",
  "Bullet1", 16.0f, 16.0f, 6.0f, 3.0f, 7.0f, 1, 0.0f, 4.0f, "sndMachinegun",
  "scripts/macros_general/macros_general.gml:364; scripts/scrWeapons/scrWeapons.gml:79-82", "scripts/scrFire/scrFire.gml:113", "objects/Bullet1/Create_0.gml:4"},
 {5, "wep_shotgun", "SHOTGUN", 2, 1, false, 17, 0, "sprShotgun",
  "Bullet2", 12.0f, 18.0f, 20.0f, 2.0f, 2.0f, 7, 0.0f, 4.0f, "sndShotgun",
  "scripts/macros_general/macros_general.gml:365; scripts/scrWeapons/scrWeapons.gml:88-91", "scripts/scrFire/scrFire.gml:122", "objects/Bullet2/Create_0.gml:5"},
 {6, "wep_crossbow", "CROSSBOW", 3, 1, false, 26, 1, "sprCrossbow",
  "Bolt", 24.0f, 24.0f, 5.0f, 20.0f, 4.0f, 1, 0.0f, 4.0f, "sndCrossbow",
  "scripts/macros_general/macros_general.gml:366; scripts/scrWeapons/scrWeapons.gml:97-100", "scripts/scrFire/scrFire.gml:157", "objects/Bolt/Create_0.gml:2"},
 {7, "wep_grenade_launcher", "GRENADE LAUNCHER", 4, 1, false, 20, 1, "sprNader",
  "Grenade", 10.0f, 10.0f, 3.0f, 15.0f, 10.0f, 1, 0.0f, 5.0f, "sndGrenade",
  "scripts/macros_general/macros_general.gml:367; scripts/scrWeapons/scrWeapons.gml:106-109", "scripts/scrFire/scrFire.gml:167", "objects/Grenade/Create_0.gml:5"},
 {34, "wep_plasma_gun", "PLASMA GUN", 5, 2, true, 16, 5, "sprPlasmaGun",
  "PlasmaBall", 2.0f, 2.0f, 4.0f, 4.0f, 4.0f, 1, 0.0f, 5.0f, "sndPlasma",
  "scripts/macros_general/macros_general.gml:394; scripts/scrWeapons/scrWeapons.gml:350-353", "scripts/scrFire/scrFire.gml:377", "objects/PlasmaBall/Create_0.gml:4"},
 {13, "wep_shovel", "SHOVEL", 0, 0, false, 35, 4, "sprShovel",
  "Slash", 3.0f, 3.0f, 0.0f, 16.0f, 4.0f, 3, 0.0f, -4.0f, "sndShovel",
  "scripts/macros_general/macros_general.gml:373; scripts/scrWeapons/scrWeapons.gml:160-163", "scripts/scrFire/scrFire.gml:193", "objects/Slash/Create_0.gml:10"},
};
const size_t nt_slice_weapon_count = sizeof(nt_slice_weapons) / sizeof(nt_slice_weapons[0]);

const NtCharacterData nt_base_character = {
 "Fish", 8.0f, 4.0f, 1.0f, 0.45f, 3.0f, 5.0f, 1, 15, 3, 32, 8, 8, 2, 255, 55,
 "scripts/scrPlayerCreate/scrPlayerCreate.gml:42; scripts/scrPlayerCreate/scrPlayerCreate.gml:43; scripts/scrPlayerCreate/scrPlayerCreate.gml:44; objects/Player/Create_0.gml:130; objects/Player/Step_0.gml:103; objects/Player/Player.yy:56; sprites/mskPlayer/mskPlayer.yy:6-81; sprites/sprMutant1Dead/sprMutant1Dead.yy:57; objects/Player/Create_0.gml:131; scripts/scrRaces/scrRaces.gml:228; scripts/PlayerInstance/PlayerInstance.gml:305; scripts/scrAmmoInit/scrAmmoInit.gml:105-106"
};

const NtDecorData nt_decor_data = {
 0.2f, 2.0f, 4.0f, 25.0f, 90u, 120u,
 "objects/Shell/Create_0.gml:4; objects/Shell/Create_0.gml:2; scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml:4-12"
};

const NtProjectileVisualData nt_projectile_visual_data = {
 0.4f, 5, 0.4f, 4, 0.4f, 23, 18, 32.0f, 31.0f, 32.0f, 31.0f, 32.0f, 31.0f, 32.0f, 31.0f, 8.0f, 8.0f,
 "objects/Bullet2/Step_0.gml:9; sprites/sprBullet2Disappear/sprBullet2Disappear.yy:56; objects/BulletHit/Create_0.gml:2; sprites/sprBulletHit/sprBulletHit.yy:55; objects/Explosion/Create_0.gml:4; sprites/sprExplosion/sprExplosion.yy:60; objects/PlasmaImpact/Create_0.gml:5; sprites/sprPlasmaImpact/sprPlasmaImpact.yy:58; sprites/mskExplosion/mskExplosion.yy; sprites/mskPlasmaImpact/mskPlasmaImpact.yy"
};

const NtWeaponData *nt_weapon_by_id(uint16_t id) {
 size_t i; for (i = 0; i < nt_slice_weapon_count; ++i) if (nt_slice_weapons[i].id == id) return &nt_slice_weapons[i]; return 0;
}

const float nt_bullet_mask_extents[2][4] = {{7.0f, 8.0f, 3.0f, 2.0f}, {8.0f, 7.0f, 4.0f, 3.0f}};
const float nt_special_projectile_mask_extents[3][4] = {{8.0f, 15.0f, 1.0f, 0.0f}, {3.0f, 2.0f, 3.0f, 2.0f}, {5.0f, 4.0f, 5.0f, 4.0f} }; /* objects/Bolt/Bolt.yy:46; sprites/mskBolt/mskBolt.yy; objects/Grenade/Grenade.yy:43; sprites/sprGrenade/sprGrenade.yy; objects/PlasmaBall/PlasmaBall.yy:44; sprites/mskPlasma/mskPlasma.yy */
const uint16_t nt_ammo_type_capacity[6] = {0, 255, 55, 55, 55, 55}; /* scripts/scrAmmoInit/scrAmmoInit.gml:112; scripts/scrAmmoInit/scrAmmoInit.gml:113; scripts/scrAmmoInit/scrAmmoInit.gml:114; scripts/scrAmmoInit/scrAmmoInit.gml:115; scripts/scrAmmoInit/scrAmmoInit.gml:116 */
const uint16_t nt_ammo_type_pickup_amount[6] = {0, 40, 10, 9, 8, 13}; /* scripts/scrAmmoInit/scrAmmoInit.gml:105; scripts/scrAmmoInit/scrAmmoInit.gml:124; scripts/scrAmmoInit/scrAmmoInit.gml:106; scripts/scrAmmoInit/scrAmmoInit.gml:125; scripts/scrAmmoInit/scrAmmoInit.gml:107; scripts/scrAmmoInit/scrAmmoInit.gml:126; scripts/scrAmmoInit/scrAmmoInit.gml:108; scripts/scrAmmoInit/scrAmmoInit.gml:127; scripts/scrAmmoInit/scrAmmoInit.gml:109; scripts/scrAmmoInit/scrAmmoInit.gml:128 */
const float nt_player_mask_extents[4] = {4.0f, 3.0f, 4.0f, 5.0f};
const unsigned nt_player_mask_dimensions[2] = {8, 10};