// Dungeonheart for the PlayStation. Game states (LLD p.15): title, difficulty, how to play, floor, results,
// continue, ending, initials.
#include "game.h"
#ifndef LAST_WORLD
#define LAST_WORLD 7                    // make LAST_WORLD=4 builds a game that ends after the fourth world
#endif
#define LAST_FLOOR (LAST_WORLD * 3 < floor_count ? LAST_WORLD * 3 : floor_count)

extern int music_band;
extern int difficulty, stat_kills, stat_hits, stat_secrets;
enum { ST_TITLE, ST_DIFF, ST_HOW, ST_PLAY, ST_CLEAR, ST_CONTINUE, ST_OVER, ST_WIN, ST_INITIALS, ST_SCORES };
int state, state_t;
u32 frame_no;
static u16 prev1, prev2;
static int continued, entry_el, entry_tier, entry_pulse, entry_stone; static u32 entry_score;
static char initials[4] = "AAA"; static int ini_pos;
typedef struct { char name[4]; u32 score; u8 diff, cont; } Hi;
static Hi table[10] = {
    {"ASH", 50000, 1, 0}, {"KEE", 40000, 1, 0}, {"PWD", 30000, 1, 0}, {"GTW", 25000, 1, 0}, {"ORB", 20000, 1, 0},
    {"RUN", 15000, 1, 0}, {"EMB", 10000, 1, 0}, {"STM", 8000, 1, 0}, {"RAT", 5000, 1, 0}, {"BON", 2500, 1, 0} };

static void go(int s) { state = s; state_t = 0; }
static void to_title(void) { gfx_need(PAGE_TITLE_A, 1); gfx_need(PAGE_TITLE_B, 1); go(ST_TITLE); }
static void centre(int y, const char *s, u32 rgb) { int n = 0; while (s[n]) n++; gfx_text(160 - n * 7 / 2, y, s, rgb); }

int music_wanted = 1;               // Asked for at the first play test of the native build, 20 Dec 2026. The title screen switches it; effects and the heartbeat stay
int start_floor = START_FLOOR;       // 0 on the cabinet; the test bot sets it, or make START_FLOOR=n builds a test game that begins there
static void new_run(void) {
    memset(&pl, 0, sizeof pl);
    if (start_floor) pl.has_stone = 1;
    pl.hp = 100; pl.pulse = 1; continued = 0;                       // p.4: one pulse charge at the start
    stat_kills = stat_hits = stat_secrets = 0;
    rnd_seed(0xD06E0 + frame_no);
}
static void enter_floor(int i) {
    entry_el = pl.element; entry_tier = pl.tier; entry_pulse = pl.pulse; entry_score = pl.score; entry_stone = pl.has_stone;
    play_load_floor(i);
    go(ST_PLAY);
}

int main(void) {
    gfx_init();
    gfx_need(PAGE_HERO, PAGES_HERO); gfx_need(PAGE_EN1, PAGES_EN1); gfx_need(PAGE_UI, PAGES_UI); gfx_need(PAGE_FX, PAGES_FX);   // the rest load when a floor asks
    snd_init();
    to_title();
    for (;;) {
        u16 p1 = pad_read(0), p2 = pad_read(1);
        u16 e1 = p1 & ~prev1, e2 = p2 & ~prev2; prev1 = p1; prev2 = p2;
        u16 any = (e1 | e2) & (PAD_CROSS | PAD_SQUARE | PAD_CIRCLE | PAD_TRI | PAD_START | PAD_R1 | PAD_R2);
        int up = (e1 | e2) & PAD_UP, down = (e1 | e2) & PAD_DOWN, left = (e1 | e2) & PAD_LEFT, right = (e1 | e2) & PAD_RIGHT;
        frame_no++; state_t++;
        gfx_begin();
        switch (state) {
        case ST_TITLE:
            for (int k = 0; k < 6; k++) gfx_frame(F_TITLE_0_0 + k, (k / 3) * 160, (k % 3) * 80, 0, 0, TINT);
            for (int i = 0; i < 12; i++) {                                     // the name, drawn large
                char s[2] = { "DUNGEONHEART"[i], 0 };
                int f = F_CH_0 + (s[0] - ' ');
                gfx_frame_scaled(f, 42 + i * 20 + 2, 30 + 2, 5, 2, 0, 0x000000);
                gfx_frame_scaled(f, 42 + i * 20, 30, 5, 2, 0, 0x40A0FF);
            }
            gfx_rect(30, 170, 260, 58, 0x000000, 1);
            if (state_t & 32) centre(176, "PRESS BUTTON A TO START", 0x80C0FF);
            centre(190, "LEFT STICK WALKS   RIGHT STICK FIRES", 0x808080);
            centre(202, "A SENDS ASH OUT    B IS THE PULSE", 0x808080);
            centre(216, music_wanted ? "MUSIC ON    PUSH LEFT FOR NO MUSIC" : "MUSIC OFF   PUSH RIGHT FOR MUSIC", music_wanted ? 0x60A0C0 : 0x4060C0);
            if ((left && music_wanted) || (right && !music_wanted)) { music_wanted ^= 1; snd_play(S_UI); state_t = 0; }    // either stick; the title stays up another 12 s
            if (any) { snd_play(S_UI); go(ST_DIFF); }
            if (state_t > SEC(12)) go(ST_SCORES);
            break;
        case ST_SCORES:
            gfx_rect(0, 0, 320, 240, 0x100808, 0);
            centre(24, "WARDENS OF THE KEEP", 0x40A0FF);
            for (int i = 0; i < 10; i++) {
                gfx_num(80, 48 + i * 15, i + 1, 2, 0x606060); gfx_text(110, 48 + i * 15, table[i].name, 0x80C0FF);
                gfx_num(150, 48 + i * 15, table[i].score, 8, 0x808080);
                gfx_text(214, 48 + i * 15, table[i].diff == 0 ? "EASY" : table[i].diff == 1 ? "NORMAL" : "HARD", 0x505050);
            }
            if (any) go(ST_DIFF);
            if (state_t > SEC(10)) to_title();
            break;
        case ST_DIFF:
            gfx_rect(0, 0, 320, 240, 0x100808, 0);
            centre(50, "HOW HARD?", 0x40A0FF);
            centre(90, "EASY     GENTLER MONSTERS", difficulty == 0 ? 0x80C0FF : 0x505050);
            centre(110, "NORMAL   THE GAME AS MADE", difficulty == 1 ? 0x80C0FF : 0x505050);
            centre(130, "HARD     FASTER AND CRUELLER", difficulty == 2 ? 0x80C0FF : 0x505050);
            centre(180, "LEFT STICK UP OR DOWN TO CHOOSE", 0x606060);
            centre(194, "BUTTON A TO BEGIN", 0x606060);
            if (up && difficulty > 0) difficulty--;
            if (down && difficulty < 2) difficulty++;
            if (any && state_t > 10) go(ST_HOW);
            break;
        case ST_HOW:
            gfx_rect(0, 0, 320, 240, 0x100808, 0);
            centre(20, "HOW TO PLAY", 0x40A0FF);
            gfx_text(24, 46, "LEFT STICK    WALK", 0x808080);
            gfx_text(24, 62, "RIGHT STICK   FIRE THAT WAY. HOLD IT.", 0x808080);
            gfx_text(24, 78, "BUTTON A      SEND ASH OUT, CALL ASH BACK", 0x808080);
            gfx_text(24, 94, "BUTTON B      PULSE: BLAST ALL NEAR YOU", 0x808080);
            gfx_text(24, 118, "ASH IS YOUR SOULSTONE. FIND IT FIRST.", 0x60A0C0);
            gfx_text(24, 132, "SENT OUT, ASH HOLDS ITS GROUND AND FIRES", 0x60A0C0);
            gfx_text(24, 146, "WHERE YOU AIM. RUNES CHANGE ITS FIRE.", 0x60A0C0);
            gfx_text(24, 170, "CLEAR SEALED ROOMS TO WIN SEAL FRAGMENTS.", 0x707070);
            gfx_text(24, 184, "THEY OPEN THE GATE TO THE STAIR DOWN.", 0x707070);
            if (state_t & 32) centre(214, "BUTTON A TO ENTER THE KEEP", 0x80C0FF);
            if (any && state_t > 20) { new_run(); enter_floor(start_floor); say("WARDEN, THE SEAL IS BREAKING"); }
            break;
        case ST_PLAY:
            play_tick(p1, p2, e1 | (e2 & (PAD_CROSS | PAD_SQUARE | PAD_CIRCLE | PAD_TRI | PAD_R1 | PAD_R2)));
            snd_music(music_wanted, music_band);
            play_draw();
            if (floor_done) go(ST_CLEAR);
            else if (game_over) go(ST_CONTINUE);
            break;
        case ST_CLEAR: {
            play_draw();
            gfx_rect(40, 60, 240, 130, 0x000000, 1); gfx_rect(40, 60, 240, 130, 0x000000, 1);
            int last = floor_index + 1 >= LAST_FLOOR;
            static const char *const fell[] = { "FLOOR CLEARED", "THE GATEWARDEN HAS FALLEN", "THE OSSUARY KING HAS FALLEN", "THE MYCELIAL QUEEN HAS FALLEN", "THE LEVIATHAN HAS FALLEN", "THE FURNACE TYRANT HAS FALLEN", "THE MAW HAS FALLEN", "VHAL-KOR IS DEAD" };
            static const char *const below[] = { "", "THE HOLLOW CRYPTS LIE BELOW", "THE FUNGAL KINGDOM LIES BELOW", "THE DROWNED TEMPLE LIES BELOW", "THE INFERNAL FORGE LIES BELOW", "THE LIVING LABYRINTH LIES BELOW", "THE DUNGEONHEART LIES BELOW", "THE SEAL HOLDS" };
            centre(70, fell[floors[floor_index]->boss], 0x40A0FF);
            if (floors[floor_index]->boss && !last) centre(82, below[floors[floor_index]->boss], 0x808080);
            gfx_text(80, 96, "SCORE", 0x808080); gfx_num(180, 96, pl.score, 8, 0x80C0FF);
            gfx_text(80, 112, "MONSTERS SLAIN", 0x808080); gfx_num(215, 112, stat_kills, 3, 0x808080);
            gfx_text(80, 128, "TIMES HIT", 0x808080); gfx_num(215, 128, stat_hits, 3, 0x808080);
            gfx_text(80, 144, "SECRETS FOUND", 0x808080); gfx_num(215, 144, stat_secrets, 3, 0x808080);
            if (state_t > 40 && (state_t & 32)) centre(170, last ? "BUTTON A" : "BUTTON A TO GO DEEPER", 0x80C0FF);
            if (any && state_t > 40) { if (last) go(ST_WIN); else enter_floor(floor_index + 1); }
            break; }
        case ST_CONTINUE: {
            play_draw();
            gfx_rect(40, 70, 240, 100, 0x000000, 1); gfx_rect(40, 70, 240, 100, 0x000000, 1);
            int left_s = 10 - state_t / 60;
            static const char *const has[] = { "", "THE KEEP HAS YOU", "THE CRYPTS HAVE YOU", "THE FUNGUS HAS YOU", "THE TEMPLE HAS YOU", "THE FORGE HAS YOU", "THE LABYRINTH HAS YOU", "THE HEART HAS YOU" };
            centre(84, has[floors[floor_index]->world], 0x4040FF);
            centre(108, "BUTTON A TO RISE AGAIN AT THE FLOOR DOOR", 0x80C0FF);
            gfx_num(153, 130, left_s < 0 ? 0 : left_s, 2, 0x808080);
            centre(150, "YOUR SCORE GOES BACK TO THE DOOR TOO", 0x606060);
            if (any && state_t > 30) {                                          // p.15 continue rule
                continued = 1; pl.score = entry_score; pl.element = entry_el; pl.tier = entry_tier; pl.has_stone = entry_stone;
                pl.hp = 100; pl.pulse = entry_pulse > 1 ? entry_pulse : 1; pl.low_warned = 0;
                enter_floor(floor_index);
            } else if (left_s < 0) go(ST_OVER);
            break; }
        case ST_OVER:
            gfx_rect(0, 0, 320, 240, 0x080408, 0);
            centre(100, "GAME OVER", 0x4040FF);
            gfx_text(110, 124, "SCORE", 0x808080); gfx_num(160, 124, pl.score, 8, 0x80C0FF);
            if (state_t > SEC(3) || (any && state_t > 30)) go(pl.score > table[9].score ? ST_INITIALS : ST_SCORES);
            break;
        case ST_WIN:
            gfx_rect(0, 0, 320, 240, 0x100808, 0);
#if LAST_WORLD >= 7
            centre(56, "VHAL-KOR IS DEAD", 0x40A0FF);
            centre(84, "THE DUNGEONHEART BEATS NO MORE.", 0x808080);
            centre(98, "THE SEAL HOLDS AND THE KEEP SLEEPS.", 0x808080);
            centre(112, "WELL FOUGHT, WARDEN.", 0x80C0FF);
#else                                                                           // a build that stops at an earlier world says so
            { static const char *const behind[] = { "", "THE KEEP IS BEHIND YOU", "THE HOLLOW CRYPTS ARE BEHIND YOU", "THE FUNGAL KINGDOM IS BEHIND YOU", "THE DROWNED TEMPLE IS BEHIND YOU", "THE INFERNAL FORGE IS BEHIND YOU", "THE LIVING LABYRINTH IS BEHIND YOU" };
              static const char *const next[] = { "", "BELOW, THE HOLLOW CRYPTS WAIT.", "BELOW, THE FUNGAL KINGDOM GROWS.", "BELOW, THE DROWNED TEMPLE WAITS.", "BELOW, THE INFERNAL FORGE IS LIT.", "BELOW, THE LIVING LABYRINTH STIRS.", "BELOW, THE DUNGEONHEART BEATS." };
              centre(60, behind[LAST_WORLD], 0x40A0FF); centre(90, next[LAST_WORLD], 0x808080); centre(104, "THAT ROAD IS NOT YET BUILT.", 0x808080); }
#endif
            gfx_text(110, 140, "SCORE", 0x808080); gfx_num(160, 140, pl.score, 8, 0x80C0FF);
            if (state_t > 60 && (state_t & 32)) centre(190, "BUTTON A", 0x80C0FF);
            if (any && state_t > 60) go(pl.score > table[9].score ? ST_INITIALS : ST_SCORES);
            break;
        case ST_INITIALS:
            gfx_rect(0, 0, 320, 240, 0x100808, 0);
            centre(50, "A SCORE WORTH KEEPING", 0x40A0FF);
            centre(70, "ENTER THREE LETTERS", 0x808080);
            for (int i = 0; i < 3; i++) {
                char s[2] = { initials[i], 0 };
                gfx_text(139 + i * 16, 110, s, i == ini_pos ? 0x80C0FF : 0x606060);
                if (i == ini_pos && (state_t & 16)) gfx_rect(138 + i * 16, 121, 8, 1, 0x80C0FF, 0);
            }
            centre(160, "STICK UP AND DOWN CHANGES THE LETTER", 0x606060);
            centre(174, "BUTTON A KEEPS IT", 0x606060);
            if (up) initials[ini_pos] = initials[ini_pos] == 'Z' ? 'A' : initials[ini_pos] + 1;
            if (down) initials[ini_pos] = initials[ini_pos] == 'A' ? 'Z' : initials[ini_pos] - 1;
            if (left && ini_pos > 0) ini_pos--;
            if ((any || right) && state_t > 10) {
                if (++ini_pos >= 3) {
                    int k = 9; while (k > 0 && table[k - 1].score < pl.score) { table[k] = table[k - 1]; k--; }
                    memcpy(table[k].name, initials, 4); table[k].score = pl.score; table[k].diff = difficulty; table[k].cont = continued;
                    ini_pos = 0; go(ST_SCORES);
                }
            }
            break;
        }
        if (state != ST_PLAY) { snd_heart(0); snd_music(state == ST_CLEAR || state == ST_CONTINUE ? 0 : 0, 0); }
        snd_tick();
        gfx_end();
    }
}
