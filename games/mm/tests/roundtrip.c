// Save-state and replay round trip. Plays into a level with seeded random input, then:
//   A: saves (U), starts recording (R), plays on and stops recording;
//   B: loads that save and plays the same input;
//   C: plays the replay back.
// B and C must show the same game state as A, frame for frame, after the frames it takes
// to set the level up again. Prints the level, the offset each matched at, and exits 1 if
// either never matches.
//
//   make roundtrip && ./roundtrip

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
#include "../src/savestate.h"
#include "../src/replay.h"

EVENT           action = do_nothing;
EVENT           responder = do_nothing;
EVENT           ticker = do_nothing;
EVENT           drawer = do_nothing;
int             game_input = KEY_NONE;
int             video_sync = 0;
const COLOUR   *sys_border = &video_colour[0];

static u8       screen[WIDTH * HEIGHT];
static int      keys;

void do_nothing(void) {}
void do_quit(void) {}

void system_set_pixel(int point, int index) { screen[point] = (u8)index; }
void system_blit_surface(void *src, int x, int y) { (void)src; (void)x; (void)y; }
void system_border(int index) { (void)index; }
int  system_poll_key(int key) { return key >= 0 && key < 32 && (keys >> key) & 1; }
// as main.c does: a replay's keys while it plays
int  system_is_key(int key) { return replay_mode == REPLAY_PLAYING ? replay_is_key(key) : system_poll_key(key); }

#define LEAD    200     // frames played before saving
#define RUN     400     // frames compared
static int slot_used;

#define SLACK   8       // most frames a load may take to set the level up

static unsigned rng;

static unsigned next_rand(void) {
    rng = rng * 1103515245u + 12345u;
    return rng >> 16;
}

static int  input[RUN];
static char state[3][RUN + SLACK][512];

// The game state in one line: no screen, which a load redraws differently.
static void get_state(char *out) {
    MINER_RENDER m;
    NPC_RENDER   n[8];
    int          score, hi, i, len;

    miner_get_render_data(&m);
    npcs_get_render_data(n);
    game_get_scores(&score, &hi);
    len = snprintf(out, 512, "L%d lives%d air%d score%d M%d,%d,%d,%d", game_level, game_lives, game_air,
                   score, m.x, m.y, m.sprite_idx, m.mirror);
    for (i = 0; i < 8; i++) {
        if (n[i].active) len += snprintf(out + len, (size_t)(512 - len), " N%d,%d,%d", n[i].x, n[i].y, n[i].frame);
    }
}

static void step(void) {
    action();
    if (game_input != KEY_NONE) {
        responder();
        game_input = KEY_NONE;
    }
    ticker();
    replay_tick();
    drawer();
}

static void press(int key) {
    game_input = key;
    responder();
    game_input = KEY_NONE;
}

static void random_keys(int *out, int count) {
    static const int combos[] = {
        0, 1 << KEY_LEFT, 1 << KEY_RIGHT, 1 << KEY_JUMP,
        (1 << KEY_LEFT) | (1 << KEY_JUMP), (1 << KEY_RIGHT) | (1 << KEY_JUMP),
        1 << KEY_RIGHT, 1 << KEY_LEFT
    };
    int f, hold = 0, k = 0;

    for (f = 0; f < count; f++) {
        if (hold-- <= 0) {
            k = combos[next_rand() % 8];
            hold = 2 + (int)(next_rand() % 40);
        }
        out[f] = k;
    }
}

// Plays RUN + SLACK frames; input only once the first `skip` frames are past.
static void play(int run, int skip, int with_input) {
    int f;

    for (f = 0; f < RUN + SLACK; f++) {
        keys = with_input && f >= skip && f - skip < RUN ? input[f - skip] : 0;
        if (game_lives < 2) game_lives = 9;
        step();
        get_state(state[run][f]);
    }
}

// Whether run matches run A for all RUN frames, `shift` frames later.
static int matches(int run, int shift) {
    int f;

    for (f = 0; f < RUN && !strcmp(state[0][f], state[run][f + shift]); f++) ;
    return f == RUN;
}

static void show_difference(const char *what, int run, int shift) {
    int f;

    for (f = 0; f < RUN && !strcmp(state[0][f], state[run][f + shift]); f++) ;
    printf("  %s (offset %d) differs at %d:\n    %s\n    %s\n", what, shift, f, state[0][f], state[run][f + shift]);
}

// Loads the save as the title does; returns 0 if it cannot.
static int load(void) {
    game_demo = 0;
    game_draw_hud();
    game_reset();
    if (!savestate_load(slot_used)) return 0;
    npcs_version(0);
    game_action();
    return 1;
}

static int round_trip(int level) {
    int lead[LEAD], f, load_at, replay_at;

    rng = 1234u + (unsigned)level * 7919u;
    random_keys(lead, LEAD);
    random_keys(input, RUN);

    game_demo = 0;
    game_reset();
    game_level = level;
    game_draw_hud();
    game_action();
    for (f = 0; f < LEAD; f++) {
        keys = lead[f];
        if (game_lives < 2) game_lives = 9;
        step();
    }
    keys = 0;
    if (game_level != level || replay_mode != REPLAY_NONE) {
        printf("L%02d skipped: left the level before saving\n", level);
        replay_stop_recording();
        return 1;
    }

    // A: U saves in slots 1, 2, ... in turn; R starts recording; replay_stop_recording()
    // ends it as R would, which only works while the game takes keys
    slot_used = slot_used % NUM_SLOTS + 1;
    savestate_delete(slot_used);
    press(KEY_U);
    press(KEY_R);
    if (!savestate_exists(slot_used) || replay_mode != REPLAY_RECORDING) {
        printf("L%02d skipped: the game did not take U and R\n", level);
        replay_stop_recording();
        return 1;
    }
    play(0, 0, 1);
    replay_stop_recording();

    // B: the input starts once the level is set up again, so try each possible start
    for (load_at = 0; load_at <= SLACK; load_at++) {
        if (!load()) {
            printf("L%02d cannot load slot %d\n", level, slot_used);
            return 0;
        }
        play(1, load_at, 1);
        if (matches(1, load_at)) break;
    }
    if (load_at > SLACK) load_at = -1;

    // C
    for (replay_at = 0; replay_at <= SLACK; replay_at++) {
        if (!replay_load()) {
            printf("L%02d cannot load the replay\n", level);
            return 0;
        }
        replay_start_playback();
        play(2, 0, 0);
        if (matches(2, replay_at)) break;
    }
    if (replay_at > SLACK) replay_at = -1;

    printf("L%02d load %d replay %d\n", level, load_at, replay_at);
    if (load_at < 0) { if (!load()) return 0; play(1, 5, 1); show_difference("load", 1, 5); }
    if (replay_at < 0) { replay_load(); replay_start_playback(); play(2, 0, 0); show_difference("replay", 2, 5); }
    return load_at >= 0 && replay_at >= 0;
}

static char scratch_dir[] = "/tmp/mmtripXXXXXX";

static void remove_scratch_dir(void) {
    char cmd[64];
    snprintf(cmd, sizeof cmd, "rm -rf %s", scratch_dir);
    if (system(cmd) != 0) fprintf(stderr, "roundtrip: cannot remove %s\n", scratch_dir);
}

static void enter_scratch_dir(void) {
    static const char *links[] = {"gfx", "sfx", "levels.json"};
    char cwd[4096], src[4200];
    int  i;

    if (!getcwd(cwd, sizeof cwd) || !mkdtemp(scratch_dir) || chdir(scratch_dir) != 0) {
        fprintf(stderr, "roundtrip: cannot create scratch directory\n");
        exit(1);
    }
    for (i = 0; i < 3; i++) {
        snprintf(src, sizeof src, "%s/%s", cwd, links[i]);
        if (symlink(src, links[i]) != 0) {
            fprintf(stderr, "roundtrip: cannot link %s\n", src);
            exit(1);
        }
    }
    atexit(remove_scratch_dir);
}

int main(void) {
    static const int levels[] = {0, 3, 7, 12, 19, 20, 25, 33, 40, 47, 55, 60};
    int i, ok = 1;

    enter_scratch_dir();

    TTF_Init();
    video_set_font(VIDEO_FONT_SMALL,       TTF_OpenFont("gfx/fonts/pixeldroidConsoleRegular.otf", 20));
    video_set_font(VIDEO_FONT_LARGE,       TTF_OpenFont("gfx/fonts/PressStart2P_400Regular.ttf", 9));
    video_set_font(VIDEO_FONT_TITLE,       TTF_OpenFont("gfx/fonts/MANICMINER-Regular.otf", 14));
    video_set_font(VIDEO_FONT_EXTRA_LARGE, TTF_OpenFont("gfx/fonts/MANICMINER-Regular.otf", 40));
    video_init();
    title_init();
    if (!game_data_load("levels.json")) {
        fprintf(stderr, "roundtrip: levels.json: %s\n", game_data_error());
        return 1;
    }
    for (i = 0; i < (int)(sizeof levels / sizeof levels[0]); i++) {
        if (!round_trip(levels[i])) ok = 0;
    }
    printf(ok ? "round trip ok\n" : "round trip FAILED\n");
    return ok ? 0 : 1;
}
