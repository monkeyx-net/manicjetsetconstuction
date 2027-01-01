# manic miner

TARGET = manicminer

DESKTOP = manicminer.desktop
ICON = manicminer.png

LOCAL = ~/.local

CC ?= gcc
SDL2_CFLAGS  := $(shell sdl2-config --cflags 2>/dev/null)
SDL2_LIBS    := $(shell sdl2-config --libs 2>/dev/null)
TTF_CFLAGS   := $(shell pkg-config --cflags SDL2_ttf 2>/dev/null)
TTF_LIBS     := $(shell pkg-config --libs SDL2_ttf 2>/dev/null || echo "-lSDL2_ttf")

CFLAGS ?= -O -MMD $(SDL2_CFLAGS) $(TTF_CFLAGS)
LDFLAGS ?= $(SDL2_LIBS) $(TTF_LIBS) -lSDL2_image -lSDL2_mixer -lm

SRC = src
O ?= linux

OBJS = $(O)/main.o $(O)/video.o $(O)/loader.o $(O)/title.o $(O)/audio.o $(O)/miner.o $(O)/levels.o $(O)/game.o $(O)/portal.o $(O)/trans.o $(O)/gameover.o $(O)/npcs.o $(O)/victory.o $(O)/lives.o $(O)/solar_powered_generator.o $(O)/misc.o $(O)/savestate.o $(O)/replay.o $(O)/gamedata.o $(O)/hires.o $(O)/collision.o

BUILD = -DVERSION_HEADER

# Emscripten web build
EMCC    ?= emcc
W       = web
WO      = webobj
WEBCFLAGS  = -O2 -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_MIXER=2 -sUSE_SDL_TTF=2
WEBLDFLAGS = -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_MIXER=2 -sUSE_SDL_TTF=2 \
             -sSDL2_IMAGE_FORMATS='["png"]' \
             -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sNO_EXIT_RUNTIME=1 \
             --shell-file shell.html \
             --preload-file gfx/fonts \
             --preload-file sfx/music --preload-file sfx/sounds --preload-file gfx/sprites
WEBOBJS = $(patsubst $(O)/%,$(WO)/%,$(OBJS))

# Shared engine (../../engine), linked as a static library
ENGINE     = ../../engine
ENGINE_LIB = $(ENGINE)/$(O)/libengine.a
ENGINE_WEB = $(ENGINE)/$(WO)/libengine.a
override CFLAGS += -I$(ENGINE)
WEBCFLAGS += -I$(ENGINE)

all:	dir $(OBJS) engine
	$(CC) $(OBJS) $(ENGINE_LIB) -o $(TARGET) $(LDFLAGS)

# Headless regression harness: every module except main.c, plus tests/sim.c
SIM_OBJS = $(filter-out $(O)/main.o,$(OBJS))

sim:	dir $(SIM_OBJS) engine
	$(CC) $(CFLAGS) tests/sim.c $(SIM_OBJS) $(ENGINE_LIB) -o sim $(LDFLAGS)

# Fails if gameplay has changed: the sim's output against tests/sim.sha256. After an
# intended change, update it with: ./sim | sha256sum | cut -d' ' -f1 > tests/sim.sha256
sim-check:	sim
	test "$$(./sim | sha256sum | cut -d' ' -f1)" = "$$(cat tests/sim.sha256)"

# Save states and replays: loading a save, or playing a replay, must carry on exactly as
# the game did (tests/roundtrip.c)
# The drawing: tests/sim.c built to draw every frame and print a hash of the picture.
# Compare its output before and after a change to the drawing code.
render:	dir $(SIM_OBJS) engine
	$(CC) $(CFLAGS) -DRENDER tests/sim.c $(SIM_OBJS) $(ENGINE_LIB) -o render $(LDFLAGS)

roundtrip:	dir $(SIM_OBJS) engine
	$(CC) $(CFLAGS) tests/roundtrip.c $(SIM_OBJS) $(ENGINE_LIB) -o roundtrip $(LDFLAGS)

roundtrip-check:	roundtrip
	./roundtrip

sprites:
	python3 tools/gen_sprites.py
	python3 tools/gen_title.py

audio:
	python3 tools/gen_audio.py

$(O)/loader.o:
	$(CC) $(CFLAGS) $(BUILD) -c $(SRC)/loader.c -o $@

$(O)/%.o:	$(SRC)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

web:	webdir $(WEBOBJS) engine-web
	python3 tools/fmt_levels.py --check
	$(EMCC) $(WEBOBJS) $(ENGINE_WEB) -o $(W)/index.html $(WEBLDFLAGS)
	cp levels.json $(W)/levels.json
	cp gfx/sprites/tiles.png $(W)/tiles.png

$(WO)/loader.o:	$(SRC)/loader.c
	$(EMCC) $(WEBCFLAGS) $(BUILD) -c $(SRC)/loader.c -o $@

$(WO)/%.o:	$(SRC)/%.c
	$(EMCC) $(WEBCFLAGS) -c $< -o $@

engine:
	$(MAKE) -C $(ENGINE) O=$(O)

engine-web:
	$(MAKE) -C $(ENGINE) web WO=$(WO)

.PHONY:	engine engine-web

clean:
	rm -rf $(O) $(WO) $(TARGET) sim roundtrip render
	rm -f $(W)/index.html $(W)/index.js $(W)/index.wasm $(W)/index.data $(W)/levels.json $(W)/tiles.png

fmt-levels:
	python3 tools/fmt_levels.py

serve:
	python3 -m http.server 8080 --directory $(W)

dir:
	@mkdir -p $(O)

webdir:
	@mkdir -p $(W) $(WO)

-include $(O)/*.d

# manic miner
