#include <stdio.h>

#include "misc.h"
#include "game.h"
#include "video.h"
#include "savestate.h"
#include "replay.h"
#include "frames.h"
#include "record.h"
#include "hires.h"

// A replay is the snapshot taken when recording started, then the keys the game polls
// (left, right, jump) in each frame after it.

#define REPLAY_FILE "replay.dat"
#define BIT_LEFT    1
#define BIT_RIGHT   2
#define BIT_JUMP    4

int replay_mode = REPLAY_NONE;

static SNAPSHOT start;
static FRAMES   frames;
static int      play_tick = 0;
static int      tick_bits = 0;

static int sample_bits() {
    return (system_poll_key(KEY_LEFT)  ? BIT_LEFT  : 0)
         | (system_poll_key(KEY_RIGHT) ? BIT_RIGHT : 0)
         | (system_poll_key(KEY_JUMP)  ? BIT_JUMP  : 0);
}

void replay_tick(void) {
    if (replay_mode == REPLAY_RECORDING) {
        frames_push(&frames, sample_bits());
    } else if (replay_mode == REPLAY_PLAYING) {
        if (play_tick < frames.count) {
            tick_bits = frames.value[play_tick++];
        } else {
            replay_mode = REPLAY_NONE;
        }
    }
}

int replay_is_key(int key) {
    if (key == KEY_LEFT)  return (tick_bits & BIT_LEFT)  ? 1 : 0;
    if (key == KEY_RIGHT) return (tick_bits & BIT_RIGHT) ? 1 : 0;
    if (key == KEY_JUMP)  return (tick_bits & BIT_JUMP)  ? 1 : 0;
    return 0;
}

void replay_stop_recording(void) {
    if (replay_mode == REPLAY_RECORDING) {
        replay_mode = REPLAY_NONE;
        replay_save();
    }
}

void replay_toggle_r(void) {
    if (replay_mode == REPLAY_RECORDING) {
        replay_mode = REPLAY_NONE;
        replay_save();
    } else if (replay_mode == REPLAY_PLAYING) {
        replay_mode = REPLAY_NONE;
        frames_clear(&frames);
    } else {
        replay_start_recording();
    }
}

// Snapshots the game before a run begins so playback can restore exact starting conditions.
void replay_start_recording(void) {
    frames_clear(&frames);
    play_tick = 0;
    tick_bits = 0;
    replay_mode = REPLAY_RECORDING;
    savestate_capture(&start);
}

// Starts the game from the recording's snapshot, then drives the miner from its input.
void replay_start_playback(void) {
    game_demo = 0;
    game_reset();
    savestate_start(&start);
    video_pixel_fill(0, WIDTH * HEIGHT, 0);
    game_draw_hud();
    replay_mode = REPLAY_PLAYING;
    play_tick = 0;
    tick_bits = 0;
    game_action();
}

static int osd_red;     // "REC" was last written in red, not black

void replay_draw_osd(void) {
    static int prev_mode  = REPLAY_NONE;
    static int osd_counter = 0;

    if (replay_mode == REPLAY_RECORDING) {
        u8 ink = ((osd_counter / 25) % 2 == 0) ? C_RED : C_BLACK;
        video_write_f(SCORE / WIDTH, 112, ink, "REC", VIDEO_FONT_LARGE);
        osd_red = ink == C_RED;
        osd_counter++;
    } else {
        if (prev_mode != REPLAY_NONE) {
            video_write_f(SCORE / WIDTH, 112, C_BLACK, "REC", VIDEO_FONT_LARGE);
            osd_red = 0;
        }
        osd_counter = 0;
    }

    prev_mode = replay_mode;
}

void replay_render_osd(void) {
    if (osd_red)
        hires_write(SCORE / WIDTH, 112, C_RED, "REC", VIDEO_FONT_LARGE);
}

void replay_save(void) {
    FILE *f;

    if (frames.count == 0) return;
    f = fopen(REPLAY_FILE, "w");
    if (!f) return;
    savestate_write(f, &start);
    frames_write(f, &frames);
    fclose(f);
}

int replay_has_buffer(void) {
    return frames.count > 0;
}

int replay_exists(void) {
    return record_file_exists(REPLAY_FILE);
}

void replay_delete(void) {
    remove(REPLAY_FILE);
    frames_clear(&frames);
    replay_mode = REPLAY_NONE;
}

// Reads replay.dat, ready to play. Returns 0 if it is missing or damaged.
int replay_load(void) {
    FILE *f = fopen(REPLAY_FILE, "r");
    int  ok;

    if (!f) return 0;
    ok = savestate_read(f, &start) && frames_read(f, &frames);
    fclose(f);
    if (!ok) frames_clear(&frames);
    return frames.count > 0;
}
