// Play: the Warden, Ash the Soulstone, shots, enemies, generators, pickups, rooms and gates, the dungeon's
// pressure, and the HUD. Figures are the Normal values of the low-level design v0.1; the page is cited.
#include "game.h"

Player pl;
Enemy enemies[MAX_ENEMIES];
Shot shots[MAX_SHOTS];
EShot eshots[MAX_ESHOTS];
Gen gens[MAX_GENS];
Pickup pickups[MAX_PICKUPS];
static Fx fxs[MAX_FX];
int floor_done, game_over, floor_index, world_no = 1, floor_no = 1;
int pressure, cam_x, cam_y, view_x, view_y;
u32 play_ticks;
int music_band;
int difficulty = 1;                  // 0 easy, 1 normal, 2 hard (p.15)
int stat_kills, stat_hits, stat_secrets;

static const FloorDef *fd;
static u8 room_state[16], gate_open[16], treasure_seen[16];
static int drops_left, budget_left, band, band_t, since_contact, still_t, still_cd, reinf_t, elite_used;
static s32 still_x, still_y;
static int flow_tx = -1, flow_ty = -1, flow_cd;
static char caption[48]; static int caption_t, hint_cd;
static struct { u8 on, r; s32 x, y; s16 t; } clouds[3];
static struct { s16 t; s32 x, y; } pulse_ring;
static struct { u8 on, type, n; s32 x, y; s16 t; } warn_sock[4];
static int stone_aim = 0;
// ground zones, lobbed things and soft obstacles
#define MAX_ZONES 32
typedef struct { u8 on, r, dmg, fx; s16 warn, live, life0, vx, vy; u16 spr; s32 x, y; } Zone;
Zone zones[MAX_ZONES];              // not static: the test bot reads it to step out of marked circles, as a person would
static struct { u8 on; s16 t, len; s32 x0, y0, x1, y1; } lobs[6];
static struct { u8 tx, ty; s8 hp; } softs[24];
static struct { u8 on, tx, ty, id, state; s16 t; } switches[4];     // tide plates (p.11)
static struct { u8 on, tx, ty, id, state; s16 t; } shifts[2];       // wall events (p.7): 0 waiting, 1 warning, 2 closing, 3 over
static int shift_cool;
static u8 breaker_told;                                             // the Sealbreaker's rule is said once a floor
static u8 shrine_used;                                              // world 7's restorative shrine works once a floor (p.11)
static int untouchable(const Enemy *e) {                            // nothing reaches these while they travel
    return (e->type == E05_WRAITH && e->state == ES_MOVE) || (e->type == E09_STALKER && (e->state == ES_TELL || e->state == ES_ATTACK));
}
// corpse markers (p.9): skeletons leave one for 8 s; a priest may raise it once
#define MAX_CORPSES 12
static struct { u8 on, type, claimed, room; s32 x, y; s16 t; } corpses[MAX_CORPSES];
static u8 stone_taught;

const s16 dir_vx[8] = {0, -181, -256, -181, 0, 181, 256, 181};
const s16 dir_vy[8] = {256, 181, 0, -181, -256, -181, 0, 181};

const EnemyDef enemy_defs[E_TYPES] = {
    {0},
    // hp*2, speed px/s, damage, score, cost, radius, first frame, rows, anim fps                    (p.8)
    {  4,  66,  8,  50, 1, 6, F_E01_0_0, 5, 10 },     // E01 Bone Runner
    {  6,  45, 10, 100, 2, 6, F_E02_0_0, 5,  8 },     // E02 Crypt Archer
    { 16,  35, 15, 200, 3, 8, F_E03_0_0, 5,  6 },     // E03 Iron Revenant
    {  2, 105,  5,  30, 1, 4, F_E04_0_0, 3, 12 },     // E04 Grave Rat
    {  8,  57, 12, 150, 2, 6, F_E05_0_0, 5,  8 },     // E05 Wraith (p.9)
    { 10,  40, 10, 180, 3, 6, F_E06_0_0, 5,  6 },     // E06 Ossuary Priest (p.9)
    {  6,  52,  8,  80, 1, 5, F_E07_0_0, 5, 10 },     // E07 Sporeling (p.9)
    { 10,  28,  9, 140, 2, 6, F_E08_0_0, 5,  6 },     // E08 Mycelial Spitter (p.9)
    { 14,  48, 14, 220, 3, 7, F_E09_0_0, 5,  8 },     // E09 Root Stalker (p.9)
    { 12,  44, 12, 160, 2, 6, F_E10_0_0, 5,  8 },     // E10 Drowned Knight (p.9)
    {  8,  42,  8, 180, 2, 6, F_E11_0_0, 5,  8 },     // E11 Siren (p.9)
    {  8,  85, 10, 130, 2, 7, F_E12_0_0, 3, 10 },     // E12 Abyssal Eel (p.9)
    {  6,  80,  8, 100, 1, 5, F_E13_0_0, 5, 12 },     // E13 Forge Imp (p.9)
    { 24,  28, 18, 300, 3, 9, F_E14_0_0, 5,  6 },     // E14 Molten Golem (p.9)
    { 12,  42, 12, 240, 3, 6, F_E15_0_0, 5,  8 },     // E15 Cinder Witch (p.9)
    {  8,  84,  9, 110, 1, 5, F_E16_0_0, 5, 12 },     // E16 Vein Crawler (p.10)
    { 20,   0, 14, 250, 3, 10, F_E17_0_0, 1, 6 },     // E17 Maw Sentinel (p.10)
    { 14,  43, 12, 220, 3, 7, F_E18_0_0, 5,  8 },     // E18 Flesh Weeper (p.10)
    { 16,  60, 14, 300, 3, 8, F_E19_0_0, 5,  8 },     // E19 Heart Seraph (p.10)
    { 10,  95, 12, 180, 2, 6, F_E20_0_0, 5, 12 },     // E20 Blood Hound (p.10)
    { 28,  36, 18, 400, 3, 9, F_E21_0_0, 5,  6 },     // E21 Sealbreaker (p.10)
};

// ------------------------------------------------------------------------------------------------ helpers
static int iabs(int v) { return v < 0 ? -v : v; }
static int is_water(int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h) return 0;
    return cell[ty * MAP_W + tx] == C_WATER || cell[ty * MAP_W + tx] == C_DEEP;
}
static int dist_px(s32 x0, s32 y0, s32 x1, s32 y1) {
    int dx = (x1 - x0) >> FP, dy = (y1 - y0) >> FP;
    return isqrt(dx * dx + dy * dy);
}
int dir_from(int dx, int dy) {
    int ax = iabs(dx), ay = iabs(dy);
    if (ax == 0 && ay == 0) return 0;
    if (ay * 2 < ax) return dx < 0 ? 2 : 6;                        // mostly horizontal
    if (ax * 2 < ay) return dy < 0 ? 4 : 0;
    return dy > 0 ? (dx < 0 ? 1 : 7) : (dx < 0 ? 3 : 5);
}
static void norm(int dx, int dy, int speed, int *vx, int *vy) {     // (dx, dy) scaled to length speed
    int d = isqrt(dx * dx + dy * dy); if (d < 1) d = 1;
    *vx = dx * speed / d; *vy = dy * speed / d;
}

void say(const char *line) {
    int i = 0; for (; line[i] && i < 47; i++) caption[i] = line[i];
    caption[i] = 0; caption_t = SEC(2.5);
}

void fx_add(int kind, s32 x, s32 y) {
    static const struct { u16 frame; u8 n, len, mode, scale; } def[] = {
        { F_FX_0_4, 4, 3, 2, 1 },       // 0 basic impact
        { F_FX_1_4, 4, 3, 2, 1 },       // 1 ember burst
        { F_FX_2_4, 4, 3, 2, 1 },       // 2 storm arc
        { F_FX_3_4, 4, 3, 2, 1 },       // 3 frost
        { F_FX_4_4, 4, 3, 2, 1 },       // 4 void
        { F_FX_5_4, 4, 4, 2, 1 },       // 5 venom puff
        { F_FX_6_4, 4, 3, 2, 1 },       // 6 light
        { F_FY_1_0, 8, 4, 2, 1 },       // 7 materialise
        { F_FY_2_0, 8, 3, 2, 1 },       // 8 bone burst
        { F_FY_3_0, 8, 4, 2, 2 },       // 9 explosion
        { F_FY_5_0, 8, 2, 2, 1 },       // 10 shield flare
        { F_FY_6_0, 8, 3, 2, 1 },       // 11 sparkle
        { F_FY_4_0, 8, 5, 2, 1 },       // 12 warning ring
        { F_FY_3_0, 8, 3, 2, 1 },       // 13 explosion at its drawn size
    };
    for (int i = 0; i < MAX_FX; i++) if (!fxs[i].on) {
        Fx *f = &fxs[i]; f->on = 1; f->kind = kind; f->x = x; f->y = y; f->t = 0;
        f->frame = def[kind].frame; f->nframes = def[kind].n; f->len = def[kind].len; f->mode = def[kind].mode; f->scale = def[kind].scale;
        return;
    }
}

static void pickup_add(int type, s32 x, s32 y, int life) {
    for (int i = 0; i < MAX_PICKUPS; i++) if (!pickups[i].on) {
        pickups[i].on = 1; pickups[i].type = type; pickups[i].x = x; pickups[i].y = y; pickups[i].life = life; pickups[i].flash = 0;
        return;
    }
}

void zone_add(s32 x, s32 y, int r, int warn, int live, int dmg, int fx, int spr, int vx, int vy) {
    for (int i = 0; i < MAX_ZONES; i++) if (!zones[i].on) {
        Zone *z = &zones[i];
        z->on = 1; z->x = x; z->y = y; z->r = r; z->warn = warn; z->live = live; z->life0 = live; z->dmg = dmg; z->fx = fx; z->spr = spr; z->vx = vx; z->vy = vy;
        if (!warn && fx != 255) fx_add(fx, x, y - PX(4));
        return;
    }
}
static void zones_tick(void) {
    for (int i = 0; i < MAX_ZONES; i++) {
        Zone *z = &zones[i];
        if (!z->on) continue;
        z->x += z->vx; z->y += z->vy;
        if (z->warn > 0) {
            if (--z->warn > 0) continue;
            if (z->fx != 255) fx_add(z->fx, z->x, z->y - PX(4));
            snd_play(S_VENOM);
        }
        if (z->dmg && !pl.dead && pl.inv == 0 && dist_px(pl.x, pl.y, z->x, z->y) < z->r + 3) {
            hurt_player(z->dmg, z->x, z->y);
            if (z->live > SEC(1)) z->dmg = 0;                                   // a lingering cloud stings once, then is only smoke (mine: the design gives no rate)
        }
        if (z->fx != 255 && z->live > 12 && z->live % 12 == 0) fx_add(z->fx, z->x + PX((int)(rnd() % (z->r + 1)) - z->r / 2), z->y + PX((int)(rnd() % (z->r + 1)) - z->r / 2) - PX(4));
        if (--z->live <= 0) z->on = 0;
    }
    for (int i = 0; i < 6; i++) if (lobs[i].on && ++lobs[i].t >= lobs[i].len) lobs[i].on = 0;
}
static void lob_add(s32 x0, s32 y0, s32 x1, s32 y1, int len) {
    for (int i = 0; i < 6; i++) if (!lobs[i].on) { lobs[i].on = 1; lobs[i].t = 0; lobs[i].len = len; lobs[i].x0 = x0; lobs[i].y0 = y0; lobs[i].x1 = x1; lobs[i].y1 = y1; return; }
}

int enemy_spawn(int type, s32 x, s32 y, int flags, int room) {
    for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state == ES_FREE) {
        Enemy *e = &enemies[i];
        memset(e, 0, sizeof *e);
        e->state = ES_SPAWN; e->timer = SEC(0.5);                  // p.4: 0.5 s materialisation, no collision
        e->type = type; e->x = x; e->y = y; e->flags = flags; e->room = room;
        e->hp2 = enemy_defs[type].hp2;
        if (flags & EF_ELITE) e->hp2 *= 2;
        fx_add(7, x, y);
        return i;
    }
    return -1;
}

int eshot_add(int kind, s32 x, s32 y, int vx, int vy, int dmg) {
    for (int i = 0; i < MAX_ESHOTS; i++) if (!eshots[i].on) {
        EShot *s = &eshots[i]; s->on = 1; s->kind = kind; s->x = x; s->y = y; s->vx = vx; s->vy = vy; s->dmg = dmg; s->life = SEC(4);
        s->dir = dir_from(vx, vy);
        return i;
    }
    return -1;
}

static int scale_dmg(int d) {                                       // p.15 difficulty
    if (difficulty == 0) return (d * 3 + 3) / 4;
    if (difficulty == 2) return (d * 5) / 4;
    return d;
}

int hurt_tally[32];                 // hits taken, by listed damage: read by the test bot to see what a floor's danger is
void hurt_player(int dmg, s32 fromx, s32 fromy) {
    if (pl.inv > 0 || pl.dead || floor_done) return;
    if (dmg >= 0 && dmg < 32) hurt_tally[dmg]++;
    pl.hp -= scale_dmg(dmg); stat_hits++;
    pl.inv = SEC(0.75); pl.flash = SEC(0.12);                       // p.4
    int vx, vy; norm((pl.x - fromx) >> FP, (pl.y - fromy) >> FP, 427, &vx, &vy);   // 10 px over 0.10 s
    pl.kx = vx; pl.ky = vy; pl.kt = 6;
    pl.chain = 0; pl.chain_t = 0;                                   // p.15: a hit resets the chain
    snd_play(S_HURT);
    if (pl.hp <= 0) { pl.hp = 0; pl.dead = 1; pl.dead_t = 0; return; }
    if (pl.hp <= 25 && !pl.low_warned) { pl.low_warned = 1; say("YOUR LIFE IS FADING. FIND BREAD"); }
}

static void add_score(int base, int flags) {
    int mult = 1;
    if (flags & EF_REVIVED) return;                                 // raised units give nothing (p.9)
    if (flags & EF_AUTHORED) {
        pl.chain++; pl.chain_t = SEC(2.5);
        mult = pl.chain >= 20 ? 4 : pl.chain >= 10 ? 3 : pl.chain >= 5 ? 2 : 1;
        pl.score += base * mult;
    } else pl.score += base / 4;                                    // spawned and director units: 25 %
}

// ------------------------------------------------------------------------------------------------- gates
static void gate_cells(const Gate *g, int kind) {
    for (int y = g->y0; y <= g->y1; y++)
        for (int x = g->x0; x <= g->x1; x++) {
            map_set(x, y, kind);
            if (kind == C_GATE && g->kind != G_ENCOUNTER) map_tile(x, y, g->kind == G_KEY ? 35 : 36);
        }
    flow_tx = -1;
}
static int near_gate(const Gate *g, int margin) {
    int px = pl.x >> FP, py = pl.y >> FP;
    return px >= g->x0 * 16 - margin && px < (g->x1 + 1) * 16 + margin && py >= g->y0 * 16 - margin && py < (g->y1 + 1) * 16 + margin;
}

static void open_secret(int tx, int ty) {                           // flood the cracked wall group
    if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h || cell[ty * MAP_W + tx] != C_SECRET) return;
    map_set(tx, ty, C_TREASURE);
    fx_add(9, PX(tx * 16 + 8), PX(ty * 16 + 8));
    open_secret(tx + 1, ty); open_secret(tx - 1, ty); open_secret(tx, ty + 1); open_secret(tx, ty - 1);
}

// --------------------------------------------------------------------------------------------- floor load
void play_load_floor(int index) {
    floor_index = index; fd = floors[index];
    { extern int music_world; if (music_world != fd->world - 1) { snd_music(0, 0); music_world = fd->world - 1; } }   // each world has its own score, from its first bar
    map_load(fd);
    memset(enemies, 0, sizeof enemies); memset(shots, 0, sizeof shots); memset(eshots, 0, sizeof eshots);
    memset(gens, 0, sizeof gens); memset(pickups, 0, sizeof pickups); memset(fxs, 0, sizeof fxs);
    memset(room_state, 0, sizeof room_state); memset(gate_open, 0, sizeof gate_open); memset(treasure_seen, 0, sizeof treasure_seen);
    memset(clouds, 0, sizeof clouds); memset(warn_sock, 0, sizeof warn_sock); memset(corpses, 0, sizeof corpses);
    memset(zones, 0, sizeof zones); memset(lobs, 0, sizeof lobs); memset(softs, 0, sizeof softs); memset(switches, 0, sizeof switches); memset(shifts, 0, sizeof shifts); shift_cool = 0; shrine_used = 0; breaker_told = 0;
    if (fd->boss == 1) gfx_need(PAGE_BOSS, PAGES_BOSS);
    else if (fd->boss == 2) { gfx_need(PAGE_BOSS2, PAGES_BOSS2); gfx_need(PAGE_B2P, PAGES_B2P); }
    else if (fd->world == 2) gfx_need(PAGE_EN2, PAGES_EN2);      // the crypt's creatures sit in the boss slots between bosses
    if (fd->boss == 3) gfx_need(PAGE_BOSS3, PAGES_BOSS3); else if (fd->world == 3) gfx_need(PAGE_EN3, PAGES_EN3);
    if (fd->world == 3) gfx_need(PAGE_W3P, PAGES_W3P);            // sporelings, roots and mounds: wanted on every fungal floor
    if (fd->world == 4) {                                           // the temple has none of the keep's creatures, so its own take their slots;
        gfx_need(PAGE_EN4, PAGES_EN4); gfx_need(PAGE_W4P, PAGES_W4P);               // the Wraith comes back, on the crypt's page
        if (fd->boss == 4) gfx_need(PAGE_BOSS4, PAGES_BOSS4); else gfx_need(PAGE_EN2, PAGES_EN2);
    } else if (fd->boss == 6) gfx_need(PAGE_BOSS6B, PAGES_BOSS6B);  // the two last bosses are too big for the boss slots alone: the second half of each
    else if (fd->boss == 7) gfx_need(PAGE_BOSS7B, PAGES_BOSS7B);    // sheet goes where the keep's creatures sit, which those floors do not use
    else if (fd->world != 7) gfx_need(PAGE_EN1, PAGES_EN1);
    if (fd->world == 7) {                                           // seraphs, arteries, bolts and shock on every heart floor; the rest between bosses
        gfx_need(PAGE_W7P, PAGES_W7P);
        if (fd->boss == 7) gfx_need(PAGE_BOSS7, PAGES_BOSS7); else { gfx_need(PAGE_EN6, PAGES_EN6); gfx_need(PAGE_EN7, PAGES_EN7); }
    }
    if (fd->world == 6) {                                           // weepers, acid, teeth and tendrils on every labyrinth floor; the rest between bosses
        gfx_need(PAGE_W6P, PAGES_W6P);
        if (fd->boss == 6) gfx_need(PAGE_BOSS6, PAGES_BOSS6); else gfx_need(PAGE_EN6, PAGES_EN6);
    }
    if (fd->world == 5) {                                           // imps, flame and fireballs on every forge floor; golem, witch and gate between bosses
        gfx_need(PAGE_W5P, PAGES_W5P);
        if (fd->boss == 5) gfx_need(PAGE_BOSS5, PAGES_BOSS5); else gfx_need(PAGE_EN5, PAGES_EN5);
    }
    pulse_ring.t = 0;
    floor_done = 0; game_over = 0; play_ticks = 0;
    pressure = 150; band = 0; band_t = 0; since_contact = 0; still_t = 0; still_cd = 0; reinf_t = 0; elite_used = 0;
    drops_left = 12;                                                // p.4
    budget_left = fd->budget;
    if (difficulty == 0) budget_left = budget_left * 7 / 10; else if (difficulty == 2) budget_left = budget_left * 5 / 4;
    pl.keys = 0; pl.seals = 0;                                      // p.4: keys and fragments reset each floor
    pl.inv = 0; pl.kt = 0; pl.dead = 0; pl.stone_state = 0; pl.chain = 0; pl.fire_cd = 0;
    int g = 0;
    for (int i = 0; i < fd->nents; i++) {
        const Ent *e = &fd->ents[i];
        s32 x = PX(e->tx * 16 + 8), y = PX(e->ty * 16 + 8);
        if (e->kind == K_START) { pl.x = x; pl.y = y; pl.dir = 4; pl.aimdir = 4; }
        else if (e->kind == K_PICKUP) { if (!(e->type == P_STONE && pl.has_stone)) pickup_add(e->type, x, y, 0); }
        else if (e->kind == K_GEN && g < MAX_GENS) {
            Gen *q = &gens[g++]; q->on = 1; q->type = e->type; q->room = e->room; q->x = x; q->y = y + PX(8);
            for (int dx = -1; dx <= 1; dx++) map_tile(((x >> FP) >> 4) + dx, (((q->y >> FP) - 1) >> 4), 0);   // plain floor under a nest, not three obstacle pictures
            q->hp2 = 24; q->budget = 12; q->timer = SEC(2.5);       // G01, p.10
            if (q->type == 2) { q->hp2 = 28; q->budget = 15; q->timer = SEC(3); }   // G02 Spirit Gate
            if (q->type == 3) { q->hp2 = 32; q->budget = 15; q->timer = SEC(2.8); } // G03 Spore Nest
            if (q->type == 4) { q->hp2 = 32; q->budget = 15; q->timer = SEC(3); }   // G04 Tide Idol
            if (q->type == 5) { q->hp2 = 40; q->budget = 18; q->timer = SEC(3); }   // G05 Forge Gate
            if (q->type == 6) { q->hp2 = 44; q->budget = 18; q->timer = SEC(2.5); } // G06 Vein Node
            if (q->type == 7) { q->hp2 = 48; q->budget = 18; q->timer = SEC(3); }   // G07 Heart Altar
        }
        else if (e->kind == K_SHIFT) {
            for (int k = 0; k < 2; k++) if (!shifts[k].on) { shifts[k].on = 1; shifts[k].tx = e->tx; shifts[k].ty = e->ty; shifts[k].id = e->arg; break; }
        }
        else if (e->kind == K_SWITCH) {
            for (int k = 0; k < 4; k++) if (!switches[k].on) { switches[k].on = 1; switches[k].tx = e->tx; switches[k].ty = e->ty; switches[k].id = e->arg; break; }
        }
    }
    for (int i = 0; i < fd->ngates; i++)
        if (fd->gates[i].kind == G_ENCOUNTER) { gate_open[i] = 1; gate_cells(&fd->gates[i], C_FLOOR); }
        else if (fd->gates[i].kind == G_KEY || fd->gates[i].kind == G_SEAL) gate_cells(&fd->gates[i], C_GATE);
    pl.sx = pl.x; pl.sy = pl.y;
    cam_x = (pl.x >> FP) - 160; cam_y = (pl.y >> FP) - 104;
    flow_tx = -1;
    if (fd->boss) boss_start(fd->boss);
}

// ------------------------------------------------------------------------------------------------- shots
static void shot_add(int kind, s32 x, s32 y, int vx, int vy, int dmg2, int pierce, int src) {
    for (int i = 0; i < MAX_SHOTS; i++) if (!shots[i].on) {
        Shot *s = &shots[i]; s->on = 1; s->kind = kind; s->x = x; s->y = y; s->vx = vx; s->vy = vy; s->dmg2 = dmg2;
        s->pierce = pierce; s->life = SEC(1.4); s->nhit = 0; s->src = src; s->dir = dir_from(vx, vy);
        return;
    }
}

static void rot(int vx, int vy, int c, int s, int *ox, int *oy) { *ox = (vx * c - vy * s) >> 8; *oy = (vx * s + vy * c) >> 8; }

static void kill_enemy(Enemy *e);
static void damage_enemy(Enemy *e, int dmg2) {
    if (e->state == ES_FREE || e->state == ES_SPAWN || e->state == ES_DEAD) return;
    if (untouchable(e)) return;
    if (e->type == E07_SPORE && e->kx == 1) return;                            // already going off
    e->hp2 -= dmg2; e->hit = 5;
    if (e->hp2 <= 0) kill_enemy(e); else snd_play(S_HIT);
}

static void kill_enemy(Enemy *e) {
    const EnemyDef *d = &enemy_defs[e->type];
    if (e->type == E07_SPORE && e->kx != 1) {                                  // shot dead: it still bursts, after a 0.4 s warning (p.9)
        e->kx = 1; e->state = ES_TELL; e->timer = SEC(0.4); e->hp2 = 1;
        add_score(d->score, e->flags); stat_kills++; snd_play(S_HIT2);
        return;
    }
    int frozen_kill = e->frozen > 0 && pl.element == EL_ICE && pl.tier >= 3;
    s32 ex = e->x, ey = e->y;
    e->state = ES_DEAD; e->timer = 18; e->anim = 0;
    add_score(d->score, e->flags); stat_kills++;
    snd_play(S_DIE);
    fx_add(8, e->x, e->y - PX(8));
    if (fd->world == 2 && !fd->boss && (e->type == E01_RUNNER || e->type == E02_ARCHER) && !(e->flags & EF_REVIVED))
        for (int c = 0; c < MAX_CORPSES; c++) if (!corpses[c].on) {
            corpses[c].on = 1; corpses[c].type = e->type; corpses[c].claimed = 0; corpses[c].room = e->room;
            corpses[c].x = e->x; corpses[c].y = e->y; corpses[c].t = SEC(8); break;
        }
    if ((e->flags & EF_AUTHORED) && drops_left > 0 && rnd() % 100 < 6) {        // p.4 drop policy
        int wb = pl.hp <= 25 ? 60 : 30, total = 45 + wb + 20 + 5, r = rnd() % total, t;
        if (r < 45) t = P_GOLD; else if (r < 45 + wb) t = P_BREAD; else if (r < 45 + wb + 20) t = P_SHARD;
        else t = P_RUNE_EMBER + rnd() % 6;
        if (t == P_BREAD && pl.hp >= 100) t = P_GOLD;
        if (t == P_SHARD && pl.pulse >= 3) t = P_GOLD;
        pickup_add(t, e->x, e->y, SEC(18)); drops_left--;
    }
    if (frozen_kill)                                                           // p.5 Frostbite III
        for (int i = 0; i < MAX_ENEMIES; i++) {
            Enemy *o = &enemies[i];
            if (o != e && o->state >= ES_MOVE && o->state != ES_DEAD && dist_px(ex, ey, o->x, o->y) < 20) damage_enemy(o, 6);
        }
}

static Enemy *nearest_enemy(s32 x, s32 y, int range, Enemy *skip1, Enemy *skip2) {
    Enemy *best = 0; int bd = range + 1;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &enemies[i];
        if (e == skip1 || e == skip2 || e->state < ES_MOVE || e->state == ES_DEAD) continue;
        int d = dist_px(x, y, e->x, e->y);
        if (d < bd) { bd = d; best = e; }
    }
    return best;
}

// A friendly shot has reached enemy e. Returns 1 if the shot is spent.
static int shot_hits_enemy(Shot *s, Enemy *e, int idx) {
    if (untouchable(e)) return 0;                                              // shots pass through a drifting Wraith, over a burrowed Stalker
    for (int k = 0; k < s->nhit; k++) if (s->hits[k] == idx) return 0;        // piercing: once per enemy (p.4)
    if (e->type == E17_SENTINEL && e->state != ES_TELL && e->state != ES_ATTACK) { fx_add(10, s->x, s->y); snd_play(S_HIT2); return 1; }   // shut: bone turns the shot (p.10)
    if (e->type == E21_BREAKER && e->state != ES_RECOVER &&                    // armour: open at the back while it winds up, all round for 1 s after the swing (p.10)
        !(e->state == ES_TELL && s->vx * dir_vx[e->dir] + s->vy * dir_vy[e->dir] > 0)) { fx_add(10, s->x, s->y); snd_play(S_HIT2); return 1; }
    if (e->type == E03_REVENANT && e->state != ES_RECOVER) {                   // shield: frontal +-50 degrees (p.8)
        int dot = -(s->vx * dir_vx[e->dir] + s->vy * dir_vy[e->dir]) >> 8;     // shot coming at its face
        int sp = isqrt((s->vx * s->vx + s->vy * s->vy) >> 0);
        if (dot * 100 > sp * 64) { fx_add(10, s->x, s->y); snd_play(S_HIT2); return 1; }
    }
    int dmg = s->dmg2;
    if (s->kind == EL_LIGHT && s->src == 2 && pl.tier >= 3) dmg += 2;
    damage_enemy(e, dmg);
    fx_add(s->kind <= 6 ? s->kind : 0, s->x, s->y);
    switch (s->kind) {
    case EL_EMBER:                                                             // splash radius 6, 0.5 damage
        for (int i = 0; i < MAX_ENEMIES; i++) {
            Enemy *o = &enemies[i];
            if (o != e && o->state >= ES_MOVE && o->state != ES_DEAD && dist_px(s->x, s->y, o->x, o->y) < 6 + enemy_defs[o->type].radius) damage_enemy(o, 1);
        }
        break;
    case EL_STORM: {                                                           // jumps: 1/2/3, range 28/36/42
        int jumps = pl.tier < 1 ? 1 : pl.tier, range = pl.tier >= 3 ? 42 : pl.tier == 2 ? 36 : 28;
        Enemy *from = e, *prev = 0;
        for (int j = 0; j < jumps; j++) {
            Enemy *n = nearest_enemy(from->x, from->y, range, from, prev);
            if (!n) break;
            damage_enemy(n, 2); fx_add(2, n->x, n->y - PX(8));
            prev = from; from = n;
        }
        break; }
    case EL_ICE:
        if (e->state != ES_DEAD && e->state != ES_FREE) {
            if (e->slow > 0) e->frozen = SEC(0.6);                             // second hit freezes
            e->slow = SEC(1.5);
        }
        break;
    case EL_VENOM: {
        int slot = 0, oldest = 0x7fff;
        for (int i = 0; i < 3; i++) { if (!clouds[i].on) { slot = i; break; } if (clouds[i].t < oldest) { oldest = clouds[i].t; slot = i; } }
        clouds[slot].on = 1; clouds[slot].x = s->x; clouds[slot].y = s->y; clouds[slot].t = SEC(1.5);
        clouds[slot].r = pl.tier >= 3 ? 22 : pl.tier == 2 ? 18 : 14;
        break; }
    }
    if (s->pierce > 0) {
        if (s->nhit < 4) s->hits[s->nhit++] = idx;
        s->pierce--;
        return s->pierce == 0;
    }
    return 1;
}

static void shots_tick(void) {
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *s = &shots[i];
        if (!s->on) continue;
        if (--s->life <= 0) { s->on = 0; continue; }
        for (int step = 0; step < 2 && s->on; step++) {                        // swept in two half steps (p.3)
            s->x += s->vx / 2; s->y += s->vy / 2;
            int tx = (s->x >> FP) >> 4, ty = (s->y >> FP) >> 4;
            if (map_block(tx, ty)) {                                           // shots fly over deep water
                int k = (tx >= 0 && ty >= 0 && tx < map_w && ty < map_h) ? cell[ty * MAP_W + tx] : C_WALL;
                if (k == C_SOFT) {                                             // soft obstacles break with 3 damage (p.11)
                    int q = -1;
                    for (int n = 0; n < 24; n++) { if (softs[n].hp > 0 && softs[n].tx == tx && softs[n].ty == ty) { q = n; break; } if (q < 0 && softs[n].hp <= 0) q = n; }
                    if (q >= 0) {
                        if (softs[q].hp <= 0 || softs[q].tx != tx || softs[q].ty != ty) { softs[q].tx = tx; softs[q].ty = ty; softs[q].hp = 6; }
                        softs[q].hp -= s->dmg2;
                        if (softs[q].hp <= 0) { map_set(tx, ty, C_FLOOR); fx_add(5, PX(tx * 16 + 8), PX(ty * 16 + 8)); snd_play(S_GENBREAK); }
                    }
                }
                if (k == C_OBST) {                                              // a nest stands on three solid tiles: a shot that meets one from the side still hurts it
                    int nest = 0;
                    for (int g = 0; g < MAX_GENS; g++) {
                        Gen *q = &gens[g];
                        if (q->on && ty == (((q->y >> FP) - 1) >> 4) && iabs(tx - ((q->x >> FP) >> 4)) <= 1) { nest = 1; if (!q->dead) { q->hp2 -= s->dmg2; q->hit = 5; snd_play(S_HIT2); } break; }
                    }
                    // From the play test of 19 Dec 2026: barrels and chests should break when shot. In each world the two obstacles that
                    // are containers or soft things break after three bolts; stone and iron stand. One in three leaves
                    // gold, one in twelve bread (mine).
                    static const u8 breaks[8] = { 0, 0x3, 0xA, 0x6, 0xC, 0xC, 0x5, 0x6 };       // bit n: obstacle tile 48 + n, by world
                    int t = tile_gfx[ty * MAP_W + tx] - 48;
                    if (!nest && t >= 0 && t < 4 && (breaks[world_no & 7] >> t & 1)) {
                        int q = -1;
                        for (int n = 0; n < 24; n++) { if (softs[n].hp > 0 && softs[n].tx == tx && softs[n].ty == ty) { q = n; break; } if (q < 0 && softs[n].hp <= 0) q = n; }
                        if (q < 0) q = (tx * 7 + ty * 13) % 24;                 // every slot holds a dented thing: forget one
                        if (q >= 0) {
                            if (softs[q].hp <= 0 || softs[q].tx != tx || softs[q].ty != ty) { softs[q].tx = tx; softs[q].ty = ty; softs[q].hp = 6; }
                            softs[q].hp -= s->dmg2; snd_play(S_HIT);
                            if (softs[q].hp <= 0) {
                                s32 bx = PX(tx * 16 + 8), by = PX(ty * 16 + 8);
                                map_set(tx, ty, C_FLOOR); fx_add(8, bx, by); snd_play(S_BREAK);
                                int r = rnd() % 12;
                                if (r < 4) pickup_add(P_GOLD, bx, by, SEC(18)); else if (r == 4 && pl.hp < 100) pickup_add(P_BREAD, bx, by, SEC(18));
                            }
                        }
                    }
                }
                if (k == C_SECRET) {
                    open_secret(tx, ty); pl.score += 1000; stat_secrets++;
                    say("A DOOR THE DARKNESS FORGOT"); snd_play(S_SECRET);
                }
                if (s->kind == EL_VOID && pl.tier >= 3 && s->src == 9 && k == C_WALL &&
                    !map_solid_px(s->x + s->vx * 4, s->y + s->vy * 4)) { s->src = 8; s->x += s->vx * 4; s->y += s->vy * 4; continue; }
                fx_add(s->kind <= 6 ? s->kind : 0, s->x - s->vx / 2, s->y - s->vy / 2);
                s->on = 0; break;
            }
            for (int g = 0; g < MAX_GENS && s->on; g++) {
                Gen *q = &gens[g];
                if (!q->on || q->dead) continue;
                if (iabs((s->x - q->x) >> FP) < 18 && iabs(((s->y - q->y) >> FP) + 14) < 18) {
                    q->hp2 -= s->dmg2; q->hit = 5; fx_add(0, s->x, s->y); snd_play(S_HIT2);
                    s->on = 0;
                }
            }
            if (s->on && boss_alive && boss_hit(s->x, s->y, 3, s->dmg2, s->vx, s->vy)) { fx_add(s->kind <= 6 ? s->kind : 0, s->x, s->y); s->on = 0; }
            for (int j = 0; j < MAX_ENEMIES && s->on; j++) {
                Enemy *e = &enemies[j];
                if (e->state < ES_MOVE || e->state == ES_DEAD) continue;
                int r = enemy_defs[e->type].radius + 3;
                int dx = (s->x - e->x) >> FP, dy = ((s->y - e->y) >> FP) + 8;   // body centre is above the feet
                if (dx > -r && dx < r && dy > -r - 4 && dy < r + 4 && shot_hits_enemy(s, e, j)) s->on = 0;
            }
        }
    }
}

// ----------------------------------------------------------------------------------------------- soulstone
static const struct { s8 dmg2, ticks; u8 snd; } elem[7] = {
    { 2, 24, S_SHOT },          // unattuned: 1 damage, 0.4 s                                  (p.5)
    { 3, 25, S_EMBER },         // Ember 1.5 x3, 0.42 s
    { 4, 26, S_STORM },         // Storm 2, 0.44 s
    { 2, 21, S_ICE },           // Ice 1, 0.35 s
    { 4, 30, S_VOID },          // Void 2, 0.50 s
    { 2, 33, S_VENOM },         // Venom 1, 0.55 s
    { 4, 25, S_LIGHT },         // Light 2, 0.42 s
};

static void stone_fire(int ad) {
    int vx = dir_vx[ad] * 1109 >> 8, vy = dir_vy[ad] * 1109 >> 8;              // 260 px/s
    s32 x = pl.sx, y = pl.sy - PX(12);
    int el = pl.element, src = pl.stone_state == 1 ? 2 : 1;
    if (el == EL_EMBER) {
        static const s16 cs[3][4] = { {243, 79, 0, 0}, {232, 108, 0, 0}, {250, 53, 234, 104} };   // 18, 25, 12 and 24 degrees
        const s16 *t = cs[pl.tier >= 3 ? 2 : pl.tier == 2 ? 1 : 0];
        int ox, oy;
        shot_add(el, x, y, vx, vy, 3, 0, src);
        rot(vx, vy, t[0], t[1], &ox, &oy); shot_add(el, x, y, ox, oy, 3, 0, src);
        rot(vx, vy, t[0], -t[1], &ox, &oy); shot_add(el, x, y, ox, oy, 3, 0, src);
        if (pl.tier >= 3) {
            rot(vx, vy, t[2], t[3], &ox, &oy); shot_add(el, x, y, ox, oy, 3, 0, src);
            rot(vx, vy, t[2], -t[3], &ox, &oy); shot_add(el, x, y, ox, oy, 3, 0, src);
        }
    } else if (el == EL_VOID) shot_add(el, x, y, vx, vy, 4, pl.tier >= 2 ? 5 : 3, 9);
    else shot_add(el ? el : 7, x, y, vx, vy, elem[el].dmg2, 0, src);
    snd_play(elem[el].snd);
    pl.stone_fire = elem[el].ticks;
}

static void stone_tick(int aiming, int ad, int press_a) {
    if (!pl.has_stone) return;
    if (pl.stone_cd > 0) pl.stone_cd--;
    if (pl.block_cd > 0) pl.block_cd--;
    if (pl.stone_fire > 0) pl.stone_fire--;
    if (aiming) stone_aim = ad;
    s32 lx = pl.x + dir_vx[stone_aim] * 14, ly = pl.y + dir_vy[stone_aim] * 14;   // 14 px in the aim direction
    if (map_solid_px(lx, ly)) { lx = pl.x; ly = pl.y; }                           // blocked: retracts to the Warden
    if (pl.stone_state == 0) {
        pl.sx += (lx - pl.sx) / 3; pl.sy += (ly - pl.sy) / 3;
        if (press_a && pl.stone_cd == 0) {
            pl.stone_state = 1; pl.stone_cd = SEC(0.25); pl.sx = lx; pl.sy = ly;
            snd_play(S_DEPLOY);
            if (!stone_taught) { stone_taught = 1; say("ASH HOLDS HERE AND FIRES WHERE YOU AIM"); }
        }
    } else if (pl.stone_state == 1) {
        int d = dist_px(pl.x, pl.y, pl.sx, pl.sy);
        if ((press_a && pl.stone_cd == 0) || d > 112 || map_solid_px(pl.sx, pl.sy)) {   // recall on A, range or blocked tile
            pl.stone_state = 2; pl.stone_cd = SEC(0.25); snd_play(S_RECALL);
        }
    } else {
        int vx, vy; norm((pl.x - pl.sx) >> FP, (pl.y - pl.sy) >> FP, 981, &vx, &vy);     // 230 px/s
        pl.sx += vx; pl.sy += vy;
        if (dist_px(pl.x, pl.y, pl.sx, pl.sy) < 8) pl.stone_state = 0;
    }
    if (aiming && pl.stone_state != 2 && pl.stone_fire == 0) stone_fire(ad);
}

// ------------------------------------------------------------------------------------------------- player
static void pulse_fire(void) {                                                    // p.4
    pl.pulse--; pl.pulse_cd = SEC(0.5);
    pulse_ring.t = 15; pulse_ring.x = pl.x; pulse_ring.y = pl.y;
    snd_play(S_PULSE);
    for (int i = 0; i < MAX_ESHOTS; i++)
        if (eshots[i].on && dist_px(pl.x, pl.y, eshots[i].x, eshots[i].y) < 60) { fx_add(0, eshots[i].x, eshots[i].y); eshots[i].on = 0; }
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &enemies[i];
        if (e->state >= ES_MOVE && e->state != ES_DEAD && dist_px(pl.x, pl.y, e->x, e->y) < 54 + enemy_defs[e->type].radius) damage_enemy(e, 8);
    }
    for (int g = 0; g < MAX_GENS; g++)
        if (gens[g].on && !gens[g].dead && dist_px(pl.x, pl.y, gens[g].x, gens[g].y) < 72) { gens[g].hp2 -= 4; gens[g].hit = 5; }
    if (boss_alive) boss_hit(pl.x, pl.y, 54, 4, 0, 0);
}

static void collect(Pickup *p) {
    int t = p->type;
    switch (t) {
    case P_BREAD: pl.hp += 15; say("BREAD  +15 HEALTH"); break;
    case P_FEAST: pl.hp += 35; say("FEAST  +35 HEALTH"); break;
    case P_KEY: if (pl.keys < 3) pl.keys++; say("KEY  OPENS ONE LOCKED DOOR"); break;
    case P_SEAL: pl.seals++; say("SEAL FRAGMENT  OPENS THE SEALED GATE"); break;
    case P_GOLD: pl.score += 100; break;
    case P_TREASURE: pl.score += 500; say("TREASURE  +500"); break;
    case P_SHARD: if (pl.pulse < 3) { pl.pulse++; say("PULSE SHARD  BUTTON B BLASTS ALL NEAR YOU"); } else pl.score += 200; break;
    case P_HEART: if (pl.pulse < 3) pl.pulse++; pl.hp += 20; say("HEART GEM  +20 HEALTH  +1 PULSE"); break;
    case P_STONE:
        pl.has_stone = 1; pl.sx = pl.x; pl.sy = pl.y;
        say("SOULSTONE AWAKENED. BUTTON A SENDS ASH OUT"); break;
    default: {
        int el = t - P_RUNE_EMBER + 1;
        static const char *const names[7] = { "", "EMBER RUNE  THREE FLAMES", "STORM RUNE  LIGHTNING THAT JUMPS", "ICE RUNE  SLOWS AND FREEZES",
                                               "VOID RUNE  PIERCES", "VENOM RUNE  POISON CLOUDS", "LIGHT RUNE  STRONG AND GUARDING" };
        if (el == pl.element) {
            if (pl.tier < 3) { pl.tier++; say(pl.tier == 3 ? "YOUR POWER IS COMPLETE" : "RUNE STRONGER"); }
            else pl.score += 500;
        } else { pl.element = el; pl.tier = 1; say(names[el]); }
        snd_play(S_RUNE); p->on = 0; return; }
    }
    if (pl.hp > 100) pl.hp = 100;
    if (pl.hp > 35) pl.low_warned = 0;
    snd_play(S_PICKUP);
    fx_add(11, p->x, p->y - PX(6));
    p->on = 0;
}

static void player_tick(u16 p1, u16 p2, u16 edge) {
    if (pl.dead) { if (++pl.dead_t > SEC(2.2)) game_over = 1; return; }
    if (pl.inv > 0) pl.inv--;
    if (pl.flash > 0) pl.flash--;
    if (pl.pulse_cd > 0) pl.pulse_cd--;
    if (pl.chain_t > 0 && --pl.chain_t == 0) pl.chain = 0;
    // left stick moves; opposing inputs cancel (p.3)
    int mx = ((p1 & PAD_RIGHT) ? 1 : 0) - ((p1 & PAD_LEFT) ? 1 : 0);
    int my = ((p1 & PAD_DOWN) ? 1 : 0) - ((p1 & PAD_UP) ? 1 : 0);
    int ax = ((p2 & PAD_RIGHT) ? 1 : 0) - ((p2 & PAD_LEFT) ? 1 : 0);
    int ay = ((p2 & PAD_DOWN) ? 1 : 0) - ((p2 & PAD_UP) ? 1 : 0);
    int speed = 401;                                                // 94 px/s
    if (cell[((pl.y >> FP) >> 4) * MAP_W + ((pl.x >> FP) >> 4)] == C_WATER) speed = 301;   // p.11: shallow water slows the Warden to 75 %
    int dx = 0, dy = 0;
    if (mx && my) { dx = mx * speed * 284 / 401; dy = my * speed * 284 / 401; } else { dx = mx * speed; dy = my * speed; }   // diagonals normalised
    if (pl.kt > 0) { pl.kt--; map_move(&pl.x, &pl.y, pl.kx, pl.ky, 5); }
    pl.moving = (mx || my);
    if (pl.moving) map_move(&pl.x, &pl.y, dx, dy, 5);
    { int k = cell[((pl.y >> FP) >> 4) * MAP_W + ((pl.x >> FP) >> 4)];                             // p.11: a conveyor adds 20 px/s
      if (k == C_BELT_E) map_move(&pl.x, &pl.y, PER_S(20), 0, 5); else if (k == C_BELT_S) map_move(&pl.x, &pl.y, 0, PER_S(20), 5); }
    pl.firing = (ax || ay);
    if (pl.firing) pl.aimdir = dir_from(ax, ay);
    if (pl.firing) pl.dir = pl.aimdir; else if (pl.moving) pl.dir = dir_from(mx, my);
    pl.anim++;
    if (pl.cast > 0) pl.cast--;
    if (pl.fire_cd > 0) pl.fire_cd--;
    if (pl.firing && pl.fire_cd == 0) {                             // basic bolt: 260 px/s, 0.19 s, 1 damage
        int d = pl.aimdir;
        shot_add(0, pl.x + dir_vx[d] * 8, pl.y - PX(12) + dir_vy[d] * 8, dir_vx[d] * 1109 >> 8, dir_vy[d] * 1109 >> 8, 2, 0, 0);
        pl.fire_cd = 11; pl.cast = 6; snd_play(S_SHOT);
    }
    stone_tick(pl.firing, pl.aimdir, (edge & (PAD_CROSS | PAD_SQUARE | PAD_R1)) != 0);
    if ((edge & (PAD_CIRCLE | PAD_TRI | PAD_R2)) && pl.pulse > 0 && pl.pulse_cd == 0) pulse_fire();
    // pickups
    for (int i = 0; i < MAX_PICKUPS; i++) {
        Pickup *p = &pickups[i];
        if (!p->on) continue;
        if (p->life > 0 && --p->life == 0) { p->on = 0; continue; }
        if (iabs((p->x - pl.x) >> FP) < 12 && iabs((p->y - pl.y) >> FP) < 12) collect(p);
    }
    // hazards and exit
    int tx = (pl.x >> FP) >> 4, ty = (pl.y >> FP) >> 4, k = cell[ty * MAP_W + tx];
    if (k == C_SPIKE && (play_ticks + (fd->world == 7 ? ((tx / 8 + ty / 8) & 1) * 120 : ((tx * 7 + ty * 13) & 3) * 45)) % 240 >= 180) hurt_player(fd->world == 7 ? 15 : fd->world == 6 ? 12 : fd->world == 5 ? 15 : fd->world == 2 ? 12 : fd->world == 3 ? 8 : 10, pl.x, pl.y + PX(4));   // spikes 10, spectral runes 12, spore puddles 8 (p.11)
    if (k == C_EXIT && !boss_alive) { floor_done = 1; snd_play(S_VICTORY); }
    if (k == C_TREASURE) {
        int id = (tx / 12 + ty / 10 * 4) & 15;
        if (!treasure_seen[id]) { treasure_seen[id] = 1; pressure += 60; }      // +6 once per chamber (p.6)
    }
}

// ------------------------------------------------------------------------------------------------ enemies
static void enemy_face(Enemy *e, int dx, int dy) { if (dx || dy) e->dir = dir_from(dx, dy); }

static void enemy_step(Enemy *e, int vx, int vy) {
    if (e->slow > 0) { int pct = (pl.tier >= 2) ? 50 : 60; vx = vx * pct / 100; vy = vy * pct / 100; }
    int k = cell[((e->y >> FP) >> 4) * MAP_W + ((e->x >> FP) >> 4)];                                // conveyors carry monsters too
    if (k == C_BELT_E) vx += PER_S(20); else if (k == C_BELT_S) vy += PER_S(20);
    map_move(&e->x, &e->y, vx, vy, enemy_defs[e->type].radius - 1);
}

// Head for the player along the flow field; straight at him when close and in sight.
static void seek(Enemy *e, int speed, int *vx, int *vy) {
    int ddx = (pl.x - e->x) >> FP, ddy = (pl.y - e->y) >> FP;
    int tx = (e->x >> FP) >> 4, ty = (e->y >> FP) >> 4;
    int here = flow[ty * MAP_W + tx];
    if (here <= 2 || here == 255) { norm(ddx, ddy, speed, vx, vy); return; }
    int best = here, bx = 0, by = 0;
    for (int oy = -1; oy <= 1; oy++)
        for (int ox = -1; ox <= 1; ox++) {
            if (!ox && !oy) continue;
            int nx = tx + ox, ny = ty + oy;
            if (map_solid(nx, ny)) continue;
            if (ox && oy && (map_solid(tx + ox, ty) || map_solid(tx, ty + oy))) continue;    // no corner cutting
            int f = flow[ny * MAP_W + nx];
            if (f < best) { best = f; bx = ox; by = oy; }
        }
    if (!bx && !by) { norm(ddx, ddy, speed, vx, vy); return; }
    int gx = ((tx + bx) * 16 + 8) - (e->x >> FP), gy = ((ty + by) * 16 + 8) - (e->y >> FP);
    norm(gx, gy, speed, vx, vy);
}

static void enemy_tick(Enemy *e) {
    const EnemyDef *d = &enemy_defs[e->type];
    if (e->hit) e->hit--;
    if (e->state == ES_SPAWN) { if (--e->timer <= 0) e->state = ES_MOVE; return; }
    if (e->state == ES_DEAD) { if (--e->timer <= 0) e->state = ES_FREE; return; }
    if (e->slow > 0) e->slow--;
    if (e->frozen > 0) { e->frozen--; return; }
    if (e->cool > 0) e->cool--;
    e->anim++;
    int speed = PER_S(d->speed);
    if (difficulty == 0) speed = speed * 9 / 10; else if (difficulty == 2) speed = speed * 11 / 10;
    int ddx = (pl.x - e->x) >> FP, ddy = (pl.y - e->y) >> FP;
    int dist = isqrt(ddx * ddx + ddy * ddy);
    int vx = 0, vy = 0;
    if (pl.dead) { e->state = ES_MOVE; return; }
    switch (e->type) {
    case E01_RUNNER:
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
            if (dist < 22 && e->cool == 0 && pl.inv == 0) { e->state = ES_TELL; e->timer = SEC(0.25); enemy_face(e, ddx, ddy); }   // no piling on while the Warden reels
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) { e->state = ES_ATTACK; e->timer = 6; norm(ddx, ddy, 512, &vx, &vy); e->kx = vx; e->ky = vy; }   // 12 px lunge
        } else if (e->state == ES_ATTACK) {
            enemy_step(e, e->kx, e->ky);
            if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = 20; }
        } else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = 20; }
        break;
    case E02_ARCHER:
        if (e->state == ES_MOVE) {
            if (dist < 68) { norm(-ddx, -ddy, speed, &vx, &vy); enemy_step(e, vx, vy); }          // holds 68 to 92 px
            else if (dist > 92 || !map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8))) { seek(e, speed, &vx, &vy); enemy_step(e, vx, vy); }
            enemy_face(e, ddx, ddy);
            if (e->cool == 0 && dist <= 130 && dist >= 40 && map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8))) { e->state = ES_TELL; e->timer = SEC(0.45); }
        } else if (e->state == ES_TELL) {
            enemy_face(e, ddx, ddy);
            if (--e->timer <= 0) {
                norm(ddx, ddy, PER_S(110), &vx, &vy);                                             // arrow 110 px/s
                eshot_add(0, e->x, e->y - PX(10), vx, vy, d->dmg);
                e->state = ES_RECOVER; e->timer = 12; e->cool = SEC(1.5); snd_play(S_SHOT);
            }
        } else if (--e->timer <= 0) e->state = ES_MOVE;
        break;
    case E03_REVENANT:
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, ddx, ddy); enemy_step(e, vx, vy);
            if (dist < 24 && e->cool == 0) { e->state = ES_TELL; e->timer = SEC(0.5); }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                e->state = ES_ATTACK; e->timer = 8;
                int fx = ((pl.x - e->x) >> FP) * dir_vx[e->dir] + ((pl.y - e->y) >> FP) * dir_vy[e->dir];
                if (dist < 30 && fx > 0) hurt_player(d->dmg, e->x, e->y);
            }
        } else if (e->state == ES_ATTACK) { if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(0.6); } }   // guard open
        else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = 30; }
        break;
    case E04_RAT:
        if (e->state == ES_MOVE) {
            if (--e->timer <= 0) {                                                                // 0.3 s direction hold
                e->timer = SEC(0.3);
                int bd = dir_from(ddx, ddy), tx, ty;
                seek(e, 256, &tx, &ty); if (tx || ty) bd = dir_from(tx, ty);
                bd = (bd + ((e->anim / 18) & 1 ? 1 : 7)) & 7;                                     // zigzag
                e->vx = dir_vx[bd] * speed >> 8; e->vy = dir_vy[bd] * speed >> 8; e->dir = bd;
            }
            enemy_step(e, e->vx, e->vy);
        } else if (--e->timer <= 0) { e->state = ES_MOVE; e->timer = 0; }
        break;
    case E05_WRAITH:                                                            // p.9
        if (e->state == ES_MOVE) {                                              // drifts through walls, cannot be hurt
            norm(ddx, ddy, speed, &vx, &vy); enemy_face(e, ddx, ddy);
            int nx = ((e->x + vx) >> FP) >> 4, ny = ((e->y + vy) >> FP) >> 4;
            if (nx >= 1 && ny >= 1 && nx < map_w - 1 && ny < map_h - 1 && cell[ny * MAP_W + nx] != C_GATE) { e->x += vx; e->y += vy; }   // not through locked doors
            e->timer++;
            if (!map_solid_px(e->x, e->y) && (dist < 30 || e->timer >= SEC(1.2))) { e->state = ES_TELL; e->timer = SEC(0.8); snd_play(S_ICE); }
        } else if (e->state == ES_TELL) {                                       // solid for 0.8 s: the white core shows
            enemy_face(e, ddx, ddy);
            if (--e->timer <= 0) {
                if (dist < 36) { e->state = ES_ATTACK; e->timer = 10; norm(ddx, ddy, 640, &vx, &vy); e->kx = vx; e->ky = vy; }
                else { e->state = ES_MOVE; e->timer = 0; }
            }
        } else if (e->state == ES_ATTACK) {
            enemy_step(e, e->kx, e->ky);
            if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(0.5); }
        } else if (--e->timer <= 0) { e->state = ES_MOVE; e->timer = 0; }
        break;
    case E06_PRIEST:                                                            // p.9: kx counts his raisings, ky is the corpse
        if (e->state == ES_MOVE) {
            int c = -1;
            if (e->cool == 0 && e->kx < 2)
                for (int k = 0; k < MAX_CORPSES; k++)
                    if (corpses[k].on && !corpses[k].claimed && corpses[k].t > SEC(1) && dist_px(e->x, e->y, corpses[k].x, corpses[k].y) < 110) { c = k; break; }
            if (c >= 0) { e->state = ES_TELL; e->timer = SEC(0.7); e->ky = c; corpses[c].claimed = 1; snd_play(S_VOID); }
            else if (dist < 70) { norm(-ddx, -ddy, speed, &vx, &vy); enemy_step(e, vx, vy); }     // keeps away from the Warden
            else if (dist > 110 || !map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8))) { seek(e, speed, &vx, &vy); enemy_step(e, vx, vy); }
            enemy_face(e, ddx, ddy);
        } else if (e->state == ES_TELL) {                                       // chants 0.7 s
            if (--e->timer <= 0) {
                int c = e->ky;
                if (corpses[c].on) {
                    enemy_spawn(corpses[c].type, corpses[c].x, corpses[c].y, EF_REVIVED, e->room);
                    corpses[c].on = 0; e->kx++; snd_play(S_SPAWN);
                }
                e->state = ES_RECOVER; e->timer = 20; e->cool = SEC(4);
            }
        } else if (--e->timer <= 0) e->state = ES_MOVE;
        break;
    case E07_SPORE:                                                             // p.9: kx 1 = shot and going off, 2 = swelling by itself
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
            if (dist < 18) { e->state = ES_TELL; e->timer = SEC(0.6); e->kx = 2; snd_play(S_BOSSTELL); }
        } else if (e->state == ES_TELL && --e->timer <= 0) {
            zone_add(e->x, e->y, 20, 0, 4, d->dmg, 5, 0, 0, 0);                 // 20 px burst
            e->state = ES_DEAD; e->timer = 18; e->anim = 0;
        }
        break;
    case E08_SPITTER:                                                           // p.9: plants its feet and lobs a spore
        if (e->state == ES_MOVE) {
            int los = map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8));
            if (dist > 120 || !los) { seek(e, speed, &vx, &vy); enemy_step(e, vx, vy); }
            enemy_face(e, ddx, ddy);
            if (e->cool == 0 && dist <= 150 && los) { e->state = ES_TELL; e->timer = SEC(0.6); }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                lob_add(e->x, e->y - PX(14), pl.x, pl.y, SEC(0.8));
                zone_add(pl.x, pl.y, 14, SEC(0.8), SEC(2), d->dmg, 5, 0, 0, 0); // landing ring, then a cloud for 2 s
                e->state = ES_RECOVER; e->timer = 20; e->cool = SEC(2); snd_play(S_SHOT);
            }
        } else if (--e->timer <= 0) e->state = ES_MOVE;
        break;
    case E09_STALKER:                                                           // p.9: kx, ky hold the spot it locked on to
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, ddx, ddy); enemy_step(e, vx, vy);
            if (dist < 100 && e->cool == 0) { e->state = ES_TELL; e->timer = SEC(1.0); e->kx = pl.x >> FP; e->ky = pl.y >> FP; snd_play(S_DOOR); }
        } else if (e->state == ES_TELL) {                                       // under the floor, up to 1 s
            int gx = e->kx - (e->x >> FP), gy = e->ky - (e->y >> FP), gd = isqrt(gx * gx + gy * gy);
            if (gd > 3) { norm(gx, gy, PER_S(110), &vx, &vy); e->x += vx; e->y += vy; }
            if (--e->timer <= 0 || gd <= 3) {
                if (map_solid_px(e->x, e->y)) { e->x = PX(e->kx); e->y = PX(e->ky); }
                e->state = ES_ATTACK; e->timer = SEC(0.6);
                zone_add(e->x, e->y, 16, SEC(0.6), 6, d->dmg, 8, 0, 0, 0);      // eruption ring 0.6 s
            }
        } else if (e->state == ES_ATTACK) {
            if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(1.0); enemy_face(e, ddx, ddy); }   // open for 1 s
        } else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = SEC(1.5); }
        break;
    case E10_KNIGHT:                                                            // p.9: walks, faster through water; trident thrust 0.45 s tell, reach 20 px
        if (e->state == ES_MOVE) {
            if (cell[((e->y >> FP) >> 4) * MAP_W + ((e->x >> FP) >> 4)] == C_WATER) speed = speed * 13 / 10;
            seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
            if (dist < 24 && e->cool == 0) { e->state = ES_TELL; e->timer = SEC(0.45); enemy_face(e, ddx, ddy); }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                e->state = ES_ATTACK; e->timer = 10; snd_play(S_SHOT);
                int along = (ddx * dir_vx[e->dir] + ddy * dir_vy[e->dir]) >> 8;                     // along the way he faced when he drew back
                int across2 = dist * dist - along * along;
                if (along > 0 && along < 30 && across2 < 9 * 9 && pl.inv == 0) hurt_player(d->dmg, e->x, e->y);
            }
        } else if (e->state == ES_ATTACK) { if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(0.5); } }
        else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = SEC(0.5); }
        break;
    case E11_SIREN:                                                             // p.9: stops, sings 0.8 s, five slow bolts in a fan every 2.2 s
        if (e->state == ES_MOVE) {
            int see = map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8));
            if (dist < 70) { norm(-ddx, -ddy, speed, &vx, &vy); enemy_step(e, vx, vy); }
            else if (dist > 110 || !see) { seek(e, speed, &vx, &vy); enemy_step(e, vx, vy); }
            enemy_face(e, ddx, ddy);
            if (e->cool == 0 && dist <= 140 && see) { e->state = ES_TELL; e->timer = SEC(0.8); snd_play(S_SPAWN); }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                static const s16 rc[5] = {234, 250, 256, 250, 234}, rs[5] = {-104, -53, 0, 53, 104};   // -24, -12, 0, 12, 24 degrees: gaps between
                norm(ddx, ddy, PER_S(70), &vx, &vy);
                for (int k = 0; k < 5; k++) eshot_add(2, e->x, e->y - PX(12), (vx * rc[k] - vy * rs[k]) >> 8, (vx * rs[k] + vy * rc[k]) >> 8, d->dmg);
                e->state = ES_RECOVER; e->timer = SEC(0.4); e->cool = SEC(1.4); snd_play(S_SHOT);
            }
        } else if (--e->timer <= 0) e->state = ES_MOVE;
        break;
    case E12_EEL:                                                               // p.9: water only; sparks 0.4 s, then crosses its lane in a straight line
        if (e->state == ES_MOVE) {
            if (e->cool == 0 && dist < 150) {
                static const s8 ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1}; static const u8 dd[4] = {6, 2, 0, 4};
                int tx = (e->x >> FP) >> 4, ty = (e->y >> FP) >> 4, best = -1, bs = 0;
                for (int k = 0; k < 4; k++) {
                    int run = 0; while (run < 20 && is_water(tx + ox[k] * (run + 1), ty + oy[k] * (run + 1))) run++;
                    if (run < 2) continue;
                    int sc = ddx * ox[k] + ddy * oy[k] + run;                                       // the lane that runs toward the Warden's side
                    if (best < 0 || sc > bs) { best = k; bs = sc; }
                }
                if (best >= 0) { e->dir = dd[best]; e->kx = ox[best]; e->ky = oy[best]; e->state = ES_TELL; e->timer = SEC(0.4); e->x = PX(tx * 16 + 8); e->y = PX(ty * 16 + 10); }
                else e->cool = SEC(1);
            }
        } else if (e->state == ES_TELL) { if (--e->timer <= 0) { e->state = ES_ATTACK; e->timer = SEC(4); } }
        else if (e->state == ES_ATTACK) {
            s32 nx = e->x + e->kx * speed, ny = e->y + e->ky * speed;
            if (!is_water(((nx >> FP) + e->kx * 9) >> 4, ((ny >> FP) + e->ky * 9) >> 4) || --e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(0.8); }
            else { e->x = nx; e->y = ny; }
        } else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = SEC(1.0); }
        break;
    case E13_IMP:                                                               // p.9: quick lateral dodges; a short fireball after 0.35 s; 1.4 s cooldown
        if (e->state == ES_MOVE) {
            int see = map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8));
            if (e->kx > 0) {                                                    // a dodge: 0.2 s sideways at twice the pace
                e->kx--; norm(-ddy * e->ky, ddx * e->ky, speed * 2, &vx, &vy); enemy_step(e, vx, vy);
            } else {
                if (dist > 70 || !see) { seek(e, speed, &vx, &vy); enemy_step(e, vx, vy); }
                else if (dist < 44) { norm(-ddx, -ddy, speed, &vx, &vy); enemy_step(e, vx, vy); }
                if ((rnd() & 63) == 0 || (pl.firing && (rnd() & 15) == 0)) { e->kx = 12; e->ky = (rnd() & 1) ? 1 : -1; }
                if (e->cool == 0 && dist < 84 && see) { e->state = ES_TELL; e->timer = SEC(0.35); }
            }
            enemy_face(e, ddx, ddy);
        } else if (e->state == ES_TELL) {
            enemy_face(e, ddx, ddy);
            if (--e->timer <= 0) {
                norm(ddx, ddy, PER_S(100), &vx, &vy);
                int s = eshot_add(3, e->x, e->y - PX(10), vx, vy, d->dmg);
                if (s >= 0) eshots[s].life = SEC(0.95);                                            // short range: about 95 px
                e->state = ES_RECOVER; e->timer = 14; e->cool = SEC(1.4); snd_play(S_EMBER);
            }
        } else if (--e->timer <= 0) e->state = ES_MOVE;
        break;
    case E14_GOLEM:                                                             // p.9: arm up 0.75 s, the slam makes a 28 px ring; 2.5 s cooldown
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
            if (dist < 30 && e->cool == 0) {
                e->state = ES_TELL; e->timer = SEC(0.75); enemy_face(e, ddx, ddy);
                zone_add(e->x, e->y, 28, SEC(0.75), 6, d->dmg, 9, 0, 0, 0);
            }
        } else if (e->state == ES_TELL) { if (--e->timer <= 0) { e->state = ES_ATTACK; e->timer = 18; } }
        else if (e->state == ES_ATTACK) { if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(0.5); } }
        else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = SEC(2.5); }
        break;
    case E15_WITCH:                                                             // p.9: marks three floor circles that ignite after 0.9 s; 3 s cooldown
        if (e->state == ES_MOVE) {
            int see = map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8));
            if (dist < 70) { norm(-ddx, -ddy, speed, &vx, &vy); enemy_step(e, vx, vy); }
            else if (dist > 110 || !see) { seek(e, speed, &vx, &vy); enemy_step(e, vx, vy); }
            enemy_face(e, ddx, ddy);
            if (e->cool == 0 && dist <= 150 && see) { e->state = ES_TELL; e->timer = SEC(0.5); }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                int a0 = rnd() & 7;
                zone_add(pl.x, pl.y, 14, SEC(0.9), SEC(0.5), d->dmg, 255, F_FP_0_0, 0, 0);
                for (int k = 0; k < 2; k++) {
                    int dd = (a0 + k * 3) & 7; s32 x = pl.x + dir_vx[dd] * 40, y = pl.y + dir_vy[dd] * 40;
                    if (!map_solid_px(x, y)) zone_add(x, y, 14, SEC(0.9), SEC(0.5), d->dmg, 255, F_FP_0_0, 0, 0);
                }
                e->state = ES_RECOVER; e->timer = SEC(0.5); e->cool = SEC(3); snd_play(S_SPAWN);
            }
        } else if (--e->timer <= 0) e->state = ES_MOVE;
        break;
    case E16_CRAWLER:                                                           // p.10: scuttles in groups; mouth opens, then a 0.3 s dash
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
            if (dist < 52 && e->cool == 0 && map_los(e->x, e->y - PX(4), pl.x, pl.y - PX(8))) {
                int busy = 0;                                                   // the pack takes turns: two at a time (mine, so a group can be read)
                for (int k = 0; k < MAX_ENEMIES; k++) if (enemies[k].type == E16_CRAWLER && (enemies[k].state == ES_TELL || enemies[k].state == ES_ATTACK)) busy++;
                if (busy < 2) { e->state = ES_TELL; e->timer = SEC(0.3); enemy_face(e, ddx, ddy); } else e->cool = 12;
            }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) { e->state = ES_ATTACK; e->timer = SEC(0.3); norm(ddx, ddy, PER_S(160), &vx, &vy); e->kx = vx; e->ky = vy; }   // 48 px
        } else if (e->state == ES_ATTACK) { enemy_step(e, e->kx, e->ky); if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(0.4); } }
        else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = SEC(1.3); }
        break;
    case E17_SENTINEL:                                                          // p.10: a mouth that does not move; opens 0.7 s, fires three teeth; shut, it turns shots
        if (e->state == ES_MOVE) {
            if (e->cool == 0 && dist < 120 && map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8))) { e->state = ES_TELL; e->timer = SEC(0.7); snd_play(S_DOOR); }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                int tx, ty;
                norm(ddx, ddy, PER_S(95), &vx, &vy);
                eshot_add(4, e->x, e->y - PX(10), vx, vy, d->dmg);
                rot(vx, vy, 250, 53, &tx, &ty); eshot_add(4, e->x, e->y - PX(10), tx, ty, d->dmg);
                rot(vx, vy, 250, -53, &tx, &ty); eshot_add(4, e->x, e->y - PX(10), tx, ty, d->dmg);
                e->state = ES_ATTACK; e->timer = SEC(0.4); snd_play(S_VENOM);                      // still open for a moment after it spits (mine)
            }
        } else if (e->state == ES_ATTACK) { if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(2.4); } }      // shut for 2.4 s between volleys (mine)
        else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = 10; }
        break;
    case E18_WEEPER:                                                            // p.10: drips an acid patch every 2 s (0.6 s warning, radius 12, lasts 2 s)
        seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
        if (++e->kx >= SEC(2)) { e->kx = 0; zone_add(e->x, e->y, 12, SEC(0.6), SEC(2), d->dmg, 255, F_AC_0_0, 0, 0); }
        break;
    case E20_HOUND:                                                             // p.10: crouches 0.45 s, locks its line, charges 40 px; 0.8 s to recover
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
            if (dist < 60 && e->cool == 0 && map_los(e->x, e->y - PX(6), pl.x, pl.y - PX(8))) { e->state = ES_TELL; e->timer = SEC(0.45); enemy_face(e, ddx, ddy); norm(ddx, ddy, PER_S(240), &vx, &vy); e->kx = vx; e->ky = vy; }
        } else if (e->state == ES_TELL) { if (--e->timer <= 0) { e->state = ES_ATTACK; e->timer = 10; snd_play(S_HIT2); } }
        else if (e->state == ES_ATTACK) { enemy_step(e, e->kx, e->ky); if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(0.8); } }
        else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = SEC(0.5); }
        break;
    case E19_SERAPH:                                                            // p.10: floats; 0.6 s tell, six radial bolts; 2.2 s cooldown
        if (e->state == ES_MOVE) {
            int see = map_los(e->x, e->y - PX(8), pl.x, pl.y - PX(8));
            if (dist < 64) { norm(-ddx, -ddy, speed, &vx, &vy); enemy_step(e, vx, vy); }
            else if (dist > 104 || !see) { seek(e, speed, &vx, &vy); enemy_step(e, vx, vy); }
            enemy_face(e, ddx, ddy);
            if (e->cool == 0 && dist < 130 && see) { e->state = ES_TELL; e->timer = SEC(0.6); }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                int bx = PER_S(80), by = 0, nx, ny;
                if (rnd() & 1) rot(bx, by, 222, 128, &bx, &by);                 // every other volley is turned 30 degrees
                for (int k = 0; k < 6; k++) { eshot_add(5, e->x, e->y - PX(14), bx, by, d->dmg); rot(bx, by, 128, 222, &nx, &ny); bx = nx; by = ny; }
                e->state = ES_RECOVER; e->timer = SEC(0.4); e->cool = SEC(2.2); snd_play(S_VOID);
            }
        } else if (--e->timer <= 0) e->state = ES_MOVE;
        break;
    case E21_BREAKER:                                                           // p.10: armoured; 0.8 s tell with only its back open, a 30 px crescent, then open all round for 1 s
        if (e->state == ES_MOVE) {
            seek(e, speed, &vx, &vy); enemy_face(e, vx, vy); enemy_step(e, vx, vy);
            if (dist < 40 && e->cool == 0) {                                    // it swings a little early, so it can be drawn out (mine)
                e->state = ES_TELL; e->timer = SEC(0.8); enemy_face(e, ddx, ddy); snd_play(S_BOSSTELL);
                if (!(breaker_told++)) say("SEALBREAKER. STRIKE AFTER IT SWINGS");
            }
        } else if (e->state == ES_TELL) {
            if (--e->timer <= 0) {
                e->state = ES_ATTACK; e->timer = 12; fx_add(9, e->x + dir_vx[e->dir] * 18, e->y + dir_vy[e->dir] * 18 - PX(8));
                if (dist < 36 && ddx * dir_vx[e->dir] + ddy * dir_vy[e->dir] > 0 && pl.inv == 0) hurt_player(d->dmg, e->x, e->y);
            }
        } else if (e->state == ES_ATTACK) { if (--e->timer <= 0) { e->state = ES_RECOVER; e->timer = SEC(1.0); } }
        else if (--e->timer <= 0) { e->state = ES_MOVE; e->cool = SEC(1.0); }
        break;
    }
    // contact (p.4): the listed damage, once per invulnerability window
    // the Bone Runner hurts with its lunge, not by standing beside the Warden; the rat bites on touch
    int touch = (e->type == E10_KNIGHT || e->type == E14_GOLEM || e->type == E21_BREAKER) ? 0 : (e->type == E16_CRAWLER || e->type == E20_HOUND) ? e->state == ES_ATTACK : e->type == E12_EEL ? (e->state == ES_ATTACK || e->state == ES_TELL) : e->type == E03_REVENANT || e->type == E07_SPORE || e->type == E09_STALKER ? 0 : (e->type == E01_RUNNER || e->type == E05_WRAITH) ? e->state == ES_ATTACK : 1;
    if (e->state != ES_SPAWN && dist < d->radius + 7 && pl.inv == 0 && touch) {
        hurt_player(d->dmg, e->x, e->y);
        if (e->type == E04_RAT) { e->state = ES_RECOVER; e->timer = SEC(0.35); }                  // pauses after a bite
    }
}

static void separate(void) {                                                    // soft separation (p.3)
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *a = &enemies[i];
        if (a->state < ES_MOVE || a->state == ES_DEAD || untouchable(a) || a->type == E12_EEL || a->type == E17_SENTINEL) continue;      // eels keep to their water
        for (int j = i + 1; j < MAX_ENEMIES; j++) {
            Enemy *b = &enemies[j];
            if (b->state < ES_MOVE || b->state == ES_DEAD || untouchable(b) || b->type == E12_EEL || b->type == E17_SENTINEL) continue;
            int dx = (b->x - a->x) >> FP, dy = (b->y - a->y) >> FP;
            int r = enemy_defs[a->type].radius + enemy_defs[b->type].radius;
            if (dx > -r && dx < r && dy > -r && dy < r) {
                int px = dx > 0 ? 96 : dx < 0 ? -96 : ((i + j) & 1 ? 96 : -96), py = dy > 0 ? 96 : dy < 0 ? -96 : 0;
                map_move(&a->x, &a->y, -px, -py, enemy_defs[a->type].radius - 1);
                map_move(&b->x, &b->y, px, py, enemy_defs[b->type].radius - 1);
            }
        }
    }
}

static void eshots_tick(void) {
    for (int i = 0; i < MAX_ESHOTS; i++) {
        EShot *s = &eshots[i];
        if (!s->on) continue;
        if (--s->life <= 0) { s->on = 0; continue; }
        s->x += s->vx; s->y += s->vy;
        if (map_block((s->x >> FP) >> 4, (s->y >> FP) >> 4)) { fx_add(0, s->x, s->y); s->on = 0; continue; }
        // a linked stone blocks one shot per 1.2 s (Light: 0.9 / 0.65 / 0.45)                    (p.5)
        if (pl.has_stone && pl.stone_state == 0 && pl.block_cd == 0 && dist_px(s->x, s->y, pl.sx, pl.sy - PX(12)) < 9) {
            pl.block_cd = pl.element == EL_LIGHT ? (pl.tier >= 3 ? 27 : pl.tier == 2 ? 39 : 54) : 72;
            fx_add(10, s->x, s->y); snd_play(S_HIT2); s->on = 0; continue;
        }
        int dx = (s->x - pl.x) >> FP, dy = ((s->y - pl.y) >> FP) + 10;
        if (dx > -7 && dx < 7 && dy > -10 && dy < 10) { hurt_player(s->dmg, s->x - s->vx * 4, s->y - s->vy * 4); if (pl.inv) s->on = 0; }
    }
}

// --------------------------------------------------------------------------------------------- generators
static void gens_tick(void) {
    for (int g = 0; g < MAX_GENS; g++) {
        Gen *q = &gens[g];
        if (!q->on) continue;
        if (q->hit) q->hit--;
        q->anim++;
        if (q->dead) {                                                           // play test, 19 Dec 2026: the double-size blast and the heap left behind looked wrong
            if (q->anim == 5) fx_add(13, q->x - PX(12), q->y - PX(22));
            if (q->anim == 10) fx_add(13, q->x + PX(13), q->y - PX(10));
            if (q->anim >= SEC(1.5)) {                                           // the wreck blinks out and its three tiles are floor again
                int gx = (q->x >> FP) >> 4, gy = ((q->y >> FP) - 1) >> 4;
                for (int dx = -1; dx <= 1; dx++) if (gx + dx >= 0 && gx + dx < map_w && cell[gy * MAP_W + gx + dx] == C_OBST) map_set(gx + dx, gy, C_FLOOR);
                q->on = 0;
            }
            continue;
        }
        if (q->hp2 <= 0) {                                                       // 500 points, pressure +4 (p.6, p.10)
            q->dead = 1; q->anim = 0; add_score(500, EF_AUTHORED); pressure += 40;
            fx_add(13, q->x, q->y - PX(14)); snd_play(S_GENBREAK);
            continue;
        }
        int active = dist_px(pl.x, pl.y, q->x, q->y) < 144 || (q->room < 16 && room_state[q->room] == 1);
        if (!active || q->budget <= 0) { q->warn = 0; continue; }
        if (--q->timer <= SEC(0.5)) q->warn = 1;                                 // warns 0.5 s
        if (q->timer <= 0) {
            q->timer = (q->type == 2 || q->type == 4 || q->type == 5 || q->type == 7) ? SEC(3) : q->type == 3 ? SEC(2.8) : SEC(2.5); q->warn = 0;
            int type = (rnd() & 3) ? E01_RUNNER : E04_RAT, live = 0;             // G01 makes E01 and E04
            if (q->type == 2) type = (rnd() & 1) ? E05_WRAITH : E01_RUNNER;      // G02 makes E05 and E01 (p.10)
            if (q->type == 3) type = (rnd() % 3) ? E07_SPORE : E08_SPITTER;      // G03 makes E07 and E08
            if (q->type == 7) type = (rnd() & 1) ? E19_SERAPH : E20_HOUND;       // G07 makes E19 and E20
            if (q->type == 6) type = fd->world == 7 ? E16_CRAWLER : (rnd() % 3) ? E16_CRAWLER : E18_WEEPER;     // G06 makes E16 and E18
            if (q->type == 5) type = (rnd() % 3) ? E13_IMP : E14_GOLEM;          // G05 makes E13 and E14
            if (q->type == 4) type = E10_KNIGHT;                                 // G04 makes E10, and E12 where there is water beside it
            for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) live++;
            if (live >= 40) continue;
            s32 x = q->x + PX((int)(rnd() % 41) - 20), y = q->y + PX(10 + (int)(rnd() % 12));
            if (map_solid_px(x, y)) { x = q->x; y = q->y + PX(12); }
            if (q->type == 4 && (rnd() & 1)) for (int k = 0; k < 8; k++) {
                int wx = ((q->x >> FP) >> 4) + (int)(rnd() % 7) - 3, wy = ((q->y >> FP) >> 4) + (int)(rnd() % 7) - 3;
                if (is_water(wx, wy)) { x = PX(wx * 16 + 8); y = PX(wy * 16 + 10); type = E12_EEL; break; }
            }
            if ((type == E12_EEL || !map_solid_px(x, y)) && enemy_spawn(type, x, y, EF_GENERATED, 255) >= 0) { q->budget -= enemy_defs[type].cost; snd_play(S_SPAWN); }
        }
    }
}

// --------------------------------------------------------------------------------------------- tide plates (p.11)
// Standing on a plate drains its pools: 1.5 s of warning, then the deep water turns shallow. Pools only ever
// hold optional things, so nothing on the way to the seal waits on a plate.
static void tide_tick(void) {
    for (int k = 0; k < 4; k++) {
        if (!switches[k].on || switches[k].state == 2) continue;
        if (switches[k].state == 0) {
            if (((pl.x >> FP) >> 4) == switches[k].tx && ((pl.y >> FP) >> 4) == switches[k].ty) {
                switches[k].state = 1; switches[k].t = SEC(1.5); snd_play(S_DOOR); say("THE TIDE TURNS. THE POOL DRAINS");
            }
            continue;
        }
        int done = --switches[k].t <= 0;
        for (int g = 0; g < fd->ngates; g++) {
            const Gate *gt = &fd->gates[g];
            if (gt->kind != G_TIDE || gt->need != switches[k].id) continue;
            for (int y = gt->y0; y <= gt->y1; y++)
                for (int x = gt->x0; x <= gt->x1; x++) {
                    if (cell[y * MAP_W + x] != C_DEEP) continue;
                    if (done) map_set(x, y, C_WATER); else map_tile(x, y, (switches[k].t / 6) & 1 ? 60 : 62);   // the pool flickers pale while it drains
                }
        }
        if (done) { switches[k].state = 2; flow_tx = -1; snd_play(S_SECRET); }
    }
}

// ------------------------------------------------------------------------------- wall events (p.7, World 6 p.11)
// Authored pairs of open and closed tiles. Walking past the trigger starts one: 1.25 s of warning, then the
// marked floor closes and the marked wall opens. Nothing closes on the Warden or a monster (that tile waits),
// the way to the stair is checked first and the event is dropped if it would be cut, and events are 20 s apart.
static void shift_cells(int id, int post) {                                     // write the after (or before) state straight into the cells, no redraw
    for (int g = 0; g < fd->ngates; g++) {
        const Gate *gt = &fd->gates[g];
        if ((gt->kind != G_SHUT && gt->kind != G_PART) || gt->need != id) continue;
        int k = (gt->kind == G_SHUT) == post ? C_WALL : C_FLOOR;
        for (int y = gt->y0; y <= gt->y1; y++) for (int x = gt->x0; x <= gt->x1; x++) cell[y * MAP_W + x] = k;
    }
}
static int actor_on(int tx, int ty) {
    int x0 = tx * 16 - 6, x1 = tx * 16 + 22, y0 = ty * 16 - 6, y1 = ty * 16 + 22, px = pl.x >> FP, py = pl.y >> FP;
    if (px > x0 && px < x1 && py > y0 && py < y1) return 1;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        const Enemy *e = &enemies[i];
        if (e->state == ES_FREE) continue;
        int ex = e->x >> FP, ey = e->y >> FP;
        if (ex > x0 && ex < x1 && ey > y0 && ey < y1) return 1;
    }
    return 0;
}
static void shift_tick(void) {
    if (shift_cool > 0) shift_cool--;
    for (int k = 0; k < 2; k++) {
        if (!shifts[k].on || shifts[k].state == 3) continue;
        int id = shifts[k].id;
        if (shifts[k].state == 0) {
            int dx = (pl.x >> FP) - (shifts[k].tx * 16 + 8), dy = (pl.y >> FP) - (shifts[k].ty * 16 + 8);
            if (shift_cool > 0 || dx * dx + dy * dy > 30 * 30) continue;
            shift_cells(id, 1);
            int ok = map_exit_reach((pl.x >> FP) >> 4, (pl.y >> FP) >> 4);
            shift_cells(id, 0);
            if (!ok) { shifts[k].state = 3; continue; }                         // rolled back for good
            shifts[k].state = 1; shifts[k].t = SEC(1.25); snd_play(S_BOSSTELL); say("THE LABYRINTH MOVES. STAND CLEAR");
            continue;
        }
        int pending = 0;
        if (shifts[k].state == 1 && --shifts[k].t <= 0) { shifts[k].state = 2; shift_cool = SEC(20); snd_play(S_DOOR); }
        for (int g = 0; g < fd->ngates; g++) {
            const Gate *gt = &fd->gates[g];
            if ((gt->kind != G_SHUT && gt->kind != G_PART) || gt->need != id) continue;
            for (int y = gt->y0; y <= gt->y1; y++)
                for (int x = gt->x0; x <= gt->x1; x++) {
                    int want = gt->kind == G_SHUT ? C_WALL : C_FLOOR;
                    if (cell[y * MAP_W + x] == want) continue;
                    if (shifts[k].state == 1) { map_tile(x, y, 60 + ((shifts[k].t / 6) & 1)); pending = 1; }       // the tiles twitch
                    else if (want == C_WALL && actor_on(x, y)) { map_tile(x, y, 60 + ((play_ticks / 6) & 1)); pending = 1; }
                    else { map_set(x, y, want); fx_add(10, PX(x * 16 + 8), PX(y * 16 + 8)); }
                }
        }
        if (shifts[k].state == 2) { flow_tx = -1; if (!pending) shifts[k].state = 3; }
    }
}

// ------------------------------------------------------------------------------------- rooms and the director
// A head start when a room wakes (play test, 20 Dec 2026: the door closed and the monsters were on the player
// at once). Measured before this: the nearest monster touched a Warden who stood still 1.2 s after the door
// shut (median of 40 doorways), 0.6 s at worst. Now a room's own monsters take 1.0 s to rise, not 0.5 (p.4), and
// one that stands nearer than 112 px (seven tiles) waits as long again as it would take to walk that gap, so none
// reaches him sooner than if it had begun seven tiles off. They blink while they rise and cannot hurt or be hurt.
static int room_wait(const Enemy *e) {
    int sp = enemy_defs[e->type].speed, d = dist_px(pl.x, pl.y, e->x, e->y), t = SEC(1.0);
    if (sp && d < 112) t += (112 - d) * 60 / sp;
    return t > SEC(2.5) ? SEC(2.5) : t;
}

static void rooms_tick(void) {
    tide_tick();
    shift_tick();
    if (fd->world == 7 && !shrine_used && pl.hp < 100 && !pl.dead) {               // p.11: a fixed restorative shrine, +35 HP, capped
        int tx = (pl.x >> FP) >> 4, ty = (pl.y >> FP) >> 4;
        if (cell[ty * MAP_W + tx + 1] == C_SHRINE || cell[ty * MAP_W + tx - 1] == C_SHRINE || cell[(ty - 1) * MAP_W + tx] == C_SHRINE || cell[(ty + 1) * MAP_W + tx] == C_SHRINE) {
            shrine_used = 1; pl.hp = pl.hp + 35 > 100 ? 100 : pl.hp + 35; snd_play(S_RUNE); say("THE SHRINE RESTORES YOU  +35 HEALTH");
        }
    }
    for (int r = 0; r < fd->nrooms && r < 16; r++) {
        const Room *rm = &fd->rooms[r];
        if (room_state[r] == 0) {
            int qx = pl.x >> FP, qy = pl.y >> FP;                                   // half a tile inside: clear of the gate cells, and
            if (qx >= rm->x0 * 16 + 8 && qx <= rm->x1 * 16 + 8 && qy >= rm->y0 * 16 + 8 && qy <= rm->y1 * 16 + 8) {   // walking the edge row still counts
                room_state[r] = 1;
                for (int i = 0; i < fd->nents; i++) {
                    const Ent *e = &fd->ents[i];
                    if (e->kind == K_ENEMY && e->room == r) {
                        int k = enemy_spawn(e->type, PX(e->tx * 16 + 8), PX(e->ty * 16 + 12), EF_AUTHORED, r);
                        if (k >= 0) enemies[k].timer = room_wait(&enemies[k]);
                    }
                }
                if (rm->mandatory) {
                    for (int g = 0; g < fd->ngates; g++)
                        if (fd->gates[g].kind == G_ENCOUNTER && fd->gates[g].need == r) { gate_open[g] = 0; gate_cells(&fd->gates[g], C_GATE); }
                    for (int k = 0; k < MAX_ENEMIES; k++) {                                         // a follower caught in the gateway is crushed: inside a shut gate nothing could reach it
                        Enemy *q = &enemies[k];
                        if (q->state >= ES_MOVE && q->state != ES_DEAD && cell[((q->y >> FP) >> 4) * MAP_W + ((q->x >> FP) >> 4)] == C_GATE) { q->state = ES_DEAD; q->timer = 18; fx_add(10, q->x, q->y - PX(8)); }
                    }
                    snd_play(S_DOOR); say("THE WALLS OBEY ME.  DESTROY EVERYTHING");
                }
            }
        } else if (room_state[r] == 1) {
            int left = 0;
            for (int i = 0; i < MAX_ENEMIES; i++)
                if (enemies[i].state != ES_FREE && enemies[i].state != ES_DEAD && enemies[i].room == r && (enemies[i].flags & EF_AUTHORED)) left++;
            for (int g = 0; g < MAX_GENS; g++) if (gens[g].on && !gens[g].dead && gens[g].room == r) left++;
            if (!left) {
                room_state[r] = 2;
                if (rm->mandatory) {
                    for (int g = 0; g < fd->ngates; g++)
                        if (fd->gates[g].kind == G_ENCOUNTER && fd->gates[g].need == r) { gate_open[g] = 1; gate_cells(&fd->gates[g], C_FLOOR); }
                    pickup_add(P_SEAL, PX(rm->rx * 16 + 8), PX(rm->ry * 16 + 8), 0);
                    pressure -= 80; snd_play(S_DOOR); say("THE WAY OPENS. TAKE THE SEAL FRAGMENT");
                }
                if (rm->reward) pickup_add(rm->reward - 1, PX(rm->rx * 16 + 8 + (rm->mandatory ? 20 : 0)), PX(rm->ry * 16 + 8), 0);
            }
        }
    }
    for (int g = 0; g < fd->ngates; g++) {
        const Gate *gt = &fd->gates[g];
        if (gate_open[g] || (gt->kind != G_KEY && gt->kind != G_SEAL) || !near_gate(gt, 14)) continue;
        if (gt->kind == G_KEY) {
            if (pl.keys > 0) { pl.keys--; gate_open[g] = 1; gate_cells(gt, C_FLOOR); snd_play(S_DOOR); say("UNLOCKED"); }
            else if (hint_cd == 0) { say("LOCKED. FIND A KEY"); hint_cd = SEC(4); }
        } else if (pl.seals >= gt->need) { gate_open[g] = 1; gate_cells(gt, C_FLOOR); snd_play(S_DOOR); say("THE SEAL BREAKS. GO ON"); }
        else if (hint_cd == 0) { say(gt->need > 1 ? "SEALED. FIND TWO SEAL FRAGMENTS" : "SEALED. FIND THE SEAL FRAGMENT"); hint_cd = SEC(4); }
    }
    if (hint_cd > 0) hint_cd--;
}

static void director_tick(void) {                                                // p.6
    if (fd->boss) return;
    int hostile = 0, safe = cell[((pl.y >> FP) >> 4) * MAP_W + ((pl.x >> FP) >> 4)] == C_SAFE;
    for (int i = 0; i < MAX_ENEMIES; i++)
        if (enemies[i].state >= ES_MOVE && enemies[i].state != ES_DEAD && dist_px(pl.x, pl.y, enemies[i].x, enemies[i].y) < 150) { hostile = 1; break; }
    if (hostile) since_contact = 0; else since_contact++;
    if (play_ticks % 6 == 0 && !safe) {
        if (hostile) pressure += 1 * 5 / 10 + ((play_ticks / 6) & 1);                            // +0.5 a second
        else if (since_contact > SEC(4)) pressure -= 1;                                           // -0.8 a second, near enough
    }
    if (++still_t >= SEC(10)) {                                                                   // +8 for camping
        if (dist_px(pl.x, pl.y, still_x, still_y) < 20 && still_cd == 0 && !safe) { pressure += 80; still_cd = SEC(12); }
        still_t = 0; still_x = pl.x; still_y = pl.y;
    }
    if (dist_px(pl.x, pl.y, still_x, still_y) >= 20) { still_t = 0; still_x = pl.x; still_y = pl.y; }
    if (still_cd > 0) still_cd--;
    if (pressure < 0) pressure = 0;
    if (pressure > 1000) pressure = 1000;
    // bands with hysteresis: cross by 5 points for 3 s
    int want = pressure >= 750 ? 3 : pressure >= 500 ? 2 : pressure >= 250 ? 1 : 0;
    static const s16 edge[4] = {0, 250, 500, 750};
    if (want > band && pressure >= edge[band + 1] + 50) { if (++band_t >= SEC(3)) { band++; band_t = 0; if (band == 3) { say("I CAN HEAR YOUR HEART"); } } }
    else if (want < band && pressure <= edge[band] - 50) { if (++band_t >= SEC(3)) { band--; band_t = 0; } }
    else band_t = 0;
    static const s16 bpm[4] = {54, 72, 96, 120};
    snd_heart(bpm[band]); music_band = band;
    // reinforcements from the finite budget, at sockets, with a 0.75 s warning
    for (int w = 0; w < 4; w++) if (warn_sock[w].on && --warn_sock[w].t <= 0) {
        warn_sock[w].on = 0;
        for (int n = 0; n < warn_sock[w].n; n++)
            enemy_spawn(warn_sock[w].type, warn_sock[w].x + PX(n * 10 - 5), warn_sock[w].y + PX(n & 1 ? 6 : 0), EF_DIRECTOR | ((band == 3 && !elite_used && n == 0) ? EF_ELITE : 0), 255);
        if (band == 3) elite_used = 1;
        snd_play(S_SPAWN);
    }
    static const s16 gap[4] = {0, SEC(20), SEC(12), SEC(8)};
    if (band == 0 || safe || budget_left <= 0) { reinf_t = 0; return; }
    if (++reinf_t < gap[band]) return;
    reinf_t = 0;
    int live = 0; for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) live++;
    if (live > 24) return;
    int best = -1, tries = 0;
    for (int i = rnd() % fd->nents; tries < fd->nents; i = (i + 1) % fd->nents, tries++) {
        const Ent *e = &fd->ents[i];
        if (e->kind != K_SOCKET) continue;
        if (flow[e->ty * MAP_W + e->tx] == 255 || cell[e->ty * MAP_W + e->tx] != C_FLOOR) continue;   // not behind a closed door
        int d = dist_px(pl.x, pl.y, PX(e->tx * 16 + 8), PX(e->ty * 16 + 8));
        if (d < 48 || d > 220) continue;
        best = i; break;
    }
    if (best < 0) return;
    int npool = 0; while (npool < 4 && fd->pool[npool]) npool++;
    if (!npool) return;
    int type = fd->pool[rnd() % npool], cost = enemy_defs[type].cost, n = cost >= 3 ? 1 : cost == 2 ? 2 : 3;
    while (n * cost > budget_left && n > 0) n--;
    if (!n) { budget_left = 0; return; }
    budget_left -= n * cost;
    for (int w = 0; w < 4; w++) if (!warn_sock[w].on) {
        warn_sock[w].on = 1; warn_sock[w].type = type; warn_sock[w].n = n; warn_sock[w].t = SEC(0.75);
        warn_sock[w].x = PX(fd->ents[best].tx * 16 + 8); warn_sock[w].y = PX(fd->ents[best].ty * 16 + 8);
        fx_add(12, warn_sock[w].x, warn_sock[w].y);
        break;
    }
}

// --------------------------------------------------------------------------------------------------- tick
void play_tick(u16 p1, u16 p2, u16 edge) {
    play_ticks++;
    player_tick(p1, p2, edge);
    int tx = (pl.x >> FP) >> 4, ty = (pl.y >> FP) >> 4;
    if (flow_cd > 0) flow_cd--;
    if ((tx != flow_tx || ty != flow_ty) && flow_cd == 0) { map_flow(tx, ty); flow_tx = tx; flow_ty = ty; flow_cd = 10; }   // at most 6 Hz
    for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) enemy_tick(&enemies[i]);
    if (play_ticks & 1) separate();
    if (boss_alive) boss_tick();
    shots_tick();
    eshots_tick();
    gens_tick();
    zones_tick();
    for (int c = 0; c < MAX_CORPSES; c++) if (corpses[c].on && --corpses[c].t <= 0) corpses[c].on = 0;
    for (int c = 0; c < 3; c++) if (clouds[c].on) {                              // venom: 0.5 damage every 0.5 s
        if (--clouds[c].t <= 0) { clouds[c].on = 0; continue; }
        if (clouds[c].t % 30 == 0)
            for (int i = 0; i < MAX_ENEMIES; i++)
                if (enemies[i].state >= ES_MOVE && enemies[i].state != ES_DEAD && dist_px(clouds[c].x, clouds[c].y, enemies[i].x, enemies[i].y - PX(8)) < clouds[c].r) damage_enemy(&enemies[i], 1);
        if (clouds[c].t % 12 == 0) fx_add(5, clouds[c].x + PX((int)(rnd() % 17) - 8), clouds[c].y + PX((int)(rnd() % 13) - 6));
    }
    rooms_tick();
    director_tick();
    if (pulse_ring.t > 0) pulse_ring.t--;
    for (int i = 0; i < MAX_FX; i++) if (fxs[i].on && ++fxs[i].t >= fxs[i].nframes * fxs[i].len) fxs[i].on = 0;
    if (caption_t > 0) caption_t--;
    // camera: dead zone +-16 x, +-12 y, clamped to the map (p.3)
    int px = pl.x >> FP, py = (pl.y >> FP) - 12;
    if (px - cam_x < 160 - 16) cam_x = px - 144; else if (px - cam_x > 160 + 16) cam_x = px - 176;
    if (py - cam_y < 104 - 12) cam_y = py - 92; else if (py - cam_y > 104 + 12) cam_y = py - 116;
    if (cam_x < 0) cam_x = 0;
    if (cam_y < 0) cam_y = 0;
    if (cam_x > map_w * 16 - 320) cam_x = map_w * 16 - 320;
    if (cam_y > map_h * 16 - 208) cam_y = map_h * 16 - 208;
}

// --------------------------------------------------------------------------------------------------- draw
#ifdef NATIVE
typedef struct { s16 y, x; u16 f; u8 flip, trans; u32 tint; u8 fx, fy; } Draw;       // fx, fy: the fraction it was added with
#else
typedef struct { s16 y, x; u16 f; u8 flip, trans; u32 tint; } Draw;
#endif
#define MAX_DRAW 320
static Draw dlist[MAX_DRAW];
static u16 dorder[MAX_DRAW];
static int ndraw;

void draw_add(int y, int f, int x, int flip, int trans, u32 tint) {
    if (ndraw >= MAX_DRAW) return;
    Draw *d = &dlist[ndraw++]; d->y = y; d->x = x; d->f = f; d->flip = flip; d->trans = trans; d->tint = tint;
#ifdef NATIVE
    d->fx = gfx_fine_x; d->fy = gfx_fine_y;
#endif
}

static int enemy_frame(const Enemy *e, int *flip) {
    const EnemyDef *d = &enemy_defs[e->type];
    int row, col;
    if (e->type == E12_EEL) {                                                   // its sheet: rows swimming east, south, north
        row = e->dir == 0 ? 1 : e->dir == 4 ? 2 : 0; *flip = e->dir == 2;
        col = e->state == ES_DEAD ? 7 : e->state == ES_TELL ? 4 + ((e->anim / 4) & 1) : e->hit ? 6 : (e->anim / 6) & 3;
        return d->frame + row * 8 + col;
    }
    if (e->type == E17_SENTINEL) {                                              // one row: shut 2, opening 2, open 2, hit, dead
        *flip = 0;
        col = e->state == ES_DEAD ? 7 : e->hit ? 6 : e->state == ES_ATTACK ? 4 + ((e->anim / 6) & 1) : e->state == ES_TELL ? (e->timer > SEC(0.55) ? 2 : e->timer > SEC(0.4) ? 3 : 4 + ((e->anim / 6) & 1)) : (e->anim / 24) & 1;
        return d->frame + col;
    }
    if (d->rows == 5) { row = e->dir <= 4 ? e->dir : 8 - e->dir; *flip = e->dir > 4; }
    else { static const u8 r3[8] = {0, 1, 1, 1, 2, 1, 1, 1}; row = r3[e->dir]; *flip = e->dir > 4; }
    switch (e->state) {
    case ES_TELL: col = 4; if ((e->type == E02_ARCHER && e->timer < 14) || (e->type == E06_PRIEST && e->timer < 28) || (e->type == E07_SPORE && e->timer < 16) || (e->type == E11_SIREN && e->timer < 30) || (e->type == E15_WITCH && e->timer < 12)) col = 5; break;
    case ES_ATTACK: col = 5; break;
    case ES_RECOVER: col = e->type == E21_BREAKER ? 6 : e->type == E19_SERAPH ? 5 : (e->type == E16_CRAWLER || e->type == E20_HOUND) ? 0 : (e->type == E13_IMP || e->type == E14_GOLEM || e->type == E15_WITCH) ? 5 : e->type == E03_REVENANT ? 6 : e->type == E02_ARCHER ? 6 : e->type == E05_WRAITH ? 4 : e->type == E08_SPITTER ? 5 : e->type == E09_STALKER ? (e->timer > 48 ? 5 : 6) : 0; break;
    case ES_DEAD: col = 7; break;
    default: col = (e->anim * d->fps / 60) & 3; break;
    }
    return d->frame + row * 8 + col;
}

static void hud_draw(void);
#define WALK_PX 1621                 // 8.8 px of ground to one walk picture: 38 px to the cycle of six

// The camera the drawing uses. On the console it is the game's own, in whole pixels. The native build runs the same
// rule (dead zone, then clamp, as in play_tick) on the Warden's position with its fraction, so the floor scrolls as
// finely as he walks; it stays within a pixel of the game's camera and snaps to it after a jump (a new floor).
#ifdef NATIVE
static void view_update(void) {
    static s32 fx, fy;
    s32 py = pl.y - PX(12);
    if (pl.x - fx < PX(144)) fx = pl.x - PX(144); else if (pl.x - fx > PX(176)) fx = pl.x - PX(176);
    if (py - fy < PX(92)) fy = py - PX(92); else if (py - fy > PX(116)) fy = py - PX(116);
    if (fx < 0) fx = 0;
    if (fy < 0) fy = 0;
    if (fx > PX(map_w * 16 - 320)) fx = PX(map_w * 16 - 320);
    if (fy > PX(map_h * 16 - 208)) fy = PX(map_h * 16 - 208);
    if (iabs((fx >> FP) - cam_x) > 1) fx = PX(cam_x);
    if (iabs((fy >> FP) - cam_y) > 1) fy = PX(cam_y);
    view_x = fx >> FP; view_y = fy >> FP; VIEW(fx, fy);
}
#else
static void view_update(void) { view_x = cam_x; view_y = cam_y; }
#endif

void play_draw(void) {
    view_update();
    int cx = view_x, cy = view_y - HUD_H;
    gfx_clip(0, HUD_H, 320, VIEW_H);
    FINE0();
    map_draw(view_x, view_y);
    for (int k = 0; k < 4; k++) if (switches[k].on)                             // tide plates lie on the floor, under everything
        gfx_frame(F_SW_0_0 + (switches[k].state == 0 ? (play_ticks / 20) & 1 : switches[k].state == 1 ? 2 : 3), switches[k].tx * 16 + 8 - cx, switches[k].ty * 16 + 8 - cy, 0, 0, TINT);
    ndraw = 0;
    // zones: the warning ring lies on the floor under everything; what rises in them is sorted with the figures
    for (int i = 0; i < MAX_ZONES; i++) {
        Zone *z = &zones[i];
        if (!z->on) continue;
        int zx = (z->x >> FP) - cx, zy = (z->y >> FP) - cy;
        FINE(z->x, z->y);
        if (z->warn > 0) gfx_frame_scaled(F_FY_4_0 + ((z->warn / 3) & 7), zx, zy, z->r, 11, 2, (z->warn & 4) ? 0x4060FF : 0x203080);
        else if (z->spr) { int k = (z->life0 - z->live) * 6 / (z->life0 > 0 ? z->life0 : 1); draw_add(zy + 4, z->spr + (k > 5 ? 5 : k), zx, 0, 0, TINT); }
    }
    FINE0();
    // generators
    for (int g = 0; g < MAX_GENS; g++) {
        Gen *q = &gens[g];
        if (!q->on) continue;
        int f;
        if (q->type >= 2) { int base = q->type == 7 ? F_G07_0_0 : q->type == 6 ? F_G06_0_0 : q->type == 5 ? F_G05_0_0 : q->type == 4 ? F_G04_0_0 : q->type == 3 ? F_G03_0_0 : F_G02_0_0; f = q->dead ? base + 8 + (q->anim / 4 < 5 ? q->anim / 4 : 5) : base + (q->warn ? 4 + ((q->anim / 4) & 3) : (q->anim / 12) & 3); }
        else if (q->dead) f = F_G01_1_0 + (q->anim / 4 < 7 ? q->anim / 4 : 7);
        else f = F_G01_0_0 + (q->warn ? 4 + ((q->anim / 4) & 3) : (q->anim / 12) & 3);
        if (q->dead && q->anim > SEC(0.9) && (q->anim & 4)) continue;             // the wreck blinks before it goes
        draw_add((q->y >> FP) - cy, f, (q->x >> FP) - cx, 0, 0, q->hit ? 0xFFFFFF : TINT);
    }
    // pickups
    for (int i = 0; i < MAX_PICKUPS; i++) {
        Pickup *p = &pickups[i];
        if (!p->on) continue;
        if (p->life > 0 && p->life < SEC(3) && (p->life & 4)) continue;          // last 3 s flash
        int f = F_PK_0_0 + p->type, bob = ((play_ticks + i * 9) / 8) & 3; bob = bob == 3 ? 1 : bob;
        if (p->type >= P_RUNE_EMBER && p->type <= P_RUNE_LIGHT) f = F_PK_1_0 + (p->type - P_RUNE_EMBER) + (((play_ticks / 20) & 1) ? 8 : 0);
        if (p->type == P_STONE) f = F_PK_1_0 + 6;
        draw_add((p->y >> FP) - cy, f, (p->x >> FP) - cx, 0, 0, TINT);
        dlist[ndraw - 1].y += 0; dlist[ndraw - 1].x += 0; (void)bob;
    }
    for (int c = 0; c < MAX_CORPSES; c++) if (corpses[c].on && !(corpses[c].t < SEC(2) && (corpses[c].t & 4)))
        draw_add((corpses[c].y >> FP) - cy - 6, F_G02_1_0 + (corpses[c].claimed ? 7 : 6), (corpses[c].x >> FP) - cx, 0, 0, TINT);
    // enemies
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &enemies[i];
        if (e->state == ES_FREE || (e->state == ES_SPAWN && (e->timer & 4))) continue;                   // rising: it blinks
        FINE(e->x, e->y);
        if (e->type == E09_STALKER && untouchable(e) && !(e->state == ES_TELL && e->timer > SEC(1.0) - 8)) {     // a mound of moving earth
            draw_add((e->y >> FP) - cy, F_RT_0_6 + ((e->anim / 6) & 1), (e->x >> FP) - cx, 0, 0, TINT); continue;
        }
        int flip, f = enemy_frame(e, &flip);
        u32 tint = e->hit ? 0xFFFFFF : e->frozen ? 0xFFC080 : e->slow ? 0xD0A080 : (e->flags & EF_ELITE) ? 0x6060FF : TINT;
        if (e->state == ES_TELL && (e->timer & 2)) tint = 0x80C0FF;              // tells flash warm
        draw_add((e->y >> FP) - cy, f, (e->x >> FP) - cx, flip, e->type == E05_WRAITH && e->state == ES_MOVE ? 1 : 0, tint);   // see-through while it drifts
    }
    // the Warden
    if (!(pl.inv > 0 && !pl.dead && (pl.inv & 2))) {
        int f, flip = pl.dir > 4, row = pl.dir <= 4 ? pl.dir : 8 - pl.dir;
        if (pl.dead) { int k = pl.dead_t / 8; f = F_HERO_A_2_0 + (k > 7 ? 7 : k); flip = 0; }
        else if (pl.kt > 0) { static const u8 hr[5] = {5, 5, 6, 6, 7}; f = F_HERO_A_1_0 + hr[row]; }
        else if (pl.cast > 0 && !pl.moving) f = F_HERO_A_1_0 + row;
        else {
            // (u16): the counter is 16 bits and never reset, so 9 min 6 s into a game it turns negative and the
            // remainder with it, which picked pictures before the walk row, and before the whole table when he
            // walked up. Found 20 Dec 2026 when the native build refused to draw picture -3.
            // Play test, 20 Dec 2026, once movement was smooth: the walk did not look right.
            // His legs turned over on a clock, six pictures in 0.6 s, while he covered 56 px in that time,
            // more than twice his own height a stride, so he slid. The pictures now follow the ground he covers:
            // six pictures every 38 px, which is 0.4 s at full speed and slower in water. Pushing against a wall
            // he marks time slowly. Drawing only: walk_d is not part of the game's state.
            static s32 wx0, wy0; static u32 walk_d;
            s32 ax = iabs(pl.x - wx0), ay = iabs(pl.y - wy0); wx0 = pl.x; wy0 = pl.y;
            s32 step = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8;               // near enough the length of the step
            if (step > PX(8)) step = 0;                                           // a new floor, not a stride
            if (pl.moving) walk_d = (walk_d + (step > 100 ? step : 100)) % (WALK_PX * 6);
            int col = pl.moving ? 2 + walk_d / WALK_PX : ((u16)pl.anim / 30) & 1;
            f = row == 4 ? F_HERO_A_0_0 + col : F_HERO_W_0_0 + row * 8 + col;
        }
        FINE(pl.x, pl.y);
        draw_add((pl.y >> FP) - cy, f, (pl.x >> FP) - cx, flip, 0, pl.flash ? 0xFFFFFF : TINT);
    }
    // Ash
    if (pl.has_stone && !pl.dead) {
        int f = F_HERO_A_3_0 + ((play_ticks / 5) & 7);
        FINE(pl.sx, pl.sy);
        draw_add((pl.sy >> FP) - cy + 1, f, (pl.sx >> FP) - cx, 0, 0, pl.block_cd > 60 ? 0xFFFFFF : TINT);
        dlist[ndraw - 1].y += 0;
    }
    FINE0();
    if (boss_alive || fd->boss) boss_draw_list();
    FINE0();
    // sort by feet (p.7): insertion sort on indices
    for (int i = 0; i < ndraw; i++) {
        int j = i; u16 k = i;
        while (j > 0 && dlist[dorder[j - 1]].y > dlist[k].y) { dorder[j] = dorder[j - 1]; j--; }
        dorder[j] = k;
    }
    for (int i = 0; i < ndraw; i++) {
        Draw *d = &dlist[dorder[i]];
        int lift = 0;
        if (d->f >= F_HERO_A_3_0 && d->f < F_HERO_A_3_0 + 8) lift = 12 + (((play_ticks / 10) & 3) == 1 ? 1 : 0);   // Ash floats
#ifdef NATIVE
        gfx_fine_x = d->fx; gfx_fine_y = d->fy;
#endif
        gfx_frame(d->f, d->x, d->y - lift, d->flip, d->trans, d->tint);
    }
    FINE0();
    // glowing things on top: shots, enemy shots, effects, the pulse ring
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *s = &shots[i];
        if (!s->on) continue;
        static const u8 col[8] = {2, 3, 0, 1, 2, 1, 0, 1};       // sheet has right, down-right, down, down-left
        static const u8 fl[8] =  {0, 0, 1, 3, 2, 2, 0, 0};       // bit 0 mirror, bit 1 upside down
        int k = s->kind == 7 ? 0 : s->kind;
        FINE(s->x, s->y);
        gfx_frame(F_FX_0_0 + k * 8 + col[s->dir], (s->x >> FP) - cx, (s->y >> FP) - cy, fl[s->dir], 2, TINT);
    }
    for (int i = 0; i < MAX_ESHOTS; i++) {
        EShot *s = &eshots[i];
        if (!s->on) continue;
        FINE(s->x, s->y);
        if (s->kind == 5) { gfx_frame(F_HB_0_0 + ((play_ticks / 5) & 1), (s->x >> FP) - cx, (s->y >> FP) - cy, 0, 0, TINT); continue; }   // a heart bolt
        if (s->kind == 3 || s->kind == 4) {                                     // a fireball or a tooth: drawn flying right and flying down, mirrored for the rest
            int down = iabs(s->vy) > iabs(s->vx), n = s->kind == 3 ? (play_ticks / 4) & 3 : (play_ticks / 5) & 1;
            int f = s->kind == 3 ? (down ? F_FD_0_0 : F_FB_0_0) : (down ? F_TV_0_0 : F_TS_0_0);
            gfx_frame(f + n, (s->x >> FP) - cx, (s->y >> FP) - cy, down ? (s->vy < 0 ? 2 : 0) : (s->vx < 0 ? 1 : 0), 0, TINT); continue;
        }
        if (s->kind == 2) { gfx_frame(F_WF_1_0 + ((play_ticks / 4) & 3), (s->x >> FP) - cx, (s->y >> FP) - cy, 0, 0, TINT); continue; }   // a water bolt
        static const u8 col[8] = {2, 3, 0, 1, 2, 1, 0, 1};
        static const u8 fl[8] =  {0, 0, 1, 3, 2, 2, 0, 0};
        gfx_frame(F_FY_0_0 + (s->kind ? 4 : 0) + col[s->dir], (s->x >> FP) - cx, (s->y >> FP) - cy, fl[s->dir], 2, TINT);
    }
    for (int i = 0; i < 6; i++) if (lobs[i].on) {                               // lobbed spores fly in an arc
        int u = lobs[i].t * 256 / lobs[i].len; s32 wx = lobs[i].x0 + ((lobs[i].x1 - lobs[i].x0) >> 8) * u, wy = lobs[i].y0 + ((lobs[i].y1 - lobs[i].y0) >> 8) * u; int lx = wx >> FP, ly = wy >> FP;
        FINE(wx, wy);
        gfx_frame(F_FX_5_0 + 2, lx - cx, ly - cy - (u * (256 - u) * 44 >> 14), 0, 2, TINT);
    }
    for (int i = 0; i < MAX_FX; i++) {
        Fx *f = &fxs[i];
        if (!f->on) continue;
        int fr = f->frame + f->t / f->len;
        FINE(f->x, f->y);
        if (f->scale > 1) gfx_frame_scaled(fr, (f->x >> FP) - cx, (f->y >> FP) - cy, f->scale, 1, f->mode, TINT);
        else gfx_frame(fr, (f->x >> FP) - cx, (f->y >> FP) - cy, 0, f->mode, TINT);
    }
    FINE0();
    if (pulse_ring.t > 0) {
        int k = 7 - pulse_ring.t / 2; if (k < 0) k = 0;
        FINE(pulse_ring.x, pulse_ring.y);
        gfx_frame_scaled(F_FX_7_0 + k, (pulse_ring.x >> FP) - cx, (pulse_ring.y >> FP) - cy - 8, 9, 2, 2, TINT);
    }
    FINE0(); VIEW(0, 0);
    gfx_clip(0, 0, 320, 240);
    hud_draw();
    if (caption_t > 0) {
        int n = 0; while (caption[n]) n++;
        int x = 160 - n * 7 / 2;
        gfx_rect(x - 4, 214, n * 7 + 8, 14, 0x000000, 1);
        gfx_text(x, 217, caption, caption_t < 12 ? 0x404040 : 0x80C0FF);
    }
}

// HUD, 320 x 32 (p.15): HP bar and number, score, world and floor; element and tier, Ash, pulse, keys and seals, pressure.
static void hud_draw(void) {
    gfx_rect(0, 0, 320, HUD_H, 0x100808, 0);
    gfx_rect(0, HUD_H - 1, 320, 1, 0x305070, 0);
    gfx_text(4, 4, "HP", 0x808080);
    gfx_rect(20, 4, 62, 8, 0x202020, 0);
    int w = pl.hp * 60 / 100;
    u32 hc = pl.hp <= 25 ? ((play_ticks & 16) ? 0x2020FF : 0x101080) : 0x30C040;
    if (w > 0) gfx_rect(21, 5, w, 6, hc, 0);
    gfx_num(86, 4, pl.hp, 3, 0x808080);
    gfx_num(124, 4, pl.score, 8, 0x80C0FF);
    if (pl.chain >= 5) { gfx_text(186, 4, "X", 0x4080FF); gfx_num(193, 4, pl.chain >= 20 ? 4 : pl.chain >= 10 ? 3 : 2, 1, 0x4080FF); }
    { int n = 0; while (fd->name[n]) n++; gfx_text(n > 10 ? 316 - n * 7 : 240, 4, fd->name, 0x808080); }   // twelve letters ran off the right edge
    // second row
    if (pl.has_stone) {
        if (pl.element) gfx_frame(F_PK_1_0 + pl.element - 1, 12, 23, 0, 0, TINT); else gfx_frame(F_PK_1_0 + 6, 12, 23, 0, 0, TINT);
        for (int i = 0; i < 3; i++) gfx_rect(24 + i * 7, 20, 5, 5, i < pl.tier ? 0x40C0FF : 0x303030, 0);
        gfx_text(76, 19, pl.stone_state == 0 ? "ASH WITH YOU" : pl.stone_state == 1 ? "ASH SENT OUT" : "ASH RETURNS", pl.stone_state == 1 ? 0x40C0FF : 0x707070);
    } else gfx_text(4, 19, "FIND THE SOULSTONE", 0x505050);
    for (int i = 0; i < 3; i++) gfx_rect(170 + i * 9, 19, 7, 7, i < pl.pulse ? 0xFFC060 : 0x303030, 0);
    gfx_frame(F_PK_0_0 + P_KEY, 208, 23, 0, 0, pl.keys ? TINT : 0x303030); gfx_num(216, 19, pl.keys, 1, 0x808080);
    gfx_frame(F_PK_0_0 + P_SEAL, 232, 23, 0, 0, pl.seals ? TINT : 0x303030); gfx_num(240, 19, pl.seals, 1, 0x808080);
    // pressure: a heart that beats faster and a four-step bar (shape and colour, p.15)
    int beat = band == 0 ? 67 : band == 1 ? 50 : band == 2 ? 37 : 30;
    int big = (play_ticks % beat) < 6;
    gfx_frame_scaled(F_PK_3_0 + 7, 262, 23, big ? 5 : 4, 4, 0, TINT);
    for (int i = 0; i < 4; i++) gfx_rect(274 + i * 10, 19 + (3 - i), 8, 4 + i, i <= band ? (i == 3 ? 0x2020FF : i == 2 ? 0x2080FF : i == 1 ? 0x20C0E0 : 0x30A040) : 0x282828, 0);
}
