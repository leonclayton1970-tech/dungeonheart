#!/usr/bin/env python3
"""Sound for Dungeonheart: synthesised effects (LLD p.16 S01 to S23), guitar, bass and drum samples made here, and
a sequenced score for each world (32 bars, three layers). Everything is original and made here. Writes build/snd.bin
(the SPU RAM image from 0x1010), build/snd_tab.c and build/audio_preview/*.wav.

Since the first play test, 19 Dec 2026: no speech (it did not come across), a heavier shot, and the score played as
metal: ChatGPT's notes for each world are kept and arranged here for distorted rhythm guitar, bass, lead and a kit."""
import os, subprocess, wave, hashlib, pickle, random
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
B = os.path.join(ROOT, "build"); PRE = os.path.join(B, "audio_preview"); os.makedirs(PRE, exist_ok=True)
SR = 22050

# ------------------------------------------------------------------------------------------ synthesis helpers
def t_(d, sr=SR): return np.arange(int(d * sr)) / sr
def sweep(d, f0, f1, shape="sine", curve=1.0, sr=SR):
    t = t_(d, sr); k = (t / d) ** curve; f = f0 + (f1 - f0) * k
    ph = 2 * np.pi * np.cumsum(f) / sr
    if shape == "sine": return np.sin(ph)
    if shape == "square": return np.sign(np.sin(ph))
    if shape == "saw": return ((ph / (2 * np.pi)) % 1.0) * 2 - 1
    if shape == "tri": return np.abs(((ph / (2 * np.pi)) % 1.0) * 4 - 2) - 1
def noise(d, seed=1, sr=SR): return np.random.RandomState(seed).uniform(-1, 1, int(d * sr))
def env(x, a=0.002, r=None, power=2.0, sr=SR):
    n = len(x); e = np.ones(n); na = max(1, int(a * sr)); e[:na] = np.linspace(0, 1, na)
    e *= (1 - np.arange(n) / n) ** power
    return x * e
def lp(x, k):
    y = np.zeros_like(x); s = 0.0
    for i, v in enumerate(x): s += k * (v - s); y[i] = s
    return y
def hp(x, k): return x - lp(x, k)
def mix(*parts):
    n = max(len(p) for p in parts); out = np.zeros(n)
    for p in parts: out[:len(p)] += p
    return out
def at(x, delay, sr=SR): return np.concatenate([np.zeros(int(delay * sr)), x])
def crush(x, bits=6): q = 2 ** bits; return np.round(x * q) / q
def norm(x, peak=0.89): m = np.abs(x).max(); return x * (peak / m) if m > 0 else x     # about -1 dBFS

def arp(notes, each, shape="square"):
    return np.concatenate([env(sweep(each, f, f, shape), 0.002, power=1.2) for f in notes])

SFX = {}
# The bolt. The first play test asked for something more dramatic. Was a 70 ms square chirp; now a crack, a falling growl driven into
# clipping and a low thump, 130 ms.
def _shot():
    crack = env(hp(noise(0.014, 40), 0.55), a=0.0005, power=1.0) * 1.0
    growl = np.tanh(3.5 * env(sweep(0.13, 1250, 170, "saw", 0.45), a=0.001, power=1.5)) * 0.8
    zing = env(sweep(0.10, 3400, 800, "square", 0.35), a=0.001, power=2.6) * 0.30
    thump = env(sweep(0.09, 170, 52, "sine", 0.6), a=0.001, power=1.1) * 1.0
    return np.tanh(1.6 * mix(crack, growl, zing, thump))
SFX["SHOT_OLD"] = env(sweep(0.07, 1900, 700, "square", 0.6), power=1.5) * 0.7
SFX["SHOT"] = _shot()
SFX["BREAK"] = mix(env(lp(noise(0.16, 41), 0.35), a=0.0005, power=2.2) * 1.2, env(sweep(0.14, 420, 110, "saw", 0.5), power=2.0) * 0.6, at(env(hp(noise(0.05, 42), 0.5), power=2) * 0.5, 0.05))
SFX["EMBER"] = mix(env(noise(0.14, 2), power=3), env(sweep(0.14, 500, 120, "saw"), power=2))
SFX["STORM"] = env(sweep(0.13, 3200, 400, "square", 0.3) * (0.6 + 0.4 * np.sign(np.sin(2 * np.pi * 90 * t_(0.13)))), power=1.2)
SFX["ICE"] = mix(env(sweep(0.16, 4200, 3900, "sine"), power=3), env(sweep(0.16, 6300, 5800, "sine"), power=4) * 0.6, env(hp(noise(0.05, 3), 0.5), power=2) * 0.5)
SFX["VOID"] = env(sweep(0.18, 220, 45, "saw", 0.7), power=1.0)
SFX["VENOM"] = env(hp(noise(0.18, 4), 0.3) * (0.7 + 0.3 * np.sin(2 * np.pi * 35 * t_(0.18))), a=0.03, power=1.5)
SFX["LIGHT"] = mix(env(sweep(0.18, 1568, 1568), power=2.5), env(sweep(0.18, 2349, 2349), power=3) * 0.6, env(sweep(0.18, 3136, 3136), power=4) * 0.4)
SFX["HIT"] = mix(env(sweep(0.06, 2600, 1800, "square"), power=3), env(noise(0.03, 5), power=2) * 0.6)
SFX["HIT2"] = mix(env(sweep(0.09, 900, 600, "tri"), power=2.5), env(sweep(0.09, 3100, 3000, "sine"), power=4) * 0.7)
SFX["DIE"] = mix(env(sweep(0.2, 900, 90, "square", 0.5), power=1.5), env(noise(0.2, 6), power=2.5) * 0.7)
SFX["GENBREAK"] = mix(env(sweep(0.8, 700, 40, "saw", 0.5), power=1.2), env(noise(0.8, 7), power=1.8) * 0.8, env(sweep(0.5, 80, 30), power=1.0), at(env(noise(0.3, 8), power=3) * 0.6, 0.35))
SFX["PICKUP"] = arp([880, 1109, 1319, 1760], 0.06)
SFX["RUNE"] = mix(arp([523, 659, 784, 1047, 1319], 0.09, "tri"), at(env(sweep(0.3, 2093, 2093), power=2) * 0.4, 0.3))
SFX["DEPLOY"] = mix(env(sweep(0.35, 1244, 1244), power=2.2), env(sweep(0.35, 1865, 1870), power=2.6) * 0.7, env(sweep(0.05, 300, 900, "square"), power=1) * 0.5)
SFX["RECALL"] = (env(sweep(0.3, 300, 1500, "tri", 2.0), power=0.3) * np.linspace(0.1, 1, int(0.3 * SR)) ** 2)
SFX["PULSE"] = mix(env(noise(0.7, 9), power=1.6), env(sweep(0.7, 300, 35, "saw", 0.4), power=1.2), env(sweep(0.25, 1800, 200, "square"), power=2) * 0.5)
SFX["HURT"] = mix(env(sweep(0.22, 320, 110, "square", 0.6), power=1.2), env(noise(0.08, 10), power=2) * 0.8)
SFX["LOWHP"] = np.concatenate([env(sweep(0.09, 990, 990, "square"), power=1), np.zeros(int(0.05 * SR)), env(sweep(0.09, 990, 990, "square"), power=1)])
SFX["DOOR"] = mix(env(lp(noise(0.4, 11), 0.08), power=1.2) * 2, env(sweep(0.4, 110, 60, "saw"), power=1.5), at(env(sweep(0.08, 180, 90, "square"), power=2), 0.3))
SFX["SECRET"] = mix(arp([659, 784, 988, 1175, 1568, 1976], 0.11, "tri"), at(env(sweep(0.25, 2637, 2637), power=2) * 0.5, 0.55))
SFX["BOSSTELL"] = env(sweep(0.5, 90, 240, "saw", 1.5) * (0.6 + 0.4 * np.sign(np.sin(2 * np.pi * 24 * t_(0.5)))), a=0.05, power=0.6)
SFX["BOSSPHASE"] = mix(env(noise(0.9, 12), power=2), env(sweep(0.9, 1200, 60, "square", 0.4), power=1.2), at(env(sweep(0.4, 60, 40), power=1), 0.3))
SFX["BOSSDIE"] = mix(*[at(mix(env(noise(0.5, 20 + i), power=2), env(sweep(0.5, 500 - i * 60, 40, "saw"), power=1.3)), i * 0.33) for i in range(5)], env(sweep(2.0, 70, 28), power=1.0))
SFX["VICTORY"] = mix(arp([523, 659, 784, 1047, 784, 1047, 1319, 1568], 0.16, "square"), at(mix(*[env(sweep(1.6, f, f, "tri"), power=1.5) for f in (523, 659, 784, 1047)]), 1.28))
SFX["HEART"] = mix(env(sweep(0.11, 95, 45), power=1.5), at(env(sweep(0.13, 80, 38), power=1.5) * 0.8, 0.16))
SFX["SPAWN"] = env(sweep(0.3, 200, 1400, "tri", 2.0) * (0.5 + 0.5 * np.sin(2 * np.pi * 30 * t_(0.3))), a=0.1, power=0.8)
SFX["UI"] = env(sweep(0.05, 1400, 1400, "square"), power=1.5)
ORDER = "SHOT EMBER STORM ICE VOID VENOM LIGHT HIT HIT2 DIE GENBREAK PICKUP RUNE DEPLOY RECALL PULSE HURT LOWHP DOOR SECRET BOSSTELL BOSSPHASE BOSSDIE VICTORY HEART SPAWN UI BREAK".split()
VOL = dict(SHOT=0.52, BREAK=0.6, EMBER=0.45, STORM=0.45, ICE=0.45, VOID=0.55, VENOM=0.45, LIGHT=0.45, HIT=0.4, HIT2=0.45, DIE=0.55, SPAWN=0.45, UI=0.5, HEART=1.0)

# ------------------------------------------------------------------------------------------- instruments
# Guitars are built the way a tracker musician would sample them: a short recording per few semitones, with the held
# part looped. Each string is a stack of harmonics whose top dies away first; a power chord is root, fifth and octave
# in exact 2:3:4 so the held part repeats; then a mid push, hard clipping and a speaker-cabinet curve
# (scipy.signal, https://docs.scipy.org/doc/scipy/reference/signal.html).
from scipy import signal as sg
ISR = 22050
def note_hz(n): return 440 * 2 ** ((n - 69) / 12)
def bq_peak(x, f, q, db, sr=ISR):
    A = 10 ** (db / 40); w = 2 * np.pi * f / sr; al = np.sin(w) / (2 * q)
    b = [1 + al * A, -2 * np.cos(w), 1 - al * A]; a_ = [1 + al / A, -2 * np.cos(w), 1 - al / A]
    return sg.lfilter(np.array(b) / a_[0], np.array(a_) / a_[0], x)
def butter(x, f, kind, order=2, sr=ISR): return sg.lfilter(*sg.butter(order, f / (sr / 2), kind), x)
def strings(freqs, levels, n, tau_hi, tau_lo, settle, top=9000.0, seed=0, vib=None):
    """Harmonic strings. Partial k starts at 1/k and settles (time constant falling from tau_lo to tau_hi with k) to
    `settle` of that, so after a while the sound stands still and can be looped. vib = (rate Hz, depth as a fraction
    of the pitch, start s) bends every partial together."""
    t = np.arange(n) / ISR; out = np.zeros(n); rng = np.random.RandomState(seed)
    bend = np.zeros(n)
    if vib: r, depth, t0 = vib; bend = np.where(t > t0, depth * (1 - np.cos(2 * np.pi * r * (t - t0))) / (2 * np.pi * r), 0.0)
    for f, lv in zip(freqs, levels):
        for k in range(1, int(top / f) + 1):
            tau = tau_hi + (tau_lo - tau_hi) / k
            amp = (settle + (1 - settle) * np.exp(-t / tau)) / k
            out += lv * amp * np.sin(2 * np.pi * k * f * (t + bend) + rng.uniform(0, 6.283))
    return out
def amp_cab(x, gain, scoop=True, bright=4800.0):
    x = butter(x, 140, 'high'); x = bq_peak(x, 850, 0.9, 7)
    x = x / (np.abs(x).max() + 1e-9)
    y = np.tanh(gain * x); y = np.tanh(1.8 * (y + 0.12 * y * y))
    y = butter(y, 85, 'high'); y = butter(y, bright, 'low', 4)
    y = bq_peak(y, 2600, 1.4, 5)
    if scoop: y = bq_peak(y, 480, 1.0, -4)
    return y
def loop_len(f, cycles):
    """A loop of whole 28-sample ADPCM blocks that holds `cycles` periods: returns (samples, the frequency that fits)."""
    L = int(round(cycles * ISR / f / 28)) * 28
    return L, cycles * ISR / L
def looped(make, f, cycles, head_s):
    """make(freq, n) -> signal that has settled by head_s. Returns (signal, loop start block, true frequency)."""
    L, ft = loop_len(f, cycles); head = int(round(head_s * ISR / 28)) * 28
    x = make(ft, head + L + 280)
    return x[:head + L], head // 28, ft
def pick(n, seed): return np.concatenate([env(hp(noise(0.006, seed, ISR), 0.5), a=0.0003, power=1.0, sr=ISR), np.zeros(n)])[:n]

def gtr_open(note):          # a held power chord
    def make(f, n): return amp_cab(strings([f, f * 1.5, f * 2], [1.0, 0.85, 0.7], n, 0.05, 0.22, 0.30, seed=note) + 0.5 * pick(n, note), 26)
    return looped(make, note_hz(note), 8, 0.42)
def gtr_chug(note):          # palm-muted: the top is choked, the low end thumps, gone in a sixth of a second
    f = note_hz(note); n = int(0.17 * ISR)
    x = strings([f, f * 1.5, f * 2], [1.0, 0.8, 0.5], n, 0.012, 0.07, 0.0, top=2600.0, seed=note + 50)
    x = butter(x, 1500, 'low') + 0.4 * pick(n, note + 1)
    y = amp_cab(x * np.exp(-np.arange(n) / ISR / 0.075), 30) * np.exp(-np.arange(n) / ISR / 0.07)
    thump = np.sin(2 * np.pi * f * np.arange(n) / ISR) * np.exp(-np.arange(n) / ISR / 0.05)
    return y / np.abs(y).max() + 0.35 * thump, None, f
def gtr_lead(note):          # one singing string, vibrato once it is held
    L = int(round(ISR / 5.5 / 28)) * 28; vr = ISR / L                   # the loop is one whole wobble
    ft = round(note_hz(note) * L / ISR) * ISR / L
    head = int(round(0.12 * ISR / 28)) * 28 + L                         # the wobble is running before the loop starts
    x = amp_cab(strings([ft], [1.0], head + L + 280, 0.06, 0.30, 0.45, seed=note + 90, vib=(vr, 0.006, 0.12)) + 0.3 * pick(head + L + 280, note + 2), 14, scoop=False, bright=5200.0)
    return x[:head + L], head // 28, ft
def bass_gtr(note):          # picked bass with some grit
    def make(f, n):
        x = strings([f], [1.0], n, 0.05, 0.35, 0.40, top=3000.0, seed=note + 130) + 0.3 * pick(n, note + 3)
        x = x / np.abs(x).max(); y = np.tanh(4 * x); y = butter(butter(y, 2400, 'low', 2), 35, 'high')
        return y + 0.5 * np.sin(2 * np.pi * f * np.arange(n) / ISR)
    return looped(make, note_hz(note), 4, 0.30)

def kit():
    t = lambda d: np.arange(int(d * ISR)) / ISR
    kd = 0.20; kf = 52 + 110 * np.exp(-t(kd) / 0.018)
    kick = np.tanh(2.2 * np.sin(2 * np.pi * np.cumsum(kf) / ISR) * np.exp(-t(kd) / 0.075))
    click = mix(env(hp(noise(0.006, 50, ISR), 0.6), a=0.0002, power=1, sr=ISR), env(sweep(0.012, 4200, 2600, "sine", sr=ISR), a=0.0002, power=2, sr=ISR))
    kick = mix(kick, 0.6 * click)                                       # the click is what cuts through guitars
    sd = 0.22; body = (np.sin(2 * np.pi * 196 * t(sd)) + 0.6 * np.sin(2 * np.pi * 331 * t(sd))) * np.exp(-t(sd) / 0.045)
    wires = butter(noise(sd, 51, ISR), 1800, 'high') * np.exp(-t(sd) / 0.07)
    snare = np.tanh(1.8 * (0.8 * body + 1.0 * wires))
    hat = butter(noise(0.05, 52, ISR), 7000, 'high') * np.exp(-t(0.05) / 0.012)
    cd = 1.0; metal = sum(np.sign(np.sin(2 * np.pi * f * t(cd))) for f in (3113, 4217, 5431, 6143, 7411, 8279)) / 6
    crash = butter(0.7 * noise(cd, 53, ISR) + 0.5 * metal, 3500, 'high') * (0.25 * np.exp(-t(cd) / 0.06) + 0.75 * np.exp(-t(cd) / 0.30))
    return {"KICK": kick, "SNARE": snare, "HAT": hat, "CRASH": crash}

BASS_Z = [29, 36, 43]; OPEN_Z = [38, 43, 48]; CHUG_Z = [38, 43, 48]; LEAD_Z = [66, 72, 78, 84]

# ---------------------------------------------------------------------------------------------- the score
WORLDS = 7
# Each world: beats a minute, and the palm-mute fill used in each of the four eight-bar blocks.
GALLOP, EIGHTHS, SIXTEEN, THRASH, SYNC = "x.xxx.xxx.xxx.xx", "x.x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", "xxx.xxx.xxx.xxx.", "x.xx.xx.x.xx.xx."
STYLE = {1: (150, [GALLOP, GALLOP, EIGHTHS, GALLOP]), 2: (140, [EIGHTHS, SYNC, EIGHTHS, SYNC]), 3: (144, [SYNC, GALLOP, EIGHTHS, GALLOP]),
         4: (148, [GALLOP, SYNC, EIGHTHS, GALLOP]), 5: (162, [THRASH, SIXTEEN, GALLOP, SIXTEEN]), 6: (154, [SYNC, THRASH, EIGHTHS, THRASH]),
         7: (170, [SIXTEEN, GALLOP, THRASH, SIXTEEN])}
def fold(n, lo, hi):
    while n < lo: n += 12
    while n > hi: n -= 12
    return n
def arrange(w, src):
    """ChatGPT's score (bass, pads, lead, kick and snare, hat) as metal. Tracks out, 512 sixteenths each:
    bass   the composed bass line, as written (the calm layer)
    gtr    the note under the rhythm guitar;  art  what it does there: 1 palm-mute (danger and up), 2 held power chord
           (always), 3 held power chord (danger and up), 255 stop
    lead   the composed melody on lead guitar (angry)
    drum   bits: 1 kick, 2 snare, 4 hat, 8 crash, 16 a kick only when angry (the double kick)"""
    bpm, fills = STYLE[w]
    T = {k: [0] * 512 for k in ("bass", "gtr", "art", "lead", "drum")}
    T["bass"] = [v if v in (0, 255) else fold(v, 27, 46) for v in src["bass"]]
    T["lead"] = [v if v in (0, 255) else fold(v, 63, 87) for v in src["lead"]]
    on = [(i, v) for i, v in enumerate(src["bass"]) if v not in (0, 255)]
    nxt = {i: (on[k + 1][0] if k + 1 < len(on) else 512) for k, (i, v) in enumerate(on)}
    pedal = fold(on[0][1], 36, 50) if on else 40
    since = 99
    for st in range(512):
        bar, i = divmod(st, 16); mask = fills[bar // 8]
        v = src["bass"][st]
        if v not in (0, 255):
            pedal = fold(v, 36, 50); T["gtr"][st] = pedal; since = 0
            if nxt[st] - st >= 4 or i == 0: T["art"][st] = 2 if i in (0, 8) else 3      # room to ring: a held chord
            else: T["art"][st] = 1
        else:
            since += 1
            if mask[i] == "x" and since >= 2: T["gtr"][st] = pedal; T["art"][st] = 1
    for st in range(512):
        bar, i = divmod(st, 16); d = 0
        if src["drum"][st] == 1: d |= 1
        if src["drum"][st] == 2: d |= 2
        if i in (4, 12) and not src["drum"][st]: d |= 2                                  # the backbeat is always there
        if i == 0 and not d & 1: d |= 1
        if i % 2 == 0: d |= 4
        if T["art"][st] == 1 and not d & 3: d |= 16                                       # double kick under the palm mutes
        if i == 0 and bar % 4 == 0: d |= 8
        if bar % 8 == 7 and i >= 12: d = (d & ~0x15) | 2 | (1 if i in (12, 14) else 0)    # a snare run into the next block
        T["drum"][st] = d
    return T, bpm

# ---------------------------------------------------------------------------------------------- PS ADPCM
F0 = [0, 60, 115, 98, 122]; F1 = [0, 0, -52, -55, -60]
def adpcm(x, loop=None):
    """loop: None for a one-shot, else the block the loop starts at (flags per psx-spx, "SPU ADPCM Samples")."""
    pcm = np.clip(np.round(x * 32767), -32768, 32767).astype(np.int64)
    pcm = np.concatenate([pcm, np.zeros((-len(pcm)) % 28, dtype=np.int64)])
    out = bytearray(); s1 = s2 = 0; nb = len(pcm) // 28
    shifts = np.arange(13)
    for b in range(nb):
        blk = pcm[b * 28:(b + 1) * 28]; best = None
        for f in ([0] if (loop is not None and b == loop) else range(5)):
            a1 = np.full(13, s1, dtype=np.int64); a2 = np.full(13, s2, dtype=np.int64); err = np.zeros(13); qs = np.zeros((28, 13), dtype=np.int64)
            step = 1 << (12 - shifts)
            for i in range(28):
                pred = (a1 * F0[f] + a2 * F1[f] + 32) >> 6
                q = np.clip(np.floor((blk[i] - pred) / step + 0.5).astype(np.int64), -8, 7)
                rec = np.clip(pred + q * step, -32768, 32767)
                err += (rec - blk[i]) ** 2.0; qs[i] = q; a2 = a1; a1 = rec
            k = int(np.argmin(err))
            if best is None or err[k] < best[0]: best = (err[k], f, k, qs[:, k].copy(), int(a1[k]), int(a2[k]))
        _, f, k, q, s1, s2 = best
        flags = 0
        if loop is not None: flags = (4 if b == loop else 0) | (3 if b == nb - 1 else 2)
        elif b == nb - 1: flags = 1
        out += bytes([(f << 4) | k, flags]) + bytes(((int(q[i]) & 15) | ((int(q[i + 1]) & 15) << 4)) for i in range(0, 28, 2))
    return bytes(out)

def save_wav(name, x, sr):
    x = np.asarray(x); ch = 2 if x.ndim == 2 else 1
    w = wave.open(os.path.join(PRE, name + ".wav"), "w"); w.setnchannels(ch); w.setsampwidth(2); w.setframerate(sr)
    w.writeframes((np.clip(x, -1, 1) * 32767).astype(np.int16).tobytes()); w.close()

def main():
    import json
    cache_p = os.path.join(B, "audio_cache.pkl")
    cache = pickle.load(open(cache_p, "rb")) if os.path.exists(cache_p) else {}
    def enc(x, loop=None):
        key = hashlib.sha1(x.tobytes() + repr(loop).encode()).hexdigest()
        if key not in cache: cache[key] = adpcm(x, loop)
        return cache[key]
    image = bytearray(); tab = []            # (name, addr, pitch, vol)
    base = 0x1010
    def add(name, x, pitch, vol, loop=None):
        x = np.ascontiguousarray(x, dtype=np.float64)
        if loop is not None: assert len(x) % 28 == 0, name
        tab.append((name, base + len(image), int(round(pitch)), int(vol * 0x3FFF)))
        image.extend(enc(x, loop))
    native = lambda sr: sr / 44100 * 4096
    for name in ORDER:
        x = norm(SFX[name]); save_wav("sfx_" + name.lower(), x, SR); add("S_" + name, x, native(SR), VOL.get(name, 0.7))
    save_wav("sfx_shot_before", norm(SFX["SHOT_OLD"]), SR)
    drums = kit(); smp = {}
    for name in ("KICK", "SNARE", "HAT", "CRASH"):
        x = norm(drums[name]); smp["D_" + name] = (x, None, None); save_wav("kit_" + name.lower(), x, ISR); add("D_" + name, x, native(ISR), 0.6)
    first = {}
    for tag, zones, make in (("BASS", BASS_Z, bass_gtr), ("OPEN", OPEN_Z, gtr_open), ("CHUG", CHUG_Z, gtr_chug), ("LEAD", LEAD_Z, gtr_lead)):
        first[tag] = len(tab)
        for z in zones:
            x, lp_block, ft = make(z); x = norm(x, 0.85); smp[(tag, z)] = (x, lp_block, ft)
            add("I_%s_%d" % (tag, z), x, native(ISR) * note_hz(60) / ft, 0.3, loop=lp_block)     # the pitch that sounds middle C
        save_wav("instr_%s" % tag.lower(), np.concatenate([np.concatenate([smp[(tag, z)][0], np.zeros(2000)]) for z in zones]), ISR)
    image.extend(bytes((-len(image)) % 64))
    assert base + len(image) < 0x7F000, "SPU RAM is full: %d" % len(image)
    open(os.path.join(B, "snd.bin"), "wb").write(image)
    pickle.dump(cache, open(cache_p, "wb"))

    def zone(zs, n): return min(zs, key=lambda z: abs(z - n))
    def voice(tag, zs, n, dur_s, decay=None, detune=1.0):
        """One note as the chip would play it: the zone's sample, resampled, its loop repeated, an envelope, cut at dur_s."""
        z = zone(zs, n); x, lp_block, ft = smp[(tag, z)]
        ratio = note_hz(n) / ft * detune; m = int(dur_s * ISR) + 1
        pos = np.arange(m) * ratio
        if lp_block is None: pos = pos[pos < len(x) - 1]
        else:
            ls = lp_block * 28; L = len(x) - ls
            pos = np.where(pos < len(x) - 1, pos, ls + np.mod(pos - ls, L))
        i = pos.astype(int); fr = pos - i; y = x[i] * (1 - fr) + x[np.minimum(i + 1, len(x) - 1)] * fr
        if decay: y = y * np.exp(-np.arange(len(y)) / ISR / decay)
        if len(y) > 200: y[-200:] *= np.linspace(1, 0, 200)
        return y
    def preview(T, bpm, layers=2):
        """The whole loop as the sequencer in src/snd.c plays it, for a human ear. Stereo: guitars left and right."""
        step = 60.0 / bpm / 4; n = int(513 * step * ISR) + ISR; out = np.zeros((n, 2))
        def put(y, st, l, r):
            i0 = int(st * step * ISR); y = y[:n - i0]; out[i0:i0 + len(y), 0] += y * l; out[i0:i0 + len(y), 1] += y * r
        def notes(track):
            ev = [(st, v) for st, v in enumerate(track) if v]
            for k, (st, v) in enumerate(ev):
                if v != 255: yield st, v, ((ev[k + 1][0] if k + 1 < len(ev) else 512) - st) * step
        for st, v, d in notes(T["bass"]): put(voice("BASS", BASS_Z, v, d, 0.74), st, 0.42, 0.42)
        if layers >= 2:
            for st, v, d in notes(T["lead"]): put(voice("LEAD", LEAD_Z, v, d, 3.0), st, 0.36, 0.36)
        gev = [(st, T["art"][st], T["gtr"][st]) for st in range(512) if T["art"][st] and (T["art"][st] in (2, 255) or layers >= 1)]
        for k, (st, a_, g) in enumerate(gev):
            if a_ == 255: continue
            d = ((gev[k + 1][0] if k + 1 < len(gev) else 512) - st) * step
            for side, det in ((0, 1.0), (1, 1.0025)):
                y = voice("CHUG", CHUG_Z, g, min(d, 0.17), None, det) if a_ == 1 else voice("OPEN", OPEN_Z, g, d, 1.5, det)
                put(y, st, 0.34 if side == 0 else 0.11, 0.11 if side == 0 else 0.34)
        if layers >= 1:
            for st in range(512):
                d = T["drum"][st]
                if d & 1 or (d & 16 and layers >= 2): put(smp["D_KICK"][0], st, 0.50, 0.50)
                if d & 2: put(smp["D_SNARE"][0], st, 0.44, 0.44)
                if d & 8: put(smp["D_CRASH"][0], st, 0.20, 0.20)
                if d & 4: put(smp["D_HAT"][0], st, 0.14, 0.14)
        return np.tanh(out * 1.15)
    scores, thr = [], []
    for w in range(1, WORLDS + 1):
        tr = json.load(open(os.path.join(ROOT, "art", "raw", "dh_music_w%d.json" % w)))["tracks"]
        src = {"bass": tr["bass"], "lead": tr["lead"], "drum": tr["drums"], "hat": tr["hat"]}
        assert all(len(v) == 512 for v in src.values()), "world %d: a track is not 512 steps" % w
        T, bpm = arrange(w, src); scores.append(T); thr.append(int(round(256 * 900.0 / bpm)))
        mixd = preview(T, bpm); save_wav("music_world%d_metal" % w, mixd, ISR)
        print("music, world %d: ChatGPT's notes arranged as metal, %d BPM, %d chord hits, %d palm mutes, peak %.2f" % (
            w, bpm, sum(1 for a_ in T["art"] if a_ in (2, 3)), sum(1 for a_ in T["art"] if a_ == 1), np.abs(mixd).max()))
        if w == 1:                                   # how the three layers come in, 8 bars each
            st8 = int(128 * 60.0 / bpm / 4 * ISR)
            save_wav("music_world1_layers_calm_danger_angry", np.concatenate([preview(T, bpm, k)[:st8] for k in (0, 1, 2)]), ISR)
    c = ['// made by tools/build_audio.py', '#include "hw.h"',
         'typedef struct { u32 addr; u16 pitch, vol; } Smp;',
         'const Smp snd_tab[] = {'] + ['    {0x%05X, 0x%04X, 0x%04X},   // %d %s' % (a, p, v, i, n) for i, (n, a, p, v) in enumerate(tab)] + ['};',
         'const int snd_drum0 = %d, snd_bass0 = %d, snd_open0 = %d, snd_chug0 = %d, snd_lead0 = %d;' % (len(ORDER), first["BASS"], first["OPEN"], first["CHUG"], first["LEAD"]),
         '// a note uses the sample whose own note is nearest: these are the notes at which the next sample takes over',
         'const unsigned char zone_bass[] = {%s, 255}, zone_gtr[] = {%s, 255}, zone_lead[] = {%s, 255};' % tuple(
             ", ".join(str((zs[i] + zs[i + 1] + 1) // 2) for i in range(len(zs) - 1)) for zs in (BASS_Z, OPEN_Z, LEAD_Z)),
         'const unsigned short music_thr[%d] = {%s};   // 256ths of a frame to a sixteenth, by world' % (WORLDS, ", ".join(map(str, thr))),
         'const unsigned int snd_bin_size = %d;' % len(image)]
    c.append('const u8 scores[%d][5][512] = {       // per world: bass, guitar note, guitar articulation, lead, drums' % WORLDS)
    for sc in scores:
        c.append('  {' + ",\n   ".join('{%s}' % ",".join(map(str, sc[tr])) for tr in ("bass", "gtr", "art", "lead", "drum")) + '},')
    c.append('};')
    open(os.path.join(B, "snd_tab.c"), "w").write("\n".join(c) + "\n")
    open(os.path.join(B, "snd_bin.s"), "w").write('.section .sndbin, "a"\n.balign 4\n.global snd_bin\nsnd_bin:\n.incbin "build/snd.bin"\n')
    print("audio: %d samples, %d bytes of SPU RAM" % (len(tab), len(image)))
main()
