// Headless regression harness. Links the game modules without main.c, stands in for the
// SDL front end, starts a game in every room with seeded pseudo-random input and prints one
// line of game state per frame. Diff the output of two builds to prove a refactor did not
// change gameplay:
//
//   make sim && ./sim > before.txt      (then change the code)
//   make sim && ./sim > after.txt && diff before.txt after.txt
//
// Columns: run, frame, room, lives, items left, mode, clock ticks, border, Willy
// x/y/tile/align/frame/dir/move/air/jump, rope segment, then a hash of the screen.
//
// Built with -DRENDER (make render) it draws every frame as main.c does, with SDL's dummy
// video driver, and prints run, frame and a hash of the 512x384 picture instead; it adds
// runs for the title, the attract demo, game over, pause and the toilet. Diff its output
// before and after a change to the drawing code: ./render 300 > before.txt

#include <SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../src/misc.h"
#include "../src/video.h"
#include "../src/audio.h"
#include "../src/game.h"
#include "../src/gamedata.h"
#include "assets.h"
#ifdef RENDER
#include "display.h"
#include "../src/hires.h"
#endif

EVENT           action = do_nothing;
EVENT           responder = do_nothing;
EVENT           ticker = do_nothing;
EVENT           drawer = do_nothing;
int             gameInput = KEY_NONE;
int             videoFlash = 0;

static u8       screen[WIDTH * HEIGHT];
static int      keys;
static int      border;
static TIMER    timerFlash;

void do_nothing(void) {}
void do_quit(void) {}

void system_set_pixel(int point, int index) { screen[point] = (u8)index; }
void system_border(int index) { border = index; }
int  system_is_key(int key) { return (keys >> key) & 1; }
int  system_is_joy_left(void) { return 0; }
int  system_is_joy_right(void) { return 0; }
int  system_is_joy_fire(void) { return 0; }

static unsigned rng;

static unsigned next_rand(void) {
    rng = rng * 1103515245u + 12345u;
    return rng >> 16;
}

int system_rnd(void) { return (int)next_rand(); }

static unsigned hash(const u8 *p, int n) {
    unsigned h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

#ifdef RENDER
static SDL_Texture *lowres;
static Uint32      canvas[CANVAS_W * CANVAS_H];

// With SHOTS set to a list of run:frame (as "title:100 R05:20"), saves those frames as
// PNGs named run_frame.png in SHOTS_DIR, or else the folder the check was started from.
static char startDir[4096];

static void save_shot(const char *run, int frame) {
    const char *list = getenv("SHOTS");
    char       want[64], path[4200];

    snprintf(want, sizeof want, "%s:%d", run, frame);
    for (const char *p = list; p && (p = strstr(p, want)); p += strlen(want)) {
        if ((p == list || p[-1] == ' ') && (p[strlen(want)] == ' ' || p[strlen(want)] == '\0')) {
            snprintf(path, sizeof path, "%s/%s_%d.png", startDir, run, frame);
            display_save_png(path);
            return;
        }
    }
}

// Draws the frame as main.c does and prints a hash of the picture.
static void print_frame(const char *run, int frame) {
    static const SDL_Rect whole = {0, 0, CANVAS_W, CANVAS_H};
    Uint32 *px;
    int    pitch, i;

    SDL_LockTexture(lowres, NULL, (void **)&px, &pitch);
    for (i = 0; i < WIDTH * HEIGHT; i++) {
        const COLOUR *c = &videoColour[screen[i]];
        px[i / WIDTH * (pitch / 4) + i % WIDTH] = 0xff000000u | (Uint32)c->r << 16 | (Uint32)c->g << 8 | c->b;
    }
    SDL_UnlockTexture(lowres);
    display_begin();
    SDL_RenderCopy(display_renderer(), lowres, NULL, &whole);
    hires_render();
    SDL_RenderReadPixels(display_renderer(), NULL, SDL_PIXELFORMAT_ARGB8888, canvas, CANVAS_W * 4);
    printf("%s %d C%08x\n", run, frame, hash((const u8 *)canvas, sizeof canvas));
    save_shot(run, frame);
}
#else
static void print_frame(const char *run, int frame) {
    MINER *m = &minerWilly;

    printf("%s %d R%d lives%d items%d mode%d clock%d border%d W%d,%d,%d,%d,%d,%d,%d,%d,%d rope%d S%08x\n",
           run, frame, gameLevel, gameLives, itemCount, gameMode, gameClockTicks, border,
           m->x, m->y, m->tile, m->align, m->frame, m->dir, m->move, m->air, m->jump,
           minerWillyRope, hash(screen, sizeof screen));
}
#endif

// One frame of the main loop in main.c, with no events. The render build also runs the
// audio update, which with no sound device ends each tune at once, so the screens that
// wait for their music (the loader's text, the title's ticker) are drawn.
static void step(void) {
#ifdef RENDER
    audio_update();
#endif
    action();
    ticker();
    drawer();
    videoFlash ^= timer_update(&timerFlash);
}

// Starts a game in the given room, as title.c's game_start() does for the start room,
// then plays it with random held inputs. When lives run low game_reset() starts a new game
// in place, so deaths keep being tested; simply topping up the lives would let every death
// slow the music further, until its tempo reaches 0, which a real game never can.
static void play_room(const char *run, int room, unsigned seed, int frames) {
    int f, hold = 0;

    rng = seed;

    video_pixel_fill(128 * WIDTH, 64 * WIDTH);
    game_reset();
    game_draw_status();
    gameLevel = room;
    itemCount = level_item_count();
    level_restore_items();
    miner_init();
    gameMode = GM_NORMAL;
    gamePaused = 0;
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
        if (gameLives < 2) game_reset();
        step();
        print_frame(run, f);
    }
}

// Runs inside a scratch directory that links to the game data, so the config and save
// files the game writes never touch the real ones.
static char scratch_dir[] = "/tmp/jswsimXXXXXX";

static void remove_scratch_dir(void) {
    char cmd[64];
    snprintf(cmd, sizeof cmd, "rm -rf %s", scratch_dir);
    if (system(cmd) != 0) fprintf(stderr, "sim: cannot remove %s\n", scratch_dir);
}

static void enter_scratch_dir(void) {
    static const char *links[] = {"gfx", "sfx", "levels.json"};
    char cwd[4096], src[4200];
    int  i;

    if (!getcwd(cwd, sizeof cwd) || !mkdtemp(scratch_dir) || chdir(scratch_dir) != 0) {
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
    gameInput = key;
    responder();
    gameInput = KEY_NONE;
}

// The screens random play does not reach.
static void play_screens(void) {
    action = title_action;
    run_idle("menus", 5);
    press(KEY_O);                   // options: move, change, back
    run_idle("options", 20);
    press(KEY_DOWN);
    press(KEY_RIGHT);
    run_idle("options2", 20);
    press(KEY_ESCAPE);
    run_idle("menus2", 5);
    press(KEY_L);                   // load: move, back
    run_idle("load", 20);
    press(KEY_DOWN);
    run_idle("load2", 20);
    press(KEY_ESCAPE);
    run_idle("menus3", 5);

    play_room("osd", 3, 55u, 40);   // "Saved in slot 1", then REC, then stop
    press(KEY_U);
    run_idle("saved", 30);
    press(KEY_R);
    run_idle("rec", 160);
    press(KEY_R);
    run_idle("recoff", 20);

    action = title_action;
    run_idle("title", 3000);        // the title's colour cycles and logo

    action = game_demo_action;
    run_idle("demo", 600);          // the attract demo: rooms in turn, no Willy

    action = gameover_action;
    run_idle("over", 300);

    play_room("pause", 5, 99u, 60);
    game_pause(1);
    run_idle("pause", 300);
    game_pause(0);

    play_room("toilet", THEBATHROOM, 7u, 30);
    gameMode = GM_TOILET;
    npcs_flush();
    gameClockTicks = 0;
    run_idle("toilet", 250);
}
#endif

int main(int argc, char *argv[]) {
    int  frames = argc > 1 ? atoi(argv[1]) : 2000;
    char run[16];
    int  room;

#ifdef RENDER
    if (getenv("SHOTS_DIR")) snprintf(startDir, sizeof startDir, "%s", getenv("SHOTS_DIR"));
    else if (!getcwd(startDir, sizeof startDir)) startDir[0] = '\0';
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
    lowres = SDL_CreateTexture(display_renderer(), SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                               WIDTH, HEIGHT);
#endif
    TTF_Init();
    video_init();
#ifdef RENDER
    hires_init();
#endif
    if (asset_problems()[0] != '\0') {
        fprintf(stderr, "sim: %s", asset_problems());
        return 1;
    }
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
    timer_set(&timerFlash, 25, TICKRATE * 8);

#ifdef RENDER
    action = loader_action;         // first, on a fresh screen, as in the game
    run_idle("loader", 300);        // then the title
#endif
    // A long game from the real start room, wandering between rooms.
    play_room("start", THEBATHROOM, 1234u, frames * 10);

    for (room = 0; room < 60; room++) {
        snprintf(run, sizeof run, "R%02d", room);
        play_room(run, room, 1234u + (unsigned)room * 7919u, frames);
    }
#ifdef RENDER
    play_screens();
#endif
    return 0;
}
