#!/usr/bin/env node
'use strict';

/* Emits chest/mimic values from the GML object and spawn sources. */
const fs = require('fs');
const path = require('path');
const portDir = path.resolve(__dirname, '..');
const repo = path.resolve(portDir, '..', 'nt-recreated-public');
const out = path.join(portDir, 'data');
const read = p => fs.readFileSync(path.join(repo, p), 'utf8');
const line = (s, i) => s.slice(0, i).split(/\r?\n/).length;
const number = (s, key) => {
  const m = new RegExp(`^\\s*${key}\\s*=\\s*(-?\\d+(?:\\.\\d+)?)`, 'm').exec(s);
  return m ? {value:Number(m[1]), line:line(s,m.index)} : null;
};
const object = name => {
  const base = `objects/${name}`;
  const createPath = `${base}/Create_0.gml`;
  const create = fs.existsSync(path.join(repo, createPath)) ? read(createPath) : '';
  const yyPath = `${base}/${name}.yy`;
  const yy = read(yyPath);
  const sprite = /"spriteId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(yy);
  const parent = /"parentObjectId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(yy);
  const destroyPath = `${base}/Destroy_0.gml`;
  const destroy = fs.existsSync(path.join(repo, destroyPath)) ? read(destroyPath) : '';
  const dead = /\bspr_dead\s*=\s*([A-Za-z]\w*)/.exec(create) ||
    /\bsprite_index\s*=\s*([A-Za-z]\w*)/.exec(destroy);
  const deadSource = /\bspr_dead\s*=/.test(create) ?
    `${createPath}:${line(create, dead.index)}` :
    (dead ? `${destroyPath}:${line(destroy, dead.index)}` : 'TODO(source)');
  const collisionPath=`${base}/Collision_Player.gml`;
  const collision=fs.existsSync(path.join(repo,collisionPath))?read(collisionPath):'';
  const contents=number(create,'num') || number(collision,'num') || number(collision,'_count');
  let closedFrames=0;
  if (sprite) {
    const spPath = `sprites/${sprite[1]}/${sprite[1]}.yy`;
    const spFull = path.join(repo, spPath);
    if (fs.existsSync(spFull)) {
      const spText = fs.readFileSync(spFull, 'utf8');
      const spLen = /"length"\s*:\s*(\d+)/.exec(spText);
      if (spLen) closedFrames = Number(spLen[1]);
    }
  }
  let openFrames=0, openTicks=0;
  if (dead) {
    const openPath=`sprites/${dead[1]}/${dead[1]}.yy`;
    const full=path.join(repo,openPath);
    if (fs.existsSync(full)) {
      const text=fs.readFileSync(full,'utf8');
      const length=/"length"\s*:\s*(\d+)/.exec(text);
      const openCreate=read('objects/ChestOpen/Create_0.gml');
      const imageSpeed=/image_speed\s*=\s*([\d.]+)/.exec(openCreate);
      if (length&&imageSpeed) { openFrames=Number(length[1]); openTicks=Math.ceil(openFrames/Number(imageSpeed[1])); }
    }
  }
  const alarmPath=`${base}/Alarm_1.gml`;
  const alarm=fs.existsSync(path.join(repo,alarmPath))?read(alarmPath):'';
  const tell=/\bspr_idle\s*=\s*([A-Za-z]\w*)/.exec(alarm);
  let tellTicks=0, tellRef='TODO(source): tell animation unavailable';
  if (tell) {
    const spritePath=`sprites/${tell[1]}/${tell[1]}.yy`;
    const spriteFile=path.join(repo,spritePath);
    if (fs.existsSync(spriteFile)) {
      const spriteText=fs.readFileSync(spriteFile,'utf8');
      const length=/"length"\s*:\s*(\d+)/.exec(spriteText);
      const enemyCreate=read('objects/enemy/Create_0.gml');
      const imageSpeed=/\bimage_speed\s*=\s*([\d.]+)/.exec(enemyCreate);
      if (length&&imageSpeed) {
        tellTicks=Math.ceil(Number(length[1])/Number(imageSpeed[1]));
        tellRef=`${alarmPath}:${line(alarm, tell.index)}; ${spritePath}:${line(spriteText,length.index)}; objects/enemy/Create_0.gml:${line(enemyCreate,imageSpeed.index)}`;
      }
    }
  }
  const openRef=dead?`${deadSource}; objects/ChestOpen/Create_0.gml:1`:'TODO(source)';
  return {name, createPath, hp:number(create,'max_hp'), melee:number(create,'meleedamage'),
    alarmMin:/alarm\[1\]\s*=\s*(\d+)\s*\+\s*random\(\s*(\d+)\s*\)/.exec(create),
    rearmMin:/alarm\[1\]\s*=\s*(\d+)\s*\+\s*random\(\s*(\d+)\s*\)/.exec(alarm),
    sprite:sprite ? sprite[1] : 'TODO_source', closedFrames, deadSprite:dead ? dead[1] : null,
    contents, openSprite:dead?dead[1]:'TODO_source', openFrames, openTicks, openRef, tellTicks, tellRef,
    parent:parent ? parent[1] : 'none'};
};
const popPath='scripts/scrPopChests/scrPopChests.gml', pop=read(popPath);
const maxMatch=/var\s+_tot_chests\s*=\s*(\d+)/.exec(pop);
const macroText=read('scripts/macros_general/macros_general.gml');
const areaId=name=>{const m=new RegExp(`^\\s*#macro\\s+${name}\\s+(\\d+)\\s*$`,'m').exec(macroText);return m?Number(m[1]):null;};
const fxSprite=read('sprites/sprFXChestOpen/sprFXChestOpen.yy');
const fxCreate=read('objects/FXChestOpen/Create_0.gml');
const fxFrames=Number((/"length"\s*:\s*(\d+)/.exec(fxSprite)||[])[1]||0);
const fxSpeed=Number((/image_speed\s*=\s*([\d.]+)/.exec(fxCreate)||[])[1]||0.4);
const fxTicks=fxFrames&&fxSpeed?Math.ceil(fxFrames/fxSpeed):0;
const conversions = [
  {chest:'AmmoChest', mimic:'Mimic', denom:11, area:'area_sewers', condition:'area >= Sewers || loops > 0'},
  {chest:'WeaponChest', mimic:'WepMimic', denom:100, area:null, condition:'random(100) < same_weapons_for - 4; crib exception uses random(3) < 3'},
  {chest:'HealthChest', mimic:'SuperMimic', denom:51, area:'area_sewers', condition:'area >= Sewers || loops >= 1'}
];
const records=['WeaponChest','BigWeaponChest','CursedBigChest','AmmoChest','AmmoChestMystery','HealthChest','GiantWeaponChest','Mimic','WepMimic','SuperMimic'].map(object);
const rows=[];
for (const r of records) {
  const conversion=conversions.find(c=>c.mimic===r.name);
  rows.push(` {"${r.name}", "${r.sprite}", "${r.openSprite}", ${r.closedFrames}, ${r.openFrames}, ${r.openTicks}, ${r.hp ? r.hp.value : 0}.0f, ${r.melee ? r.melee.value : 0}.0f, ${r.alarmMin ? Number(r.alarmMin[1]) : 0}, ${r.alarmMin ? Number(r.alarmMin[1])+Number(r.alarmMin[2]) : 0}, ${r.rearmMin ? Number(r.rearmMin[1]) : 0}, ${r.rearmMin ? Number(r.rearmMin[1])+Number(r.rearmMin[2]) : 0}, ${conversion ? conversion.denom : 0}, ${r.contents ? r.contents.value : 0}, ${r.tellTicks}, "${r.createPath}:${[r.hp&&r.hp.line,r.melee&&r.melee.line,r.contents&&r.contents.line].filter(Boolean).join(',')||'TODO(source)'}; ${r.tellRef}; ${r.openRef}"},`);
}
const header=`#ifndef NT_CHEST_DATA_H\n#define NT_CHEST_DATA_H\n#include <stddef.h>\n#include <stdint.h>\ntypedef struct NtChestData { const char *name, *sprite, *open_sprite; uint16_t closed_frames, open_frames, open_ticks; float max_hp, melee_damage; uint16_t reveal_min, reveal_max, rearm_min, rearm_max, mimic_denominator; int16_t contents_amount; uint16_t tell_ticks; const char *source_ref; } NtChestData;\nextern const NtChestData nt_chest_data[];\nextern const size_t nt_chest_data_count;\nextern const uint16_t nt_chest_default_count;\nextern const uint16_t nt_chest_fx_open_frames, nt_chest_fx_open_ticks;\nextern const uint16_t nt_chest_area_sewers, nt_chest_area_campfire, nt_chest_area_palace, nt_chest_area_vault, nt_chest_area_oasis, nt_chest_area_pizza_sewers, nt_chest_area_mansion, nt_chest_area_cursed_caves, nt_chest_area_crib, nt_chest_area_hq;\n#endif\n`;
const source=`#include "nt_chest_data.h"\nconst NtChestData nt_chest_data[] = {\n${rows.join('\n')}\n};\nconst size_t nt_chest_data_count=sizeof(nt_chest_data)/sizeof(nt_chest_data[0]);\nconst uint16_t nt_chest_default_count=${maxMatch ? Number(maxMatch[1]) : 0}; /* ${popPath}:${line(pop,maxMatch?maxMatch.index:0)} */\nconst uint16_t nt_chest_fx_open_frames=${fxFrames}; /* sprites/sprFXChestOpen/sprFXChestOpen.yy */\nconst uint16_t nt_chest_fx_open_ticks=${fxTicks}; /* objects/FXChestOpen/Create_0.gml:1 */\nconst uint16_t nt_chest_area_sewers=${areaId('area_sewers')||0};\nconst uint16_t nt_chest_area_campfire=${areaId('area_campfire')||0};\nconst uint16_t nt_chest_area_palace=${areaId('area_palace')||0};\nconst uint16_t nt_chest_area_vault=${areaId('area_vault')||0};\nconst uint16_t nt_chest_area_oasis=${areaId('area_oasis')||0};\nconst uint16_t nt_chest_area_pizza_sewers=${areaId('area_pizza_sewers')||0};\nconst uint16_t nt_chest_area_mansion=${areaId('area_mansion')||0};\nconst uint16_t nt_chest_area_cursed_caves=${areaId('area_cursed_caves')||0};\nconst uint16_t nt_chest_area_crib=${areaId('area_crib')||0};\nconst uint16_t nt_chest_area_hq=${areaId('area_hq')||0};\n`;
fs.mkdirSync(out,{recursive:true});
fs.writeFileSync(path.join(out,'nt_chest_data.h'),header);
fs.writeFileSync(path.join(out,'nt_chest_data.c'),source);
const lines=[];
for (const c of conversions) lines.push(`- ${c.chest} -> ${c.mimic}: ${c.condition}; ${popPath}:${line(pop,pop.indexOf(`instance_create(x, y, ${c.mimic})`))}. Parsed denominator ${c.denom} is a source operand, not a full equivalent probability when dynamic global thresholds apply.`);
fs.writeFileSync(path.join(portDir,'reports/CHESTS_GENERATED_NOTES.md'),`# Valores emitidos de GML\n\nGenerado por ${JSON.stringify('node nt3ds/tools/generate_chest_data.js')}.\n\n- Conteo base de cofres: ${maxMatch ? maxMatch[1] : 'TODO(source)'} (${popPath}:${line(pop,maxMatch?maxMatch.index:0)}).\n${lines.join('\n')}\n\nLos globales de armas/curce/raza/GenCont no se reducen a constantes; runtime debe dejar esas ramas como adaptación documentada.\n`);
console.log(`Generated ${records.length} chest/mimic profiles from GML.`);
