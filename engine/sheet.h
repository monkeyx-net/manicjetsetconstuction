#include <SDL.h>

// A sheet is a PNG of equal cells (frames), numbered across then down, described by a JSON
// file beside it with the same name (npcs.png → npcs.json):
//
//   { "cell": [32, 32], "mode": "mask", "columns": 8, "frames": 64 }
//
// cell and mode are needed; columns and frames are optional and default to all the image
// holds. Modes, where a pixel is "set" when its alpha is at least 128:
//   mask    set pixels are drawn in the ink colour, keeping their alpha; others are clear
//   colour  set pixels are drawn in their own colours, opaque; others are clear
// Load sheets after display_open.

typedef struct SHEET SHEET;

// Problems (missing file, bad JSON, cells that do not fit) go to asset_problem; returns NULL.
SHEET *sheet_load(const char *png_path);
void   sheet_free(SHEET *sheet);

int    sheet_frames(const SHEET *sheet);
int    sheet_cell_w(const SHEET *sheet);
int    sheet_cell_h(const SHEET *sheet);

// Draws frame at canvas pixel (x, y). ink is used by mask sheets, ignored by colour ones.
// flip mirrors the cell left to right.
void   sheet_draw(const SHEET *sheet, int frame, int x, int y, SDL_Color ink, int flip);

// As sheet_draw, but only part of the cell (part is relative to the cell's corner), drawn
// with its corner at (x, y); flip mirrors the part.
void   sheet_draw_part(const SHEET *sheet, int frame, const SDL_Rect *part, int x, int y, SDL_Color ink, int flip);
