// Headless regression harness. Links the game modules without main.c, stands in for the
// SDL front end, plays every level with seeded pseudo-random input and prints one line of
// game state per frame. Diff the output of two builds to prove a refactor did not change
// gameplay:
//
//   make sim && ./sim > before.txt      (then change the code)
//   make sim && ./sim > after.txt && diff before.txt after.txt
//
// Columns: run, frame, state, level, lives, air, score, miner x/y/frame/mirror, NPC x/y/frame
// for each active NPC, high score, then a hash of the level's 512 tiles as they are drawn.
//
// Built with -DRENDER (make render) it draws every frame as main.c does, with SDL's dummy
// video driver, and prints run, frame and a hash of the 512x384 picture instead; it adds
// runs for the move between levels, the win, and game over. Diff its output before and
// after a change to the drawing code: ./render 300 > before.txt. SHOTS="run:frame ..."
// saves those frames as PNGs, in SHOTS_DIR or else the folder it was started from.

#include <SDL.h>
#include <SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/misc.h"
#include "../src/video.h"
#include "../src/game.h"
#include "../src/gamedata.h"
#include "assets.h"
#ifdef RENDER
#include "display.h"
#include "../src/hires.h"
#include "../src/replay.h"
#endif

EVENT           action = do_nothing;
EVENT           responder = do_nothing;
EVENT           ticker = do_nothing;
EVENT           drawer = do_nothing;
int             game_input = KEY_NONE;
int             video_sync = 0;
const COLOUR   *sys_border = &video_colour[0];

static u8       screen[WIDTH * HEIGHT];
static int      keys;
static int      border;

void do_nothing(void) {}
void do_quit(void) {}

void system_set_pixel(int point, int index) { screen[point] = (u8)index; }
void system_blit_surface(void *src, int x, int y) { (void)src; (void)x; (void)y; }
void system_border(int index) { border = index; }
int  system_poll_key(int key) { return key >= 0 && key < 32 && (keys >> key) & 1; }
int  system_is_key(int key) { return system_poll_key(key); }

static unsigned rng;

static unsigned next_rand(void) {
    rng = rng * 1103515245u + 12345u;
    return rng >> 16;
}

static unsigned hash(const u8 *p, int n) {
    unsigned h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

static const char *state_name(void) {
    if (game_is_gameover()) return "over";
    if (game_is_victory())  return "win";
    if (game_is_playing())  return "play";
    return "other";
}

#ifdef RENDER
// The title's piano keys move every 150 ms of SDL_GetTicks (audio.c), so the game's calls
// get this clock instead, which counts frames: the picture is then the same on every run.
// SDL's own calls to it are internal and unaffected.
static Uint32 renderFrames;

Uint32 SDL_GetTicks(void) {
    return renderFrames * 1000 / 60;
}

static Uint32      canvas[CANVAS_W * CANVAS_H];
static char        shotsDir[4096];

static void save_shot(const char *run, int frame) {
    const char *list = getenv("SHOTS");
    char       want[64], path[4200];

    snprintf(want, sizeof want, "%s:%d", run, frame);
    for (const char *p = list; p && (p = strstr(p, want)); p += strlen(want)) {
        if ((p == list || p[-1] == ' ') && (p[strlen(want)] == ' ' || p[strlen(want)] == '\0')) {
            snprintf(path, sizeof path, "%s/%s_%d.png", shotsDir, run, frame);
            display_save_png(path);
            return;
        }
    }
}

// Draws the frame as main.c does and prints a hash of the picture.
static void print_frame(const char *run, int frame) {
    renderFrames++;
    display_begin();
    hires_render();
    SDL_RenderReadPixels(display_renderer(), NULL, SDL_PIXELFORMAT_ARGB8888, canvas, CANVAS_W * 4);
    printf("%s %d C%08x\n", run, frame, hash((const u8 *)canvas, sizeof canvas));
    save_shot(run, frame);
}
#else
static void print_frame(const char *run, int frame) {
    MINER_RENDER m;
    NPC_RENDER   n[8];
    int          score, hi, i;

    miner_get_render_data(&m);
    npcs_get_render_data(n);
    game_get_scores(&score, &hi);

    printf("%s %d %s L%d lives%d air%d score%d border%d M%d,%d,%d,%d", run, frame, state_name(),
           game_level, game_lives, game_air, score, border, m.x, m.y, m.sprite_idx, m.mirror);
    for (i = 0; i < 8; i++) {
        if (n[i].active) printf(" N%d,%d,%d", n[i].x, n[i].y, n[i].frame);
    }
    {
        static int tiles[512 * 6];
        TILE_RENDER t;

        for (i = 0; i < 512; i++) {
            level_get_render_tile(i, &t);
            tiles[i * 6] = t.paper;
            tiles[i * 6 + 1] = t.ink;
            tiles[i * 6 + 2] = t.type;
            tiles[i * 6 + 3] = t.data;
            tiles[i * 6 + 4] = t.shape;
            tiles[i * 6 + 5] = t.slot;
        }
        printf(" hi%d T%08x\n", hi, hash((const u8 *)tiles, sizeof tiles));
    }
}
#endif

// One frame of the main loop in main.c. The render build also runs the replay and the
// status-bar messages (REC, SAVEn), which the sim's output does not cover.
static void step(void) {
    action();
    if (game_input != KEY_NONE) {
        responder();
        game_input = KEY_NONE;
    }
    ticker();
#ifdef RENDER
    replay_tick();
#endif
    drawer();
#ifdef RENDER
    replay_draw_osd();
    game_draw_save_osd();
#endif
}

// Plays one level with random held inputs; lives are topped up so deaths keep being tested.
static void play_level(int level, int frames) {
    char run[16];
    int  f, hold = 0;

    snprintf(run, sizeof run, "L%02d", level);
    rng = 1234u + (unsigned)level * 7919u;

    game_demo = 0;
    game_reset();
    game_level = level;
    game_draw_hud();
    game_action();

    for (f = 0; f < frames; f++) {
        if (hold-- <= 0) {
            static const int combos[] = {
                0, 1 << KEY_LEFT, 1 << KEY_RIGHT, 1 << KEY_JUMP,
                (1 << KEY_LEFT) | (1 << KEY_JUMP), (1 << KEY_RIGHT) | (1 << KEY_JUMP),
                1 << KEY_RIGHT, 1 << KEY_LEFT
            };
            keys = combos[next_rand() % 8];
            hold = 2 + (int)(next_rand() % 40);
        }
        if (game_lives < 2) game_lives = 9;
        step();
        print_frame(run, f);
    }
}

// Runs inside a scratch directory that links to the game data, so the config and save
// files the game writes never touch the real ones.
static char scratch_dir[] = "/tmp/mmsimXXXXXX";

static void remove_scratch_dir(void) {
    char cmd[64];
    snprintf(cmd, sizeof cmd, "rm -rf %s", scratch_dir);
    if (system(cmd) != 0) fprintf(stderr, "sim: cannot remove %s\n", scratch_dir);
}

static void enter_scratch_dir(void) {
    static const char *links[] = {"gfx", "sfx", "levels.json"};
    char cwd[4096], *dir = scratch_dir, src[4200];
    int  i;

    if (!getcwd(cwd, sizeof cwd) || !mkdtemp(dir) || chdir(dir) != 0) {
        fprintf(stderr, "sim: cannot create scratch directory\n");
        exit(1);
    }
    for (i = 0; i < 3; i++) {
        snprintf(src, sizeof src, "%s/%s", cwd, links[i]);
        if (symlink(src, links[i]) != 0) {
            fprintf(stderr, "sim: cannot link %s\n", src);
            exit(1);
        }
    }
    atexit(remove_scratch_dir);
}

#ifdef RENDER
// Runs the game from the current action with no keys held.
static void run_idle(const char *run, int frames) {
    int f;

    keys = 0;
    for (f = 0; f < frames; f++) {
        step();
        print_frame(run, f);
    }
}

// A key press, as main.c passes one to the responder.
static void press(int key) {
    game_input = key;
    responder();
    game_input = KEY_NONE;
}

// The screens random play does not reach: it rarely finishes a level, and lives are
// topped up.
static void play_screens(int frames) {
    int f;

    play_level(3, 60);
    action = trans_action;
    run_idle("trans", frames);          // the colour cycle, the air bonus, the next level

    play_level(num_levels - 1, 60);
    action = victory_action;
    run_idle("win", 600);               // the swordfish, then on to level 1

    play_level(5, 60);
    game_lives = 0;
    action = gameover_action;
    run_idle("over", 400);

    action = title_action;              // the menus: high scores, options, load
    run_idle("menus", 5);
    press(KEY_S);
    run_idle("scores", 5);
    for (f = 0; f < 4; f++) {           // the next pages, then back to the title
        press(KEY_ENTER);
        run_idle("scores2", 5);
    }
    press(KEY_O);
    run_idle("options", 10);
    press(KEY_DOWN);
    press(KEY_RIGHT);
    run_idle("options2", 10);
    press(KEY_ESCAPE);
    run_idle("menus2", 5);
    press(KEY_L);
    run_idle("load", 10);
    press(KEY_DOWN);
    run_idle("load2", 10);
    press(KEY_ESCAPE);
    run_idle("menus3", 5);

    play_level(3, 60);                  // "SAVE1", then REC, then its removal
    press(KEY_U);
    run_idle("saved", 30);
    press(KEY_R);
    run_idle("rec", 120);
    press(KEY_R);
    run_idle("recoff", 10);
}
#endif

int main(int argc, char *argv[]) {
    int frames = argc > 1 ? atoi(argv[1]) : 3000;
    int level, f;

#ifdef RENDER
    if (getenv("SHOTS_DIR")) snprintf(shotsDir, sizeof shotsDir, "%s", getenv("SHOTS_DIR"));
    else if (!getcwd(shotsDir, sizeof shotsDir)) shotsDir[0] = '\0';
#endif
    enter_scratch_dir();

#ifdef RENDER
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    SDL_Init(SDL_INIT_VIDEO);
    if (!display_open("render", 0, 1)) {
        fprintf(stderr, "render: no window: %s\n", SDL_GetError());
        return 1;
    }
#endif
    TTF_Init();
#ifdef RENDER
    hires_init();
#endif
    video_set_font(VIDEO_FONT_SMALL,       TTF_OpenFont("gfx/fonts/pixeldroidConsoleRegular.otf", 20));
    video_set_font(VIDEO_FONT_LARGE,       TTF_OpenFont("gfx/fonts/PressStart2P_400Regular.ttf", 9));
    video_set_font(VIDEO_FONT_TITLE,       TTF_OpenFont("gfx/fonts/MANICMINER-Regular.otf", 14));
    video_set_font(VIDEO_FONT_EXTRA_LARGE, TTF_OpenFont("gfx/fonts/MANICMINER-Regular.otf", 40));
    video_init();
    title_init();
    if (!game_data_load("levels.json")) {
        fprintf(stderr, "sim: levels.json: %s\n", game_data_error());
        return 1;
    }
#ifdef RENDER
    hires_check_sheets();
    if (asset_problems()[0] != '\0') {
        fprintf(stderr, "render: %s", asset_problems());
        return 1;
    }
#endif

    // Title screen and attract-mode demo with no input.
    action = loader_action;
#ifdef RENDER
    for (f = 0; f < 4000; f++) {       // long enough to reach the attract demo
#else
    for (f = 0; f < frames; f++) {
#endif
        step();
        print_frame("title", f);
    }

    for (level = 0; level < num_levels; level++) {
        play_level(level, frames);
    }
#ifdef RENDER
    play_screens(frames);
#endif
    return 0;
}
