// Dungeonheart: shared game types. Figures cite the low-level design v0.1 (docs/design_text.txt) by page.
#ifndef GAME_H
#define GAME_H
#include "hw.h"
#include "assets.h"

#define FP 8                         // world positions are pixels << 8
#define PX(v) ((v) << FP)
#define PER_S(v) ((v) * 256 / 60)    // pixels a second -> fixed units a tick (p.2: fixed 60 Hz)
#define SEC(v) ((int)((v) * 60))
#define TILE 16
#define MAP_W 48
#define MAP_H 40
#define VIEW_W 320
#define VIEW_H 208
#define HUD_H 32

// map cell kinds
enum { C_FLOOR, C_WALL, C_SPIKE, C_EXIT, C_GATE, C_SECRET, C_SAFE, C_TREASURE, C_OBST, C_SHRINE, C_SOFT, C_WATER, C_DEEP, C_PLATE, C_BELT_E, C_BELT_S };   // C_DEEP is lava in the forge; belts carry what stands on them (p.11)   // C_SOFT: breaks after 3 damage (p.11)

// entity kinds in floor data
enum { K_ENEMY = 1, K_GEN, K_PICKUP, K_SOCKET, K_START, K_SWITCH, K_SHIFT };   // K_SHIFT: where a wall event begins, arg = which   // K_SWITCH: a tide plate, arg = which pools it drains
// pickups (p.4)
enum { P_BREAD, P_FEAST, P_KEY, P_SEAL, P_GOLD, P_TREASURE, P_SHARD, P_HEART,
       P_RUNE_EMBER, P_RUNE_STORM, P_RUNE_ICE, P_RUNE_VOID, P_RUNE_VENOM, P_RUNE_LIGHT, P_STONE, P_COUNT };
enum { EL_NONE, EL_EMBER, EL_STORM, EL_ICE, EL_VOID, EL_VENOM, EL_LIGHT };
// gate kinds
enum { G_ENCOUNTER, G_KEY, G_SEAL, G_TIDE, G_SHUT, G_PART };   // G_SHUT: floor that a wall event closes; G_PART: wall that it opens (p.7)
//          // G_TIDE: a deep pool that a plate drains to shallow water (p.11)

typedef struct { u8 kind, type, tx, ty, room, arg; } Ent;
typedef struct { u8 x0, y0, x1, y1; u8 mandatory; u8 reward; u8 rx, ry; } Room;      // rect in tiles, inclusive
typedef struct { u8 kind, x0, y0, x1, y1, need; } Gate;                             // closed cells, opened as a group
typedef struct {
    const char *name;
    u8 w, h;
    const u8 *cells;                 // w*h cell kinds
    const u8 *deco;                  // w*h: 0 = automatic tile, else tile index + 1
    const Ent *ents; u16 nents;
    const Room *rooms; u8 nrooms;
    const Gate *gates; u8 ngates;
    u8 budget;                       // director spawn budget (p.12)
    u8 boss;                         // 0 = scrolling floor, else boss number
    u8 pool[4];                      // enemy types the director may send
    u8 world;                        // 1 The Forgotten Keep, 2 The Hollow Crypts
} FloorDef;
extern const FloorDef *const floors[];
extern const int floor_count;

// enemy types (p.8 to p.10)
enum { E_NONE, E01_RUNNER, E02_ARCHER, E03_REVENANT, E04_RAT, E05_WRAITH, E06_PRIEST, E07_SPORE, E08_SPITTER, E09_STALKER, E10_KNIGHT, E11_SIREN, E12_EEL, E13_IMP, E14_GOLEM, E15_WITCH, E16_CRAWLER, E17_SENTINEL, E18_WEEPER, E19_SERAPH, E20_HOUND, E21_BREAKER, E_TYPES };
typedef struct { s16 hp2; s16 speed; s8 dmg; s16 score; s8 cost; s8 radius; u16 frame; s8 rows; s8 fps; } EnemyDef;
extern const EnemyDef enemy_defs[E_TYPES];
int map_exit_reach(int tx, int ty);             // can the stair be reached from here, gates taken as open (wall events, p.7)

// enemy states
enum { ES_FREE, ES_SPAWN, ES_MOVE, ES_TELL, ES_ATTACK, ES_RECOVER, ES_DEAD };
#define EF_AUTHORED 1                // counts for chain and full score (p.15)
#define EF_GENERATED 2               // spawned by a generator: 25 % score, no drops
#define EF_DIRECTOR 4
#define EF_ELITE 8
#define EF_REVIVED 16               // raised by a priest: no score, no drops, leaves no corpse (p.9)
typedef struct {
    u8 state, type, dir, flags;
    s32 x, y;
    s16 hp2, timer, cool, anim;
    s16 vx, vy;
    u8 room, hit, slow, frozen;
    s16 kx, ky;                      // knock or lunge vector
} Enemy;
#define MAX_ENEMIES 64               // p.19 live cap
extern Enemy enemies[MAX_ENEMIES];

typedef struct { u8 on, kind, dir, pierce; s32 x, y; s16 vx, vy; s16 dmg2, life; u8 hits[4]; u8 nhit, src; } Shot;
#define MAX_SHOTS 96
#define MAX_ESHOTS 64
extern Shot shots[MAX_SHOTS];
typedef struct { u8 on, kind, dir, dmg; s32 x, y; s16 vx, vy; s16 life; } EShot;
extern EShot eshots[MAX_ESHOTS];

typedef struct { u8 on, type, room, warn; s32 x, y; s16 hp2, timer, budget, anim; u8 hit, dead; } Gen;
#define MAX_GENS 12
extern Gen gens[MAX_GENS];

typedef struct { u8 on, type, flash; s32 x, y; s16 life; } Pickup;
#define MAX_PICKUPS 48
extern Pickup pickups[MAX_PICKUPS];

typedef struct { u8 on, kind, mode; s32 x, y; s16 t, len; u16 frame; u8 nframes, scale; } Fx;
#define MAX_FX 64

typedef struct {
    s32 x, y;
    s16 hp, inv, flash, hurt;
    u8 dir, aimdir, firing, moving;
    s16 anim, fire_cd, cast;
    u8 keys, seals, pulse, element, tier, has_stone;
    s16 pulse_cd, low_warned;
    u32 score;
    s16 chain, chain_t;
    // soulstone (p.5)
    u8 stone_state; s32 sx, sy; s16 stone_cd, stone_fire, block_cd;
    s16 kx, ky, kt;
    u8 dead; s16 dead_t;
} Player;
extern Player pl;

// play.c
void play_load_floor(int index);
void play_tick(u16 p1, u16 p2, u16 p1_edge);
void play_draw(void);
extern int floor_done, game_over, floor_index, world_no, floor_no;
extern int pressure, cam_x, cam_y, view_x, view_y;      // view: the camera the drawing uses (the same as cam on the console)
extern u32 play_ticks;
void say(const char *line);
void fx_add(int kind, s32 x, s32 y);
int  enemy_spawn(int type, s32 x, s32 y, int flags, int room);
int  eshot_add(int kind, s32 x, s32 y, int vx, int vy, int dmg);      // returns its index, or -1
void hurt_player(int dmg, s32 fromx, s32 fromy);
// A marked circle on the floor: flashes for warn ticks, then hurts anyone inside for live ticks. fx is the burst
// effect (255 none); spr, when not 0, is the first of six frames of something that rises there (roots, bones).
void zone_add(s32 x, s32 y, int r, int warn, int live, int dmg, int fx, int spr, int vx, int vy);
int  dir_from(int dx, int dy);
extern const s16 dir_vx[8], dir_vy[8];

// map.c
extern int tile_base, tile_page;
extern u8 cell[MAP_W * MAP_H], tile_gfx[MAP_W * MAP_H], flow[MAP_W * MAP_H];
extern int map_w, map_h;
void map_load(const FloorDef *f);
int  map_solid(int tx, int ty);
int  map_solid_px(s32 x, s32 y);
int  map_block(int tx, int ty);                           // stops a shot or a line of sight: solid, but not deep water
int  map_move(s32 *x, s32 *y, int dx, int dy, int r);      // slide a box of half-size r; returns 1 if blocked
void map_flow(int tx, int ty);
void map_draw(int camx, int camy);
void map_set(int tx, int ty, int kind);
void map_tile(int tx, int ty, int t);
int  map_los(s32 x0, s32 y0, s32 x1, s32 y1);

// boss.c
void boss_start(int n);
void boss_tick(void);
void boss_draw_list(void);
int  boss_hit(s32 x, s32 y, int r, int dmg2, int vx, int vy);    // returns 1 if the shot is used up
extern int boss_alive, boss_hp2, boss_hp2_max;
void draw_add(int y, int f, int x, int flip, int trans, u32 tint);

// snd.c
void snd_init(void);
void snd_play(int id);
void snd_tick(void);
void snd_heart(int bpm);
void snd_music(int on, int layers);
enum { S_SHOT, S_EMBER, S_STORM, S_ICE, S_VOID, S_VENOM, S_LIGHT, S_HIT, S_HIT2, S_DIE, S_GENBREAK, S_PICKUP, S_RUNE,
       S_DEPLOY, S_RECALL, S_PULSE, S_HURT, S_LOWHP, S_DOOR, S_SECRET, S_BOSSTELL, S_BOSSPHASE, S_BOSSDIE, S_VICTORY,
       S_HEART, S_SPAWN, S_UI, S_BREAK, S_COUNT };
#endif
