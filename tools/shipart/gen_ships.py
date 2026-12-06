#!/usr/bin/env python3
"""Generates the 8 player-ship SVGs (nose +x, 384x384). Run: python3 gen_ships.py out_dir ; then node render.js a.svg a.png for each."""
import sys, os

def defs(p):
    return f'''<defs>
<radialGradient id="aura" cx="45%" cy="50%" r="50%"><stop offset="0" stop-color="{p['aura']}" stop-opacity=".55"/><stop offset=".55" stop-color="{p['aura']}" stop-opacity=".15"/><stop offset="1" stop-color="{p['aura']}" stop-opacity="0"/></radialGradient>
<linearGradient id="hull" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{p['h1']}"/><stop offset=".5" stop-color="{p['h2']}"/><stop offset="1" stop-color="{p['h3']}"/></linearGradient>
<linearGradient id="wing" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{p['w1']}"/><stop offset=".55" stop-color="{p['w2']}"/><stop offset="1" stop-color="{p['w3']}"/></linearGradient>
<linearGradient id="edge" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="{p['e1']}"/><stop offset="1" stop-color="{p['e2']}"/></linearGradient>
<linearGradient id="thrust" x1="1" y1="0" x2="0" y2="0"><stop offset="0" stop-color="{p['t1']}"/><stop offset=".3" stop-color="{p['t2']}"/><stop offset=".7" stop-color="{p['t3']}"/><stop offset="1" stop-color="{p['t3']}" stop-opacity="0"/></linearGradient>
<radialGradient id="canopy" cx="35%" cy="30%" r="80%"><stop offset="0" stop-color="{p['c1']}"/><stop offset=".4" stop-color="{p['c2']}"/><stop offset="1" stop-color="{p['c3']}"/></radialGradient>
<linearGradient id="metal" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#6a6e78"/><stop offset=".5" stop-color="#2a2c34"/><stop offset="1" stop-color="#0c0d12"/></linearGradient>
<filter id="b1" x="-20%" y="-20%" width="140%" height="140%"><feGaussianBlur stdDeviation="1.1"/></filter>
<filter id="b4" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="4"/></filter>
<filter id="b9" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="9"/></filter>
<filter id="shadow" x="-20%" y="-20%" width="140%" height="140%"><feDropShadow dx="2" dy="5" stdDeviation="4" flood-color="#000" flood-opacity=".55"/></filter>
</defs>'''

def mirror(inner):  # draws `inner` and its reflection across y = 192
    return f'{inner}<g transform="translate(0 384) scale(1 -1)">{inner}</g>'

def ship(p, wing, fus, fx_back='', fx_front='', fus_extra='', nozzles=None, canopy=None, wing_extra='', fin=''):
    nz = nozzles or '''<path d="M120 170 L94 168 L90 178 L96 186 L120 186 Z" fill="url(#metal)" stroke="%s" stroke-width="1.2"/><ellipse cx="92" cy="177" rx="3.4" ry="8" fill="%s"/>''' % (p['e2'], p['t1'])
    cp = canopy or '''<path d="M268 192 C256 182 236 178 214 181 C202 183 196 188 196 192 C196 196 202 201 214 203 C236 206 256 202 268 192 Z" fill="url(#canopy)" stroke="%s" stroke-width="1.4"/><path d="M258 188 C246 183 232 182 220 184" fill="none" stroke="#fff" stroke-width="2.2" opacity=".75" stroke-linecap="round"/>''' % p['e1']
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="384" height="384" viewBox="0 0 384 384">{defs(p)}
<ellipse cx="170" cy="192" rx="150" ry="120" fill="url(#aura)"/>
{fx_back}
<g filter="url(#shadow)">{mirror(wing)}</g>
{mirror(wing_extra)}
{fin}
<g filter="url(#shadow)">{fus}</g>
{fus_extra}
{mirror(nz).replace('translate(0 384) scale(1 -1)">', 'translate(0 384) scale(1 -1)">',1)}
{cp}
{fx_front}
</svg>'''

def thrust(p, len_=70, w=9):
    f = lambda y: f'<path d="M122 {y-w} C100 {y-w-3} {122-len_} {y-w+2} {122-len_-18} {y} C{122-len_} {y+w-2} 100 {y+w+3} 122 {y+w} Z" fill="url(#thrust)" filter="url(#b1)"/><path d="M122 {y-3} C100 {y-3} {110-len_/2} {y-1} {104-len_/2} {y} C{110-len_/2} {y+1} 100 {y+3} 122 {y+3} Z" fill="#fff" opacity=".9" filter="url(#b1)"/>'
    return f(177) + f(207)

ships = {}

# ---- default: cyan interceptor ----
p = dict(aura='#35e0ff', h1='#9aaec8', h2='#5b6f8c', h3='#27324a', w1='#7d92b0', w2='#3e5070', w3='#1a2438', e1='#bff6ff', e2='#1dd3ff', t1='#e8fbff', t2='#7ff0ff', t3='#1aa8e8', c1='#d8f6ff', c2='#2a86c8', c3='#0a2c4e')
wing = '''<path d="M236 180 C214 152 186 124 146 100 L108 96 C114 122 128 146 148 168 C130 172 116 178 106 188 L206 190 Z" fill="url(#wing)" stroke="#1dd3ff" stroke-width="1.5"/>
<path d="M236 180 C214 152 186 124 146 100" fill="none" stroke="url(#edge)" stroke-width="3" stroke-linecap="round"/><path d="M236 180 C214 152 186 124 146 100" fill="none" stroke="#35e8ff" stroke-width="9" opacity=".3" filter="url(#b4)"/>
<path d="M214 178 C192 156 168 136 140 122 M196 184 C176 168 156 154 134 146" fill="none" stroke="#12203a" stroke-width="1.3" opacity=".8"/>
<rect x="96" y="82" width="46" height="9" rx="4.5" fill="url(#metal)" stroke="#1dd3ff" stroke-width="1.2"/><circle cx="104" cy="86.5" r="2.6" fill="#ff4d6d"/><circle cx="136" cy="86.5" r="2" fill="#fff"/>'''
fus = '''<path d="M314 192 C292 183 268 177 240 173 C214 169 188 165 160 167 C134 169 114 175 106 183 L106 201 C114 209 134 215 160 217 C188 219 214 215 240 211 C268 207 292 201 314 192 Z" fill="url(#hull)" stroke="#4ad8ff" stroke-width="1.8"/>'''
extra = '''<path d="M298 192 C268 186 232 182 190 182 C160 182 134 186 114 190" fill="none" stroke="#1dd3ff" stroke-width="1.6" opacity=".85"/><path d="M296 183 C262 177 230 173 196 172 C168 171 142 173 118 179" fill="none" stroke="#fff" stroke-width="2" opacity=".4"/>
<path d="M236 174 L227 210 M202 170 L194 214 M170 168 L164 216" stroke="#0a1220" stroke-width="1.6" opacity=".8"/><circle cx="310" cy="192" r="3" fill="#fff"/>'''
ships['default'] = ship(p, wing, fus, fx_back=thrust(p, 52, 7), fus_extra=extra)

# ---- crimson: blood-red razor blades with serrated trailing edge ----
p = dict(aura='#ff3a4a', h1='#6a1022', h2='#2a0812', h3='#0c0206', w1='#c01a34', w2='#5a0c1c', w3='#14040a', e1='#ffe0a0', e2='#ff3a4a', t1='#fff0d0', t2='#ffb050', t3='#ff2a30', c1='#ffe0e0', c2='#e0203a', c3='#3a0410')
wing = '''<path d="M244 182 C216 148 180 112 128 78 L116 84 L132 96 L112 100 L132 112 L112 118 L136 130 L116 138 L146 152 C170 164 200 180 226 190 Z" fill="url(#wing)" stroke="#ff3a4a" stroke-width="1.5"/>
<path d="M244 182 C216 148 180 112 128 78" fill="none" stroke="url(#edge)" stroke-width="3" stroke-linecap="round"/><path d="M244 182 C216 148 180 112 128 78" fill="none" stroke="#ff4a5a" stroke-width="10" opacity=".35" filter="url(#b4)"/>
<path d="M228 176 C206 152 180 128 150 108 M212 184 C188 168 164 156 140 146" fill="none" stroke="#ff5060" stroke-width="1.3" opacity=".85"/>'''
fus = '''<path d="M326 192 C296 184 264 177 236 172 C206 167 176 164 150 167 C128 170 112 176 106 184 L106 200 C112 208 128 214 150 217 C176 220 206 217 236 212 C264 207 296 200 326 192 Z" fill="url(#hull)" stroke="#ff3a4a" stroke-width="1.8"/>'''
extra = '''<path d="M306 192 C270 186 230 181 190 181 C160 181 130 185 112 190" fill="none" stroke="#ff3a4a" stroke-width="1.6" opacity=".9"/><path d="M300 186 L262 182 L270 192 L262 202 L300 198" fill="#1a050a" stroke="#ff5060" stroke-width="1"/>
<path d="M232 172 L224 212 M196 168 L190 216" stroke="#000" stroke-width="1.8" opacity=".8"/><circle cx="320" cy="192" r="2.6" fill="#ffe0a0"/>'''
ships['crimson'] = ship(p, wing, fus, fx_back=thrust(p, 60, 8), fus_extra=extra)

# ---- frost: ice-shard wings, frozen mist, icicle nose ----
p = dict(aura='#8fd8ff', h1='#e8f6ff', h2='#9cc8ee', h3='#4a76a8', w1='#e8f6ff', w2='#8cc0ec', w3='#3a68a0', e1='#ffffff', e2='#a8e0ff', t1='#ffffff', t2='#b8ecff', t3='#58b8f0', c1='#ffffff', c2='#7ac8ff', c3='#1a4a80')
wing = '''<path d="M236 182 L196 128 L214 126 L170 76 L186 82 L132 40 L148 98 L118 78 L136 128 L100 122 L142 158 L120 166 L168 178 L120 192 L220 192 Z" fill="url(#wing)" stroke="#ffffff" stroke-width="1.4"/>
<path d="M236 182 L196 128 M214 126 L170 76 M186 82 L148 98 M136 128 L142 158 M170 178 L148 98" fill="none" stroke="#ffffff" stroke-width="1.1" opacity=".75"/>
<path d="M232 184 L170 76" fill="none" stroke="#a8e0ff" stroke-width="8" opacity=".25" filter="url(#b4)"/>
<path d="M196 150 L170 120 L180 150 Z M160 160 L136 140 L150 164 Z" fill="#ffffff" opacity=".55"/>'''
fus = '''<path d="M334 192 L282 178 C250 170 214 164 180 166 C146 168 120 174 106 184 L106 200 C120 210 146 216 180 218 C214 220 250 214 282 206 Z" fill="url(#hull)" stroke="#ffffff" stroke-width="1.8"/>'''
extra = '''<path d="M334 192 L250 192 L214 172 M250 192 L214 212 M290 186 L262 192 L290 198" fill="none" stroke="#ffffff" stroke-width="1.1" opacity=".8"/><path d="M180 166 L150 192 L180 218" fill="none" stroke="#4a76a8" stroke-width="1.3" opacity=".8"/>
<path d="M322 192 L296 187 L296 197 Z" fill="#ffffff"/>'''
mist = '<g filter="url(#b9)" opacity=".7"><ellipse cx="86" cy="150" rx="36" ry="12" fill="#e0f6ff"/><ellipse cx="80" cy="234" rx="36" ry="12" fill="#e0f6ff"/><ellipse cx="60" cy="192" rx="32" ry="9" fill="#bfe8ff"/></g>'
ships['frost'] = ship(p, wing, fus, fx_back=mist + thrust(p, 56, 7), fus_extra=extra)

# ---- emerald: armoured scarab cruiser with energy shield ----
p = dict(aura='#4dff9a', h1='#2f9a68', h2='#145a3a', h3='#06241a', w1='#2f9a68', w2='#145a3a', w3='#06241a', e1='#ffe9a0', e2='#e0b040', t1='#e8ffe0', t2='#8affb8', t3='#19c47e', c1='#e0fff0', c2='#19c47e', c3='#04301e')
wing = '''<path d="M232 182 C210 160 186 138 160 122 C140 110 118 106 100 112 C96 126 104 144 124 160 C108 168 98 178 94 190 L206 190 Z" fill="url(#wing)" stroke="#e0b040" stroke-width="1.8"/>
<path d="M214 178 C192 160 168 142 140 130 M196 184 C174 170 150 160 124 156" fill="none" stroke="#e0b040" stroke-width="1.5"/><path d="M232 182 C210 160 186 138 160 122 C140 110 118 106 100 112" fill="none" stroke="#e0b040" stroke-width="3.2" stroke-linecap="round"/>
<circle cx="150" cy="124" r="4" fill="#ffe9a0"/><circle cx="118" cy="122" r="3" fill="#ffe9a0"/><path d="M180 176 L170 150 L196 170 Z" fill="#0a301f" opacity=".7"/>'''
fus = '''<path d="M300 192 C284 172 258 160 226 158 C190 156 150 158 122 168 C106 174 98 184 98 192 C98 200 106 210 122 216 C150 226 190 228 226 226 C258 224 284 212 300 192 Z" fill="url(#hull)" stroke="#e0b040" stroke-width="2"/>'''
extra = '''<path d="M270 176 C262 190 262 194 270 208 M236 166 C228 186 228 198 236 218 M200 164 C192 186 192 198 200 220" fill="none" stroke="#e0b040" stroke-width="2.4" opacity=".9"/>
<polygon points="168,192 156,172 132,172 120,192 132,212 156,212" fill="url(#hull)" stroke="#ffe9a0" stroke-width="2"/><polygon points="160,192 152,180 136,180 128,192 136,204 152,204" fill="#19c47e" stroke="#e0fff0" stroke-width="1.2"/><circle cx="144" cy="192" r="6" fill="#ffffff" opacity=".85" filter="url(#b1)"/>'''
shield = '<path d="M338 128 C362 168 362 216 338 256" fill="none" stroke="#7affc0" stroke-width="5" stroke-linecap="round" opacity=".85" filter="url(#b1)"/><path d="M338 128 C362 168 362 216 338 256" fill="none" stroke="#4dff9a" stroke-width="14" opacity=".35" filter="url(#b4)"/>'
ships['emerald'] = ship(p, wing, fus, fx_back=thrust(p, 50, 7), fus_extra=extra, fx_front=shield)

# ---- golden: royal eagle with layered feather-blade wings and a halo ----
p = dict(aura='#ffc040', h1='#ffe9a0', h2='#d9a93a', h3='#6a4a10', w1='#ffe9a0', w2='#d9a93a', w3='#6a4a10', e1='#ffffff', e2='#ffd060', t1='#ffffff', t2='#ffe9a0', t3='#ff9a20', c1='#e0f2ff', c2='#2a86e0', c3='#0a1c5a')
wing = '''<path d="M240 182 C216 150 184 118 146 90 L132 94 C150 122 166 146 186 170 Z" fill="url(#wing)" stroke="#fff0b0" stroke-width="1.4"/>
<path d="M214 184 C188 156 158 130 120 104 L110 112 C134 136 156 158 178 184 Z" fill="url(#wing)" stroke="#fff0b0" stroke-width="1.4"/>
<path d="M190 188 C164 166 136 148 100 132 L94 142 C120 158 142 174 160 190 Z" fill="url(#wing)" stroke="#fff0b0" stroke-width="1.4"/>
<path d="M240 182 C216 150 184 118 146 90" fill="none" stroke="#ffffff" stroke-width="3" stroke-linecap="round"/><path d="M240 182 C216 150 184 118 146 90" fill="none" stroke="#ffd060" stroke-width="10" opacity=".35" filter="url(#b4)"/>'''
fus = '''<path d="M326 192 C296 184 262 177 232 173 C204 169 176 166 150 168 C128 170 112 176 106 184 L106 200 C112 208 128 214 150 216 C176 218 204 215 232 211 C262 207 296 200 326 192 Z" fill="url(#hull)" stroke="#fff0b0" stroke-width="1.8"/>'''
extra = '''<path d="M300 192 C268 186 230 182 190 182 C160 182 134 186 114 190" fill="none" stroke="#fff" stroke-width="1.6" opacity=".7"/><path d="M296 184 C262 178 230 174 196 173" fill="none" stroke="#fff" stroke-width="2" opacity=".45"/>
<path d="M236 173 L228 211 M204 170 L198 214" stroke="#6a4a10" stroke-width="1.6" opacity=".8"/><circle cx="322" cy="192" r="3" fill="#fff"/><path d="M290 192 L270 186 L270 198 Z" fill="#ffd060"/>'''
halo = '<ellipse cx="116" cy="192" rx="16" ry="44" fill="none" stroke="#ffe9a0" stroke-width="2.4" opacity=".8" filter="url(#b1)"/>'
ships['golden'] = ship(p, wing, fus, fx_back=thrust(p, 56, 8), fus_extra=extra, fx_front=halo)

# ---- void: dark crescent blades and a swirling vortex ring around the engines ----
p = dict(aura='#a060ff', h1='#5a3a98', h2='#2a1458', h3='#0a0418', w1='#6a3ac8', w2='#2e1260', w3='#0a0418', e1='#e8d0ff', e2='#a060ff', t1='#ffffff', t2='#d0a8ff', t3='#8040ff', c1='#f0e0ff', c2='#a060ff', c3='#1a0838')
wing = '''<path d="M236 184 C212 156 176 120 132 88 C112 74 92 70 74 76 C98 84 116 98 130 116 C112 112 96 114 84 122 C108 124 132 136 150 152 C134 154 120 160 110 170 C140 170 176 180 206 190 Z" fill="url(#wing)" stroke="#a060ff" stroke-width="1.5"/>
<path d="M236 184 C212 156 176 120 132 88 C112 74 92 70 74 76" fill="none" stroke="url(#edge)" stroke-width="3" stroke-linecap="round"/><path d="M236 184 C212 156 176 120 132 88" fill="none" stroke="#a060ff" stroke-width="11" opacity=".35" filter="url(#b4)"/>
<path d="M214 180 C190 158 160 136 128 120" fill="none" stroke="#c8a0ff" stroke-width="1.3" opacity=".85"/>'''
fus = '''<path d="M330 192 C298 183 264 176 232 172 C200 168 168 166 142 169 C122 172 110 178 104 186 L104 198 C110 206 122 212 142 215 C168 218 200 216 232 212 C264 208 298 201 330 192 Z" fill="url(#hull)" stroke="#a060ff" stroke-width="1.8"/>'''
extra = '''<path d="M306 192 C270 186 230 182 190 182 C160 182 132 186 112 190" fill="none" stroke="#c8a0ff" stroke-width="1.5" opacity=".85"/><path d="M232 172 L224 212" stroke="#000" stroke-width="1.8" opacity=".8"/>
<circle cx="324" cy="192" r="2.6" fill="#fff"/>'''
vortex = '''<g fill="none" stroke-linecap="round"><ellipse cx="104" cy="192" rx="14" ry="42" stroke="#c8a0ff" stroke-width="2.4" opacity=".9" filter="url(#b1)"/><ellipse cx="96" cy="192" rx="22" ry="54" stroke="#a060ff" stroke-width="1.8" opacity=".6" transform="rotate(14 96 192)"/><ellipse cx="96" cy="192" rx="22" ry="54" stroke="#a060ff" stroke-width="1.8" opacity=".6" transform="rotate(-14 96 192)"/>
<path d="M70 192 C74 176 92 170 100 182 C106 192 96 200 90 194" stroke="#fff" stroke-width="2" opacity=".8"/></g>'''
ships['void'] = ship(p, wing, fus, fx_back=vortex + thrust(p, 44, 7), fus_extra=extra)

# ---- spectral: translucent ghost wings with long trailing wisps ----
p = dict(aura='#c8c8ff', h1='#f4f4ff', h2='#c0c0f0', h3='#6a6aa8', w1='#f0f0ff', w2='#b8b8f0', w3='#7a7ac0', e1='#ffffff', e2='#c8c8ff', t1='#ffffff', t2='#e8e8ff', t3='#a0a0ff', c1='#ffffff', c2='#a8a8ff', c3='#2a2a70')
wing = '''<g opacity=".78"><path d="M238 182 C212 152 178 120 140 100 C120 90 100 88 84 94 C100 104 110 116 116 130 C100 126 88 130 78 138 C100 142 120 152 134 166 C120 168 108 176 100 188 L206 190 Z" fill="url(#wing)" stroke="#ffffff" stroke-width="1.2"/>
<path d="M238 182 C212 152 178 120 140 100" fill="none" stroke="#ffffff" stroke-width="2.6" stroke-linecap="round"/><path d="M238 182 C212 152 178 120 140 100" fill="none" stroke="#c8c8ff" stroke-width="10" opacity=".4" filter="url(#b4)"/>
<path d="M214 180 C190 156 160 134 128 118 M200 186 C176 170 150 158 120 150" fill="none" stroke="#ffffff" stroke-width="1.1" opacity=".8"/></g>
<path d="M104 112 C70 100 44 106 24 126 C48 118 70 120 90 132" fill="none" stroke="#e8e8ff" stroke-width="3" opacity=".6" stroke-linecap="round" filter="url(#b1)"/>'''
fus = '''<path d="M326 192 C296 184 262 177 232 173 C204 169 176 166 150 168 C128 170 112 176 106 184 L106 200 C112 208 128 214 150 216 C176 218 204 215 232 211 C262 207 296 200 326 192 Z" fill="url(#hull)" stroke="#ffffff" stroke-width="1.6" opacity=".95"/>'''
extra = '''<path d="M298 192 C268 186 230 182 190 182 C160 182 134 186 114 190" fill="none" stroke="#fff" stroke-width="1.5" opacity=".8"/><path d="M232 173 L224 211 M200 170 L194 214" stroke="#6a6aa8" stroke-width="1.4" opacity=".7"/><circle cx="320" cy="192" r="3" fill="#fff"/>'''
wisps = '<g fill="none" stroke="#e8e8ff" stroke-linecap="round" filter="url(#b1)" opacity=".7"><path d="M104 192 C70 180 40 186 14 168" stroke-width="3"/><path d="M104 192 C70 204 40 198 14 216" stroke-width="3"/><path d="M104 186 C76 170 56 160 34 138" stroke-width="2"/><path d="M104 198 C76 214 56 224 34 246" stroke-width="2"/></g>'
ships['spectral'] = ship(p, wing, fus, fx_back=wisps + thrust(p, 40, 6), fus_extra=extra)

out = sys.argv[1]; os.makedirs(out, exist_ok=True)
for k, v in ships.items():
    open(f'{out}/{k}.svg', 'w').write(v)
print('wrote', ', '.join(ships))
