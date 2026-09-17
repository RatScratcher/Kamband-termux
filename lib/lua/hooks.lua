--
-- Kamband Lua Scripting: Hook Handlers
--
-- This file defines the default event handler functions.
-- Each function is optional — if absent, the C engine skips it silently.
--
-- Other script files (script1.lua, script2.lua, ...) can override these
-- functions and chain to the original using the pattern:
--
--     local original_handler = on_xxx
--     function on_xxx(...)
--         if original_handler then original_handler(...) end
--         -- your custom logic here
--     end
--

function on_turn()
	local turn = angband.turn()
	
	-- Milestone message every 10000 turns
	if turn - (turn / 10000) * 10000 == 0 and turn ~= kamband_state.turn_msg then
		kamband_state.turn_msg = turn
		angband.msg_bonus("You have survived " .. turn .. " turns!")
	end
end

function on_level_load(depth)
	angband.msg("You enter level " .. (depth + 1) .. ".")
	
	if depth == 4 then
		angband.msg_bonus("A foul stench of rodents fills the air...")
	end
	
	if depth == 9 then
		angband.msg_bonus("The dungeon grows more dangerous...")
	end
end

function on_monster_death(r_idx, y, x)
	local info = angband.r_info(r_idx)
	
	if info.is_unique == 1 then
		angband.msg_bonus("You have slain " .. info.name .. "!")
	end
end

function on_player_damage(amount, r_idx)
	-- Placeholder
end

function on_level_gen()
	-- Placeholder — called after cave generation, before level feeling
end

function on_player_death()
	-- Placeholder — player just died from damage
end

function on_item_pickup(tval, sval)
	-- Placeholder — item was just picked up
end

function on_item_drop(tval, sval)
	-- Placeholder — item was just dropped
end

function on_quest_complete()
	-- Placeholder — quest completed at Lord's castle
	angband.msg_bonus("A great deed has been recorded in the annals of history!")
end

--- Dream Dimension Hooks ---

function on_dream_enter()
	-- Fires when the player steps into a dream portal
	angband.msg_print("Your mind opens into the Dream Realms...")

	-- Announce the dream depth
	if angband.depth() <= 5 then
		angband.msg_print("The dream is shallow and gentle... for now.")
	elseif angband.depth() <= 15 then
		angband.msg_print("Deeper dreams twist and coil around you.")
	else
		angband.msg_print("This deep, the dream has teeth.")
	end
end

function on_dream_slip()
	-- Fires during reality-slip events in the dream dimension
	-- You can use this for custom dream events:
	-- monster mutations, object transformations, etc.

	local roll = angband.rand_range(1, 100)

	if roll <= 10 then
		-- 10% chance: the dream spawns a monster
		local r_idx = angband.rand_range(1, angband.max_race_idx() - 1)
		-- Avoid trying to spawn index 0 (player)
		if r_idx <= 0 then r_idx = 1 end
		local py, px = angband.player_y(), angband.player_x()
		angband.spawn_monster(r_idx, py + 2, px)
		angband.msg_print("The dream gives birth to a thought-form!")
	elseif roll <= 25 then
		-- 15% chance: ominous flavor
		angband.msg_print("Something vast shifts in the darkness beyond the dream...")
	elseif roll <= 35 then
		-- 10% chance: brief map reveal
		angband.msg_print("The dream parts its veil momentarily.")
		angband.wiz_lite()
	end
end
