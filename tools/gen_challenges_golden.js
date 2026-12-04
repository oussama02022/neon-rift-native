// Regenerates tests/data/challenges_golden.txt from the ORIGINAL js/core/challenges.js:  node tools/gen_challenges_golden.js <path-to-original>/js/core/challenges.js
const fs = require('fs'), vm = require('vm');
const src = fs.readFileSync(process.argv[2], 'utf8');
const state = { dailyChallenges: {}, playerUUID: 'x' };
const ctx = { window: {}, state, console: { log() {} }, Math, Object, Set, Array, Number, String };
vm.createContext(ctx);
vm.runInContext(src + '\n;this.G=generateDailyChallenges;this.setSeed=(s)=>{getTodayChallengeSeed=()=>s;};this.hash=hashString;', ctx);
const num = (v) => String(Number(Number(v).toPrecision(10)));
const dump = (c) => [c.id, c.typeId, c.secondaryTypeId || '', c.isDouble ? 1 : 0, c.difficulty, c.reward, c.modifier ? c.modifier.id : '',
  (Array.isArray(c.goal) ? c.goal : [c.goal]).map(g => g.type + ':' + num(g.value) + ',').join(''),
  Object.keys(c.params).filter(k => typeof c.params[k] !== 'object').sort().map(k => k + '=' + num(c.params[k] === true ? 1 : c.params[k]) + ',').join(''),
  (c.params.enemyTypes || []).map(e => e + ',').join(''), (c.params.bossIndices || []).map(e => e + ',').join('')].join('|');
const out = [];
const uuids = ['default_player', 'a1b2c3d4-0000-4000-8000-123456789abc', 'zz'];
for (const u of uuids) out.push('hash ' + u + ' ' + ctx.hash(u));
let seeds = [];
for (let i = 0; i < 150; i++) seeds.push(20261204 * 1000000 + (i * 7919) % 1000000 + i * 1000000);
for (const mode of [0, 1]) {            // 0: fresh lastValues each time, 1: carried across consecutive "days"
  state.dailyChallenges = { lastValues: {} };
  for (const s of seeds) {
    if (!mode) state.dailyChallenges = { lastValues: {} };
    ctx.setSeed(s);
    const r = ctx.G();
    out.push('seed ' + mode + ' ' + s);
    r.forEach(c => out.push(dump(c)));
  }
}
fs.writeFileSync('tests/data/challenges_golden.txt', out.join('\n') + '\n');
