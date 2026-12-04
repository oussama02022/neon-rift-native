#!/usr/bin/env node
/* A3: verifies the boss tables of game/Bosses.cpp (kBossDefs, kEndlessOrder) against the original
 * BOSSES (js/core/config.js) and ENDLESS_BOSS_ORDER (js/entities/boss.js).
 *   node tools/check_bosses.js [path/to/config.js] [path/to/Bosses.cpp]
 * Default config path: $NEON_CONFIG, else neon-rift/js/core/config.js (entities/boss.js and core/storyConfig.js are looked up next to it).
 * Also checks the 20 chapter bosses of StoryBosses.cpp (kStoryBosses, next to Bosses.cpp) against STORY_BOSSES in js/core/storyConfig.js.
 * Or simply:  bash tools/check_bosses.sh   (reads the original files from neon-rift.zip). Exit code 1 on any mismatch. */
'use strict';
const fs = require('fs'), vm = require('vm'), path = require('path');
const cfgPath = process.argv[2] || process.env.NEON_CONFIG || 'neon-rift/js/core/config.js';
const srcPath = process.argv[3] || path.join(__dirname, '..', 'app/src/main/cpp/game/Bosses.cpp');
if (!fs.existsSync(cfgPath)) { console.error('config.js not found: ' + cfgPath); process.exit(2); }

const ctx = vm.createContext({ window: {}, document: {}, console: { log() {}, warn() {}, error() {} }, localStorage: { getItem() { return null; } }, navigator: {} });
vm.runInContext(fs.readFileSync(cfgPath, 'utf8'), ctx);
const C = vm.runInContext('({BOSSES})', ctx);
// ENDLESS_BOSS_ORDER lives in js/entities/boss.js (next to config.js's js/ tree), not in config.js
const bossJs = fs.readFileSync(path.join(path.dirname(cfgPath), '..', 'entities/boss.js'), 'utf8');
C.ENDLESS_BOSS_ORDER = JSON.parse(/const ENDLESS_BOSS_ORDER = (\[[^\]]*\])/.exec(bossJs)[1]);
const S = fs.readFileSync(srcPath, 'utf8').replace(/\/\/[^\n]*/g, '');

let bad = 0, checked = 0;
function chk(what, nat, js) { checked++; if (nat !== js) { bad++; console.log(`MISMATCH ${what}: native=${nat} original=${js}`); } }
function body(re) {  // text of the {...} that follows the first match of `re`
  const m = re.exec(S); if (!m) throw new Error('not found in Bosses.cpp: ' + re);
  const open = S.indexOf('{', m.index + m[0].length); let d = 0;
  for (let i = open; i < S.length; i++) { if (S[i] === '{') d++; else if (S[i] === '}' && --d === 0) return S.slice(open + 1, i); }
  throw new Error('unbalanced braces');
}

// kBossDefs rows: {P_<PATTERN>, speed, bulletDmg}; the P_ name is the original pattern id upper-cased
const rows = [...body(/kBossDefs\[20\]\s*=\s*/).matchAll(/\{\s*P_([A-Z0-9_]+)\s*,\s*([0-9.]+)f?\s*,\s*([0-9.]+)f?\s*\}/g)];
chk('boss count (native)', rows.length, C.BOSSES.length);
rows.forEach((m, i) => {
  const b = C.BOSSES[i];
  chk(`boss[${i}].pattern`, m[1].toLowerCase(), b.pattern);
  chk(`boss[${i}].speed`, parseFloat(m[2]), b.speed);
  chk(`boss[${i}].bulletDmg`, parseFloat(m[3]), b.bulletDmg);
  chk(`boss[${i}].touchDmg (native uses 7 for all)`, 7, b.touchDmg || 7);
});
const order = body(/kEndlessOrder\[20\]\s*=\s*/).split(',').map((t) => parseInt(t, 10)).filter((n) => !Number.isNaN(n));
chk('endless order length', order.length, C.ENDLESS_BOSS_ORDER.length);
order.forEach((v, i) => chk(`endlessOrder[${i}]`, v, C.ENDLESS_BOSS_ORDER[i]));

// ---- story chapter bosses: StoryBosses.cpp kStoryBosses vs STORY_BOSSES (js/core/storyConfig.js) ----
{
  const storyCpp = path.join(path.dirname(srcPath), 'StoryBosses.cpp');
  const storyJs = path.join(path.dirname(cfgPath), 'storyConfig.js');
  if (fs.existsSync(storyCpp) && fs.existsSync(storyJs)) {
    vm.runInContext(fs.readFileSync(storyJs, 'utf8'), ctx);
    const SB = vm.runInContext('STORY_BOSSES', ctx);
    const T = fs.readFileSync(storyCpp, 'utf8').replace(/\/\/[^\n]*/g, '');
    const m = /kStoryBosses\[20\]\s*=\s*\{([\s\S]*?)\};/.exec(T);
    if (!m) throw new Error('kStoryBosses not found in StoryBosses.cpp');
    const re = /\{\s*"([a-z0-9_]+)"\s*,\s*0x([0-9a-fA-F]{6})\s*,\s*"([a-z0-9_]+)"\s*,\s*P_([A-Z0-9_]+)\s*,\s*([0-9.]+)f?\s*,\s*([0-9.]+)f?\s*,\s*([0-9.]+)f?\s*\}/g;
    const R = [...m[1].matchAll(re)];
    chk('story boss count (native)', R.length, SB.length);
    R.forEach((r, i) => {
      const b = SB[i];
      chk(`story boss[${i}].id`, r[1], b.id);
      chk(`story boss[${i}].color`, '#' + r[2].toLowerCase(), b.color.toLowerCase());
      chk(`story boss[${i}].shape`, r[3], b.shape);
      chk(`story boss[${i}].pattern`, r[4].toLowerCase(), b.pattern);
      chk(`story boss[${i}].hpMult`, parseFloat(r[5]), b.hpMult);
      chk(`story boss[${i}].speed`, parseFloat(r[6]), b.speed);
      chk(`story boss[${i}].bulletDmg`, parseFloat(r[7]), b.bulletDmg);
    });
  }
}
console.log(`${checked} boss values checked, ${bad} mismatch(es)`);
process.exit(bad ? 1 : 0);
