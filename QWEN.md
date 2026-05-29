# PROJECT: Kamband (Angband Variant)
## 🌍 Overview
- Legacy C roguelike (~2000 era), actively extended with 400×400 maps & elevation mechanics.
- Core logic: C. Embedded Lua 4.0 interpreter for scripting.
- Modular frontends: SDL, X11/Xaw, Curses, Windows, Mac.
- Wizard/Debug modes: `-w` (wizard), `-f` (fiddle).
- Recent refactor: Mutation system replaced with table-driven functions (`mutations[]` + apply logic).

## 💻 Environment & Build (Termux/GCC)
- **Primary build:** `make -f makefile.std` (STD frontend for Termux/Android)
- **SDL build:** `make -f Makefile.sdl` (requires SDL 1.x + SDL_mixer dev libs)
- **Default build:** `make` (Curses/X11 fallback)
- **Clean:** `make clean`
- **Install:** `make install` → copies `angband` to parent dir
- **Data path:** `lib/data/` (`.raw` generated from `lib/edit/` `.txt`). Update version numbers in `.txt` on release.
- **Env var:** `ANGBAND_PATH` points to `lib/`. Defaults to compiled-in path if unset.

## 🧠 Architecture & Critical Paths
- `angband.h` → Master header (includes most subsystems)
- `config.h` / `h-config.h` → System/build-time config
- `p_ptr` → Global player state struct
- `cave[][]` → 2D dungeon grid array
- Modular layout: `cave.c` (dungeon gen), `monster1.c` (monster logic), `cmd1.c` (player commands), `main-xxx.c` (frontend UI)
- Custom RNG: Replaced original RNG. **Do not modify or bypass RNG calls.**
- Save/Load format: Legacy binary/text. **Never alter field order or sizes without explicit migration code.**

## ⚡ Performance & Legacy Constraints (STRICT)
- **Grid bounds:** 400×400. Always validate against `MAX_HGT` / `MAX_WID` in `defines.h`.
- **Memory access:** Prefer local pointers over repeated `cave[y][x]` lookups.
- `generate_cave` cap: Hard limit at 5 attempts to prevent generation lag.
- **Early levels (1–10):** ~150 rooms max, reduced streamers.
- **Placement logic:** Use floor-tile indexing. **Never use blind `(y,x)` random loops.**
- **UI sync:** Always call `Term_fresh()` after printing `"Loading..."` during heavy CPU tasks.
- **Standard:** C99 compatible. No C11/C23 features. GCC on Termux (ARM64).

## 🧪 Headless Validation & Testing
- Run from parent of `src/`: `./angband --headless --turns <N> -n`
- Use seed-stable simulation as behavioral oracle. Compare stdout before/after changes.
- **Validation script:**
```bash
  #!/bin/bash
  SEED=${1:-42} TURNS=${2:-100}
  BEFORE=$(./angband --headless --turns $TURNS -n 2>&1)
  AFTER=$(./angband --headless --turns $TURNS -n 2>&1)
  [ "$BEFORE" = "$AFTER" ] && echo "✅ Stable" || { echo "❌ Drift"; diff <(echo "$BEFORE") <(echo "$AFTER"); }
```

## 🤖 AI Coding Rules (Qwen CLI)
1. **Output format:** Only show minimal `git diff` + 3-line rationale. Never rewrite full files.
2. **Preserve:** Function signatures, global visibility, save format, RNG flow, macro contracts.
3. **Avoid:** Dynamic allocation changes, strict aliasing assumptions, C++-style casts, VLAs, `<stdatomic.h>`, `_Generic`.
4. **Pattern alignment:** Match existing table-driven refactor style (e.g., `static const struct { ... } table[]`).
5. **File scope:** Attach ≤3 files per prompt. Qwen CLI context window is large but legacy C macro expansion blows tokens fast.
6. **Termux limits:** Keep AI input < 20K tokens/request. Avoid generating massive diffs; use incremental patches.

## 💡 Qwen CLI Workflow
1. `qwen add src/target.c include/target.h defines.h`
2. Prompt: `@file ... Context: [paste section above] Task: [specific change] Output: diff only + validation seeds`
3. Apply: `git apply <patch>` or manual copy
4. Validate: `./headless_check.sh 42 100`
5. Commit: `git commit -m "refactor: <module> to table-driven pattern"`
