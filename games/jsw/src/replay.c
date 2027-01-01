#include <stdio.h>

#include "misc.h"
#include "video.h"
#include "game.h"
#include "savestate.h"
#include "replay.h"
#include "frames.h"
#include "record.h"
#include "hires.h"

// A replay is the snapshot taken when recording started, then an entry per frame: the
// keys the game polls (left, right, jump) and up to two keys pressed in that frame, which
// the responders saw. Keys that would save, record or leave are kept only as "a key was
// pressed", which is what the game's inactivity count needs. A third key pressed within
// the same 1/60 s is not kept.

#define REPLAY_FILE     "replay.dat"
#define BIT_LEFT        1
#define BIT_RIGHT       2
#define BIT_JUMP        4
#define TOUCH           (KEY_NONE + 1)
#define EVENT_BITS      7
#define OSD_POS         (139 * WIDTH + 216)

int             replayMode = REPLAY_NONE;

static SNAPSHOT start;
static FRAMES   frames;
static int      framePos;
static int      events[2], eventCount;
static int      keys;           // playback: the keys of this frame
static int      osdShown;
static char     *osdText;       // what it last wrote

void replay_start_recording() {
    savestate_capture(&start);
    frames_clear(&frames);
    eventCount = 0;
    replayMode = REPLAY_RECORDING;
}

static void save_file() {
    FILE    *f = fopen(REPLAY_FILE, "w");

    if (!f) return;
    savestate_write(f, &start);
    frames_write(f, &frames);
    fclose(f);
}

// Ends recording, saving the replay, or playback. Leaving the game for the title does too.
void replay_stop() {
    if (replayMode == REPLAY_RECORDING) {
        save_file();
    }
    replayMode = REPLAY_NONE;
}

static void play_action() {
    savestate_play(&start);
    framePos = 0;
    keys = 0;
    replayMode = REPLAY_PLAYING;
}

// Reads replay.dat and starts playing it. Returns 0 if it is missing or damaged.
int replay_start_playback() {
    FILE    *f = fopen(REPLAY_FILE, "r");
    int     ok;

    if (!f) return 0;
    ok = savestate_read(f, &start) && frames_read(f, &frames);
    fclose(f);
    if (!ok) return 0;

    action = play_action;
    return 1;
}

// Every key pressed goes through here. While a replay plays, the player's keys are not
// used: R or Escape ends it. While recording, the key is kept for this frame.
int replay_input(int input) {
    if (replayMode == REPLAY_PLAYING) {
        if (input == KEY_R || input == KEY_ESCAPE) {
            replayMode = REPLAY_NONE;
            action = title_action;
        }
        return KEY_NONE;
    }
    if (replayMode == REPLAY_RECORDING && eventCount < 2) {
        events[eventCount++] = input == KEY_R || input == KEY_U || input == KEY_ESCAPE ? TOUCH : input;
    }
    return input;
}

// Once a frame, after the keys and before the ticker: records the frame, or plays it back.
void replay_tick() {
    int value, i, event;

    if (replayMode == REPLAY_RECORDING) {
        value = (system_is_key(KEY_LEFT) || system_is_joy_left() ? BIT_LEFT : 0) |
                (system_is_key(KEY_RIGHT) || system_is_joy_right() ? BIT_RIGHT : 0) |
                (system_is_key(KEY_JUMP) || system_is_joy_fire() ? BIT_JUMP : 0);
        for (i = 0; i < eventCount; i++) {
            value |= (events[i] + 1) << (3 + i * EVENT_BITS);
        }
        frames_push(&frames, value);
        eventCount = 0;
    } else if (replayMode == REPLAY_PLAYING) {
        if (savestate_pending()) {
            return;     // the frame that sets the room up, before recording's first frame
        }
        if (framePos == frames.count) {
            replayMode = REPLAY_NONE;
            action = title_action;
            return;
        }
        value = frames.value[framePos++];
        keys = value & 7;
        for (i = 0; i < 2; i++) {
            event = (value >> (3 + i * EVENT_BITS) & ((1 << EVENT_BITS) - 1)) - 1;
            if (event == TOUCH) {
                game_input_seen();
            } else if (event >= 0) {
                gameInput = event;
                responder();
            }
        }
        gameInput = KEY_NONE;
    }
}

int replay_is_key(int key) {
    return (key == KEY_LEFT && keys & BIT_LEFT) || (key == KEY_RIGHT && keys & BIT_RIGHT) ||
           (key == KEY_JUMP && keys & BIT_JUMP);
}

// "REC" (flashing) or "REPLAY" in the status bar.
void replay_draw_osd() {
    if (replayMode == REPLAY_RECORDING) {
        osdText = videoFlash ? "\x1\x0\x2\x2" "REC   " : "\x1\x0\x2\x0" "REC   ";
        video_write(OSD_POS, osdText);
        osdShown = 1;
    } else if (replayMode == REPLAY_PLAYING) {
        osdText = "\x1\x0\x2\x4" "REPLAY";
        video_write(OSD_POS, osdText);
        osdShown = 1;
    } else if (osdShown) {
        int row;

        for (row = 0; row < 8; row++) {
            video_pixel_fill(OSD_POS + row * WIDTH, WIDTH - 216);
        }
        osdShown = 0;
    }
}

void replay_render_osd() {
    if (osdShown) {
        hires_write(OSD_POS % WIDTH, OSD_POS / WIDTH, 0x0, 0x7, osdText);
    }
}

int replay_exists() {
    return record_file_exists(REPLAY_FILE);
}

void replay_delete() {
    remove(REPLAY_FILE);
}
