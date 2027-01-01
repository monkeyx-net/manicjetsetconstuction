#include "misc.h"

#include "video.h"

// The low-res screen's collision pixels, 256×192: what each pixel holds (bit 0 for anything
// solid, with B_LEVEL, B_NPC and B_WILLY). Willy's collisions and the rope grab read them.
// Nothing here is shown: hires.c draws the picture from the game state.
static u8       videoPixel[WIDTH * HEIGHT];

int video_get_pixel(int pos) {
    return videoPixel[pos];
}

void video_draw_rope_seg(int pos) {
    videoPixel[pos] = 1;
}

void video_draw_arrow(int pos, int dir) {
    int     bit;

    pos += dir;
    videoPixel[pos] |= B_NPC | 1;
    videoPixel[pos + 6] |= B_NPC | 1;
    pos += WIDTH;
    videoPixel[pos + WIDTH] |= B_NPC | 1;
    videoPixel[pos + WIDTH + 6] |= B_NPC | 1;
    pos -= dir;

    for (bit = 0; bit < 8; bit++, pos++) {
        videoPixel[pos] |= B_NPC | 1;
    }
}

void video_draw_tile(int tile, u8 *what) {
    int     row, bit;
    int     pos = TILE2PIXEL(tile) + 7;
    int     pixel;
    u8      byte;

    for (row = 0; row < 8; row++, pos += WIDTH, what++) {
        pixel = pos;
        byte = *what;
        for (bit = 0; bit < 8; bit++, pixel--, byte >>= 1) {
            videoPixel[pixel] = byte & B_LEVEL;
        }
    }
}

// Returns 1 if Willy touches an NPC.
int video_draw_miner(int pos, u16 *line) {
    int     row, bit;
    int     pixel;
    u16     word;
    int     die = 0;

    pos &= ~7;
    pos += 15;

    for (row = 0; row < 16; row++, pos += WIDTH, line++) {
        pixel = pos;
        word = *line;
        for (bit = 0; bit < 16; bit++, pixel--, word >>= 1) {
            if (word & 1) {
                if (videoPixel[pixel] & B_NPC) {
                    die = 1;
                }

                videoPixel[pixel] |= B_WILLY | 1;
            }
        }
    }

    return die;
}

void video_draw_npc(int pos, u16 *line) {
    int     row, bit;
    int     pixel;
    u16     word;

    pos += 15;

    for (row = 0; row < 16; row++, pos += WIDTH, line++) {
        pixel = pos;
        word = *line;
        for (bit = 0; bit < 16; bit++, pixel--, word >>= 1) {
            if (word & 1) {
                videoPixel[pixel] |= B_NPC | 1;
            }
        }
    }
}

void video_draw_sprite(int pos, u16 *line) {
    int     row, bit;
    int     pixel;
    u16     word;

    pos += 15;

    for (row = 0; row < 16; row++, pos += WIDTH, line++) {
        pixel = pos;
        word = *line;
        for (bit = 0; bit < 16; bit++, pixel--, word >>= 1) {
            videoPixel[pixel] = word & 1;
        }
    }
}
