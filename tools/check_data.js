#!/usr/bin/env node
/* A3: verifies game/Data.h against the original game data (js/core/config.js, storyConfig.js, expansion.js, waveEvents.js).
 *   node tools/check_data.js [path/to/config.js] [path/to/Data.h]
 * Default config path: $NEON_CONFIG, else neon-rift/js/core/config.js (or use tools/check_data.sh, which reads it from neon-rift.zip).
 * Exit code 1 on any new mismatch. Mismatches are findings: record them in docs/CONVERSION_PLAN.md section 9, do not "fix" the original.
 * Checked: 12 secondary weapons, 12 companions (incl. interval), the 18 endless enemy types, 10 story enemies, 6 expansion enemies, story chapter rosters,
 * player base stats and caps, 31 upgrades (matched by id; native order differs on purpose), rarity multipliers, 6 wave events, relics (by id), 12 evolutions,
 * 20 bosses (pattern, speed, bulletDmg, touchDmg and the endless boss order; read from Bosses.cpp next to Data.h, order from entities/boss.js).
 * storyConfig.js, expansion.js and waveEvents.js are looked up relative to config.js (the original js/ layout).
 * Not checked yet: boss HP scaling and per-boss special attacks. Reviewed deviations are listed in KNOWN below. */
'use strict';
const fs = require('fs'), vm = require('vm'), path = require('path');
const cfgPath = process.argv[2] || process.env.NEON_CONFIG || 'neon-rift/js/core/config.js';
const hdrPath = process.argv[3] || path.join(__dirname, '..', 'app/src/main/cpp/game/Data.h');
if (!fs.existsSync(cfgPath)) { console.error('config.js not found: ' + cfgPath + ' (unzip neon-rift.zip, or pass the path)'); process.exit(2); }

const ctx = vm.createContext({ window: {}, document: {}, console: { log() {}, warn() {}, error() {} }, localStorage: { getItem() { return null; } }, navigator: {} });
vm.runInContext(fs.readFileSync(cfgPath, 'utf8'), ctx);
const C = vm.runInContext('({ENEMY_TYPES,RANGED_TYPES,WEAPONS,COMPANIONS,BASE,UPGRADES,RARITY,RELICS,WEAPON_EVOLUTIONS,BOSSES})', ctx);
// waveEvents.js sits next to config.js's tree (js/systems); the wave-event check is skipped if it is not found.
let WAVES = null;
try { vm.runInContext(fs.readFileSync(path.join(path.dirname(cfgPath), '..', 'systems/waveEvents.js'), 'utf8'), ctx); WAVES = vm.runInContext('({events: WAVE_EVENTS, colors: WE_COLORS})', ctx); } catch (e) { /* optional */ }
// The running original swaps RELICS for rebalance.js NEW_RELICS (main.js rebalanceAll).
{ const t = fs.readFileSync(path.join(path.dirname(cfgPath), '..', 'systems/rebalance.js'), 'utf8');
  C.RELICS = vm.runInContext(t.slice(t.indexOf('const NEW_RELICS'), t.indexOf('function rebalanceRelics')) + ';NEW_RELICS', ctx); }
const H = fs.readFileSync(hdrPath, 'utf8').replace(/\/\/[^\n]*/g, '');

let bad = 0, checked = 0;
const COLOR_EPS = 0.07;  // native colours are hand-rounded floats; larger gaps are real colour differences
const eq = (a, b, eps = 1e-4) => Math.abs(a - b) <= eps;
// Known, reviewed deviations (documented in docs/CONVERSION_PLAN.md section 9). Anything else fails the run.
const KNOWN = [
];
let known = 0;
function fail(msg) { if (KNOWN.some((k) => msg.startsWith(k))) { known++; console.log('KNOWN    ' + msg); return; } bad++; console.log('MISMATCH ' + msg); }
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
    chk(`${id}.damage`, num(r[1]), s.damage); chk(`${id}.interval`, num(r[2]), s.fireRate); chk(`${id}.range`, num(r[3]), s.range); chk(`${id}.orbit`, num(r[4]), s.orbitRadius); chk(`${id}.hp`, num(r[5]), s.hp);
    const [cr, cg, cb] = hex(c.color);
    chk(`${id}.cr`, num(r[7]), cr, COLOR_EPS); chk(`${id}.cg`, num(r[8]), cg, COLOR_EPS); chk(`${id}.cb`, num(r[9]), cb, COLOR_EPS);
  });
}
// ---- enemies (the 18 endless types; story-only and expansion types are checked below) ----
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
  const RVB = vm.runInNewContext('(' + /RARITY_VALUE_BONUS = (\{[^}]*\})/.exec(fs.readFileSync(path.join(path.dirname(cfgPath), '..', 'ui/levelup.js'), 'utf8'))[1] + ')');
  const rm = /kRarityMult\[4\]\s*=\s*\{([^}]*)\}/.exec(H)[1].split(',').map(num);
  ['common', 'rare', 'epic', 'legendary'].forEach((k, i) => chk('rarity mult ' + k, rm[i], 1 + RVB[k]));
}
// ---- story enemies, chapter rosters (storyConfig.js) and expansion enemies (expansion.js) ----  (from A4, aa0f7b4)
{
  const jsDir = path.join(path.dirname(cfgPath), '..');
  vm.runInContext(fs.readFileSync(path.join(jsDir, 'core/storyConfig.js'), 'utf8'), ctx);
  const S = vm.runInContext('({STORY_ENEMY_TYPES,STORY_CHAPTERS})', ctx);
  const names = H.slice(after(/enum EnemyType\s*\{/)).split('}')[0].split(',').map((t) => t.trim()).filter(Boolean);
  const R = rows(braceBody(after(/kEnemyDefs\[kEnemyTypeCount\]\s*=\s*/)));
  const stats = (k, r, e) => {
    [['r', 0, e.r], ['hp', 1, e.hp], ['hpW', 2, e.hpW], ['speed', 3, e.speed], ['spW', 4, e.spW], ['touch', 5, e.touchDmg], ['bullet', 6, e.bulletDmg], ['val', 13, e.val]]
      .forEach(([n, i, v]) => chk(`${k}.${n}`, num(r[i]), v));
    hex(e.color).forEach((v, i) => chk(`${k}.color[${i}]`, num(r[9 + i]), v, COLOR_EPS));
  };
  const keys = Object.keys(S.STORY_ENEMY_TYPES);
  chk('story enemy count', names.length - 1 - 18 - 6, keys.length);
  keys.forEach((k) => {
    const idx = names.findIndex((n) => n.toLowerCase() === k);
    if (idx < 0) { fail(`story enemy ${k}: missing from enum EnemyType`); return; }
    stats(k, R[idx], S.STORY_ENEMY_TYPES[k]);
  });
  const chapters = rows(braceBody(after(/kChapterEnemies\[20\]\s*=\s*/)));
  chk('chapter count', chapters.length, S.STORY_CHAPTERS.length);
  S.STORY_CHAPTERS.forEach((c, i) => chk(`chapter ${i + 1} roster`, (chapters[i] || []).join(',').toLowerCase(), c.enemies.join(',')));

  const src = fs.readFileSync(path.join(jsDir, 'systems/expansion.js'), 'utf8');
  const lit = /var NEW_EN = (\{[\s\S]*?\n {2}\});/.exec(src)[1];
  const X = vm.runInContext('(' + lit + ')', ctx);
  const ranged = /\[([^\]]*)\]\.forEach\(function \(k\) \{ RANGED_TYPES\.push/.exec(src)[1];
  chk('expansion enemy count', 6, Object.keys(X).length);
  Object.keys(X).forEach((k) => {
    const idx = names.findIndex((n) => n.toLowerCase() === k);
    if (idx < 0) { fail(`expansion enemy ${k}: missing from enum EnemyType`); return; }
    const r = R[idx];
    stats(k, r, X[k]);
    chk(`${k}.unlock`, num(r[7]), X[k].unlock);
    chk(`${k}.ranged`, num(r[12]), ranged.includes(`'${k}'`) ? 1 : 0);
  });
}
// ---- wave events (waveEvents.js) ----
if (WAVES) {
  const R = rows(braceBody(after(/kWaveEvents\[kWaveEventCount\]\s*=\s*/)));
  chk('wave event count', R.length, WAVES.events.length);
  R.forEach((r, i) => {
    const e = WAVES.events[i], id = r[0].replace(/"/g, '');
    chk(`event[${i}] id`, id, e.id); chk(`${id}.count`, num(r[1]), e.count);
    chk(`${id}.hp`, num(r[2]), e.mods.hp); chk(`${id}.speed`, num(r[3]), e.mods.speed); chk(`${id}.dmg`, num(r[4]), e.mods.dmg);
    chk(`${id}.val`, num(r[5]), e.mods.val); chk(`${id}.gap`, num(r[6]), e.mods.gap); chk(`${id}.ring`, num(r[7]), e.ring || 0); chk(`${id}.supply`, num(r[8]), e.supply ? 1 : 0);
    const [cr, cg, cb] = hex(WAVES.colors[id]);
    chk(`${id}.cr`, num(r[9]), cr, COLOR_EPS); chk(`${id}.cg`, num(r[10]), cg, COLOR_EPS); chk(`${id}.cb`, num(r[11]), cb, COLOR_EPS);
  });
}
// ---- relics (matched by id; stat names mapped to the native RelicStat enum) and evolutions ----
{
  const stat = { shardBonus: 'RB_SHARD', maxHp: 'RB_MAXHP', chargeBonus: 'RB_CHARGE', crit: 'RB_CRIT', speedMul: 'RB_SPEED', damageReduction: 'RB_DR', maxChargesBonus: 'RB_MAXCHARGE',
    magnetMul: 'RB_MAGNET', xpBonus: 'RB_XP', critDmgBonus: 'RB_CRITDMG', regenPerSec: 'RB_REGEN', rateMul: 'RB_RATE', damageMul: 'RB_DAMAGE', explosiveChance: 'RB_EXPLOSIVE',
    freezeChance: 'RB_FREEZE', lifestealRounds: 'RB_LIFESTEAL', homingStrength: 'RB_HOMING', multishotBonus: 'RB_MULTI', pierceBonus: 'RB_PIERCE', nukeDamageMul: 'RB_NUKEDMG',
    nukeChargeRate: 'RB_NUKERATE', bulletSpeedMul: 'RB_BSPEED', damageReflect: 'RB_REFLECT', chainChance: 'RB_CHAIN', chainJumps: 'RB_CHAINJUMPS',
    instakillChance: 'RB_INSTAKILL', dodge: 'RB_DODGE' };
  const R = rows(braceBody(after(/kRelics\[kRelicCount\]\s*=\s*/)));
  const rar = ['common', 'rare', 'epic', 'legendary'];
  C.RELICS.forEach((rel) => {
    const r = R.find((x) => x[0].replace(/"/g, '') === rel.id);
    if (!r) { fail(`relic ${rel.id}: missing from native kRelics (original has ${C.RELICS.length}, native ${R.length})`); return; }
    chk(`${rel.id}.rarity`, num(r[1]), rar.indexOf(rel.rarity));
    const pairs = Object.entries(rel.bonus).filter(([k]) => stat[k]);
    pairs.forEach(([k, v], j) => {
      const nat = [[r[2], r[3]], [r[4], r[5]]][j];
      chk(`${rel.id}.stat${j + 1}`, nat ? nat[0] : '(none)', stat[k]); chk(`${rel.id}.${k}`, nat ? num(nat[1]) : 0, v);
    });
  });
  const E = rows(braceBody(after(/kEvos\[kEvoCount\]\s*=\s*/)));
  chk('evolution count', E.length, C.WEAPON_EVOLUTIONS.length);
  const wIds = rows(braceBody(after(/kWeapons\[kWeaponCount\]\s*=\s*/))).map((w) => w[0].replace(/"/g, ''));
  const rIds = R.map((x) => x[0].replace(/"/g, ''));
  E.forEach((e) => {
    const id = e[2].replace(/"/g, ''), o = C.WEAPON_EVOLUTIONS.find((x) => x.id === id);
    if (!o) { fail(`evolution ${id}: not in original`); return; }
    chk(`${id}.weapon`, wIds[num(e[0])], o.baseWeapon); chk(`${id}.relic`, rIds[num(e[1])], o.requiredRelic);
  });
}
// ---- bosses (Bosses.cpp kBossDefs / kEndlessOrder vs config.js BOSSES and boss.js ENDLESS_BOSS_ORDER) ----
{
  const bossPath = path.join(path.dirname(hdrPath), 'Bosses.cpp');
  if (!fs.existsSync(bossPath)) { fail('bosses: Bosses.cpp not found next to Data.h (' + bossPath + ')'); }
  else {
    const B = fs.readFileSync(bossPath, 'utf8').replace(/\/\/[^\n]*/g, '');
    const defsM = /kBossDefs\[20\]\s*=\s*\{([\s\S]*?)\};/.exec(B), ordM = /kEndlessOrder\[20\]\s*=\s*\{([^}]*)\}/.exec(B);
    if (!defsM || !ordM) { fail('bosses: kBossDefs/kEndlessOrder not found in Bosses.cpp'); }
    else {
      const R = rows(defsM[1]);
      chk('boss count', R.length, C.BOSSES.length);
      chk('boss touchDmg (native uses a constant 7)', /boss\.touchDmg\s*=\s*7\s*;/.test(B) ? 7 : -1, 7);
      R.forEach((r, i) => {
        const b = C.BOSSES[i]; if (!b) return;
        chk(`boss[${i}].pattern`, r[0].replace(/^P_/, '').toLowerCase(), b.pattern);
        chk(`boss[${i}].speed`, num(r[1]), b.speed); chk(`boss[${i}].bulletDmg`, num(r[2]), b.bulletDmg);
        chk(`boss[${i}].touchDmg is 7 in the original`, 7, b.touchDmg);
      });
      const bossJs = fs.readFileSync(path.join(path.dirname(cfgPath), '..', 'entities/boss.js'), 'utf8');
      const origOrder = /ENDLESS_BOSS_ORDER\s*=\s*\[([^\]]*)\]/.exec(bossJs)[1].split(',').map(num);
      const natOrder = ordM[1].split(',').map(num);
      chk('endless boss order length', natOrder.length, origOrder.length);
      origOrder.forEach((v, i) => chk(`endless boss order[${i}]`, natOrder[i], v));
    }
  }
}
console.log(`${checked} values checked, ${bad} mismatch(es), ${known} known deviation(s)`);
process.exit(bad ? 1 : 0);
