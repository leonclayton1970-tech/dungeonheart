// Dungeonheart, native build: the libretro core. RetroArch on the cabinet loads this in place of a console
// emulator; it gives the game the screen, the sound and the two sticks. The game's own loop (main() in
// src/main.c, built here as game_main) runs on a thread of its own and is let through one frame for each
// retro_run(): gfx_end() calls dh_frame_end(), which waits for the next one.
// API: libretro.h (https://github.com/libretro/RetroArch/blob/master/libretro-common/include/libretro.h)
#include "libretro.h"
#include "game.h"
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <sys/mman.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern u16 dh_fb[]; extern const u16 *dh_art;
void spu_mix(s16 *out, int frames); void gfx_stop(void);
int game_main(void);
static retro_video_refresh_t video_cb; static retro_environment_t env_cb; static retro_audio_sample_batch_t audio_cb;
static retro_input_poll_t poll_cb; static retro_input_state_t state_cb;
static sem_t sem_go, sem_done; static pthread_t game_th; static int started, quitting;
static u16 pads[2];
static FILE *tlog, *trace;
static void *map; static size_t map_len;

u16 pad_read(int port) { return pads[port & 1]; }
void dh_frame_end(void) { sem_post(&sem_done); sem_wait(&sem_go); if (quitting) pthread_exit(0); }
static void *game_thread(void *a) { (void)a; sem_wait(&sem_go); if (!quitting) game_main(); return 0; }

// The RetroPad button that each PlayStation button is, as the PCSX ReARMed core has it, so the cabinet's panel
// reaches the game the way it did through the emulator.
static u16 read_pad(int port) {
    static const struct { int id; u16 bit; } m[] = {
        { RETRO_DEVICE_ID_JOYPAD_B, PAD_CROSS }, { RETRO_DEVICE_ID_JOYPAD_A, PAD_CIRCLE }, { RETRO_DEVICE_ID_JOYPAD_Y, PAD_SQUARE },
        { RETRO_DEVICE_ID_JOYPAD_X, PAD_TRI }, { RETRO_DEVICE_ID_JOYPAD_L, PAD_L1 }, { RETRO_DEVICE_ID_JOYPAD_R, PAD_R1 },
        { RETRO_DEVICE_ID_JOYPAD_L2, PAD_L2 }, { RETRO_DEVICE_ID_JOYPAD_R2, PAD_R2 }, { RETRO_DEVICE_ID_JOYPAD_SELECT, PAD_SELECT },
        { RETRO_DEVICE_ID_JOYPAD_START, PAD_START }, { RETRO_DEVICE_ID_JOYPAD_UP, PAD_UP }, { RETRO_DEVICE_ID_JOYPAD_DOWN, PAD_DOWN },
        { RETRO_DEVICE_ID_JOYPAD_LEFT, PAD_LEFT }, { RETRO_DEVICE_ID_JOYPAD_RIGHT, PAD_RIGHT } };
    u16 v = 0;
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) if (state_cb(port, RETRO_DEVICE_JOYPAD, 0, m[i].id)) v |= m[i].bit;
    return v;
}

void retro_init(void) {}
void retro_deinit(void) { if (trace) { fclose(trace); trace = 0; } }
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
void retro_set_environment(retro_environment_t cb) { env_cb = cb; }
void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { state_cb = cb; }
void retro_get_system_info(struct retro_system_info *i) {
    memset(i, 0, sizeof *i); i->library_name = "Dungeonheart"; i->library_version = "native 1"; i->valid_extensions = "dh"; i->need_fullpath = true;
}
void retro_get_system_av_info(struct retro_system_av_info *i) {
    memset(i, 0, sizeof *i);
    i->geometry.base_width = i->geometry.max_width = 320 * ART_SCALE; i->geometry.base_height = i->geometry.max_height = 240 * ART_SCALE;
    i->geometry.aspect_ratio = 4.0f / 3.0f; i->timing.fps = 60.0; i->timing.sample_rate = 44100.0;
}
void retro_set_controller_port_device(unsigned p, unsigned d) { (void)p; (void)d; }
void retro_reset(void) {}
static void say_log(const char *s) { fprintf(stderr, "dungeonheart: %s\n", s); }
extern int music_wanted;
static char set_path[1024]; static int music_saved;
bool retro_load_game(const struct retro_game_info *g) {
    enum retro_pixel_format f = RETRO_PIXEL_FORMAT_RGB565;
    if (!env_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &f)) { say_log("the frontend cannot show 16-bit 5-6-5"); return false; }
    if (!g || !g->path) { say_log("no picture file given (dungeonheart.dh)"); return false; }
    int fd = open(g->path, O_RDONLY); struct stat st;
    if (fd < 0 || fstat(fd, &st) < 0 || st.st_size < 16) { say_log("cannot open the picture file"); return false; }
    map_len = st.st_size; map = mmap(0, map_len, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0); close(fd);
    if (map == MAP_FAILED) { say_log("cannot map the picture file"); return false; }
    const u8 *h = map; u32 stamp, n; memcpy(&stamp, h + 8, 4); memcpy(&n, h + 12, 4);
    if (memcmp(h, "DHART01", 8) || stamp != art_stamp || n != art_bytes || map_len < 16 + (size_t)n) {
        say_log("the picture file does not belong to this build of the game"); munmap(map, map_len); return false;
    }
    dh_art = (const u16 *)(h + 16);
    sem_init(&sem_go, 0, 0); sem_init(&sem_done, 0, 0); started = 0; quitting = 0;
    // The title screen's music switch is kept between plays in a one-character file beside the picture file.
    snprintf(set_path, sizeof set_path, "%s.settings", g->path);
    FILE *sf = fopen(set_path, "r"); if (sf) { int ch = fgetc(sf); if (ch == '0') music_wanted = 0; else if (ch == '1') music_wanted = 1; fclose(sf); }
    music_saved = music_wanted;
    return true;
}
bool retro_load_game_special(unsigned t, const struct retro_game_info *g, size_t n) { (void)t; (void)g; (void)n; return false; }
void retro_unload_game(void) {
    if (started) { quitting = 1; sem_post(&sem_go); pthread_join(game_th, 0); gfx_stop(); started = 0; }
    if (map && map != MAP_FAILED) munmap(map, map_len);
    map = 0;
}
// Test hooks, all off unless the variable is set: DH_START_FLOOR=n begins at floor n; DH_DEMO=1 presses the buttons
// itself (through the title, then walks and fires in a slow circle); DH_LOG=file writes, every ten seconds, how long
// the game took to work out and draw a frame and how evenly frames arrived.
// DH_TRACE=file writes one line a frame with a checksum of the game (state, tick, the Warden, every monster) and
// DH_SHOT=frame:file saves that frame as a PPM picture: with DH_DEMO these show that two builds, on two kinds of
// processor, work out and draw the same thing.
extern int start_floor, state;
static int demo, shot_at = -1; static const char *shot_path; static unsigned run_no;
static u32 fnv(u32 h, const void *p, int n) { const u8 *b = p; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static void after_frame(void) {
    if (trace) { u32 h = fnv(fnv(fnv(fnv(2166136261u, &state, 4), &play_ticks, 4), &pl, sizeof pl), enemies, sizeof enemies); fprintf(trace, "%u %08x\n", run_no, h); fflush(trace); }
    if ((int)run_no == shot_at) {
        FILE *f = fopen(shot_path, "wb"); int w = 320 * ART_SCALE, h = 240 * ART_SCALE;
        if (f) { fprintf(f, "P6 %d %d 255\n", w, h);
            for (int i = 0; i < w * h; i++) { u16 p = dh_fb[i]; u8 c[3] = { (u8)((p >> 11) * 255 / 31), (u8)(((p >> 5) & 63) * 255 / 63), (u8)((p & 31) * 255 / 31) }; fwrite(c, 1, 3, f); }
            fclose(f); }
    }
}
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }
static void hooks(void) {
    const char *e;
    if ((e = getenv("DH_START_FLOOR"))) start_floor = atoi(e);
    if ((e = getenv("DH_LOG"))) tlog = fopen(e, "a");
    demo = getenv("DH_DEMO") != 0;
    if ((e = getenv("DH_TRACE"))) trace = fopen(e, "w");
    if ((e = getenv("DH_SHOT"))) { shot_at = atoi(e); shot_path = strchr(e, ':'); if (shot_path) shot_path++; else shot_at = -1; }
}
static void demo_pads(void) {
    static const u16 walk[4] = { PAD_RIGHT, PAD_DOWN, PAD_LEFT, PAD_UP };
    unsigned f = run_no; pads[0] = pads[1] = 0;
    if ((f >= 60 && f < 64) || (f >= 100 && f < 104) || (f >= 150 && f < 154)) pads[0] = PAD_CROSS;
    else if (f >= 200) { pads[0] = walk[(f / 90) & 3]; pads[1] = walk[((f / 90) + 2) & 3]; if (f % 600 < 4) pads[0] |= PAD_CROSS; }
}
void retro_run(void) {
    static s16 audio[735 * 2];
    static double last, acc, mx, iv_acc, iv_mx; static int late, n;
    if (poll_cb) poll_cb();
    pads[0] = read_pad(0); pads[1] = read_pad(1);
    if (!started) { hooks(); pthread_create(&game_th, 0, game_thread, 0); started = 1; }
    if (demo) demo_pads();
    run_no++;
    double t0 = now_ms();
    sem_post(&sem_go); sem_wait(&sem_done);
    after_frame();
    if (music_wanted != music_saved) { FILE *sf = fopen(set_path, "w"); if (sf) { fputc(music_wanted ? '1' : '0', sf); fputc('\n', sf); fclose(sf); } music_saved = music_wanted; }
    if (tlog) {
        double t1 = now_ms(), d = t1 - t0, iv = last > 0 ? t0 - last : 0; last = t0;
        acc += d; if (d > mx) mx = d; iv_acc += iv; if (iv > iv_mx) iv_mx = iv; if (iv > 20.0) late++;
        if (++n == 600) {
            fprintf(tlog, "frames %u: game and drawing %.2f ms a frame (longest %.2f); frames arrived every %.2f ms = %.1f a second (longest gap %.2f, %d of 600 later than 20 ms)\n",
                    run_no, acc / n, mx, iv_acc / n, 1000.0 / (iv_acc / n), iv_mx, late);
            fflush(tlog); acc = mx = iv_acc = iv_mx = 0; late = n = 0;
        }
    }
    video_cb(dh_fb, 320 * ART_SCALE, 240 * ART_SCALE, 320 * ART_SCALE * 2);
    spu_mix(audio, 735);
    if (audio_cb) audio_cb(audio, 735);
}
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *d, size_t n) { (void)d; (void)n; return false; }
bool retro_unserialize(const void *d, size_t n) { (void)d; (void)n; return false; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned i, bool e, const char *c) { (void)i; (void)e; (void)c; }
// The test harness reads the game's variables by name: it is given the whole loaded module, and looks names up
// with nm (harness/host.py).
extern const char __ehdr_start[] __attribute__((visibility("hidden"))); extern char _end[] __attribute__((visibility("hidden")));
void *retro_get_memory_data(unsigned id) { return id == RETRO_MEMORY_SYSTEM_RAM ? (void *)__ehdr_start : 0; }
size_t retro_get_memory_size(unsigned id) { return id == RETRO_MEMORY_SYSTEM_RAM ? (size_t)(_end - __ehdr_start) : 0; }
