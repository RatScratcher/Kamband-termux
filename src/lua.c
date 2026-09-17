/*
 * 
 * This file defines bindings for the lua extension language.
 *
 * Note that ALL public interface between Angband and Lua is done
 * through this file. 
 *
 * First written for Angband 2.1 aka "Combustible".
 * Expanded for Kamband: event hooks, rich API bindings, script system.
 */

#include "angband.h"

#include "lua/include/lua.h"
#include "lua/include/lualib.h"


/*
 * The single Lua interpreter state for the entire game.
 */
static lua_State* __lua = NULL;


/*
 * ======================================================================
 * Helper: safely call a Lua global function with given stack as arguments.
 * Restores the stack on error or absent function.
 * ======================================================================
 */

static int top_mark(void) {
	return lua_gettop(__lua);
}

static void top_restore(int mark) {
	lua_settop(__lua, mark);
}

/* Report a Lua error from the stack to both plog and game messages */
static void report_lua_error(const char *context) {
	const char *err = lua_tostring(__lua, -1);
	plog_fmt("Lua error in %s: %s", context, err ? err : "unknown error");
	if (err) {
		char buf[256];
		snprintf(buf, sizeof(buf), "Lua error: %s", err);
		buf[sizeof(buf)-1] = '\0';
		msg_print(buf);
	}
	lua_pop(__lua, 1);
}

/*
 * Call a Lua global function by name with 0 args.
 * Returns silently if the function doesn't exist.
 */
static void call_lua_0(const char *name) {
	int top = top_mark();

	lua_getglobal(__lua, name);
	if (!lua_isfunction(__lua, -1)) {
		top_restore(top);
		return;
	}

	if (lua_call(__lua, 0, 0) != 0) {
		report_lua_error(name);
	}
	top_restore(top);
}

/*
 * Call a Lua global function by name with 1 number arg.
 */
static void call_lua_1n(const char *name, double n) {
	int top = top_mark();

	lua_getglobal(__lua, name);
	if (!lua_isfunction(__lua, -1)) {
		top_restore(top);
		return;
	}

	lua_pushnumber(__lua, n);
	if (lua_call(__lua, 1, 0) != 0) {
		report_lua_error(name);
	}
	top_restore(top);
}

/*
 * Call a Lua global function by name with 3 number args.
 */
static void call_lua_3n(const char *name, double a, double b, double c) {
	int top = top_mark();

	lua_getglobal(__lua, name);
	if (!lua_isfunction(__lua, -1)) {
		top_restore(top);
		return;
	}

	lua_pushnumber(__lua, a);
	lua_pushnumber(__lua, b);
	lua_pushnumber(__lua, c);
	if (lua_call(__lua, 3, 0) != 0) {
		report_lua_error(name);
	}
	top_restore(top);
}

/*
 * Call a Lua global function by name with 1 string arg.
 */
static void call_lua_1s(const char *name, const char *s) {
	int top = top_mark();

	lua_getglobal(__lua, name);
	if (!lua_isfunction(__lua, -1)) {
		top_restore(top);
		return;
	}

	lua_pushstring(__lua, s);
	if (lua_call(__lua, 1, 0) != 0) {
		report_lua_error(name);
	}
	top_restore(top);
}


/*
 * Load a single .lua file with error reporting.
 */
static void load_lua_file(const char *path) {
	if (lua_dofile(__lua, path) != 0) {
		const char *err = lua_tostring(__lua, -1);
		plog_fmt("Lua error loading %s: %s", path, 
			err ? err : "unknown error");
		lua_pop(__lua, 1);
	}
}


/*
 * ======================================================================
 * API Binding: angband.* function implementations
 * ======================================================================
 */

static int angband_depth(lua_State *L) {
	lua_pushnumber(L, p_ptr->depth);
	return 1;
}

static int angband_turn(lua_State *L) {
	lua_pushnumber(L, turn);
	return 1;
}

static int angband_player_hp(lua_State *L) {
	lua_pushnumber(L, p_ptr->chp);
	return 1;
}

static int angband_player_maxhp(lua_State *L) {
	lua_pushnumber(L, p_ptr->mhp);
	return 1;
}

static int angband_player_level(lua_State *L) {
	lua_pushnumber(L, p_ptr->lev);
	return 1;
}

static int angband_player_x(lua_State *L) {
	lua_pushnumber(L, p_ptr->px);
	return 1;
}

static int angband_player_y(lua_State *L) {
	lua_pushnumber(L, p_ptr->py);
	return 1;
}

static int angband_player_stat(lua_State *L) {
	int which = (int)lua_tonumber(L, 1);
	if (which >= 0 && which < 6) {
		lua_pushnumber(L, p_ptr->stat_cur[which]);
	} else {
		lua_pushnumber(L, 0);
	}
	return 1;
}

static int angband_player_stat_max(lua_State *L) {
	int which = (int)lua_tonumber(L, 1);
	if (which >= 0 && which < 6) {
		lua_pushnumber(L, p_ptr->stat_max[which]);
	} else {
		lua_pushnumber(L, 0);
	}
	return 1;
}

static int angband_player_is_blind(lua_State *L) {
	lua_pushnumber(L, p_ptr->blind ? 1 : 0);
	return 1;
}

static int angband_msg(lua_State *L) {
	const char *text = lua_tostring(L, 1);
	if (text) msg_print(text);
	return 0;
}

static int angband_msg_bonus(lua_State *L) {
	const char *text = lua_tostring(L, 1);
	if (text) mprint(MSG_BONUS, text);
	return 0;
}

static int angband_msg_format(lua_State *L) {
	const char *text = lua_tostring(L, 1);
	if (text) {
		char buf[256];
		/* Use the text directly as format if it's the only arg */
		strncpy(buf, text, sizeof(buf)-1);
		buf[sizeof(buf)-1] = '\0';
		msg_print(buf);
	}
	return 0;
}

static int angband_sound(lua_State *L) {
	int val = (int)lua_tonumber(L, 1);
	sound(val);
	return 0;
}

static int angband_map_floor_bold(lua_State *L) {
	int y = (int)lua_tonumber(L, 1);
	int x = (int)lua_tonumber(L, 2);
	if (in_bounds(y, x)) {
		lua_pushnumber(L, cave_floor_bold(y, x) ? 1 : 0);
	} else {
		lua_pushnumber(L, 0);
	}
	return 1;
}

static int angband_map_m_idx(lua_State *L) {
	int y = (int)lua_tonumber(L, 1);
	int x = (int)lua_tonumber(L, 2);
	if (in_bounds(y, x)) {
		lua_pushnumber(L, cave_m_idx[y][x]);
	} else {
		lua_pushnumber(L, 0);
	}
	return 1;
}

static int angband_map_dist(lua_State *L) {
	int y1 = (int)lua_tonumber(L, 1);
	int x1 = (int)lua_tonumber(L, 2);
	int y2 = (int)lua_tonumber(L, 3);
	int x2 = (int)lua_tonumber(L, 4);
	lua_pushnumber(L, distance(y1, x1, y2, x2));
	return 1;
}

static int angband_map_los(lua_State *L) {
	int y1 = (int)lua_tonumber(L, 1);
	int x1 = (int)lua_tonumber(L, 2);
	int y2 = (int)lua_tonumber(L, 3);
	int x2 = (int)lua_tonumber(L, 4);
	if (in_bounds(y1, x1) && in_bounds(y2, x2)) {
		lua_pushnumber(L, los(y1, x1, y2, x2) ? 1 : 0);
	} else {
		lua_pushnumber(L, 0);
	}
	return 1;
}

static int angband_r_info(lua_State *L) {
	/* Returns a table with monster race info fields */
	int r_idx = (int)lua_tonumber(L, 1);
	
	lua_newtable(L);
	
	if (r_idx < 0 || r_idx >= MAX_R_IDX) {
		return 1;  /* Return empty table */
	}
	
	monster_race *r_ptr = &r_info[r_idx];
	
	lua_pushstring(L, "name");
	lua_pushstring(L, r_name + r_ptr->name);
	lua_settable(L, -3);
	
	lua_pushstring(L, "hdice");
	lua_pushnumber(L, r_ptr->hdice);
	lua_settable(L, -3);
	
	lua_pushstring(L, "hside");
	lua_pushnumber(L, r_ptr->hside);
	lua_settable(L, -3);
	
	lua_pushstring(L, "speed");
	lua_pushnumber(L, r_ptr->speed);
	lua_settable(L, -3);
	
	lua_pushstring(L, "level");
	lua_pushnumber(L, r_ptr->level);
	lua_settable(L, -3);
	
	lua_pushstring(L, "rarity");
	lua_pushnumber(L, r_ptr->rarity);
	lua_settable(L, -3);
	
	lua_pushstring(L, "exp");
	lua_pushnumber(L, r_ptr->mexp);
	lua_settable(L, -3);
	
	lua_pushstring(L, "is_unique");
	lua_pushnumber(L, (r_ptr->flags1 & RF1_UNIQUE) ? 1 : 0);
	lua_settable(L, -3);
	
	lua_pushstring(L, "is_evil");
	lua_pushnumber(L, (r_ptr->flags3 & RF3_EVIL) ? 1 : 0);
	lua_settable(L, -3);
	
	lua_pushstring(L, "is_undead");
	lua_pushnumber(L, (r_ptr->flags3 & RF3_UNDEAD) ? 1 : 0);
	lua_settable(L, -3);
	
	return 1;
}

static int angband_r_count(lua_State *L) {
	lua_pushnumber(L, MAX_R_IDX);
	return 1;
}

static int angband_spawn_monster(lua_State *L) {
	int r_idx = (int)lua_tonumber(L, 1);
	int y = (int)lua_tonumber(L, 2);
	int x = (int)lua_tonumber(L, 3);
	bool ok;
	
	if (!in_bounds(y, x) || r_idx < 0 || r_idx >= MAX_R_IDX) {
		lua_pushnumber(L, 0);
		return 1;
	}
	
	if (!cave_floor_bold(y, x) || cave_m_idx[y][x] > 0) {
		lua_pushnumber(L, 0);
		return 1;
	}
	
	ok = place_monster_aux(y, x, r_idx, 0);
	lua_pushnumber(L, ok ? 1 : 0);
	return 1;
}

static int angband_spawn_item(lua_State *L) {
	int tval = (int)lua_tonumber(L, 1);
	int sval = (int)lua_tonumber(L, 2);
	int number = (int)lua_tonumber(L, 3);
	int y = (int)lua_tonumber(L, 4);
	int x = (int)lua_tonumber(L, 5);
	object_type *o_ptr;
	s16b k_idx;
	
	if (!in_bounds(y, x) || !cave_floor_bold(y, x)) {
		lua_pushnumber(L, 0);
		return 1;
	}
	
	if (number < 1) number = 1;
	
	k_idx = lookup_kind(tval, sval);
	if (!k_idx) {
		lua_pushnumber(L, 0);
		return 1;
	}
	
	o_ptr = new_object();
	object_prep(o_ptr, k_idx);
	o_ptr->number = number;
	apply_magic(o_ptr, p_ptr->depth, FALSE, FALSE, FALSE);
	drop_near(o_ptr, FALSE, y, x);
	
	lua_pushnumber(L, 1);
	return 1;
}

static int angband_randint(lua_State *L) {
	int max = (int)lua_tonumber(L, 1);
	lua_pushnumber(L, rand_int(max));
	return 1;
}

static int angband_rand_range(lua_State *L) {
	int low = (int)lua_tonumber(L, 1);
	int high = (int)lua_tonumber(L, 2);
	if (high <= low) {
		lua_pushnumber(L, low);
	} else {
		lua_pushnumber(L, low + rand_int(high - low));
	}
	return 1;
}


/*
 * ======================================================================
 * Event Dispatch Functions (called from game C code)
 * ======================================================================
 */

void lua_on_turn(void) {
	call_lua_0("on_turn");
}

void lua_on_level_load(void) {
	call_lua_1n("on_level_load", (double)p_ptr->depth);
}

void lua_on_monster_death(int r_idx, int y, int x) {
	call_lua_3n("on_monster_death", (double)r_idx, (double)y, (double)x);
}

void lua_on_player_damage(int amount, int r_idx) {
	call_lua_3n("on_player_damage", (double)amount, (double)r_idx, 0);
}

void lua_on_player_death(void) {
	call_lua_0("on_player_death");
}

void lua_on_level_gen(void) {
	call_lua_0("on_level_gen");
}

void lua_on_item_pickup(int tval, int sval) {
	call_lua_3n("on_item_pickup", (double)tval, (double)sval, 0);
}

void lua_on_item_drop(int tval, int sval) {
	call_lua_3n("on_item_drop", (double)tval, (double)sval, 0);
}

void lua_on_quest_complete(void) {
	call_lua_0("on_quest_complete");
}

void lua_on_dream_enter(void) {
	call_lua_0("on_dream_enter");
}

void lua_on_dream_slip(void) {
	call_lua_0("on_dream_slip");
}


/*
 * ======================================================================
 * API Registration: lua_anglibopen()
 * Build the "angband" global table with all API functions.
 * ======================================================================
 */

static void lua_anglibopen(lua_State* lua) {
	/* Create the angband table */
	lua_newtable(lua);
	
	/* --- Player info --- */
	lua_pushstring(lua, "depth");
	lua_pushcfunction(lua, angband_depth);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "turn");
	lua_pushcfunction(lua, angband_turn);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_hp");
	lua_pushcfunction(lua, angband_player_hp);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_maxhp");
	lua_pushcfunction(lua, angband_player_maxhp);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_level");
	lua_pushcfunction(lua, angband_player_level);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_x");
	lua_pushcfunction(lua, angband_player_x);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_y");
	lua_pushcfunction(lua, angband_player_y);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_stat");
	lua_pushcfunction(lua, angband_player_stat);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_stat_max");
	lua_pushcfunction(lua, angband_player_stat_max);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "player_is_blind");
	lua_pushcfunction(lua, angband_player_is_blind);
	lua_settable(lua, -3);
	
	/* --- Messaging --- */
	lua_pushstring(lua, "msg");
	lua_pushcfunction(lua, angband_msg);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "msg_bonus");
	lua_pushcfunction(lua, angband_msg_bonus);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "msg_format");
	lua_pushcfunction(lua, angband_msg_format);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "sound");
	lua_pushcfunction(lua, angband_sound);
	lua_settable(lua, -3);
	
	/* --- Map queries --- */
	lua_pushstring(lua, "map_floor_bold");
	lua_pushcfunction(lua, angband_map_floor_bold);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "map_m_idx");
	lua_pushcfunction(lua, angband_map_m_idx);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "map_dist");
	lua_pushcfunction(lua, angband_map_dist);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "map_los");
	lua_pushcfunction(lua, angband_map_los);
	lua_settable(lua, -3);
	
	/* --- Monster info --- */
	lua_pushstring(lua, "r_info");
	lua_pushcfunction(lua, angband_r_info);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "r_count");
	lua_pushcfunction(lua, angband_r_count);
	lua_settable(lua, -3);
	
	/* --- World manipulation --- */
	lua_pushstring(lua, "spawn_monster");
	lua_pushcfunction(lua, angband_spawn_monster);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "spawn_item");
	lua_pushcfunction(lua, angband_spawn_item);
	lua_settable(lua, -3);
	
	/* --- Random --- */
	lua_pushstring(lua, "randint");
	lua_pushcfunction(lua, angband_randint);
	lua_settable(lua, -3);
	
	lua_pushstring(lua, "rand_range");
	lua_pushcfunction(lua, angband_rand_range);
	lua_settable(lua, -3);
	
	/* Register the angband table as a global */
	lua_setglobal(lua, "angband");
}


/*
 * ======================================================================
 * Script Discovery and Loading
 * ======================================================================
 */

/*
 * Scan a directory for .lua files and load them alphabetically.
 * Uses a simple approach: tries numbered script filenames (script1.lua,
 * script2.lua, ...) plus a fixed init list.
 */
static void load_scripts(void) {
	char path[1024];
	cptr dir = ANGBAND_DIR_LUA;
	int i;
	
	/* If no directory set, skip */
	if (!dir || dir[0] == '\0') {
		return;
	}
	
	/* 1. Always try init.lua first */
	path_build(path, sizeof(path), dir, "init.lua");
	load_lua_file(path);
	
	/* 2. Try hooks.lua */
	path_build(path, sizeof(path), dir, "hooks.lua");
	load_lua_file(path);
	
	/* 3. Scan for scriptNN.lua files */
	for (i = 1; i <= 50; i++) {
		char fname[32];
		sprintf(fname, "script%d.lua", i);
		path_build(path, sizeof(path), dir, fname);
		
		/* Check if file exists by trying to open it */
		FILE *f = fopen(path, "r");
		if (f) {
			fclose(f);
			load_lua_file(path);
		}
	}
}


/*
 * ======================================================================
 * Public API: init_lua()
 * Called once at game startup from init2.c
 * ======================================================================
 */

errr init_lua(void) {
	/* Start the interpreter. Argument is stack size, 0 means default. */
	__lua = lua_open(0);

	/* Register the Lua base libraries. */
	lua_baselibopen(__lua);
	lua_strlibopen(__lua);
	lua_dblibopen(__lua);

	/* Register Angband-specific API */
	lua_anglibopen(__lua);

	/* Load game scripts */
	load_scripts();

	return 0;
}
