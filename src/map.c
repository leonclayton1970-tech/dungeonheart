// Map: cell kinds, automatic tiles, collision, a shared flow field toward the player (LLD p.3, p.11, p.19).
#include "game.h"

static int map_world = 1;

u8 cell[MAP_W * MAP_H], tile_gfx[MAP_W * MAP_H], flow[MAP_W * MAP_H];
static u8 deco[MAP_W * MAP_H];
int map_w, map_h;
static u16 queue[MAP_W * MAP_H];

#define AT(x, y) ((y) * MAP_W + (x))

static int solid_kind(int k) { return k == C_WALL || k == C_GATE || k == C_SECRET || k == C_OBST || k == C_SHRINE || k == C_SOFT || k == C_DEEP; }

int map_solid(int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h) return 1;
    return solid_kind(cell[AT(tx, ty)]);
}
int map_block(int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h) return 1;
    return solid_kind(cell[AT(tx, ty)]) && cell[AT(tx, ty)] != C_DEEP;
}
int map_solid_px(s32 x, s32 y) { return map_solid((x >> FP) >> 4, (y >> FP) >> 4); }

static u32 hash(int x, int y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

// tile sheet rows: 0 floors, 1 wall face upper, 2 wall face lower, 3 wall tops, 4 doors, 5 hazards, 6 obstacles, 7 more floors
static int wallish(int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h) return 1;
    int k = cell[AT(tx, ty)];
    return k == C_WALL || k == C_SECRET;
}

static void retile(int tx, int ty) {
    int i = AT(tx, ty), k = cell[i];
    u32 h = hash(tx, ty);
    int t;
    if (deco[i]) { tile_gfx[i] = deco[i] - 1; return; }
    switch (k) {
    case C_WALL: case C_SECRET: {
        int below = wallish(tx, ty + 1), below2 = wallish(tx, ty + 2);
        if (!below) {                                   // lower half of a wall face
            t = 16 + (h % 3);
            if (k == C_SECRET) t = 22;
            else if ((tx % 6) == 2 && wallish(tx, ty - 1)) t = 19;      // under a torch
            else if ((tx % 6) == 5 && wallish(tx, ty - 1)) t = 20;      // banner
        } else if (!below2) {                           // upper half
            t = 8 + (h % 3);
            if (k == C_SECRET) t = 14;
            else if ((tx % 6) == 2) t = 11;
            else if ((tx % 6) == 5) t = 12;
        } else {
            // Wall top. Beside a room it is a lit cap with a pale rim on each edge that meets floor, so the edge of
            // what can be walked on is always drawn (tiles 64 to 95, made by tools/build_assets.py); deeper in it
            // stays dark. A cap is any top with open ground within one tile, or with a wall face beneath it.
            int open = 0;
            for (int dy = -1; dy <= 3 && !open; dy++)
                for (int dx = -1; dx <= 1; dx++) if (!wallish(tx + dx, ty + dy)) { open = 1; break; }
            if (!open) t = (k == C_SECRET) ? 24 : 24 + ((h >> 4) & 1);
            else {
                int w = !wallish(tx - 1, ty), e = !wallish(tx + 1, ty), n = !wallish(tx, ty - 1);
                t = 64 | w | (e << 1) | (n << 2);
                if (!w && !n && !wallish(tx - 1, ty - 1)) t |= 8;
                if (!e && !n && !wallish(tx + 1, ty - 1)) t |= 16;
            }
        }
        break; }
    case C_SPIKE: t = 40; break;
    case C_EXIT: t = 38; break;
    case C_GATE: t = 32; break;
    case C_OBST: t = 48 + (h % 4); break;
    case C_SHRINE: t = 55; break;
    case C_SOFT: t = 52; break;                         // the breakable thing in each world's obstacle row
    case C_WATER: t = 60; break;                        // world 4: shallow water, two frames
    case C_DEEP: t = map_world == 5 ? 46 : 62; break;   // deep water, two frames; lava in the forge
    case C_BELT_E: t = 60; break;                       // world 5: conveyors, two frames each
    case C_BELT_S: t = 62; break;
    case C_PLATE: t = 43; break;
    case C_SAFE: t = 56 + ((tx + ty) & 1); break;
    case C_TREASURE: t = 58 + (h & 1); break;
    default:
        t = h % 11; if (t > 7) t = t & 3;               // mostly plain flagstones
        if (t == 6 || t == 7) t = (h >> 8) % 4 ? (h >> 5) & 3 : t;
        break;
    }
    tile_gfx[i] = t;
}

int tile_base = F_T_0_0, tile_page = PAGE_TILES;
void map_load(const FloorDef *f) {
    map_w = f->w; map_h = f->h;
    map_world = f->world;
    if (f->world == 7) { tile_base = F_Z_0_0; tile_page = PAGE_TILES7; }
    else if (f->world == 6) { tile_base = F_Y_0_0; tile_page = PAGE_TILES6; }
    else if (f->world == 5) { tile_base = F_X_0_0; tile_page = PAGE_TILES5; }
    else if (f->world == 4) { tile_base = F_W_0_0; tile_page = PAGE_TILES4; }
    else if (f->world == 3) { tile_base = F_V_0_0; tile_page = PAGE_TILES3; }
    else if (f->world == 2) { tile_base = F_U_0_0; tile_page = PAGE_TILES2; } else { tile_base = F_T_0_0; tile_page = PAGE_TILES; }
    gfx_need(tile_page, 1);
    memset(cell, C_WALL, sizeof cell);
    memset(deco, 0, sizeof deco);
    for (int y = 0; y < map_h; y++)
        for (int x = 0; x < map_w; x++) {
            cell[AT(x, y)] = f->cells[y * map_w + x];
            deco[AT(x, y)] = f->deco ? f->deco[y * map_w + x] : 0;
        }
    for (int y = 0; y < map_h; y++)
        for (int x = 0; x < map_w; x++) retile(x, y);
}

void map_set(int tx, int ty, int kind) {
    if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h) return;
    cell[AT(tx, ty)] = kind; deco[AT(tx, ty)] = 0;
    for (int y = ty - 3; y <= ty + 2; y++)
        for (int x = tx - 1; x <= tx + 1; x++)
            if (x >= 0 && y >= 0 && x < map_w && y < map_h) retile(x, y);
}

void map_tile(int tx, int ty, int t) { deco[AT(tx, ty)] = t + 1; tile_gfx[AT(tx, ty)] = t; }

// Move a box of half-size r by (dx, dy), X then Y (p.3). Returns bit 1 if X was blocked, bit 2 if Y was.
static int box_hits(s32 x, s32 y, int r) {
    int x0 = ((x >> FP) - r) >> 4, x1 = ((x >> FP) + r - 1) >> 4;
    int y0 = ((y >> FP) - r) >> 4, y1 = ((y >> FP) + r - 1) >> 4;
    for (int ty = y0; ty <= y1; ty++)
        for (int tx = x0; tx <= x1; tx++)
            if (map_solid(tx, ty)) return 1;
    return 0;
}

int map_move(s32 *x, s32 *y, int dx, int dy, int r) {
    int blocked = 0;
    if (dx) {
        s32 nx = *x + dx;
        if (!box_hits(nx, *y, r)) *x = nx;
        else {
            blocked |= 1;
            int step = dx > 0 ? 64 : -64;               // close the gap a quarter pixel at a time
            for (int i = 0; i < 8; i++) { if (box_hits(*x + step, *y, r)) break; *x += step; }
        }
    }
    if (dy) {
        s32 ny = *y + dy;
        if (!box_hits(*x, ny, r)) *y = ny;
        else {
            blocked |= 2;
            int step = dy > 0 ? 64 : -64;
            for (int i = 0; i < 8; i++) { if (box_hits(*x, *y + step, r)) break; *y += step; }
        }
    }
    return blocked;
}

// Wall events must leave a way on (p.7): breadth-first from a tile to any stair, shut gates counted as open.
int map_exit_reach(int tx, int ty) {
    static u8 seen[MAP_W * MAP_H];
    int head = 0, tail = 0, any = 0;
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < MAP_W * MAP_H; i++) if (cell[i] == C_EXIT) any = 1;
    if (!any) return 1;
    seen[AT(tx, ty)] = 1; queue[tail++] = AT(tx, ty);
    while (head < tail) {
        int i = queue[head++], x = i % MAP_W, y = i / MAP_W;
        if (cell[i] == C_EXIT) return 1;
        static const s8 dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; k++) {
            int nx = x + dx[k], ny = y + dy[k], n = AT(nx, ny);
            if (nx < 0 || ny < 0 || nx >= map_w || ny >= map_h || seen[n]) continue;
            if (solid_kind(cell[n]) && cell[n] != C_GATE) continue;
            seen[n] = 1; queue[tail++] = n;
        }
    }
    return 0;
}

// Breadth-first flow field from the player's tile (p.19). flow[] holds the distance in tiles, 255 = unreachable.
void map_flow(int tx, int ty) {
    memset(flow, 255, sizeof flow);
    if (map_solid(tx, ty)) return;
    int head = 0, tail = 0;
    flow[AT(tx, ty)] = 0; queue[tail++] = AT(tx, ty);
    while (head < tail) {
        int i = queue[head++], x = i % MAP_W, y = i / MAP_W, d = flow[i];
        if (d >= 60) continue;
        static const s8 ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; k++) {
            int nx = x + ox[k], ny = y + oy[k];
            if (nx < 0 || ny < 0 || nx >= map_w || ny >= map_h) continue;
            int j = AT(nx, ny);
            if (flow[j] != 255 || solid_kind(cell[j])) continue;
            flow[j] = d + 1; queue[tail++] = j;
        }
    }
}

// Line of sight between two points, sampled every 8 pixels.
int map_los(s32 x0, s32 y0, s32 x1, s32 y1) {
    int dx = (x1 - x0) >> FP, dy = (y1 - y0) >> FP;
    int n = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    n = n / 8 + 1;
    for (int i = 1; i < n; i++)
        if (map_block(((x0 + (x1 - x0) / n * i) >> FP) >> 4, ((y0 + (y1 - y0) / n * i) >> FP) >> 4)) return 0;
    return 1;
}

extern u32 play_ticks;
void map_draw(int camx, int camy) {
    int tx0 = camx >> 4, ty0 = camy >> 4;
    gfx_tile_page(tile_page);
    for (int ty = ty0; ty <= ty0 + 13; ty++)
        for (int tx = tx0; tx <= tx0 + 20; tx++) {
            int sx = tx * 16 - camx, sy = ty * 16 - camy + HUD_H;
            if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h) { gfx_tile_tint(tile_base + 24, sx, sy, 0x302828); continue; }
            int i = AT(tx, ty), t = tile_gfx[i];
            if (cell[i] == C_SPIKE) {                  // p.11: 0.75 s warning, then up
                int ph = (play_ticks + (map_world == 7 ? ((tx / 8 + ty / 8) & 1) * 120 : ((tx * 7 + ty * 13) & 3) * 45)) % 240;   // world 7: a shock line beats as one
                t = ph < (map_world == 7 ? 120 : map_world == 6 ? 105 : map_world == 5 ? 126 : 135) ? 40 : ph < 180 ? 41 : 42;      // furnace vents warn 0.9 s
            }
            if (cell[i] == C_WATER || cell[i] == C_DEEP) t += ((play_ticks / 24) + tx + ty) & 1;
            if (cell[i] == C_BELT_E || cell[i] == C_BELT_S) t += (play_ticks / 8) & 1;
            if (t >= 24 && t < 32) gfx_tile_tint(tile_base + t, sx, sy, 0x302828);       // wall tops sit in the dark
            else gfx_tile(tile_base + t, sx, sy);
        }
    // Walls throw a shadow on the ground at their foot and to their right (light from the upper left), which lifts
    // them off the floor. Subtractive blend, psx-spx "GPU Semi-Transparency" mode 2.
    for (int ty = ty0; ty <= ty0 + 13; ty++)
        for (int tx = tx0; tx <= tx0 + 20; tx++) {
            if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h || wallish(tx, ty)) continue;
            int sx = tx * 16 - camx, sy = ty * 16 - camy + HUD_H;
            int n = wallish(tx, ty - 1), w = wallish(tx - 1, ty);
            if (n) { gfx_rect(sx, sy, 16, 6, 0x181818, 3); gfx_rect(sx, sy, 16, 2, 0x202020, 3); }
            if (w) { gfx_rect(sx, sy + (n ? 6 : 0), 4, n ? 10 : 16, 0x181818, 3); }
            else if (!n && wallish(tx - 1, ty - 1)) gfx_rect(sx, sy, 4, 6, 0x181818, 3);
        }
}
