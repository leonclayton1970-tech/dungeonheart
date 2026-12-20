// The bosses. B01 Gatewarden (LLD p.13): 70 HP, 5,000 points. Phase 1: walks at 35 px/s, raises the axe for 0.7 s, slams a
// 40 px cone; the shield stops fire from the front until the 1.2 s recovery. Phase 2 (half health): the shield
// breaks, he alternates slams and four ground waves along the straight lines (the diagonals are safe), 0.8 s
// tells, and calls two Bone Runners once. Contact 16. Slam 20 and wave 14 are my figures; the design gives none.
#include "game.h"

int boss_alive, boss_hp2, boss_hp2_max;
s32 boss_x, boss_y;
int boss_state;
int boss_hits[3];                    // slam, wave, contact: counted for the harness
enum { BS_NONE, BS_INTRO, BS_WALK, BS_TELL_SLAM, BS_SLAM, BS_RECOVER, BS_BREAK, BS_TELL_WAVE, BS_WAVE, BS_DEAD };
static struct { s32 x, y; int state, t, face, phase, hit, next_wave, anim, called, stun; } b;
static struct { u8 on, dir; s32 x, y; s16 t; } waves[4];
extern int difficulty, music_band;
static const s16 fvx[4] = {0, -256, 0, 256}, fvy[4] = {256, 0, -256, 0};        // south, west, north, east

static int face_to(int dx, int dy) {
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    return ax > ay ? (dx < 0 ? 1 : 3) : (dy < 0 ? 2 : 0);
}
static int pdist(void) { int dx = (pl.x - b.x) >> FP, dy = (pl.y - b.y) >> FP; return isqrt(dx * dx + dy * dy); }

static int bn;                       // which boss this floor holds
static void king_start(void);
static void queen_start(void);
static void lev_start(void);
static void tyrant_start(void);
static void maw_start(void);
static void heart_start(void);
void boss_start(int n) {
    memset(&b, 0, sizeof b); memset(waves, 0, sizeof waves); memset(boss_hits, 0, sizeof boss_hits);
    bn = n;
    if (n == 2) { king_start(); return; }
    if (n == 3) { queen_start(); return; }
    if (n == 4) { lev_start(); return; }
    if (n == 5) { tyrant_start(); return; }
    if (n == 6) { maw_start(); return; }
    if (n == 7) { heart_start(); return; }
    b.x = PX(160); b.y = PX(6 * 16); b.state = BS_INTRO; b.t = SEC(1.5); b.phase = 1;
    boss_hp2_max = 360; boss_hp2 = boss_hp2_max; boss_alive = 1;      // 180 HP: at the design's 70 he fell in under 10 s
    say("GATEWARDEN. STRIKE WHEN HIS GUARD DROPS");
}

static int gw_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) {
    if (!boss_alive || b.state == BS_DEAD) return 0;
    int dx = (x - b.x) >> FP, dy = ((y - b.y) >> FP) + 26;
    if (dx * dx + dy * dy > (22 + r) * (22 + r)) return 0;
    if (b.state == BS_INTRO || b.state == BS_BREAK) return 1;
    if (b.phase == 1 && b.state != BS_RECOVER && (vx || vy)) {
        int dot = vx * fvx[b.face] + vy * fvy[b.face];                          // negative when the shot meets his front
        int sp = isqrt(vx * vx + vy * vy) * 256;
        if (dot < 0 && -dot * 2 > sp) { fx_add(10, x, y); snd_play(S_HIT2); return 1; }
    }
    boss_hp2 -= dmg2; b.hit = 5; snd_play(S_HIT);
    if (b.phase == 1 && boss_hp2 <= boss_hp2_max / 2) {                         // once, cannot be skipped
        boss_hp2 = boss_hp2_max / 2; b.phase = 2; b.state = BS_BREAK; b.t = SEC(1.6);
        for (int i = 0; i < MAX_ESHOTS; i++) eshots[i].on = 0;
        fx_add(9, b.x, b.y - PX(26)); snd_play(S_BOSSPHASE);
        say("HIS SHIELD BREAKS. STAND ON THE DIAGONALS");
    } else if (boss_hp2 <= 0) {
        boss_hp2 = 0; b.state = BS_DEAD; b.t = 0; pl.score += 5000;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) { enemies[i].state = ES_DEAD; enemies[i].timer = 18; }
        snd_play(S_BOSSDIE); say("YOU HAVE WON THIS DAY");
    }
    return 1;
}

static void gw_tick(void) {
    if (b.hit) b.hit--;
    b.anim++; boss_x = b.x; boss_y = b.y; boss_state = b.state;
    snd_heart(b.phase == 1 ? 96 : 120); music_band = b.phase == 1 ? 1 : 2;
    int dx = (pl.x - b.x) >> FP, dy = (pl.y - b.y) >> FP, d = pdist();
    for (int i = 0; i < 4; i++) if (waves[i].on) {                              // ground waves, 120 px/s
        waves[i].x += fvx[waves[i].dir] * 2; waves[i].y += fvy[waves[i].dir] * 2;
        if (map_solid_px(waves[i].x, waves[i].y) || --waves[i].t <= 0) { waves[i].on = 0; continue; }
        if ((waves[i].t & 3) == 0) fx_add(1, waves[i].x, waves[i].y);
        int wx = (pl.x - waves[i].x) >> FP, wy = (pl.y - waves[i].y) >> FP;
        if (wx > -11 && wx < 11 && wy > -11 && wy < 11 && pl.inv == 0) { hurt_player(14, waves[i].x, waves[i].y); boss_hits[1]++; }
    }
    switch (b.state) {
    case BS_INTRO: if (--b.t <= 0) { b.state = BS_WALK; b.t = SEC(3); } break;
    case BS_WALK: {
        b.face = face_to(dx, dy);
        int dd = d < 1 ? 1 : d, sp = PER_S(35);
        if (difficulty == 0) sp = sp * 9 / 10; else if (difficulty == 2) sp = sp * 11 / 10;
        if (b.stun > 0) b.stun--;                                               // he pauses after landing a blow
        else map_move(&b.x, &b.y, dx * sp / dd, dy * sp / dd, 12);
        b.t--;
        if (b.phase == 2 && b.t <= SEC(1.5) && b.next_wave) { b.state = BS_TELL_WAVE; b.t = SEC(0.8); snd_play(S_BOSSTELL); }
        else if (d < 38 || b.t <= 0) { b.state = BS_TELL_SLAM; b.t = b.phase == 1 ? SEC(0.7) : SEC(0.8); snd_play(S_BOSSTELL); }
        break; }
    case BS_TELL_SLAM:
        if (--b.t <= 0) {
            b.state = BS_SLAM; b.t = 10;
            int along = (dx * fvx[b.face] + dy * fvy[b.face]) >> 8;             // cone: 40 px reach, about 90 degrees wide
            if (d < 46 && along * 10 > d * 6 && pl.inv == 0) { hurt_player(20, b.x, b.y); boss_hits[0]++; }
            fx_add(9, b.x + fvx[b.face] * 28, b.y + fvy[b.face] * 28 - PX(4)); snd_play(S_GENBREAK);
        }
        break;
    case BS_SLAM: if (--b.t <= 0) { b.state = BS_RECOVER; b.t = SEC(1.2); b.next_wave = 1; } break;
    case BS_RECOVER: if (--b.t <= 0) { b.state = BS_WALK; b.t = SEC(3); } break;
    case BS_BREAK:
        if (--b.t <= 0) {
            b.state = BS_WALK; b.t = SEC(2.5); b.next_wave = 1;
            if (!b.called) {
                b.called = 1;
                enemy_spawn(E01_RUNNER, PX(2 * 16 + 8), PX(7 * 16), EF_DIRECTOR, 255);
                enemy_spawn(E01_RUNNER, PX(17 * 16 + 8), PX(7 * 16), EF_DIRECTOR, 255);
            }
        }
        break;
    case BS_TELL_WAVE:
        b.face = 0;
        if (--b.t <= 0) {
            b.state = BS_WAVE; b.t = 20;
            for (int i = 0; i < 4; i++) { waves[i].on = 1; waves[i].dir = i; waves[i].x = b.x + fvx[i] * 20; waves[i].y = b.y - PX(6) + fvy[i] * 20; waves[i].t = 150; }
            snd_play(S_GENBREAK);
        }
        break;
    case BS_WAVE: if (--b.t <= 0) { b.state = BS_RECOVER; b.t = SEC(1.0); b.next_wave = 0; } break;
    case BS_DEAD:
        b.t++;
        if (b.t < 90 && b.t % 12 == 0) fx_add(9, b.x + PX((int)(rnd() % 41) - 20), b.y - PX(rnd() % 50));
        if (b.t > SEC(3.5)) { boss_alive = 0; floor_done = 1; }
        return;
    }
    if (d < 18 && b.state != BS_INTRO && b.state != BS_BREAK && pl.inv == 0) { hurt_player(16, b.x, b.y); b.stun = SEC(0.6); boss_hits[2]++; }
}

static void gw_draw(void) {
    if (!boss_alive) return;
    int cx = view_x, cy = view_y - HUD_H, sx = (b.x >> FP) - cx, sy = (b.y >> FP) - cy;
    // tells: shape and colour on the floor
    if (b.state == BS_TELL_SLAM && (b.t & 4)) {
        int w = b.face & 1 ? 44 : 56, h = b.face & 1 ? 56 : 44;
        gfx_rect(sx + (fvx[b.face] * 30 >> 8) - w / 2, sy - 6 + (fvy[b.face] * 30 >> 8) - h / 2, w, h, 0x2040C0, 2);
    }
    if (b.state == BS_TELL_WAVE && (b.t & 4)) {
        gfx_rect(16, sy - 6 - 10, 288, 20, 0x2040C0, 2);
        gfx_rect(sx - 10, HUD_H + 48, 20, 144, 0x2040C0, 2);
    }
    int row = b.face == 3 ? 1 : b.face, flip = b.face == 3, col, f;
    switch (b.state) {
    case BS_TELL_SLAM: col = 4; break;
    case BS_SLAM: col = 5; break;
    case BS_RECOVER: col = 5; break;
    case BS_WALK: col = (b.anim / 10) & 3; break;
    default: col = 0; break;
    }
    f = F_B01_0_0 + row * 6 + col;
    if (b.state == BS_BREAK) { f = F_B01_3_0 + (b.t > SEC(0.8) ? 0 : 1); flip = 0; }
    else if (b.state == BS_TELL_WAVE) { f = F_B01_3_0 + 1; flip = 0; }
    else if (b.state == BS_WAVE) { f = F_B01_3_0 + 2; flip = 0; }
    else if (b.state == BS_DEAD) { f = F_B01_3_0 + 3 + (b.t < 30 ? 0 : b.t < 60 ? 1 : 2); flip = 0; }
    else if (b.phase == 2 && b.state == BS_INTRO) f = F_B01_3_0 + 1;
    u32 tint = b.hit ? 0xFFFFFF : (b.state == BS_RECOVER && (b.anim & 8)) ? 0xA0C0FF : b.phase == 2 ? 0x6868A8 : TINT;    // phase 2 runs hot
    FINE(b.x, b.y); draw_add(sy, f, sx, flip, 0, tint); FINE0();
    // health bar across the top of the arena
    FINE0(); SCREEN(1);
    gfx_rect(60, HUD_H + 4, 200, 6, 0x101010, 0);
    gfx_rect(61, HUD_H + 5, boss_hp2 * 198 / boss_hp2_max, 4, b.phase == 1 ? 0x2060E0 : 0x2020E0, 0);
    gfx_rect(160, HUD_H + 3, 1, 8, 0x808080, 0);
    SCREEN(0);
}

// ------------------------------------------------------------------------------------------------------------
// B02 Ossuary King (LLD p.13): 85 HP, 6,500 points, 96 x 96 cell. He hovers over his throne at the head of the
// room. Phase 1: three skulls circle him; each glows 0.5 s and throws a bolt, and he can only be hurt between
// volleys. Skulls have 3 HP and do not come back in the same phase. Phase 2 (half health): he calls four
// skeletons once, then alternates a bone wall (1 s warning, one 36 px gap) and six bolts thrown outward.
// Mine, the design gives none: bolt damage 10, wall damage 12, contact 14, the bolt he throws himself once his
// skulls are gone, one skull bolt while the wall stands, and his health (see king_start).
enum { KS_INTRO = 20, KS_IDLE, KS_VOLLEY, KS_ENRAGE, KS_TELL_WALL, KS_WALL, KS_TELL_RADIAL, KS_RADIAL, KS_DEAD };
static struct { u8 state; s16 hp2, t; s32 x, y; } skull[3];        // state: 0 gone, 1 circling, 2 glowing, 3 breaking
static struct { int on, t, gap; s32 y; } wall;                      // on: 1 warning, 2 standing
static int k_cycle;
static const s16 sin64[64] = {0, 25, 50, 74, 98, 121, 142, 162, 181, 198, 213, 226, 237, 245, 251, 255, 256, 255, 251, 245, 237, 226, 213, 198, 181, 162, 142, 121, 98, 74, 50, 25, 0, -25, -50, -74, -98, -121, -142, -162, -181, -198, -213, -226, -237, -245, -251, -255, -256, -255, -251, -245, -237, -226, -213, -198, -181, -162, -142, -121, -98, -74, -50, -25};
#define KSIN(a) sin64[(a) & 63]
#define KCOS(a) sin64[((a) + 16) & 63]
#define WALL_X0 16
#define WALL_SEG 36
#define KING_HP2 480                 // 240 HP against the design's 85: at 200 the bot's fights ran 33 to 39 s, under the 45 s floor

static void king_start(void) {
    b.x = PX(160); b.y = PX(96); b.state = KS_INTRO; b.t = SEC(1.5); b.phase = 1;
    for (int i = 0; i < 3; i++) { skull[i].state = 1; skull[i].hp2 = 6; }
    wall.on = 0; k_cycle = 0;
    boss_hp2_max = KING_HP2; boss_hp2 = boss_hp2_max; boss_alive = 1;
    say("OSSUARY KING. STRIKE WHEN HIS SKULLS REST");
}

static int skulls_up(void) { int n = 0; for (int i = 0; i < 3; i++) if (skull[i].state == 1 || skull[i].state == 2) n++; return n; }
static void bolt_at_player(s32 x, s32 y) {
    int dx = (pl.x - x) >> FP, dy = ((pl.y - PX(8)) - y) >> FP, d = isqrt(dx * dx + dy * dy), sp = PER_S(100);
    if (d < 1) d = 1;
    eshot_add(1, x, y, dx * sp / d, dy * sp / d, 10); snd_play(S_VOID);
}

static int king_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) {
    if (!boss_alive || b.state == KS_DEAD) return 0;
    if (wall.on == 2 && (vx || vy)) {                                           // the bone wall stops fire except at its gap
        int wy = (y - wall.y) >> FP;
        if (wy > -7 && wy < 7 && ((x >> FP) - WALL_X0) / WALL_SEG != wall.gap) { fx_add(10, x, y); snd_play(S_HIT2); return 1; }
    }
    for (int i = 0; i < 3; i++) {
        if (skull[i].state != 1 && skull[i].state != 2) continue;
        int dx = (x - skull[i].x) >> FP, dy = (y - skull[i].y) >> FP;
        if (dx * dx + dy * dy > (10 + r) * (10 + r)) continue;
        skull[i].hp2 -= dmg2;
        if (skull[i].hp2 <= 0) { skull[i].state = 3; skull[i].t = 16; fx_add(8, skull[i].x, skull[i].y); snd_play(S_DIE); pl.score += 100; }
        else snd_play(S_HIT);
        if (vx || vy) return 1;
    }
    int dx = (x - b.x) >> FP, dy = ((y - b.y) >> FP) + 34;
    if (dx * dx + dy * dy > (20 + r) * (20 + r)) return 0;
    if (b.state == KS_INTRO || b.state == KS_ENRAGE) return 1;
    if (b.state == KS_VOLLEY && skulls_up()) { if (vx || vy) { fx_add(10, x, y); snd_play(S_HIT2); } return 1; }   // warded during a volley
    boss_hp2 -= dmg2; b.hit = 5; snd_play(S_HIT);
    if (b.phase == 1 && boss_hp2 <= boss_hp2_max / 2) {
        boss_hp2 = boss_hp2_max / 2; b.phase = 2; b.state = KS_ENRAGE; b.t = SEC(1.6);
        for (int i = 0; i < MAX_ESHOTS; i++) eshots[i].on = 0;
        fx_add(9, b.x, b.y - PX(34)); snd_play(S_BOSSPHASE);
        say("HE RAGES. SHOOT THROUGH THE GAP IN THE BONES");
    } else if (boss_hp2 <= 0) {
        boss_hp2 = 0; b.state = KS_DEAD; b.t = 0; pl.score += 6500; wall.on = 0;
        for (int i = 0; i < 3; i++) if (skull[i].state == 1 || skull[i].state == 2) { skull[i].state = 3; skull[i].t = 16; }
        for (int i = 0; i < MAX_ESHOTS; i++) eshots[i].on = 0;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) { enemies[i].state = ES_DEAD; enemies[i].timer = 18; }
        snd_play(S_BOSSDIE); say("THE OSSUARY KING IS DUST");
    }
    return 1;
}

static void king_tick(void) {
    if (b.hit) b.hit--;
    b.anim++; boss_x = b.x; boss_y = b.y; boss_state = b.state;
    snd_heart(b.phase == 1 ? 96 : 120); music_band = b.phase == 1 ? 1 : 2;
    for (int i = 0; i < 3; i++) {                                               // the skulls circle his chest
        int a = b.anim / 3 + i * 21;
        skull[i].x = b.x + KCOS(a) * 54; skull[i].y = b.y - PX(34) + KSIN(a) * 20;
        if (skull[i].state == 3 && --skull[i].t <= 0) skull[i].state = 0;
    }
    if (b.state == KS_DEAD) {
        b.t++;
        if (b.t < 90 && b.t % 12 == 0) fx_add(9, b.x + PX((int)(rnd() % 41) - 20), b.y - PX(rnd() % 60));
        if (b.t > SEC(3.5)) { boss_alive = 0; floor_done = 1; }
        return;
    }
    if (wall.on) {
        wall.t--;
        if (wall.on == 1 && wall.t <= 0) { wall.on = 2; wall.t = SEC(2.6); snd_play(S_GENBREAK); }
        else if (wall.on == 2) {
            int wy = (pl.y - wall.y) >> FP;
            if (wy > -8 && wy < 8 && ((pl.x >> FP) - WALL_X0) / WALL_SEG != wall.gap && pl.inv == 0) { hurt_player(12, pl.x, wall.y); boss_hits[1]++; }
            if (wall.t <= 0) wall.on = 0;
        }
    }
    int rest = difficulty == 0 ? SEC(2.4) : difficulty == 2 ? SEC(1.5) : SEC(2.0);
    switch (b.state) {
    case KS_INTRO: if (--b.t <= 0) { b.state = KS_IDLE; b.t = SEC(1.5); } break;
    case KS_IDLE:
        if (--b.t > 0) break;
        if (b.phase == 1) { b.state = KS_VOLLEY; b.t = 0; }
        else if (k_cycle++ & 1) { b.state = KS_TELL_RADIAL; b.t = SEC(0.6); snd_play(S_BOSSTELL); }
        else {
            b.state = KS_TELL_WALL; b.t = SEC(1.0); snd_play(S_BOSSTELL);
            wall.on = 1; wall.t = SEC(1.0); wall.gap = 1 + rnd() % 6;
            wall.y = pl.y - PX(26);
            if (wall.y < b.y + PX(22)) wall.y = b.y + PX(22);
            if (wall.y > PX(176)) wall.y = PX(176);
        }
        break;
    case KS_VOLLEY:
        if (!skulls_up()) {                                                     // skulls gone: he throws his own
            if (b.t == 0) snd_play(S_BOSSTELL);
            if (b.t == 30) bolt_at_player(b.x, b.y - PX(40));
            if (b.t >= 50) { b.state = KS_IDLE; b.t = rest * 6 / 10; break; }
        } else {
            for (int i = 0; i < 3; i++) {
                if (skull[i].state == 1 && b.t == i * 24) { skull[i].state = 2; snd_play(S_BOSSTELL); }
                else if (skull[i].state == 2 && b.t >= i * 24 + 30) { skull[i].state = 1; bolt_at_player(skull[i].x, skull[i].y); }
            }
            if (b.t >= 2 * 24 + 30 + 16) { b.state = KS_IDLE; b.t = rest; break; }
        }
        b.t++;
        break;
    case KS_ENRAGE:
        if (--b.t <= 0) {
            b.state = KS_IDLE; b.t = SEC(1.5);
            if (!b.called) {                                                    // four skeletons, once
                b.called = 1;
                static const u8 at[4][2] = {{3, 6}, {16, 6}, {3, 10}, {16, 10}};
                for (int i = 0; i < 4; i++) enemy_spawn(E01_RUNNER, PX(at[i][0] * 16 + 8), PX(at[i][1] * 16 + 8), EF_DIRECTOR, 255);
            }
            for (int i = 0; i < 3; i++) { skull[i].state = 1; skull[i].hp2 = 6; }
        }
        break;
    case KS_TELL_WALL: if (--b.t <= 0) { b.state = KS_WALL; b.t = SEC(2.6); } break;
    case KS_WALL:
        for (int i = 0; i < 3; i++) {                                           // one skull keeps him company
            if (skull[i].state == 1 && b.t == SEC(1.8)) { skull[i].state = 2; snd_play(S_BOSSTELL); break; }
            if (skull[i].state == 2 && b.t <= SEC(1.3)) { skull[i].state = 1; bolt_at_player(skull[i].x, skull[i].y); break; }
        }
        if (--b.t <= 0) { b.state = KS_IDLE; b.t = rest / 2; }
        break;
    case KS_TELL_RADIAL:
        if (--b.t <= 0) {
            int a0 = rnd() % 11, sp = PER_S(85);
            for (int k = 0; k < 6; k++) { int a = a0 + k * 32 / 3; eshot_add(1, b.x, b.y - PX(30), KCOS(a) * sp >> 8, KSIN(a) * sp >> 8, 10); }
            b.state = KS_RADIAL; b.t = 20; snd_play(S_VOID);
        }
        break;
    case KS_RADIAL: if (--b.t <= 0) { b.state = KS_IDLE; b.t = rest * 7 / 10; } break;
    }
    int dx = (pl.x - b.x) >> FP, dy = ((pl.y - b.y) >> FP) + 6;
    if (dx * dx + dy * dy < 22 * 22 && b.state != KS_INTRO && b.state != KS_ENRAGE && pl.inv == 0) { hurt_player(14, b.x, b.y); boss_hits[2]++; }
}

static void king_draw(void) {
    if (!boss_alive) return;
    int cx = view_x, cy = view_y - HUD_H, sx = (b.x >> FP) - cx, sy = (b.y >> FP) - cy, wy = (wall.y >> FP) - cy;
    if (wall.on == 1 && (wall.t & 4))                                           // where the bones will rise
        for (int s = 0; s < 8; s++) if (s != wall.gap) gfx_rect(WALL_X0 + s * WALL_SEG - cx + 2, wy - 3, WALL_SEG - 4, 6, 0x2040C0, 2);
    if (wall.on == 2) {
        int age = SEC(2.6) - wall.t, f = age < 4 ? 0 : age < 8 ? 1 : age < 12 ? 2 : wall.t < 6 ? 5 : wall.t < 12 ? 4 : 3;
        for (int s = 0; s < 8; s++) if (s != wall.gap) draw_add(wy + 6, F_BW_0_0 + f, WALL_X0 + s * WALL_SEG + WALL_SEG / 2 - cx, 0, 0, TINT);
    }
    int f, hov = (b.anim / 10) & 3;
    switch (b.state) {
    case KS_VOLLEY: f = F_B02_0_0 + 4; break;
    case KS_ENRAGE: f = F_B02_1_0 + (b.t > SEC(0.8) ? 0 : 1); break;
    case KS_TELL_WALL: f = F_B02_2_0 + 2; break;
    case KS_TELL_RADIAL: f = F_B02_2_0 + 1; break;
    case KS_RADIAL: f = F_B02_2_0; break;
    case KS_DEAD: { int k = b.t / 14; f = k < 3 ? F_B02_2_0 + 3 + k : F_B02_3_0 + (k - 3 > 2 ? 2 : k - 3); break; }
    default: f = b.phase == 1 ? F_B02_0_0 + hov : F_B02_1_0 + 2 + hov; break;
    }
    u32 tint = b.hit ? 0xFFFFFF : (b.state == KS_VOLLEY && skulls_up()) ? 0xC08060 : (b.state == KS_TELL_RADIAL && (b.t & 2)) ? 0x80C0FF : TINT;
    FINE(b.x, b.y); draw_add(sy, f, sx, 0, 0, tint); FINE0();
    for (int i = 0; i < 3; i++) {
        if (!skull[i].state) continue;
        int kf = skull[i].state == 2 ? 4 + ((b.anim / 4) & 1) : skull[i].state == 3 ? (skull[i].t > 8 ? 6 : 7) : (b.anim / 8) & 3;
        FINE(skull[i].x, skull[i].y);
        draw_add((skull[i].y >> FP) - cy + 8, F_SK_0_0 + kf, (skull[i].x >> FP) - cx, 0, 0, skull[i].state == 2 && (b.anim & 2) ? 0x80C0FF : TINT);
    }
    FINE0(); SCREEN(1);
    gfx_rect(60, HUD_H + 4, 200, 6, 0x101010, 0);
    gfx_rect(61, HUD_H + 5, boss_hp2 * 198 / boss_hp2_max, 4, b.phase == 1 ? 0xE04080 : 0x2020E0, 0);
    gfx_rect(160, HUD_H + 3, 1, 8, 0x808080, 0);
    SCREEN(0);
}

// ------------------------------------------------------------------------------------------------------------
// B03 Mycelial Queen (LLD p.13): 100 HP, 8,000 points, rooted in the middle of the room. Phase 1: she marks three
// spore circles (0.9 s), then lashes a lane of roots; her core shows for 2 s after every second attack and only
// then can she be hurt. Phase 2 (half health): four Sporelings once, then root lanes (now both ways through her)
// and three drifting spore clouds; core shows 2.5 s after each cycle. The counter is to circle the room.
// Mine, the design gives none: circle damage 10, root damage 14, cloud damage 8, lane warning 0.8 s.
enum { QS_INTRO = 40, QS_IDLE, QS_CIRCLES, QS_LANE, QS_CLOUDS, QS_EXPOSED, QS_ENRAGE, QS_DEAD };
static int q_step;
#define QUEEN_HP2 200

static void queen_start(void) {
    b.x = PX(160); b.y = PX(142); b.state = QS_INTRO; b.t = SEC(1.5); b.phase = 1; q_step = 0;
    boss_hp2_max = QUEEN_HP2; boss_hp2 = boss_hp2_max; boss_alive = 1;
    say("MYCELIAL QUEEN. FIRE WHEN HER CORE SHOWS");
}

static int queen_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) {
    if (!boss_alive || b.state == QS_DEAD) return 0;
    int dx = (x - b.x) >> FP, dy = ((y - b.y) >> FP) + 20;                     // the circle covers her root block, so a shot from
    if (dx * dx + dy * dy > (30 + r) * (30 + r)) return 0;                      // any side reaches her before it meets the stone
    if (b.state != QS_EXPOSED) { if (vx || vy) { fx_add(10, x, y); snd_play(S_HIT2); } return 1; }   // her cap turns everything
    boss_hp2 -= dmg2; b.hit = 5; snd_play(S_HIT);
    if (b.phase == 1 && boss_hp2 <= boss_hp2_max / 2) {
        boss_hp2 = boss_hp2_max / 2; b.phase = 2; b.state = QS_ENRAGE; b.t = SEC(1.6); q_step = 0;
        fx_add(9, b.x, b.y - PX(40)); snd_play(S_BOSSPHASE);
        say("SHE RAGES. KEEP CIRCLING, WATCH THE CLOUDS");
    } else if (boss_hp2 <= 0) {
        boss_hp2 = 0; b.state = QS_DEAD; b.t = 0; pl.score += 8000;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) { enemies[i].state = ES_DEAD; enemies[i].timer = 18; }
        snd_play(S_BOSSDIE); say("THE QUEEN ROTS WHERE SHE STOOD");
    }
    return 1;
}

static void root_lane(int a) {                                                  // roots along a ray from her, 0.8 s warning
    for (int r = 38; r < 210; r += 18) {
        s32 x = b.x + KCOS(a) * r, y = b.y - PX(10) + KSIN(a) * r;
        if (map_solid_px(x, y)) break;
        zone_add(x, y, 10, SEC(0.8), SEC(0.5), 14, 255, F_RT_0_0, 0, 0);
    }
}

static void queen_tick(void) {
    if (b.hit) b.hit--;
    b.anim++; boss_x = b.x; boss_y = b.y; boss_state = b.state;
    snd_heart(b.phase == 1 ? 96 : 120); music_band = b.phase == 1 ? 1 : 2;
    if (b.state == QS_DEAD) {
        b.t++;
        if (b.t < 90 && b.t % 12 == 0) fx_add(9, b.x + PX((int)(rnd() % 51) - 25), b.y - PX(rnd() % 70));
        if (b.t > SEC(3.5)) { boss_alive = 0; floor_done = 1; }
        return;
    }
    int dx = (pl.x - b.x) >> FP, dy = ((pl.y - b.y) >> FP) + 10, pa = 0, best = -1 << 30;
    for (int a = 0; a < 64; a++) { int dot = KCOS(a) * dx + KSIN(a) * dy; if (dot > best) { best = dot; pa = a; } }   // which way the Warden is
    int slow = difficulty == 0 ? 5 : difficulty == 2 ? 3 : 4;                    // quarters of the rests
    if (--b.t > 0) goto touch;
    switch (b.state) {
    case QS_INTRO: b.state = QS_IDLE; b.t = SEC(1.0); break;
    case QS_ENRAGE:
        b.state = QS_IDLE; b.t = SEC(1.2);
        if (!b.called) {                                                        // four Sporelings, once
            b.called = 1;
            static const u8 at[4][2] = {{2, 4}, {17, 4}, {2, 10}, {17, 10}};
            for (int i = 0; i < 4; i++) enemy_spawn(E07_SPORE, PX(at[i][0] * 16 + 8), PX(at[i][1] * 16 + 8), EF_DIRECTOR, 255);
        }
        break;
    case QS_EXPOSED: b.state = QS_IDLE; b.t = SEC(0.25) * slow; break;
    case QS_IDLE:
        if (b.phase == 1) {
            if (q_step == 2) { q_step = 0; b.state = QS_EXPOSED; b.t = SEC(2.0); snd_play(S_SECRET); break; }
            if (q_step++ == 0) {                                                // three circles, 0.9 s
                b.state = QS_CIRCLES; b.t = SEC(0.9) + 14; snd_play(S_BOSSTELL);
                int a0 = rnd() & 63;
                zone_add(pl.x, pl.y, 16, SEC(0.9), 10, 10, 5, 0, 0, 0);
                for (int k = 1; k < 3; k++) {
                    s32 x = pl.x + KCOS(a0 + k * 24) * 44, y = pl.y + KSIN(a0 + k * 24) * 44;
                    if (!map_solid_px(x, y)) zone_add(x, y, 16, SEC(0.9), 10, 10, 5, 0, 0, 0);
                }
            } else { b.state = QS_LANE; b.t = SEC(0.8) + SEC(0.5); snd_play(S_BOSSTELL); root_lane(pa); }
        } else {
            if (q_step == 2) { q_step = 0; b.state = QS_EXPOSED; b.t = SEC(2.5); snd_play(S_SECRET); break; }
            if (q_step++ == 0) { b.state = QS_LANE; b.t = SEC(0.8) + SEC(0.5); snd_play(S_BOSSTELL); root_lane(pa); root_lane(pa + 32); }
            else {                                                              // three clouds that drift after the Warden
                b.state = QS_CLOUDS; b.t = SEC(1.4); snd_play(S_BOSSTELL);
                for (int k = 0; k < 3; k++) {
                    int a = pa - 8 + k * 8, sp = PER_S(26);
                    zone_add(b.x + KCOS(a) * 40, b.y - PX(10) + KSIN(a) * 40, 14, SEC(0.6), SEC(4), 8, 5, 0, KCOS(a) * sp >> 8, KSIN(a) * sp >> 8);
                }
            }
        }
        break;
    default: b.state = QS_IDLE; b.t = SEC(0.2) * slow; break;                  // an attack has played out
    }
touch:
    if (dx * dx + dy * dy < 30 * 30 && b.state != QS_INTRO && pl.inv == 0) { hurt_player(12, b.x, b.y - PX(10)); boss_hits[2]++; }
}

static void queen_draw(void) {
    if (!boss_alive) return;
    int cx = view_x, cy = view_y - HUD_H, sx = (b.x >> FP) - cx, sy = (b.y >> FP) - cy, f, sway = (b.anim / 12) & 3;
    static const u16 rage[4] = { F_B03_1_0 + 5, F_B03_2_0, F_B03_2_0 + 1, F_B03_2_0 + 2 };
    switch (b.state) {
    case QS_CIRCLES: case QS_CLOUDS: f = b.phase == 1 ? F_B03_0_0 + 4 : F_B03_2_0 + 3; break;
    case QS_LANE: f = b.phase == 1 ? F_B03_0_0 + 5 : F_B03_2_0 + 4; break;
    case QS_EXPOSED: f = b.phase == 1 ? F_B03_1_0 + 1 + (b.anim / 8) % 3 : F_B03_2_0 + 5; break;
    case QS_ENRAGE: f = F_B03_1_0 + (b.t > SEC(0.9) ? 0 : 4); break;
    case QS_DEAD: { int k = b.t / 16; f = F_B03_3_0 + (k > 4 ? 4 : k); break; }
    default: f = b.phase == 1 ? F_B03_0_0 + sway : rage[sway]; break;
    }
    u32 tint = b.hit ? 0xFFFFFF : (b.state == QS_EXPOSED && (b.anim & 8)) ? 0xA0C0FF : TINT;
    FINE(b.x, b.y); draw_add(sy, f, sx, 0, 0, tint); FINE0();
    FINE0(); SCREEN(1);
    gfx_rect(60, HUD_H + 4, 200, 6, 0x101010, 0);
    gfx_rect(61, HUD_H + 5, boss_hp2 * 198 / boss_hp2_max, 4, b.phase == 1 ? 0x40C080 : 0x2020E0, 0);
    gfx_rect(160, HUD_H + 3, 1, 8, 0x808080, 0);
    SCREEN(0);
}

// ------------------------------------------------------------------------------------------------ B04 Drowned Leviathan (p.13)
// 115 HP, 9,500. It lives in the channel that cuts its hall in two. Phase 1: a ripple for 1 s at one of four
// sockets, then the head comes up, spits a fan of five and stays up 2.5 s: the only time it can be hurt. Phase 2
// (half health): first it sweeps the length of the channel after a 1.2 s ripple line, which hurts anyone on a
// ford, then surfaces for 3 s; two eels once. Mine, the design gives none: fan bolt 10, sweep 14, a fan of seven
// in phase 2, sockets never repeat.
enum { LS_INTRO = 60, LS_UNDER, LS_RIPPLE, LS_RISE, LS_UP, LS_SINK, LS_SWEEPWARN, LS_SWEEP, LS_ENRAGE, LS_DEAD };
#define LEV_HP2 230
static const s16 sock[4][2] = { {40, 140}, {280, 140}, {160, 104}, {160, 170} };  // west, east, north bay, south bay: the foam line of the head
static int l_sock, l_spat, l_cycle, l_dir;
static s32 l_sx;

static void lev_start(void) {
    l_sock = 3; b.x = PX(sock[3][0]); b.y = PX(sock[3][1]); b.state = LS_INTRO; b.t = SEC(1.5); b.phase = 1; l_cycle = 0;
    boss_hp2_max = LEV_HP2; boss_hp2 = boss_hp2_max; boss_alive = 1;
    say("LEVIATHAN. FIRE WHEN ITS HEAD IS UP");
}

static int lev_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) {
    (void)vx; (void)vy;
    if (!boss_alive || b.state != LS_UP) return 0;                              // under water there is nothing to hit: shots fly on
    int dx = (x - b.x) >> FP, dy = ((y - b.y) >> FP) + 26;
    if (dx * dx + dy * dy > (24 + r) * (24 + r)) return 0;
    boss_hp2 -= dmg2; b.hit = 5; snd_play(S_HIT);
    if (b.phase == 1 && boss_hp2 <= boss_hp2_max / 2) {
        boss_hp2 = boss_hp2_max / 2; b.phase = 2; b.state = LS_ENRAGE; b.t = SEC(1.4); l_cycle = 0;
        fx_add(9, b.x, b.y - PX(30)); snd_play(S_BOSSPHASE);
        say("IT DIVES. KEEP OFF THE FORDS");
    } else if (boss_hp2 <= 0) {
        boss_hp2 = 0; b.state = LS_DEAD; b.t = 0; pl.score += 9500;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) { enemies[i].state = ES_DEAD; enemies[i].timer = 18; }
        snd_play(S_BOSSDIE); say("THE LEVIATHAN SINKS FOR GOOD");
    }
    return 1;
}

static void lev_tick(void) {
    if (b.hit) b.hit--;
    b.anim++; boss_x = b.x; boss_y = b.y; boss_state = b.state;
    snd_heart(b.phase == 1 ? 96 : 120); music_band = b.phase == 1 ? 1 : 2;
    if (b.state == LS_DEAD) {
        b.t++;
        if (b.t < 90 && b.t % 12 == 0) fx_add(9, b.x + PX((int)(rnd() % 41) - 20), b.y - PX(rnd() % 50));
        if (b.t > SEC(3.5)) { boss_alive = 0; floor_done = 1; }
        return;
    }
    int slow = difficulty == 0 ? 5 : difficulty == 2 ? 3 : 4;                    // quarters of the rests
    if (b.state == LS_SWEEP) {                                                  // the body rushes the length of the channel
        l_sx += l_dir * PER_S(340);
        int py = pl.y >> FP, dx = (pl.x - l_sx) >> FP;
        if (py >= 96 && py < 146 && dx > -26 && dx < 26 && pl.inv == 0) { hurt_player(14, l_sx, pl.y); boss_hits[1]++; }
    }
    if (b.state == LS_UP && b.t == l_spat) {                                    // the fan, aimed at the Warden
        int dx = (pl.x - b.x) >> FP, dy = ((pl.y - b.y) >> FP) + 12, pa = 0, best = -1 << 30, n = b.phase == 1 ? 5 : 7, sp = PER_S(80);
        for (int a = 0; a < 64; a++) { int dot = KCOS(a) * dx + KSIN(a) * dy; if (dot > best) { best = dot; pa = a; } }
        for (int k = 0; k < n; k++) { int a = pa + (k - n / 2) * 3; eshot_add(2, b.x, b.y - PX(22), KCOS(a) * sp >> 8, KSIN(a) * sp >> 8, 10); }
        snd_play(S_SHOT);
    }
    if (--b.t > 0) return;
    switch (b.state) {
    case LS_INTRO: b.state = LS_UNDER; b.t = SEC(0.6); break;
    case LS_ENRAGE:
        b.state = LS_UNDER; b.t = SEC(0.6);
        if (!b.called) {                                                        // two eels, once
            b.called = 1;
            enemy_spawn(E12_EEL, PX(3 * 16 + 8), PX(7 * 16 + 10), EF_DIRECTOR, 255); enemy_spawn(E12_EEL, PX(16 * 16 + 8), PX(7 * 16 + 10), EF_DIRECTOR, 255);
        }
        break;
    case LS_UNDER:
        if (b.phase == 2 && !l_cycle) {                                         // each round of phase 2 opens with the sweep
            static const u8 ford[4] = {5, 6, 13, 14};
            l_cycle = 1; b.state = LS_SWEEPWARN; b.t = SEC(1.2); snd_play(S_BOSSTELL);
            l_dir = (rnd() & 1) ? 1 : -1; l_sx = PX(l_dir > 0 ? -10 : 330);
            for (int k = 0; k < 4; k++) { zone_add(PX(ford[k] * 16 + 8), PX(110), 11, SEC(1.2), SEC(0.9), 0, 255, 0, 0, 0); zone_add(PX(ford[k] * 16 + 8), PX(132), 11, SEC(1.2), SEC(0.9), 0, 255, 0, 0, 0); }
            break;
        }
        l_cycle = 0;
        l_sock = (l_sock + 1 + (int)(rnd() % 3)) & 3;                           // never the same socket twice running
        b.x = PX(sock[l_sock][0]); b.y = PX(sock[l_sock][1]);
        b.state = LS_RIPPLE; b.t = b.phase == 1 ? SEC(1.0) : SEC(0.8); snd_play(S_BOSSTELL);
        break;
    case LS_SWEEPWARN: b.state = LS_SWEEP; b.t = SEC(1.0); snd_play(S_DOOR); break;
    case LS_SWEEP: b.state = LS_UNDER; b.t = 6; break;
    case LS_RIPPLE: b.state = LS_RISE; b.t = SEC(0.3); snd_play(S_SPAWN); break;
    case LS_RISE: b.state = LS_UP; b.t = b.phase == 1 ? SEC(2.5) : SEC(3.0); l_spat = b.t - SEC(0.6); break;
    case LS_UP: b.state = LS_SINK; b.t = SEC(0.4); break;
    default: b.state = LS_UNDER; b.t = SEC(0.15) * slow; break;
    }
}

static void lev_draw(void) {
    if (!boss_alive) return;
    int cx = view_x, cy = view_y - HUD_H, sx = (b.x >> FP) - cx, sy = (b.y >> FP) - cy, f = -1, k, p1 = b.phase == 1;
    switch (b.state) {
    case LS_RIPPLE: gfx_frame_scaled(F_WF_0_0 + ((b.anim / 6) & 3), sx, sy - 8, 2, 1, 0, TINT); break;
    case LS_RISE: k = 2 - b.t / 6; f = F_B04_0_0 + (k < 0 ? 0 : k > 2 ? 2 : k); break;
    case LS_UP:
        if (b.hit) f = p1 ? F_B04_1_0 + 2 : F_B04_2_0 + 5;
        else if (b.t > l_spat && b.t < l_spat + 22) f = p1 ? F_B04_1_0 : F_B04_2_0 + 3;                 // head back
        else if (b.t <= l_spat && b.t > l_spat - 14) f = p1 ? F_B04_1_0 + 1 : F_B04_2_0 + 4;            // spitting
        else f = (p1 ? F_B04_0_0 + 3 : F_B04_2_0) + (b.anim / 10) % 3;
        break;
    case LS_SINK: k = 2 - b.t / 8; f = F_B04_1_0 + 3 + (k < 0 ? 0 : k > 2 ? 2 : k); break;
    case LS_ENRAGE: f = F_B04_2_0 + 5; break;
    case LS_SWEEPWARN: for (int x = 24; x < 304; x += 28) gfx_frame(F_WF_0_0 + (((b.anim / 5) + x / 28) & 3), x - cx, 120 - cy, 0, 0, TINT); break;
    case LS_SWEEP: FINE(l_sx, 0); for (k = 0; k < 3; k++) gfx_frame(F_WV_0_0 + ((b.anim / 4) & 3), (l_sx >> FP) - l_dir * k * 34 - cx, 122 - cy, l_dir < 0, 0, TINT); break;
    case LS_DEAD: k = b.t / 16; f = F_B04_3_0 + (k > 4 ? 4 : k); break;
    default: break;
    }
    if (f >= 0) { FINE(b.x, b.y); draw_add(sy, f, sx, 0, 0, b.hit ? 0xFFFFFF : TINT); FINE0(); }
    FINE0(); SCREEN(1);
    gfx_rect(60, HUD_H + 4, 200, 6, 0x101010, 0);
    gfx_rect(61, HUD_H + 5, boss_hp2 * 198 / boss_hp2_max, 4, p1 ? 0xC0A040 : 0x2020E0, 0);
    gfx_rect(160, HUD_H + 3, 1, 8, 0x808080, 0);
    SCREEN(0);
}

// ------------------------------------------------------------------------------------------------ B05 Furnace Tyrant (p.14)
// 130 HP, 11,000. He stands against the north wall. Phase 1: three of six vent lanes (0.9 s warning), the other
// three next time; then the hammer; then his chest opens for 2 s, the only time he can be hurt. Phase 2 (half
// health): lava bursts on a lattice (0.85 s warning, 32 px gaps) alternate with three aimed fireballs; chest open
// 2.5 s; four Imps once. Mine, the design gives none: vent 15, hammer 18 with a 0.8 s tell, burst 14, fireball 12,
// contact 14.
enum { TS_INTRO = 80, TS_IDLE, TS_VENTS, TS_HAMMER, TS_BURSTS, TS_FIRE, TS_EXPOSED, TS_ENRAGE, TS_DEAD };
#define TYRANT_HP2 260
static int t_step, t_alt, t_shots;

static void tyrant_start(void) {
    b.x = PX(160); b.y = PX(90); b.state = TS_INTRO; b.t = SEC(1.5); b.phase = 1; t_step = 0; t_alt = 0; t_shots = 0;
    boss_hp2_max = TYRANT_HP2; boss_hp2 = boss_hp2_max; boss_alive = 1;
    say("FURNACE TYRANT. FIRE WHEN HIS CHEST OPENS");
}

static int tyrant_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) {
    if (!boss_alive || b.state == TS_DEAD) return 0;
    int dx = (x - b.x) >> FP, dy = ((y - b.y) >> FP) + 28;                      // the circle covers the block he stands on, or shots from the side would stop short of him
    if (dx * dx + dy * dy > (40 + r) * (40 + r)) return 0;
    if (b.state != TS_EXPOSED) { if (vx || vy) { fx_add(10, x, y); snd_play(S_HIT2); } return 1; }   // iron turns everything
    boss_hp2 -= dmg2; b.hit = 5; snd_play(S_HIT);
    if (b.phase == 1 && boss_hp2 <= boss_hp2_max / 2) {
        boss_hp2 = boss_hp2_max / 2; b.phase = 2; b.state = TS_ENRAGE; b.t = SEC(1.6); t_step = 0;
        fx_add(9, b.x, b.y - PX(40)); snd_play(S_BOSSPHASE);
        say("HIS HAMMER BREAKS. WATCH THE FLOOR");
    } else if (boss_hp2 <= 0) {
        boss_hp2 = 0; b.state = TS_DEAD; b.t = 0; pl.score += 11000;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) { enemies[i].state = ES_DEAD; enemies[i].timer = 18; }
        snd_play(S_BOSSDIE); say("THE TYRANT'S FIRE GOES OUT");
    }
    return 1;
}

static void tyrant_tick(void) {
    if (b.hit) b.hit--;
    b.anim++; boss_x = b.x; boss_y = b.y; boss_state = b.state;
    snd_heart(b.phase == 1 ? 96 : 120); music_band = b.phase == 1 ? 1 : 2;
    if (b.state == TS_DEAD) {
        b.t++;
        if (b.t < 90 && b.t % 12 == 0) fx_add(9, b.x + PX((int)(rnd() % 51) - 25), b.y - PX(rnd() % 70));
        if (b.t > SEC(3.5)) { boss_alive = 0; floor_done = 1; }
        return;
    }
    int dx = (pl.x - b.x) >> FP, dy = (pl.y - b.y) >> FP;
    int slow = difficulty == 0 ? 5 : difficulty == 2 ? 3 : 4;                    // quarters of the rests
    if (b.state == TS_FIRE && t_shots > 0 && b.t % 18 == 0) {                   // three fireballs, each aimed afresh
        int ax = dx, ay = dy + 40, pa = 0, best = -1 << 30, sp = PER_S(110);
        for (int a = 0; a < 64; a++) { int dot = KCOS(a) * ax + KSIN(a) * ay; if (dot > best) { best = dot; pa = a; } }
        t_shots--; eshot_add(3, b.x, b.y - PX(40), KCOS(pa) * sp >> 8, KSIN(pa) * sp >> 8, 12); snd_play(S_EMBER);
    }
    if (--b.t > 0) goto touch;
    switch (b.state) {
    case TS_INTRO: b.state = TS_IDLE; b.t = SEC(1.0); break;
    case TS_ENRAGE:
        b.state = TS_IDLE; b.t = SEC(1.2);
        if (!b.called) {                                                        // four Imps, once
            b.called = 1;
            static const u8 at[4][2] = {{2, 5}, {17, 5}, {2, 10}, {17, 10}};
            for (int i = 0; i < 4; i++) enemy_spawn(E13_IMP, PX(at[i][0] * 16 + 8), PX(at[i][1] * 16 + 8), EF_DIRECTOR, 255);
        }
        break;
    case TS_EXPOSED: b.state = TS_IDLE; b.t = SEC(0.2) * slow; break;
    case TS_IDLE:
        if (t_step == 2) { t_step = 0; b.state = TS_EXPOSED; b.t = b.phase == 1 ? SEC(2.0) : SEC(2.5); snd_play(S_SECRET); break; }
        if (b.phase == 1) {
            if (t_step++ == 0) {                                                // three of the six vent lanes
                b.state = TS_VENTS; b.t = SEC(0.9) + SEC(0.5); snd_play(S_BOSSTELL);
                for (int l = t_alt; l < 6; l += 2)
                    for (int y = 108; y <= 189; y += 27) zone_add(PX(16 + l * 48 + 24), PX(y), 13, SEC(0.9), SEC(0.5), 15, 255, F_FP_0_0, 0, 0);
                t_alt ^= 1;
            } else {                                                            // the hammer: where the Warden stands, as far as the arm reaches
                int hx = dx, hy = dy - 20, d = isqrt(hx * hx + hy * hy);
                if (d > 76) { hx = hx * 76 / d; hy = hy * 76 / d; }
                b.state = TS_HAMMER; b.t = SEC(0.8) + 14; snd_play(S_BOSSTELL);
                zone_add(b.x + PX(hx), b.y + PX(20 + hy), 28, SEC(0.8), 8, 18, 9, 0, 0, 0);
            }
        } else {
            if (t_step++ == 0) {                                                // lava bursts on a lattice, the other half next time
                b.state = TS_BURSTS; b.t = SEC(0.85) + SEC(0.5); snd_play(S_BOSSTELL);
                for (int j = 0; j < 2; j++)
                    for (int i = 0; i < 5; i++) {
                        int x = 40 + i * 60 + ((j ^ t_alt) & 1) * 30;
                        if (x < 300) zone_add(PX(x), PX(120 + j * 56), 14, SEC(0.85), SEC(0.4), 14, 255, F_LB_0_0, 0, 0);
                    }
                t_alt ^= 1;
            } else { b.state = TS_FIRE; t_shots = 3; b.t = 3 * 18 + 12; }
        }
        break;
    default: b.state = TS_IDLE; b.t = SEC(0.15) * slow; break;                  // an attack has played out
    }
touch:
    if (dx * dx + (dy + 10) * (dy + 10) < 34 * 34 && b.state != TS_INTRO && pl.inv == 0) { hurt_player(14, b.x, b.y - PX(10)); boss_hits[2]++; }
}

static void tyrant_draw(void) {
    if (!boss_alive) return;
    int cx = view_x, cy = view_y - HUD_H, sx = (b.x >> FP) - cx, sy = (b.y >> FP) - cy, f, sway = (b.anim / 12) & 3, p1 = b.phase == 1;
    static const u16 rage[4] = { F_B05_1_0 + 5, F_B05_2_0, F_B05_2_0 + 1, F_B05_2_0 + 2 };
    switch (b.state) {
    case TS_HAMMER: f = F_B05_0_0 + (b.t > 14 ? 4 : 5); break;
    case TS_BURSTS: f = F_B05_2_0 + 3; break;
    case TS_FIRE: f = F_B05_2_0 + 4; break;
    case TS_EXPOSED: f = p1 ? F_B05_1_0 + 1 + (b.anim / 8) % 3 : F_B05_2_0 + 5; break;
    case TS_ENRAGE: f = F_B05_1_0 + (b.t > SEC(0.9) ? 0 : 4); break;
    case TS_DEAD: { int k = b.t / 16; f = F_B05_3_0 + (k > 4 ? 4 : k); break; }
    default: f = p1 ? F_B05_0_0 + sway : rage[sway]; break;
    }
    u32 tint = b.hit ? 0xFFFFFF : (b.state == TS_EXPOSED && (b.anim & 8)) ? 0xA0C0FF : TINT;
    FINE(b.x, b.y); draw_add(sy, f, sx, 0, 0, tint); FINE0();
    FINE0(); SCREEN(1);
    gfx_rect(60, HUD_H + 4, 200, 6, 0x101010, 0);
    gfx_rect(61, HUD_H + 5, boss_hp2 * 198 / boss_hp2_max, 4, p1 ? 0x2080F0 : 0x2020E0, 0);
    gfx_rect(160, HUD_H + 3, 1, 8, 0x808080, 0);
    SCREEN(0);
}

// ------------------------------------------------------------------------------------------------ B06 Maw of Vhal-Kor (p.14)
// 145 HP, 13,000. A face in the north wall. Phase 1: two tendrils strike marked lanes (1 s warning), then the
// mouth opens for 2 s, the only time it can be hurt. Phase 2 (half health): a seven-tooth fan, then the floor
// contracts on alternate lanes (1.25 s warning, the lanes between are safe), then the mouth opens for 3 s. Two
// Weepers once. Mine, the design gives none: tendril 16, tooth 12, contraction 16, contact 14.
enum { MS_INTRO = 100, MS_IDLE, MS_SWEEP, MS_FAN, MS_SQUEEZE, MS_EXPOSED, MS_ENRAGE, MS_DEAD };
#define MAW_HP2 290
static int m_step, m_alt;

static void maw_start(void) {
    b.x = PX(160); b.y = PX(90); b.state = MS_INTRO; b.t = SEC(1.5); b.phase = 1; m_step = 0; m_alt = 0;
    boss_hp2_max = MAW_HP2; boss_hp2 = boss_hp2_max; boss_alive = 1;
    say("THE MAW. FIRE INTO IT WHEN IT OPENS");
}

static int maw_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) {
    if (!boss_alive || b.state == MS_DEAD) return 0;
    int dx = (x - b.x) >> FP, dy = (y - b.y) >> FP;
    if (dx < -54 - r || dx > 54 + r || dy > 4 + r || dy < -60) return 0;         // the whole face, block and all
    if (b.state != MS_EXPOSED) { if (vx || vy) { fx_add(10, x, y); snd_play(S_HIT2); } return 1; }
    boss_hp2 -= dmg2; b.hit = 5; snd_play(S_HIT);
    if (b.phase == 1 && boss_hp2 <= boss_hp2_max / 2) {
        boss_hp2 = boss_hp2_max / 2; b.phase = 2; b.state = MS_ENRAGE; b.t = SEC(1.6); m_step = 0;
        fx_add(9, b.x, b.y - PX(30)); snd_play(S_BOSSPHASE);
        say("THE WALLS CLOSE IN. KEEP TO THE GAPS");
    } else if (boss_hp2 <= 0) {
        boss_hp2 = 0; b.state = MS_DEAD; b.t = 0; pl.score += 13000;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) { enemies[i].state = ES_DEAD; enemies[i].timer = 18; }
        snd_play(S_BOSSDIE); say("THE MAW FALLS SILENT");
    }
    return 1;
}

static void maw_lane(int x, int warn, int dmg) {                                // one lane, top to bottom
    for (int y = 106; y <= 190; y += 28) zone_add(PX(x), PX(y), 15, warn, SEC(0.45), dmg, 255, F_TD_0_0, 0, 0);
}

static void maw_tick(void) {
    if (b.hit) b.hit--;
    b.anim++; boss_x = b.x; boss_y = b.y; boss_state = b.state;
    snd_heart(b.phase == 1 ? 100 : 126); music_band = b.phase == 1 ? 1 : 2;
    if (b.state == MS_DEAD) {
        b.t++;
        if (b.t < 90 && b.t % 12 == 0) fx_add(9, b.x + PX((int)(rnd() % 91) - 45), b.y - PX(rnd() % 50));
        if (b.t > SEC(3.5)) { boss_alive = 0; floor_done = 1; }
        return;
    }
    int dx = (pl.x - b.x) >> FP, dy = (pl.y - b.y) >> FP;
    int slow = difficulty == 0 ? 5 : difficulty == 2 ? 3 : 4;
    if (--b.t > 0) goto touch;
    switch (b.state) {
    case MS_INTRO: b.state = MS_IDLE; b.t = SEC(1.0); break;
    case MS_ENRAGE:
        b.state = MS_IDLE; b.t = SEC(1.2);
        if (!b.called) {                                                        // two Weepers, once
            b.called = 1;
            enemy_spawn(E18_WEEPER, PX(2 * 16 + 8), PX(10 * 16 + 8), EF_DIRECTOR, 255);
            enemy_spawn(E18_WEEPER, PX(17 * 16 + 8), PX(10 * 16 + 8), EF_DIRECTOR, 255);
        }
        break;
    case MS_EXPOSED: b.state = MS_IDLE; b.t = SEC(0.2) * slow; break;
    case MS_IDLE:
        if (b.phase == 1) {
            if (m_step++ == 0) {                                                // two tendrils: one where the Warden stands, one elsewhere
                int lane = ((pl.x >> FP) - 16) / 36, other;
                if (lane < 0) lane = 0;
                if (lane > 7) lane = 7;
                other = (lane + 2 + (int)(rnd() % 4)) & 7;
                b.state = MS_SWEEP; b.t = SEC(1.0) + SEC(0.5); snd_play(S_BOSSTELL);
                maw_lane(16 + lane * 36 + 18, SEC(1.0), 16); maw_lane(16 + other * 36 + 18, SEC(1.0), 16);
            } else { m_step = 0; b.state = MS_EXPOSED; b.t = SEC(2.0); snd_play(S_SECRET); }
        } else {
            if (m_step == 0) {                                                  // seven teeth in a fan
                int ax = dx, ay = dy + 20, pa = 0, best = -1 << 30, sp = PER_S(85);
                for (int a = 0; a < 64; a++) { int dot = KCOS(a) * ax + KSIN(a) * ay; if (dot > best) { best = dot; pa = a; } }
                for (int i = -3; i <= 3; i++) eshot_add(4, b.x, b.y - PX(20), KCOS((pa + i * 2) & 63) * sp >> 8, KSIN((pa + i * 2) & 63) * sp >> 8, 12);
                m_step = 1; b.state = MS_FAN; b.t = SEC(0.9); snd_play(S_VENOM);
            } else if (m_step == 1) {                                           // the floor contracts on every other lane
                m_step = 2; b.state = MS_SQUEEZE; b.t = SEC(1.25) + SEC(0.5); snd_play(S_BOSSTELL);
                for (int l = m_alt; l < 8; l += 2) maw_lane(16 + l * 36 + 18, SEC(1.25), 16);
                m_alt ^= 1;
            } else { m_step = 0; b.state = MS_EXPOSED; b.t = SEC(3.0); snd_play(S_SECRET); }
        }
        break;
    default: b.state = MS_IDLE; b.t = SEC(0.15) * slow; break;
    }
touch:
    if (dx > -60 && dx < 60 && dy < 12 && b.state != MS_INTRO && pl.inv == 0) { hurt_player(14, b.x, b.y - PX(10)); boss_hits[2]++; }
}

static void maw_draw(void) {
    if (!boss_alive) return;
    int cx = view_x, cy = view_y - HUD_H, sx = (b.x >> FP) - cx, sy = (b.y >> FP) - cy, f, sway = (b.anim / 12) & 3, p1 = b.phase == 1;
    static const u16 rage[4] = { F_B06_1_0 + 5, F_B06_2_0, F_B06_2_0 + 1, F_B06_2_0 + 2 };
    switch (b.state) {
    case MS_SWEEP: f = F_B06_0_0 + (b.t > SEC(0.5) ? 4 : 5); break;
    case MS_SQUEEZE: f = F_B06_2_0 + 3; break;
    case MS_FAN: f = F_B06_2_0 + 4; break;
    case MS_EXPOSED: f = p1 ? F_B06_1_0 + 1 + (b.anim / 8) % 3 : F_B06_2_0 + 5; break;
    case MS_ENRAGE: f = F_B06_1_0 + (b.t > SEC(0.9) ? 0 : 4); break;
    case MS_DEAD: f = b.t < 70 ? F_B06_3_1 : F_B06_3_4; break;
    default: f = p1 ? F_B06_0_0 + sway : rage[sway]; break;
    }
    u32 tint = b.hit ? 0xFFFFFF : (b.state == MS_EXPOSED && (b.anim & 8)) ? 0xA0C0FF : TINT;
    FINE(b.x, b.y); draw_add(sy, f, sx, 0, 0, tint); FINE0();
    FINE0(); SCREEN(1);
    gfx_rect(60, HUD_H + 4, 200, 6, 0x101010, 0);
    gfx_rect(61, HUD_H + 5, boss_hp2 * 198 / boss_hp2_max, 4, p1 ? 0x2040C0 : 0x2020E0, 0);
    gfx_rect(160, HUD_H + 3, 1, 8, 0x808080, 0);
    SCREEN(0);
}

// ------------------------------------------------------------------------------------------------ B07 Vhal-Kor, the Dungeonheart (p.14)
// 180 HP, 20,000. Phase 1 (to 67 %): two arteries, 15 HP each and apart from the 180, must be cut before the heart
// can be hurt; aimed bolts alternate with pulse rings (1 s warning). Phase 2 (to 34 %): the eye opens for 3 s after
// each attack, a cross of shock lanes, then a radial burst; four Seraphs at most, as two pairs. Phase 3: the eye
// stays open; shock rings with a safe gap (1.1 s warning), one aimed fan between waves; the heartbeat is 144 BPM.
// Mine, the design gives none: bolt 12, ring bolt 12, lane and ring shock 15, contact 14.
enum { HS_INTRO = 120, HS_IDLE, HS_BOLTS, HS_RING, HS_SWEEP, HS_BURST, HS_EXPOSED, HS_SHOCK, HS_FAN, HS_PHASE, HS_DEAD };
#define HEART_HP2 360
static struct { s32 x, y; s16 hp2; u8 hit; } art[2];
static int h_step, h_adds, h_shots, h_gap;

static void heart_start(void) {
    b.x = PX(160); b.y = PX(90); b.state = HS_INTRO; b.t = SEC(1.5); b.phase = 1; h_step = 0; h_adds = 0; h_shots = 0;
    art[0].x = PX(84); art[1].x = PX(236); art[0].y = art[1].y = PX(92); art[0].hp2 = art[1].hp2 = 30; art[0].hit = art[1].hit = 0;
    boss_hp2_max = HEART_HP2; boss_hp2 = boss_hp2_max; boss_alive = 1;
    say("VHAL-KOR. CUT THE TWO ARTERIES FIRST");
}

static int heart_open(void) { return b.phase == 3 || (b.phase == 1 && art[0].hp2 <= 0 && art[1].hp2 <= 0) || (b.phase == 2 && b.state == HS_EXPOSED); }

static int heart_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) {
    if (!boss_alive || b.state == HS_DEAD) return 0;
    for (int i = 0; i < 2; i++) {
        if (art[i].hp2 <= 0) continue;
        int ax = (x - art[i].x) >> FP, ay = ((y - art[i].y) >> FP) + 10;
        if (ax * ax + ay * ay > (13 + r) * (13 + r)) continue;
        art[i].hp2 -= dmg2; art[i].hit = 5; snd_play(S_HIT);
        if (art[i].hp2 <= 0) {
            fx_add(9, art[i].x, art[i].y - PX(10)); snd_play(S_GENBREAK); pl.score += 500;
            say(art[1 - i].hp2 <= 0 ? "THE HEART LIES OPEN. STRIKE" : "ONE ARTERY CUT. NOW THE OTHER");
        }
        return 1;
    }
    int dx = (x - b.x) >> FP, dy = (y - b.y) >> FP;
    if (dx < -50 - r || dx > 50 + r || dy > 4 + r || dy < -62) return 0;
    if (!heart_open() || b.state == HS_PHASE || b.state == HS_INTRO) { if (vx || vy) { fx_add(10, x, y); snd_play(S_HIT2); } return 1; }
    boss_hp2 -= dmg2; b.hit = 5; snd_play(S_HIT);
    if (b.phase < 3 && boss_hp2 <= boss_hp2_max * (3 - b.phase) / 3) {
        boss_hp2 = boss_hp2_max * (3 - b.phase) / 3; b.phase++; b.state = HS_PHASE; b.t = SEC(1.6); h_step = 0; h_shots = 0;
        fx_add(9, b.x, b.y - PX(40)); snd_play(S_BOSSPHASE);
        say(b.phase == 2 ? "THE EYE WAKES. STRIKE WHEN IT OPENS" : "THE EYE CANNOT CLOSE. FINISH IT");
    } else if (boss_hp2 <= 0) {
        boss_hp2 = 0; b.state = HS_DEAD; b.t = 0; pl.score += 20000;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE) { enemies[i].state = ES_DEAD; enemies[i].timer = 18; }
        snd_play(S_BOSSDIE); say("THE DUNGEONHEART IS STILL");
    }
    return 1;
}

static int heart_aim(int dx, int dy) {                                          // which of 64 directions points at the Warden
    int pa = 0, best = -1 << 30;
    for (int a = 0; a < 64; a++) { int dot = KCOS(a) * dx + KSIN(a) * dy; if (dot > best) { best = dot; pa = a; } }
    return pa;
}
static void heart_radial(int n, int gap_at, int gap, int sp) {                  // n bolts all round, none within gap of direction gap_at
    for (int i = 0; i < n; i++) {
        int a = (i * 64 / n) & 63, d = (a - gap_at) & 63;
        if (d > 32) d = 64 - d;
        if (d <= gap) continue;
        eshot_add(5, b.x, b.y - PX(34), KCOS(a) * sp >> 8, KSIN(a) * sp >> 8, 12);
    }
}
static void heart_arc(int rad, int warn) {                                      // a shock ring round the heart, open for a quarter turn at h_gap
    int n = rad * 22 / 100;                                                     // a mark every 28 px or so
    for (int i = 0; i <= n * 2; i++) {
        int a = i * 32 / (n * 2), d = (a - h_gap) & 63;                         // the lower half only: 0 (east) round by south to 32 (west)
        if (d > 32) d = 64 - d;
        if (d <= 5) continue;
        s32 x = b.x + (KCOS(a) * rad), y = b.y - PX(30) + (KSIN(a) * rad);
        if (!map_solid_px(x, y)) zone_add(x, y, 12, warn, SEC(0.4), 15, 255, F_SL_0_0, 0, 0);
    }
}

static void heart_tick(void) {
    if (b.hit) b.hit--;
    for (int i = 0; i < 2; i++) if (art[i].hit) art[i].hit--;
    b.anim++; boss_x = b.x; boss_y = b.y; boss_state = b.state;
    for (int i = 1; i >= 0; i--) if (art[i].hp2 > 0) { boss_x = art[i].x; boss_y = art[i].y + PX(10); }      // what to aim at, for the test bot
    if (b.state == HS_DEAD) {                                                   // p.14: the heartbeat stops for a second, then the triumphant motif
        snd_heart(0); music_band = 0;
        if (++b.t == SEC(1.0)) snd_play(S_VICTORY);
        if (b.t < 150 && b.t % 10 == 0) fx_add(9, b.x + PX((int)(rnd() % 91) - 45), b.y - PX(rnd() % 70));
        if (b.t > SEC(4.5)) { boss_alive = 0; floor_done = 1; }
        return;
    }
    snd_heart(b.phase == 1 ? 108 : b.phase == 2 ? 126 : 144); music_band = b.phase == 1 ? 1 : 2;
    int dx = (pl.x - b.x) >> FP, dy = (pl.y - b.y) >> FP;
    int slow = difficulty == 0 ? 5 : difficulty == 2 ? 3 : 4;
    if ((b.state == HS_BOLTS || b.state == HS_FAN) && h_shots > 0 && b.t % 20 == 0) {
        int pa = heart_aim(dx, dy + 34), sp = PER_S(95);
        h_shots--;
        if (b.state == HS_BOLTS) eshot_add(5, b.x, b.y - PX(34), KCOS(pa) * sp >> 8, KSIN(pa) * sp >> 8, 12);
        else for (int i = -2; i <= 2; i++) eshot_add(5, b.x, b.y - PX(34), KCOS((pa + i * 3) & 63) * sp >> 8, KSIN((pa + i * 3) & 63) * sp >> 8, 12);
        snd_play(S_VOID);
    }
    if (b.phase == 2 && h_adds < 2 && b.state == HS_IDLE && (h_adds == 0 || boss_hp2 <= boss_hp2_max / 2)) {   // Seraphs: two pairs, once each
        int live = 0;
        for (int i = 0; i < MAX_ENEMIES; i++) if (enemies[i].state != ES_FREE && enemies[i].state != ES_DEAD) live++;
        if (live <= 2) {
            h_adds++;
            enemy_spawn(E19_SERAPH, PX(2 * 16 + 8), PX(10 * 16 + 8), EF_DIRECTOR, 255);
            enemy_spawn(E19_SERAPH, PX(17 * 16 + 8), PX(10 * 16 + 8), EF_DIRECTOR, 255);
        }
    }
    if (--b.t > 0) goto touch;
    switch (b.state) {
    case HS_INTRO: case HS_PHASE: b.state = HS_IDLE; b.t = SEC(1.0); break;
    case HS_RING: heart_radial(14, heart_aim(dx, dy + 34) + 3, 1, PER_S(70)); snd_play(S_VOID); b.state = HS_IDLE; b.t = SEC(0.2) * slow; break;
    case HS_BURST: heart_radial(18, heart_aim(dx, dy + 34) + 4, 2, PER_S(75)); snd_play(S_VOID); b.state = HS_EXPOSED; b.t = SEC(3.0); snd_play(S_SECRET); break;
    case HS_SWEEP: b.state = HS_EXPOSED; b.t = SEC(3.0); snd_play(S_SECRET); break;
    case HS_EXPOSED: b.state = HS_IDLE; b.t = SEC(0.2) * slow; break;
    case HS_SHOCK:
        if (h_step == 1) { h_step = 2; heart_arc(110, SEC(1.1)); b.t = SEC(1.1) + SEC(0.4); snd_play(S_BOSSTELL); }   // the outer ring follows the inner
        else { b.state = HS_IDLE; b.t = SEC(0.15) * slow; }
        break;
    case HS_IDLE:
        if (b.phase == 1) {
            if ((h_step ^= 1)) { b.state = HS_BOLTS; h_shots = 3; b.t = 3 * 20 + 10; }
            else {                                                              // a pulse ring: eight marks round the heart for a second, then the ring flies
                b.state = HS_RING; b.t = SEC(1.0); snd_play(S_BOSSTELL);
                for (int a = 2; a < 32; a += 4) zone_add(b.x + KCOS(a) * 46, b.y - PX(30) + KSIN(a) * 46, 6, SEC(1.0), 2, 0, 255, 0, 0, 0);
            }
        } else if (b.phase == 2) {
            if ((h_step ^= 1)) {                                                // a cross of shock lanes through where the Warden stands
                int px = pl.x >> FP, py = pl.y >> FP;
                b.state = HS_SWEEP; b.t = SEC(1.0) + SEC(0.5); snd_play(S_BOSSTELL);
                for (int x = 30; x < 300; x += 28) zone_add(PX(x), PX(py), 13, SEC(1.0), SEC(0.4), 15, 255, F_SL_0_0, 0, 0);
                for (int y = 104; y < 196; y += 28) if (y - py > 14 || py - y > 14) zone_add(PX(px), PX(y), 13, SEC(1.0), SEC(0.4), 15, 255, F_SL_0_0, 0, 0);
            } else {
                b.state = HS_BURST; b.t = SEC(1.0); snd_play(S_BOSSTELL);
                for (int a = 2; a < 32; a += 4) zone_add(b.x + KCOS(a) * 46, b.y - PX(30) + KSIN(a) * 46, 6, SEC(1.0), 2, 0, 255, 0, 0, 0);
            }
        } else {
            if (h_step == 0 || h_step == 2) {                                   // shock rings with one gap, inner then outer
                h_gap = 6 + (int)(rnd() % 21); h_step = 1;
                b.state = HS_SHOCK; heart_arc(62, SEC(1.1)); b.t = SEC(0.6); snd_play(S_BOSSTELL);
            } else { h_step = 0; b.state = HS_FAN; h_shots = 1; b.t = 20 + SEC(0.7); }
        }
        break;
    default: b.state = HS_IDLE; b.t = SEC(0.15) * slow; break;
    }
touch:
    if (dx > -54 && dx < 54 && dy < 12 && b.state != HS_INTRO && pl.inv == 0) { hurt_player(14, b.x, b.y - PX(10)); boss_hits[2]++; }
}

static void heart_draw(void) {
    if (!boss_alive) return;
    int cx = view_x, cy = view_y - HUD_H, sx = (b.x >> FP) - cx, sy = (b.y >> FP) - cy, f, sway = (b.anim / (b.phase == 3 ? 7 : b.phase == 2 ? 9 : 11)) & 3;
    static const u16 rage[4] = { F_B07_1_0 + 5, F_B07_2_0, F_B07_2_0 + 1, F_B07_2_0 + 2 };
    int tell = b.state == HS_RING || b.state == HS_BURST || b.state == HS_SWEEP || b.state == HS_SHOCK;
    switch (b.state) {
    case HS_EXPOSED: f = F_B07_1_0 + 1 + (b.anim / 8) % 3; break;
    case HS_PHASE: f = F_B07_1_0 + 4; break;
    case HS_DEAD: f = b.t < 120 ? F_B07_3_1 : F_B07_3_4; break;
    default:
        if (b.phase == 3) f = tell ? F_B07_2_0 + 3 : (b.state == HS_FAN) ? F_B07_2_0 + 4 : rage[sway];
        else f = tell ? F_B07_0_0 + 4 : (b.state == HS_BOLTS) ? F_B07_0_0 + 5 : (b.phase == 1 && heart_open()) ? F_B07_1_0 + 1 + (b.anim / 8) % 3 : F_B07_0_0 + sway;
        break;
    }
    u32 tint = b.hit ? 0xFFFFFF : (heart_open() && b.state != HS_DEAD && (b.anim & 8)) ? 0xA0C0FF : TINT;
    FINE(b.x, b.y); draw_add(sy, f, sx, 0, 0, tint); FINE0();
    for (int i = 0; i < 2; i++)                                                 // the arteries: beating, or a stump
        draw_add((art[i].y >> FP) - cy, F_AR_0_0 + (art[i].hp2 > 0 ? (b.anim / 8) & 3 : 5), (art[i].x >> FP) - cx, i, 0, art[i].hit ? 0xFFFFFF : TINT);
    FINE0(); SCREEN(1);
    gfx_rect(60, HUD_H + 4, 200, 6, 0x101010, 0);
    gfx_rect(61, HUD_H + 5, boss_hp2 * 198 / boss_hp2_max, 4, b.phase == 1 ? 0x2040C0 : b.phase == 2 ? 0x2080F0 : 0x2020E0, 0);
    gfx_rect(60 + 66, HUD_H + 3, 1, 8, 0x808080, 0); gfx_rect(60 + 133, HUD_H + 3, 1, 8, 0x808080, 0);
    SCREEN(0);
}

int  boss_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy) { return bn == 7 ? heart_hit(x, y, r, dmg2, vx, vy) : bn == 6 ? maw_hit(x, y, r, dmg2, vx, vy) : bn == 5 ? tyrant_hit(x, y, r, dmg2, vx, vy) : bn == 4 ? lev_hit(x, y, r, dmg2, vx, vy) : bn == 3 ? queen_hit(x, y, r, dmg2, vx, vy) : bn == 2 ? king_hit(x, y, r, dmg2, vx, vy) : gw_hit(x, y, r, dmg2, vx, vy); }
void boss_tick(void) { if (bn == 7) heart_tick(); else if (bn == 6) maw_tick(); else if (bn == 5) tyrant_tick(); else if (bn == 4) lev_tick(); else if (bn == 3) queen_tick(); else if (bn == 2) king_tick(); else gw_tick(); }
void boss_draw_list(void) { if (bn == 7) heart_draw(); else if (bn == 6) maw_draw(); else if (bn == 5) tyrant_draw(); else if (bn == 4) lev_draw(); else if (bn == 3) queen_draw(); else if (bn == 2) king_draw(); else gw_draw(); }
