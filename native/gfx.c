// Dungeonheart, native build: the drawing half of src/hw.h, in software, at ART_SCALE times 320 x 240.
// The game calls the same functions as on the PlayStation, in the same 320 x 240 coordinates. Each call is noted
// in a list; gfx_end() draws the list into a 16-bit 5-6-5 frame in horizontal bands, one band a thread (timing
// test of 20 Dec 2026 on the cabinet: the worst frame the design allows took 14 ms on one core and 6 ms on three,
// see docs/NOTES.md), then hands the frame to the libretro side (core.c).
// Colours arrive as the PlayStation wants them, 0xBBGGRR, and a tint multiplies a picture by tint/128 (psx-spx,
// "GPU Render Polygon Commands", texture blending). trans: 0 solid, 1 half, 2 add, 3 subtract; as on the
// console it only acts on pictures from pages marked glow, others are drawn solid (psx-spx, "GPU Semi-Transparency").
#include "hw.h"
#include "assets.h"
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define S ART_SCALE
#define FW (320 * S)
#define FH (240 * S)
u16 dh_fb[FW * FH];
const u16 *dh_art;                       // the pictures, mapped by core.c
u32 frame_count;
void dh_frame_end(void);                 // core.c: give the frame to the frontend and wait for the next one

typedef struct { u16 r[32], g[64], b[32]; u32 tint; } Lut;
enum { OP_RECT, OP_PIC, OP_SCALED, OP_CLIP };
typedef struct { u8 op, flip, trans, opaque; s16 x, y, w, h, dw, dh; u16 col; const u16 *src; const Lut *lut; } Cmd;
#define MAX_CMD 8192
#define MAX_LUT 64
static Cmd cmds[MAX_CMD]; static int ncmd;
static Lut luts[MAX_LUT]; static int nlut;
static int nthreads = 1, quit;
static sem_t go[8], done[8]; static pthread_t th[8];

static u16 rgb565(u32 c) { return (u16)(((c & 0xFF) >> 3) << 11 | (((c >> 8) & 0xFF) >> 2) << 5 | ((c >> 16) & 0xFF) >> 3); }
static const Lut *lut_for(u32 tint) {
    tint &= 0xFFFFFF;
    if (tint == TINT) return 0;
    for (int i = 0; i < nlut; i++) if (luts[i].tint == tint) return &luts[i];
    if (nlut >= MAX_LUT) return &luts[0];
    Lut *l = &luts[nlut++]; l->tint = tint;
    int tr = tint & 0xFF, tg = (tint >> 8) & 0xFF, tb = (tint >> 16) & 0xFF;
    for (int i = 0; i < 32; i++) { int v = i * tr / 128; l->r[i] = (u16)((v > 31 ? 31 : v) << 11); v = i * tb / 128; l->b[i] = (u16)(v > 31 ? 31 : v); }
    for (int i = 0; i < 64; i++) { int v = i * tg / 128; l->g[i] = (u16)((v > 63 ? 63 : v) << 5); }
    return l;
}
static inline u16 tinted(const Lut *l, u16 p) { return l->r[p >> 11] | l->g[(p >> 5) & 63] | l->b[p & 31]; }
static inline u16 blend(int mode, u16 d, u16 p) {
    if (mode == 1) return (u16)(((d & 0xF7DE) >> 1) + ((p & 0xF7DE) >> 1));
    int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31, pr = p >> 11, pg = (p >> 5) & 63, pb = p & 31;
    if (mode == 2) { dr += pr; dg += pg; db += pb; if (dr > 31) dr = 31; if (dg > 63) dg = 63; if (db > 31) db = 31; }
    else { dr -= pr; dg -= pg; db -= pb; if (dr < 0) dr = 0; if (dg < 0) dg = 0; if (db < 0) db = 0; }
    return (u16)(dr << 11 | dg << 5 | db);
}

// A picture number outside the table: the console build drew whatever lay past its table and nobody saw; here it
// would read outside the picture file. It is not drawn, and the first few are named on stderr so they get fixed.
int gfx_bad;
// see FINE, VIEW and SCREEN in src/hw.h: where a 320 x 240 coordinate lands, with the fractions the game gave
int gfx_fine_x, gfx_fine_y, gfx_view_x, gfx_view_y, gfx_screen;
static inline int OX(int x) { return gfx_screen ? x * S : x * S + ((gfx_fine_x * S) >> 8) - ((gfx_view_x * S) >> 8); }
static inline int OY(int y) { return gfx_screen ? y * S : y * S + ((gfx_fine_y * S) >> 8) - ((gfx_view_y * S) >> 8); }
static int ok(int f) {
    if ((unsigned)f < F_COUNT) return 1;
    if (gfx_bad++ < 8) fprintf(stderr, "dungeonheart: picture %d asked for, there are %d (frame %u)\n", f, F_COUNT, frame_count);
    return 0;
}
static Cmd *cmd(int op) { if (ncmd >= MAX_CMD) return 0; Cmd *c = &cmds[ncmd++]; memset(c, 0, sizeof *c); c->op = op; return c; }

void gfx_clip(int x, int y, int w, int h) { Cmd *c = cmd(OP_CLIP); if (!c) return; c->x = x * S; c->y = y * S; c->w = w * S; c->h = h * S; }
void gfx_begin(void) { ncmd = 0; nlut = 0; gfx_fine_x = gfx_fine_y = gfx_view_x = gfx_view_y = gfx_screen = 0; gfx_clip(0, 0, 320, 240); }
int gfx_prims(void) { return ncmd; }
void gfx_rect(int x, int y, int w, int h, u32 rgb, int trans) {
    Cmd *c = cmd(OP_RECT); if (!c) return;
    c->x = OX(x); c->y = OY(y); c->w = w * S; c->h = h * S; c->col = rgb565(rgb); c->trans = trans;
}
static void pic(const Frame *fr, int x0, int y0, int flip, int trans, u32 tint, int opaque) {
    Cmd *c = cmd(OP_PIC); if (!c) return;
    c->x = x0; c->y = y0; c->w = fr->w; c->h = fr->h; c->flip = flip; c->trans = fr->glow ? trans : 0; c->opaque = opaque;
    c->src = dh_art + fr->off; c->lut = lut_for(tint);
}
void gfx_frame(int f, int x, int y, int flip, int trans, u32 tint) {     // flip: bit 0 mirror, bit 1 upside down
    if (!ok(f)) return;
    const Frame *fr = &frames[f];
    if (fr->w <= 1 && fr->h <= 1) return;
    int y0 = (flip & 2) ? OY(y) + fr->oy - fr->h : OY(y) - fr->oy;
    int x0 = (flip & 1) ? OX(x) + fr->ox - fr->w : OX(x) - fr->ox;
    if (x0 >= FW || y0 >= FH || x0 + fr->w <= 0 || y0 + fr->h <= 0) return;
    pic(fr, x0, y0, flip, trans, tint, 0);
}
void gfx_frame_scaled(int f, int x, int y, int num, int den, int trans, u32 tint) {
    if (!ok(f)) return;
    const Frame *fr = &frames[f];
    if (fr->w * num / den < 1 || fr->h * num / den < 1) return;
    Cmd *c = cmd(OP_SCALED); if (!c) return;
    c->w = fr->w; c->h = fr->h; c->dw = fr->w * num / den; c->dh = fr->h * num / den;
    c->x = OX(x) - fr->ox * num / den; c->y = OY(y) - fr->oy * num / den;
    c->trans = fr->glow ? trans : 0; c->src = dh_art + fr->off; c->lut = lut_for(tint);
}
void gfx_tile_page(int page) { (void)page; }
void gfx_tile(int f, int x, int y) { if (ok(f)) pic(&frames[f], OX(x), OY(y), 0, 0, TINT, 1); }

// A shaded tile is the same every frame, so it is shaded once and kept (wall tops fill half of many screens).
#define TC 256
static struct { int f; u32 tint; u16 *px; } tcache[TC];
void gfx_tile_tint(int f, int x, int y, u32 tint) {
    if (!ok(f) || frames[f].w != 16 * S || frames[f].h != 16 * S) return;
    const Frame *fr = &frames[f]; int n = fr->w * fr->h, k = (f * 31 + (tint & 0xFFFFFF) * 7) % TC;
    if (!tcache[k].px) tcache[k].px = malloc(16 * S * 16 * S * 2);
    if (tcache[k].f != f + 1 || tcache[k].tint != tint) {
        const Lut *l = lut_for(tint); const u16 *s = dh_art + fr->off;
        for (int i = 0; i < n; i++) tcache[k].px[i] = l ? tinted(l, s[i]) : s[i];
        tcache[k].f = f + 1; tcache[k].tint = tint;
    }
    Cmd *c = cmd(OP_PIC); if (!c) return;
    c->x = OX(x); c->y = OY(y); c->w = fr->w; c->h = fr->h; c->opaque = 1; c->src = tcache[k].px;
}

static int glyph(char c) {
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c < ' ' || c > 'Z') return -1;
    return F_CH_0 + (c - ' ');
}
void gfx_text(int x, int y, const char *s, u32 rgb) {
    int x0 = x;
    for (; *s; s++) {
        if (*s == '\n') { y += 10; x = x0; continue; }
        int g = glyph(*s);
        if (g >= 0 && *s != ' ') {
            pic(&frames[g], OX(x + 1), OY(y + 1), 0, 0, 0x000000, 0);
            pic(&frames[g], OX(x), OY(y), 0, 0, rgb, 0);
        }
        x += 7;
    }
}
void gfx_num(int x, int y, u32 v, int digits, u32 rgb) {
    char b[12]; int i = digits; b[i] = 0;
    while (i--) { b[i] = '0' + v % 10; v /= 10; }
    gfx_text(x, y, b, rgb);
}

// ------------------------------------------------------------------------------------------------ drawing a band
static void draw_band(int by0, int by1) {
    int cx0 = 0, cy0 = by0, cx1 = FW, cy1 = by1;
    for (int n = 0; n < ncmd; n++) {
        const Cmd *c = &cmds[n];
        if (c->op == OP_CLIP) {
            cx0 = c->x < 0 ? 0 : c->x; cx1 = c->x + c->w > FW ? FW : c->x + c->w;
            cy0 = c->y > by0 ? c->y : by0; cy1 = c->y + c->h < by1 ? c->y + c->h : by1;
            continue;
        }
        int w = c->op == OP_SCALED ? c->dw : c->w, h = c->op == OP_SCALED ? c->dh : c->h;
        int x0 = c->x < cx0 ? cx0 : c->x, x1 = c->x + w > cx1 ? cx1 : c->x + w;
        int y0 = c->y < cy0 ? cy0 : c->y, y1 = c->y + h > cy1 ? cy1 : c->y + h;
        if (x0 >= x1 || y0 >= y1) continue;
        if (c->op == OP_RECT) {
            for (int y = y0; y < y1; y++) {
                u16 *d = dh_fb + y * FW;
                if (!c->trans) for (int x = x0; x < x1; x++) d[x] = c->col;
                else for (int x = x0; x < x1; x++) d[x] = blend(c->trans, d[x], c->col);
            }
        } else if (c->op == OP_PIC) {
            const Lut *l = c->lut; int mode = c->trans;
            for (int y = y0; y < y1; y++) {
                int sy = y - c->y; if (c->flip & 2) sy = c->h - 1 - sy;
                u16 *d = dh_fb + y * FW + x0; int cnt = x1 - x0;
                if (c->opaque) { memcpy(d, c->src + sy * c->w + (x0 - c->x), cnt * 2); continue; }
                const u16 *s; int step;
                if (c->flip & 1) { s = c->src + sy * c->w + (c->w - 1 - (x0 - c->x)); step = -1; } else { s = c->src + sy * c->w + (x0 - c->x); step = 1; }
                if (!l && !mode) { for (int i = 0; i < cnt; i++, s += step) if (*s) d[i] = *s; }
                else if (!mode)  { for (int i = 0; i < cnt; i++, s += step) if (*s) d[i] = tinted(l, *s); }
                else for (int i = 0; i < cnt; i++, s += step) if (*s) { u16 p = l ? tinted(l, *s) : *s; d[i] = blend(mode, d[i], p); }
            }
        } else {
            const Lut *l = c->lut; int mode = c->trans;
            for (int y = y0; y < y1; y++) {
                const u16 *row = c->src + ((y - c->y) * c->h / c->dh) * c->w; u16 *d = dh_fb + y * FW;
                for (int x = x0; x < x1; x++) {
                    u16 p = row[(x - c->x) * c->w / c->dw]; if (!p) continue;
                    if (l) p = tinted(l, p);
                    d[x] = mode ? blend(mode, d[x], p) : p;
                }
            }
        }
    }
}
static void *worker(void *a) {
    int k = (int)(long)a;
    for (;;) { sem_wait(&go[k]); if (quit) return 0; draw_band(FH * k / nthreads, FH * (k + 1) / nthreads); sem_post(&done[k]); }
}
void gfx_init(void) {
    const char *e = getenv("DH_THREADS");
    long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    nthreads = e ? atoi(e) : cpus >= 4 ? 3 : cpus >= 2 ? 2 : 1;        // three bands on the cabinet's four cores
    if (nthreads < 1) nthreads = 1; if (nthreads > 8) nthreads = 8;
    for (int k = 1; k < nthreads; k++) { sem_init(&go[k], 0, 0); sem_init(&done[k], 0, 0); pthread_create(&th[k], 0, worker, (void *)(long)k); }
}
void gfx_stop(void) { quit = 1; for (int k = 1; k < nthreads; k++) { sem_post(&go[k]); pthread_join(th[k], 0); } nthreads = 1; quit = 0; }
void gfx_end(void) {
    for (int k = 1; k < nthreads; k++) sem_post(&go[k]);
    draw_band(0, FH / nthreads);
    for (int k = 1; k < nthreads; k++) sem_wait(&done[k]);
    frame_count++;
    dh_frame_end();
}
// The pictures are mapped from the file and read in when the game starts; asking for a page reads it again if the
// system had to let it go, so nothing is fetched from the card in the middle of a fight.
void gfx_need(int first, int n) {
    volatile u32 sum = 0;
    for (int p = first; p < first + n && p < PAGE_COUNT; p++) {
        const u8 *b = (const u8 *)dh_art + page_start[p];
        for (u32 i = 0; i < page_bytes[p]; i += 4096) sum += b[i];
    }
}
void gfx_load_page(int page) { gfx_need(page, 1); }
