# GEMINI.md

## Project Overview

This directory contains the source code for **Kamband**, a heavily modified variant of **Angband** (a classic fantasy roguelike game). The project is written primarily in legacy **C** and features a complex, multi-file monolithic architecture.

### Architecture Features
* **Active Mechanics:** Dungeon grid size expanded to 400x400. Real elevation tracking and variable z-axis mechanics are fully implemented.
* **Embedded Scripting:** Integrates an embedded Lua 4.0 engine for dynamic event and content scripting.
* **Modular Frontends:** Implements a strict platform abstraction layer (`main-xxx.c`) adhering to the `z-term.h` interface:
    * `main-std.c` / `main-cap.c` (Standard Unix/Termux Curses/Ncurses terminals)
    * `main-sdl.c` (Simple DirectMedia Layer 1.x graphical/audio target)
    * `main-x11.c` / `main-xaw.c` (Legacy X Window System)
    * `main-win.c` / `main-mac.c` (Platform-native compilation layers)
* **Engine Debug Hooks:** Includes runtime development overrides via `-w` (Wizard Mode) and `-f` (Fiddle Mode).

## Technical Overrides

* **RNG Subsystem:** The standard library pseudo-random number generator has been completely stripped and replaced with a custom, deterministic local RNG engine.
* **Global Variables & State:** * `p_ptr`: Global pointer tracking the primary player structure state.
    * `cave`: Global 2D array matrix holding structural dungeon tile and entity information.

## Specific Feature Logic

* **Map Geometry & Bounds:** Dungeon matrices are explicitly sized to 400x400 grids. All coordinate indexing loops must validate bounds checking against `MAX_HGT` and `MAX_WID` constants defined in `src/defines.h`. This ensures dark maze sectors and elevation steps render safely without memory violations.

## Performance Constraints

* **Grid Optimization:** Due to the expanded 400x400 footprint, structural lookups are highly sensitive. Avoid deep nested array lookups; prefer loading rows to local pointers for performance critical algorithms.
* **Safety Timeouts:** `generate_cave()` operations are strictly capped at a maximum of 5 iterations to avoid CPU stalling and thread locks during complex layouts.
* **Density Scaling:** Early dungeon depths (Levels 1–10) are restricted to a maximum room allocation cap of ~150 and minimal room streamers.
* **Entity Placement Loops:** Avoid "blind" or brute-force random coordinate `(y, x)` allocation loops. Always prefer indexed array matching against pre-computed floor tiles when spawning items or monsters.
* **Terminal Flushing:** Explicitly invoke `Term_fresh()` immediately following any "Loading" interface prints to force immediate screen buffer flushes during prolonged CPU-bound routines.

## Building and Running

The project relies on standard POSIX `make`. Runtime binaries depend heavily on raw binary parsing files located in `lib/data/`, which must be generated from human-readable configuration scripts in `lib/edit/`. If structural variables are updated, matching version integers in the text templates must be bumped manually.

**Running and Regression Testing**
# Execute local runtime build
./angband

# Install binary to root directory and execute
make install && ../angband

# Headless Automations: Run regression simulations from parent directory
../angband --headless --turns 100 -n

### Target Dependencies
* **Termux Standard:** Requires `ncurses` or standard POSIX terminal wrappers.
* **SDL Graphical:** Requires native installation of development headers for `SDL 1.x` and `SDL_mixer`.

### Build Commands

Execute all compilation statements directly inside the `src/` subdirectory:

```bash
# Target 1: Build optimized standard version for Android Termux
make -f makefile.std

# Target 2: Build SDL graphical version with audio support
make -f Makefile.sdl

# Target 3: Build default fallback version (Curses/X11)
make

# Cleanup: Purge compiled object files (.o) and executable binaries
make clean

* **Common Runtime Flags**
-w : Boot process directly into Wizard Debug Mode.
-n : Bypass save file checkpoints and force initialize a new character profile.
-g : Request software-rendered graphics mode execution.
-s <num> : Dump the top high score listings up to specified value and exit.
-u <name> : Target and load a distinct character savefile matching <name>.

* **Development Conventions**
Source Modularity: Logical functional layers are segmented by file definitions:
cave.c : Generation routines, map arrays, and environmental geometry steps.
monster1.c : Combat AI, pathfinding logic, and status arrays.
cmd1.c : Keystroke mapping, player command definitions, and actions.
Global Includes: angband.h acts as the master system inclusion layer. Local environments are modified via config.h and target platform definitions inside h-config.h.
Data Path Handling (ANGBAND_PATH): Asset parsing maps directly to the local lib/ tree layout. The fallback path can be completely overwritten at execution time by exporting the $ANGBAND_PATH shell variable.
