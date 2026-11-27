# Rock n' Roll Racing for Windows and Linux

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

A native PC port of **Rock n' Roll Racing**, the 1994 racing game by Blizzard
Entertainment (then Silicon & Synapse) and Interplay for the Sega Mega Drive /
Genesis. The game's 68000 code and its Z80 sound driver were translated into
C++; it runs on SDL3. It is not an emulator: there is no emulated console at
run time.

## Your own ROM

No game data is included. You need your own dump of *Rock n' Roll Racing (USA)*
(1 MB, CRC32 `6abab577`). On the first start the port asks for it (or takes
`--rom PATH`) and extracts the game data from it into `data/` next to the
executable. After that the ROM is no longer needed.

The data is kept as files you can open: graphics as indexed PNG images
(`res/*_tiles.png`, `gfx/cars.png`; the colours are for viewing, the game
applies its own palettes), palettes as PNG swatches (`res/*_palette.png`),
screen layouts as text (`res/*_map.txt`), the game's strings as text
(`text/strings.txt`, a line per string, other bytes as `{XX}`), Larry's speech
as WAV files (`sound/`). The game program's tables are binary files named
after the routine that reads them, grouped by the source file translating it
(`tables/hub/place_cursor_0303A.bin`: the ROM address last; the background's
scenery lists by planet); unidentified bytes stay in `bin/program.bin`.
Tracks and music stay binary too (`bin/data.bin`).
Edited files are loaded as long as they keep their size: the same number of
tiles, strings the same length, samples the same length.

## What the port does

- Runs the original game logic: races, the AI, weapons, the seasons and the
  ending behave as on the console, recorded races included.
- Plays the music and the sound effects with the original sound driver on
  emulated YM2612 chips, one for the music and one for the effects, so
  effects never cut voices from the music; Larry's speech is mixed in on its
  own, holding neither.
- Draws the race at its own pixel size in a wide view: far more of the track
  is visible than on the console (at 16:9 about 2.5 times as wide and twice as
  high); the panel and the laps stay at the corners. Two players get a view
  each, one above the other.
- Draws the other screens at twice their size (the largest whole scale that
  fits), centred.

## Download

Get the zip for your system from [Releases](../../releases):

- **Windows:** `rrr-<version>-Windows-x64.zip`. Unpack it and run `rrr.exe`.
- **Linux:** `rrr-<version>-Linux-x64.tar.gz`. Install SDL3 from your distribution, unpack, and run `./rrr`.

## Build

Needs CMake, a C++20 compiler and SDL3.

```sh
cmake -S . -B build -G Ninja
cmake --build build      # writes ./rrr
./rrr                    # [--rom DUMP] [--size W H]
```

The picture is 448 lines high and as wide as the window's shape; `--size W H`
fixes it (`--size 320 224` gives the console's picture). It starts fullscreen;
Alt+Enter toggles a window.

## Controls

Keyboard: W A S D = d-pad, numpad 1 / 2 / 3 = A / B / C, Space =
Start. Game controllers work through SDL (X / A / B = A / B / C).

## License

The project has parts with different owners:

- **Port code:** the files in `src/` outside `src/game/` and `src/ymfm/`, and the build files are under the [MIT License](https://opensource.org/license/mit).
- **Game code:** `src/game/` is translated from the original Rock n' Roll Racing and
  stays © its original owners (Blizzard Entertainment, Interplay).
- **Game data:** not included; it is extracted from your own ROM and stays © its original owners.
- **Libraries:** `src/ymfm/` is [ymfm](https://github.com/aaronsgiles/ymfm) by Aaron Giles
  (BSD-3-Clause). The Windows release includes SDL3 (zlib license).
