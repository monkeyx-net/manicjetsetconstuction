#include <SDL.h>

#include "indexed.h"
#include "display.h"

static SDL_Texture  *texture;
static Uint8        *indices;
static Uint32       palette[256];
static int          width, height;
static int          stale;          // the texture does not yet show the indices and palette

int indexed_open(int w, int h) {
    indexed_close();
    texture = SDL_CreateTexture(display_renderer(), SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    indices = SDL_calloc((size_t)w * h, 1);
    if (!texture || !indices) {
        indexed_close();
        return 0;
    }
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
    width = w;
    height = h;
    stale = 1;
    return 1;
}

void indexed_close(void) {
    if (texture) SDL_DestroyTexture(texture);
    SDL_free(indices);
    texture = NULL;
    indices = NULL;
}

Uint8 *indexed_pixels(void) {
    stale = 1;
    return indices;
}

void indexed_set_palette(int first, int count, const SDL_Color *colours) {
    int i;

    for (i = 0; i < count && first + i < 256; i++) {
        const SDL_Color *c = &colours[i];
        palette[first + i] = (Uint32)c->a << 24 | (Uint32)c->r << 16 | (Uint32)c->g << 8 | c->b;
    }
    stale = 1;
}

void indexed_draw(const SDL_Rect *dst) {
    void    *pixels;
    int     pitch, x, y;

    if (!texture) return;
    if (stale && SDL_LockTexture(texture, NULL, &pixels, &pitch) == 0) {
        for (y = 0; y < height; y++) {
            Uint32      *row = (Uint32 *)((Uint8 *)pixels + y * pitch);
            const Uint8 *in = indices + y * width;
            for (x = 0; x < width; x++) row[x] = palette[in[x]];
        }
        SDL_UnlockTexture(texture);
        stale = 0;
    }
    SDL_RenderCopy(display_renderer(), texture, NULL, dst);
}
