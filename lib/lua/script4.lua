--
-- Kamband Lua Scripting: Help
--
-- This script prints API documentation to the game log.
-- Loaded on startup. To view again mid-game, save and reload.
--

function on_level_load(depth)
	if depth == 0 then
		angband.msg_bonus("Lua scripting active. See lib/lua/scripts/README.txt for API docs.")
		angband.msg("Type '~4' (knowledge ~ script help) or read lib/lua/scripts/README.txt")
	end
end
