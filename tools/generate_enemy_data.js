#!/usr/bin/env node
'use strict';

/* Source-derived world non-boss enemy stats, 13-area spawn tables, and scrDrop records. */
const fs = require('fs');
const path = require('path');
const portDir = path.resolve(__dirname, '..');
const repo = path.resolve(portDir, 'ref');
const out = path.join(portDir, 'data');
const read = p => fs.readFileSync(path.join(repo, p), 'utf8');
const exists = p => fs.existsSync(path.join(repo, p));
const line = (text, index) => text.slice(0, index).split(/\r?\n/).length;
const cstr = s => JSON.stringify(String(s));
const float = n => {
  const v = Number(n);
  return Number.isInteger(v) ? `${v}.0f` : `${v}f`;
};

/* Parse area_* macro values from macros_general.gml. */
const macrosPath = 'scripts/macros_general/macros_general.gml';
const macrosSrc = read(macrosPath);
const areaIdByMacro = {};
for (const m of macrosSrc.matchAll(/^\s*#macro\s+(area_[A-Za-z0-9_]+)\s+(\d+)\s*$/gm)) {
  areaIdByMacro[m[1]] = Number(m[2]);
}

/* Parse all case area_*: blocks in scrPopEnemies.gml. */
const popPath = 'scripts/scrPopEnemies/scrPopEnemies.gml';
const pop = read(popPath);
const caseMatches = [...pop.matchAll(/case\s+(area_[A-Za-z0-9_]+)\s*:/g)];
if (!caseMatches.length) throw new Error(`TODO(source): no area cases in ${popPath}`);

function parseAreaCalls(block, blockOffset) {
  const branchRanges = [];
  const branchStart = /\belse\s+if\s*\(|\bif\s*\(|\belse\s*\{/g;
  for (const m of block.matchAll(branchStart)) {
    let open = -1;
    let condition;
    if (/^else\s*\{$/.test(m[0].replace(/\s+/g, ' ').trim())) {
      open = m.index + m[0].lastIndexOf('{');
      condition = 'else';
    } else {
      const paren = m.index + m[0].indexOf('(');
      let depthParen = 0;
      let closeParen = paren;
      for (; closeParen < block.length; ++closeParen) {
        if (block[closeParen] === '(') ++depthParen;
        else if (block[closeParen] === ')' && --depthParen === 0) break;
      }
      open = block.indexOf('{', closeParen + 1);
      if (open >= 0 && block.slice(closeParen + 1, open).trim().length !== 0) continue;
      condition = block.slice(m.index, closeParen + 1).replace(/\s+/g, ' ').trim();
    }
    if (open < 0) continue;
    let depth = 1, close = open + 1;
    for (; close < block.length && depth; ++close) {
      if (block[close] === '{') ++depth;
      else if (block[close] === '}') --depth;
    }
    branchRanges.push({ start: open, end: close, condition });
  }
  const calls = [];
  for (const m of block.matchAll(/__spawn\(([^)]*)\)/g)) {
    const before = block.slice(0, m.index);
    const recent = before.slice(Math.max(0, before.length - 140));
    const repeat = recent.match(/repeat\s*\(\s*(\d+)\s*\)\s*\{\s*$/);
    const enclosing = branchRanges.filter(b => m.index > b.start && m.index < b.end)
      .sort((a, b) => (a.end - a.start) - (b.end - b.start));
    const condition = enclosing.length ? enclosing[0].condition : 'unconditional';
    const allConditions = enclosing.map(b => b.condition).join(' && ');
    calls.push({
      options: m[1].split(',').map(s => s.trim()).filter(Boolean),
      sourceLine: line(pop, blockOffset + m.index),
      repetitions: repeat ? Number(repeat[1]) : 1,
      condition: condition.replace(/\s+/g, ' ').trim(),
      allConditions: allConditions.replace(/\s+/g, ' ').trim()
    });
  }
  return calls;
}

const areaBlocks = [];
for (let i = 0; i < caseMatches.length; ++i) {
  const macro = caseMatches[i][1];
  const areaId = areaIdByMacro[macro];
  const start = caseMatches[i].index + caseMatches[i][0].length;
  const end = i + 1 < caseMatches.length ? caseMatches[i + 1].index : pop.length;
  const block = pop.slice(start, end);
  const calls = parseAreaCalls(block, start);
  areaBlocks.push({ macro, areaId, calls });
}

const desertBlock = areaBlocks.find(b => b.macro === 'area_desert');
if (!desertBlock || !desertBlock.calls.length)
  throw new Error('TODO(source): no desert __spawn calls parsed');

/* Resolve object parent chain from .yy files. */
const parentCache = {};
function getParent(name) {
  if (name in parentCache) return parentCache[name];
  const p = `objects/${name}/${name}.yy`;
  if (!exists(p)) return (parentCache[name] = null);
  const m = /"parentObjectId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(read(p));
  return (parentCache[name] = m ? m[1] : null);
}
function inheritsFrom(name, target) {
  let cur = name, guard = 16;
  while (cur && guard--) {
    const p = getParent(cur);
    if (p === target) return true;
    cur = p;
  }
  return false;
}
function parentChain(name) {
  const out = [];
  let cur = name, guard = 16;
  while (cur && guard--) {
    out.push(cur);
    cur = getParent(cur);
  }
  return out;
}

/* Map non-enemy spawn wrappers in scrPopEnemies to their real enemy objects. */
const SPAWN_ALIAS = {
  MeleeFake: 'MeleeBandit',
  JungleAssassinHide: 'JungleAssassin',
  BecomeTurret: 'Turret',
  IDPDSpawn: 'Grunt',
  Car: 'Barrel'
};

/* Collect all non-boss world enemies + primary home area. */
const primaryAreaOf = {};
const allNames = [];
function registerName(name, areaId) {
  const real = SPAWN_ALIAS[name] || name;
  if (!(real in primaryAreaOf)) primaryAreaOf[real] = areaId;
  if (!allNames.includes(real)) allNames.push(real);
}

/* Keep Desert enemies + GoldScorpion + Mimics first for backwards compatibility. */
const area1Names = new Set(desertBlock.calls.flatMap(c => c.options));
const scorpionCreatePath = 'objects/Scorpion/Create_0.gml';
const scorpionCreate = read(scorpionCreatePath);
if (/instance_create\([^\n]*GoldScorpion/.test(scorpionCreate)) area1Names.add('GoldScorpion');
for (const n of area1Names) registerName(n, 1);
for (const n of ['Mimic', 'WepMimic', 'SuperMimic']) registerName(n, 2);

/* Add all other areas' enemies + dynamic variants. */
for (const ab of areaBlocks) {
  for (const call of ab.calls) {
    for (const opt of call.options) registerName(opt, ab.areaId);
  }
}
const dynamicVariants = [
  ['FastRat', 2],
  ['RatkingRage', 2],
  ['SnowBotCar', 5],
  ['GoldSnowTank', 5],
  ['JungleAssassin', 105],
  ['Turret', 6],
  ['Necromancer', 6],
  ['RadMaggot', 1],
  ['GoldBarrel', 103],
  ['RadChest', 1],
  ['RadMaggotChest', 1],
  ['SnowMan', 5],
  ['TutorialTarget', 1],
  ['ToxicBarrel', 2],
  ['WaterMine', 101],
  ['CrownGuardian', 100],
  ['PopoFreak', 106],
  ['SuperFrog', 2],
  ['FrogEgg', 2]
];
for (const [n, aid] of dynamicVariants) registerName(n, aid);
/* Ensure home areas override earlier loop-branch appearances. */
primaryAreaOf['Necromancer'] = 6;
primaryAreaOf['Turret'] = 6;
primaryAreaOf['Raven'] = 3;

/* Classify enemy into a compact C99 behavior family based on GML audit. */
function classifyFamily(name) {
  if (name === 'Barrel' || name === 'GoldBarrel' || name === 'ToxicBarrel' ||
      name === 'RadChest' || name === 'RadMaggotChest' || name === 'SnowMan' ||
      name === 'WaterMine' || name === 'TutorialTarget')
    return 'NT_ENEMY_FAMILY_PROP';
  if (name === 'Maggot' || name === 'RadMaggot') return 'NT_ENEMY_FAMILY_MAGGOT';
  if (name === 'MaggotSpawn' || name === 'BigMaggot') return 'NT_ENEMY_FAMILY_MAGGOT_SPAWNER';
  if (name === 'JungleFly') return 'NT_ENEMY_FAMILY_FLY';
  if (name === 'Mimic' || name === 'WepMimic' || name === 'SuperMimic') return 'NT_ENEMY_FAMILY_MIMIC';
  if (name === 'Sniper') return 'NT_ENEMY_FAMILY_SNIPER';
  if (name === 'MeleeBandit' || name === 'JungleAssassin' || name === 'EliteInspector') return 'NT_ENEMY_FAMILY_MELEE';
  if (name === 'Scorpion' || name === 'GoldScorpion') return 'NT_ENEMY_FAMILY_SCORPION';
  if (name === 'Exploder' || name === 'ExploFreak' || name === 'ExploGuardian') return 'NT_ENEMY_FAMILY_EXPLODER';
  if (name === 'Ratking' || name === 'RatkingRage' || name === 'Necromancer') return 'NT_ENEMY_FAMILY_SPAWNER';
  if (name === 'LaserCrystal' || name === 'InvLaserCrystal' || name === 'LightningCrystal' || name === 'Guardian' || name === 'CrownGuardian') return 'NT_ENEMY_FAMILY_CRYSTAL';
  if (name === 'SnowTank' || name === 'GoldSnowTank' || name === 'FireBaller' || name === 'SuperFireBaller' || name === 'Salamander') return 'NT_ENEMY_FAMILY_HEAVY';
  if (name === 'Turret') return 'NT_ENEMY_FAMILY_TURRET';
  if (name === 'Gator' || name === 'BuffGator' || name === 'Molesarge' || name === 'JungleBandit' || name === 'Inspector') return 'NT_ENEMY_FAMILY_SHOTGUNNER';
  if (name === 'Rat' || name === 'FastRat' || name === 'Freak' || name === 'RhinoFreak' || name === 'PopoFreak' || name === 'SnowBot' || name === 'SnowBotCar' ||
      name === 'Spider' || name === 'InvSpider' || name === 'DogGuardian' || name === 'BoneFish' || name === 'Turtle' || name === 'Jock' ||
      name === 'SuperFrog' || name === 'FrogEgg')
    return 'NT_ENEMY_FAMILY_CHARGER';
  /* Bandit, Raven, Wolf, Crab, Molefish, Grunt, EliteGrunt, Shielder, EliteShielder */
  return 'NT_ENEMY_FAMILY_BANDIT';
}

const enemies = [];
for (const name of allNames) {
  const chain = parentChain(name);
  const isEnemy = inheritsFrom(name, 'enemy') && !inheritsFrom(name, 'bossenemy');
  const isProp = name === 'Barrel' || name === 'GoldBarrel' || name === 'ToxicBarrel' ||
      name === 'RadChest' || name === 'RadMaggotChest' || name === 'SnowMan' ||
      name === 'WaterMine' || name === 'TutorialTarget';
  if (!isEnemy && !isProp) continue;

  const findNumeric = (eventFile, key) => {
    for (const cls of chain) {
      const p = `objects/${cls}/${eventFile}`;
      if (!exists(p)) continue;
      const text = read(p);
      const m = new RegExp(`^\\s*${key}\\s*=\\s*(-?\\d+(?:\\.\\d+)?)`, 'm').exec(text);
      if (m) return { value: Number(m[1]), file: p, line: line(text, m.index) };
    }
    return null;
  };
  const findMaxSpeed = () => {
    for (const cls of chain) {
      const p = `objects/${cls}/Other_10.gml`;
      if (!exists(p)) continue;
      const text = read(p);
      const m = /if\s*\(?\s*speed\s*>\s*(\d+(?:\.\d+)?)/.exec(text);
      if (m) return { value: Number(m[1]), file: p, line: line(text, m.index) };
    }
    return null;
  };
  const findDeadSprite = () => {
    for (const cls of chain) {
      const p = `objects/${cls}/Create_0.gml`;
      if (!exists(p)) continue;
      const m = /^\s*spr_dead\s*=\s*([A-Za-z][A-Za-z0-9_]*)/m.exec(read(p));
      if (m) return m[1];
    }
    return null;
  };
  const findWeaponAngle = () => {
    for (const cls of chain) {
      const p = `objects/${cls}/Create_0.gml`;
      if (!exists(p)) continue;
      const text = read(p);
      const m = /\bwepangle\s*=\s*choose\(\s*(-?\d+)\s*,\s*(-?\d+)\s*\)/.exec(text);
      if (m) return { min: Number(m[1]), max: Number(m[2]), ref: `${p}:${line(text, m.index)}` };
    }
    return null;
  };

  const hp = findNumeric('Create_0.gml', 'max_hp');
  const melee = findNumeric('Create_0.gml', 'meleedamage');
  const rad = findNumeric('Create_0.gml', 'raddrop');
  const maxSpd = findMaxSpeed();
  const weaponAngle = findWeaponAngle();
  const weaponFlipValue = findNumeric('Create_0.gml', 'wepflip');
  const deadSpriteName = findDeadSprite();
  let deadFrameCount = 0;
  let deadFramesRef = 'TODO(source): dead sprite frame metadata unavailable';
  if (deadSpriteName) {
    const deadSpritePath = `sprites/${deadSpriteName}/${deadSpriteName}.yy`;
    if (exists(deadSpritePath)) {
      const deadSpriteText = read(deadSpritePath);
      const frames = /"frames"\s*:\s*\[([\s\S]*?)\]\s*,\s*"gridX"/.exec(deadSpriteText);
      if (frames) {
        deadFrameCount = [...frames[1].matchAll(/"\$GMSpriteFrame"/g)].length;
        deadFramesRef = `${deadSpritePath}:${line(deadSpriteText, frames.index)}`;
      }
    }
  }

  let maskName = null;
  let maskFromDefaultSprite = false;
  for (const cls of chain) {
    const op = `objects/${cls}/${cls}.yy`;
    if (!exists(op)) continue;
    const ot = read(op);
    const mm = /"spriteMaskId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(ot);
    if (mm) { maskName = mm[1]; break; }
    const sm = /"spriteId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(ot);
    if (sm && !maskName) { maskName = sm[1]; maskFromDefaultSprite = true; }
  }
  let extents = [8, 8, 8, 8];
  let maskRef = 'TODO(source): sprite/mask metadata unavailable';
  if (maskName) {
    const maskPath = `sprites/${maskName}/${maskName}.yy`;
    if (exists(maskPath)) {
      const maskText = read(maskPath);
      const field = k => { const m = new RegExp(`"${k}"\\s*:\\s*(-?\\d+)`).exec(maskText); return m ? Number(m[1]) : null; };
      const fieldLine = k => { const m = new RegExp(`"${k}"\\s*:`).exec(maskText); return m ? line(maskText, m.index) : null; };
      const ox = field('xorigin'), oy = field('yorigin');
      const left = field('bbox_left'), right = field('bbox_right');
      const top = field('bbox_top'), bottom = field('bbox_bottom');
      if ([ox, oy, left, right, top, bottom].every(Number.isFinite))
        extents = [Math.max(1, ox - left), Math.max(1, right - ox), Math.max(1, oy - top), Math.max(1, bottom - oy)];
      maskRef = `${maskPath}:${['bbox_left', 'bbox_right', 'bbox_top', 'bbox_bottom', 'xorigin', 'yorigin'].map(fieldLine).join(',')}${maskFromDefaultSprite ? ' (default sprite mask)' : ''}`;
    }
  }

  enemies.push({
    name,
    file: `objects/${name}/Create_0.gml`,
    hp, melee, rad,
    maxSpeed: maxSpd ? maxSpd.value : 3.0,
    maxSpeedRef: maxSpd ? `${maxSpd.file}:${maxSpd.line}` : 'TODO(source): default speed 3.0',
    extents, maskRef, deadFrameCount, deadFramesRef,
    isEnemy,
    primaryAreaId: primaryAreaOf[name] ?? 1,
    family: classifyFamily(name),
    weaponAngleMin: weaponAngle ? weaponAngle.min : 0,
    weaponAngleMax: weaponAngle ? weaponAngle.max : 0,
    weaponAngleRef: weaponAngle ? weaponAngle.ref : 'none',
    weaponFlip: weaponFlipValue ? weaponFlipValue.value : 1
  });
}

const minSubPath = 'scripts/scrArea/scrArea.gml';
const areaSrc = read(minSubPath);
const areaMatch2 = areaSrc.match(/function\s+scrAreaGetMaxSubarea\([\s\S]*?\n}/);
const desertMax = areaMatch2 && /case\s+area_desert\s*:[\s\S]*?return\s+(\d+)/.exec(areaMatch2[0]);
const subareaMax = desertMax ? Number(desertMax[1]) : 3;

/* Collect scrDrop calls from Destroy_0.gml (walking parent chain if needed). */
const dropRecords = [];
for (const enemy of enemies) {
  let found = false;
  for (const cls of parentChain(enemy.name)) {
    const dp = `objects/${cls}/Destroy_0.gml`;
    if (!exists(dp)) continue;
    const text = read(dp);
    for (const m of text.matchAll(/scrDrop\(\s*(-?\d+(?:\.\d+)?)\s*,\s*(-?\d+(?:\.\d+)?)\s*\)/g)) {
      dropRecords.push({
        enemy: enemy.name,
        pickupChance: Number(m[1]),
        weaponChance: Number(m[2]),
        source: `${dp}:${line(text, m.index)}`
      });
      found = true;
    }
    if (found) break;
  }
}

const ammoInitPath = 'scripts/scrAmmoInit/scrAmmoInit.gml';
const ammoInit = read(ammoInitPath);
function fishPickupAmount(type) {
  const base = new RegExp(`typ_ammo\\[Ammo\\.${type}\\]\\s*=\\s*(\\d+)`).exec(ammoInit);
  const bonus = new RegExp(`typ_ammo\\[Ammo\\.${type}\\]\\s*\\+=\\s*(\\d+)\\s*\\*\\s*_fish_players`).exec(ammoInit);
  if (!base || !bonus) throw new Error(`TODO(source): missing Fish Ammo.${type} pickup amount`);
  return {
    value: Number(base[1]) + Number(bonus[1]),
    refs: `${ammoInitPath}:${line(ammoInit, base.index)},${line(ammoInit, bonus.index)}`
  };
}
const fishBullets = fishPickupAmount('Bullets');
const fishShells = fishPickupAmount('Shells');
const hpPickupSource = read('objects/HPPickup/Create_0.gml');
const hpPickupMatch = /^\s*num\s*=\s*(\d+)/m.exec(hpPickupSource);
if (!hpPickupMatch) throw new Error('TODO(source): missing HPPickup base amount');
const hpPickup = Number(hpPickupMatch[1]);

/* Build world spawn table from all 13 area cases in scrPopEnemies.gml. */
const worldSpawns = [];
const enemyNameSet = new Set(enemies.map(e => e.name));
for (const ab of areaBlocks) {
  let b = 0;
  for (const call of ab.calls) {
    const mapped = call.options.map(o => SPAWN_ALIAS[o] || o).filter(o => enemyNameSet.has(o));
    if (!mapped.length) continue;
    const cond = call.allConditions || call.condition;
    const isLoop = /_loop_rand/.test(cond) ? 1 : 0;
    const isStyleb = /styleb/.test(cond) ? 1 : 0;
    const notLast = /!_is_last/.test(cond) ? 1 : 0;
    let chanceNum = 1, chanceDen = 1;
    const randMatch = /random\(\s*(\d+)\s*\)\s*<\s*(\d+)/.exec(call.condition);
    if (randMatch) { chanceDen = Number(randMatch[1]); chanceNum = Number(randMatch[2]); }
    else if (call.condition === 'else' || call.condition === 'unconditional') { chanceNum = 1; chanceDen = 1; }
    mapped.forEach((name, idx) => {
      worldSpawns.push({
        areaId: ab.areaId,
        enemyName: name,
        branch: b,
        weightIndex: idx,
        weightCount: mapped.length,
        callsPerFloor: call.repetitions,
        isLoop, isStyleb, notLast,
        chanceNum, chanceDen,
        sourceRef: `${popPath}:${call.sourceLine}`
      });
    });
    ++b;
  }
}

const header = `#ifndef NT_ENEMY_DATA_H
#define NT_ENEMY_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef enum NtEnemyFamily {
    NT_ENEMY_FAMILY_BANDIT = 0,
    NT_ENEMY_FAMILY_MAGGOT = 1,
    NT_ENEMY_FAMILY_MAGGOT_SPAWNER = 2,
    NT_ENEMY_FAMILY_FLY = 3,
    NT_ENEMY_FAMILY_SCORPION = 4,
    NT_ENEMY_FAMILY_SNIPER = 5,
    NT_ENEMY_FAMILY_MELEE = 6,
    NT_ENEMY_FAMILY_MIMIC = 7,
    NT_ENEMY_FAMILY_CHARGER = 8,
    NT_ENEMY_FAMILY_SHOTGUNNER = 9,
    NT_ENEMY_FAMILY_EXPLODER = 10,
    NT_ENEMY_FAMILY_SPAWNER = 11,
    NT_ENEMY_FAMILY_CRYSTAL = 12,
    NT_ENEMY_FAMILY_HEAVY = 13,
    NT_ENEMY_FAMILY_TURRET = 14,
    NT_ENEMY_FAMILY_PROP = 15
} NtEnemyFamily;
typedef struct NtEnemyData {
    const char *name;
    float max_hp, melee_damage, rad_drop;
    float mask_left, mask_right, mask_top, mask_bottom;
    float weapon_angle_min, weapon_angle_max;
    float max_speed;
    int16_t primary_area_id;
    int8_t weapon_flip;
    uint8_t behavior_family;
    uint16_t dead_frame_count;
    bool selected_for_slice;
    bool enemy_object;
    const char *source_refs;
} NtEnemyData;
typedef struct NtEnemyDropData { const char *enemy_name; float pickup_chance, weapon_chance; const char *source_ref; } NtEnemyDropData;
typedef struct NtEnemySpawnChoice { const char *enemy_name; const char *condition; uint16_t branch, weight_index, weight_count, calls_per_floor; uint8_t subarea_min, subarea_max; const char *source_ref; } NtEnemySpawnChoice;
typedef struct NtWorldSpawnChoice {
    int16_t area_id;
    const char *enemy_name;
    uint16_t branch, weight_index, weight_count, calls_per_floor;
    uint8_t is_loop, is_styleb, not_last;
    uint16_t chance_num, chance_den;
    const char *source_ref;
} NtWorldSpawnChoice;
extern const uint16_t nt_area1_fish_bullet_pickup, nt_area1_fish_shell_pickup, nt_area1_hp_pickup;
extern const NtEnemyData nt_area1_enemy_data[]; extern const size_t nt_area1_enemy_count;
extern const NtEnemyDropData nt_area1_drop_data[]; extern const size_t nt_area1_drop_count;
extern const NtEnemySpawnChoice nt_area1_spawn_choices[]; extern const size_t nt_area1_spawn_choice_count;
extern const NtWorldSpawnChoice nt_world_spawn_choices[]; extern const size_t nt_world_spawn_choice_count;
#endif
`;

const source = ['#include "nt_enemy_data.h"', 'const NtEnemyData nt_area1_enemy_data[] = {'];
for (const e of enemies) {
  const hp = e.hp ? float(e.hp.value) : '0.0f';
  const melee = e.melee ? float(e.melee.value) : '0.0f';
  const rad = e.rad ? float(e.rad.value) : '0.0f';
  const refs = `${e.hp ? `${e.hp.file}:${e.hp.line}` : e.file}; ${e.maskRef}; ${e.deadFramesRef}; ${e.maxSpeedRef}`;
  const selected = ['Maggot', 'Bandit', 'Scorpion'].includes(e.name);
  source.push(` {${cstr(e.name)}, ${hp}, ${melee}, ${rad}, ${e.extents.map(float).join(', ')}, ${float(e.weaponAngleMin)}, ${float(e.weaponAngleMax)}, ${float(e.maxSpeed)}, ${e.primaryAreaId}, ${e.weaponFlip}, ${e.family}, ${e.deadFrameCount || 0}, ${selected ? 'true' : 'false'}, ${e.isEnemy ? 'true' : 'false'}, ${cstr(refs)}},`);
}
source.push('};', 'const size_t nt_area1_enemy_count = sizeof(nt_area1_enemy_data)/sizeof(nt_area1_enemy_data[0]);', '', 'const NtEnemyDropData nt_area1_drop_data[] = {');
for (const d of dropRecords) source.push(` {${cstr(d.enemy)}, ${float(d.pickupChance)}, ${float(d.weaponChance)}, ${cstr(`${d.source}; scripts/scrDrop/scrDrop.gml:58,78`)}},`);
source.push('};', 'const size_t nt_area1_drop_count = sizeof(nt_area1_drop_data)/sizeof(nt_area1_drop_data[0]);', '', 'const NtEnemySpawnChoice nt_area1_spawn_choices[] = {');
let branch = 0;
for (const call of desertBlock.calls) {
  call.options.forEach((name, index) => {
    source.push(` {${cstr(name)}, ${cstr(call.condition)}, ${branch}, ${index}, ${call.options.length}, ${call.repetitions}, 1, ${subareaMax || 0}, ${cstr(`${popPath}:${call.sourceLine}`)}},`);
  });
  ++branch;
}
const variantRegex = /instance_create\([^\n]*?,\s*([A-Za-z][A-Za-z0-9_]*)\s*\)/g;
for (const variant of scorpionCreate.matchAll(variantRegex)) {
  const name = variant[1];
  if (!area1Names.has(name)) continue;
  const before = scorpionCreate.slice(0, variant.index);
  const condition = (before.match(/^\s*if\b[^\r\n]*/gm) || []).slice(-1)[0] || 'TODO(source)';
  source.push(` {${cstr(name)}, ${cstr(condition.replace(/\s+/g, ' ').trim())}, ${branch++}, 0, 1, 1, 2, ${subareaMax || 0}, ${cstr(`${scorpionCreatePath}:${line(scorpionCreate, variant.index)}`)}},`);
}
source.push('};', 'const size_t nt_area1_spawn_choice_count = sizeof(nt_area1_spawn_choices)/sizeof(nt_area1_spawn_choices[0]);', '');
source.push('const NtWorldSpawnChoice nt_world_spawn_choices[] = {');
for (const s of worldSpawns) {
  source.push(` {${s.areaId}, ${cstr(s.enemyName)}, ${s.branch}, ${s.weightIndex}, ${s.weightCount}, ${s.callsPerFloor}, ${s.isLoop}, ${s.isStyleb}, ${s.notLast}, ${s.chanceNum}, ${s.chanceDen}, ${cstr(s.sourceRef)}},`);
}
source.push('};', 'const size_t nt_world_spawn_choice_count = sizeof(nt_world_spawn_choices)/sizeof(nt_world_spawn_choices[0]);', '');
source.push(`const uint16_t nt_area1_fish_bullet_pickup = ${fishBullets.value}; /* ${fishBullets.refs} */`);
source.push(`const uint16_t nt_area1_fish_shell_pickup = ${fishShells.value}; /* ${fishShells.refs} */`);
source.push(`const uint16_t nt_area1_hp_pickup = ${hpPickup}; /* objects/HPPickup/Create_0.gml:${line(hpPickupSource, hpPickupMatch.index)} */`);

fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, 'nt_enemy_data.h'), header);
/* Hand-tuned rows the GML scan cannot reproduce: they replace the generated row, or are added. */
for (const row of fs.readFileSync(path.join(__dirname, 'enemy_data_overrides.txt'), 'utf8').split(/\r?\n/)) {
  if (!row || row[0] === '#') continue;
  const key = row.slice(0, row.indexOf(',') + 1);
  const at = source.findIndex(l => l.startsWith(key));
  if (at >= 0) source[at] = row;
  else source.splice(source.indexOf('};'), 0, row); /* end of nt_area1_enemy_data */
}
fs.writeFileSync(path.join(out, 'nt_enemy_data.c'), source.join('\n'));
console.log(`Generated ${enemies.length} world enemy records, ${worldSpawns.length} world spawn entries across ${areaBlocks.length} areas, ${dropRecords.length} scrDrop records from GML.`);
