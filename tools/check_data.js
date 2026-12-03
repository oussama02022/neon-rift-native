#!/usr/bin/env node
/* A3: verifies game/Data.h against js/core/config.js (the original game data).
 *   node tools/check_data.js [path/to/config.js] [path/to/Data.h]
 * Default config path: $NEON_CONFIG, else neon-rift/js/core/config.js (or use tools/check_data.sh, which reads it from neon-rift.zip).
 * Exit code 1 on any mismatch. Mismatches are findings: record them in docs/CONVERSION_PLAN.md section 9, do not "fix" the original.
 * Checked: 12 secondary weapons, 12 companions, the 18 endless enemy types (matched by name), player base stats and caps,
 * 31 upgrades (matched by id; native order differs on purpose) and rarity multipliers.
 * Not checked yet: story-only enemies (storyConfig.js), bosses, relics, evolutions, wave events. */
'use strict';
const fs = require('fs'), vm = require('vm'), path = require('path');
const cfgPath = process.argv[2] || process.env.NEON_CONFIG || 'neon-rift/js/core/config.js';
const hdrPath = process.argv[3] || path.join(__dirname, '..', 'app/src/main/cpp/game/Data.h');
if (!fs.existsSync(cfgPath)) { console.error('config.js not found: ' + cfgPath + ' (unzip neon-rift.zip, or pass the path)'); process.exit(2); }

const ctx = vm.createContext({ window: {}, document: {}, console: { log() {}, warn() {}, error() {} }, localStorage: { getItem() { return null; } }, navigator: {} });
vm.runInContext(fs.readFileSync(cfgPath, 'utf8'), ctx);
const C = vm.runInContext('({ENEMY_TYPES,RANGED_TYPES,WEAPONS,COMPANIONS,BASE,UPGRADES,RARITY})', ctx);
const H = fs.readFileSync(hdrPath, 'utf8').replace(/\/\/[^\n]*/g, '');

let bad = 0, checked = 0;
const COLOR_EPS = 0.07;  // native colours are hand-rounded 0..1 floats; larger gaps are real colour differences
const eq = (a, b, eps = 1e-4) => Math.abs(a - b) <= eps;
function fail(msg) { bad++; console.log('MISMATCH ' + msg); }
function chk(what, nat, js, eps) { checked++; if (!(typeof js === 'number' ? eq(nat, js, eps) : nat === js)) fail(`${what}: native=${nat} original=${js}`); }

const num = (s) => { s = s.trim(); if (s === 'true') return 1; if (s === 'false') return 0; return parseFloat(s.replace(/f$/i, '')); };
function after(re) { const m = re.exec(H); if (!m) throw new Error('not found in Data.h: ' + re); return m.index + m[0].length; }
function braceBody(start) {  // text of the {...} that starts at/after `start`
  const open = H.indexOf('{', start); let d = 0;
  for (let i = open; i < H.length; i++) { if (H[i] === '{') d++; else if (H[i] === '}' && --d === 0) return H.slice(open + 1, i); }
  throw new Error('unbalanced braces');
}
function rows(body) {  // top-level {a, b, "c"} groups -> arrays of tokens
  const out = []; let d = 0, s = -1;
  for (let i = 0; i < body.length; i++) {
    if (body[i] === '{') { if (d++ === 0) s = i + 1; } else if (body[i] === '}' && --d === 0) out.push(body.slice(s, i).split(',').map((t) => t.trim()).filter((t) => t.length));
  }
  return out;
}
const hex = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16) / 255);

// ---- weapons ----
{
  const R = rows(braceBody(after(/kWeapons\[kWeaponCount\]\s*=\s*/)));
  chk('weapon count', R.length, C.WEAPONS.length);
  R.forEach((r, i) => {
    const w = C.WEAPONS[i], id = r[0].replace(/"/g, '');
    chk(`weapon[${i}] id`, id, w.id);
    chk(`${id}.interval`, num(r[1]), w.fireRate); chk(`${id}.damage`, num(r[2]), w.damage); chk(`${id}.speed`, num(r[3]), w.bulletSpeed);
    chk(`${id}.life`, num(r[4]), w.bulletLife); chk(`${id}.radius`, num(r[5]), w.bulletRadius); chk(`${id}.pellets`, num(r[6]), w.pellets);
    chk(`${id}.charges`, num(r[7]), w.maxCharges); chk(`${id}.chargeTime`, num(r[8]), w.chargeTime); chk(`${id}.spread`, num(r[9]), w.spread || 0);
  });
}
// ---- companions ----
{
  const R = rows(braceBody(after(/kCompanions\[kCompanionCount\]\s*=\s*/)));
  chk('companion count', R.length, C.COMPANIONS.length);
  R.forEach((r, i) => {
    const c = C.COMPANIONS[i], id = r[0].replace(/"/g, ''), s = c.stats;
    chk(`companion[${i}] id`, id, c.id);
    chk(`${id}.damage`, num(r[1]), s.damage); chk(`${id}.range`, num(r[3]), s.range); chk(`${id}.orbit`, num(r[4]), s.orbitRadius); chk(`${id}.hp`, num(r[5]), s.hp);
    const [cr, cg, cb] = hex(c.color);
    chk(`${id}.cr`, num(r[7]), cr, COLOR_EPS); chk(`${id}.cg`, num(r[8]), cg, COLOR_EPS); chk(`${id}.cb`, num(r[9]), cb, COLOR_EPS);
  });
}
// ---- enemies (the 18 endless types; story-only types live in storyConfig.js and are not checked here) ----
{
  const names = H.slice(after(/enum EnemyType\s*\{/)).split('}')[0].split(',').map((t) => t.trim()).filter(Boolean);
  const R = rows(braceBody(after(/kEnemyDefs\[kEnemyTypeCount\]\s*=\s*/)));
  const keys = Object.keys(C.ENEMY_TYPES);
  chk('base enemy count', keys.length, 18);
  keys.forEach((k) => {
    const e = C.ENEMY_TYPES[k], idx = names.findIndex((n) => n.toLowerCase() === k);
    if (idx < 0) { fail(`enemy ${k}: missing from enum EnemyType`); return; }
    const r = R[idx];
    chk(`${k}.r`, num(r[0]), e.r); chk(`${k}.hp`, num(r[1]), e.hp); chk(`${k}.hpW`, num(r[2]), e.hpW); chk(`${k}.speed`, num(r[3]), e.speed);
    chk(`${k}.spW`, num(r[4]), e.spW); chk(`${k}.touch`, num(r[5]), e.touchDmg); chk(`${k}.bullet`, num(r[6]), e.bulletDmg);
    chk(`${k}.unlock`, num(r[7]), e.unlock); chk(`${k}.val`, num(r[13]), e.val);
    const [cr, cg, cb] = hex(e.color);
    chk(`${k}.cr`, num(r[9]), cr, COLOR_EPS); chk(`${k}.cg`, num(r[10]), cg, COLOR_EPS); chk(`${k}.cb`, num(r[11]), cb, COLOR_EPS);
    chk(`${k}.ranged`, num(r[12]), C.RANGED_TYPES.includes(k) ? 1 : 0);
  });
}
// ---- player base stats ----
{
  const body = braceBody(after(/namespace base\s*/));
  const get = (n) => { const m = new RegExp('\\b' + n + '\\s*=\\s*([-0-9.]+f?)').exec(body); if (!m) throw new Error('base::' + n + ' missing'); return num(m[1]); };
  const B = C.BASE;
  [['HP', 'HP'], ['HP_STEP', 'HP_STEP'], ['SPEED', 'SPEED'], ['DMG', 'DMG'], ['RATE_BASE_SPS', 'RATE_BASE_SPS'], ['RATE_SPS_STEP', 'RATE_SPS_STEP'], ['RATE_MIN', 'RATE_MIN'],
   ['MAGNET', 'MAGNET'], ['MAGNET_STEP', 'MAGNET_STEP'], ['DMG_STEP', 'DMG_STEP'], ['SPEED_STEP', 'SPEED_STEP'], ['CRIT', 'CRIT'], ['CRIT_STEP', 'CRIT_STEP'],
   ['CRITDMG', 'CRITDMG'], ['CRITDMG_STEP', 'CRITDMG_STEP'], ['BULLET_SIZE_STEP', 'BULLET_SIZE_STEP'], ['BULLET_SIZE_DMG_BONUS', 'BULLET_SIZE_DMG_BONUS'],
   ['HP_CAP', 'HP_MAX'], ['DMG_MUL_CAP', 'DMG_MAX_MUL'], ['SPEED_MUL_CAP', 'SPEED_MAX_MUL'], ['MAGNET_MUL_CAP', 'MAGNET_MAX_MUL'], ['CRIT_CAP', 'CRIT_MAX'], ['CRITDMG_CAP', 'CRITDMG_MAX']]
    .forEach(([n, j]) => chk('base::' + n, get(n), B[j]));
}
// ---- upgrades: ids and max levels (native order differs from the original on purpose, so match by id) ----
{
  const R = rows(braceBody(after(/kUpgrades\[kUpgradeCount\]\s*=\s*/)));
  chk('upgrade count', R.length, C.UPGRADES.length);
  const alias = { nukerate: 'nuke_rate', nukeradius: 'nuke_range', nukedmg: 'nuke_power', nukecharges: 'nuke_multi', doublepick: 'double_pick' };
  R.forEach((r) => {
    const id = r[0].replace(/"/g, ''), u = C.UPGRADES.find((x) => x.id === (alias[id] || id));
    if (!u) { fail(`upgrade ${id}: not found in original UPGRADES`); return; }
    chk(`${id}.maxLevel`, num(r[1]), u.max); chk(`${id}.temp`, num(r[2]), u.kind === 'temp' ? 1 : 0);
  });
  const rm = /kRarityMult\[4\]\s*=\s*\{([^}]*)\}/.exec(H)[1].split(',').map(num);
  ['common', 'rare', 'epic', 'legendary'].forEach((k, i) => chk('rarity mult ' + k, rm[i], C.RARITY[k].mult));
}
console.log(`${checked} values checked, ${bad} mismatch(es)`);
process.exit(bad ? 1 : 0);
