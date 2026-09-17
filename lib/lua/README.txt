============================================================
  KAMBAND LUA SCRIPTING API REFERENCE
============================================================

This file documents the Lua scripting system available in Kamband.
Scripts are loaded from the lib/lua/ directory at game startup.


LOADING ORDER
-------------
Scripts are loaded in this order:
  1. lib/lua/init.lua       -- global state setup (runs first)
  2. lib/lua/hooks.lua      -- default event handlers
  3. lib/lua/script1.lua    -- additional scripts (1-50)
  4. lib/lua/script2.lua
  5. ...
  50. lib/lua/script50.lua

Scripts can override functions defined by earlier scripts. 
Use the chaining pattern to extend existing handlers.


EVENT HOOKS (define these global functions in your scripts)
-----------------------------------------------------------

  on_turn()
    Called every game turn after the player acts.
    Use angband.turn() to get the current turn number.

  on_level_load(depth)
    Called when entering a new dungeon level.
    depth = 0-based (town = 0, dungeon level 1 = 1).

  on_level_gen()
    Called immediately after a new level is generated.
    Use angband.spawn_monster() or angband.spawn_item() to modify
    the freshly generated dungeon.

  on_monster_death(r_idx, y, x)
    Called when any monster dies.
    r_idx = monster race index, y/x = death position.
    Use angband.r_info(r_idx) to get monster details.

  on_player_death()
    Called when the player dies from damage.
    Last chance to run script logic before the death screen.

  on_player_damage(amount, r_idx)
    Called when the player takes damage (before invulnerability).
    amount = damage amount, r_idx = 0 (attacker info not yet wired).

  on_item_pickup(tval, sval)
    Called when the player picks up an item.
    tval = item type value (e.g. 20 for weapons), sval = subtype.

  on_item_drop(tval, sval)
    Called when the player drops an item.

  on_quest_complete()
    Called when the player completes a quest at the Lord's castle.


API REFERENCE (all functions under the "angband" table)
--------------------------------------------------------

PLAYER INFO:
  angband.depth()            -- current dungeon depth (0 = town)
  angband.turn()             -- current game turn number
  angband.player_hp()        -- current hit points
  angband.player_maxhp()     -- maximum hit points  
  angband.player_level()     -- player experience level
  angband.player_x()         -- player X coordinate on current map
  angband.player_y()         -- player Y coordinate on current map
  angband.player_stat(n)     -- current stat value (0=STR, 1=INT, 2=WIS, 3=DEX, 4=CON, 5=CHA)
  angband.player_stat_max(n) -- maximum stat value
  angband.player_is_blind()  -- returns 1 if player is blind, 0 otherwise

MESSAGING:
  angband.msg(text)          -- display a message in the game log
  angband.msg_bonus(text)    -- display a bonus/important message (yellow)
  angband.msg_format(text)   -- display a formatted message
  angband.sound(val)         -- play a sound effect by ID

MAP QUERIES:
  angband.map_floor_bold(y, x)  -- 1 if tile is walkable floor, 0 otherwise
  angband.map_m_idx(y, x)       -- monster index at position (0 = empty, <0 = player)
  angband.map_dist(y1,x1, y2,x2)  -- distance between two points
  angband.map_los(y1,x1, y2,x2)   -- 1 if there's line-of-sight between points, 0 otherwise

MONSTER INFO:
  angband.r_count()           -- total number of monster races defined
  angband.r_info(r_idx)       -- returns a table with these fields:
      .name        -- monster name (string)
      .hdice       -- hit dice count
      .hside       -- hit dice sides  
      .speed       -- movement speed
      .level       -- monster level
      .rarity      -- spawn rarity (lower = more common)
      .exp         -- experience value
      .is_unique   -- 1 if unique/boss monster
      .is_evil     -- 1 if evil-aligned
      .is_undead   -- 1 if undead

  angband.spawn_monster(r_idx, y, x)  
      -- place a monster at (y,x). Returns 1 on success, 0 on failure.

ITEM SPAWNING:
  angband.spawn_item(tval, sval, count, y, x)
      -- create an item at (y,x). 
      -- tval = item type, sval = subtype, count = quantity.
      -- Returns 1 on success, 0 on failure.

RANDOM NUMBERS:
  angband.randint(max)           -- random integer 0 to max-1
  angband.rand_range(low, high)  -- random integer low to high-1


CHAINING PATTERN
----------------
Multiple scripts can contribute to the same event hook using chaining:

    -- Save the original handler
    local _orig = on_monster_death
    
    -- Replace with your wrapper
    function on_monster_death(r_idx, y, x)
        -- Call the original first
        if _orig then _orig(r_idx, y, x) end
        
        -- Add your custom logic
        local info = angband.r_info(r_idx)
        if info.is_unique == 1 then
            angband.msg_bonus("Boss slain: " .. info.name)
        end
    end


PERSISTENT STATE
----------------
The global table "kamband_state" persists across script reloads
(but resets on game restart). Use it to store quest progress,
counters, or any data that should survive between levels.

    if not kamband_state.my_data then
        kamband_state.my_data = { kills = 0, visited = false }
    end


EXAMPLE SCRIPTS (included)
---------------------------
  init.lua     -- global state, loaded first
  hooks.lua    -- default handlers for all hooks
  script1.lua  -- Rat Slayer quest: kill 10 monsters, earn a reward
  script2.lua  -- Boss second phase: spawn minions when a unique dies
  script3.lua  -- Deep dungeon hazards: periodic random spawns
  script4.lua  -- Help message on town entry


TROUBLESHOOTING
---------------
- Script syntax errors appear in the plog file (kamband.log) and
  in the game message area.
- Runtime errors in hook functions show as "Lua error: ..." messages.
- Missing hooks are silently ignored (no error).
- To reload scripts mid-game: save, quit to main menu, reload save.
