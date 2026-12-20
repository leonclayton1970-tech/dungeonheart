// Sound on the SPU: 24 voices. 0 to 14 effects, 15 and 16 to 21 and 23 the score, 22 the heartbeat (LLD p.16).
// No speech since 19 Dec 2026 (play test: the spoken words did not come across); the banners carry the words.
// Register layout from the PlayStation hardware notes (psx-spx, "Sound Processing Unit").
#include "game.h"

typedef struct { u32 addr; u16 pitch, vol; } Smp;
extern const Smp snd_tab[];
extern const int snd_drum0, snd_bass0, snd_open0, snd_chug0, snd_lead0;
extern const u8 zone_bass[], zone_gtr[], zone_lead[];
extern const u16 music_thr[];
extern const unsigned int snd_bin_size;
extern const u8 snd_bin[];
extern const u8 scores[][5][512];    // per world: bass, guitar note, guitar articulation, lead, drums (tools/build_audio.py, arrange)
int music_world;                     // 0 = World 1; set when a floor loads

#ifdef NATIVE                            // native/snd.c plays the same registers; a key write is a call there, since two in one frame must both count
extern u16 spu_reg[]; void spu_kon(u32 mask); void spu_koff(u32 mask);
#define SPU16(a) (spu_reg[(a) >> 1])
#define KON_LO(x)  spu_kon((x) & 0xFFFF)
#define KON_HI(x)  spu_kon((u32)(x) << 16)
#define KOFF_LO(x) spu_koff((x) & 0xFFFF)
#define KOFF_HI(x) spu_koff((u32)(x) << 16)
#else
#define SPU16(a) (*(volatile u16 *)(0x1F801C00 + (a)))
#define KON_LO(x)  (SPU_KON_LO = (x))
#define KON_HI(x)  (SPU_KON_HI = (x))
#define KOFF_LO(x) (SPU_KOFF_LO = (x))
#define KOFF_HI(x) (SPU_KOFF_HI = (x))
#endif
#define VOICE(v, r) SPU16((v) * 16 + (r))
#define SPU_KON_LO  SPU16(0x188)
#define SPU_KON_HI  SPU16(0x18A)
#define SPU_KOFF_LO SPU16(0x18C)
#define SPU_KOFF_HI SPU16(0x18E)
#define SPU_ADDR    SPU16(0x1A6)
#define SPU_CNT     SPU16(0x1AA)
#define SPU_TCTRL   SPU16(0x1AC)
#define SPU_STAT    SPU16(0x1AE)
#define DPCR_   (*(volatile u32 *)0x1F8010F0)

int snd_last, snd_count, heart_bpm;
static int next_voice, heart_acc, music_on, music_step, music_acc, music_layers;
static u8 last_played[64];
static u32 now;

#ifndef NATIVE
static void wait_stat(int mask, int want) { for (int i = 0; i < 100000 && (SPU_STAT & mask) != want; i++) ; }

#endif
static void key_on(int v) { if (v < 16) KON_LO(1 << v); else KON_HI(1 << (v - 16)); }

static u32 kon;                           // score voices to start at the end of this step, in one write
static void voice_set(int v, int smp, int pitch, int vl, int vr, int adsr1, int adsr2) {
    const Smp *s = &snd_tab[smp];
    VOICE(v, 0) = vl; VOICE(v, 2) = vr;
    VOICE(v, 4) = pitch ? pitch : s->pitch;
    VOICE(v, 6) = s->addr >> 3;
    VOICE(v, 8) = adsr1; VOICE(v, 10) = adsr2;
}
static void voice_play(int v, int smp, int pitch, int vol, int adsr1, int adsr2) { voice_set(v, smp, pitch, vol, vol, adsr1, adsr2); key_on(v); }

void snd_init(void) {}                    // the chip is set up by snd_upload, from crt0
#ifndef NATIVE
// Called from crt0 before .bss is cleared: it must use no static memory, only the stack and the chip's registers.
void snd_upload(void) {
    SPU_CNT = 0; wait_stat(0x7FF, 0);
    SPU16(0x180) = 0x2C00; SPU16(0x182) = 0x2C00;               // main volume (0x3000 until 19 Dec 2026: the heavier score and shot touched full scale in the forge)
    SPU16(0x184) = 0; SPU16(0x186) = 0;                         // reverb out
    SPU_KOFF_LO = 0xFFFF; SPU_KOFF_HI = 0xFF;
    SPU16(0x190) = 0; SPU16(0x192) = 0; SPU16(0x194) = 0; SPU16(0x196) = 0; SPU16(0x198) = 0; SPU16(0x19A) = 0;   // no FM, noise, reverb
    SPU16(0x1B0) = 0; SPU16(0x1B2) = 0; SPU16(0x1B4) = 0; SPU16(0x1B6) = 0;                                       // CD and external in off
    SPU_TCTRL = 4;
    SPU_ADDR = 0x1010 >> 3;
    SPU_CNT = 0x0020; wait_stat(0x30, 0x20);                    // DMA write mode
    DPCR_ |= 0x000B0000;
    D4_MADR = (u32)snd_bin;
    D4_BCR = (((snd_bin_size + 63) / 64) << 16) | 16;
    D4_CHCR = 0x01000201;
    for (int i = 0; i < 4000000 && (D4_CHCR & 0x01000000); i++) ;
    SPU_CNT = 0; wait_stat(0x30, 0);
    SPU_CNT = 0xC000;                                           // on, unmuted
    for (int v = 0; v < 24; v++) { VOICE(v, 0) = 0; VOICE(v, 2) = 0; }
}
#endif

void snd_play(int id) {
    snd_last = id; snd_count++;
    if (id >= S_COUNT) return;
#ifdef MUSIC_ONLY                                               // test build (touch src/snd.c; make EXTRA=-DMUSIC_ONLY=2): the score alone, one layer, to record
    return;
#endif
    if ((u8)(now - last_played[id]) < 5 && now >= 5) return;    // same effect at most once per 80 ms
    last_played[id] = now;
    int v = next_voice; if (++next_voice >= 15) next_voice = 0;
    if (id == S_HEART) v = 22;
    voice_play(v, id, 0, snd_tab[id].vol, 0x00FF, 0x0000);
}

void snd_heart(int bpm) { heart_bpm = bpm; }
#define SCORE_VOICES 0x00BF8000u                                 // 15 crash, 16 bass, 17 and 18 guitars, 19 lead, 20 kick, 21 snare, 23 hat
void snd_music(int on, int layers) {
    if (on && !music_on) { music_step = 0; music_acc = 0; }
    if (!on && music_on) { KOFF_LO(SCORE_VOICES & 0xFFFF); KOFF_HI(SCORE_VOICES >> 16); }
    music_on = on; music_layers = layers;
#ifdef MUSIC_ONLY
    music_layers = MUSIC_ONLY;
#endif
}

// A note on an instrument: the sample recorded nearest to it (zones), shifted to pitch. snd_tab holds, for each
// instrument sample, the pitch at which it sounds middle C.
static int note_pitch(int smp, int n) {
    static const u16 semi[12] = { 4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732 };   // 2^(k/12) in 4.12
    int o = n / 12, p = (snd_tab[smp].pitch * semi[n % 12]) >> 12;
    p = o >= 5 ? p << (o - 5) : p >> (5 - o);
    return p > 0x3FFF ? 0x3FFF : p;
}
static int zone(const u8 *z, int n) { int k = 0; while (n >= z[k]) k++; return k; }
static void note(int v, int smp, int n, int detune, int vl, int vr, int adsr2) {
    int p = note_pitch(smp, n); if (detune) p += p / detune;
    voice_set(v, smp, p, vl, vr, 0x00FF, adsr2); kon |= 1u << v;
}
static void drum(int v, int which, int vol) { voice_set(v, snd_drum0 + which, 0, vol, vol, 0x00FF, 0x0000); kon |= 1u << v; }

// The band, by how hard the room is pressing (the brief of 19 Dec 2026 asked for something modern and heavy):
// calm     bass, held power chords, kick, snare and hat
// danger   adds the palm-muted guitar between the chords, the extra chords and the crash
// angry    adds the lead guitar and the double kick
// Envelopes (psx-spx, "SPU Volume and ADSR Generator"): a held note falls away exponentially, sustain shift 14, 15
// and 16 are time constants of 0.74, 1.5 and 3 s; a stopped note is gone in about 12 ms so the guitars stop dead.
void snd_tick(void) {
    now++;
    if (heart_bpm > 0) {
        heart_acc += heart_bpm;
        if (heart_acc >= 3600) { heart_acc -= 3600; snd_play(S_HEART); }
    }
    if (!music_on) return;
    music_acc += 256;
    int thr = music_thr[music_world];
    if (music_acc < thr) return;
    music_acc -= thr;
    const u8 (*sc)[512] = scores[music_world];
    int st = music_step, n, L = music_layers;
    u32 koff = 0; kon = 0;
    n = sc[0][st];
    if (n == 255) koff |= 1 << 16; else if (n) note(16, snd_bass0 + zone(zone_bass, n), n, 0, 0x0D70, 0x0D70, 0xCE0A);
    int a = sc[2][st]; n = sc[1][st];
    if (a == 255) koff |= 3 << 17;
    else if (a == 2 || (a == 3 && L >= 1)) {
        int z = snd_open0 + zone(zone_gtr, n);
        note(17, z, n, 0, 0x0AE0, 0x0385, 0xCF08); note(18, z, n, 400, 0x0385, 0x0AE0, 0xCF08);
    } else if (a == 1 && L >= 1) {
        int z = snd_chug0 + zone(zone_gtr, n);
        note(17, z, n, 0, 0x0AE0, 0x0385, 0x0008); note(18, z, n, 400, 0x0385, 0x0AE0, 0x0008);
    }
    n = sc[3][st];
    if (n == 255 || (n && L < 2)) koff |= 1 << 19; else if (n) note(19, snd_lead0 + zone(zone_lead, n), n, 0, 0x0B85, 0x0B85, 0xD009);
    int d = sc[4][st];
    if ((d & 1) || ((d & 16) && L >= 2)) drum(20, 0, 0x1000);
    if (d & 2) drum(21, 1, 0x0E14);
    if (d & 4) drum(23, 2, 0x047B);
    if ((d & 8) && L >= 1) drum(15, 3, 0x0666);
    koff &= ~kon;
    if (koff) { KOFF_LO(koff & 0xFFFF); KOFF_HI(koff >> 16); }
    if (kon) { KON_LO(kon & 0xFFFF); KON_HI(kon >> 16); }
    music_step = (st + 1) & 511;
}
