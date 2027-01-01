// Checks the engine's drawing: sheets (both modes, flip, parts, bad JSON), text and the
// indexed screen. Draws on the canvas with SDL's dummy video driver and reads it back.
// Usage: drawtest DIR FONT, where DIR is a folder for scratch files and FONT a pixel font.

#include <stdio.h>
#include <string.h>
#include <SDL.h>
#include <SDL_image.h>

#include "display.h"
#include "sheet.h"
#include "text.h"
#include "indexed.h"
#include "assets.h"

static int     failures;
static Uint32  canvas[CANVAS_W * CANVAS_H];
static char    dir[256];

#define CHECK(cond, ...)  do { if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                                printf(__VA_ARGS__); printf("\n"); } } while (0)

static void read_canvas(void) {
    SDL_RenderReadPixels(display_renderer(), NULL, SDL_PIXELFORMAT_ARGB8888, canvas, CANVAS_W * 4);
}

static Uint32 at(int x, int y) {
    return canvas[y * CANVAS_W + x] & 0xffffff;
}

static void clear(void) {
    display_begin();
    display_fill(NULL, (SDL_Color){0, 0, 0, 255});
}

// Writes name.png from ARGB pixels and name.json holding json; returns the PNG's path.
static const char *make_sheet(const char *name, const Uint32 *px, int w, int h, const char *json) {
    static char path[512];
    char        jpath[512];
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    FILE        *f;
    int         y;

    for (y = 0; y < h; y++) memcpy((Uint8 *)s->pixels + y * s->pitch, px + y * w, (size_t)w * 4);
    snprintf(path, sizeof path, "%s/%s.png", dir, name);
    IMG_SavePNG(s, path);
    SDL_FreeSurface(s);
    snprintf(jpath, sizeof jpath, "%s/%s.json", dir, name);
    remove(jpath);
    if (json && (f = fopen(jpath, "w"))) {
        fputs(json, f);
        fclose(f);
    }
    return path;
}

// Two 4x2 frames side by side. Frame 0, row 0: opaque red, alpha 200 green, alpha 100 blue,
// clear; row 1 clear. Frame 1: all opaque white.
static Uint32 two_frames[8 * 2] = {
    0xffff0000, 0xc800ff00, 0x640000ff, 0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
    0,          0,          0,          0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
};

static void test_mask(void) {
    SHEET *s = sheet_load(make_sheet("mask", two_frames, 8, 2, "{\"cell\": [4, 2], \"mode\": \"mask\"}"));

    CHECK(s, "mask sheet did not load: %s", asset_problems());
    if (!s) return;
    CHECK(sheet_frames(s) == 2 && sheet_cell_w(s) == 4 && sheet_cell_h(s) == 2, "mask sheet size");
    clear();
    display_fill(&(SDL_Rect){20, 0, 4, 1}, (SDL_Color){0, 0, 255, 255});
    sheet_draw(s, 0, 10, 0, (SDL_Color){255, 255, 0, 255}, 0);
    sheet_draw(s, 0, 20, 0, (SDL_Color){255, 255, 0, 255}, SHEET_FLIP);
    sheet_draw(s, 1, 30, 0, (SDL_Color){0, 255, 255, 255}, 0);
    sheet_draw(s, 2, 40, 0, (SDL_Color){255, 255, 255, 255}, 0);    // no frame 2: nothing
    read_canvas();
    CHECK(at(10, 0) == 0xffff00, "opaque set pixel takes the ink: %06x", at(10, 0));
    CHECK(at(11, 0) == 0xc8c800, "alpha 200 keeps its alpha over black: %06x", at(11, 0));
    CHECK(at(12, 0) == 0 && at(13, 0) == 0 && at(10, 1) == 0, "alpha under 128 is clear");
    CHECK(at(23, 0) == 0xffff00 && at(20, 0) == 0x0000ff, "flip mirrors, clear shows paper: %06x %06x",
          at(23, 0), at(20, 0));
    CHECK(at(30, 0) == 0x00ffff && at(33, 1) == 0x00ffff, "frame 1 is the second cell");
    CHECK(at(40, 0) == 0, "a frame past the end draws nothing");

    clear();
    sheet_draw(s, 0, 10, 0, (SDL_Color){255, 0, 255, 255}, SHEET_SOLID);
    read_canvas();
    CHECK(at(10, 0) == 0xff00ff && at(11, 0) == 0xff00ff, "solid draws alpha 200 opaque: %06x", at(11, 0));
    CHECK(at(12, 0) == 0, "solid leaves alpha under 128 clear");

    clear();
    sheet_draw_part(s, 1, &(SDL_Rect){1, 0, 2, 1}, 50, 5, (SDL_Color){255, 0, 255, 255}, 0);
    read_canvas();
    CHECK(at(49, 5) == 0 && at(50, 5) == 0xff00ff && at(51, 5) == 0xff00ff && at(52, 5) == 0 && at(50, 6) == 0,
          "part draws just the part");
    sheet_free(s);
}

static void test_colour(void) {
    SHEET *s = sheet_load(make_sheet("colour", two_frames, 8, 2,
                                     "{\"cell\": [4, 2], \"mode\": \"colour\", \"frames\": 1}"));

    CHECK(s, "colour sheet did not load: %s", asset_problems());
    if (!s) return;
    CHECK(sheet_frames(s) == 1, "\"frames\" limits the frames: %d", sheet_frames(s));
    clear();
    sheet_draw(s, 0, 0, 10, (SDL_Color){0, 0, 0, 255}, 0);     // ink ignored
    sheet_draw(s, 1, 10, 10, (SDL_Color){0, 0, 0, 255}, 0);    // past "frames"
    read_canvas();
    CHECK(at(0, 10) == 0xff0000 && at(1, 10) == 0x00ff00, "set pixels keep their colour, opaque: %06x %06x",
          at(0, 10), at(1, 10));
    CHECK(at(2, 10) == 0 && at(10, 10) == 0, "unset pixels and missing frames are clear");

    clear();
    sheet_draw(s, 0, 0, 10, (SDL_Color){0, 0, 255, 255}, SHEET_SOLID | SHEET_FLIP);
    read_canvas();
    CHECK(at(3, 10) == 0x0000ff && at(2, 10) == 0x0000ff && at(0, 10) == 0, "solid colour sheet in ink, flipped: %06x %06x",
          at(3, 10), at(0, 10));
    sheet_free(s);

    s = sheet_load(make_sheet("scaled", two_frames, 8, 2, "{\"cell\": [4, 2], \"mode\": \"colour\", \"scale\": 3}"));
    CHECK(s, "scaled sheet did not load: %s", asset_problems());
    if (!s) return;
    CHECK(sheet_cell_w(s) == 4, "the cell size is the image's: %d", sheet_cell_w(s));
    clear();
    sheet_draw(s, 0, 0, 20, (SDL_Color){0, 0, 0, 255}, 0);
    read_canvas();
    CHECK(at(0, 20) == 0xff0000 && at(2, 22) == 0xff0000 && at(3, 20) == 0x00ff00 && at(5, 22) == 0x00ff00,
          "each pixel drawn 3x3, hard-edged: %06x %06x", at(2, 22), at(3, 20));
    CHECK(at(6, 20) == 0 && at(0, 23) == 0, "scaled cell ends at 3x its size");
    sheet_free(s);
}

static void test_bad_sidecars(void) {
    static const struct { const char *json, *problem; } bad[] = {
        {NULL, "Cannot find"},
        {"{\"cell\": [4, 2], \"mode\": \"mask\"", "bad JSON"},
        {"{\"cell\": [4], \"mode\": \"mask\"}", "\"cell\" must be"},
        {"{\"cell\": [4, 2], \"mode\": \"tint\"}", "\"mode\" must be"},
        {"{\"cell\": [4, 2], \"mode\": \"mask\", \"columns\": 3}", "too narrow"},
        {"{\"cell\": [4, 2], \"mode\": \"mask\", \"frames\": 3}", "fewer than"},
        {"{\"cell\": [16, 2], \"mode\": \"mask\"}", "smaller than one cell"},
        {"{\"cell\": [4, 2], \"mode\": \"mask\", \"scale\": 0}", "\"scale\" must be"},
    };
    unsigned i;
    char     before[4096];

    for (i = 0; i < sizeof bad / sizeof *bad; i++) {
        SDL_strlcpy(before, asset_problems(), sizeof before);
        SHEET *s = sheet_load(make_sheet("bad", two_frames, 8, 2, bad[i].json));
        CHECK(!s, "bad sidecar %u loaded", i);
        CHECK(strstr(asset_problems() + strlen(before), bad[i].problem), "bad sidecar %u: want \"%s\", got \"%s\"",
              i, bad[i].problem, asset_problems() + strlen(before));
        sheet_free(s);
    }
}

static void test_text(const char *font_path) {
    FONT *f = text_open(font_path, 8, TEXT_SHARP);
    int  w, h, x, y, lit = 0, other = 0, blocks = 1;

    CHECK(f, "font did not load: %s", asset_problems());
    if (!f) return;
    w = text_width(f, "AB");
    h = text_height(f);
    CHECK(w > 0 && h > 0, "text has a size: %dx%d", w, h);
    clear();
    text_draw(f, "AB", 100, 100, 1, (SDL_Color){0, 255, 0, 255});
    text_draw(f, "AB", 200, 100, 3, (SDL_Color){255, 0, 0, 255});
    text_draw(f, "AB", 300, 100, 3, (SDL_Color){255, 0, 0, 255});       // from the cache
    text_draw(f, "", 0, 0, 1, (SDL_Color){255, 255, 255, 255});
    read_canvas();
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            Uint32 p = at(100 + x, 100 + y);
            if (p == 0x00ff00) lit++;
            else if (p) other++;
            // at scale 3 each pixel is a 3x3 block of the same
            for (int d = 0; d < 9; d++) {
                if (at(200 + x * 3 + d % 3, 100 + y * 3 + d / 3) != (p ? 0xff0000u : 0)) blocks = 0;
            }
        }
    }
    CHECK(lit > 0 && other == 0, "sharp text is only ink and background: %d lit, %d other", lit, other);
    CHECK(blocks, "scale 3 draws each pixel as a 3x3 block");
    CHECK(!memcmp(&canvas[100 * CANVAS_W + 200], &canvas[100 * CANVAS_W + 300], 4 * (size_t)w * 3),
          "the cached copy draws the same");
    CHECK(at(0, 0) == 0, "empty text draws nothing");
    text_close(f);
}

static void test_indexed(void) {
    SDL_Color pal[3] = {{0, 0, 0, 0}, {255, 0, 0, 255}, {0, 0, 255, 255}};
    Uint8     *px;

    CHECK(indexed_open(4, 2), "indexed screen did not open");
    indexed_set_palette(0, 3, pal);
    px = indexed_pixels();
    memcpy(px, (Uint8[]){1, 2, 0, 1, 2, 1, 0, 2}, 8);
    clear();
    display_fill(&(SDL_Rect){0, 0, 8, 4}, (SDL_Color){0, 255, 0, 255});
    indexed_draw(&(SDL_Rect){0, 0, 8, 4});
    read_canvas();
    CHECK(at(0, 0) == 0xff0000 && at(1, 1) == 0xff0000 && at(2, 0) == 0x0000ff && at(4, 0) == 0x00ff00,
          "indices drawn through the palette, 2x, index 0 clear: %06x %06x %06x", at(0, 0), at(2, 0), at(4, 0));
    pal[1] = (SDL_Color){255, 255, 255, 255};
    indexed_set_palette(1, 1, &pal[1]);
    clear();
    indexed_draw(&(SDL_Rect){0, 0, 8, 4});
    read_canvas();
    CHECK(at(0, 0) == 0xffffff && at(2, 0) == 0x0000ff, "a palette change shows at the next draw");
    indexed_close();
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s DIR FONT\n", argv[0]);
        return 2;
    }
    SDL_strlcpy(dir, argv[1], sizeof dir);
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_Init(SDL_INIT_VIDEO);
    if (!display_open("drawtest", 0, 1)) {
        printf("FAIL: no window: %s\n", SDL_GetError());
        return 1;
    }
    test_mask();
    test_colour();
    test_bad_sidecars();
    test_text(argv[2]);
    test_indexed();
    display_close();
    SDL_Quit();
    printf(failures ? "drawtest: %d failed\n" : "drawtest ok\n", failures);
    return failures != 0;
}
