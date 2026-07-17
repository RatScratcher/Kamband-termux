# Product Definition - Kamband

Kamband is a classic fantasy roguelike game descended from Angband, featuring a complex C-based monolithic architecture. It is optimized to compile and run on Android terminals via Termux using ncurses or standard POSIX terminal wrappers, as well as graphical targets using SDL 1.x.

## 1. Product Vision & Goals
- **Portability & Performance:** Ensure high-performance roguelike gameplay on resource-constrained Android terminal environments (Termux) and graphical desktop interfaces.
- **Rich Gameplay Mechanics:** Implement complex world simulations including elevation tracking, pets, and alchemical recipe interactions.
- **Modular Interface:** Maintain strict abstraction boundaries between the game engine core and platform-specific frontend layers (Curses, SDL, X11, Win/Mac native).

## 2. Core Features
- **Extended Map Geometry:** Expanded 400x400 dungeon grid bounds (using `MAX_HGT` and `MAX_WID`).
- **Real Elevation (z-axis):** Real elevation tracking and variable vertical axis mechanics.
- **Embedded Lua Engine:** Lua 4.0 integration for dynamic event and content scripting.
- **Custom Classes & Races:** Unique playstyles including Mutant race, Corrupted class (spells and armor/weapon restrictions), and Beastmaster class (charisma-based pet summoning).
- **Pet Subsystem:** Vicious and independent pet mechanics that can track and fight monsters independently.
- **Alchemy System:** Alchemical ingredients combining recipes with failure side effects and recipe memory.
- **Biomes & Level Generation:** Updated level generation utilizing variable cellular automata biomes for varied mazes, terrain, and caverns.
- **Variable Level Sizes:** Special smaller, randomly created 100x100 tile dungeon levels to break up standard generation, containing unique features.
- **Deep Dungeon Commerce:** A traveling salesman appearing on deeper dungeon levels to improve buying/selling utility without leaving the level.
- **Passive Powerhouse Entities:** Extremely powerful monsters that ignore the player unless they are directly attacked.
- **Engine Debug Hooks:** Developer overrides via Wizard Mode (`-w`) and Fiddle Mode (`-f`).

## 3. Architecture & Technical Constraints
- **State Management:** Core game state tracked globally via player structure `p_ptr` and grid matrix `cave`.
- **Custom RNG Engine:** Complete removal of standard library PRNG in favor of a custom, deterministic local RNG engine.
- **Performance Optimizations:** 
  - Prefer loading rows to local pointers rather than deep nested array lookups for dungeon matrix access.
  - Cave generation (`generate_cave()`) restricted to a maximum of 5 iterations to prevent CPU stalling.
  - Restricted early dungeon level (1–10) room allocation caps (~150) and minimized streamers.
  - Pre-computed floor tile indexed lookup instead of brute-force coordinates for item and monster spawns.
  - Prompt terminal flushing via `Term_fresh()` during slow CPU-bound operations.
