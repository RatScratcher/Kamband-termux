--
-- Kamband Lua Scripting: Deep Dungeon Hazards
--
-- On depth 15+, periodically spawn a random monster near the player.
-- Demonstrates the on_turn hook for periodic effects.
--

_script3_chain_turn = on_turn

function on_turn()
	-- Chain to milestone messages
	if _script3_chain_turn then
		_script3_chain_turn()
	end
	
	local turn  = angband.turn()
	local depth = angband.depth()
	
	-- Only on depth 15+ every 200 turns
	if depth < 14 or turn - (turn / 200) * 200 ~= 0 then
		return
	end
	
	local py = angband.player_y()
	local px = angband.player_x()
	
	-- Pick a random non-unique monster
	local r_max = angband.r_count()
	if r_max <= 0 then return end
	
	for attempt = 1, 5 do
		local r_idx = angband.rand_range(30, r_max - 1)
		if r_idx >= r_max then r_idx = r_max - 1 end
		
		local info = angband.r_info(r_idx)
		if info.is_unique == 1 or info.rarity > 10 then
			-- Skip uniques and very rare
		else
			-- Find spot away from player
			local ny = py + angband.rand_range(-3, 3)
			local nx = px + angband.rand_range(-3, 3)
			
			if angband.map_floor_bold(ny, nx) == 1 
			   and angband.map_m_idx(ny, nx) <= 0
			   and angband.map_dist(py, px, ny, nx) > 1 then
				
				local m = angband.spawn_monster(r_idx, ny, nx)
				if m > 0 then
					angband.msg_bonus("You hear a distant roar...")
					return
				end
			end
		end
	end
end
