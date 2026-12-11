#!/usr/bin/env node
/* Generate the small Old 3DS weapon slice directly from the checked-out GML. */
'use strict';
const fs = require('fs');
const path = require('path');

const portDir = path.resolve(__dirname, '..');
const repo = path.resolve(portDir, '..', 'nt-recreated-public');
const out = path.join(portDir, 'data');
const read = p => fs.readFileSync(path.join(repo, p), 'utf8');
const lineOf = (text, index) => text.slice(0, index).split(/\r?\n/).length;
const macroText = read('scripts/macros_general/macros_general.gml');
const weaponText = read('scripts/scrWeapons/scrWeapons.gml');
const raceText = read('scripts/scrRaces/scrRaces.gml');
const ammoText = read('scripts/scrAmmoInit/scrAmmoInit.gml');
const createText = read('objects/Player/Create_0.gml');
const playerObjectText = read('objects/Player/Player.yy');
const playerMaskText = read('sprites/mskPlayer/mskPlayer.yy');
const playerDeadSpriteText = read('sprites/sprMutant1Dead/sprMutant1Dead.yy');
const playerCreateText = read('scripts/scrPlayerCreate/scrPlayerCreate.gml');
const fireText = read('scripts/scrFire/scrFire.gml');
const shellFxText = read('scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml');
const shellCreateText = read('objects/Shell/Create_0.gml');
const bullet2SpriteText = read('sprites/sprBullet2Disappear/sprBullet2Disappear.yy');
const bulletHitSpriteText = read('sprites/sprBulletHit/sprBulletHit.yy');
const bulletHitCreateText = read('objects/BulletHit/Create_0.gml');
const bullet1MaskText = read('sprites/mskBullet1/mskBullet1.yy');
const bullet2MaskText = read('sprites/mskBullet2/mskBullet2.yy');
const inheritedProjectileText = read('objects/projectile/Create_0.gml');

function required(re, text, label) {
  const m = re.exec(text);
  if (!m) throw new Error(`No pude derivar ${label} del GML`);
  return m;
}
function macro(name) {
  return Number(macroInfo(name).value);
}
function macroInfo(name) {
  const m = required(new RegExp(`^[ \\t]*#macro[ \\t]+${name}[ \\t]+(-?\\d+)[ \\t]*$`, 'm'), macroText, name);
  return { value: m[1], line: lineOf(macroText, m.index) };
}
function assignment(table, id, field) {
  const re = new RegExp(`^[ \\t]*${field}\\[${id}\\][ \\t]*=[ \\t]*(.+?)[ \\t]*$`, 'm');
  const m = required(re, weaponText, `${field}[${id}]`);
  return { value: m[1].replace(/;$/, '').trim(), line: lineOf(weaponText, m.index) };
}
function numberValue(field, id) { return Number(assignment('weapon', id, field).value); }
function cFloat(value) {
  const text = String(value);
  return /[.eE]/.test(text) ? `${text}f` : `${text}.0f`;
}
function weaponBlock(symbol) {
  const start = required(new RegExp(`case\\s+${symbol}\\s*:`), fireText, `case ${symbol}`);
  const end = fireText.indexOf('\n\t\t\tbreak', start.index);
  const stop = end < 0 ? fireText.length : end;
  return fireText.slice(start.index, stop);
}
function profile(symbol, damageObject) {
  const block = weaponBlock(symbol);
  const p = required(/scr_projectile_create\(x,\s*y,\s*(\w+),\s*_gunangle(?:\s*,\s*(random_range\([^)]*\)|[^)]*?))?\)/, block, `${symbol} projectile`);
  const projectile = p[1];
  let speedMin = 0, speedMax = 0;
  const speedExpr = (p[2] || '').trim();
  const speedRange = /random_range\(([-\d.]+),\s*([-\d.]+)\)/.exec(speedExpr);
  if (speedRange) { speedMin = Number(speedRange[1]); speedMax = Number(speedRange[2]); }
  else if (/^-?[\d.]+/.test(speedExpr)) speedMin = speedMax = Number(/^-?[\d.]+/.exec(speedExpr)[0]);
  const spreadCall = /scr_projectile_spread\((\d+)\)/.exec(block);
  const spreadInit = /_spread\s*=\s*(\d+)/.exec(block);
  const spread = Number(spreadCall ? spreadCall[1] : (spreadInit ? spreadInit[1] : 0));
  const postCalls = [...block.matchAll(/scr_weapon_post\(\s*_gunangle\s*,\s*[-\d.]+\s*,\s*[-\d.]+\s*,\s*([-\d.]+)/g)];
  if (!postCalls.length) throw new Error(`No pude derivar ${symbol} recoil`);
  /* Shotgun switch contains alternative variants before its normal branch. */
  const recoil = Number(postCalls[postCalls.length - 1][1]);
  const damageFile = `objects/${projectile}/Create_0.gml`;
  const damageText = read(damageFile);
  const damageMatch = required(/^[ \t]*damage[ \t]*=[ \t]*(-?\d+(?:\.\d+)?)[ \t]*$/m, damageText, `${projectile} damage`);
  let knockbackText = damageText;
  let knockbackMatch = /^[ \t]*knockback_speed[ \t]*=[ \t]*(-?\d+(?:\.\d+)?)[ \t]*$/m.exec(knockbackText);
  if (!knockbackMatch) { knockbackText = inheritedProjectileText; knockbackMatch = required(/^[ \t]*knockback_speed[ \t]*=[ \t]*(-?\d+(?:\.\d+)?)[ \t]*$/m, knockbackText, `${projectile} inherited knockback`); }
  let knockback = Number(knockbackMatch[1]);
  let damage = Number(damageMatch[1]);
  if (symbol === 'wep_shovel') {
    const override = required(/damage\s*=\s*(\d+)/, block, 'Shovel Slash damage override');
    damage = Number(override[1]);
  }
  const soundCandidates = [...block.matchAll(/\b(snd[A-Z][A-Za-z0-9_]*)\b/g)].map(m => m[1]);
  const sound = soundCandidates.filter(s => !s.includes('Gold')).at(-1) || 'TODO_source';
  const pellets = /_pellets\s*=\s*(\d+)/.exec(block);
  const loopPellets = /for\s*\(\s*var\s+i\s*=\s*(-?\d+)\s*;\s*i\s*<=\s*(-?\d+)/.exec(block);
  const autoDecrement = symbol === 'wep_auto_shotgun' && /_pellets\s*--/.test(block);
  const bounceText = read(`objects/${projectile}/Create_0.gml`);
  const bounce = /wallbounce\s*=\s*(-?\d+(?:\.\d+)?)/.exec(bounceText);
  const sourceStart = lineOf(fireText, fireText.indexOf(block));
  return {
    projectile, speedMin, speedMax, spread, damage, knockback, recoil,
    sound, pellets: pellets ? Number(pellets[1]) - (autoDecrement ? 1 : 0) :
      (loopPellets ? Number(loopPellets[2]) - Number(loopPellets[1]) + 1 : 1),
    damageFile, damageLine: lineOf(damageText, damageMatch.index),
    wallbounce: bounce ? Number(bounce[1]) : 0,
    fireLine: sourceStart
  };
}

const selected = [
  { symbol: 'wep_revolver', fire: 'wep_revolver' },
  { symbol: 'wep_machinegun', fire: 'wep_machinegun' },
  { symbol: 'wep_shotgun', fire: 'wep_shotgun' },
  { symbol: 'wep_crossbow', fire: 'wep_crossbow' },
  { symbol: 'wep_grenade_launcher', fire: 'wep_grenade_launcher' },
  { symbol: 'wep_plasma_gun', fire: 'wep_plasma_gun' },
  { symbol: 'wep_shovel', fire: 'wep_shovel' }
];
const rows = selected.map(item => {
  const id = macro(item.symbol);
  const fields = Object.fromEntries(['wep_name','wep_type','wep_cost','wep_area','wep_auto','wep_load','wep_sprt'].map(k => [k, assignment('weapon', id, k)]));
  const p = profile(item.fire, null);
  const name = fields.wep_name.value.replace(/^"|"$/g, '');
  const source = `scripts/macros_general/macros_general.gml:${macroInfo(item.symbol).line}; scripts/scrWeapons/scrWeapons.gml:${fields.wep_name.line}-${fields.wep_sprt.line}`;
  return { id, symbol: item.symbol, name, ammo: Number(fields.wep_type.value), cost: Number(fields.wep_cost.value),
    area: Number(fields.wep_area.value), automatic: fields.wep_auto.value === 'true',
    reload: Number(fields.wep_load.value), sprite: fields.wep_sprt.value, source,
    profile: p };
});

function stat(text, re, file, label) {
  const m = required(re, text, label);
  const line = lineOf(text, m.index);
  return { value: Number(m[1]), line, source: `${file}:${line}` };
}
const hp = stat(playerCreateText, /^[ \t]*max_hp[ \t]*=[ \t]*(\d+)/m, 'scripts/scrPlayerCreate/scrPlayerCreate.gml', 'Fish max hp');
const maxspeed = stat(playerCreateText, /^[ \t]*maxspeed[ \t]*=[ \t]*(\d+(?:\.\d+)?)/m, 'scripts/scrPlayerCreate/scrPlayerCreate.gml', 'base speed');
const accuracy = stat(playerCreateText, /^[ \t]*accuracy[ \t]*=[ \t]*(\d+(?:\.\d+)?)/m, 'scripts/scrPlayerCreate/scrPlayerCreate.gml', 'base accuracy');
const friction = stat(createText, /^[ \t]*friction[ \t]*=[ \t]*(\d+(?:\.\d+)?)/m, 'objects/Player/Create_0.gml', 'player friction');
const acceleration = stat(read('objects/Player/Step_0.gml'), /_movspeed\s*=\s*(\d+(?:\.\d+)?)/, 'objects/Player/Step_0.gml', 'player acceleration');
const starter = required(/case\s+Race\.Fish\s*:\s*return\s+(wep_[A-Za-z0-9_]+)/, raceText, 'Fish starter weapon')[1];
const starterFn = raceText.indexOf('function scrRaceGetStarterWeapon');
const starterMatch = required(/case\s+Race\.Fish\s*:\s*return\s+(wep_[A-Za-z0-9_]+)/, raceText.slice(starterFn), 'Fish starter function');
const starterLine = lineOf(raceText, starterFn) + lineOf(raceText.slice(starterFn), starterMatch.index) - 1;
const playerInstanceText = read('scripts/PlayerInstance/PlayerInstance.gml');
const initialAmmoMultiplier = stat(playerInstanceText, /scrPlayerGiveAmmo\(id, _type, scrAmmoGetPickupAmount\(_type\)\s*\*\s*(\d+)\)/, 'scripts/PlayerInstance/PlayerInstance.gml', 'loadout starting ammo multiplier');
const playerImageSpeed = stat(createText, /^[ \t]*image_speed[ \t]*=[ \t]*([\d.]+)/m, 'objects/Player/Create_0.gml', 'Fish animation speed');
const playerDeadLength = stat(playerDeadSpriteText, /"length"\s*:\s*(\d+)/, 'sprites/sprMutant1Dead/sprMutant1Dead.yy', 'Fish death animation frames');
const playerDeathTicks = Math.ceil(playerDeadLength.value / playerImageSpeed.value);
const ammoBullet = stat(ammoText, /typ_ammo\[Ammo\.Bullets\]\s*=\s*(\d+)/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'base bullet ammo');
const ammoShell = stat(ammoText, /typ_ammo\[Ammo\.Shells\]\s*=\s*(\d+)/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'base shell ammo');
const fishBullet = stat(ammoText, /typ_ammo\[Ammo\.Bullets\]\s*\+=\s*(\d+)\s*\*\s*_fish_players/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'Fish bullet bonus');
const fishShell = stat(ammoText, /typ_ammo\[Ammo\.Shells\]\s*\+=\s*(\d+)\s*\*\s*_fish_players/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'Fish shell bonus');
const maxBullet = stat(ammoText, /typ_amax\[Ammo\.Bullets\]\s*=\s*(\d+)/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'bullet ammo capacity');
const maxShell = stat(ammoText, /typ_amax\[Ammo\.Shells\]\s*=\s*(\d+)/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'shell ammo capacity');
const maxBolt = stat(ammoText, /typ_amax\[Ammo\.Bolts\]\s*=\s*(\d+)/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'bolt ammo capacity');
const maxExplosive = stat(ammoText, /typ_amax\[Ammo\.Explosives\]\s*=\s*(\d+)/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'explosive ammo capacity');
const maxEnergy = stat(ammoText, /typ_amax\[Ammo\.Energy\]\s*=\s*(\d+)/, 'scripts/scrAmmoInit/scrAmmoInit.gml', 'energy ammo capacity');
const ammoPickupByType = ['Bullets','Shells','Bolts','Explosives','Energy'].map(type => {
  const base = stat(ammoText, new RegExp(`typ_ammo\\[Ammo\\.${type}\\]\\s*=\\s*(\\d+)`), 'scripts/scrAmmoInit/scrAmmoInit.gml', `${type} pickup amount`);
  const bonus = stat(ammoText, new RegExp(`typ_ammo\\[Ammo\\.${type}\\]\\s*\\+=\\s*(\\d+)\\s*\\*\\s*_fish_players`), 'scripts/scrAmmoInit/scrAmmoInit.gml', `${type} Fish bonus`);
  return {value:Number(base.value)+Number(bonus.value), ref:`${base.source}; ${bonus.source}`};
});
const maskBounds = Object.fromEntries(['bbox_left','bbox_right','bbox_top','bbox_bottom','xorigin','yorigin'].map(k => [k,
  Number(required(new RegExp(`"${k}"\\s*:\\s*(\\d+)`), playerMaskText, `mskPlayer ${k}`)[1])]));
const bodyRadius = Math.ceil(Math.max(maskBounds.xorigin - maskBounds.bbox_left,
  maskBounds.bbox_right - maskBounds.xorigin,
  maskBounds.yorigin - maskBounds.bbox_top,
  maskBounds.bbox_bottom - maskBounds.yorigin));
const playerMaskExtents = [
  maskBounds.xorigin - maskBounds.bbox_left,
  maskBounds.bbox_right - maskBounds.xorigin,
  maskBounds.yorigin - maskBounds.bbox_top,
  maskBounds.bbox_bottom - maskBounds.yorigin
];
const playerMaskDimensions = [
  maskBounds.bbox_right - maskBounds.bbox_left + 1,
  maskBounds.bbox_bottom - maskBounds.bbox_top + 1
];
const shellLifetimeMatch = required(/alarm\[0\]\s*=\s*(\d+)\s*\+\s*random\((\d+)\)/, shellCreateText, 'shell lifetime');
const shellFriction = stat(shellCreateText, /^[ \t]*friction[ \t]*=[ \t]*(\d+(?:\.\d+)?)/m, 'objects/Shell/Create_0.gml', 'shell friction');
const shellSpeedMatch = required(/random_range\((\d+),\s*(\d+)\)/, shellFxText, 'shell speed');
const shellSpread = stat(shellFxText, /orandom\((\d+)\)/, 'scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml', 'shell spread');
const fadeLength = stat(bullet2SpriteText, /"length"\s*:\s*(\d+)/, 'sprites/sprBullet2Disappear/sprBullet2Disappear.yy', 'Bullet2 fade sequence length');
const fadeSpeed = stat(read('objects/Bullet2/Step_0.gml'), /^[ \t]*image_speed[ \t]*=[ \t]*([\d.]+)/m, 'objects/Bullet2/Step_0.gml', 'Bullet2 fade speed');
const bulletHitFrames = stat(bulletHitSpriteText, /"length"\s*:\s*(\d+)/, 'sprites/sprBulletHit/sprBulletHit.yy', 'BulletHit sequence length');
const bulletHitSpeed = stat(bulletHitCreateText, /^[ \t]*image_speed[ \t]*=[ \t]*([\d.]+)/m, 'objects/BulletHit/Create_0.gml', 'BulletHit animation speed');
function maskExtents(maskText, label) {
  const bounds = Object.fromEntries(['bbox_left','bbox_right','bbox_top','bbox_bottom','xorigin','yorigin'].map(k => [k,
    Number(required(new RegExp(`"${k}"\\s*:\\s*(\\d+)`), maskText, `${label} ${k}`)[1])]));
  return [bounds.xorigin-bounds.bbox_left, bounds.bbox_right-bounds.xorigin,
    bounds.yorigin-bounds.bbox_top, bounds.bbox_bottom-bounds.yorigin];
}
const bullet1Extents = maskExtents(bullet1MaskText, 'mskBullet1');
const bullet2Extents = maskExtents(bullet2MaskText, 'mskBullet2');
const explosionMaskText = read('sprites/mskExplosion/mskExplosion.yy');
const plasmaImpactMaskText = read('sprites/mskPlasmaImpact/mskPlasmaImpact.yy');
const explosionExtents = maskExtents(explosionMaskText, 'mskExplosion');
const plasmaImpactExtents = maskExtents(plasmaImpactMaskText, 'mskPlasmaImpact');
function objectMaskExtents(objectName) {
  const objectText = read(`objects/${objectName}/${objectName}.yy`);
  const mask = /"spriteMaskId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(objectText);
  const sprite = /"spriteId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(objectText);
  const maskName = mask ? mask[1] : (sprite && sprite[1]);
  if (!maskName) throw new Error(`TODO(source): ${objectName} mask/sprite`);
  const maskText = read(`sprites/${maskName}/${maskName}.yy`);
  return { extents: maskExtents(maskText, maskName), name: maskName,
    ref: `objects/${objectName}/${objectName}.yy:${lineOf(objectText, objectText.indexOf(mask ? 'spriteMaskId' : 'spriteId'))}; sprites/${maskName}/${maskName}.yy` };
}
const boltMask = objectMaskExtents('Bolt');
const grenadeMask = objectMaskExtents('Grenade');
const plasmaMask = objectMaskExtents('PlasmaBall');
const animationTicks = (objectPath, spritePath, label) => {
  const objectText = read(objectPath);
  const speedMatch = /image_speed\s*=\s*(\d+(?:\.\d+)?)/.exec(objectText);
  const spriteText = read(spritePath);
  const lengthMatch = /"length"\s*:\s*(\d+(?:\.\d+)?)/.exec(spriteText);
  if (!speedMatch || !lengthMatch) throw new Error(`TODO(source): ${label} animation speed/length`);
  const speed = Number(speedMatch[1]), length = Number(lengthMatch[1]);
  return { speed, length, ticks: Math.ceil(length / speed),
    speedLine: lineOf(objectText, speedMatch.index), lengthLine: lineOf(spriteText, lengthMatch.index) };
};
const explosionAnim = animationTicks('objects/Explosion/Create_0.gml', 'sprites/sprExplosion/sprExplosion.yy', 'Explosion');
const plasmaImpactAnim = animationTicks('objects/PlasmaImpact/Create_0.gml', 'sprites/sprPlasmaImpact/sprPlasmaImpact.yy', 'PlasmaImpact');

fs.mkdirSync(out, { recursive: true });
let header = `#ifndef NT_WEAPON_DATA_H\n#define NT_WEAPON_DATA_H\n#include <stdbool.h>\n#include <stddef.h>\n#include <stdint.h>\ntypedef struct NtWeaponData {\n uint16_t id; const char *symbol; const char *name; uint8_t ammo_type; uint8_t ammo_cost; bool automatic; uint16_t reload_frames; int16_t drop_area; const char *sprite_symbol;\n const char *projectile_symbol; float projectile_speed_min, projectile_speed_max, spread_degrees, damage, knockback; uint8_t pellets; float initial_wallbounce; const char *sound_symbol;\n const char *weapon_source; const char *fire_source; const char *projectile_source;\n} NtWeaponData;\ntypedef struct NtCharacterData { const char *name; float max_hp, max_speed, accuracy, friction, acceleration, body_radius; uint16_t starter_weapon_id; uint16_t base_bullet_ammo, base_shell_ammo, fish_bullet_bonus, fish_shell_bonus, max_bullet_ammo, max_shell_ammo; const char *source_refs; } NtCharacterData;\ntypedef struct NtDecorData { float shell_friction, shell_speed_min, shell_speed_max, shell_spread; uint16_t shell_lifetime_min, shell_lifetime_max; const char *source_refs; } NtDecorData;\ntypedef struct NtProjectileVisualData { float bullet2_fade_speed; uint16_t bullet2_fade_frames; float bullet1_mask_radius, bullet2_mask_radius; const char *source_refs; } NtProjectileVisualData;\nextern const NtWeaponData nt_slice_weapons[]; extern const size_t nt_slice_weapon_count;\nextern const NtCharacterData nt_base_character; extern const NtDecorData nt_decor_data; extern const NtProjectileVisualData nt_projectile_visual_data;\nconst NtWeaponData *nt_weapon_by_id(uint16_t id);\n#endif\n`;
header = header.replace('initial_wallbounce;', 'initial_wallbounce, recoil;');
header = header.replace('uint16_t bullet2_fade_frames;', 'uint16_t bullet2_fade_frames; float bullet_hit_speed; uint16_t bullet_hit_frames; float explosion_speed; uint16_t explosion_ticks, plasma_impact_ticks; float explosion_left, explosion_right, explosion_top, explosion_bottom, plasma_impact_left, plasma_impact_right, plasma_impact_top, plasma_impact_bottom;');
header = header.replace('starter_weapon_id;', 'starter_weapon_id, death_animation_ticks, start_ammo_multiplier;');
header = header.replace('const NtWeaponData *nt_weapon_by_id', 'extern const uint16_t nt_ammo_type_capacity[6];\nextern const uint16_t nt_ammo_type_pickup_amount[6];\nconst NtWeaponData *nt_weapon_by_id');
header = header.replace('const NtWeaponData *nt_weapon_by_id', 'extern const float nt_special_projectile_mask_extents[3][4];\nconst NtWeaponData *nt_weapon_by_id');
const c = ['#include "nt_weapon_data.h"', '', 'const NtWeaponData nt_slice_weapons[] = {'];
for (const w of rows) {
  const q = x => JSON.stringify(String(x));
  c.push(` {${w.id}, ${q(w.symbol)}, ${q(w.name)}, ${w.ammo}, ${w.cost}, ${w.automatic ? 'true' : 'false'}, ${w.reload}, ${w.area}, ${q(w.sprite)},`);
  c.push(`  ${q(w.profile.projectile)}, ${cFloat(w.profile.speedMin)}, ${cFloat(w.profile.speedMax)}, ${cFloat(w.profile.spread)}, ${cFloat(w.profile.damage)}, ${cFloat(w.profile.knockback)}, ${w.profile.pellets}, ${cFloat(w.profile.wallbounce)}, ${cFloat(w.profile.recoil)}, ${q(w.profile.sound)},`);
  c.push(`  ${q(w.source)}, ${q(`scripts/scrFire/scrFire.gml:${w.profile.fireLine}`)}, ${q(`${w.profile.damageFile}:${w.profile.damageLine}`)}},`);
}
c.push('};', 'const size_t nt_slice_weapon_count = sizeof(nt_slice_weapons) / sizeof(nt_slice_weapons[0]);', '',
  'const NtCharacterData nt_base_character = {',
  ` "Fish", ${cFloat(hp.value)}, ${cFloat(maxspeed.value)}, ${cFloat(accuracy.value)}, ${cFloat(friction.value)}, ${cFloat(acceleration.value)}, ${cFloat(bodyRadius)}, ${macro(starter)}, ${playerDeathTicks}, ${initialAmmoMultiplier.value}, ${ammoBullet.value}, ${ammoShell.value}, ${fishBullet.value}, ${fishShell.value}, ${maxBullet.value}, ${maxShell.value},`,
  ` "${hp.source}; ${maxspeed.source}; ${accuracy.source}; ${friction.source}; ${acceleration.source}; objects/Player/Player.yy:${lineOf(playerObjectText, playerObjectText.indexOf('spriteMaskId'))}; sprites/mskPlayer/mskPlayer.yy:${lineOf(playerMaskText, playerMaskText.indexOf('bbox_left'))}-${lineOf(playerMaskText, playerMaskText.indexOf('yorigin'))}; sprites/sprMutant1Dead/sprMutant1Dead.yy:${playerDeadLength.line}; objects/Player/Create_0.gml:${playerImageSpeed.line}; scripts/scrRaces/scrRaces.gml:${starterLine}; ${initialAmmoMultiplier.source}; scripts/scrAmmoInit/scrAmmoInit.gml:${lineOf(ammoText, ammoText.indexOf('typ_ammo[Ammo.Bullets] ='))}-${lineOf(ammoText, ammoText.indexOf('typ_ammo[Ammo.Shells] ='))}"`,
  '};', '',
  'const NtDecorData nt_decor_data = {',
  ` ${cFloat(shellFriction.value)}, ${cFloat(Number(shellSpeedMatch[1]))}, ${cFloat(Number(shellSpeedMatch[2]))}, ${cFloat(shellSpread.value)}, ${Number(shellLifetimeMatch[1])}u, ${Number(shellLifetimeMatch[1]) + Number(shellLifetimeMatch[2])}u,`,
  ` "objects/Shell/Create_0.gml:${lineOf(shellCreateText, shellCreateText.indexOf('friction'))}; objects/Shell/Create_0.gml:${lineOf(shellCreateText, shellCreateText.indexOf('alarm[0]'))}; scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml:4-12"`,
  '};', '',
  'const NtProjectileVisualData nt_projectile_visual_data = {',
  ` ${cFloat(fadeSpeed.value)}, ${fadeLength.value}, ${cFloat(bulletHitSpeed.value)}, ${bulletHitFrames.value}, ${cFloat(explosionAnim.speed)}, ${explosionAnim.ticks}, ${plasmaImpactAnim.ticks}, ${explosionExtents.map(cFloat).join(', ')}, ${plasmaImpactExtents.map(cFloat).join(', ')}, ${cFloat(Math.max(...bullet1Extents))}, ${cFloat(Math.max(...bullet2Extents))},`,
  ` "objects/Bullet2/Step_0.gml:${fadeSpeed.line}; sprites/sprBullet2Disappear/sprBullet2Disappear.yy:${fadeLength.line}; objects/BulletHit/Create_0.gml:${bulletHitSpeed.line}; sprites/sprBulletHit/sprBulletHit.yy:${bulletHitFrames.line}; objects/Explosion/Create_0.gml:${explosionAnim.speedLine}; sprites/sprExplosion/sprExplosion.yy:${explosionAnim.lengthLine}; objects/PlasmaImpact/Create_0.gml:${plasmaImpactAnim.speedLine}; sprites/sprPlasmaImpact/sprPlasmaImpact.yy:${plasmaImpactAnim.lengthLine}; sprites/mskExplosion/mskExplosion.yy; sprites/mskPlasmaImpact/mskPlasmaImpact.yy"`,
  '};', '',
  'const NtWeaponData *nt_weapon_by_id(uint16_t id) {',
  ' size_t i; for (i = 0; i < nt_slice_weapon_count; ++i) if (nt_slice_weapons[i].id == id) return &nt_slice_weapons[i]; return 0;',
  '}', '');
c.push(`const float nt_bullet_mask_extents[2][4] = {{${bullet1Extents.map(cFloat).join(', ')}}, {${bullet2Extents.map(cFloat).join(', ')}}};`);
c.push(`const float nt_special_projectile_mask_extents[3][4] = {${[boltMask, grenadeMask, plasmaMask].map(v => `{${v.extents.map(cFloat).join(', ')}}`).join(', ')} }; /* ${boltMask.ref}; ${grenadeMask.ref}; ${plasmaMask.ref} */`);
c.push(`const uint16_t nt_ammo_type_capacity[6] = {0, ${maxBullet.value}, ${maxShell.value}, ${maxBolt.value}, ${maxExplosive.value}, ${maxEnergy.value}}; /* ${maxBullet.source}; ${maxShell.source}; ${maxBolt.source}; ${maxExplosive.source}; ${maxEnergy.source} */`);
c.push(`const uint16_t nt_ammo_type_pickup_amount[6] = {0, ${ammoPickupByType.map(x=>x.value).join(', ')}}; /* ${ammoPickupByType.map(x=>x.ref).join('; ')} */`);
c.push(`const float nt_player_mask_extents[4] = {${playerMaskExtents.map(cFloat).join(', ')}};`);
c.push(`const unsigned nt_player_mask_dimensions[2] = {${playerMaskDimensions.join(', ')}};`);
fs.writeFileSync(path.join(out, 'nt_weapon_data.h'), header);
fs.writeFileSync(path.join(out, 'nt_weapon_data.c'), c.join('\n'));
console.log(`Generated ${rows.length} weapon profiles and Fish base parameters from GML.`);
