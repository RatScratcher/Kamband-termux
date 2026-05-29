# GEMINI.md

## Project Overview

This directory contains the source code for **Kamband**, a variant of **Angband**, a classic fantasy roguelike game. The project is written primarily in **C** and has a complex, multi-file structure typical for a large C application from its era.

Key features identified from the source code:
*   **Active Development** Current levels are now 400x400. Elevation mechanics added. 
*   **C-based Game Logic:** All core game mechanics, such as character generation, dungeon creation, combat, and object handling, are implemented in C.
*   **Lua Scripting:** The game embeds a Lua 4.0 interpreter, allowing for parts of the game to be scripted.
*   **Modular Frontends:** The application is designed to be cross-platform with several frontend modules (`main-xxx.c`) for different graphical and terminal environments, including:
    *   Simple DirectMedia Layer (SDL)
    *   X11 / Xaw (for Unix-like systems)
    *   Curses / Ncurses (for terminals)
    *   Windows
    *   Macintosh
*   **Wizard and Debug Modes:** The game includes special modes (`-w` for wizard, `-f` for fiddle) for debugging and development.

## Technical Overrides

The RNG has been replaced with a custom version

## Key Varible Reference

*   **Global State:** The player is managed via the p_ptr struct, and dungeon information is primarily in the cave array.

## Specific Feature Logic

*   **Map Logic:** Dungeon grids are now 400x400. Always check bounds against MAX_HGT and MAX_WID constants in defines.h to ensure elevation and dark maze sectors render correctly.

## Performance Constraints
* **Grid Size:** 400x400. Optimization is critical.
* **Optimization Patterns:** Prefer local pointers over repeated 2D array lookups.
* **Generation Caps:** `generate_cave` is capped at 5 attempts to prevent lag.
* **Complexity:** Early dungeon levels (1-10) should use reduced room counts (~150) and fewer streamers.
* **Placement:** Avoid "blind" random (y, x) allocation loops; prefer floor-tile indexing for objects/monsters.
* **UI:** Always use `Term_fresh()` after a "Loading" message to ensure visibility during heavy CPU tasks.


## Building and Running

The project uses `make` for compilation. Different `Makefile` configurations are provided for various target systems.

### Dependencies

For the recommended SDL build, you will need the **SDL 1.x** and **SDL_mixer** development libraries installed on your system. For other builds, you may need libraries like `ncurses` or `X11`.

### Build Commands

The primary build commands are executed from this `src` directory.

1.  **Build with STD for Termux on Android.**
    This will be the main version for building the game.**
    ```bash
    # This explains the command to buikd for Termux using the std makefile.
    make -f makefile.std
    ```

2.  **Build with SDL (Recommended for modern systems):**
    This will create a graphical version of the game.
    ```bash
    # This explains that the command builds the project using the SDL Makefile.
    make -f Makefile.sdl
    ```

3.  **Build with Curses/X11 (for Unix-like terminals):**
    This is the default target of the main Makefile.
    ```bash
    # This explains that the command builds the project using the default Makefile.
    make
    ```

4.  **Clean Build Files:**
    To remove all compiled object files (`.o`) and the `angband` executable:
    ```bash
    # This explains that the command cleans the project of compiled files.
    make clean
    ```

### Running the Game

After a successful build, the `angband` executable will be located in the current (`src/`) directory.

1.  **Run directly:**
    ```bash
    # This explains that the command runs the compiled game.
    ./angband
    ```

2.  **Install and Run (Optional):**
    The `install` target copies the executable to the parent directory (`../`).
    ```bash
    # This explains that the command copies the executable to the parent directory.
    make install
    # This explains that the command runs the game from the parent directory.
    ../angband
    ```
3.  **Run in Headless Mode**
    Invoke ./angband --headless --turns 100 -n. This allows the gane to be run for the number        of turns after --turns. Needs to be run from the parent directory of src.


I'm ready to finalize the changes. May I go
### Common Runtime Options

*   `-w`: Start in "wizard mode," which enables debugging commands.
*   `-n`: Start a new character.
*   `-g`: Request graphics mode.
*   `-s<num>`: Show the top `<num>` high scores.
*   `-u<name>`: Use the savefile for character `<name>`.

## Development Conventions

*   **Code Structure:** The source code is divided into many `.c` files, each responsible for a specific part of the game (e.g., `cave.c` for dungeon generation, `monster1.c` for monster logic, `cmd1.c` for player commands).
*   **Header Files:** `angband.h` is the top-level header file that includes most other necessary headers. `config.h` and `h-config.h` contain system-specific and build-time configurations.
*   **Game Data Path (`ANGBAND_PATH`):** The game expects a `lib/` directory containing game data (help files, character history templates, etc.). The `main.c` file shows that the `ANGBAND_PATH` environment variable can be set to point to the location of this `lib/` directory. If not set, it defaults to a compiled-in path.
*   **Frontends:** To add a new platform or display system, a new `main-xxx.c` file would need to be created that implements the `z-term.h` terminal interface, and a corresponding `Makefile.xxx` would be required to build it.
