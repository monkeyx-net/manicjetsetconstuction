#include <SDL.h>

// A sheet is a PNG of equal cells (frames), numbered across then down, described by a JSON
// file beside it with the same name (npcs.png → npcs.json):
//
//   { "cell": [32, 32], "mode": "mask", "columns": 8, "frames": 64, "scale": 1 }
//
// cell and mode are needed; columns and frames are optional and default to all the image
// holds; scale (default 1) draws each of the image's pixels as a scale×scale square.
// Modes, where a pixel is "set" when its alpha is at least 128:
//   mask    set pixels are drawn in the ink colour, keeping their alpha; others are clear
//   colour  set pixels are drawn in their own colours, opaque; others are clear
// Load sheets after display_open.

typedef struct SHEET SHEET;

// Problems (missing file, bad JSON, cells that do not fit) go to asset_problem; returns NULL.
SHEET *sheet_load(const char *png_path);
void   sheet_free(SHEET *sheet);

// The cell's size in the image, before "scale".
int    sheet_frames(const SHEET *sheet);
int    sheet_cell_w(const SHEET *sheet);
int    sheet_cell_h(const SHEET *sheet);

// Flags for drawing:
//   SHEET_FLIP   mirrors the cell left to right
//   SHEET_SOLID  draws every set pixel opaque in ink, whatever the mode and the pixel's alpha
enum { SHEET_FLIP = 1, SHEET_SOLID = 2 };

// Draws frame at canvas pixel (x, y). ink is used by mask sheets and by SHEET_SOLID.
void   sheet_draw(const SHEET *sheet, int frame, int x, int y, SDL_Color ink, int flags);

// As sheet_draw, but only part of the cell (part is relative to the cell's corner, in the
// image's pixels), drawn with its corner at (x, y); SHEET_FLIP mirrors the part.
void   sheet_draw_part(const SHEET *sheet, int frame, const SDL_Rect *part, int x, int y, SDL_Color ink, int flags);
