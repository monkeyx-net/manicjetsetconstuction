#include <stdio.h>
#include <string.h>
#include <SDL.h>
#include <SDL_image.h>

#include "sheet.h"
#include "display.h"
#include "json.h"
#include "assets.h"

enum { MODE_MASK, MODE_COLOUR };

struct SHEET {
    SDL_Texture *texture;
    SDL_Texture *solid;         // set pixels opaque white, for SHEET_SOLID (may be texture)
    int         cellW, cellH, columns, frames;
    int         scale;          // each image pixel drawn scale×scale
    int         colour;         // drawn in its own colours, not tinted
};

// Reads the JSON beside the PNG into sheet, checking it against the image's size.
static int read_sidecar(const char *png_path, int w, int h, SHEET *sheet, int *mode) {
    char        path[512];
    const char  *dot = strrchr(png_path, '.');
    JSON        *root, *cell, *m, *n;
    int         ok = 0, rows;

    snprintf(path, sizeof path, "%.*s.json", dot ? (int)(dot - png_path) : (int)strlen(png_path), png_path);
    root = json_parse_file(path);
    if (!root) {
        if (asset_file_exists(path)) {
            asset_problem("%s: bad JSON at line %d", path, json_error_line());
        } else {
            asset_problem("Cannot find %s (it describes %s)", path, png_path);
        }
        return 0;
    }
    cell = json_get(root, "cell");
    m = json_get(root, "mode");
    if (!cell || !json_is_array(cell) || json_length(cell) != 2 || !json_is_int(json_index(cell, 0)) ||
        !json_is_int(json_index(cell, 1)) || json_int(json_index(cell, 0)) < 1 || json_int(json_index(cell, 1)) < 1) {
        asset_problem("%s: \"cell\" must be [width, height]", path);
    } else if (strcmp(json_string(m), "mask") && strcmp(json_string(m), "colour")) {
        asset_problem("%s: \"mode\" must be \"mask\" or \"colour\"", path);
    } else {
        sheet->cellW = json_int(json_index(cell, 0));
        sheet->cellH = json_int(json_index(cell, 1));
        *mode = strcmp(json_string(m), "mask") ? MODE_COLOUR : MODE_MASK;
        sheet->columns = w / sheet->cellW;
        rows = h / sheet->cellH;
        ok = 1;
        if ((n = json_get(root, "columns"))) {
            if (!json_is_int(n) || json_int(n) < 1 || json_int(n) * sheet->cellW > w) {
                asset_problem("%s: %s is %d wide, too narrow for \"columns\"", path, png_path, w);
                ok = 0;
            } else {
                sheet->columns = json_int(n);
            }
        }
        sheet->frames = sheet->columns * rows;
        if (ok && (n = json_get(root, "frames"))) {
            if (!json_is_int(n) || json_int(n) < 1 || json_int(n) > sheet->frames) {
                asset_problem("%s: %s holds %d frames, fewer than \"frames\"", path, png_path, sheet->frames);
                ok = 0;
            } else {
                sheet->frames = json_int(n);
            }
        }
        sheet->scale = 1;
        if (ok && (n = json_get(root, "scale"))) {
            if (!json_is_int(n) || json_int(n) < 1 || json_int(n) > 16) {
                asset_problem("%s: \"scale\" must be a whole number from 1 to 16", path);
                ok = 0;
            } else {
                sheet->scale = json_int(n);
            }
        }
        if (ok && sheet->frames < 1) {
            asset_problem("%s: %s is %dx%d, smaller than one cell", path, png_path, w, h);
            ok = 0;
        }
    }
    json_free(root);
    return ok;
}

// A texture of px for drawing, or NULL after reporting why not.
static SDL_Texture *make_texture(SDL_Surface *px, const char *png_path) {
    SDL_Texture *t = SDL_CreateTextureFromSurface(display_renderer(), px);

    if (!t) {
        asset_problem("Cannot make a texture of %s (%dx%d): %s", png_path, px->w, px->h, SDL_GetError());
        return NULL;
    }
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    return t;
}

SHEET *sheet_load(const char *png_path) {
    SDL_Surface *img = IMG_Load(png_path), *px = NULL, *solid = NULL;
    SHEET       sheet = {0}, *out = NULL;
    int         mode, x, y, same = 1;       // same: the solid texture would be the sheet's own

    if (!img) {
        asset_problem("Cannot load %s: %s", png_path, IMG_GetError());
        return NULL;
    }
    px = SDL_ConvertSurfaceFormat(img, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(img);
    if (!px) {
        asset_problem("Cannot convert %s: %s", png_path, SDL_GetError());
        return NULL;
    }
    if (read_sidecar(png_path, px->w, px->h, &sheet, &mode) && (solid = SDL_DuplicateSurface(px))) {
        for (y = 0; y < px->h; y++) {
            Uint32 *row = (Uint32 *)((Uint8 *)px->pixels + y * px->pitch);
            Uint32 *srow = (Uint32 *)((Uint8 *)solid->pixels + y * solid->pitch);
            for (x = 0; x < px->w; x++) {
                Uint32 a = row[x] >> 24;
                if (a < 128) {
                    row[x] = 0;
                } else if (mode == MODE_MASK) {
                    row[x] = a << 24 | 0xffffff;
                } else {
                    row[x] |= 0xff000000u;
                }
                srow[x] = a < 128 ? 0 : 0xffffffffu;
                same &= row[x] == srow[x];
            }
        }
        sheet.colour = mode == MODE_COLOUR;
        sheet.texture = make_texture(px, png_path);
        sheet.solid = same ? sheet.texture : make_texture(solid, png_path);
        if (sheet.texture && sheet.solid && (out = SDL_malloc(sizeof *out))) {
            *out = sheet;
        } else {
            if (sheet.solid && sheet.solid != sheet.texture) SDL_DestroyTexture(sheet.solid);
            if (sheet.texture) SDL_DestroyTexture(sheet.texture);
        }
    }
    SDL_FreeSurface(solid);
    SDL_FreeSurface(px);
    return out;
}

void sheet_free(SHEET *sheet) {
    if (sheet) {
        if (sheet->solid != sheet->texture) SDL_DestroyTexture(sheet->solid);
        SDL_DestroyTexture(sheet->texture);
        SDL_free(sheet);
    }
}

int sheet_frames(const SHEET *sheet) {
    return sheet->frames;
}

int sheet_cell_w(const SHEET *sheet) {
    return sheet->cellW;
}

int sheet_cell_h(const SHEET *sheet) {
    return sheet->cellH;
}

void sheet_draw_part(const SHEET *sheet, int frame, const SDL_Rect *part, int x, int y, SDL_Color ink, int flags) {
    SDL_Texture *t = flags & SHEET_SOLID ? sheet->solid : sheet->texture;
    SDL_Rect    src, dst;

    if (frame < 0 || frame >= sheet->frames) return;
    src.x = frame % sheet->columns * sheet->cellW + part->x;
    src.y = frame / sheet->columns * sheet->cellH + part->y;
    src.w = part->w;
    src.h = part->h;
    dst = (SDL_Rect){x, y, part->w * sheet->scale, part->h * sheet->scale};
    if (sheet->colour && !(flags & SHEET_SOLID)) {
        SDL_SetTextureColorMod(t, 0xff, 0xff, 0xff);
    } else {
        SDL_SetTextureColorMod(t, ink.r, ink.g, ink.b);
    }
    if (flags & SHEET_FLIP) {
        SDL_RenderCopyEx(display_renderer(), t, &src, &dst, 0, NULL, SDL_FLIP_HORIZONTAL);
    } else {
        SDL_RenderCopy(display_renderer(), t, &src, &dst);     // the software renderer's fast path
    }
}

void sheet_draw(const SHEET *sheet, int frame, int x, int y, SDL_Color ink, int flags) {
    SDL_Rect whole = {0, 0, sheet->cellW, sheet->cellH};

    sheet_draw_part(sheet, frame, &whole, x, y, ink, flags);
}
