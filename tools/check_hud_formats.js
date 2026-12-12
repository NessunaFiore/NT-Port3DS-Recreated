#!/usr/bin/env node
/* Static guard for printf-family calls: format strings must be literal and arity exact.
 * The ARM build's -Wformat=2 performs the compiler's full promoted-type check. */
'use strict';
const fs = require('fs');
const path = require('path');

const root = path.resolve(__dirname, '..');
const sourceRoots = [path.join(root, 'source')];
const files = [];
function walk(dir) {
  for (const item of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, item.name);
    if (item.isDirectory()) walk(full);
    else if (item.name.endsWith('.c')) files.push(full);
  }
}
sourceRoots.forEach(walk);

function splitArgs(text) {
  const args = []; let start = 0, depth = 0, quote = '', escaped = false;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (quote) {
      if (escaped) escaped = false;
      else if (c === '\\') escaped = true;
      else if (c === quote) quote = '';
    } else if (c === '"' || c === "'") quote = c;
    else if (c === '(' || c === '[' || c === '{') depth++;
    else if (c === ')' || c === ']' || c === '}') depth--;
    else if (c === ',' && depth === 0) { args.push(text.slice(start, i).trim()); start = i + 1; }
  }
  args.push(text.slice(start).trim());
  return args;
}
function extractLiteral(arg) {
  const parts = [...arg.matchAll(/"(?:\\.|[^"\\])*"/g)];
  if (!parts.length || arg.replace(/"(?:\\.|[^"\\])*"/g, '').trim()) return null;
  return parts.map(m => JSON.parse(m[0])).join('');
}
function conversions(format) {
  const out = [];
  for (let i = 0; i < format.length; i++) {
    if (format[i] !== '%') continue;
    if (format[i + 1] === '%') { i++; continue; }
    let j = i + 1;
    while (j < format.length && "#0- +'I".includes(format[j])) j++;
    while (/[0-9.*]/.test(format[j] || '')) j++;
    while (/[hljztL]/.test(format[j] || '')) j++;
    if (j >= format.length || !/[diuoxXfFeEgGaAcspn]/.test(format[j]))
      throw new Error(`invalid conversion near ${format.slice(i)}`);
    out.push(format[j]); i = j;
  }
  return out;
}
let callCount = 0, errors = 0;
for (const file of files) {
  const source = fs.readFileSync(file, 'utf8');
  const re = /\b(snprintf|fprintf)\s*\(/g;
  let match;
  while ((match = re.exec(source))) {
    const open = source.indexOf('(', match.index), start = open + 1;
    let depth = 1, quote = '', escaped = false, end = start;
    for (; end < source.length && depth; end++) {
      const c = source[end];
      if (quote) {
        if (escaped) escaped = false;
        else if (c === '\\') escaped = true;
        else if (c === quote) quote = '';
      } else if (c === '"' || c === "'") quote = c;
      else if (c === '(') depth++;
      else if (c === ')') depth--;
    }
    const args = splitArgs(source.slice(start, end - 1));
    const formatIndex = match[1] === 'snprintf' ? 2 : 1;
    const fmt = args[formatIndex] && extractLiteral(args[formatIndex]);
    const line = source.slice(0, match.index).split('\n').length;
    /* LINE is a local variadic macro whose call sites supply literal formats. */
    if (match[1] === 'snprintf' && args[formatIndex] === 'fmt' &&
        source.slice(Math.max(0, match.index - 180), match.index).includes('#define LINE('))
      continue;
    callCount++;
    if (fmt === null || fmt === undefined) {
      console.error(`${path.relative(root, file)}:${line}: ${match[1]} format must be a literal`);
      errors++; continue;
    }
    let specs;
    try { specs = conversions(fmt); }
    catch (err) { console.error(`${path.relative(root, file)}:${line}: ${err.message}`); errors++; continue; }
    const actual = args.length - formatIndex - 1;
    if (actual !== specs.length) {
      console.error(`${path.relative(root, file)}:${line}: ${match[1]} has ${actual} value args for ${specs.length} conversions`);
      errors++;
    }
  }
}
if (errors) process.exit(1);
console.log(`printf format check passed: ${callCount} calls; literal formats and argument counts match.`);
