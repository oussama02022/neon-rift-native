#!/usr/bin/env python3
"""Neon Rift music: three original synthwave loops rendered with numpy (no samples, no licences).
   menu_a  : calm, spacey pads + slow arpeggio          (A minor, 90 bpm,  32 bars)
   game_a  : driving synthwave                          (A minor, 124 bpm, 32 bars)
   boss_a  : aggressive, half-time drops + fast bass    (E minor, 144 bpm, 32 bars)
Each loop is a whole number of bars and its reverb/delay tail is wrapped onto the start, so it repeats seamlessly.
Usage: python3 tools/make_music.py [outdir]   (default app/src/main/assets/music; needs numpy + ffmpeg)"""
import sys, subprocess, numpy as np

SR = 44100
rng = np.random.default_rng(7)


def mid(n): return 440.0 * 2 ** ((n - 69) / 12)


def env(n, a, d, s, r_len=0.0):
    t = np.arange(n) / SR
    e = np.minimum(t / max(a, 1e-4), 1.0) * (s + (1 - s) * np.exp(-t / max(d, 1e-4)))
    if r_len > 0:
        k = int(r_len * SR); k = min(k, n)
        e[n - k:] *= np.linspace(1, 0, k)
    return e


def lp(x, fc):  # one-pole low-pass
    from scipy.signal import lfilter
    a = float(np.exp(-2 * np.pi * fc / SR))
    return lfilter([1 - a], [1, -a], x)


def saw(f, n, ph=0.0):
    t = np.arange(n) / SR
    return 2 * ((f * t + ph) % 1.0) - 1


def sq(f, n, w=0.5):
    t = np.arange(n) / SR
    return np.where((f * t) % 1.0 < w, 1.0, -1.0)


def supersaw(f, n, det=(-0.12, -0.05, 0.0, 0.06, 0.13)):
    return sum(saw(f * 2 ** (d / 12), n, rng.random()) for d in det) / len(det)


class Track:
    def __init__(self, bpm, bars):
        self.bpm = bpm; self.bars = bars
        self.spb = 60.0 / bpm; self.n = int(round(bars * 4 * self.spb * SR))
        self.L = np.zeros(self.n + 6 * SR); self.R = np.zeros(self.n + 6 * SR)
        self.bus = {}

    def add(self, name, beat, sig, pan=0.0, gain=1.0):
        i = int(round(beat * self.spb * SR)); b = self.bus.setdefault(name, [np.zeros_like(self.L), np.zeros_like(self.R)])
        m = min(len(sig), len(b[0]) - i)
        if m <= 0: return
        gl = gain * np.cos((pan + 1) * np.pi / 4); gr = gain * np.sin((pan + 1) * np.pi / 4)
        b[0][i:i + m] += sig[:m] * gl; b[1][i:i + m] += sig[:m] * gr

    # ---- instruments ----
    def kick(self, beat, g=1.0):
        n = int(.32 * SR); t = np.arange(n) / SR
        f = 48 + 120 * np.exp(-t / .028); ph = 2 * np.pi * np.cumsum(f) / SR
        s = np.sin(ph) * np.exp(-t / .13) + .25 * np.sin(ph * 2) * np.exp(-t / .02)
        self.add('kick', beat, s, 0, g)

    def snare(self, beat, g=1.0, clap=False):
        n = int(.28 * SR); t = np.arange(n) / SR
        nz = rng.standard_normal(n); nz = nz - lp(nz, 1500)
        s = nz * np.exp(-t / (.09 if not clap else .12)) * .8
        if not clap: s += np.sin(2 * np.pi * 190 * t) * np.exp(-t / .06) * .5
        else:
            for k in (0, .011, .022): s[int(k * SR):] += nz[:n - int(k * SR)] * .35 * np.exp(-t[:n - int(k * SR)] / .05)
        self.add('snare', beat, s, 0.05, g)

    def hat(self, beat, g=1.0, open_=False):
        n = int((.22 if open_ else .05) * SR); t = np.arange(n) / SR
        nz = rng.standard_normal(n); nz = nz - lp(nz, 6500)
        self.add('hat', beat, nz * np.exp(-t / (.07 if open_ else .014)) * .5, 0.25 if rng.random() < .5 else -0.25, g)

    def bass(self, beat, note, dur, g=1.0, bright=1.0):
        n = int(dur * self.spb * SR) + 200; f = mid(note)
        s = (saw(f, n) * .7 + sq(f / 2, n, .5) * .6)
        s = lp(s, 380 + 900 * bright) * env(n, .004, .25, .55, .04)
        self.add('bass', beat, s, 0, g)

    def pluck(self, beat, note, dur, g=1.0, pan=0.0, bright=1.0):
        n = int(dur * self.spb * SR) + 400; f = mid(note); t = np.arange(n) / SR
        s = (saw(f, n) + sq(f * 1.003, n, .35)) * .5
        s = lp(s, 1200 + 3200 * bright) * np.exp(-t / (.12 + .10 * dur)) * env(n, .002, 1, 1, .02)
        self.add('arp', beat, s, pan, g)

    def pad(self, beat, notes, dur, g=1.0):
        n = int(dur * self.spb * SR) + int(.6 * SR)
        s = sum(supersaw(mid(x), n) for x in notes) / len(notes)
        s = lp(s, 1500) * env(n, .35, 3, .85, .6)
        self.add('pad', beat, s, 0, g)

    def lead(self, beat, note, dur, g=1.0, vib=5.0):
        n = int(dur * self.spb * SR) + 600; t = np.arange(n) / SR
        f = mid(note) * (1 + .004 * np.sin(2 * np.pi * vib * t) * np.minimum(t / .25, 1))
        ph = 2 * np.pi * np.cumsum(f) / SR
        s = (np.sign(np.sin(ph)) * .45 + np.sin(ph) * .4 + saw(1, n) * 0 + (2 * ((ph / (2 * np.pi)) % 1) - 1) * .3)
        s = lp(s, 3400) * env(n, .015, 1.5, .8, .12)
        self.add('lead', beat, s, 0.1, g)

    def riser(self, beat, beats, g=1.0):
        n = int(beats * self.spb * SR); t = np.arange(n) / SR
        nz = rng.standard_normal(n); nz = nz - lp(nz, 900)
        self.add('fx', beat, nz * (t / t[-1]) ** 2 * .6, 0, g)

    # ---- master ----
    def fx_send(self, x_l, x_r, delay_beats, fb, mix):
        d = int(delay_beats * self.spb * SR); n = len(x_l)
        wl = np.zeros(n); wr = np.zeros(n); wl[:] = x_l; wr[:] = x_r
        for k in range(1, 5):
            off = d * k; g = fb ** k
            wl[off:] += x_r[:n - off] * g; wr[off:] += x_l[:n - off] * g
        return x_l * (1 - mix) + wl * mix - x_l * mix, x_r * (1 - mix) + wr * mix - x_r * mix

    def reverb(self, x, mix, size=1.4):
        n = len(x); ir_n = int(size * SR); t = np.arange(ir_n) / SR
        ir = rng.standard_normal(ir_n) * np.exp(-t / (size / 4.5)); ir = lp(ir, 5000); ir /= np.sqrt((ir ** 2).sum())
        w = np.fft.irfft(np.fft.rfft(x, n + ir_n) * np.fft.rfft(ir, n + ir_n))[:n]
        return x * (1 - mix) + w * mix * 1.6

    def render(self, levels, sends, duck=0.0):
        L = np.zeros_like(self.L); R = np.zeros_like(self.R)
        kk = np.zeros_like(self.L)
        if 'kick' in self.bus: kk = np.abs(self.bus['kick'][0]); kk = np.convolve(kk, np.ones(800) / 800, 'same'); kk = np.clip(kk / (kk.max() + 1e-9), 0, 1)
        for name, (bl, br) in self.bus.items():
            g = levels.get(name, 1.0)
            if name in ('bass', 'pad', 'arp', 'lead') and duck: g = g * (1 - duck * kk)
            bl = bl * g; br = br * g
            rv = sends.get(name, (0, 0))
            if rv[0]: bl, br = self.fx_send(bl, br, rv[0], .45, .35)
            if rv[1]: bl = self.reverb(bl, rv[1]); br = self.reverb(br, rv[1])
            L += bl; R += br
        # wrap the tail onto the start -> seamless loop
        n = self.n
        outL = L[:n].copy(); outR = R[:n].copy(); tl = L[n:]; tr = R[n:]
        m = min(len(tl), n); outL[:m] += tl[:m]; outR[:m] += tr[:m]
        return outL, outR


def finish(L, R, path, target_mean_db):
    x = np.stack([L, R], 1)
    x = np.tanh(x * 1.1) / np.tanh(1.1)  # gentle saturation / limiter
    rms = np.sqrt((x ** 2).mean()); gain = 10 ** (target_mean_db / 20) / (rms + 1e-9)
    x = x * gain; pk = np.abs(x).max()
    if pk > .89: x *= .89 / pk
    pcm = (x * 32767).astype('<i2')
    p = subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 's16le', '-ar', str(SR), '-ac', '2', '-i', '-', '-c:a', 'libvorbis', '-q:a', '4', path],
                       input=pcm.tobytes())
    assert p.returncode == 0


A_MIN = [(45, [57, 60, 64]), (41, [57, 60, 65]), (48, [60, 64, 67]), (43, [59, 62, 67])]  # Am F C G (bass root, chord)


def game(out):
    T = Track(124, 32)
    for bar in range(32):
        root, ch = A_MIN[(bar // 2) % 4]; b0 = bar * 4
        sec = bar // 8  # 0 intro-ish, 1 build, 2 full, 3 full+lead
        for k in range(4):
            T.kick(b0 + k, 1.0 if sec else .8)
            if sec >= 1 and k in (1, 3): T.snare(b0 + k, .9, clap=(sec == 3))
        for k in range(8):
            if sec >= 1 or bar % 2: T.hat(b0 + k * .5, .5 + .35 * (k % 2 == 1), open_=(k % 2 == 1 and sec >= 2))
        for k in range(8):  # driving 8th bass with an octave jump
            T.bass(b0 + k * .5, root + (12 if k in (3, 7) and sec >= 2 else 0), .45, .95, bright=1 + (sec >= 2) * .6)
        pat = [0, 1, 2, 1, 0, 2, 1, 2, 0, 1, 2, 1, 2, 1, 0, 1]
        if sec >= 1:
            for k in range(16):
                T.pluck(b0 + k * .25, ch[pat[k]] + 12 + (12 if k % 8 == 6 else 0), .22, .55 + .15 * (k % 4 == 0), pan=-.35 if k % 2 else .35, bright=.6 + .6 * (sec >= 2))
        if bar % 2 == 0: T.pad(b0, [ch[0] + 12, ch[1] + 12, ch[2] + 12], 8, .55)
        if sec == 3 and bar % 2 == 0:
            mel = {0: [(0, 69, 1.5), (1.5, 72, .5), (2, 76, 1), (3, 74, 1)], 1: [(0, 72, 1.5), (1.5, 69, .5), (2, 77, 1), (3, 76, 1)],
                   2: [(0, 76, 1), (1, 79, 1.5), (2.5, 76, .5), (3, 74, 1)], 3: [(0, 74, 2), (2, 71, 1), (3, 74, 1)]}[(bar // 2) % 4]
            for o, nn, d in mel: T.lead(b0 + o, nn, d, .75)
            for o, nn, d in mel: T.lead(b0 + 4 + o, nn + (0 if o < 2 else 2) - (0 if o < 2 else 2), d, .6)
        if bar % 8 == 7: T.riser(b0, 4, .5)
    L, R = T.render({'kick': .95, 'snare': .9, 'hat': .85, 'bass': .65, 'arp': 1.15, 'pad': .8, 'lead': 1.0, 'fx': .5},
                    {'arp': (.75, .1), 'lead': (.75, .22), 'pad': (0, .3), 'snare': (0, .12)}, duck=.45)
    finish(L, R, out, -22.0)


def menu(out):
    T = Track(90, 32)
    prog = [(45, [57, 60, 64, 67]), (41, [57, 60, 65, 69]), (48, [60, 64, 67, 71]), (43, [59, 62, 67, 69])]
    for bar in range(32):
        root, ch = prog[(bar // 2) % 4]; b0 = bar * 4; sec = bar // 8
        if bar % 2 == 0:
            T.pad(b0, [x + 12 for x in ch], 8, .8)
            T.bass(b0, root, 7.5, .8, bright=.2)
        for k in range(8):
            T.pluck(b0 + k * .5, ch[[0, 2, 1, 3, 2, 1, 3, 2][k]] + 12 + 12 * (k == 4), .9, .5 + .1 * (k % 2 == 0), pan=-.5 + k / 7, bright=.3 + .15 * sec)
        if sec >= 1 and bar % 2 == 0: T.kick(b0 + 1.5, .55); T.kick(b0 + 5.5, .55)
        if sec >= 2:
            T.hat(b0 + 1, .35, True); T.hat(b0 + 3, .35, True)
        if sec >= 2 and bar % 4 == 0:
            for o, nn, d in [(0, 81, 2), (2, 79, 1), (3, 76, 1), (4, 81, 3)]: T.lead(b0 + o, nn - 12, d, .5, vib=4.5)
    L, R = T.render({'kick': .8, 'hat': .6, 'bass': .6, 'arp': 1.1, 'pad': .9, 'lead': .9},
                    {'arp': (1.5, .3), 'lead': (1.5, .35), 'pad': (0, .45)}, duck=.2)
    finish(L, R, out, -23.5)


def boss(out):
    T = Track(144, 32)
    prog = [(40, [52, 55, 59]), (40, [52, 55, 59]), (36, [48, 52, 55]), (38, [50, 54, 57])]  # Em Em C D
    for bar in range(32):
        root, ch = prog[(bar // 2) % 4]; b0 = bar * 4; sec = bar // 8
        half = sec in (1, 3)  # half-time drop sections
        for k in range(4):
            T.kick(b0 + k, 1.1)
            if k in (1, 3) and not half: T.snare(b0 + k, 1.0, clap=True)
        if half: T.snare(b0 + 2, 1.1)
        for k in range(16): T.hat(b0 + k * .25, .35 + .3 * (k % 4 == 2), open_=(k % 4 == 2 and k % 8 == 6))
        for k in range(16):  # galloping 16th bass
            n_ = root + (12 if k % 8 == 5 else 0) + (3 if k % 16 == 14 else 0)
            T.bass(b0 + k * .25, n_, .22, .95, bright=1.8)
        riff = [0, 3, 7, 3, 12, 7, 3, 7]
        for k in range(8): T.pluck(b0 + k * .5, root + 24 + riff[k], .4, .7, pan=.4 if k % 2 else -.4, bright=1.4)
        if bar % 2 == 0: T.pad(b0, [x + 12 for x in ch], 8, .5)
        if sec >= 2:
            mel = [(0, 76, .5), (.5, 79, .5), (1, 83, 1), (2, 81, .5), (2.5, 79, .5), (3, 76, 1)] if (bar // 2) % 2 == 0 else [(0, 74, .5), (.5, 78, .5), (1, 81, 1), (2, 79, .5), (2.5, 78, .5), (3, 74, 1)]
            for o, nn, d in mel: T.lead(b0 + o, nn, d, .8, vib=6)
        if bar % 8 == 7: T.riser(b0, 4, .8)
    L, R = T.render({'kick': 1.0, 'snare': 1.0, 'hat': .8, 'bass': .7, 'arp': 1.1, 'pad': .6, 'lead': 1.0, 'fx': .6},
                    {'arp': (.75, .1), 'lead': (.75, .2), 'pad': (0, .25), 'snare': (0, .1)}, duck=.4)
    finish(L, R, out, -19.0)


if __name__ == '__main__':
    d = sys.argv[1] if len(sys.argv) > 1 else 'app/src/main/assets/music'
    for name, fn in (('menu_a', menu), ('game_a', game), ('boss_a', boss)):
        fn(f'{d}/{name}.ogg'); print('wrote', name)
