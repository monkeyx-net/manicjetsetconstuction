#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "misc.h"
#include "video.h"
#include "audio.h"
#include "gamedata.h"
#include "hires.h"
#include "assets.h"
#include "savestate.h"
#include "replay.h"
#include "input.h"
#include "loop.h"
#include "display.h"

static SDL_Renderer         *sdlRenderer;
static SDL_Texture          *sdlTexture;
static SDL_Surface          *sdlSurface;
static const SDL_Rect       canvasRect = {0, 0, CANVAS_W, CANVAS_H};

const COLOUR                *sysBorder = &videoColour[0];

static int                  gameRunning = 1;
static int                  startFullscreen = -1;    // -1: as last time
static int                  windowScale = 0;        // 0: as last time, or to suit the desktop
static int                  noSticks = 0;
static const char           *screenshotPath = NULL;
static int                  screenshotFrames = 0;

static TIMER                timerFlash;

int                         gameInput;

int                         videoFlash = 0;

EVENT                       action = loader_action;
EVENT                       responder = do_nothing;
EVENT                       ticker = do_nothing;
EVENT                       drawer = do_nothing;

void do_nothing() {
}

void do_quit() {
    gameRunning = 0;
    drawer = do_nothing;
    ticker = do_nothing;
}

void system_set_pixel(int point, int index) {
    Uint8   *pixel = (Uint8 *)sdlSurface->pixels;

    pixel += (point / WIDTH) * sdlSurface->pitch;
    pixel += (point & 255) * sdlSurface->format->BytesPerPixel;

    *pixel++ = videoColour[index].b;
    *pixel++ = videoColour[index].g;
    *pixel++ = videoColour[index].r;
}

int system_is_joy_left() {
    if (replayMode == REPLAY_PLAYING) return 0;
    return input_pad_held(KEY_LEFT);
}

int system_is_joy_right() {
    if (replayMode == REPLAY_PLAYING) return 0;
    return input_pad_held(KEY_RIGHT);
}

int system_is_joy_fire() {
    if (replayMode == REPLAY_PLAYING) return 0;
    return input_pad_held(KEY_JUMP);
}

int system_is_key(int key) {
    if (replayMode == REPLAY_PLAYING) {
        return replay_is_key(key);
    }
    return input_key_held(key);
}

int system_rnd() {
    return rand();
}

void system_border(int index) {
    sysBorder = &videoColour[index];
}

// Loads the levels and checks every asset the game needs. If anything is missing or wrong,
// shows what and returns 0: the game does not run with parts of it missing.
static int game_ready(const char *levels) {
    char message[2400];

    if (!game_data_load(levels)) {
        snprintf(message, sizeof message, "levels.json: %s", game_data_error());
    } else {
        hires_check_sheets();
        if (asset_problems()[0] == '\0') return 1;
        snprintf(message, sizeof message, "%s", asset_problems());
    }
    SDL_Log("Cannot start: %s", message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Jet Set Willy cannot start", message, display_window());
    return 0;
}

// Polls one event and turns keys and controller buttons into gameInput. The window size
// and the display keys (F11, Alt+Enter, F10) are handled here.
static int system_get_event() {
    SDL_Event   event;

    gameInput = KEY_NONE;

    if (SDL_PollEvent(&event) == 0) {
        return 0;
    }

    if (event.type == SDL_QUIT) {
        do_quit();
        return 1;
    }

    if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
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

    gameInput = input_event(&event);
    return 1;
}

// Runs the frames due (action, input, ticker, drawer), then draws the low-res screen with
// the hi-res playfield over it.
static void main_loop_iteration() {
    int frame;

#ifdef __EMSCRIPTEN__
    if (!gameRunning) {
        emscripten_cancel_main_loop();
        return;
    }
#endif
    // nothing has changed: loop_ticks_due slept until the next tick, no need to draw again
    frame = loop_ticks_due(TICKRATE);
    if (frame == 0) {
        return;
    }

    if (screenshotPath) {
        screenshotFrames -= frame;
    }

    SDL_LockTextureToSurface(sdlTexture, NULL, &sdlSurface);

    while (frame--) {
        audio_update();
        action();

        while (system_get_event()) {
            if (gameInput != KEY_NONE && (gameInput = replay_input(gameInput)) != KEY_NONE) {
                responder();
            }
        }

        replay_tick();
        ticker();
        drawer();
        replay_draw_osd();

        videoFlash ^= timer_update(&timerFlash);
    }

    SDL_UnlockTexture(sdlTexture);

    display_begin();
    SDL_RenderCopy(sdlRenderer, sdlTexture, NULL, &canvasRect);
    hires_render(sdlRenderer, &canvasRect);

    if (screenshotPath && screenshotFrames <= 0) {
        display_save_png(screenshotPath);
        do_quit();
    }

    display_present(sysBorder->r, sysBorder->g, sysBorder->b);
}

#ifdef __EMSCRIPTEN__
// The game only starts once levels.json has been fetched (so the editor can swap it).
static void levels_loaded(void *arg, void *buf, int size) {
    FILE *f = fopen("/levels_live.json", "wb");

    (void)arg;
    if (f) {
        fwrite(buf, 1, (size_t)size, f);
        fclose(f);
    }
    if (game_ready("/levels_live.json")) {
        // 60 frames a second whatever the display's refresh rate
        emscripten_set_main_loop(main_loop_iteration, TICKRATE, 1);
    }
}

static void levels_failed(void *arg) {
    (void)arg;
    SDL_Log("Cannot download levels.json");
}
#endif

static int usage(const char *name) {
    printf("Usage: %s [OPTIONS]\n\n"
           "Options:\n"
           "  -h,  --help              Show this help and exit\n"
           "  -w,  --window            Start in a window\n"
           "  -f,  --fullscreen        Start fullscreen\n"
           "  -s,  --scale N           Window N times 512x384, 1-4 (implies --window)\n"
           "       --screenshot PATH   Save a PNG of the picture after 400 frames and exit\n"
           "                           (implies --window)\n"
           "       --screenshot-after N  ... after N frames instead\n"
           "  -ns, --nosticks          Disable game controller support\n"
           "\nWithout -w, -f or -s the window is as it was last time.\n"
           "F11 or Alt+Enter switches between window and fullscreen; F10 switches the\n"
           "scaling between whole multiples, fit, and sharp fit.\n", name);
    return 0;
}

int main(int argc, char *argv[]) {
    int             i;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            return usage(argv[0]);
        } else if (!strcmp(argv[i], "-w") || !strcmp(argv[i], "--window")) {
            startFullscreen = 0;
        } else if (!strcmp(argv[i], "-f") || !strcmp(argv[i], "--fullscreen")) {
            startFullscreen = 1;
        } else if ((!strcmp(argv[i], "-s") || !strcmp(argv[i], "--scale")) && i + 1 < argc) {
            int s = atoi(argv[++i]);
            if (s >= 1 && s <= 4) {
                windowScale = s;
                startFullscreen = 0;
            }
        } else if (!strcmp(argv[i], "--screenshot") && i + 1 < argc) {
            screenshotPath = argv[++i];
            if (screenshotFrames == 0) screenshotFrames = 400;
            startFullscreen = 0;
        } else if (!strcmp(argv[i], "--screenshot-after") && i + 1 < argc) {
            screenshotFrames = atoi(argv[++i]);
            if (screenshotFrames < 1) screenshotFrames = 1;
        } else if (!strcmp(argv[i], "-ns") || !strcmp(argv[i], "--nosticks")) {
            noSticks = 1;
        } else {
            fprintf(stderr, "%s: unknown option %s (try --help)\n", argv[0], argv[i]);
            return 1;
        }
    }

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | (noSticks ? 0 : SDL_INIT_GAMECONTROLLER));

    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");

#ifdef __EMSCRIPTEN__
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
#endif
    display_load_settings(CONFIG_FILE);
    if (!display_open("Jet-Set Willy", startFullscreen, windowScale)) {
        SDL_Log("Cannot open a window: %s", SDL_GetError());
        return 1;
    }
    sdlRenderer = display_renderer();
    sdlTexture = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, WIDTH, HEIGHT);

    SDL_ShowCursor(SDL_DISABLE);

    TTF_Init();
    video_init();
    audio_init();
    IMG_Init(IMG_INIT_PNG);
    hires_init(sdlRenderer);

    input_init(!noSticks);

    srand(time(NULL));

    game_config_load();

    timer_set(&timerFlash, 25, TICKRATE * 8);

#ifdef __EMSCRIPTEN__
    emscripten_async_wget_data("levels.json", NULL, levels_loaded, levels_failed);
    return 0;
#else
    if (!game_ready("levels.json")) {
        gameRunning = 0;
    } else {
        loop_start();
        while (gameRunning) {
            main_loop_iteration();
        }
        game_config_save();     // the display settings with the rest
    }
#endif

    audio_quit();
    hires_quit();
    IMG_Quit();
    TTF_Quit();
    input_quit();

    SDL_DestroyTexture(sdlTexture);
    display_close();

    SDL_Quit();

    return asset_problems()[0] == '\0' && !game_data_error()[0] ? 0 : 1;
}
