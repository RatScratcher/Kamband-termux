--
-- Kamband Lua Scripting: Init
-- 
-- This file runs when the Lua interpreter starts (at game launch).
-- It sets up global state for persistent script data.
--
-- Scripts use the global 'kamband_state' table which persists across
-- script reloads but resets on game restart.
--

if not kamband_state then
	kamband_state = {
		quests   = {},
		turn_msg = 0,
	}
end
