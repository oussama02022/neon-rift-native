#!/usr/bin/env python3
"""A3: verify app/src/main/cpp/game/Data.h numbers against js/core/config.js inside neon-rift.zip.
Usage: python3 tools/check_data.py [path/to/neon-rift.zip]   (needs node; exits 1 on any mismatch)
Checks: ENEMY_TYPES (r,hp,hpW,speed,spW,touchDmg,bulletDmg,unlock,val), WEAPONS, COMPANIONS, BASE."""
import json, re, subprocess, sys, tempfile, zipfile, os
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
zpath = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, 'neon-rift.zip')
h = open(os.path.join(root, 'app/src/main/cpp/game/Data.h'), encoding='utf-8').read()
cfg = zipfile.ZipFile(zpath).read('js/core/config.js').decode('utf-8')
JS = r"""const vm=require('vm'),fs=require('fs');const src=fs.readFileSync(process.argv[2],'utf8')+"\n;globalThis.__o={ENEMY_TYPES,WEAPONS,COMPANIONS,BASE};";
const ctx={console:{log(){}},window:{},document:{},navigator:{},localStorage:{getItem(){return null}}};ctx.globalThis=ctx;vm.createContext(ctx);vm.runInContext(src,ctx);
const o=ctx.__o;process.stdout.write(JSON.stringify({E:o.ENEMY_TYPES,W:o.WEAPONS.map(w=>({id:w.id,fireRate:w.fireRate,damage:w.damage,pellets:w.pellets,spread:w.spread,bulletSpeed:w.bulletSpeed,bulletLife:w.bulletLife,bulletRadius:w.bulletRadius,maxCharges:w.maxCharges,chargeTime:w.chargeTime})),C:o.COMPANIONS,B:o.BASE}))"""
with tempfile.TemporaryDirectory() as d:
    open(d + '/c.js', 'w', encoding='utf-8').write(cfg); open(d + '/r.js', 'w').write(JS)
    js = json.loads(subprocess.check_output(['node', d + '/r.js', d + '/c.js']))
bad = []
def chk(name, got, want):
    if abs(float(got) - float(want)) > 1e-4: bad.append(f'{name}: Data.h={got} config.js={want}')
def nums(s): return [float(x.replace('f', '')) for x in re.findall(r'-?\d*\.?\d+f?', s)]
def block(start):
    i = h.index(start); i = h.index('{', h.index('=', i)); d = 0
    for j in range(i, len(h)):
        d += h[j] == '{'; d -= h[j] == '}'
        if d == 0: return h[i:j + 1]
# enemies: order given by the enum
names = [n.lower() for n in re.findall(r'\b([A-Z][A-Z0-9]+)\b', re.sub(r'//[^\n]*', '', re.search(r'enum EnemyType \{(.*?)kEnemyTypeCount', h, re.S).group(1)))]
rows = re.findall(r'\{([^{}]*)\}', block('kEnemyDefs'))
for n, row in zip(names, rows):
    if n not in js['E']: continue  # story-only types live in storyConfig.js
    v = nums(re.sub(r'//.*', '', row)); e = js['E'][n]
    for k, idx, key in [('r', 0, 'r'), ('hp', 1, 'hp'), ('hpW', 2, 'hpW'), ('speed', 3, 'speed'), ('spW', 4, 'spW'), ('touch', 5, 'touchDmg'), ('bullet', 6, 'bulletDmg'), ('unlock', 7, 'unlock'), ('val', 12, 'val')]:  # idx 12: 'ranged' is a bool literal, not counted by nums()
        chk(f'enemy {n}.{k}', v[idx], e[key])
# weapons
rows = re.findall(r'\{"(\w+)",([^{}]*)\}', block('kWeapons'))
for (wid, rest), w in zip(rows, js['W']):
    v = nums(rest)
    assert wid == w['id'], (wid, w['id'])
    for k, idx, key in [('interval', 0, 'fireRate'), ('damage', 1, 'damage'), ('speed', 2, 'bulletSpeed'), ('life', 3, 'bulletLife'), ('radius', 4, 'bulletRadius'), ('pellets', 5, 'pellets'), ('charges', 6, 'maxCharges'), ('chargeTime', 7, 'chargeTime'), ('spread', 8, 'spread')]:
        chk(f'weapon {wid}.{k}', v[idx], w.get(key) or 0)
# companions (damage, interval, range, orbit, hp)
rows = re.findall(r'\{"(\w+)",([^{}]*)\}', block('kCompanions'))
for (cid, rest), c in zip(rows, js['C']):
    v = nums(rest); s = c['stats']; assert cid == c['id'], (cid, c['id'])
    for k, idx, key in [('damage', 0, 'damage'), ('interval', 1, 'fireRate'), ('range', 2, 'range'), ('orbit', 3, 'orbitRadius'), ('hp', 4, 'hp')]:
        chk(f'companion {cid}.{k}', v[idx], s.get(key) or 0)
# base stats
b = js['B']
for cname, key in [('HP', 'HP'), ('HP_STEP', 'HP_STEP'), ('SPEED', 'SPEED'), ('DMG', 'DMG'), ('RATE_BASE_SPS', 'RATE_BASE_SPS'), ('RATE_SPS_STEP', 'RATE_SPS_STEP'), ('RATE_MIN', 'RATE_MIN'), ('MAGNET', 'MAGNET'), ('MAGNET_STEP', 'MAGNET_STEP'), ('DMG_STEP', 'DMG_STEP'), ('SPEED_STEP', 'SPEED_STEP'), ('CRIT', 'CRIT'), ('CRIT_STEP', 'CRIT_STEP')]:
    m = re.search(r'\b' + cname + r' = ([\d.]+)f?', h)
    if m and key in b: chk('BASE.' + cname, m.group(1), b[key])
print('\n'.join(bad) if bad else f'OK: {len(rows)} companions, {len(js["W"])} weapons, enemy types and BASE match config.js')
sys.exit(1 if bad else 0)
