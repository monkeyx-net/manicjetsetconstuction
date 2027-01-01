# engine: code shared by every game, built as a static library that each game links.
# Games call this Makefile; `make` builds $(O)/libengine.a, `make web` builds the
# Emscripten one in $(WO).

CC ?= gcc
AR ?= ar
EMCC ?= emcc
EMAR ?= emar
SDL2_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null)

CFLAGS ?= -O -MMD $(SDL2_CFLAGS)
WEBCFLAGS = -O2 -sUSE_SDL=2 -sUSE_SDL_MIXER=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_TTF=2

O  ?= linux
WO ?= webobj

SRCS    = json.c assets.c sound.c input.c loop.c record.c frames.c display.c sheet.c text.c indexed.c
OBJS    = $(patsubst %.c,$(O)/%.o,$(SRCS))
WEBOBJS = $(patsubst %.c,$(WO)/%.o,$(SRCS))

all:	$(O)/libengine.a

web:	$(WO)/libengine.a

$(O)/libengine.a:	$(OBJS)
	$(AR) rcs $@ $^

$(WO)/libengine.a:	$(WEBOBJS)
	$(EMAR) rcs $@ $^

$(O)/%.o:	%.c
	@mkdir -p $(O)
	$(CC) $(CFLAGS) -c $< -o $@

$(WO)/%.o:	%.c
	@mkdir -p $(WO)
	$(EMCC) $(WEBCFLAGS) -c $< -o $@

# Checks the drawing code headless (see tests/drawtest.c).
check:	$(O)/drawtest
	$(O)/drawtest $(O) ../games/jsw/gfx/fonts/JetSetWilly-Small.ttf

$(O)/drawtest:	tests/drawtest.c $(O)/libengine.a
	$(CC) $(CFLAGS) -I. $< $(O)/libengine.a -o $@ $(shell sdl2-config --libs) -lSDL2_image -lSDL2_ttf

clean:
	rm -rf $(O) $(WO)

.PHONY:	all web check clean

-include $(O)/*.d
