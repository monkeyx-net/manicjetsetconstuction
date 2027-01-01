# Retro Construction

Two ZX Spectrum classics that you can play and edit, built on one shared SDL2 engine.

| Folder | What it is |
|--------|------------|
| [`games/mm`](games/mm/README.md) | Manic Miner Construction Kit: 61 levels |
| [`games/jsw`](games/jsw/README.md) | Jet Set Willy Construction Kit |
| `engine` | The code both games share: display, drawing, text, sound, input, timing, save and replay files, JSON |

Each game is its own program, with its own `levels.json`, graphics, sound and browser-based
editor. Its README covers controls, features and the editor.

## Build

Needs a C compiler, Make, SDL2, SDL2_image, SDL2_mixer and SDL2_ttf. The web build needs
Emscripten.

```
make            # both games
make mm         # Manic Miner only
make jsw        # Jet Set Willy only
make web        # web builds of both
make serve      # serve both web builds, after make web
```

Run each game from its own folder, where it finds its assets:

```
cd games/mm && ./manicminer
cd games/jsw && ./jetsetwilly
```

With `make serve` running, open <http://localhost:8080/mm/web/> or
<http://localhost:8080/jsw/web/>. Each game's editor is at `editor/` under its address.

## Checks

```
make sim-check        # fails if either game's gameplay has changed
make roundtrip-check  # fails if saves or replays do not carry on exactly
make engine-check     # fails if the engine's drawing goes wrong
make web-check        # fails if a web build does not start in Firefox (after make web; needs Node 22+)
```

## Versions

[CHANGELOG.md](CHANGELOG.md) covers the repo as a whole, from v0.1.1. Each game also has its
own version and changelog ([Manic Miner](games/mm/CHANGELOG.md),
[Jet Set Willy](games/jsw/CHANGELOG.md)), which set its release tags (`mm-v…`, `jsw-v…`).

## Origins

The games were imported from
[Manic-Miner-Construction](https://github.com/monkeyx-net/Manic-Miner-Construction) and
[JetSetWilly-Construction](https://github.com/monkeyx-net/JetSetWilly-Consrtuction), which
keep their earlier history. Those are forks of Steve Clark's SDL2 ports,
[fawtytoo/ManicMiner](https://github.com/fawtytoo/ManicMiner) and
[fawtytoo/JetSetWilly](https://github.com/fawtytoo/JetSetWilly). The original games are by
Matthew Smith.

## Licence

- Everything outside `games/`, including the engine: MIT, see [LICENSE](LICENSE).
- `games/mm` and `games/jsw`: zlib, as altered versions of Steve Clark's ports. See
  [games/mm/LICENCE](games/mm/LICENCE) and [games/jsw/LICENCE](games/jsw/LICENCE).
