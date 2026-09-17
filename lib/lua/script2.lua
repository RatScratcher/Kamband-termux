--
-- Kamband Lua Scripting: Boss Fight — Second Phase
--
-- When a unique (boss) monster dies, spawn minions nearby
-- as a "second phase" of the fight.
-- Demonstrates monster spawning from Lua.
--

-- Chain to the previous on_monster_death handler (global avoids Lua 4.0 upvalue bug)
_script2_chain_death = on_monster_death

function on_monster_death(r_idx, y, x)
	-- Chain first so quest tracking runs before boss effect
	if _script2_chain_death then
		_script2_chain_death(r_idx, y, x)
	end
	
	local info = angband.r_info(r_idx)
	if info.is_unique ~= 1 then
		return
	end
	
	-- Spawn 3-5 minions around the corpse
	local count = angband.rand_range(3, 5)
	local spawned = 0
	
	for i = 1, count do
		for attempt = 1, 10 do
			local ny = y + angband.rand_range(-2, 2)
			local nx = x + angband.rand_range(-2, 2)
			
			if angband.map_floor_bold(ny, nx) == 1 
			   and angband.map_m_idx(ny, nx) <= 0 then
				
				-- Try a non-unique version (usually 1 index lower)
				local minion = r_idx
				local alt = angband.r_info(r_idx - 1)
				if alt and alt.is_unique == 0 then
					minion = r_idx - 1
				end
				
				local m = angband.spawn_monster(minion, ny, nx)
				if m > 0 then
					spawned = spawned + 1
				end
				break
			end
		end
	end
	
	if spawned > 0 then
		angband.msg("The fallen boss's minions swarm to avenge their master!")
	end
end
