# Retro Construction — Changelog

Versions of the repo as a whole. Each lists the commits it covers. The games' own versions
are in [games/mm/CHANGELOG.md](games/mm/CHANGELOG.md) and
[games/jsw/CHANGELOG.md](games/jsw/CHANGELOG.md).

### [v0.1.8](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.8) (2027-01-01)

- Added the MIT licence (for everything outside `games/`), this changelog and the main README.

### [v0.1.7](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.7) (2027-01-01)

Commits `c32e906` to `50816d2`

- Removed the old low-res screen. Jet Set Willy keeps only the pixels its collisions need.
- The gameplay checks now compare game state instead of the low-res picture.
- Removed tools and assets that were no longer used.

### [v0.1.6](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.6) (2027-01-01)

Commits `5b6acf7` to `14f8d5d`

- Both games draw every screen through the engine, including loaders, titles, menus and status bars.
- Sheets can be drawn at a whole-number scale, and pixel fonts have their own text style.
- Manic Miner: fixed the save message rubbing holes in "Score", and stale pixels above the air bar.

### [v0.1.5](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.5) (2027-01-01)

Commits `46af5ad` to `09fc92e`

- Engine drawing added: sprite sheets, cached text and a colour-cycling screen, with `make engine-check`.
- Both games draw their playfields with it.
- Added `make render` to each game, which hashes every frame to show up drawing changes.
- Manic Miner: moving guardians have crisp edges.

### [v0.1.4](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.4) (2027-01-01)

Commit `2ac4cdc`

- Both games draw on a fixed 512×384 picture, scaled to the window, with HiDPI support.
- F10 switches between whole-number, fit and sharp scaling.
- Scaling mode, fullscreen and window size are remembered.
- `-s N` now means N times 512×384 (1–4).

### [v0.1.3](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.3) (2027-01-01)

Commits `5010c44` to `0f491b8`

- Save states and replays carry on exactly where they left off, tested by `make roundtrip-check`.
- Both games share one save and replay format, and damaged files are rejected.
- **Older saves and replays no longer load.**

### [v0.1.2](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.2) (2027-01-01)

Commits `4be497d` to `b0ad6de`

- Shared engine started: JSON, asset checks, sound, input and timing.
- Manic Miner runs at the right speed whatever the screen's refresh rate, including on the web.
- Jet Set Willy: controller B is Escape, and Alt+Enter toggles fullscreen.
- One CI workflow builds and releases both games.
- Web build outputs are no longer committed.

### [v0.1.1](https://github.com/monkeyx-net/manicjetsetconstuction/releases/tag/v0.1.1) (2027-01-01)

Commits `01e084a` to `b8186ba`

- Imported Manic Miner Construction and Jet Set Willy Construction into one repo.
