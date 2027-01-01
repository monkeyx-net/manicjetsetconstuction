#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include <SDL_image.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

#include "display.h"

static SDL_Window   *window;
static SDL_Renderer *renderer;
static SDL_Texture  *canvas;
static SDL_Texture  *sharp;         // SCALE_SHARP: the canvas scaled up by a whole multiple
static int          sharpScale;
static SDL_Rect     place;          // where the canvas goes in the renderer's output

static int          scaleMode = SCALE_INTEGER;
static int          fullscreen;
static int          windowW, windowH;   // the last windowed size, in window coordinates

void display_load_settings(const char *path) {
    FILE    *f = fopen(path, "r");
    char    line[256], *k, *v;
    int     n, w, h;

    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        k = strtok(line, "=\n");
        v = strtok(NULL, "\n");
        if (!k || !v) continue;
        n = atoi(v);
        if (!strcmp(k, "scalemode") && n >= 0 && n < SCALE_MODES) scaleMode = n;
        else if (!strcmp(k, "fullscreen") && (n == 0 || n == 1)) fullscreen = n;
        else if (!strcmp(k, "window") && sscanf(v, "%d,%d", &w, &h) == 2 && w >= CANVAS_W / 2 && h >= CANVAS_H / 2) {
            windowW = w;
            windowH = h;
        }
    }
    fclose(f);
}

void display_write_settings(FILE *out) {
    fprintf(out, "scalemode=%d\nfullscreen=%d\n", scaleMode, fullscreen);
    if (windowW > 0) fprintf(out, "window=%d,%d\n", windowW, windowH);
}

// Works out where the canvas goes in the renderer's output, and makes the texture SCALE_SHARP
// scales up into.
static void place_canvas(void) {
    int w, h, k;

    SDL_GetRendererOutputSize(renderer, &w, &h);
    k = w / CANVAS_W < h / CANVAS_H ? w / CANVAS_W : h / CANVAS_H;
    if (scaleMode == SCALE_INTEGER && k >= 1) {
        place.w = CANVAS_W * k;
        place.h = CANVAS_H * k;
    } else if (w * CANVAS_H < h * CANVAS_W) {
        // fit, sharp, or an output smaller than the canvas: as large as fits
        place.w = w;
        place.h = w * CANVAS_H / CANVAS_W;
    } else {
        place.h = h;
        place.w = h * CANVAS_W / CANVAS_H;
    }
    place.x = (w - place.w) / 2;
    place.y = (h - place.h) / 2;

    // the canvas is scaled smoothly only when it goes straight to a size that is not a whole multiple
    SDL_SetTextureScaleMode(canvas, place.w % CANVAS_W == 0 || scaleMode == SCALE_SHARP ? SDL_ScaleModeNearest
                                                                                        : SDL_ScaleModeLinear);

    // sharp: whole multiples up to the first that covers the picture, then down smoothly
    k = (place.w + CANVAS_W - 1) / CANVAS_W;
    if (scaleMode != SCALE_SHARP || k * CANVAS_W == place.w) k = 0;
    if (k != sharpScale) {
        if (sharp) SDL_DestroyTexture(sharp);
        sharp = k ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
                                      CANVAS_W * k, CANVAS_H * k) : NULL;
        if (sharp) SDL_SetTextureScaleMode(sharp, SDL_ScaleModeLinear);
        sharpScale = sharp ? k : 0;
    }
}

#ifdef __EMSCRIPTEN__
static EM_BOOL on_resize(int type, const EmscriptenUiEvent *e, void *data) {
    (void)type;
    (void)data;
    SDL_SetWindowSize(window, e->windowInnerWidth, e->windowInnerHeight);
    return EM_FALSE;
}
#endif

// The largest whole multiple of the canvas the desktop has room for, with some to spare for
// the window's frame.
static int default_scale(void) {
    SDL_Rect r;
    int      k = 1;

    if (SDL_GetDisplayUsableBounds(0, &r) == 0) {
        while (CANVAS_W * (k + 1) <= r.w - 32 && CANVAS_H * (k + 1) <= r.h - 64) k++;
    }
    return k;
}

int display_open(const char *title, int full, int scale) {
    Uint32 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    int    w, h;

#ifdef __EMSCRIPTEN__
    (void)full;
    (void)scale;
    w = EM_ASM_INT({ return window.innerWidth; });
    h = EM_ASM_INT({ return window.innerHeight; });
    fullscreen = 0;
    window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, 0);
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_FALSE, on_resize);
#else
    if (full >= 0) fullscreen = full;
    if (scale > 0) {
        windowW = CANVAS_W * scale;
        windowH = CANVAS_H * scale;
    } else if (windowW == 0) {
        windowW = CANVAS_W * default_scale();
        windowH = CANVAS_H * windowW / CANVAS_W;
    }
    w = windowW;
    h = windowH;
    window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                              flags | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (window) SDL_SetWindowMinimumSize(window, CANVAS_W / 2, CANVAS_H / 2);
#endif
    if (!window) return 0;
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_TARGETTEXTURE | SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    // No GPU, or the dummy video driver the checks use: draw in software.
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_TARGETTEXTURE | SDL_RENDERER_SOFTWARE);
    if (!renderer) return 0;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    canvas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, CANVAS_W, CANVAS_H);
    if (!canvas) return 0;
    place_canvas();
    return 1;
}

void display_close(void) {
    if (sharp) SDL_DestroyTexture(sharp);
    if (canvas) SDL_DestroyTexture(canvas);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    sharp = canvas = NULL;
    renderer = NULL;
    window = NULL;
}

SDL_Window *display_window(void) {
    return window;
}

SDL_Renderer *display_renderer(void) {
    return renderer;
}

void display_resized(void) {
#ifndef __EMSCRIPTEN__
    if (!fullscreen && !(SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)) {
        SDL_GetWindowSize(window, &windowW, &windowH);
    }
#endif
    place_canvas();
}

void display_toggle_fullscreen(void) {
#ifndef __EMSCRIPTEN__
    fullscreen = !fullscreen;
    if (fullscreen) {
        SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
        SDL_SetWindowFullscreen(window, 0);
        SDL_SetWindowSize(window, windowW, windowH);
        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    place_canvas();
#endif
}

void display_next_scale_mode(void) {
    scaleMode = (scaleMode + 1) % SCALE_MODES;
    place_canvas();
}

void display_begin(void) {
    SDL_SetRenderTarget(renderer, canvas);
}

void display_fill(const SDL_Rect *rect, SDL_Color colour) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, 0xff);
    SDL_RenderFillRect(renderer, rect);
}

void display_present(Uint8 r, Uint8 g, Uint8 b) {
    SDL_Rect whole = {0, 0, CANVAS_W * sharpScale, CANVAS_H * sharpScale};

    if (sharp) {
        SDL_SetRenderTarget(renderer, sharp);
        SDL_RenderCopy(renderer, canvas, NULL, &whole);
    }
    SDL_SetRenderTarget(renderer, NULL);
    SDL_SetRenderDrawColor(renderer, r, g, b, 0xff);
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, sharp ? sharp : canvas, NULL, &place);
    SDL_RenderPresent(renderer);
}

int display_save_png(const char *path) {
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, CANVAS_W, CANVAS_H, 24, SDL_PIXELFORMAT_RGB24);
    int         ok = 0;

    if (s) {
        SDL_SetRenderTarget(renderer, canvas);
        ok = SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGB24, s->pixels, s->pitch) == 0 &&
             IMG_SavePNG(s, path) == 0;
        SDL_FreeSurface(s);
    }
    if (!ok) SDL_Log("Cannot save %s: %s", path, SDL_GetError());
    return ok;
}
