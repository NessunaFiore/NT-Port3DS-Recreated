#!/usr/bin/env node
'use strict';

/* Inventory enemy objects and non-boss spawn candidates directly from GML. */
const fs = require('fs');
const path = require('path');
const portDir = path.resolve(__dirname, '..');
const repo = path.resolve(portDir, '..', 'nt-recreated-public');
const objectsDir = path.join(repo, 'objects');
const sourcePath = 'scripts/scrPopEnemies/scrPopEnemies.gml';
const source = fs.readFileSync(path.join(repo, sourcePath), 'utf8');
const lineAt = (text, index) => text.slice(0, index).split(/\r?\n/).length;
const yyFiles = fs.readdirSync(objectsDir)
  .map(name => path.join(objectsDir, name, `${name}.yy`))
  .filter(file => fs.existsSync(file));
const objects = new Map();

for (const file of yyFiles) {
  const text = fs.readFileSync(file, 'utf8');
  const nameMatch = /"%Name"\s*:\s*"([^"]+)"/.exec(text) || /"name"\s*:\s*"([^"]+)"/.exec(text);
  if (!nameMatch) continue;
  const parentMatch = /"parentObjectId"\s*:\s*\{\s*"name"\s*:\s*"([^"]+)"/.exec(text);
  objects.set(nameMatch[1], {
    name: nameMatch[1],
    parent: parentMatch ? parentMatch[1] : null,
    file: path.relative(repo, file).replaceAll('\\', '/'),
    line: lineAt(text, nameMatch.index)
  });
}

function ancestry(name) {
  const chain = [];
  const seen = new Set();
  while (name && !seen.has(name)) {
    seen.add(name);
    chain.push(name);
    name = objects.get(name)?.parent || null;
  }
  return chain;
}
function isEnemy(name) { return ancestry(name).includes('enemy'); }
function isBoss(name) { return ancestry(name).includes('bossenemy'); }

const caseMatches = [...source.matchAll(/case\s+(area_[A-Za-z0-9_]+)\s*:/g)];
const areas = [];
for (let i = 0; i < caseMatches.length; ++i) {
  const start = caseMatches[i].index;
  const end = i + 1 < caseMatches.length ? caseMatches[i + 1].index : source.length;
  const body = source.slice(start, end);
  const names = new Map();
  for (const match of body.matchAll(/__spawn\(([^)]*)\)/g)) {
    const absolute = start + match.index;
    const ln = lineAt(source, absolute);
    for (const token of match[1].split(',').map(s => s.trim()).filter(Boolean)) {
      const current = names.get(token) || { lines: new Set(), weight: 0 };
      current.lines.add(ln);
      current.weight += 1;
      names.set(token, current);
    }
  }
  const enemyNames = [...names.keys()].filter(name => isEnemy(name) && !isBoss(name));
  areas.push({ name: caseMatches[i][1], names, enemyNames });
}

const allEnemyObjects = [...objects.keys()].filter(name => isEnemy(name) && !isBoss(name)).sort();
const bossObjects = [...objects.keys()].filter(isBoss).sort();
const out = [
  '# Inventario de enemigos no-jefe por zonas (generado desde GML)',
  '',
  `Fuente de spawns: \`${sourcePath}\`. Objetos y herencia: \`objects/<nombre>/<nombre>.yy\`.`,
  `Total objetos bajo \`enemy\` no derivados de \`bossenemy\`: ${allEnemyObjects.length}.`,
  '',
  '> Este documento es un inventario, no un port. Todos los perfiles siguen pendientes hasta revisar todos sus eventos y validar su implementación/tests. La tabla refleja los nombres en las listas estáticas de `__spawn`; spawns dinámicos y reglas por condiciones requieren revisión específica.',
  '',
  '## Spawn candidates estáticos por área',
  '',
  '| Área GML | Enemigos no-jefe citados en `__spawn` | Referencia |',
  '|---|---|---|'
];
for (const area of areas) {
  const names = area.enemyNames.map(name => {
    const rows = area.names.get(name);
    return `${name} (peso-lista ${rows.weight})`;
  }).join(', ') || 'ninguno detectado';
  const allLines = [...area.names.values()].flatMap(v => [...v.lines]);
  const refs = allLines.length ? `${sourcePath}:${Math.min(...allLines)}…${Math.max(...allLines)}` : sourcePath;
  out.push(`| ${area.name} | ${names} | ${refs} |`);
}
out.push('', '## Objetos enemigos heredados (no-jefes)', '', '| Objeto | Cadena de padres | Estado |', '|---|---|---|');
for (const name of allEnemyObjects) out.push(`| ${name} | ${ancestry(name).join(' → ')} | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |`);
out.push('', '## Exclusión de jefes', '', `Objetos que derivan de \`bossenemy\` y quedan fuera de este alcance (${bossObjects.length}): ${bossObjects.join(', ') || 'ninguno detectado'}.`, '', '## Límites del inventario', '', '- La clasificación deriva de `parentObjectId`; una entidad que no herede de `enemy` pero se comporte como enemigo necesita inspección manual.', '- Los nombres listados en `__spawn` no implican frecuencia por sala: arrays son alternativas/ponderaciones; las condiciones, repeticiones y subáreas deben leerse en contexto.', '- Los hijos creados en Create/Alarm/Destroy (por ejemplo, variantes o enemigos invocados) requieren ampliar la tabla desde esos eventos.', '- No se generan estadísticas de juego inventadas; cualquier dato que no pueda extraerse queda fuera y se documenta como TODO(source).', '', 'Generado por `tools/inventory_world_enemies.js`.');
const dest = path.resolve(__dirname, '../WORLD_ENEMY_INVENTORY.md');
fs.writeFileSync(dest, `${out.join('\n')}\n`, 'utf8');
console.log(`Inventory generated: ${allEnemyObjects.length} non-boss descendants of enemy, ${areas.length} area cases, ${bossObjects.length} boss descendants excluded.`);
