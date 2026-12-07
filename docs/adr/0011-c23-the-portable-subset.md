# ADR-0011: C23, but only the forms every compiler of the game takes

Date: 2026-12-07
Status: accepted; amends ADR-0001 (the game in C99)

## Context

ADR-0001 chose C99 because it was what the 65816 compilers came closest to and what MSVC, GCC,
Clang and Emscripten all built unchanged. Since ADR-0007 the only 65816 compiler is the kit's
dampf, and superdevkit 0.12.0 moves the kit to C23: dampf accepts most of it, the kit builds its
desktop and web versions with `-std=c23` (MSVC: `/std:clatest`), and its C guide
(`lib/C_STYLE.md`, section 2a) prefers the C23 forms in game code.

The game has more compilers than the kit's examples, though. CMake builds the PC version with MSVC
on Windows, GCC or Clang on Linux and Emscripten for the web, and the kit's `superdevkit build
win64` uses MSVC too. Tested with MSVC 14.52 (Visual Studio 2026) and `/std:clatest` on
2026-12-07, MSVC's C compiler takes most of C23 but not four forms the kit's guide recommends:

| Form | MSVC 14.52 |
| --- | --- |
| `static_assert`, `[[nodiscard]]`, `[[maybe_unused]]`, `[[fallthrough]]`, `unreachable()` | yes |
| `f()` for no parameters, `typeof`, digit separators, binary literals, anonymous structs | yes |
| `bool`, `true`, `false` as keywords | no (only through `<stdbool.h>`, which the kit's `/X` build hides) |
| `nullptr` | no |
| `constexpr` | no; the kit's `dampf.h` turns it into `const`, which C does not take as an array size or `case` label |
| `enum E : uint8_t` | no |

## Decision

1. **The game is C23** with no compiler extensions: CMake sets `C_STANDARD 23` (MSVC gets
   `/std:clatest`). The host tools `map2c` and `gfx2c` stay C99, as `build_snes.sh` compiles them.
2. **Game code uses only the forms of the upper two rows**, where the kit's guide asks for them:
   `static_assert` for compile-time checks, `f()` for an empty parameter list, `[[nodiscard]]` on
   a function whose result must not be dropped (the slot allocators, `replay_load`),
   `[[maybe_unused]]` on a parameter a body ignores.
3. **`bool`, `nullptr`, `constexpr` and enums with a fixed type wait** until the kit makes them
   work with MSVC or MSVC learns them (kit finding 23). Flags stay `uint8_t`, null pointers `0`,
   constants `#define`.

## Consequences

- Every build keeps working, the ROM included: the move built a ROM whose timing report is the
  same as before, and the ROM matches the PC for 7,200 ticks solo and 7,200 with the CPU partner.
- The code mixes the styles for a while: `static_assert` and `f()` are C23, flags are still
  `uint8_t` with 0 and 1. When the four forms become portable, a second pass moves to them.
- Linux needs a GCC or Clang that knows C23 (GCC 14 or Clang 18 for `-std=c23`; CMake picks
  the flag), and the web build an Emscripten with such a Clang. Only the Windows build was tested
  for this decision.
- `unreachable()` and digit separators have no place in the game yet: no `default` branch is
  truly unreachable, and no constant is long enough for separators to help.
