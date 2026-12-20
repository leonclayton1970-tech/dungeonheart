// PlayStation hardware registers used by the kernel. Reference: psx-spx (https://psx-spx.consoledev.net/).
#ifndef HW_H
#define HW_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
typedef signed char s8; typedef short s16; typedef int s32;
#define REG32(a) (*(volatile u32 *)(a))
#define REG16(a) (*(volatile u16 *)(a))
#define REG8(a)  (*(volatile u8 *)(a))
#define GP0      REG32(0xBF801810)
#define GP1      REG32(0xBF801814)
#define GPUSTAT  REG32(0xBF801814)
#define I_STAT   REG32(0xBF801070)
#define I_MASK   REG32(0xBF801074)
#define DPCR     REG32(0xBF8010F0)
#define D2_MADR  REG32(0xBF8010A0)
#define D2_BCR   REG32(0xBF8010A4)
#define D2_CHCR  REG32(0xBF8010A8)
#define D4_MADR  REG32(0xBF8010C0)
#define D4_BCR   REG32(0xBF8010C4)
#define D4_CHCR  REG32(0xBF8010C8)
#define JOY_DATA REG8(0xBF801040)
#define JOY_STAT REG16(0xBF801044)
#define JOY_MODE REG16(0xBF801048)
#define JOY_CTRL REG16(0xBF80104A)
#define JOY_BAUD REG16(0xBF80104E)
#define SCREEN_W 320
#define SCREEN_H 240

// gfx.c
extern u32 frame_count;
void gfx_init(void);
void gfx_need(int first, int n);              // load pages first..first+n-1 unless they are already in their slots
void gfx_load_page(int page);                 // texture page and its colour table into VRAM
void gfx_begin(void);
void gfx_end(void);                           // send the frame, wait for vblank, flip
void gfx_clip(int x, int y, int w, int h);    // drawing window on the back buffer
void gfx_rect(int x, int y, int w, int h, u32 rgb, int trans);   // trans: 0 solid, 1 half, 2 add, 3 subtract
void gfx_frame(int f, int x, int y, int flip, int trans, u32 tint);
void gfx_frame_scaled(int f, int x, int y, int num, int den, int trans, u32 tint);
// Smooth movement on the native build (asked for at the first play test, 20 Dec 2026).
// Positions carry eight fraction bits that a 320 x 240 picture cannot show, so things moved a whole pixel at a time,
// three screen pixels on the cabinet. The native drawing takes the fraction as well: FINE(x, y) gives the fraction
// of a world position for the draws that follow, until FINE0(); VIEW(x, y) gives the camera's fraction for
// everything in the world; SCREEN(1) ... SCREEN(0) brackets something at a fixed place on the screen (a boss's
// health bar) drawn in the middle of the world. On the console all four are empty and nothing changes.
#ifdef NATIVE
extern int gfx_fine_x, gfx_fine_y, gfx_view_x, gfx_view_y, gfx_screen;      // fractions in 1/256 px
#define FINE(wx, wy) (gfx_fine_x = (wx) & 255, gfx_fine_y = (wy) & 255)
#define FINE0() (gfx_fine_x = gfx_fine_y = 0)
#define VIEW(wx, wy) (gfx_view_x = (wx) & 255, gfx_view_y = (wy) & 255)
#define SCREEN(on) (gfx_screen = (on))
#else
#define FINE(wx, wy) ((void)0)
#define FINE0() ((void)0)
#define VIEW(wx, wy) ((void)0)
#define SCREEN(on) ((void)0)
#endif
void gfx_tile_page(int page);
void gfx_tile(int f, int x, int y);
void gfx_tile_tint(int f, int x, int y, u32 tint);
void gfx_text(int x, int y, const char *s, u32 rgb);
void gfx_num(int x, int y, u32 v, int digits, u32 rgb);
int  gfx_prims(void);
#define TINT 0x808080

// pad.c
u16  pad_read(int port);                      // buttons, 1 = pressed
#define PAD_SELECT 0x0001
#define PAD_START  0x0008
#define PAD_UP     0x0010
#define PAD_RIGHT  0x0020
#define PAD_DOWN   0x0040
#define PAD_LEFT   0x0080
#define PAD_L2     0x0100
#define PAD_R2     0x0200
#define PAD_L1     0x0400
#define PAD_R1     0x0800
#define PAD_TRI    0x1000
#define PAD_CIRCLE 0x2000
#define PAD_CROSS  0x4000
#define PAD_SQUARE 0x8000

// lib.c
#ifdef NATIVE                                   // the native build (native/) uses the C library's own
#include <string.h>
#else
void *memset(void *d, int c, u32 n);
void *memcpy(void *d, const void *s, u32 n);
#endif
u32  rnd(void);
void rnd_seed(u32 s);
int  isqrt(int v);
#endif
