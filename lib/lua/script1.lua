--
-- Kamband Lua Scripting: The Rat Slayer Quest
--
-- A simple quest: kill 10 low-level monsters on depth 1 to earn a reward.
-- Demonstrates persistent state tracking via kamband_state.
--

-- Initialize quest state
if not kamband_state.quest_rat_slayer then
	kamband_state.quest_rat_slayer = {
		kills     = 0,
		target    = 10,
		active    = true,
		completed = false,
	}
end

-- Use a global alias to avoid Lua 4.0 upvalue issues with nested functions
rat_slayer_quest = kamband_state.quest_rat_slayer

-- Chain to the original on_monster_death (use global to avoid Lua 4.0 upvalue issue)
_script1_orig_death = on_monster_death

function on_monster_death(r_idx, y, x)
	-- Call the original (boss announce, etc.)
	if _script1_orig_death then
		_script1_orig_death(r_idx, y, x)
	end
	
	if not rat_slayer_quest.active then
		return
	end
	
	-- Only track kills on depth 0 (town) and depth 1
	local depth = angband.depth()
	if depth > 1 then
		return
	end
	
	local info = angband.r_info(r_idx)
	
	-- Count any non-unique kill
	if info.is_unique == 0 then
		rat_slayer_quest.kills = rat_slayer_quest.kills + 1
		angband.msg("Rat slayer: " .. rat_slayer_quest.kills .. "/" .. rat_slayer_quest.target .. " slain.")
		
		if rat_slayer_quest.kills >= rat_slayer_quest.target and not rat_slayer_quest.completed then
			rat_slayer_quest.completed = true
			rat_slayer_quest.active = false
			angband.msg_bonus("QUEST COMPLETE: The Rat Slayer!")
			angband.msg_bonus("Your blade is now stained with vermin blood.")
			
			-- Spawn reward near player
			angband.spawn_item(20, 3, 1, angband.player_y(), angband.player_x())
		end
	end
end
