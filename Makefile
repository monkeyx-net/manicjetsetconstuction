# retro-construction: a shared engine and the games built on it

GAMES = mm jsw

all:	$(GAMES)

$(GAMES):
	$(MAKE) -C games/$@

web:
	for g in $(GAMES); do $(MAKE) -C games/$$g web || exit 1; done

# Fails if either game's gameplay has changed (see games/*/tests/sim.sha256)
sim-check:
	for g in $(GAMES); do $(MAKE) -C games/$$g sim-check || exit 1; done

# Fails if either game's save states or replays do not carry on exactly (games/*/tests/roundtrip.c)
roundtrip-check:
	for g in $(GAMES); do $(MAKE) -C games/$$g roundtrip-check || exit 1; done

clean:
	$(MAKE) -C engine clean
	for g in $(GAMES); do $(MAKE) -C games/$$g clean || exit 1; done

.PHONY:	all web sim-check roundtrip-check clean $(GAMES)
