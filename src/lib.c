#include "hw.h"
#ifndef NATIVE
void *memset(void *d, int c, u32 n) { u8 *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, u32 n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }
#endif
static u32 seed = 0x2545F491;
void rnd_seed(u32 s) { seed = s ? s : 1; }
u32 rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }   // xorshift32
int isqrt(int v) { int r = 0, b = 1 << 30; if (v <= 0) return 0; while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
