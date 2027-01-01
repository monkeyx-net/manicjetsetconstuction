#ifndef VIDEO_H
#define VIDEO_H
#include <SDL.h>

// Tile-data flags for the Solar Power Generator beam: what is standing in a beam tile.
#define B_NPC    2
#define B_MINER  4
#define B_BEAM   8

// The playfield is 32×16 tiles of 8×8 pixels; a pixel index is y * WIDTH + x.
#define TILE2PIXEL(t)   (((t) / 32) * 8 * WIDTH + ((t) % 32) * 8)

#define KEYBOARD    128 * WIDTH

typedef struct { u8 ink; const char *text; } TICKER_SEG;

typedef enum { VIDEO_FONT_SMALL, VIDEO_FONT_LARGE, VIDEO_FONT_TITLE, VIDEO_FONT_EXTRA_LARGE, VIDEO_FONT_COUNT } VIDEO_FONT;

#endif
