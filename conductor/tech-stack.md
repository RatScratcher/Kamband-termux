# Technology Stack - Kamband

This document details the languages, dependencies, build systems, and execution environments utilized in the Kamband project.

## 1. Core Languages
- **C (ISO C99/POSIX):** The entire game engine, data handling, and platform interfaces are implemented in C.
- **Lua 4.0:** An embedded Lua interpreter integrated within the engine to allow dynamic event scripting.
- **Python 3:** Supplemental scripts (e.g., `gen_mutations.py`, test runners, and automated patchers).

## 2. Platform & UI Interfaces
- **Termux / Standard Curses:** Uses `ncurses` (standard standard unix build via `makefile.std`) to run inside curses-compatible shells.
- **SDL Graphics Target:** Uses Simple DirectMedia Layer `SDL 1.x` and `SDL_mixer` (compiled via `Makefile.sdl`) for graphical tilesets and sound support.
- **Legacy X11 / Native Desktop:** Support for standard X Window System (`main-x11.c`, `main-xaw.c`) and native operating system UI hooks.

## 3. Build & System Requirements
- **Compiler:** Clang or GCC supporting standard C build targets.
- **Build Automation:** POSIX `make` files inside the `src/` directory.
- **Binary Data Files:** Binary representations in `lib/data/` parsed at boot-up, generated from text source configurations in `lib/edit/`.
- **Node.js Utilities:** Local packages managed via `package.json` (e.g., `reasonix` for testing/simulation purposes).
