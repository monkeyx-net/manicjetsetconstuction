#include <string.h>
#include <SDL.h>
#include <SDL_ttf.h>

#include "text.h"
#include "display.h"
#include "assets.h"

#define CACHE   256

struct FONT {
    TTF_Font    *ttf;
    int         style;
};

typedef struct {
    FONT        *font;
    char        *text;
    SDL_Texture *texture;
    int         w, h;
    unsigned    used;       // when last drawn, to find the one to drop when the cache is full
} ENTRY;

static ENTRY    cache[CACHE];
static unsigned drawCount;

FONT *text_open(const char *path, int size, int style) {
    FONT *font;

    if (!TTF_WasInit() && TTF_Init() != 0) {
        asset_problem("Cannot start SDL_ttf: %s", TTF_GetError());
        return NULL;
    }
    font = SDL_malloc(sizeof *font);
    if (!font) return NULL;
    font->ttf = TTF_OpenFont(path, size);
    font->style = style;
    if (!font->ttf) {
        asset_problem("Cannot load %s: %s", path, TTF_GetError());
        SDL_free(font);
        return NULL;
    }
    if (style == TEXT_SHARP) TTF_SetFontHinting(font->ttf, TTF_HINTING_NORMAL);
    if (style == TEXT_PIXEL) TTF_SetFontHinting(font->ttf, TTF_HINTING_NONE);
    return font;
}

static void drop(ENTRY *e) {
    SDL_DestroyTexture(e->texture);
    SDL_free(e->text);
    memset(e, 0, sizeof *e);
}

void text_close(FONT *font) {
    int i;

    if (!font) return;
    for (i = 0; i < CACHE; i++) {
        if (cache[i].font == font) drop(&cache[i]);
    }
    TTF_CloseFont(font->ttf);
    SDL_free(font);
}

int text_width(FONT *font, const char *text) {
    int w = 0;

    TTF_SizeUTF8(font->ttf, text, &w, NULL);
    return w;
}

int text_height(FONT *font) {
    return TTF_FontHeight(font->ttf);
}

// The cached texture of text, making it (in place of the least recently drawn) if need be.
static ENTRY *find(FONT *font, const char *text) {
    SDL_Color   white = {0xff, 0xff, 0xff, 0xff};
    SDL_Surface *s, *argb;
    ENTRY       *e = &cache[0];
    int         i;

    for (i = 0; i < CACHE; i++) {
        if (cache[i].font == font && !strcmp(cache[i].text, text)) return &cache[i];
        if (cache[i].used < e->used) e = &cache[i];
    }
    if (e->font) drop(e);

    s = font->style == TEXT_SMOOTH ? TTF_RenderUTF8_Blended(font->ttf, text, white)
                                   : TTF_RenderUTF8_Solid(font->ttf, text, white);
    if (!s) return NULL;
    argb = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);    // the key colour becomes clear
    SDL_FreeSurface(s);
    if (!argb) return NULL;
    e->texture = SDL_CreateTextureFromSurface(display_renderer(), argb);
    e->w = argb->w;
    e->h = argb->h;
    SDL_FreeSurface(argb);
    e->text = SDL_strdup(text);
    if (!e->texture || !e->text) {
        drop(e);
        return NULL;
    }
    SDL_SetTextureBlendMode(e->texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(e->texture, SDL_ScaleModeNearest);
    e->font = font;
    return e;
}

void text_draw(FONT *font, const char *text, int x, int y, int scale, SDL_Color ink) {
    ENTRY    *e;
    SDL_Rect dst;

    if (!font || !text[0] || !(e = find(font, text))) return;
    e->used = ++drawCount;
    dst = (SDL_Rect){x, y, e->w * scale, e->h * scale};
    SDL_SetTextureColorMod(e->texture, ink.r, ink.g, ink.b);
    SDL_SetTextureAlphaMod(e->texture, ink.a);
    SDL_RenderCopy(display_renderer(), e->texture, NULL, &dst);
}
