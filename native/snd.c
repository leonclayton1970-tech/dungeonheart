// Dungeonheart, native build: the sound chip that src/snd.c drives, in software. src/snd.c is compiled as it is
// and writes the same 24 voice registers; this file plays them the way the PlayStation's SPU is documented to
// (psx-spx, "Sound Processing Unit": ADPCM samples, 4.12 pitch, ADSR envelope, voice and main volume), written
// from that description. Samples are the same ADPCM image the console build uploads (build/snd.bin, its first
// byte at chip address 0x1010). Each sample is decoded once, when first keyed. Between samples the chip uses a
// four-point Gaussian; this uses a straight line, as the cabinet's emulator was set to ("simple").
#include "hw.h"
#include <stdlib.h>
extern const u8 snd_bin[]; extern const unsigned int snd_bin_size;
u16 spu_reg[0x200];
#define VREG(v, r) spu_reg[((v) * 16 + (r)) >> 1]
#define BASE 0x1010
#define MAIN_VOL 0x2C00                  // what snd_upload() sets on the console
// The emulator the sound was first judged through plays the chip at three quarters (PCSX ReARMed's sound volume
// setting, 768 of 1024 by default). Measured 20 Dec 2026: without this the native build was 1.34 times as loud as
// the console build in the same 30 s of play, and clipped. With it the levels agree.
#define OUT_GAIN 768

typedef struct { u32 addr; s16 *pcm; int len, loop; } Wave;      // loop: sample index to go back to, or -1 for a one-shot
static Wave waves[256]; static int nwaves;
typedef struct { const Wave *w; u32 pos; int on, phase, level, wait; u32 adsr; } Voice;   // pos: 20.12
enum { ATTACK, DECAY, SUSTAIN, RELEASE };
static Voice voice[24];

static const Wave *wave_at(u32 addr) {
    for (int i = 0; i < nwaves; i++) if (waves[i].addr == addr) return &waves[i];
    if (nwaves >= 256 || addr < BASE || addr - BASE >= snd_bin_size) return 0;
    static const int f0[5] = { 0, 60, 115, 98, 122 }, f1[5] = { 0, 0, -52, -55, -60 };
    const u8 *b = snd_bin + (addr - BASE), *end = snd_bin + snd_bin_size;
    int blocks = 0; for (const u8 *q = b; q + 16 <= end; q += 16) { blocks++; if (q[1] & 1) break; }
    Wave *w = &waves[nwaves++]; w->addr = addr; w->pcm = malloc((blocks * 28 + 1) * sizeof(s16)); w->len = blocks * 28; w->loop = -1;
    int old = 0, older = 0, n = 0, loop_blk = 0;
    for (int k = 0; k < blocks; k++, b += 16) {
        int shift = b[0] & 15, f = (b[0] >> 4) & 7; if (shift > 12) shift = 9; if (f > 4) f = 0;
        if (b[1] & 4) loop_blk = k;
        if ((b[1] & 3) == 3) w->loop = loop_blk * 28;
        for (int i = 0; i < 28; i++) {
            int nib = (b[2 + i / 2] >> ((i & 1) * 4)) & 15;
            int s = (s16)(nib << 12) >> shift;
            s += (old * f0[f] + older * f1[f] + 32) >> 6;
            if (s > 32767) s = 32767; if (s < -32768) s = -32768;
            older = old; old = s; w->pcm[n++] = (s16)s;
        }
    }
    w->pcm[n] = w->loop >= 0 ? w->pcm[w->loop] : 0;
    return w;
}
void spu_kon(u32 mask) {
    for (int v = 0; v < 24; v++) if (mask & (1u << v)) {
        Voice *q = &voice[v];
        q->w = wave_at((u32)VREG(v, 6) << 3); q->pos = 0; q->on = q->w != 0; q->phase = ATTACK; q->level = 0; q->wait = 0;
        q->adsr = VREG(v, 8) | ((u32)VREG(v, 10) << 16);
    }
}
void spu_koff(u32 mask) { for (int v = 0; v < 24; v++) if ((mask & (1u << v)) && voice[v].on) { voice[v].phase = RELEASE; voice[v].wait = 0; } }

// One envelope step (psx-spx, "SPU Volume and ADSR Generator").
static void env_step(Voice *q) {
    u32 a = q->adsr; int shift, step, expo, dec;
    if (q->phase == ATTACK)       { expo = (a >> 15) & 1; shift = (a >> 10) & 31; step = 7 - ((a >> 8) & 3); dec = 0; }
    else if (q->phase == DECAY)   { expo = 1; shift = (a >> 4) & 15; step = -8; dec = 1; }
    else if (q->phase == SUSTAIN) { expo = (a >> 31) & 1; dec = (a >> 30) & 1; shift = (a >> 24) & 31; step = dec ? -8 + (int)((a >> 22) & 3) : 7 - (int)((a >> 22) & 3); }
    else                          { expo = (a >> 21) & 1; shift = (a >> 16) & 31; step = -8; dec = 1; }
    int cycles = 1 << (shift > 11 ? shift - 11 : 0), st = step << (shift < 11 ? 11 - shift : 0);
    if (expo && !dec && q->level > 0x6000) cycles *= 4;
    if (expo && dec) st = st * q->level / 0x8000;
    q->wait = cycles; q->level += st;
    if (q->level > 0x7FFF) q->level = 0x7FFF; if (q->level < 0) q->level = 0;
    if (q->phase == ATTACK && q->level >= 0x7FFF) q->phase = DECAY;
    if (q->phase == DECAY && q->level <= (int)(((a & 15) + 1) * 0x800)) q->phase = SUSTAIN;
    if (q->phase == RELEASE && q->level == 0) q->on = 0;
}
void spu_mix(s16 *out, int frames) {                    // interleaved stereo at 44,100 Hz
    for (int i = 0; i < frames; i++) {
        int l = 0, r = 0;
        for (int v = 0; v < 24; v++) {
            Voice *q = &voice[v]; if (!q->on) continue;
            if (--q->wait <= 0) env_step(q);
            int k = q->pos >> 12, fr = q->pos & 0xFFF;
            int s = q->w->pcm[k] + (((q->w->pcm[k + 1] - q->w->pcm[k]) * fr) >> 12);
            s = (s * q->level) >> 15;
            l += (s * ((s16)VREG(v, 0) * 2)) >> 15; r += (s * ((s16)VREG(v, 2) * 2)) >> 15;
            int p = VREG(v, 4); if (p > 0x3FFF) p = 0x3FFF;
            q->pos += p;
            if ((int)(q->pos >> 12) >= q->w->len) {
                if (q->w->loop >= 0) q->pos -= (u32)(q->w->len - q->w->loop) << 12;
                else q->on = 0;
            }
        }
        l = (((l * (MAIN_VOL * 2)) >> 15) * OUT_GAIN) >> 10; r = (((r * (MAIN_VOL * 2)) >> 15) * OUT_GAIN) >> 10;
        if (l > 32767) l = 32767; if (l < -32768) l = -32768; if (r > 32767) r = 32767; if (r < -32768) r = -32768;
        out[i * 2] = (s16)l; out[i * 2 + 1] = (s16)r;
    }
}
