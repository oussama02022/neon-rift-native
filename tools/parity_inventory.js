// Forward parity inventory: every `window.X =`/`window.X(` export of the original JS that is never mentioned in app/src, tests or docs.
// usage: node tools/parity_inventory.js <orig/js dir>
const fs = require('fs'), path = require('path');
const walk = (d, o = []) => { for (const f of fs.readdirSync(d, { withFileTypes: true })) { const p = path.join(d, f.name); f.isDirectory() ? walk(p, o) : o.push(p); } return o; };
const orig = walk(process.argv[2]).filter(f => f.endsWith('.js'));
const names = new Map();
for (const f of orig) {
  const src = fs.readFileSync(f, 'utf8'), rel = path.relative(process.argv[2], f);
  for (const m of src.matchAll(/window\.([A-Za-z_]\w*)\s*=/g)) if (!names.has(m[1])) names.set(m[1], rel);
}
const here = ['app/src', 'tests', 'docs', 'tools'].flatMap(d => fs.existsSync(d) ? walk(d) : []).filter(f => /\.(cpp|h|kt|md|js|txt)$/.test(f) && !f.endsWith('parity_inventory.js'));
const hay = here.map(f => fs.readFileSync(f, 'utf8')).join('\n');
const miss = [...names].filter(([n]) => !hay.includes(n));
const by = {}; for (const [n, f] of miss) (by[f] ||= []).push(n);
for (const f of Object.keys(by).sort()) console.log(f + ': ' + by[f].join(', '));
console.log(`\n${miss.length} of ${names.size} exports not mentioned`);
