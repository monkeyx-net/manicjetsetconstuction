#include <SDL.h>
#include <stdio.h>
#include "misc.h"
#include "game.h"
#include "video.h"
#include "hires.h"
#include "assets.h"
#include "display.h"
#include "sheet.h"
#include "text.h"

// The playfield at 512×256, drawn on the canvas from the sheets in gfx/sprites/ (each with a
// JSON file beside it, see engine/sheet.h), over the low-res screen's status bar. While the
// miner dies or between levels everything is drawn in the effect's paper and ink colours
// (lives_get_colours, trans_get_colours).

#define PLAY_W  512
#define PLAY_H  256

enum { HR_MINER, HR_NPCS, HR_PORTAL, HR_BOOT, HR_TILES, HR_SHEETS };
static SHEET       *sheet[HR_SHEETS];

static int          lives_seq_idx  = 0;
static int          lives_seq_tick = 0;
static FONT        *fps_font;
static char         fps_text[16];
static int          fps_frames    = 0;
static Uint32       fps_last_tick  = 0;

static SDL_Color colour(u8 idx) {
    const COLOUR *c = &video_colour[idx & 0xf];
    return (SDL_Color){c->r, c->g, c->b, 0xff};
}

static void fill(int x, int y, int w, int h, SDL_Color c) {
    display_fill(&(SDL_Rect){x, y, w, h}, c);
}

void hires_init(void) {
    static const char *paths[HR_SHEETS] = {
        "gfx/sprites/miner.png", "gfx/sprites/npcs.png",
        "gfx/sprites/portals.png", "gfx/sprites/boot.png", "gfx/sprites/tiles.png"
    };
    int i;

    for (i = 0; i < HR_SHEETS; i++)
        sheet[i] = sheet_load(paths[i]);
    fps_font = text_open("gfx/fonts/pixeldroidConsoleRegular.otf", 32, TEXT_SMOOTH);
}

// Reports a sheet whose cells are not w×h or that has fewer than `frames` of them.
static void check_sheet(int which, const char *name, int w, int h, int frames, const char *why) {
    if (!sheet[which]) return;
    if (sheet_cell_w(sheet[which]) != w || sheet_cell_h(sheet[which]) != h)
        asset_problem("gfx/sprites/%s: cells must be %dx%d", name, w, h);
    else if (sheet_frames(sheet[which]) < frames)
        asset_problem("gfx/sprites/%s has %d frames, must have at least %d (%s)", name,
                      sheet_frames(sheet[which]), frames, why);
}

// Checks the sprite sheets have a cell for everything levels.json uses. Called once the
// levels are loaded, so rendering never has to skip a sprite.
void hires_check_sheets(void) {
    check_sheet(HR_MINER, "miner.png", 32, 32, 4, "4 frames");
    check_sheet(HR_NPCS, "npcs.png", 32, 32, npcs_sprite_count() * 8, "8 frames per levels.json sprite");
    check_sheet(HR_PORTAL, "portals.png", 32, 32, num_levels + 1, "a portal per level, then the swordfish");
    check_sheet(HR_BOOT, "boot.png", 32, 32, 2, "plinth and boot");
    check_sheet(HR_TILES, "tiles.png", 16, 16, num_levels * MAX_SLOTS, "16 tiles per level");
}

void hires_quit(void) {
    int i;

    for (i = 0; i < HR_SHEETS; i++) {
        sheet_free(sheet[i]);
        sheet[i] = NULL;
    }
    text_close(fps_font);
    fps_font = NULL;
}

// The tiles in two passes, all the paper and then all the ink, as a renderer batches runs
// of the same kind of drawing. Each tile draws its rows top..bottom-1 (counted in low-res
// rows) in paper and ink from its gfx slot in tiles.png (a row per level), and the rest in
// bg. Slot -1 is a blank tile. A conveyor's low-res rows 0 and 2 scroll 4 px per phase in
// opposite directions. On The Final Barrier void tiles are left clear, to show the title
// picture in the low-res screen beneath.
static void draw_tiles(int fx, u8 fx_paper, u8 fx_ink) {
    SDL_Color   bg = colour(fx ? fx_paper : level_get_bg());
    int         pass, i, k, step = 4 * level_conveyor_phase();

    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < 512; i++) {
            TILE_RENDER t;
            int         tx = i % 32 * 16, ty = i / 32 * 16, top = 0, bottom = 8, frame, left;
            SDL_Color   paper, ink;

            level_get_render_tile(i, &t);
            if (t.type == T_VOID) {
                if (pass == 0 && game_level != TWENTY) fill(tx, ty, 16, 16, bg);
                continue;
            }
            if (t.shape == SHAPE_TOP_ROWS)
                bottom = t.data < 0 ? 0 : t.data > 8 ? 8 : t.data;
            else if (t.shape == SHAPE_BOTTOM_ROWS)
                top = t.data < 0 ? 0 : t.data > 8 ? 8 : t.data;

            if (pass == 0) {
                paper = fx ? bg : colour(t.type == T_SPACE && (t.data & B_BEAM) ? 6 : t.paper);
                if (top > 0 || bottom < 8) fill(tx, ty, 16, 16, bg);
                if (bottom > top) fill(tx, ty + top * 2, 16, (bottom - top) * 2, paper);
                continue;
            }
            if (t.slot < 0 || bottom <= top) continue;
            ink = colour(fx ? fx_ink : t.ink);
            frame = game_level * MAX_SLOTS + t.slot;
            left = t.type == T_CONVEYL ? 0 : t.type == T_CONVEYR ? 2 : -1;
            if (left < 0) {
                sheet_draw_part(sheet[HR_TILES], frame, &(SDL_Rect){0, top * 2, 16, (bottom - top) * 2},
                                tx, ty + top * 2, ink, 0);
                continue;
            }
            for (k = top; k < bottom; k++) {    // pixel c shows the tile's pixel (c + turn) & 15
                int turn = (k == left ? step : k == 2 - left ? 16 - step : 0) & 15;
                sheet_draw_part(sheet[HR_TILES], frame, &(SDL_Rect){turn, k * 2, 16 - turn, 2}, tx, ty + k * 2, ink, 0);
                if (turn)
                    sheet_draw_part(sheet[HR_TILES], frame, &(SDL_Rect){0, k * 2, turn, 2}, tx + 16 - turn, ty + k * 2,
                                    ink, 0);
            }
        }
    }
}

// NPCs are drawn solid: npcs.png has soft edges, but its pixels at alpha 128 or more are
// drawn fully in the NPC's ink (and the rest left clear), as they always looked.
static void draw_npcs(int fx, u8 fx_ink) {
    NPC_RENDER bots[8];
    int        i;

    npcs_get_render_data(bots);
    for (i = 0; i < 8; i++) {
        if (!bots[i].active) continue;
        sheet_draw(sheet[HR_NPCS], bots[i].gfx * 8 + bots[i].frame, bots[i].x * 2, bots[i].y * 2,
                   colour(fx ? fx_ink : bots[i].ink),
                   (bots[i].mirror ? SHEET_FLIP : 0) | SHEET_SOLID);
    }
}

// The miner in his own colours, or solid in the effect's ink; at the portal once the game
// is won.
static void draw_miner(int fx, u8 fx_ink) {
    MINER_RENDER m;
    int          hx, hy;

    miner_get_render_data(&m);
    if (game_is_victory()) {
        PORTAL_RENDER p;
        portal_get_render_data(&p);
        hx = p.x * 16;
        hy = p.y * 16 - 32;
    } else {
        hx = m.x * 2;
        hy = m.y * 2;
    }
    sheet_draw(sheet[HR_MINER], m.sprite_idx & 3, hx, hy, colour(fx_ink),
               (m.mirror ? SHEET_FLIP : 0) | (fx ? SHEET_SOLID : 0));
}

// The portal in two colours that swap as it flashes, or the swordfish in its own.
static void draw_portal(int fx, u8 fx_paper, u8 fx_ink) {
    PORTAL_RENDER p;
    int           px, py;

    portal_get_render_data(&p);
    if (!p.gfx) return;
    px = p.x * 16;
    py = p.y * 16;
    if (p.show_swordfish) {
        sheet_draw(sheet[HR_PORTAL], num_levels, px, py, colour(0), 0);
    } else {
        fill(px, py, 32, 32, colour(fx ? fx_paper : p.colour[p.flash ^ 1]));
        sheet_draw(sheet[HR_PORTAL], game_level, px, py, colour(fx ? fx_ink : p.colour[p.flash]), SHEET_SOLID);
    }
}

// The boot coming down on the miner, on his plinth, with its leg (a 2×2 checker) above it.
static void draw_gameover(void) {
    GAMEOVER_RENDER g;
    SDL_Color       white = colour(0x7), black = {0, 0, 0, 0xff};
    int             col_x, boot_py, r, c;

    gameover_get_render_data(&g);
    if (!g.active) return;
    col_x = g.boot_x * 2;
    boot_py = g.boot_visible ? g.boot_y * 2 : 96 * 2;
    if (boot_py > PLAY_H) boot_py = PLAY_H;

    sheet_draw(sheet[HR_BOOT], 0, col_x, 112 * 2, white, SHEET_SOLID);
    if (g.boot_visible)
        sheet_draw(sheet[HR_MINER], 0, col_x + 8, 96 * 2, white, 0);

    fill(col_x + 4, 0, 16, boot_py, black);
    for (r = 0; r < boot_py; r += 2)
        for (c = 4; c < 20; c += 2)
            if ((((col_x + c) >> 1) + (r >> 1)) & 1)
                fill(col_x + c, r, 2, r + 1 < boot_py ? 2 : 1, white);

    sheet_draw(sheet[HR_BOOT], 1, col_x, boot_py, white, SHEET_SOLID);
}

// The spare lives in the status bar, walking: the frame moves on every 8 drawn frames.
static void draw_lives(void) {
    int l;

    if (++lives_seq_tick >= 8) {
        lives_seq_tick = 0;
        lives_seq_idx  = (lives_seq_idx + 1) & 7;
    }
    for (l = 0; l < game_lives - 1; l++)
        sheet_draw(sheet[HR_MINER], lives_seq_idx & 3, (4 + l * 16) * 2, PLAY_H + 22 * 2, colour(0),
                   lives_seq_idx >= 4 ? SHEET_FLIP : 0);
}

// Draws the playfield and the low-res status bar on the canvas. On The Final Barrier and at
// game over, the low-res playfield is drawn first, to show where the hi-res one is clear.
void hires_render(SDL_Texture *lowres) {
    int fx;
    u8  fx_paper = 0, fx_ink = 0;

    fx = lives_get_colours(&fx_paper, &fx_ink) || trans_get_colours(&fx_paper, &fx_ink);

    if (game_level == TWENTY || game_is_gameover())
        SDL_RenderCopy(display_renderer(), lowres, &(SDL_Rect){0, 0, 256, 128}, &(SDL_Rect){0, 0, PLAY_W, PLAY_H});
    if (!game_is_gameover()) {
        draw_tiles(fx, fx_paper, fx_ink);
        draw_npcs(fx, fx_ink);
        draw_miner(fx, fx_ink);
        draw_portal(fx, fx_paper, fx_ink);
    }
    draw_gameover();

    SDL_RenderCopy(display_renderer(), lowres, &(SDL_Rect){0, 128, 256, 64}, &(SDL_Rect){0, PLAY_H, PLAY_W, 128});
    draw_lives();
}

// The miner on the title screen, at low-res pixel (236, 80).
void hires_draw_title_miner(void) {
    MINER_RENDER m;

    miner_get_seq_render_data(&m);
    sheet_draw(sheet[HR_MINER], m.sprite_idx & 3, 236 * 2, 80 * 2, colour(0), m.mirror ? SHEET_FLIP : 0);
}

// Frames drawn a second, top right, counted over each second.
void hires_draw_fps_overlay(void) {
    Uint32 now = SDL_GetTicks();

    fps_frames++;
    if (fps_last_tick == 0) fps_last_tick = now;
    if (now - fps_last_tick >= 1000) {
        snprintf(fps_text, sizeof fps_text, "%d", (int)(fps_frames * 1000u / (now - fps_last_tick)));
        fps_last_tick = now;
        fps_frames   = 0;
    }
    if (fps_font && fps_text[0])
        text_draw(fps_font, fps_text, CANVAS_W - text_width(fps_font, fps_text) - 2, 0, 1,
                  (SDL_Color){0xff, 0xff, 0xff, 0xff});
}
