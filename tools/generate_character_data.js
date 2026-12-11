#!/usr/bin/env node
'use strict';

/* Extract playable characters (Race 1..12) from scripts/scrRaces/scrRaces.gml. */
const fs = require('fs');
const path = require('path');
const portDir = path.resolve(__dirname, '..');
const repo = path.resolve(portDir, '..', 'nt-recreated-public');
const out = path.join(portDir, 'data');
const read = p => fs.readFileSync(path.join(repo, p), 'utf8');
const cstr = s => JSON.stringify(String(s));
const line = (text, idx) => text.slice(0, idx).split(/\r?\n/).length;

const racesPath = 'scripts/scrRaces/scrRaces.gml';
const src = read(racesPath);

function extractSwitchMap(fnName) {
  const fnMatch = new RegExp(`function\\s+${fnName}\\s*\\([^)]*\\)\\s*\\{([\\s\\S]*?)\\n\\}`).exec(src);
  if (!fnMatch) throw new Error(`TODO(source): missing ${fnName} in ${racesPath}`);
  const body = fnMatch[1];
  const baseOffset = fnMatch.index + fnMatch[0].indexOf(body);
  const map = {};
  for (const m of body.matchAll(/case\s+Race\.([A-Za-z0-9_]+)\s*:\s*return\s+"([^"]*)"/g)) {
    map[m[1]] = { value: m[2], line: line(src, baseOffset + m.index) };
  }
  return map;
}

const cleanGmlText = s => s.replace(/@[a-zA-Z0-9]/g, '').replace(/#/g, ' / ').replace(/\s+/g, ' ').trim();

const names = extractSwitchMap('scrRaceGetName');
const passives = extractSwitchMap('scrRaceGetPassiveSkillDescription');
const actives = extractSwitchMap('scrRaceGetActiveSkillDescription');

const CORE_RACES = [
  [1, 'Fish'], [2, 'Crystal'], [3, 'Eyes'], [4, 'Melting'],
  [5, 'Plant'], [6, 'Venuz'], [7, 'Steroids'], [8, 'Robot'],
  [9, 'Chicken'], [10, 'Rebel'], [11, 'Horror'], [12, 'Rogue']
];

const rows = CORE_RACES.map(([id, key]) => {
  const name = names[key];
  const passive = passives[key];
  const active = actives[key];
  if (!name || !passive || !active)
    throw new Error(`TODO(source): missing scrRaces data for ${key}`);
  const deadYy = `sprites/sprMutant${id}Dead/sprMutant${id}Dead.yy`;
  let deadFrames = 3;
  if (fs.existsSync(path.join(repo, deadYy))) {
    const t = read(deadYy);
    const fm = /"frames"\s*:\s*\[([\s\S]*?)\]\s*,\s*"gridX"/.exec(t);
    if (fm) deadFrames = [...fm[1].matchAll(/"\$GMSpriteFrame"/g)].length;
  }
  return {
    id,
    key,
    name: name.value,
    passive: cleanGmlText(passive.value),
    active: cleanGmlText(active.value),
    portraitIndex: (id - 1) * 2, /* scr_race_get_skin_subimage(_race, SkinLetter.A) */
    deadFrames,
    deadTicks: Math.ceil(deadFrames / 0.4),
    sourceRef: `${racesPath}:${name.line},${passive.line},${active.line}`
  };
});

const header = `#ifndef NT_CHARACTER_DATA_H
#define NT_CHARACTER_DATA_H
#include <stddef.h>
#include <stdint.h>
typedef struct NtPlayableCharacter {
    uint8_t race_id;
    const char *key;
    const char *name;
    const char *passive_desc;
    const char *active_desc;
    uint16_t portrait_index;
    uint16_t dead_frames;
    uint16_t dead_ticks;
    const char *source_ref;
} NtPlayableCharacter;
extern const NtPlayableCharacter nt_playable_characters[];
extern const size_t nt_playable_character_count;
const NtPlayableCharacter *nt_playable_character_by_id(uint8_t race_id);
#endif
`;

const source = ['#include "nt_character_data.h"', 'const NtPlayableCharacter nt_playable_characters[] = {'];
for (const r of rows) {
  source.push(` {${r.id}u, ${cstr(r.key)}, ${cstr(r.name)}, ${cstr(r.passive)}, ${cstr(r.active)}, ${r.portraitIndex}u, ${r.deadFrames}u, ${r.deadTicks}u, ${cstr(r.sourceRef)}},`);
}
source.push(
  '};',
  'const size_t nt_playable_character_count = sizeof(nt_playable_characters) / sizeof(nt_playable_characters[0]);',
  'const NtPlayableCharacter *nt_playable_character_by_id(uint8_t race_id) {',
  '    size_t i;',
  '    for (i = 0; i < nt_playable_character_count; ++i)',
  '        if (nt_playable_characters[i].race_id == race_id) return &nt_playable_characters[i];',
  '    return &nt_playable_characters[0];',
  '}',
  ''
);

fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, 'nt_character_data.h'), header);
fs.writeFileSync(path.join(out, 'nt_character_data.c'), source.join('\n'));
console.log(`Generated ${rows.length} playable character records from GML.`);
