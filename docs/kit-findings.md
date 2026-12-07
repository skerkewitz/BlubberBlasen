# Findings for superdevkit

**Status (2026-11-19): all seven findings are done in superdevkit (kit commit 02fa308): the miscompilation is fixed, and the game's ROM matches the PC for 36,000 ticks in all four `snescheck` scenarios. New findings start a new table below.**

Things noticed in Blubber Blasen while moving it to superdevkit (2026-11-19), written for whoever
works on the kit. The user forwards this file. Numbers are from the kit's home at version 0.5.0 as
installed on 2026-11-19, and from the game's repository at the commit that adds ADR-0007.

| # | Finding | Kind |
| --- | --- | --- |
| 1 | The MIR code generator miscompiles the game: the ROM differs from the PC from tick 2,623 on (CPU partner) | bug, dampf |
| 2 | Blubber Blasen uses the new names: the compatibility headers can go | handover |
| 3 | The game's tests of the pseudo SNES now run on Rachael and can move to the kit | handover |
| 4 | Rachael's HDMA timing matches Mesen, but no example checks it | test gap |
| 5 | `sdevkit_rename.py` also renames raylib's `KEY_*` in a frontend file | tool |
| 6 | `ExampleBench` finds the main loop's waiting code only in a ROM built inside the kit's repository | tool |
| 7 | An array element addressed by an index loaded from another array costs about three times a counted index | C guide, measured |

## 1. The MIR code generator miscompiles the game (tick 2,623, or 24,950)

The game's ROM, built with the defaults, gives the PC's checksums for 24,950 ticks of bot play
and then differs. With `--backend naive` the same ROM matches all 36,000 ticks. The PC side is not
the cause: gcc (WSL) and MSVC give the same 36,000 checksums. This may be the open
miscompilation of the roadmap ("Risks and open questions"), now reached with the default
inlining limit.

To reproduce, in the game's repository (`/mnt/d/Develop/AiProject/BlubberBlasen`; a Windows build
in `build/` provides `map2c`, `gfx2c` and `snescheck`):

```sh
SUPERDEVKIT_HOME=<home> ./build_snes.sh
build/Debug/snescheck.exe --ticks 36000 -o build/snes/check_long.txt   # or a Linux build's snescheck
<home>/dev/replay.sh build/snes/blubberblasen.sfc build/snes/check_long.txt
#   tick 24950 has checksum 079f8e3e on the SNES, the recording 51adb3f9
```

A shorter case, found later the same day: with the CPU partner playing player 2 (`snescheck
--cpu`, which sets the option on the title screen), the ROM differs from tick 2,623 on; alone with
the bot's improved menus (no pausing), from tick 3,340; in Plus mode with the partner, from 3,253:

```sh
build/Debug/snescheck.exe --ticks 3000 --cpu -o build/snes/check_cpu.txt
<home>/dev/replay.sh build/snes/blubberblasen.sfc build/snes/check_cpu.txt
#   tick 2623 has checksum e6cdd138 on the SNES, the recording 16c2c0fc
```

The checksum of a tick is the game's two tilemaps (`g_bg0`, `g_bg1`, named with `sdevkit_dbg_hash`
at the end of `video_frame`) followed by the sprite table. `snescheck` plays as `lib/snes/main.c`
does: `game_init(0)`, no save RAM, the game without `BB_DEBUG`, a bot on pad 1 (in
`tools/snescheck/snescheck.c`). Please do not write into the game's folders; copy what you need.

## 2. The game uses the `sdevkit_` names (finding 8 of the game's list)

`src/game` was converted with `tools/sdevkit_rename.py` and includes `sdevkit/snes.h` only. The
deprecated `lib/include/snes/` is no longer used by the game, so the kit can drop it whenever it
likes.

## 3. The tests of the pseudo SNES, ported to Rachael

The game's `src/snes` is gone; its PC and web builds link `lib/rachael`. The game's
`tests/test_snes.c` (tiles, palettes and flips, scrolling and 32 x 64 maps, layer order, sprites,
the per-line sprite limits, colour math in windows, HDMA tables, brightness, the DMA count) now
tests Rachael through `rachael.h` and passes. Two expectations changed for the line offset of
Rachael ("row y of the picture is scanline y + 1"): the background tile test uses map row 1, and
the sprite test expects a sprite at y on row y. `tests/test_gfx.c` scrolls its backgrounds by
-1 for the same reason. The roadmap's "Rachael's tests from the game's tests/test_snes.c" can be
taken from there.

## 4. Rachael's HDMA timing matches Mesen, but no example checks it

None of the examples calls `sdevkit_hdma_set`, so `dev/compare_example.sh` never compares HDMA
between the SNES and Rachael. A test ROM settled it for the game: backdrop black, colour math
adding the fixed colour to it, HDMA on `COLDATA` with the table `{ 3, 0xE0, 1, 0xFF, 0 }`. In Mesen
and on Rachael, rows 0 to 2 of the picture are black and row 3 is the first white one. So the
first entry lands on row 0 (scanline 1), and Rachael is right. An example or a `RachaelTest` with
such a table would keep it so. The test program is short:

```c
#include "sdevkit/loop.h"
#include "sdevkit/snes.h"

static const uint8_t table[] = { 3, 0xE0, 1, 0xFF, 0 };

void game_init(uint16_t seed)
{
    (void)seed;
    sdevkit_set_mode(SDEVKIT_BG_MODE1, 0);
    sdevkit_set_palette_color(0, 0);
    sdevkit_set_color_effect(0x00, 0x20);      /* math always, fixed colour, on the backdrop */
    sdevkit_hdma_set(1, SDEVKIT_PPU_COLDATA, SDEVKIT_HDMA_ONE, table);
    sdevkit_hdma_enable(SDEVKIT_HDMA_CHANNEL1);
    sdevkit_set_screen_on();
}

void game_tick(const uint16_t pad[SDEVKIT_PADS]) { (void)pad; }
void game_vblank(void) { }
```

The game had the line wrong: it wrote sprites at y - 1 and left the backgrounds unscrolled, which
fit its old pseudo SNES (row y = scanline y) but not the console. Now it scrolls both backgrounds
by -1 and writes sprites at y (ADR-0007 of the game), and its picture on Rachael is the old one,
pixel for pixel.

## 5. `sdevkit_rename.py` renames raylib's `KEY_*` too

Run over the game's raylib frontend (`src/platform/platform_raylib.c`) as well as the game code,
the script turned raylib's `KEY_A`, `KEY_UP`, ... into `SDEVKIT_KEY_*`, which did not compile. The
script is meant for game code, so this was a misuse, but a file that includes `raylib.h` could be
skipped, or warned about, cheaply.

## 6. `ExampleBench` needs a ROM built inside the kit's repository

`dampf.emu.ExampleBench` finds the main loop's waiting code by the C lines of `lib/snes/snes.c`,
under exactly that name, read from the current folder. A game outside the repository names the
file in its debug file by its path relative to the ROM's folder
(`../../../../home/.../lib/snes/snes.c`), so `ExampleBench` stops with "no code of the main loop's
waiting functions". The game measured by building a second ROM beside a copy of the kit's `lib/`
(the same bytes, other names in the debug file). Matching the file by the end of its path, or
by the debug file's file id of `snes.c`, would let a game use it as it is; a game needs it, since
`dampf bench` is for the old benchmark's ports.

## 7. An index loaded from an array costs about three times a counted one

Measured in the game's `separate()` (`bubble.c`), the pair loop over 16 bubble slots, in ticks
with 14 to 16 bubbles, as master cycles per tick from `ExampleProfile`. The original inner loop
counts `j` and takes `Bubble *b = &g_bubbles[j]`: that line cost 8,621, the loop line 6,737.
Rewritten to loop over a list of the floating bubbles' slots, `Bubble *b =
&g_bubbles[list[lj]]` cost 26,054 and its loop line 16,616, though it skipped the `floating()`
checks (14,820 -> 1,788). A list of pointers (`Bubble *list[]`), a static list instead of one in
the frame, and a mask that bounds the index (`list[lj] & 15`) all measured the same. So the
list lost wherever most slots were in use. It looks as if the counted index is stepped (the
pointer advanced by the element size), while a loaded index is multiplied by the size and
turned into a 24-bit pointer each time. If that is so, it may be worth a rule in `lib/C_STYLE.md`
("walk the array with a counter and skip, rather than through an index list"), or an
optimization. The game kept the counted loop; what saved time there was a cheaper test for the
far pairs (an unsigned range compare instead of two `abs` and two compares).

## New findings

| # | Finding | Kind |
| --- | --- | --- |
| 8 | `ExampleCheck` records the ROM's sound but does not write it | tool |
| 9 | A benchmark for dampf's loop optimizations: the game's bubble separation in four variants | benchmark |
| 10 | M7 for a game with its own converters and its own frontend | tool |
| 11 | What Blubber Blasen still needs from the kit's desktop before its own frontend can go | frontend |
| 12 | Measuring a game's ticks: the sample upload, and tools that look for `lib/snes/snes.c` | tool |
| 13 | `DAMPF_RANGE` is lost when dampf steps the scaled index | optimizer |

## 8. `ExampleCheck` records the ROM's sound but does not write it (2026-11-19)

The game checks its ROM's sound against Rachael's: `snescheck --sound` writes Rachael's DSP writes
in sound.txt's format, and dampf's emulator records the ROM's in `ExampleCheck.Result.sound()`.
But `ExampleCheck`'s `main` only writes the checksums, so the game read `sound()` with a small
class of its own. An optional output for it (`ExampleCheck rom recording [hashes.txt [sound.txt]]`,
say) would let a game outside the kit compare the sound with the kit's tools alone. With it,
Blubber Blasen's ROM and Rachael gave the same DSP writes, line for line, in three scenarios of
12,000 ticks.

## 9. A benchmark for dampf's loop optimizations: the bubble separation (2026-11-19)

With 12 to 16 floating bubbles, `separate()` in `bubble.c` (every bubble against every other:
cling when close, push apart when overlapping) is the costliest part of the game's tick: about a
quarter of a frame, and from 8 bubbles on the game gets slow (0.74 frames per tick at 8, 1.26 at
16). The game tried to cut the pairs: keep the floating bubbles' slots sorted by x and stop at
the first one too far right, which in a clump leaves about a third of the pairs. It measured no
gain, and the reasons are dampf's, so the game kept its loop and hands the case over as a
benchmark: `docs/kit-bench/` in the game's repository.

- `separate.c`: the separation in four variants, each with the game's own pair code and
  constants, on 32 frames of real bubble positions recorded from the game (a clump of 12 to 16
  bubbles): A the game's counted pair loop over its 23-byte struct array, B a sorted list of
  slots over the struct array, C the counted loop over one array per field, D the sorted list over
  one array per field. `test_main` runs all four on every frame and keeps a checksum each; on
  this data all four agree (`a_equals_c`, `b_equals_d`, and A = B). It passes `dampf check`, and
  gcc with `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` is silent. It is written like the
  kit's exec tests (globals, `test_main`).
- `bench_game.c`: the same as a superdevkit game for measuring, one case per tick (loading only,
  or loading and one variant), with `check.txt` of `ticks 160`; the work per tick of a case minus
  that of loading is the variant's.
- `pc_main.c`: runs `test_main` on the PC and prints the checksums.

Measured with dampf 0.5.2, master cycles per frame of data:

| Variant | Master cycles | Frames |
| --- | ---: | ---: |
| A counter, struct array (the game) | 93,999 | 0.263 |
| B sorted list, struct array | 93,763 | 0.262 |
| C counter, one array per field | 109,381 | 0.306 |
| D sorted list, one array per field | 94,843 | 0.265 |

What the assembly of A and the game's measurements show (in the game's busiest stretch the
separation took about 99,000 master cycles a tick):

1. `j * 23` is computed anew for every pair (six shifts and subtractions, about 22 cycles) instead
   of stepping the index by 23: "an induction variable as the index", in the roadmap's "Ideas not
   yet built".
2. Every intermediate value goes through the direct page (`sta z:dampf_frame+N` then `lda`):
   register allocation (M9).
3. `b[list[k]]` multiplies the loaded slot by 23 at every access (`slow-index-list`), and the small
   loops over bytes cost extra with 8-bit counters (`slow-u8-counter`): that is what B and D pay
   for their lists, about as much as they save on the pairs.
4. One array per field (C) is slower than the struct array in the counted loop, against
   `fast-array-per-field`: worth a look at why; `DAMPF_SPLIT` would meet the same.
5. A test ends in a branch and a jump (`bcs @L; jmp ...`) where the block layout could fall
   through.

The goal for these optimizations, as a number to watch: D clearly below A (it handles a third of
the pairs), and C no slower than A. The game would then switch to the sorted list, which changes
its behaviour (the pairs are handled in another order) and so needs its recordings recorded again.

### Measured again with 0.7.1 (2026-11-20)

0.7.1 brought SinkCompares (a compare that several branches use is computed again before each,
so compare and branch fuse) and IndexParams (a byte parameter used only as an index into an
array of structs is passed as the multiplied offset). The same measurement, master cycles per
frame of data:

| Variant | 0.5.2 | 0.7.1 | Change |
| --- | ---: | ---: | ---: |
| A counter, struct array (the game) | 93,999 | 93,991 | −8 |
| B sorted list, struct array | 93,763 | 93,497 | −266 |
| C counter, one array per field | 109,381 | 109,374 | −7 |
| D sorted list, one array per field | 94,843 | 93,973 | −870 |

IndexParams works where it applies: in the timing report `pair_s` went from 114 to 86 cycles at
best (576 to 538 at worst), and `pair_f` from 74 to 66. But B and D call those functions only for
the pairs that pass the cheap rejects, so their totals move by under 1 %. A and C, the game's form
with the pair code inline, are unchanged, and SinkCompares shows nothing here either.

A correction to point 1 above: in A, `j * 23` is **not** computed per pair. Both 0.5.2 and
0.7.1 multiply once when the inner loop starts and then step the offset by 23. The multiply per
pair exists only where a slot comes from a list (point 3, B and D) and in the pair functions,
which IndexParams now fixes. The kit's `exec/pair_loops.c`, whose pair code is a function called
per pair, gains from that; this benchmark and the game hardly do.

Two things the assembly of 0.7.1 shows instead, both in the inner loops that A and C spend their
time in:

6. **Two equal induction variables in A.** `%14` and `%15` both start at `%13` (`j * 23`) and
   both step by 23 (`phi i16 [b6_endif, %13], [b11_step, %22]` and the same with `%21`). One
   lives in X, the other in the direct page, so each pair pays for both steps (9 and 13 cycles).
   Merging phis with the same inputs would drop one.
7. **One stepped offset per element size in C.** With one array per field the inner loop keeps
   `j` for the byte array `fld_state` and `2 * j` for the word arrays `fld_x` and `fld_y`, each a
   variable in the direct page stepped with `lda / adc / sta` (13 cycles) per pair, and each load
   then reloads its offset into Y. That is most of why C is slower than A (point 4).

So the order for this benchmark is unchanged: register allocation (point 2) is where A's and C's
cycles go, with the two items above as smaller pieces of the same work, and the slot multiply
(point 3) is what keeps D from being clearly below A.

### Measured again with the kit at f02e78d (2026-11-20, evening)

The kit's home was rebuilt from commit f02e78d (still 0.7.1: CountedLoops, the L1 to L5 counter
work, loads out of loops, the range work R1 to R4). The benchmark was built unchanged as its own
project and measured as before (work per tick of a case minus that of case 0, over the 32
frames; the per-tick work from a copy of `ExampleBench` that prints every tick):

| Variant | 0.7.1 (00:32) | f02e78d | Change |
| --- | ---: | ---: | ---: |
| A counter, struct array (the game) | 93,991 | 74,657 | −20.6 % |
| B sorted list, struct array | 93,497 | 89,286 | −4.5 % |
| C counter, one array per field | 109,374 | 87,979 | −19.6 % |
| D sorted list, one array per field | 93,973 | 83,899 | −10.7 % |

The old figures could not be measured again with the same tool, since the compiler they came from
is no longer installed, so the comparison is between this run and the table above.

What the assembly shows now:

- **Point 6 is fixed.** A's inner loop has one induction variable, the offset in X stepped by 23
  (`txa / clc / adc #$17 / tax`, then `cpx #$015A`); the copy in the direct page is gone.
- **Point 7 is half fixed.** C's word offset now lives in X and steps with `inx / inx`, but the
  byte index `j` (for `fld_state`) is still a second counter in the direct page (`inc
  z:dampf_frame+8`), and each byte load reloads Y from it. A byte array and a word array indexed
  by the same counter need both offsets, but the byte one could live in Y (`iny`) instead of the
  direct page, which saves the reload before each byte load.
- **Points 2 and 5 are open.** Every intermediate value still goes through the direct page
  (`dx` is stored and loaded again for the range test and the `abs`), and a far pair, the most
  common case, still leaves through `bcs @L; jmp b10_step`.
- **Point 3 is open**, which is why B and D gained less than A and C: their totals are still
  above A's, so the sorted list does not yet pay.

The game itself did not get faster with this kit: built from the same sources before (08:38) and
after (f02e78d), its `separate()` is the same 838 bytes (only jump targets moved) and costs the same
27,699 master cycles a tick in `ExampleProfile`. Its four `snescheck` scenarios of 36,000 ticks
take the same work per tick within ±0.2 %. So the game already had the single stepped offset at
08:38; the kit work in between may have brought it. More important for the kit: with the new
optimizer the ROM still matches the PC in every checksum of all four scenarios (4 × 36,000 ticks).

## 10. M7 for a game with its own converters and its own frontend (2026-11-19)

Blubber Blasen moved to superdevkit 0.7.0: `sdevkit_sram()`, `sdevkit_music_play`/`stop`,
`superdevkit.toml` and `superdevkit build snes`. It works: the game behaves as before, and the ROM
matches the PC over 36,000 ticks in four scenarios. Two things came up:

1. **A game with converters of its own** (Blubber Blasen's `map2c` and `gfx2c`, which check the
   game's limits and write its formats) has to run them before `superdevkit build`, into a folder
   it lists in `sources`. The game's `build_snes.sh` does that now. A step in the project file
   that runs a command first (`[build] before = ["..."]`, say) would make `superdevkit build snes`
   the whole build. Not urgent.
2. **A CMake build next to the kit's** (the game keeps its own frontend until M8) needs
   `music.h`, and for its frontend `music_files.c`, just as `superdevkit build` writes them. The
   game's CMake now reads the tracks from `superdevkit.toml` with a regular expression and writes
   both files itself. A command that only does the conversions of the project file
   (`superdevkit gen [FOLDER]`: build/gen with graphics, sfx and music.h, and the music list)
   would let other build systems call the kit instead of copying what it writes.

## 11. What Blubber Blasen still needs from the kit's desktop before its own frontend can go (2026-11-20)

The game now builds and runs from the kit on Linux and Windows (`superdevkit build linux|win64`;
both played 36,000-tick recordings with every checksum the same) and registers its switches,
buttons and overlays with the debug view (ADR-0010 of the game). It keeps its own CMake desktop
beside it for now, because these are missing, in the order they matter to the game:

1. **Start options for the game.** The kit calls `game_init(0)` and the game gets nothing from the
   command line. The game starts with `--seed`, `--round`, `--plus`, `--ending`, `--options` and
   debug switches. One way: a `--seed` option, and `--set name=value` setting a registered toggle
   or range by its name before the first tick (the game would then register its start options
   like its switches).
2. **A bot, or a pad source.** The game's `--autoplay` plays the game for screenshots and long
   unattended runs. Since dampf has no function pointers, maybe a toggle the game registers
   ("autoplay") and reads in `game_tick` to make its own pad; then only item 1 is needed to switch
   it on from the command line.
3. **Mute** in the window (`--mute`): every automated run of the game must be silent. `--check`
   is silent already, so this is about runs with a window (screenshots, watching a bot).
4. **Text in the view.** The game's ImGui panels show the objects (type, state, position, speed,
   timer), the CPU partner's goal and chosen action, why lives were lost, the round status. A
   read-only registration would do, for example `sdevkit_dbg_text(name, buffer)` (a string the game
   fills, shown as a line) or `sdevkit_dbg_value(name, &u16)`.
5. **Stepping back in a replay** (`Shift`+`F8` in the game: the replay runs again fast to the tick
   before) and `--jump <tick>`.
6. **Per-target defines in the project file**, for example `[desktop] defines = ["BB_DEBUG"]`. The
   game now keys its debug code on `__DAMPF__` instead.
7. **Box styles**: filled boxes (the CPU view's danger dots fade with distance in the game's view)
   or a direction for an arrow (the air currents are colours now).

## 12. Measuring a game's ticks: the sample upload, and tools that look for `lib/snes/snes.c` (2026-11-20)

The game measured its ROM for its spike report (`docs/snes-spike-report.md`): the work of every
tick over 36,000 ticks in four scenarios, and `ExampleProfile` per function. Two things for the
kit:

1. **A tick's work without the wait.** The game counts it with a small tool on `dampf.emu` that
   leaves out the cycles spent in `sdevkit__wait_vblank`, found by its lines in
   `lib/snes/snes.c` in the `.dbg` file. A ROM from `superdevkit build snes` names that file by its
   absolute path (the kit home's), so the lines were not found and every tick's wait was counted
   as work (1.0 frames for an idle tick). The game rebuilt its measuring ROM with the kit's `lib`
   on a relative path. A tool of the kit's own (`ExampleWork rom check.txt`: one line per tick
   with its work in master cycles), or `ExampleBench` printing per tick, would know its own wait
   loop by its symbol and need no paths. The profile shows the same thing from the other side: in
   a ROM from `superdevkit build`, the wait is a line of `/home/.../lib/snes/snes.c`.
2. **The sound samples are uploaded after the splash screen.** `sdevkit_sfx_init` in `game_init`
   copies 43,686 bytes to the audio RAM (6.9 frames of the first tick, then about 2 s of black
   screen while the sound CPU takes them). If the kit's main loop started the upload while its
   splash screen shows, the black would mostly disappear. The game cannot do that itself, since
   `game_init` runs after the splash.

## 13. `DAMPF_RANGE` is lost when dampf steps the scaled index (2026-11-20)

The game writes its HDMA window tables by index into static arrays, with `DAMPF_RANGE` on the
index (`fast-range-index`), and for byte arrays that works: `sta _g_window_bytes,y`. To halve the
stores it tried one 16-bit store a line into a `uint16_t` array:

```c
uint16_t g_window_words[928];
static uint16_t edges[45];

for (uint8_t c = 0; c < n_up; c++, dy_up--) {
    DAMPF_RANGE(w, 0, 927);
    g_window_words[w] = edges[dy_up];
    w++;
}
```

dampf 0.7.1 steps the byte offset `w * 2` by 2 per pass (good), but the stepped offset has lost
the range of `w`, so the store goes through a 24-bit pointer again:

```
        clc
        lda     #.loword(_g_window_words)
        adc     z:dampf_frame+40
        sta     z:dampf_frame+54
        lda     #$007E
        sta     z:dampf_frame+56
        lda     z:dampf_frame+52
        ldy     #$0000
        sta     [dampf_frame+54],y      ; 52 cycles for the line
```

The same loop also keeps two equal stepped offsets (`%100` and `%101`, both from `%96`, both
`+ 2`), as in finding 9, point 6. The range of `w` (0..927) gives the offset's (0..1854), which is
what the indexed store needs. With it, a line would cost about half of what the byte version
costs now (two byte stores and `k + 1`): about 0.08 frames a tick while a vacuum is on, the most
expensive single feature of the game on the SNES. The game went back to bytes for now.

## 14. A release has no `dev/replay.sh` (2026-11-21)

The game now builds with a clone of the kit's `main` pinned to "Version 0.7.3" (no tags exist),
`./gradlew installDist`, and uses only what a release holds (ADR record 41). The game's check of
the ROM against the PC is `<home>/dev/replay.sh` (README, *SNES build*); `dev/` is not in the
release's file list. Either `replay.sh` (and what it needs) goes into the release, or the kit gets
a command for it (`superdevkit replay <rom> <recording>`). Until then the game uses the `dev/`
that `installDist` writes. Also: the kit has no git tags, so a version is a commit named
"Version x.y.z"; a tag per version would make pinning exact.

Behaviour: unchanged; the ROM of 0.7.3 plays all three snescheck scenarios (3,600 ticks each)
with the PC's checksums.

Done in 0.8.0 (2026-11-22): the kit has the tag `v0.8.0`, and `dev/replay.sh` is in the folder
`installDist` writes. The game builds with `v0.8.0` and plays all three snescheck scenarios with
the PC's checksums.

## 15. Touch controls for the web page (2026-11-22)

Blubber Blasen's own web page (`web/shell.html`, built with CMake and Emscripten) shows touch
controls on a phone or a tablet: a D-pad and the buttons Jump, Bubble, Push, Suck, dash left,
dash right, Start and Options, drawn only where `(pointer: coarse)` matches. The kit's page
(`lib/web/shell.html`) has none, and the page is the kit's alone: the game cannot give its own
(`superdevkit.toml` has no key for it). The game's move to `superdevkit build web` (finding 3 of
`docs/game-findings.md`) would take the phone and tablet players' controls away, so the game
keeps its CMake web build for the public page until the kit has something.

What the game needs, in the order of how little the kit has to decide:

1. **Touch controls in the kit's page,** as the game's page has them: when the pointer is coarse,
   the 12 buttons of the joypad on screen, sending the same keys the keyboard sends (the game's
   page does exactly that: each button dispatches `keydown` and `keyup` for a key, so neither the
   game nor the frontend has touch code). Every game would get them, since all of them read the
   joypad through the console API. The layout that works for a game with two action buttons plus
   push, vacuum and dash: the D-pad on the left, the face buttons right, Start and Select small
   under the picture; `touch-action: none` and `user-select: none` so the page does not scroll or
   select text; `env(safe-area-inset-*)` for phones with a notch; the buttons light up while they
   are held. Pressing a button must also give the page its first click ("Tap to start").
2. **Or a page of the game's own:** a key in `superdevkit.toml` (`web_shell = "web/shell.html"`)
   whose page replaces `lib/web/shell.html`, with the same placeholders. The game would keep its
   buttons, its key list on the start layer, and its naming of the keys. This also covers what a
   game wants on its start page and the kit cannot know.
3. **Or a hook:** a `<game>/web/touch.html` snippet the kit pastes into its page.

The game prefers 1: it moves the work to where every game benefits, and the game's page then has
nothing the kit lacks. The kit's keys are the desktop's (`Z` is B, `X` is A, `A` is Y, `S` is X,
`Q` and `W` are L and R); the game's touch buttons would map to the SNES buttons, not to keys of
the game's own.

Behaviour: unchanged. The kit's web build already plays the game: 3,600 ticks of `snescheck`
(`build/snes/check.txt`) in headless Chromium with every checksum the PC's, 626 KB of
WebAssembly without `--debug`. Only this is open before the CMake web build, `web/shell.html`
and the Emscripten parts of `platform_raylib.c` can go.

## 16. A clone on Windows gives the kit's shell scripts CRLF line ends (2026-12-03)

The game now builds on Windows with a clone of the kit at `v0.10.2` (`gradlew.bat installDist`).
Git for Windows sets `core.autocrlf=true` by default, so the clone writes the kit's `*.sh` files
with CRLF, and `installDist` copies them that way: `<home>/dev/replay.sh` stops in Git Bash at
`set -e` followed by a carriage return. The kit's `.gitattributes` fixes the line ends of `apmw`
and `apmw.cmd` only. A line `*.sh text eol=lf` would keep every shell script runnable whatever the
clone's setting. Until then the game runs the one Java command of `replay.sh` by hand
(`java -cp "<home>/java/*" dampf.emu.ExampleCheck <rom> <check.txt>`). I did not check whether the
release zips are affected.

Behaviour: unchanged.

## 17. Rachael crashes in `sdevkit_sfx_init` unless `sdevkit__reset` ran first (2026-12-03)

Up to 0.8.0 a program could call `game_init` on Rachael's state as the C runtime leaves it (all
zeros), and the game's `test_game` and `test_replay` did. Since the effects run through the
driver on Rachael's SPC700, `sdevkit_sfx_init` calls the SPC700's bus, whose callbacks only
`sdevkit__apu_reset` (through `sdevkit__reset`) sets, so the program dies with an access
violation and no message. The game's tests now call `sdevkit__reset` first, as the frontends do.
Either the bus could be set up statically, or `sdevkit_sfx_init` could stop with a message
("call sdevkit__reset first") when it finds the APU not powered on.

Behaviour: unchanged once `sdevkit__reset` runs.

## 18. MSVC warns in `lib/rachael/spc700.c` (2026-12-03)

`superdevkit build win64` reports `spc700.c(463): warning C4018: '>=': signed/unsigned mismatch`.
It is the only warning of the kit's sources in that build.

## 19. Game findings 5, 11 and 12 applied; an unchanged loop got slower (2026-12-03)

The game took over three of the kit's findings for it, each with the same checksums on the PC,
the ROM and the kit's desktop for 7,200 ticks solo and 7,200 with the CPU partner. Measured with
`dampf.emu.ExampleProfile` over all of those ticks, master cycles a tick:

| | Solo before | Solo after | CPU partner before | CPU partner after |
| --- | ---: | ---: | ---: | ---: |
| `oam_add` (finding 11) | 23,384 | 19,669 | 22,921 | 18,964 |
| `evaluate` (finding 12) | – | – | 19,367 | 14,209 |
| `predict_dangers` | – | – | 9,000 | 10,558 |
| frames a tick | 1.100 | 1.096 | 1.221 | 1.194 |

`oam_add` reads the sheet's slot as `gfx_sheet_slot[sheet][tile]` instead of an offset into one
byte array: an offset past the first row indexes outside the inner array, which dampf now takes
as undefined. It costs a byte swap and two masks a call more; the static worst case is 2,404
(the finding: 2,382). Finding 5 shows the title during the sample upload (`video_first_picture`).

`predict_dangers` got 1,558 slower although its own code is unchanged: the profile puts the
cycles on the lines of its enemy and item loops (`prev_ex[i] = e->x`, the item scan), not on the
danger writes. Only the `Danger` layout of change 3 causes it: with changes 1, 2 and 4 alone,
`predict_dangers` stays at 9,000 and `evaluate` takes 17,237. The four changes together still
win (24,767 against 26,237), so the game keeps them. Finding 20 traces the cause in dampf.

## 20. dampf: an inlined callee's struct layout takes X and Y from the caller's loop (2026-12-03)

With dampf 0.10.2, a change to the layout of a struct that only an inlined callee writes makes
the loop around the call keep its loop variables in the frame instead of in X and Y. Nothing in
the loop itself changes. In the game it costs `predict_dangers` 1,558 master cycles a tick
(finding 19). A 144-line file shows it without the game: `docs/kit-bench/outer_loop.c` in the
game's repository, cut down from `predict_dangers` in `src/game/cpu.c`.

**The change in the source.** The CPU partner's look-ahead keeps the predicted positions of each
danger in a struct. Game finding 12 moved x and y into one array, so that `evaluate` reaches
them by a variable index at the struct's start:

```c
typedef struct { int16_t x[5], y[5]; uint8_t reach; } Danger;   /* before: d->x[k], d->y[k]     */
typedef struct { int16_t xy[10];     uint8_t reach; } Danger;   /* after:  d->xy[k], d->xy[5 + k] */
```

The bytes are where they were: `y[k]` and `xy[5 + k]` both sit at offset 10 + 2k. The function
that slows down has a loop over the 8 enemy slots. For an active enemy it calls `add_danger`
and `add_coming_shot`, which dampf inlines. `add_coming_shot` writes a `Danger` in a loop over
5 samples, but only while the enemy winds up a shot, which is rare. Every pass ends with
`prev_ex[i] = e->x; prev_ey[i] = e->y;`:

```c
for (uint8_t i = 0; i < SLOTS; i++) {
    const Enemy *e = &g_enemies[i];
    if (e->active && !e->entering && !g_freeze) {
        add_danger(e->x, e->y, (fx8_8)(e->x - prev_ex[i]), (fx8_8)(e->y - prev_ey[i]), 0);
        add_coming_shot(e);
    }
    prev_ex[i] = e->x;
    prev_ey[i] = e->y;
}
```

**Inside the inlined callee the new layout helps, as intended.** A `y` store went from a 24-bit
pointer (`sta [dampf_frame+22],y`) to `sta _dangers,y`. dampf's cycle annotations in the `.s`
file, the same in the game and in the reduced file:

| Line in `add_coming_shot` | `x[5], y[5]` | `xy[10]` |
| --- | ---: | ---: |
| `Danger *d = &dangers[danger_count++];` | 454 | 350 |
| `d->reach = 0;` | 78 | 62 |
| a `y` store of `y0` (thrower, spitter) | 246–250 | 96 |
| the dropper's `y` store | 542–546 | 368 |

**The loop around the call loses its registers.** With `x[5], y[5]` dampf keeps the byte
offset of `e` in Y and `i * 2` in X for the whole loop. Where the inlined callee leaves, it
reloads X from a spill slot on each exit edge (`ldx z:dampf_frame+6` before `jmp b6_endif`). A
pass for an inactive enemy never touches the frame. The join block and the step:

```
b6_endif:
        lda     _g_enemies+17,y     ; prev_ex[i] = e->x           80
        sta     _prev_ex,x
        lda     _g_enemies+19,y     ; prev_ey[i] = e->y           80
        sta     _prev_ey,x
        inx                         ; i++                         24
        inx
        clc                         ; e++                         54
        tya
        adc     #$0015
        tay
b1_for:
        cpy     #$0094
        bcc     b2_body
```

With `xy[10]` the two values live in frame slots for the whole loop. The join block reloads
both, the steps go through A and back to the frame, and the loop head needs a `tay`:

```
b6_endif:
        ldy     z:dampf_frame+0     ; prev_ex[i] = e->x          136
        lda     _g_enemies+17,y
        ldx     z:dampf_frame+2
        sta     _prev_ex,x
        lda     _g_enemies+19,y     ; prev_ey[i] = e->y           80
        sta     _prev_ey,x
        clc                         ; i++                         70
        txa
        adc     #$0002
        sta     z:dampf_frame+2
        clc                         ; e++                         42 + 28
        tya
        adc     #$0015
        sta     z:dampf_frame+0
b1_for:
        cmp     #$0094
        bcc     b2_body             ; b2_body starts with tay
```

A pass for an inactive enemy costs 350 master cycles before and 480 after, 130 or 37 % more. A
pass for an active enemy pays 118 more at the join and 28 more where it sets up the call to
`add_danger`. `predict_dangers` runs once a tick, so its 8 passes account for about 1,000 of the
1,558. The item loop adds a little (16 passes, `const Item *it = &g_items[i]` from 54 to 58);
the rest is not traced. The game's own `predict_dangers` shows exactly these numbers on these
lines.

**What triggers it, as far as the game could narrow it down:**

- Without the call `add_coming_shot(e)`, both layouts compile the loop alike. The trigger is in
  the inlined callee's body, which runs on a rare path.
- The rest of the game's `predict_dangers` (the item, chaser and boss loops) is not needed.
- In the game `add_danger` is a real call (four callers); in the reduced file it has one caller
  and dampf inlines it. Both show the effect.
- A first, smaller version did not show it: both layouts gave the same outer loop. It had a
  smaller `Enemy`, no `add_danger`, and a callee without `shot_in` and without the `switch`.
  Which of these parts is needed, the game did not narrow down.
- Both builds keep the inner loop's index `k` in X, so the inlined loop does not visibly claim a
  register that the outer loop had before. Why dampf decides differently is not visible from
  the output.

**What the game would expect.** How a rare inner path addresses its stores should not decide
where the outer loop keeps its loop variables. The `x[5], y[5]` build shows the code dampf can
make for the same loop: X and Y across the common path, reloads only on the edges that come back
from the inlined callee.

**For the game.** It keeps the change, because `evaluate` and `predict_dangers` together still
cost less (24,767 against 26,237 master cycles a tick). It has no workaround: `lib/C_STYLE.md`
names no way to keep dampf from inlining a function. With a fix, `predict_dangers` should go
back to about 9,000, and the CPU partner would gain about 1,500 master cycles a tick.

To reproduce, in `docs/kit-bench` of the game's repository:

```sh
dampf build --entry main -o split.sfc outer_loop.c
dampf build --entry main -D ONE_ARRAY -o one.sfc outer_loop.c
# compare the enemy loop of _predict in split.s and one.s (the lines prev_ex[i] = e->x and i++)
```

In the game itself: the ROM of the working tree on 2026-12-03 (`Danger` with `xy[10]`) against
the same tree with `x[5], y[5]`, profiled with `dampf.emu.ExampleProfile` over the 7,200 ticks of
`build/snes/check_cpu.txt` (`snescheck --ticks 7200 --cpu`): `predict_dangers` 10,558 against
9,000.

## 21. Optional fixed-point headers: 8.8, 4.12 and 12.4 (2026-12-05)

**Done in 0.12.0** (`sdevkit/optional/fixed8_8.h`, `fixed4_12.h`, `fixed12_4.h`). The game's
`fixed.h` is gone; it uses `sdevkit_fx8_8` and `SDEVKIT_FX8_8`, and the ROM matches the PC as
before (2026-12-07).

Every game on the SNES needs fixed point, because the console has no floating point, and today
each one writes its own. Blubber Blasen has `src/game/fixed.h` (`fx8_8` in `int16_t`, with
`FX(i, frac256)`, `FX_INT` and `FX_FROM_INT`), and unsigned 8.8 positions in `internal.h` (`PX`,
`TO_POS`). The kit's own examples each carry their format too: ertuep moves in 12.4, mandelbrot
computes in 4.12, and mode7 and modes keep sine tables in 8.8. A newcomer who reads them learns
three formats but finds no header to include.

The proposal is one optional header per format, in the spirit of the layers in `sdevkit/easy.h`:
a game that includes it gets a tested type and its helpers, and a game that wants its own keeps
writing it. Nothing in the core depends on them.

| Header | Type | 1.0 is | Range (signed) | Used by |
| --- | --- | ---: | --- | --- |
| `sdevkit/fixed8_8.h` | `sdevkit_fx8_8` | 256 | -128 to 127.996 | Blubber Blasen, mode 7's matrix, sine tables |
| `sdevkit/fixed4_12.h` | `sdevkit_fx4_12` | 4096 | -8 to 7.9998 | mandelbrot |
| `sdevkit/fixed12_4.h` | `sdevkit_fx12_4` | 16 | -2048 to 2047.94 | ertuep |

The files are named `fixed`, the common short term in C (and the name the game's header already
has); the format in the name keeps it unambiguous. The types keep the short `fx` because they
appear in every declaration, and take the kit's `sdevkit_` prefix like its other names.

Each header would hold the same small set, so a game can move between formats by changing one
include:

- the signed type, and an unsigned one for screen positions (the game's 8.8 positions are
  `uint16_t`, because the playfield runs to 255 pixels);
- a constant from whole and fraction (`SDEVKIT_FX8_8(i, frac)`), folded at compile time;
- the integer part and the conversion from an integer, written as a plain shift. For 8.8 that is
  `>> 8`, which dampf's `ByteLoads` turns into a byte load (`docs/inside/optimizations.md`); the
  header should keep that form so the guide's measurement still holds.

Open for the kit to decide: whether a multiply (an `int32_t` product shifted back) belongs in the
headers, given what `lib/C_STYLE.md` measures for multiplication, and whether ertuep, mandelbrot
and mode7 should switch to the headers, which would give them a user and a test inside the kit.

Once a release has them, Blubber Blasen would replace the body of its `fixed.h` with an include of
`sdevkit/fixed8_8.h` and check the replays; the game's behaviour would not change.

## 22. 0.12.0: seven register macros are functions now, and no longer constant expressions (2026-12-07)

`SDEVKIT_MOSAIC`, `SDEVKIT_BGSC`, `SDEVKIT_BGNBA`, `SDEVKIT_OBSEL`, `SDEVKIT_BG_TIL_NUM`,
`SDEVKIT_BG_TIL_PAL` and `SDEVKIT_WSEL` became `static inline` functions. dampf inlines them at
every call, so the ROM costs the same, but a function call is no constant expression: the game's
compile-time check `BG_ENTRY(0, 7) == SDEVKIT_BG_TIL_PAL(7)` stopped compiling, and so would any
use in a `static const` table, a `case` label or an array size. The release notes say nothing
changes for existing code. The game now checks the bits against the literal `7u << 10` and
compares them with the function in a test. Either the release notes name the change, or the
macros stay as macros beside the functions for constant use.

Behaviour: unchanged.

## 23. The C23 forms that `lib/C_STYLE.md` prefers do not compile with MSVC (2026-12-07)

The guide's section 2a asks for `bool`, `nullptr`, `constexpr` and `enum E : uint8_t`. MSVC
14.52 (Visual Studio 2026) with `/std:clatest` takes none of them, tested one form a file:

| Form | MSVC 14.52 |
| --- | --- |
| `static_assert`, `[[nodiscard]]`, `[[maybe_unused]]`, `[[fallthrough]]`, `unreachable()`, `f()`, `typeof`, digit separators, binary literals, anonymous structs | yes |
| `bool`, `true`, `false` | no: only through `<stdbool.h>`, and the kit's win64 build compiles with `/X`, where dampf's include folder has none |
| `nullptr` | no |
| `constexpr` | no: `dampf.h` maps it to `const`, which C takes as neither an array size nor a `case` label (`error C2057`) |
| `enum E : uint8_t` | no |

So a game that follows the guide no longer builds with `superdevkit build win64`. `examples/catchme`
uses `bool` and `constexpr`; I did not build it for win64, but by the table it should fail
there. `dampf.h` could give MSVC `bool`, `true`, `false` and `nullptr` (`_Bool`, 1, 0,
`((void *)0)`); for `constexpr` and the fixed enum no shim exists, so the guide could say where
they fail, or the win64 build could use clang-cl, which takes all of them. Blubber Blasen moved to
C23 with only the forms of the first row (its ADR-0011) and takes the others when they work
with MSVC.

## 24. `compile_commands.json` still says `-std=c99` (2026-12-07)

`superdevkit build snes` writes `build/compile_commands.json` for editors with `cc -std=c99`
(`Build.java`, `compileCommands`). dampf takes C23 now, so an editor reading the file marks
`static_assert`, `[[nodiscard]]` or `f()` as errors where dampf has none. `-std=c23` would match.

## 25. `fixed8_8.h`: the example's comment and the text disagree on `SDEVKIT_FX8_8(-2, 64)` (2026-12-07)

The header's example says `SDEVKIT_FX8_8(-2, 64),       // -2.25`, the macro's description says
the same constant is -1.75 (and that -2.25 is `SDEVKIT_FX8_8(-3, 192)`). The text is right: -2 ×
256 + 64 = -448, which is -1.75.
