// Save-state and replay round trip. Plays into a room with seeded random input, then:
//   A: saves (U), starts recording (R), plays on and stops recording;
//   B: loads that save and plays the same input;
//   C: plays the replay back.
// B and C must show the same game state as A, frame for frame, after the frames it takes
// to set the room up again. Prints the room, the offset each matched at, and exits 1 if
// either never matches. The state compared is everything a save state holds except the
// inactivity count, which every key press resets: A presses U and R, B and C do not.
//
//   make roundtrip && ./roundtrip

#include <SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/misc.h"
#include "../src/video.h"
#include "../src/audio.h"
#include "../src/game.h"
#include "../src/gamedata.h"
#include "../src/savestate.h"
#include "../src/replay.h"
#include "assets.h"

EVENT           action = do_nothing;
EVENT           responder = do_nothing;
EVENT           ticker = do_nothing;
EVENT           drawer = do_nothing;
int             gameInput = KEY_NONE;
int             videoFlash = 0;

static u8       screen[WIDTH * HEIGHT];
static int      keys;
static TIMER    timerFlash;

void do_nothing(void) {}
void do_quit(void) {}

void system_set_pixel(int point, int index) { screen[point] = (u8)index; }
void system_border(int index) { (void)index; }
// as main.c does: a replay's keys while it plays
int  system_is_key(int key) { return replayMode == REPLAY_PLAYING ? replay_is_key(key) : (keys >> key) & 1; }
int  system_is_joy_left(void) { return 0; }
int  system_is_joy_right(void) { return 0; }
int  system_is_joy_fire(void) { return 0; }
int  system_rnd(void) { return 0; }

#define LEAD    200     // frames played before saving
#define RUN     400     // frames compared
#define SLACK   8       // most frames a load may take to set the room up
#define STATE   8192

static unsigned rng;

static unsigned next_rand(void) {
    rng = rng * 1103515245u + 12345u;
    return rng >> 16;
}

static int  input[RUN];
static char state[3][RUN + SLACK][STATE];
static int  slot_used;

// The game state: whether Willy is on a rope, then every line of a save state but the
// inactivity count.
static void get_state(char *out) {
    static SNAPSHOT s;
    char     *text = NULL, *line, *ctx;
    size_t   len = 0, used;
    FILE     *f = open_memstream(&text, &len);

    savestate_capture(&s);
    savestate_write(f, &s);
    fclose(f);
    used = (size_t)snprintf(out, STATE, "ropeon=%d\n", minerWillyRope);
    for (line = strtok_r(text, "\n", &ctx); line; line = strtok_r(NULL, "\n", &ctx)) {
        if (strncmp(line, "inactive=", 9)) used += (size_t)snprintf(out + used, STATE - used, "%s\n", line);
    }
    free(text);
}

// One frame of the main loop in main.c, with `key` pressed in it.
static void step(int key) {
    action();
    if (key != KEY_NONE && (gameInput = replay_input(key)) != KEY_NONE) {
        responder();
    }
    gameInput = KEY_NONE;
    replay_tick();
    ticker();
    drawer();
    replay_draw_osd();
    videoFlash ^= timer_update(&timerFlash);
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
        step(KEY_NONE);
        get_state(state[run][f]);
    }
}

// How many frames run matches run A for, `shift` frames later.
static int prefix(int run, int shift) {
    int f;

    for (f = 0; f < RUN && !strcmp(state[0][f], state[run][f + shift]); f++) ;
    return f;
}

// Where run parts from A at the offset that matches longest, and the lines that differ.
static void show_difference(const char *what, char name, int run, int best) {
    static char a[STATE], b[STATE];
    char        *la, *lb, *ca, *cb;
    int         s, f;

    if (best < 0) {
        for (s = best = 0; s <= SLACK; s++) {
            if (prefix(run, s) > prefix(run, best)) best = s;
        }
    }
    f = prefix(run, best);
    printf("  %s: offset %d, differs at frame %d:\n", what, best, f);
    strcpy(a, state[0][f]);
    strcpy(b, state[run][f + best]);
    for (la = strtok_r(a, "\n", &ca), lb = strtok_r(b, "\n", &cb); la && lb;
         la = strtok_r(NULL, "\n", &ca), lb = strtok_r(NULL, "\n", &cb)) {
        if (strcmp(la, lb)) printf("    A %.110s\n    %c %.110s\n", la, name, lb);
    }
}

static SNAPSHOT loaded;

static void load_start(void) {
    savestate_play(&loaded);
}

// As the title's load does: the game starts in the next frame's action.
static int load(void) {
    if (!savestate_load(slot_used, &loaded)) return 0;
    action = load_start;
    return 1;
}

static int round_trip(int room) {
    int lead[LEAD], f, load_at, replay_at;

    rng = 1234u + (unsigned)room * 7919u;
    random_keys(lead, LEAD);
    random_keys(input, RUN);

    // as the sim starts a room
    replay_stop();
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
    for (f = 0; f < LEAD; f++) {
        keys = lead[f];
        step(KEY_NONE);
    }
    if (gameLevel != room || gameLives < 1 || ticker == game_init_room) {
        printf("R%02d skipped: left the room or died before saving\n", room);
        return 1;
    }

    // A: U saves in slots 1, 2, ... in turn; R starts recording; replay_stop() ends it as
    // R would, which only works while the game takes keys (not while Willy dies)
    keys = 0;
    slot_used = slot_used % NUM_SLOTS + 1;
    savestate_delete(slot_used);
    step(KEY_U);
    step(KEY_R);
    if (!savestate_exists(slot_used) || replayMode != REPLAY_RECORDING) {
        printf("R%02d skipped: the game did not take U and R (Willy dying?)\n", room);
        replay_stop();
        return 1;
    }
    play(0, 0, 1);
    replay_stop();

    // B: the input starts once the room is set up again, so try each possible start
    for (load_at = 0; load_at <= SLACK; load_at++) {
        if (!load()) {
            printf("R%02d cannot load slot %d\n", room, slot_used);
            return 0;
        }
        play(1, load_at, 1);
        if (prefix(1, load_at) == RUN) break;
    }
    if (load_at > SLACK) load_at = -1;

    // C
    for (replay_at = 0; replay_at <= SLACK; replay_at++) {
        if (!replay_start_playback()) {
            printf("R%02d cannot load the replay\n", room);
            return 0;
        }
        play(2, 0, 0);
        if (prefix(2, replay_at) == RUN) break;
    }
    if (replay_at > SLACK) replay_at = -1;

    printf("R%02d load %d replay %d\n", room, load_at, replay_at);
    if (load_at < 0) {
        for (f = 1; f <= 3; f++) {
            load();
            play(1, f, 1);
            printf("  input from frame %d: ", f);
            show_difference("load", 'B', 1, f);
        }
    }
    if (replay_at < 0) {
        replay_start_playback();
        play(2, 0, 0);
        show_difference("replay", 'C', 2, -1);
    }
    return load_at >= 0 && replay_at >= 0;
}

static char scratch_dir[] = "/tmp/jswtripXXXXXX";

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
    int room, ok = 1;

    enter_scratch_dir();

    TTF_Init();
    video_init();
    if (asset_problems()[0] != '\0') {
        fprintf(stderr, "roundtrip: %s", asset_problems());
        return 1;
    }
    if (!game_data_load("levels.json")) {
        fprintf(stderr, "roundtrip: levels.json: %s\n", game_data_error());
        return 1;
    }
    timer_set(&timerFlash, 25, TICKRATE * 8);

    for (room = getenv("TRIP_ROOM") ? atoi(getenv("TRIP_ROOM")) : 0; room < 60; room += getenv("TRIP_ROOM") ? 60 : 5) {
        if (!round_trip(room)) ok = 0;
    }
    printf(ok ? "round trip ok\n" : "round trip FAILED\n");
    return ok ? 0 : 1;
}
