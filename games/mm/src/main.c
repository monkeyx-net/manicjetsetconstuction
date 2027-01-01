#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "misc.h"
#include "video.h"
#include "audio.h"
#include "replay.h"
#include "savestate.h"
#include "game.h"
#include "gamedata.h"
#include "hires.h"
#include "assets.h"
#include "input.h"
#include "loop.h"
#include "display.h"

const COLOUR                *sys_border = &video_colour[0];

static int                  game_running   = 1;
static int                  start_fullscreen = -1;    // -1: as last time
static int                  window_scale     = 0;     // 0: as last time, or to suit the desktop
static const char          *screenshot_path = NULL;
static int                  screenshot_frames = 0;
static int                  no_sticks      = 0;

int                         game_input;

int                         video_sync = 0;

EVENT                       action = loader_action;
EVENT                       responder = do_nothing;
EVENT                       ticker = do_nothing;
EVENT                       drawer = do_nothing;

void do_nothing() {
}

void do_quit() {
    game_running = 0;
    drawer = do_nothing;
    ticker = do_nothing;
}

int system_poll_key(int key) {
    return input_key_held(key) || input_pad_held(key);
}

int system_is_key(int key) {
    if (replay_mode == REPLAY_PLAYING) {
        return replay_is_key(key);
    }
    return system_poll_key(key);
}

// Polls one SDL event and translates keyboard and controller input to internal KEY_* constants;
// fullscreen toggle and window resize are handled as side-effects.
static int system_get_event() {
    SDL_Event   event;

    game_input = KEY_NONE;

    if (SDL_PollEvent(&event) == 0) {
        return 0;
    }

    if (event.type == SDL_QUIT) {
        do_quit();
    }

    if (event.type == SDL_WINDOWEVENT &&
        event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
        display_resized();
        return 1;
    }

    if (input_is_fullscreen_toggle(&event)) {
        display_toggle_fullscreen();
        return 1;
    }

    if (input_is_scale_mode_key(&event)) {
        display_next_scale_mode();
        return 1;
    }

    game_input = input_event(&event);
    return 1;
}

void system_border(int index) {
    sys_border = &video_colour[index];
}

static void main_loop_iteration(void);

// Loads the levels and checks every asset the game needs. If anything is missing or wrong,
// shows what and returns 0: the game does not run with parts of it missing. The settings
// are read once the levels are there, since they hold a high score for each level.
static int game_ready(const char *levels_path) {
    char message[2400];

    if (!game_data_load(levels_path)) {
        snprintf(message, sizeof message, "levels.json: %s", game_data_error());
    } else {
        hires_check_sheets();
        if (asset_problems()[0] == '\0') {
            game_config_load();
            return 1;
        }
        snprintf(message, sizeof message, "%s", asset_problems());
    }
    SDL_Log("Cannot start: %s", message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Manic Miner cannot start", message, display_window());
    return 0;
}

#ifdef __EMSCRIPTEN__
// The game cannot run without its levels, so it only starts once levels.json has loaded.
static void EmLevelsOk(void *arg, void *buf, int size) {
    (void)arg;
    FILE *f = fopen("/levels_live.json", "wb");
    if (f) { fwrite(buf, 1, (size_t)size, f); fclose(f); }
    if (!game_ready("/levels_live.json")) return;
    emscripten_set_main_loop(main_loop_iteration, TICKRATE, 1);    // 60 ticks a second whatever the display's rate
}

static void EmLevelsErr(void *arg) {
    (void)arg;
    SDL_Log("Cannot download levels.json");
}
#endif

// Runs all pending game ticks (action/input/ticker/drawer) in a timer-gated loop,
// then presents hi-res or standard render to the SDL renderer.
static void main_loop_iteration(void) {
    int frame;

    if (!game_running) {
#ifdef __EMSCRIPTEN__
        emscripten_cancel_main_loop();
#endif
        return;
    }

    frame = loop_ticks_due(TICKRATE);
    if (frame == 0) {
        return;
    }

    while (frame--) {
        action();

        while (system_get_event()) {
            if (game_input != KEY_NONE) {
                responder();
            }
        }

        ticker();
        replay_tick();
        drawer();
        replay_draw_osd();
        game_draw_save_osd();

        video_sync = 0;
        if (screenshot_path && screenshot_frames > 0) screenshot_frames--;
    }

    display_begin();
    hires_render();

    if (game_config_show_fps)
        hires_draw_fps_overlay();

    if (screenshot_path && screenshot_frames == 0) {
        display_save_png(screenshot_path);
        game_running = 0;
    }

    display_present(sys_border->r, sys_border->g, sys_border->b);
}

int main(int argc, char *argv[]) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [OPTIONS]\n\n"
                   "Options:\n"
                   "  -h, --help                Show this help message and exit\n"
                   "  -w, --window              Start in a window\n"
                   "  -f, --fullscreen          Start fullscreen\n"
                   "  -s, --scale N             Window N times 512x384, 1-4 (implies --window)\n"
                   "      --screenshot PATH     Save a PNG of the picture after 400 frames and exit\n"
                   "      --screenshot-after N  ... after N frames instead\n"
                   "  -ns, --nosticks           Disable game controller / joystick support\n"
                   "\nWithout -w, -f or -s the window is as it was last time.\n"
                   "F11 or Alt+Enter switches between window and fullscreen; F10 switches the\n"
                   "scaling between whole multiples, fit, and sharp fit.\n",
                   argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--window") == 0 || strcmp(argv[i], "-w") == 0) {
            start_fullscreen = 0;
        } else if (strcmp(argv[i], "--fullscreen") == 0 || strcmp(argv[i], "-f") == 0) {
            start_fullscreen = 1;
        } else if ((strcmp(argv[i], "--scale") == 0 || strcmp(argv[i], "-s") == 0) && i + 1 < argc) {
            int s = atoi(argv[++i]);
            if (s >= 1 && s <= 4) { window_scale = s; start_fullscreen = 0; }
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
            if (screenshot_frames == 0) screenshot_frames = 400;
            start_fullscreen = 0;
        } else if (strcmp(argv[i], "--screenshot-after") == 0 && i + 1 < argc) {
            screenshot_frames = atoi(argv[++i]);
            if (screenshot_frames < 1) screenshot_frames = 1;
        } else if (strcmp(argv[i], "--nosticks") == 0 || strcmp(argv[i], "-ns") == 0) {
            no_sticks = 1;
        }
    }

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | (no_sticks ? 0 : SDL_INIT_GAMECONTROLLER));
    TTF_Init();

    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
#ifdef __EMSCRIPTEN__
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
#endif

    display_load_settings("gameconfig.dat");
    if (!display_open("Manic Miner", start_fullscreen, window_scale)) {
        SDL_Log("Cannot open a window: %s", SDL_GetError());
        return 1;
    }

    IMG_Init(IMG_INIT_PNG);
    title_init();
    hires_init();
    audio_init();

    SDL_ShowCursor(SDL_DISABLE);

    input_init(!no_sticks);

    replay_load();

#ifdef __EMSCRIPTEN__

    emscripten_async_wget_data("levels.json", NULL, EmLevelsOk, EmLevelsErr);
#else
    int levels_loaded = game_ready("levels.json");
    if (!levels_loaded) game_running = 0;
    loop_start();
    while (game_running) {
        main_loop_iteration();
    }
    if (levels_loaded) game_config_save();     // the display settings with the rest

    input_quit();
    audio_quit();
    hires_quit();
    IMG_Quit();
    TTF_Quit();
    display_close();

    SDL_Quit();

    if (!levels_loaded) return 1;
#endif
    return 0;
}
