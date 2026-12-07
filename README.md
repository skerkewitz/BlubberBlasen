# Blubber Blasen

A non-commercial single-screen co-op bubble platformer inspired by the arcade classic *Bubble Bobble*, with the long-term goal of running on real Super Nintendo hardware.

> This is a hobby project. It is not affiliated with or endorsed by Taito or Nintendo. No original assets are distributed in this repository.

## Roadmap

The project is built in three stages:

| Stage | Goal | Status |
|-------|------|--------|
| 1 | Playable prototype on PC (C99 + raylib) | Done: playable version (100 rounds, boss, secret room, title, game over, high scores) |
| 2 | Split into game code and a "pseudo SNES" layer with a SNES-like API (sprites, tilemaps, palettes, memory layout) | Done: the game calls only superdevkit's console API, and the PC draws with Rachael, the kit's SNES in C; speed work (step 2b) is next |
| 3 | Port to real SNES hardware (65816 C compiler and/or assembly) | The whole game runs as a ROM (dampf, superdevkit) and plays like the PC version, but too slowly in busy rooms: see the [spike report](docs/snes-spike-report.md) |

The game code is written from day one so that it survives all three stages with minimal rewriting. See the architecture decisions below.

The steps in detail, including the stage 3 spike between the two halves of stage 2, are in [ROADMAP.md](ROADMAP.md). What a finished game still needs beyond that (art, story scenes, round structure, difficulty, options) is in [GAME-TODO.md](GAME-TODO.md).

### Version

The game has a version number `major.minor.revision`. It is set in one place, `GAME_VERSION` in `src/game/game.h`, and shown on the title screen. The roadmap stages above are separate from it.

## Architecture in short

- **Language:** C23, only the forms every compiler of the game takes: no `bool`, `nullptr`, `constexpr` or enums with a fixed type yet, which MSVC lacks ([ADR-0011](docs/adr/0011-c23-the-portable-subset.md)).
- **Platform layer:** raylib, used **only** in `src/platform/`. Game code never includes `raylib.h` ([ADR-0001](docs/adr/0001-c99-with-a-thin-platform-layer.md)).
- **SNES-shaped interface** between game and platform:
  - Input: one 16-bit button word per player per frame (SNES joypad bit layout).
  - Output: the game describes each frame as a sprite list (16 × 16 cells with logical palettes), two colour windows (a left and right edge per scanline with a colour inside) and two 8 × 8 tilemaps: layer 0 (room or title, 32 × 64 tiles, scrolls vertically, only shown below the HUD) and layer 1 (text, fixed). `src/game/video.c` turns that into what the SNES needs, through the console API of [superdevkit](#superdevkit) (`sdevkit/snes.h`): OAM entries, VRAM map rows, palettes, HDMA tables for the windows and colour math. On the console that is the SNES itself; on the PC, Rachael, the kit's SNES rebuilt in portable C, renders the 256 × 224 picture from it, and the platform scales it to the window (ADR-0005, ADR-0007).
  - Graphics: 24-bit PNGs (magenta = transparent) converted at build time into SNES tiles and palettes by `tools/gfx2c`, which checks the SNES limits. See [assets/README.md](assets/README.md).
  - Audio: sound effects requested by ID (one bit per effect per tick) and one music track ID; the platform streams the track.
  - Save RAM: 128 bytes (high score table in the first 64, options from byte 64) that the platform keeps in a file, like a battery-backed cartridge.
  - Time: the game is ticked exactly once per frame at 60 Hz.
- **Old-school game loop** ([ADR-0002](docs/adr/0002-old-school-game-loop-and-data.md)):
  - One main loop, top-level state machine (`enum` + `switch`).
  - Fixed-size, statically allocated object tables (`players[2]`, `enemies[8]`, ...). No ECS, no heap objects.
  - Fixed-point math only: 8.8 in `int16_t`, from the kit's `sdevkit/optional/fixed8_8.h`. No `float`/`double`, no `malloc`/`free` in game code.
  - All timers count frames. Levels and tables are `const` data ("ROM").
  - 16-bit LFSR random numbers; same seed + same input = same game (replays, regression tests).

## Repository layout

```
BlubberBlasen/
├── CMakeLists.txt
├── README.md
├── docs/
│   └── adr/                 # Architecture Decision Records
├── src/
│   ├── game/                # Portable game code (no raylib, no float, no malloc)
│   │   ├── game.h           #   interface to the platform (pad in; game_init, game_tick, game_vblank)
│   │   ├── internal.h       #   shared state and object tables
│   │   ├── game.c           #   state machine, screens, HUD
│   │   ├── level.c          #   tile collision, airflow, auto-tiling
│   │   ├── player.c enemy.c bubble.c item.c boss.c effect.c
│   │   ├── cpu.c            #   CPU partner (navigation, look-ahead dodging)
│   │   ├── debug.c          #   developer switches (BB_DEBUG builds only)
│   │   ├── hiscore.c text.c
│   │   └── level_data.h     #   level format shared with tools/map2c
│   ├── platform/            # platform_raylib.c: window, input, rendering, audio, 60 Hz tick
│   │                        #   debug_ui.cpp: Dear ImGui debug view (desktop debug builds, the only C++)
│   └── replay/              # recordings of games (development builds, PC only; uses stdio and malloc)
├── assets/                  # Graphics, sound and level files (see assets/README.md)
├── tools/                   # Host tools: map2c (levels -> const C arrays), gfx2c (graphics -> SNES tiles and
│                            #   palettes, checks the SNES limits), mapview (room previews), snescheck (the ROM
│                            #   against the PC, tick by tick); see tools/README.md
├── superdevkit.toml         # the project for superdevkit: sources, save RAM, sound effects, music
├── build_snes.sh            # builds the SNES ROM with superdevkit (--data: only the level and graphics data)
├── superdevkitw.sh          # the superdevkit command for this game; the kit's home comes from superdevkit.env (not committed)
└── tests/                   # Headless tests of the game library; replays/: stored recordings
```

Level data is generated at build time: CMake builds `map2c`, runs it over `assets/levels/*.map` and compiles the result (`build/generated/level_data.c`) into the game library. Graphics too: `gfx2c` turns `assets/gfx` into SNES tiles and palettes (`build/generated/gfx_data.c`) and stops the build when a graphic breaks a SNES limit (see `assets/README.md`).

## Prerequisites

| Tool | Version | Notes |
|------|---------|-------|
| C compiler | C23 capable | MSVC (Visual Studio 2026, `/std:clatest`), GCC 14, or Clang 18 |
| CMake | 3.21+ | |
| Git | any recent | |
| Ninja | optional | Faster builds |
| superdevkit | 0.10 or newer | a superdevkit home, see below |
| Java | JDK 25 or newer | for every build: superdevkit converts the sound effects (on Windows too, e.g. Eclipse Temurin) |
| sh | any | the SNES build's scripts: Linux, WSL or Git Bash on Windows |

raylib does **not** need to be installed. CMake fetches it automatically via `FetchContent` on the first configure (internet access required once).

### superdevkit

The game is built with superdevkit, a development kit for SNES games in C (not public yet): its console API and Rachael (the SNES rebuilt in C) for the PC and web builds, and dampf, its compiler, with its SNES library for the ROM (ADR-0007). The build needs a superdevkit home, the folder with `bin/superdevkit`, `bin/dampf` and `lib/` (in a checkout of superdevkit, `./gradlew installDist` writes one to `build/install/superdevkit`). Use a checkout of a release version of the kit, not its development branch.

Name it once in `superdevkit.env` in the project folder (not committed, each machine has its own):

```bash
SUPERDEVKIT_HOME=/home/<you>/superdevkit/build/install/superdevkit
```

`superdevkitw.sh` (the superdevkit command for this game), `build_snes.sh` and CMake read it from there. `SUPERDEVKIT_HOME` in the environment or `-DSUPERDEVKIT_HOME=...` for CMake work too and win over the file. Visual Studio on Windows reaches a home inside WSL by its UNC path, so it needs the path on the command line:

```bash
cmake -S . -B build "-DSUPERDEVKIT_HOME=\\wsl.localhost\<distribution>\home\<you>\superdevkit"   # from WSL: "$(wslpath -w <home>)"
```

CMake keeps the path in the build folder's cache, so it is given once per build folder. Every build converts the sound effects (`assets/sfx/sfx.json`) with superdevkit's converter, which runs on Java: configuring stops with a message when no JDK 25 or newer is found (on the `PATH` or through `JAVA_HOME`).

### Windows

Option A – Visual Studio 2022:
1. Install Visual Studio 2022 with the workload **"Desktop development with C++"** (includes MSVC and CMake).
2. Install [Git for Windows](https://git-scm.com/download/win).

Option B – MSYS2 / MinGW-w64:
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja git
```

### Linux (Debian/Ubuntu)

```bash
sudo apt install build-essential cmake ninja-build git \
    libasound2-dev libx11-dev libxrandr-dev libxi-dev libgl1-mesa-dev \
    libglu1-mesa-dev libxcursor-dev libxinerama-dev libwayland-dev libxkbcommon-dev
```

### macOS

```bash
xcode-select --install
brew install cmake ninja git
```

## Getting started

The game is built two ways for now (ADR-0010). The superdevkit command builds the SNES ROM and can build and run the desktop version with the kit's own window. CMake builds the PC version with the game's own frontend, which still has more for development (the bot, the start options, the debug panels, recordings with stepping back), the web version, the tests and the game's own tools (`map2c`, `gfx2c`, `snescheck`). The SNES build compiles the two converters it needs itself, so it does not need CMake. When the kit's desktop and web builds can do what the game's frontend does (the kit's M8), the CMake side goes.

| What | How |
| --- | --- |
| PC version for development, tests, tools | CMake, below |
| Web version | CMake with Emscripten, *Web build* |
| SNES ROM | `./build_snes.sh`, *SNES build* |
| Desktop with the kit's window | `./build_snes.sh --data`, then `./superdevkitw.sh run`, *Desktop from superdevkit* |

```bash
git clone https://github.com/<your-account>/BlubberBlasen.git
cd BlubberBlasen
echo "SUPERDEVKIT_HOME=$HOME/superdevkit/build/install/superdevkit" > superdevkit.env   # once, see "superdevkit"

# Configure (fetches raylib on first run)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug

# Build
cmake --build build --config Debug

# Run
./build/blubberblasen          # Linux / macOS / MinGW
.\build\Debug\blubberblasen.exe  # Visual Studio generator
```

`rungame.bat` (Windows) and `rungame.sh` (Linux, macOS, WSL) start the built game from the project folder and pass all arguments on, for example `rungame --replay build\Debug\recordings\<file>.bbr`. They take the Debug build if there is one, else Release. `./replay.sh <recording> [options]` plays a recording by its file name alone, for example `./replay.sh 20261115-165418-marked --jump 9300`; without arguments it lists the newest recordings.

With Visual Studio you can also simply open the folder (*File → Open → Folder*); it picks up `CMakeLists.txt` automatically.

The game finds its `assets/` folder next to the executable or, failing that, in the source tree it was built from. High scores are saved to `blubberblasen.sav` next to the executable. `F11` toggles full screen.

The picture goes through a retro TV filter when it is scaled into the window (platform layer only, the 256x224 framebuffer and `--shot` stay clean): SNES 15-bit colour, composite-style colour bleed, scanlines, an RGB aperture-grille mask (RGB phosphor stripes on the tube), a soft glow, a light vignette and curved glass (barrel distortion; the edges bulge outward and nothing of the picture is cut off), softer edges with slight colour fringes, like a real tube. Scanlines and mask fade out below 3x scale. `Tab` toggles the filter, `--no-crt` starts without it. [docs/RETRO-EFFECT.md](docs/RETRO-EFFECT.md) explains each effect and how to adjust it.

### Web build (WebAssembly)

Needs Emscripten (Arch: `sudo pacman -Syu emscripten`, then a new shell or `source /etc/profile.d/emscripten.sh`):

```bash
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release -DBB_DEBUG_SWITCHES=OFF
cmake --build build-web -j8
cd build-web && python3 -m http.server 8000      # then open http://localhost:8000/blubberblasen.html
```

The result is `blubberblasen.html`, `.js`, `.wasm` and `.data` (the assets, about 13 MB, mostly music). The page needs a web server (opening the file directly does not work), shows a "click to start" layer (browsers only allow sound and keyboard focus after a click) and keeps high scores and options in the browser (IndexedDB). The page is `web/shell.html`. `#nostart` at the end of the address skips the click layer and runs the game on a plain timer, for automated checks in headless browsers. The tools (`map2c`, `mapview`) are compiled to JavaScript in this build and run under Node.js during the build.

### SNES build

Needs a superdevkit home (see *superdevkit*); dampf brings its own preprocessor, assembler and linker. The script compiles the game's converters `map2c` and `gfx2c` with the host's C compiler (`cc`) into `build/hosttools`, again when their sources change (`CC=<compiler>` picks another compiler, `HOSTTOOLS=<dir>` ready-made tools, for example `build/tools/Debug` of a CMake build). On Windows it runs in Git Bash with the tools of the CMake build:

```bash
./build_snes.sh                 # or ./build_snes.sh --plan, --verbose: options go to superdevkit build
HOSTTOOLS=build/tools/Debug ./build_snes.sh     # Windows, Git Bash
```

The result is `build/snes/blubberblasen.sfc`, a 512 KB LoROM image for an emulator (Mesen for exact timing) or a flash cartridge, with `blubberblasen.dbg` next to it, which lets Mesen show the C source and the globals, and `blubberblasen.timing.txt`, the best and worst case of every function in master cycles (357,368 a frame). `build_snes.sh` converts the levels and graphics as plain C (`build/data`) and calls `superdevkit build snes`, which does the rest as `superdevkit.toml` says (ADR-0009): it converts the sound effects and writes `music.h` into `build/gen`, and dampf compiles the game, the data and the kit's library for the SNES, `lib/snes`: its start-up, the kit's splash screen and the main loop that calls `game_init`, `game_tick` and `game_vblank`. Options of `build_snes.sh` go to `superdevkit build` (`--verbose`, `--plan`). The game code is the same as on the PC. The sound samples are uploaded to the sound chip at the end of `game_init`, about two seconds in which the title already stands on the screen but does not move yet. The cartridge has 128 bytes of battery-backed save RAM for the high scores and options. No music yet: the SNES plays only songs made in Krautrecker, and the game's tracks are mp3 files.

**The ROM against the PC.** `snescheck` plays the game on Rachael as the kit's main loop plays the ROM (seed 0, no save RAM, no debug switches) with a simple bot on pad 1, and writes the pads and the checksum of every tick (the sprite table and both tilemaps) as a recording in the kit's format. The kit's `dev/replay.sh` plays it on the ROM in dampf's emulator and names the first tick whose checksum differs:

```bash
build/Debug/snescheck.exe --ticks 3600 -o build/snes/check.txt      # or build/snescheck on Linux
<superdevkit home>/dev/replay.sh build/snes/blubberblasen.sfc build/snes/check.txt
```

On both machines the game keeps the console's rhythm: `game_tick()` runs while the picture is drawn and only prepares; `game_vblank()` copies the sprite table into OAM and the rest into VRAM and CGRAM in the vertical blank, within a budget. Rachael on the PC enforces this: writes outside the vertical blank or over about 6.2 KB are lost and counted, and so are register writes while the picture is drawn, so tests notice them.

The game's line y is row y of the picture on both. The SNES draws row y from scanline y + 1 and never shows scanline 0, so `video.c` scrolls both backgrounds up by one line and writes a sprite's y as it is; HDMA's first table entry lands on row 0 by itself (measured in Mesen, ADR-0007).

Sound effects work the same way on every platform (ADR-0008): the game asks for them with `sdevkit_sfx_play`, superdevkit chooses the voices, and on the PC and in the browser Rachael's model of the SNES's sound chip plays them through raylib, the same samples the console plays. The music (mp3) plays on the PC and in the browser; the game asks for it with `sdevkit_music_play`, and the SNES plays none, since it plays only Krautrecker's songs (ADR-0009).

### Desktop from superdevkit (Linux, Windows)

The kit builds and runs the game on the desktop too, with its own frontend (ADR-0010). `superdevkitw.sh` is the superdevkit command for this game: it takes the kit from `superdevkit.env` and passes every argument on. The kit converts the sound and the music list itself, but not the levels and graphics, which come from the game's own tools: `./build_snes.sh --data` writes them to `build/data`, once and again after a change to `assets/levels` or `assets/gfx`.

```bash
./build_snes.sh --data               # the level and graphics data, build/data
./superdevkitw.sh build linux        # build/linux/blubberblasen
./superdevkitw.sh build win64        # build/win64/blubberblasen.exe (MSVC, also from WSL)
./superdevkitw.sh run                # builds and starts it
```

The window has the retro TV filter (`Tab`), sound and music, and keeps the save RAM in `blubberblasen.srm` next to the program. Every session is recorded in the kit's check format; `F11` marks the moment and saves it, and `--replay <file>` plays it (also on the ROM: `dev/replay.sh`). `F5` pauses, `F6` steps, `F7` runs fast, `F8` slowly. `--check <file>` runs a recording without a window and without sound and fails when a checksum differs: `snescheck`'s files work there too.

`F1` opens the kit's debug view beside the picture: pause and step, CGRAM, VRAM's tiles and the sprites, and what the game registers (`src/game/debug.c`): the debug switches, "spawn what" with a "spawn" button, "round" with "go to round", and "clear round". Hit boxes are drawn per kind (player green, enemy red, bubble blue, item yellow, boss magenta), the CPU partner's dangers red, and the air currents as boxes coloured by direction (up cyan, down orange, left white, right magenta). A change made there is not recorded.

The kit's desktop has no bot, no start options, no mute and no text panels yet; for those use the CMake build with its developer options and debug view. Both builds are development builds: `BB_DEBUG` is on wherever the compiler is not dampf, unless a build defines `BB_NO_DEBUG` (`game.h`).

### Tests

```bash
ctest --test-dir build -C Debug --output-on-failure
```

`tests/test_game.c` runs the game library without a window: score arithmetic, level data checks, a determinism check (same seed and input must give the same frames), a random bot that plays 30 minutes of game time, unit tests for the mechanics, and a room test in which the CPU partner plays both players in every round from 1 to 99, with co-op rescue and endless lives. A room fails only if no try out of 15 clears it within 3 minutes of game time; each try uses its own seed, because the same seed would play the same game again. Deaths are printed with their causes as information, not checked: they depend on the CPU partner and on chance as much as on the room. `BB_TRACE=600` prints the game state every 600 frames; `BB_DEATHS=1` prints the circumstances of the first CPU deaths; `BB_ROOMS=1` prints what is left in a room after a try that did not clear it.

Rachael herself, the kit's SNES in C, is tested in the kit (its `rachael_test.c`, which began as this game's `tests/test_snes.c`).

`tests/test_gfx.c` loads the graphics `gfx2c` made into Rachael, renders them and compares every pixel with the PNGs: the font, the tilesets, the title and every cell of every sprite sheet. The CTest tests `gfx2c_bad_*` check that `gfx2c` rejects art that breaks a limit, with the right reason.

`tests/test_replay.c` records a game, plays the recording back and checks that it gives the same game, and that a changed input or seed is noticed. It also plays every recording in `tests/replays/` (one test each, `replay_<name>`); see *Recordings*.

### Developer options

```bash
blubberblasen --autoplay --seed 7 --shot 300 --shot 900 --quit 1000
```

| Option | Effect |
|---|---|
| `--autoplay` | A simple built-in bot plays (sound off) |
| `--autoplay2` | Two bots play, one per player (sound off) |
| `--mute` | No sound |
| `--no-crt` | Start without the retro TV filter (`Tab` toggles it) |
| `--seed <n>` | Fixed random seed |
| `--round <n>` | New games start at round n |
| `--clear <tick>` | Remove all enemies at that tick, to see the end of a round |
| `--skip-intro` | No story pages after the title (`--autoplay` and `--round` imply it) |
| `--intro` | Show the story pages even with `--autoplay` or `--round` |
| `--ending <happy\|sad>` | Start with that ending, to look at it |
| `--invincible`, `--infinite-lives`, `--hitboxes`, `--air`, `--cpu-view` | Switch on those debug switches |
| `--rescue`, `--cpu2` | Set those options for this run (not saved) |
| `--options` | Start on the options screen |
| `--replay <file>` | Play a recording instead of the keyboard (see *Recordings*) |
| `--jump <tick>` | With `--replay`: run fast to that tick, then pause |
| `--record`, `--no-record` | Record a bot run too (normally only runs without `--autoplay` are recorded) / don't record this run |
| `--debug-ui` | Start with the debug view (see *Debug view*) |
| `--ui-shot <tick>` | With the debug view: save the whole window as `ui_shot.png` at that tick |

All developer options and debug switches exist only in builds with the CMake option `BB_DEBUG_SWITCHES` (on by default). Public builds configure with `-DBB_DEBUG_SWITCHES=OFF` and contain none of it; the tests need it on.

### Debug keys (development builds)

| Key | Effect |
|---|---|
| `F1` | CPU partner view: predicted danger positions (red dots, brighter = sooner) and the action it chose |
| `F2` | Invincibility |
| `F3` | Infinite lives |
| `F4` | Show hitboxes: a player's box and another object's box overlap exactly when the game counts a touch |
| `F5` | Show air currents |
| `F6` | No sticky bubbles: floating bubbles don't cling together (to compare) |
| `F7` / `F8` | Pause and step one frame at a time / next frame (`Shift`+`F8`: one frame back, `Ctrl`+`Shift`+`F8`: one second back, while replaying) |
| `F9` | Slow motion (quarter speed) |
| `F10` | Spawn the next item or special bubble in front of player 1 |
| `F12` | Vacuum walls: walls stop bubbles inside a vacuum (to compare with the default pass-through) |
| `Backspace` | Mark this moment in the recording ("that was weird!"); while replaying: jump to 3 s before the next mark |
| `--shot <tick>` | Save the framebuffer as `shot_<tick>.png` in the working directory (repeatable) |
| `--shot-crt <n>` | Also save each shot through the retro TV filter at n x scale, as `shot_<tick>_crt.png` |
| `--quit <tick>` | Exit after that many game ticks |

### Debug view (development builds, desktop)

`` ` `` (the key left of `1`; `^` on a German keyboard) or `--debug-ui` turns the window into a debug view (opening it with the key pauses the game; `F7` or the Run panel goes on) made with [Dear ImGui](https://github.com/ocornut/imgui): the game is one panel, and docked panels sit around it. The window is maximised when the view opens. Panels can be moved, docked and resized; the layout is kept in `blubberblasen-debug.ini` next to the executable (delete it to get the first layout back). The game keeps running and takes keyboard input as usual, except while you type into a field of a panel.

| Panel | Shows and does |
|---|---|
| Game | The 256 x 224 picture, without the retro TV filter |
| Run | Pause, next frame, slow motion, the tick (and the replay position), mark this moment |
| Switches | The debug switches of the F-keys as checkboxes |
| Round | Game state, round, round time, lives, score and BLASEN letters per player; go to a round, clear the round, spawn an item or special bubble |
| Objects | Players, enemies, bubbles and items with type, state, position, speed, timer and flags |
| CPU | The CPU partner's goal (free partner, pop, hunt, letter, food, follow) and the action its danger check chose |
| Deaths | Why lives were lost in this run |
| Video | The pseudo SNES: sprites and sprite tiles on the busiest line (the SNES draws at most 32 and 34), lines that lost sprites, DMA bytes of the last frame |
| VRAM | The tiles in video memory (room and title, font, sprites), in a palette you choose; hover shows the tile number and address |
| Palettes | The 256 colours of CGRAM; hover shows the 15-bit value |
| OAM | The sprites as the SNES holds them: position, tile, palette, priority, flips, size |

Everything a panel changes in the game is recorded like the debug keys (*Recordings*); "go to round" is written as a `round` line. The view uses Dear ImGui and rlImGui, fetched by CMake. It is C++ and is built only for desktop builds with `BB_DEBUG_SWITCHES`; the game code stays C (ADR-0005).

### Recordings

Step by step, with all debug keys: [docs/DEBUG-REPLAY.md](docs/DEBUG-REPLAY.md).

The game is deterministic: the same start and the same buttons give the same game. Development builds on the PC use this to record every run, so a bug that has just happened can be watched again, frame by frame.

- Each run writes `recordings/<date>-<time>.bbr` next to the executable. The file holds the start (game version, seed, save RAM, developer options) and then only the buttons of both players when they change, the debug keys that change the game (`F2`, `F3`, `F6`, `F10`, `F12`) and the same actions from the debug view (including "go to round"), and every second a checksum of the picture. That is a few kilobytes per minute, and the file is plain text.
- Saw something odd? Press `Backspace`. The moment is marked, and the recording is kept as `...-marked.bbr`. Of the unmarked recordings only the newest 20 are kept.
- `blubberblasen --replay recordings/<file>.bbr` plays it back. The keyboard does nothing then; the window shows the tick and the buttons each player is holding. The game pauses 3 s before and at each mark (`Backspace` jumps to the next one); `F7`, `F8` and `F9` pause, step and slow down as usual, `Shift`+`F8` steps one frame back and `Ctrl`+`Shift`+`F8` one second (the replay runs again from the start, fast, to the frame before), and the switches that only show something (`F1`, `F4`, `F5`) work too. `--jump <tick>` runs fast to a tick first.
- A recording only fits the game it was made with. After a change to the rules (a speed, a timer, a new mechanic) an old recording drifts apart: the checksums stop matching, and the replay says at which tick. Bug recordings are short-lived anyway. The recordings in `tests/replays/` are tests: when one fails after an intended change, record it again (`--autoplay --record --plus --seed 42 --quit 3000` made `plus_bot_seed42.bbr`) and copy it over, or delete it.

Recordings exist only in development builds (`BB_DEBUG_SWITCHES`) and not in the web build.

### Minimal `CMakeLists.txt`

If you are setting up the repository from scratch, this is the starting point:

```cmake
cmake_minimum_required(VERSION 3.20)
project(BlubberBlasen C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG        5.5
    GIT_SHALLOW    TRUE
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

# Portable game code: must not depend on raylib
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS src/game/*.c)
add_library(game STATIC ${GAME_SOURCES})
target_include_directories(game PUBLIC src)

# Platform layer + executable
add_executable(blubberblasen src/platform/platform_raylib.c)
target_link_libraries(blubberblasen PRIVATE game raylib)

if(MSVC)
    target_compile_options(game PRIVATE /W4)
else()
    target_compile_options(game PRIVATE -Wall -Wextra -Wpedantic)
endif()
```

Keeping `game` as a separate library without a raylib link dependency makes accidental raylib usage in game code fail at build time.

## Controls (default)

| SNES button | Keyboard player 1 | Keyboard player 2 | Gamepad |
|-------------|-------------------|-------------------|---------|
| D-Pad | `WASD` | Arrow keys | D-Pad / left stick |
| B (jump) | `K` | `.` | South button |
| Y (bubble) | `J` | `,` | West button |
| A (vacuum) | `U` or `C` | `N` | East button (Xbox B, PlayStation ○) |
| X (push bubble) | `H` or `V` | `M` | North button (Xbox Y, PlayStation △) |
| L / R (dash left / right) | `Q` / `E` | `L` / `/` | LB / RB |
| Start | `Enter` | `Right Ctrl` | Start |
| Select | `Shift` (either) | | Back / Select |

On the title screen, Select opens the options: **co-op rescue** (on/off) and **player 2** (human or CPU partner). A new cartridge starts with co-op rescue on and a human player 2. The options are saved with the high scores, so a save that already has options keeps them.

The first gamepad belongs to player 1, the second to player 2. The game starts on the title screen: press Start to begin. The other player can join at any time with their Start button. A player with no lives left can continue the same way (the score is kept). During play, Start pauses.

On a phone or tablet the web page shows touch controls for player 1: a D-pad, Jump, Bubble, Push, Suck (vacuum), dash left, dash right, Start and Options. They are part of `web/shell.html` and only send the matching keyboard keys, so the game itself has no touch code. Player 2 needs a keyboard, a gamepad or the CPU partner.

Mappings live in `src/platform/platform_raylib.c` and may change. `Esc` quits, `F11` toggles full screen, `Tab` toggles the retro TV filter.

## How to play

Shoot bubbles (Y) at the enemies to trap them, then touch the trapped enemy to defeat it: it flies through the room and lands as food. Touching an enemy that is not in a bubble costs a life. A trapped enemy breaks free after a few seconds, angry and faster. Floating bubbles pop when you touch them, but if you fall onto one while holding jump (B), you bounce off it. Two players play at the same time and share the room. Every bubble a popped bubble touches pops too: defeat several enemies in one chain and each one's food is worth double the one before (1,000, 2,000, 4,000 ... 64,000). There are seven enemy types, introduced over the rounds: walkers, throwers that stop and throw rocks, bouncers that fly diagonally through the platforms, flutters that fly around and change direction often, hoppers on springs, spitters that run fast and spit fireballs, and droppers that patrol and shoot straight down. The last enemy in a round gets angry, and when the round's time runs out all of them do ("HURRY UP!"); ten seconds later an invincible storm cloud comes for you. Losing a life calms everything down again. Some rounds send in special bubbles: water washes enemies away (all of them one combo), fire drops onto a platform and burns (it stuns players too), lightning flies across the room. Three or more enemies defeated in one go (a chain, a dash, one water, fire or lightning bubble, an item) are a multikill: a special sound, and letter bubbles for whoever did it (1 for 3 enemies, 2 for 4, 3 for 5 or more), always letters that player still misses. Whoever pops a letter gets it; one you already have is wasted. Collect B-L-A-S-E-N (shown on the side walls) for an extra life; the round ends at once, with a message saying so. Hidden counters (bubbles blown, bubbles popped, jumps, distance walked, water bubbles popped) unlock power-ups that appear on a platform in a later round: three candies (bubbles fly farther, faster, more often), shoes (run faster) and an umbrella (skip 3 rounds). Candies and shoes are lost with a life. Every round also puts out one bonus food (500 to 2,000 points) after ten seconds. Clear all enemies to get to the next round, which scrolls in from below. There are 100 rounds on ten factory floors (see [the story](docs/story.md)); round 100 is the Grumble Boiler: bubbles bounce off it, but in that round every bubble you blow turns into a lightning bubble, and only lightning hurts it. Beat it, pop the giant bubble it ends up in, and the ending depends on whether two players made it. Reach round 20, 40, 50 or 60 without anybody losing a life and a door appears on the floor (press Up in front of it): it leads to a secret room full of gems with a clue, and in round 50 to round 70. More items are unlocked by hidden counters: the Soap Star and the Rinse Wave turn every enemy into a gem, the Steam Whistle freezes them (touch a frozen enemy to defeat it), the Fire Glove shoots fireballs for one round and the Bubble Ring gives 100 points per bubble. You have 3 lives (the spare ones are shown in the bottom corners), plus one at 30,000 and one at 100,000 points; when the last player is out, a countdown gives you a few seconds to continue with Start. A good score gets you into the high score table.

**Dash:** L dashes about seven tiles to the left and R to the right, whatever direction you hold and without turning you around, so you can walk one way and dash the other. A dash pops every bubble it sweeps through, passes through inner walls and platforms, never ends inside a wall, keeps you invulnerable for the whole dash and half a second after it (you blink), and a press up to six frames too early (for example just before landing) still counts. The dash is free: once per jump, and one second after a dash before the next; a short yellow glow says it is ready again. Everything one dash pops counts as one chain, so two enemies in one dash are a combo even if their bubbles don't touch. A dash through a Riveter (the enemy with the steel plate, from round 11) knocks its plate off; bubbles fired at the plate burst. Some rooms hide an enemy in a pocket behind walls that only a dash gets through.

**Walls and aiming:** a fired bubble stops at walls and platforms and starts floating in front of them; blown into a wall at point-blank, it pops at once. Hold Up to shoot a bubble or a push bubble upward. Only a push gets a bubble through a wall: a push bubble shot upward always shoves the bubble it hits up, through the platform above, and an empty shoved bubble traps the first enemy it meets.

**Push bubble:** X, the top face button (Y on an Xbox pad, △ on PlayStation), blows a small, fast bubble that traps nothing. It works like a cue ball: it bursts on the first floating bubble it meets and shoves it, empty or with an enemy inside. A hit on the bubble's upper third pushes it down, on the lower third up, in the middle along the push bubble's way. The shoved bubble slides, ignoring the air, slows down and stops at the walls; an empty one traps the first enemy it slides into, like a fired bubble. A special bubble (water, fire, lightning, a BLASEN letter) is set off as if you touched it. The push bubble destroys enemy shots and bursts without effect on enemies, players and the boss; it collects nothing. Each player has one at a time.

**Vacuum:** A, the right face button (B on an Xbox pad, ○ on PlayStation), puts a vacuum where you are; a softly pulsing glow shows exactly how far it reaches. For 1.5 seconds the air inside a circle of 5 tiles around it points to its centre, so floating bubbles (empty, with an enemy, special, letters) and a partner's rescue bubble gather there, faster the closer they get, and form a cluster ready for a chain. Then the room's air takes over again. The vacuum stays where you placed it, also when you press A mid-jump; pressing again moves it. Bubbles pass through walls on their way in. It moves no enemies or items, pops nothing by itself.

**Co-op rescue** (two players): an enemy that touches you traps you in a rescue bubble instead of killing you. It drifts with the air; your partner frees you by touching it, with no life lost. If it runs out, you lose a life. Shots, the storm cloud and the boss still kill.

**CPU partner:** with player 2 set to CPU, a computer partner plays player 2. It frees you from rescue bubbles, avoids danger, pops trapped enemies (preferably several at once), hunts enemies, fetches BLASEN letters it still needs (and doesn't dash through ones it has) and stays near you. To avoid danger it looks ahead every frame: it predicts where enemies, shots, storm clouds and the boss will be over the next half second, tries out its own moves (stay, walk, jump, dash, turn and shoot) and only follows its goal if that stays safe; it leaves the food to you and earns no score. Press Start on controller 2 to take over from it; once it has lost its last life, Start on controller 2 lets a human join in its place. A game finished with the CPU partner counts as a two-player game.

## Coding rules for `src/game/`

These rules keep the code portable to the 65816. There is no CI yet, so nothing enforces them automatically: run the check below before committing. How to write C that dampf compiles well, and what the SNES allows, is in the kit's guides: `lib/C_STYLE.md` and `lib/SNES_HARDWARE.md` of the superdevkit home (see also `CLAUDE.md`).

1. No `#include <raylib.h>` (or any platform header).
2. No `float` or `double`.
3. No `malloc`, `calloc`, `realloc`, `free`.
4. Prefer `int8_t`/`uint8_t`/`int16_t`/`uint16_t`; avoid 32-bit math, multiplication and division in hot paths (use shifts and lookup tables).
5. All game state is static; keep an eye on the RAM budget.
6. Timers count frames, never wall-clock time.
7. Declare a local variable where it is first used, with its first value if it has one, and a loop counter in its `for` (`for (uint8_t i = 0; ...)`). A variable stays above where all its uses need it: a value used after a loop or set in several branches, and one whose address is taken across blocks. It costs nothing with dampf (the kit's `lib/C_STYLE.md`, `same-declaration-place`; the move of all of `src/game` to this rule built the same ROM, byte for byte).
8. C23 where the kit's `lib/C_STYLE.md` (section 2a) asks for it, but only in the forms MSVC takes too: `static_assert`, `f()`, `[[nodiscard]]`, `[[maybe_unused]]`, `[[fallthrough]]`. Not yet `bool`, `nullptr`, `constexpr` or `enum E : uint8_t` ([ADR-0011](docs/adr/0011-c23-the-portable-subset.md)).

Quick local check:

```bash
grep -rnE 'raylib\.h|\bfloat\b|\bdouble\b|\b(malloc|calloc|realloc|free)\s*\(' src/game/ \
  && echo "Rule violation found" || echo "OK"
```

## Documentation

- [ADR-0001](docs/adr/0001-c99-with-a-thin-platform-layer.md): the game in C99, with raylib behind a thin platform layer
- [ADR-0002](docs/adr/0002-old-school-game-loop-and-data.md): an old-school game loop and data layout, as a SNES game has
- [ADR-0003](docs/adr/0003-multikills-and-blasen.md): multikills and BLASEN letters as a bonus
- [ADR-0004](docs/adr/0004-16-bit-look-with-snes-limits.md): a 16-bit look, held to SNES limits from stage 1
- [ADR-0005](docs/adr/0005-stage-2-snes-compatibility-layer.md): stage 2 as a SNES compatibility layer, with a Dear ImGui debug view
- [ADR-0006](docs/adr/0006-sprite-sheets-and-palettes.md): one sprite sheet per room group, and how the 8 sprite palettes are used
- [ADR-0007](docs/adr/0007-built-with-superdevkit.md): the game is built with superdevkit: dampf and the kit's library for the ROM, Rachael for the PC and web
- [ADR-0008](docs/adr/0008-sound-effects-through-superdevkit.md): sound effects through superdevkit, the same on every platform
- [ADR-0009](docs/adr/0009-save-ram-music-and-rom-build-from-superdevkit.md): save RAM, music and the ROM build from superdevkit
- [ADR-0010](docs/adr/0010-the-desktop-from-superdevkit-beside-the-games-own.md): the desktop from superdevkit, beside the game's own frontend
- [ADR-0011](docs/adr/0011-c23-the-portable-subset.md): C23, but only the forms every compiler of the game takes
- [SNES spike report](docs/snes-spike-report.md): how fast the ROM is, where the time goes, ROM and RAM use, and what has to change (2026-11-20)
- [Game Design Guide](docs/Blubber%20Blasen%20–%20Game%20Design%20Guide.md): the game we are building, and where it differs from the original
- [Story](docs/story.md): the Blubber Factory, heroes, floors, secret rooms, boss and endings

Project language is **English**: code, comments, commit messages, issues and documentation.

## License

To be decided. Source code will be published on GitHub. Original *Bubble Bobble* graphics, music and other assets are not part of this repository and must not be committed.
