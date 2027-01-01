# engine: code shared by every game, built as a static library that each game links.
# Games call this Makefile; `make` builds $(O)/libengine.a, `make web` builds the
# Emscripten one in $(WO).

CC ?= gcc
AR ?= ar
EMCC ?= emcc
EMAR ?= emar
SDL2_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null)

CFLAGS ?= -O -MMD $(SDL2_CFLAGS)
WEBCFLAGS = -O2 -sUSE_SDL=2 -sUSE_SDL_MIXER=2 -sUSE_SDL_IMAGE=2

O  ?= linux
WO ?= webobj

SRCS    = json.c assets.c sound.c input.c loop.c record.c frames.c display.c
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

clean:
	rm -rf $(O) $(WO)

.PHONY:	all web clean

-include $(O)/*.d
