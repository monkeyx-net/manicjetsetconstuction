#include <SDL.h>
#include <SDL_image.h>
#include "misc.h"
#include "video.h"
#include "game.h"
#include "hires.h"
#include "replay.h"
#include "assets.h"
#include "display.h"
#include "sheet.h"
#include "text.h"
#include "indexed.h"

// The screen at 512×384, drawn on the canvas every frame from the pictures in gfx/sprites/
// and the fonts, using the game state as last drawn on the low-res screen. The low-res
// screen is still drawn, but not shown: its pixels are what collisions and the rope test.
// This draws the playfield and the status bar; the loader, the title's text and the menus
// draw themselves (loader_render and the like) with hires_fill and hires_write.

#define PLAY_W      512
#define PLAY_H      256

// Sheets drawn through the engine, each with a JSON file beside it (see engine/sheet.h)
enum { HR_WILLY, HR_NPCS, HR_TILES, HR_ARROW, HR_GAMEOVER, HR_SHEETS };
static SHEET        *sheet[HR_SHEETS];
static FONT         *bigFont;               // the large font, drawn at twice the size
static FONT         *smallFont;             // the small font, drawn at twice the size

// The title: title.png as palette indexes, and where title_logo.png is set, drawn through
// the indexed screen so its colour cycling is a palette change.
static u8           titleIndex[PLAY_W * PLAY_H];
static u8           logoSet[PLAY_W * PLAY_H];
static int          titleReady;
static int          titleLogoInk = -2, titleShift = -1;     // what the indexed screen shows

// The colour cycles of the title and the pause move every colour on screen on by this.
static int          shift;

// video_draw_miner's colours for Willy by row: see MINER_RENDER.split
static const u8     willyAttr[4] = {0x8, 0x8, 0x8, 0x1};

static SDL_Color colour(int idx) {
    const COLOUR *c = &videoColour[(idx + shift) & 0xf];
    return (SDL_Color){c->r, c->g, c->b, 0xff};
}

static void fill(int x, int y, int w, int h, SDL_Color c) {
    display_fill(&(SDL_Rect){x, y, w, h}, c);
}

// A picture read into memory as ARGB, for the title's indexes; NULL if it cannot be read or
// is smaller than the playfield.
static SDL_Surface *load_picture(const char *path) {
    SDL_Surface *surf = IMG_Load(path), *conv;

    if (!surf) {
        asset_problem("Cannot load %s: %s", path, IMG_GetError());
        return NULL;
    }
    conv = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(surf);
    if (!conv) {
        asset_problem("Cannot convert %s", path);
    } else if (conv->w < PLAY_W || conv->h < PLAY_H) {
        asset_problem("%s is %dx%d, must be at least %dx%d (the playfield)", path, conv->w, conv->h, PLAY_W, PLAY_H);
        SDL_FreeSurface(conv);
        conv = NULL;
    }
    return conv;
}

static Uint32 pixel(const SDL_Surface *s, int x, int y) {
    return ((const Uint32 *)((const Uint8 *)s->pixels + y * s->pitch))[x];
}

// The palette colour nearest to each pixel of title.png (exact for the generated picture),
// clear pixels black; and which pixels of title_logo.png are set (alpha at least 128).
static void index_title() {
    SDL_Surface *title = load_picture("gfx/sprites/title.png");
    SDL_Surface *logo = load_picture("gfx/sprites/title_logo.png");
    int         i, c, best, dist, d, r, g, b;

    if (title && logo) {
        for (i = 0; i < PLAY_W * PLAY_H; i++) {
            Uint32 p = pixel(title, i % PLAY_W, i / PLAY_W);

            best = 0;
            if ((p >> 24) >= 128) {
                for (c = 0, dist = 1 << 30; c < 16; c++) {
                    r = (int)(p >> 16 & 255) - videoColour[c].r;
                    g = (int)(p >> 8 & 255) - videoColour[c].g;
                    b = (int)(p & 255) - videoColour[c].b;
                    d = r * r + g * g + b * b;
                    if (d < dist) {
                        dist = d;
                        best = c;
                    }
                }
            }
            titleIndex[i] = (u8)best;
            logoSet[i] = (pixel(logo, i % PLAY_W, i / PLAY_W) >> 24) >= 128;
        }
        titleReady = indexed_open(PLAY_W, PLAY_H);
        titleLogoInk = -2;
        titleShift = -1;
    }
    SDL_FreeSurface(title);
    SDL_FreeSurface(logo);
}

// The fonts are opened at the size video_init reads them (so the same pixels: a larger
// size can move a glyph a pixel), and drawn at twice the size.
// The large font: every glyph 8 pixels wide at size 16.
static void load_big_font() {
    static const char *path = "gfx/fonts/JetSetWilly-Large.ttf";
    TTF_Font    *check = video_open_font(path, 16);     // checks its height
    char        s[2] = {0};

    if (!check) return;
    TTF_CloseFont(check);
    bigFont = text_open(path, 16, TEXT_PIXEL);
    for (s[0] = ' '; bigFont && s[0] < 0x7f; s[0]++) {
        if (text_width(bigFont, s) != 8) {
            asset_problem("%s: U+%04X must be 8 pixels wide at size 16", path, s[0]);
            break;
        }
    }
    if (bigFont && text_width(bigFont, "\xc2\xa9") != 8) {
        asset_problem("%s: U+00A9 must be 8 pixels wide at size 16", path);
    }
}

// The small font: every glyph as wide at size 8 as video_write draws it.
static void load_small_font() {
    static const char *path = "gfx/fonts/JetSetWilly-Small.ttf";
    char        s[2] = {0};

    smallFont = text_open(path, 8, TEXT_PIXEL);
    for (s[0] = ' '; smallFont && s[0] < 0x7f; s[0]++) {
        if (text_width(smallFont, s) != video_text_width(s)) {
            asset_problem("%s: U+%04X must be %d pixels wide at size 8", path, s[0], video_text_width(s));
            break;
        }
    }
}

void hires_init(void) {
    static const char *paths[HR_SHEETS] = {
        "gfx/sprites/willy.png", "gfx/sprites/npcs.png", "gfx/sprites/tiles.png", "gfx/sprites/arrow.png",
        "gfx/sprites/gameover.png"
    };
    int i;

    for (i = 0; i < HR_SHEETS; i++) {
        sheet[i] = sheet_load(paths[i]);
    }
    load_big_font();
    load_small_font();
}

// Reports a sheet whose cells are not w×h or that has fewer than `frames` of them.
static void check_sheet(int which, const char *name, int w, int h, int frames, const char *why) {
    if (!sheet[which]) return;
    if (sheet_cell_w(sheet[which]) != w || sheet_cell_h(sheet[which]) != h) {
        asset_problem("gfx/sprites/%s: cells must be %dx%d", name, w, h);
    } else if (sheet_frames(sheet[which]) < frames) {
        asset_problem("gfx/sprites/%s has %d frames, must have at least %d (%s)", name,
                      sheet_frames(sheet[which]), frames, why);
    }
}

// Checks the sheets have a cell for everything levels.json uses. Called once the levels
// are loaded, so rendering never has to skip a sprite.
void hires_check_sheets(void) {
    check_sheet(HR_WILLY, "willy.png", 32, 32, 16, "16 frames");
    check_sheet(HR_NPCS, "npcs.png", 32, 32, npcs_sprite_count() * 8, "8 frames per levels.json sprite");
    check_sheet(HR_TILES, "tiles.png", 16, 16, ROOMS * 10, "10 tiles per room");
    check_sheet(HR_ARROW, "arrow.png", 16, 6, 2, "2 directions");
    check_sheet(HR_GAMEOVER, "gameover.png", 32, 32, 3, "plinth, boot, Willy");
    index_title();
}

void hires_quit(void) {
    int i;

    for (i = 0; i < HR_SHEETS; i++) {
        sheet_free(sheet[i]);
        sheet[i] = NULL;
    }
    text_close(bigFont);
    bigFont = NULL;
    text_close(smallFont);
    smallFont = NULL;
    indexed_close();
    titleReady = 0;
}

// Text at low-res pixel (x, y) in paper and ink, with the colour codes video_write reads
// (1: paper, 2: ink), drawn at twice the size: each character's cell in paper, then its
// pixels in ink. The large font's characters are 8 by 16; the small font's are 8 tall, as
// wide as the font has them. Byte 0x7f is the copyright sign.
static void write_text(FONT *font, int large, int x, int y, int paper, int ink, const char *text) {
    const char  *t;
    char        ch[3];
    int         pass, cx, p, k, w;

    for (pass = 0; pass < 2; pass++) {          // cells first, so the draws batch
        for (t = text, cx = x, p = paper, k = ink; *t; t++) {
            if (*t == 1 || *t == 2) {
                if (*t == 1) p = t[1];
                else k = t[1];
                t++;
                continue;
            }
            if (*t == 0x7f) {
                SDL_strlcpy(ch, "\xc2\xa9", sizeof ch);
            } else {
                ch[0] = *t;
                ch[1] = '\0';
            }
            w = large ? 8 : text_width(font, ch);
            if (pass == 0) {
                fill(cx * 2, y * 2, w * 2, large ? 32 : 16, colour(p));
            } else if (*t != ' ') {
                text_draw(font, ch, cx * 2, y * 2, 2, colour(k));
            }
            cx += w;
        }
    }
}

void hires_write(int x, int y, int paper, int ink, const char *text) {
    if (smallFont) write_text(smallFont, 0, x, y, paper, ink, text);
}

void hires_write_large(int x, int y, int paper, int ink, const char *text) {
    if (bigFont) write_text(bigFont, 1, x, y, paper, ink, text);
}

void hires_fill(int x, int y, int w, int h, int paper) {
    fill(x * 2, y * 2, w * 2, h * 2, colour(paper));
}

void hires_shift(int by) {
    shift = by;
}

// title -------------------------------------------------------------------------------
// The picture, with the logo cells in the logo's colour once drawn; the colour cycling
// moves every colour on.
static void draw_title(int logoInk, int cycles) {
    SDL_Color pal[16];
    int       i;

    if (!titleReady) return;
    logoInk = logoInk >= 0 ? logoInk & 0xf : -1;
    if (logoInk != titleLogoInk) {
        u8 *px = indexed_pixels();
        for (i = 0; i < PLAY_W * PLAY_H; i++) {
            px[i] = logoInk >= 0 && logoSet[i] ? (u8)logoInk : titleIndex[i];
        }
        titleLogoInk = logoInk;
    }
    shift = 3 * cycles;
    if (shift != titleShift) {
        for (i = 0; i < 16; i++) {
            pal[i] = colour(i);
        }
        indexed_set_palette(0, 16, pal);
        titleShift = shift;
    }
    indexed_draw(&(SDL_Rect){0, 0, PLAY_W, PLAY_H});
}

// game over ---------------------------------------------------------------------------
// gameover_drawer: until tick 96 the boot comes down 2 pixels every 2 ticks, drawn whole
// each time, so the top 2 rows of each earlier boot (its leg) stay above it; and every
// clear pixel takes the colour (tick & 12) >> 2. From tick 96, "Game Over" is written.
static void draw_gameover(const GAMEOVER_RENDER *g) {
    const SHEET *s = sheet[HR_GAMEOVER];
    int         t = g->ticks < 96 ? g->ticks : 96, bootY = (t & 126) * 2, i;
    SDL_Color   bg = colour((t & 12) >> 2), white = colour(0x7);

    fill(0, 0, PLAY_W, PLAY_H, bg);
    sheet_draw(s, 2, 15 * 16, 96 * 2, white, 0);               // Willy
    sheet_draw(s, 0, 15 * 16, 112 * 2, colour(0x2), 0);        // the plinth
    for (i = 0; i < bootY; i++) {                              // the leg
        fill(15 * 16, i, 32, 1, bg);
        sheet_draw_part(s, 1, &(SDL_Rect){0, i & 3, 32, 1}, 15 * 16, i, white, 0);
    }
    fill(15 * 16, bootY, 32, 32, bg);                          // the boot
    sheet_draw(s, 1, 15 * 16, bootY, white, 0);
    if (g->ticks >= 96) {
        hires_write_large(g->x[0], g->y, 0, 7, g->text[0]);
        hires_write_large(g->x[1], g->y, 0, 7, g->text[1]);
    }
}

// the game ----------------------------------------------------------------------------
// Rows r to r + 1 of a tile, turned left by `turn` pixels (0 to 15), with its corner at
// (x, y): pixel c shows the tile's pixel (c + turn) & 15.
static void draw_turned_rows(int frame, int r, int turn, int x, int y, SDL_Color ink) {
    sheet_draw_part(sheet[HR_TILES], frame, &(SDL_Rect){turn, r, 16 - turn, 2}, x, y, ink, 0);
    if (turn) {
        sheet_draw_part(sheet[HR_TILES], frame, &(SDL_Rect){0, r, turn, 2}, x + 16 - turn, y, ink, 0);
    }
}

// The room's 512 cells. Slot 2 is rotated like the low-res conveyor (level_ticker): its
// low-res row `dir` turns left and row `2 - dir` right, 4 hi-res pixels per step. Every
// cell's paper is filled first, then the tiles drawn, as a renderer batches runs of the
// same kind of drawing.
static void draw_tiles(int fx, SDL_Color fxInk) {
    int       cell, k, slot, dir, frame, phase = level_get_conveyor(&dir);
    u8        paper, ink;
    SDL_Color inkCol;

    for (cell = 0; cell < 512; cell++) {
        level_get_render_tile(cell, &slot, &paper, &ink);
        fill((cell & 31) * 16, (cell >> 5) * 16, 16, 16, colour(fx ? 0 : paper));
    }
    for (cell = 0; cell < 512; cell++) {
        int tx = (cell & 31) * 16, ty = (cell >> 5) * 16;

        level_get_render_tile(cell, &slot, &paper, &ink);
        if (slot < 0) {
            continue;
        }
        inkCol = fx ? fxInk : colour(ink);
        frame = gameLevel * 10 + slot;
        if (slot != 2) {
            sheet_draw(sheet[HR_TILES], frame, tx, ty, inkCol, 0);
            continue;
        }
        for (k = 0; k < 8; k++) {
            int turn = k == dir ? 4 * phase : k == 2 - dir ? -4 * phase : 0;
            draw_turned_rows(frame, k * 2, turn & 15, tx, ty + k * 2, inkCol);
        }
    }
}

static void draw_npcs(int fx, SDL_Color fxInk) {
    NPC_RENDER npc[8];
    int          i;

    npcs_get_render_data(npc);
    for (i = 0; i < 8; i++) {
        NPC_RENDER *r = &npc[i];

        if (r->draw == DRAW_NPC) {
            sheet_draw(sheet[HR_NPCS], r->sprite * 8 + r->frame, r->x * 2, r->y * 2, fx ? fxInk : colour(r->ink), 0);
        } else if (r->draw == DRAW_TOILET) {
            fill(r->x * 2, r->y * 2, 32, 32, colour(0x0));
            sheet_draw(sheet[HR_NPCS], r->sprite * 8 + r->frame, r->x * 2, r->y * 2, fx ? fxInk : colour(0x7), 0);
        } else if (r->draw == DRAW_ARROW) {
            sheet_draw(sheet[HR_ARROW], r->frame, r->x * 2, r->y * 2, fx ? fxInk : colour(0x7), 0);
        }
    }
}

// Willy is coloured by row, so he goes blue under the water in the Swimming Pool. Rows of
// the same colour are drawn together.
static void draw_willy(int fx, SDL_Color fxInk) {
    MINER_RENDER m;
    int          r, top;

    miner_get_render_data(&m);
    for (top = 0; top < 32; top = r) {
        u8 attr = willyAttr[(m.y + top / 2) >> m.split];
        for (r = top + 1; r < 32 && willyAttr[(m.y + r / 2) >> m.split] == attr; r++) {
        }
        sheet_draw_part(sheet[HR_WILLY], m.frame, &(SDL_Rect){0, top, 32, r - top}, m.x * 2, m.y * 2 + top,
                        fx ? fxInk : colour(attr), 0);
    }
}

static void draw_rope(int fx, SDL_Color fxInk) {
    int       seg[33], n, i;
    u8        ink;
    SDL_Color col;

    n = rope_get_render_data(seg, &ink);
    col = fx ? fxInk : colour(ink);
    for (i = 0; i < n; i++) {
        fill(seg[i] % WIDTH * 2, seg[i] / WIDTH * 2, 2, 2, col);
    }
}

// The life figures in the status bar, at LIVES (game.h).
static void draw_lives() {
    const u8 *ink;
    int      frame, n = game_get_lives_render(&frame, &ink), l;

    for (l = 0; l < n; l++) {
        int x = (4 + l * 16) * 2, y = (18 * 8 + 4) * 2;

        fill(x, y, 32, 32, colour(0x0));
        sheet_draw(sheet[HR_WILLY], frame, x, y, colour(ink[l]), 0);
    }
}

// Draws the whole screen on the canvas.
void hires_render(void) {
    GAMEOVER_RENDER g;
    int       title, logoInk, cycles, over, fx, pause;
    SDL_Color fxInk = {0};
    u8        ink;

    title = title_get_render(&logoInk, &cycles);
    over = gameover_get_render(&g);
    fx = die_get_ink(&ink);
    pause = game_pause_cycles();

    shift = 0;
    if (loader_render() || options_render() || load_render()) {
        // each drew its whole screen
    } else if (title) {
        draw_title(logoInk, cycles);
        title_render_text();
    } else {
        if (over) {
            draw_gameover(&g);
        } else {
            if (pause > 0) {
                shift = 3 * pause;
            }
            if (fx) {
                fxInk = colour(ink);
            }
            draw_tiles(fx, fxInk);
            draw_npcs(fx, fxInk);
            if (gameMode != GM_TOILET) {
                if (!game_is_demo()) {
                    draw_willy(fx, fxInk);
                }
                draw_rope(fx, fxInk);
            }
        }
        game_render_status();
        draw_lives();
    }
    shift = 0;
    replay_render_osd();
}
