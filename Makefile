# retro-construction: a shared engine and the games built on it

GAMES = mm jsw

all:	$(GAMES)

$(GAMES):
	$(MAKE) -C games/$@

web:
	for g in $(GAMES); do $(MAKE) -C games/$$g web || exit 1; done

# Serves both web builds (run make web first): http://localhost:8080/mm/web/ and /jsw/web/
serve:
	python3 -m http.server 8080 --directory games

# Fails if either web build does not start and play in Firefox (tests/webcheck.mjs); after make web
web-check:
	for g in $(GAMES); do node tests/webcheck.mjs games/$$g/web || exit 1; done

# Fails if either game's gameplay has changed (see games/*/tests/sim.sha256)
sim-check:
	for g in $(GAMES); do $(MAKE) -C games/$$g sim-check || exit 1; done

# Fails if either game's save states or replays do not carry on exactly (games/*/tests/roundtrip.c)
roundtrip-check:
	for g in $(GAMES); do $(MAKE) -C games/$$g roundtrip-check || exit 1; done

# Fails if the engine's drawing (sheets, text, indexed screen) goes wrong (engine/tests/drawtest.c)
engine-check:
	$(MAKE) -C engine check

clean:
	$(MAKE) -C engine clean
	for g in $(GAMES); do $(MAKE) -C games/$$g clean || exit 1; done

.PHONY:	all web serve web-check sim-check roundtrip-check engine-check clean $(GAMES)
