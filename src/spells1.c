/* File: spells1.c */

/*
 * Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke
 *
 * This software may be copied and distributed for educational, research,
 * and not for profit purposes provided that this copyright and statement
 * are included in all such copies.  Other copyrights may also apply.
 */

#include "angband.h"




/*
 * Helper function -- return a "nearby" race for polymorphing
 *
 * Note that this function is one of the more "dangerous" ones...
 */
s16b poly_r_idx(int r_idx)
{
	monster_race *r_ptr = &r_info[r_idx];

	int i, r, lev1, lev2;

	/* Hack -- Uniques never polymorph */
	if (r_ptr->flags1 & (RF1_UNIQUE))
		return (r_idx);

	/* Allowable range of "levels" for resulting monster */
	lev1 = r_ptr->level - ((randint(20) / randint(9)) + 1);
	lev2 = r_ptr->level + ((randint(20) / randint(9)) + 1);

	/* Pick a (possibly new) non-unique race */
	for (i = 0; i < 1000; i++)
	{
		/* Pick a new race, using a level calculation */
		r = get_mon_num((p_ptr->depth + r_ptr->level) / 2 + 5);

		/* Handle failure */
		if (!r)
			break;

		/* Obtain race */
		r_ptr = &r_info[r];

		/* Ignore unique monsters */
		if (r_ptr->flags1 & (RF1_UNIQUE))
			continue;

		/* Ignore monsters with incompatible levels */
		if ((r_ptr->level < lev1) || (r_ptr->level > lev2))
			continue;

		/* Use that index */
		r_idx = r;

		/* Done */
		break;
	}

	/* Result */
	return (r_idx);
}


/*
 * Teleport a monster, normally up to "dis" grids away.
 *
 * Attempt to move the monster at least "dis/2" grids away.
 *
 * But allow variation to prevent infinite loops.
 */
void teleport_away(int m_idx, int dis)
{
	int ny, nx, oy, ox, d, i, min, foo;

	bool look = TRUE;

	monster_type *m_ptr = &m_list[m_idx];


	/* Paranoia */
	if (!m_ptr->r_idx)
		return;

	/* Save the old location */
	oy = m_ptr->fy;
	ox = m_ptr->fx;

	/* Minimum distance */
	min = dis / 2;

	/* Look until done */
	foo = 0;

	while (look)
	{
		/* Verify max distance */
		if (dis > 200)
		{
			dis = 200;
			min = 100;
		}

		/* Try several locations */
		for (i = 0; i < 500; i++)
		{
		        /* Pick a (possibly illegal) location */
			while (1) {
				ny = rand_spread(oy, dis);
				nx = rand_spread(ox, dis);
				d = distance(oy, ox, ny, nx);

				if ((d >= min) && (d <= dis))
					break;
			}

			/* Ignore illegal locations */
			if (!in_bounds_fully(ny, nx))
				continue;

			/* Require "empty" floor space */
			if (!cave_empty_bold(ny, nx))
				continue;

			/* Avoid hazards */
			if (!is_safe_teleport_dest(ny, nx))
				continue;

			/* Hack -- no teleport onto glyph of warding */
			if (cave_feat[ny][nx] == FEAT_GLYPH)
				continue;

			/* No teleporting into vaults and such */
			/* if (cave_info[ny][nx] & (CAVE_ICKY)) continue; */

			/* This grid looks good */
			look = FALSE;

			/* Stop looking */
			break;
		}

		/* Increase the maximum distance */
		/* dis = dis * 2; */

		/* NOT! Fairly closed spaces are common, but being locked 
		 * inside a huge stone mountain is way exotic. 
		 * (c.f. First quest.) */
		dis = dis / 2;

		if (dis < 5) {
		  dis = 5;
		}

		/* Decrease the minimum distance */
		min = min / 2;

		foo++;

		/* It's not his day today. :( */
		if (foo >= 1000) {
		  return;
		}
	}

	/* Sound */
	sound(SOUND_TPOTHER);

	/* Swap the monsters */
	monster_swap(oy, ox, ny, nx);
}




/*
 * Teleport a monster to a specific grid.
 *
 */
void teleport_away_to(int m_idx, int y, int x)
{
	int ny = 0, nx = 0, oy, ox, i, iter;

	bool look = TRUE;

	monster_type *m_ptr = &m_list[m_idx];

	/* Paranoia */
	if (!m_ptr->r_idx)
		return;

	/* Save the old location */
	oy = m_ptr->fy;
	ox = m_ptr->fx;

	iter = 0;

	/* Look until done */
	while (look)
	{
		/* Prevent infinite loops. */
		if (iter > 4000)
			break;

		/* Try several locations */
		for (i = 0; i < 500; i++)
		{
			/* Pick a (possibly illegal) location */
			ny = rand_spread(y, (iter / 10) + 1);
			nx = rand_spread(x, (iter / 10) + 1);

			/* Ignore illegal locations */
			if (!in_bounds_fully(ny, nx))
				continue;

			/* Require "empty" floor space */
			if (!cave_empty_bold(ny, nx))
				continue;

			/* Avoid hazards */
			if (!is_safe_teleport_dest(ny, nx))
				continue;

			/* Hack -- no teleport onto glyph of warding */
			if (cave_feat[ny][nx] == FEAT_GLYPH)
				continue;

			/* No teleporting into vaults and such */
			/* if (cave_info[ny][nx] & (CAVE_ICKY)) continue; */

			/* This grid looks good */
			look = FALSE;

			/* Stop looking */
			break;
		}

		iter++;
	}

	/* Sound */
	sound(SOUND_TPOTHER);

	/* Swap the monsters */
	monster_swap(oy, ox, ny, nx);
}


/*
 * Teleport the player to a location up to "dis" grids away.
 *
 * If no such spaces are readily available, the distance may increase.
 * Try very hard to move the player at least a quarter that distance.
 */
void teleport_player(int dis)
{
	int py = p_ptr->py;
	int px = p_ptr->px;

	int d, i, min, y, x;

	bool look = TRUE;
	int attempts = 0;

	/* Initialize */
	y = py;
	x = px;

	/* Minimum distance */
	min = dis / 2;

	/* Look until done */
	while (look)
	{
		/* Verify max distance */
		if (dis > 200)
			dis = 200;

		/* Try several locations */
		for (i = 0; i < 500; i++)
		{
			/* Pick a (possibly illegal) location */
			while (1)
			{
				y = rand_spread(py, dis);
				x = rand_spread(px, dis);
				d = distance(py, px, y, x);
				if ((d >= min) && (d <= dis))
					break;
			}

			/* Ignore illegal locations */
			if (!in_bounds_fully(y, x))
				continue;

            /* Avoid sanctum walls explicitly */
            if (is_sanctum_wall(y, x)) continue;

			/* Require "naked" floor space */
			if (!cave_naked_bold(y, x))
				continue;

			/* Avoid hazards */
			if (!is_safe_teleport_dest(y, x))
				continue;

			/* No teleporting into vaults and such */
			if (p_ptr->inside_special == 0)
				if (cave_info[y][x] & (CAVE_ICKY))
					continue;

			/* This grid looks good */
			look = FALSE;

			/* Stop looking */
			break;
		}

		/* Increase the maximum distance */
		dis = dis * 2;

		/* Decrease the minimum distance */
		min = min / 2;

		attempts++;

		/* Fallback logic: radial search */
		if (attempts > 10)
		{
			int rad, check_y, check_x;
			for (rad = 1; rad < 200; rad++)
			{
				for (i = 0; i < 500; i++)
				{
					check_y = rand_spread(py, rad);
					check_x = rand_spread(px, rad);
					if (in_bounds_fully(check_y, check_x) &&
					    cave_empty_bold(check_y, check_x) &&
					    is_safe_teleport_dest(check_y, check_x) &&
					    !is_sanctum_wall(check_y, check_x))
					{
						y = check_y;
						x = check_x;
						look = FALSE;
						break;
					}
				}
				if (!look) break;
			}
		}
	}

	/* Sound */
	sound(SOUND_TELEPORT);

	/* Move player */
	monster_swap(py, px, y, x);

	/* Handle stuff XXX XXX XXX */
	handle_stuff();
}



/*
 * Teleport player to a grid near the given location
 *
 * This function is slightly obsessive about correctness.
 * This function allows teleporting into vaults (!)
 */
void teleport_player_to(int ny, int nx)
{
	int py = p_ptr->py;
	int px = p_ptr->px;

	int y, x;

	int dis = 0, ctr = 0;

	/* Initialize */
	y = py;
	x = px;

	/* Find a usable location */
	while (1)
	{
		/* Pick a nearby legal location */
		while (1)
		{
			y = rand_spread(ny, dis);
			x = rand_spread(nx, dis);
			if (in_bounds_fully(y, x))
				break;
		}

		/* Accept an empty floor grid. */

		if ((cave_empty_bold(y, x) &&
		     is_safe_teleport_dest(y, x) &&
		     !is_sanctum_wall(y, x)) ||
		    (cave_feat[y][x] >= FEAT_QUEST_ENTER && cave_feat[y][x] <= FEAT_QUEST_EXIT))
			break;

		/* Occasionally advance the distance */
		if (++ctr > (4 * dis * dis + 4 * dis + 1))
		{
			ctr = 0;
			dis++;
		}
	}

	/* Sound */
	sound(SOUND_TELEPORT);

	/* Move player */
    if (is_sanctum_wall(y, x)) {
        msg_print("The sanctum repels your teleportation!");
        return;
    }
	monster_swap(py, px, y, x);

	/* Handle stuff XXX XXX XXX */
	handle_stuff();

	check_store_entering(y, x);
}


/*
 * Teleport player, using a distance and a direction as a rough guide.
 *
 * This function is not at all obsessive about correctness.
 * This function allows teleporting into vaults (!)
 */
void teleport_player_directed(int rad, int dir)
{
	int py = p_ptr->py;
	int px = p_ptr->px;
	int y = py;
	int x = px;
	int yfoo = ddy[dir];
	int xfoo = ddx[dir];
	int min = rad / 4;
	int dis = rad;
	int i, d;
	bool look = TRUE;
	bool y_major = FALSE;
	bool x_major = FALSE;
	int y_neg = 1;
	int x_neg = 1;

	if (xfoo == 0 && yfoo == 0)
	{
		teleport_player(rad);
		return;
	}
	if (yfoo == 0)
	{
		x_major = TRUE;
	}
	if (xfoo == 0)
	{
		y_major = TRUE;
	}
	if (yfoo < 0)
	{
		y_neg = -1;
	}
	if (xfoo < 0)
	{
		x_neg = -1;
	}

	/* Look until done */
	while (look)
	{
		/* Verify max distance */
		if (dis > 200)
		{
			teleport_player(rad);
			return;
		}

		/* Try several locations */
		for (i = 0; i < 500; i++)
		{
			/* Pick a (possibly illegal) location */
			while (1)
			{
				if (y_major)
				{
					y = rand_spread(py + y_neg * dis / 2, dis / 2);
				}
				else
				{
					y = rand_spread(py, dis / 3);
				}

				if (x_major)
				{
					x = rand_spread(px + x_neg * dis / 2, dis / 2);
				}
				else
				{
					x = rand_spread(px, dis / 3);
				}

				d = distance(py, px, y, x);
				if ((d >= min) && (d <= dis))
					break;
			}

			/* Ignore illegal locations */
			if (!in_bounds_fully(y, x))
				continue;

			/* Require "naked" floor space */
			if (!cave_empty_bold(y, x))
				continue;

			/* Avoid hazards */
			if (!is_safe_teleport_dest(y, x))
				continue;

			/* This grid looks good */
			look = FALSE;

			/* Stop looking */
			break;
		}

		/* Increase the maximum distance */
		dis = dis * 2;

		/* Decrease the minimum distance */
		min = min / 2;
	}

	/* Sound */
	sound(SOUND_TELEPORT);

	/* Move player */
	monster_swap(py, px, y, x);

	/* Handle stuff XXX XXX XXX */
	handle_stuff();

	check_store_entering(y, x);
}



/*
 * Teleport the player one level up or down (random when legal)
 */
void teleport_player_level(void)
{
	if (p_ptr->inside_special == SPECIAL_ARENA || 
	    p_ptr->inside_special == SPECIAL_MAGIC_ARENA ||
	    p_ptr->inside_special == SPECIAL_STORE)
	{ /* arena or quest -KMW- */
		msg_print("There is no effect.");

    } else if (p_ptr->inside_special == SPECIAL_DREAM) {
        msg_print("The dream holds you fast!");
        return;

	} else if (p_ptr->inside_special == SPECIAL_WILD) {
	  
	  msg_print("You sink through the ground.");

	  p_ptr->wilderness_depth = p_ptr->depth;

	  p_ptr->inside_special = FALSE;
	  p_ptr->depth++;
	  p_ptr->leaving = TRUE;

	} else if (!p_ptr->depth) {

	  msg_print("You sink through the floor.");

	  /* New depth */
	  p_ptr->depth++;

	  /* Leaving */
	  p_ptr->leaving = TRUE;

	} else if (p_ptr->inside_special == SPECIAL_QUEST ||
		   (p_ptr->depth >= MAX_DEPTH - 1)) {

	  msg_print("You rise up through the ceiling.");

	  p_ptr->inside_special = FALSE;
	  p_ptr->depth--;
	  p_ptr->leaving = TRUE;

	} else if (rand_int(100) < 50) {
	  msg_print("You rise up through the ceiling.");

	  /* New depth */
	  p_ptr->depth--;

	  /* Leaving */
	  p_ptr->leaving = TRUE;
	} else {
	  msg_print("You sink through the floor.");

	  /* New depth */
	  p_ptr->depth++;

	  /* Leaving */
	  p_ptr->leaving = TRUE;
	}

	/* Sound */
	sound(SOUND_TPLEVEL);
}






/*
 * Table-driven spell color lookup.
 * Maps each GF_* type to a static color index; entries 43+ call rand_range().
 * NOTE: entries >= GF_MIND_BLAST MUST preserve order for RNG stability.
 */
#define X(g,v) { g, v }
static const struct { int type; byte col; } spell_color_table[] = {
	X(GF_ACID,          TERM_SLATE),
	X(GF_WATER,         TERM_SLATE),
	X(GF_ELEC,          TERM_BLUE),
	X(GF_FIRE,          TERM_RED),
	X(GF_POIS,          TERM_GREEN),
	X(GF_HOLY_ORB,      TERM_L_DARK),
	X(GF_MANA,          TERM_L_DARK),
	X(GF_NETHER,        TERM_L_GREEN),
	X(GF_IDENT,         TERM_L_GREEN),
	X(GF_HEAVY_IDENT,   TERM_L_GREEN),
	X(GF_SUPER_IDENT,   TERM_L_GREEN),
	X(GF_NEXUS,         TERM_L_RED),
	X(GF_CONFUSION,     TERM_L_UMBER),
	X(GF_SOUND,         TERM_YELLOW),
	X(GF_NOTHING,       TERM_YELLOW),
	X(GF_SHARD,         TERM_UMBER),
	X(GF_FORCE,         TERM_UMBER),
	X(GF_INERTIA,       TERM_L_WHITE),
	X(GF_GRAVITY,       TERM_L_WHITE),
	X(GF_TIME,          TERM_L_BLUE),
	X(GF_ENCHANT_TO_HIT, TERM_L_BLUE),
	X(GF_ENCHANT_TO_DAM, TERM_L_BLUE),
	X(GF_ENCHANT_AC,    TERM_L_BLUE),
	X(GF_BRAND_AMMO,    TERM_L_BLUE),
	X(GF_BRAND_WEAPON,  TERM_L_BLUE),
	X(GF_RECHARGE,      TERM_L_BLUE),
	X(GF_BLESS,         TERM_L_BLUE),
	X(GF_DARK_WEAK,     TERM_L_DARK),
	X(GF_DARK,          TERM_L_DARK),
	X(GF_GENOCIDE,      TERM_L_DARK),
	X(GF_MASS_GENOCIDE, TERM_L_DARK),
	X(GF_PLASMA,        TERM_RED),
	X(GF_METEOR,        TERM_RED),
	X(GF_ICE,           TERM_WHITE),
	X(GF_COLD,          TERM_WHITE),
	X(GF_ARROW,         TERM_WHITE),
	X(GF_EARTHQUAKE,    TERM_ORANGE),
	X(GF_WORD_OF_DESTRUCTION, TERM_ORANGE),
	X(GF_LITE_WEAK,     TERM_ORANGE),
	X(GF_LITE,          TERM_ORANGE),
	X(GF_CHAOS_DESTRUCTION, TERM_VIOLET),
	X(GF_MISSILE,       TERM_VIOLET),
	X(GF_CHAOS,         TERM_VIOLET),
	X(GF_DISENCHANT,    TERM_VIOLET),
	/* entries 43+ = rand_range(TERM_DARK, TERM_L_UMBER) */
	X(GF_MIND_BLAST,    0),
	X(GF_BRAIN_SMASH,   0),
	X(GF_QUAKE,         0),
	X(GF_ALTER,         0),
	X(GF_RANDOM,        0),
};
#undef X
#define SPELL_COLOR_COUNT (sizeof(spell_color_table)/sizeof(spell_color_table[0]))

static byte spell_color(int type)
{
	int i;
	for (i = 0; i < (int)SPELL_COLOR_COUNT; i++)
	{
		if (spell_color_table[i].type == type)
		{
			if (spell_color_table[i].col == 0)
				return rand_range(TERM_DARK, TERM_L_UMBER);
			return spell_color_table[i].col;
		}
	}
	return (TERM_WHITE);
}



/*
 * Acid has hit the player, attempt to affect some armor.
 */
static int damage_armor(int dam, bool acid)
{
	object_type *o_ptr = NULL;

	u32b f1, f2, f3;

	/* Pick a (possibly empty) inventory slot */
	switch (randint(6))
	{
		case 1:
			o_ptr = equipment[EQUIP_BODY];
			break;
		case 2:
			o_ptr = equipment[EQUIP_ARM];
			break;
		case 3:
			o_ptr = equipment[EQUIP_OUTER];
			break;
		case 4:
			o_ptr = equipment[EQUIP_HANDS];
			break;
		case 5:
			o_ptr = equipment[EQUIP_HEAD];
			break;
		case 6:
			o_ptr = equipment[EQUIP_FEET];
			break;
	}

	/* Nothing to damage */
	if (!o_ptr || !o_ptr->k_idx)
		return (FALSE);

	/* Extract the flags */
	object_flags(o_ptr, &f1, &f2, &f3);

	/* Object resists */
	if (acid && !hates_acid(o_ptr))
	{
		return (TRUE);
	}

	/* Hurt the item. */
	object_take_hit(o_ptr, dam, "broke");

	/* Item was damaged */
	return (TRUE);
}




/*
 * Decreases players hit points and sets death flag if necessary
 *
 * Invulnerability needs to be changed into a "shield" XXX XXX XXX
 *
 * Hack -- this function allows the user to save (or quit) the game
 * when he dies, since the "You die." message is shown before setting
 * the player to "dead".  XXX XXX XXX
 */
void take_hit(int dam, cptr kb_str)
{
	int old_chp = p_ptr->chp;

	int warning = (p_ptr->mhp * op_ptr->hitpoint_warn / 10);


	/* Paranoia */
	if (p_ptr->is_dead)
		return;


	/* Disturb */
	disturb(1, 0);

	/* Lua event: player damaged */
	lua_on_player_damage(dam, 0);

	/* Mega-Hack -- Apply "invulnerability" */
	if (p_ptr->invuln && (dam < 9000))
		return;

	/* Hurt the player */
	p_ptr->chp -= dam;

	/* Hurt the player's armor. */
	if (dam >= 3)
	{
		damage_armor(dam / 3, FALSE);
	}

	/* Display the hitpoints */
	p_ptr->redraw |= (PR_HP);

	/* Window stuff */
	p_ptr->window |= (PW_SPELL | PW_PLAYER);

	/* Dead player */
	if (p_ptr->chp < 0)
	{
		/* Sound */
		sound(SOUND_DEATH);

		/* Hack -- Note death */
		mprint(MSG_DEADLY, "You die.");
		msg_print(NULL);

		/* Note cause of death */
		strcpy(p_ptr->died_from, kb_str);

		/* No longer a winner */
		p_ptr->total_winner = FALSE;

		/* Note death */
		p_ptr->is_dead = TRUE;

		/* Lua event: player died */
		lua_on_player_death();

		/* Leaving */
		p_ptr->leaving = TRUE;

		/* Dead */
		return;
	}
	/* Hitpoint warning */
	if (p_ptr->chp < warning)
	{
		/* Hack -- bell on first notice */
		if (alert_hitpoint && (old_chp > warning))
			bell();

		/* Message */
		mprint(MSG_URGENT, "*** LOW HITPOINT WARNING! ***");
		msg_print(NULL);
	}
}


/* Decrease player's sanity. This is a copy of the function above. */

void take_sanity_hit(int dam, cptr killer)
{
	int old_csane = p_ptr->csane;
	int warning = (p_ptr->msane * op_ptr->hitpoint_warn / 10);

	if (p_ptr->is_dead)
		return;

	disturb(1, 0);

	p_ptr->csane -= dam;

	p_ptr->redraw |= PR_SANITY;
	p_ptr->window |= (PW_SPELL | PW_PLAYER);

	if (p_ptr->csane < 0)
	{
		sound(SOUND_DEATH);

		/* Note Death */
		mprint(MSG_DEADLY, "You turn into an unthinking vegetable.");
		msg_print(NULL);

		strcpy(p_ptr->died_from, killer);

		p_ptr->total_winner = FALSE;
		p_ptr->is_dead = TRUE;
		p_ptr->leaving = TRUE;

		return;
	}
	if (p_ptr->csane < warning)
	{
		if (alert_hitpoint && (old_csane > warning))
			bell();

		mprint(MSG_URGENT, "*** LOW SANITY WARNING! ***");
		msg_print(NULL);
	}
}

/*
 * Does a given class of objects (usually) hate acid?
 * Note that acid can either melt or corrode something.
 */
bool hates_acid(object_type * o_ptr)
{
	/* Analyze the type */
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_PAPER:
		case STUFF_EARTH:
		case STUFF_CLOTH:
		case STUFF_LEATHER:
		case STUFF_FLESH:
		case STUFF_IRON:
		case STUFF_AMBER:
		case STUFF_SULFUR:
			return TRUE;
	}

	return FALSE;
}


/*
 * Does a given object (usually) hate electricity?
 */
bool hates_elec(object_type * o_ptr)
{
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_FLESH:
		case STUFF_CRYSTAL:
		case STUFF_AMBER:
		case STUFF_SULFUR:
		case STUFF_WOOD:
		{
			return (TRUE);
		}
	}

	return (FALSE);
}


/*
 * Does a given object (usually) hate fire?
 */
bool hates_fire(object_type * o_ptr)
{
	/* Analyze the type */
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_PAPER:
		case STUFF_CLOTH:
		case STUFF_LEATHER:
		case STUFF_FLESH:
		case STUFF_WOOD:
		case STUFF_AMBER:
		case STUFF_SULFUR:
			return TRUE;
	}

	return (FALSE);
}


/*
 * Does a given object (usually) hate cold?
 */
bool hates_cold(object_type * o_ptr)
{
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_LEATHER:
		case STUFF_FLESH:
			return (TRUE);
	}

	return (FALSE);
}

/*
 * Does the object hate plasma?
 */
bool hates_plasma(object_type * o_ptr)
{
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_PAPER:
		case STUFF_EARTH:
		case STUFF_CLOTH:
		case STUFF_LEATHER:
		case STUFF_FLESH:
		case STUFF_WOOD:
		case STUFF_GLASS:
		case STUFF_IRON:
		case STUFF_FLINT:
		case STUFF_GRAPHITE:
		case STUFF_EBONY:
		case STUFF_AMBER:
		case STUFF_SULFUR:
		case STUFF_COPPER:
		case STUFF_SILVER:
		case STUFF_GOLD:

			return TRUE;
	}

	return FALSE;
}

/*
 * Does the object hate meteorites?
 */
bool hates_meteor(object_type * o_ptr)
{
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_PAPER:
		case STUFF_EARTH:
		case STUFF_CLOTH:
		case STUFF_LEATHER:
		case STUFF_FLESH:
		case STUFF_WOOD:
		case STUFF_GLASS:
		case STUFF_GRAPHITE:
		case STUFF_EBONY:
		case STUFF_AMBER:
		case STUFF_SULFUR:
		case STUFF_COPPER:

			return TRUE;
	}

	return FALSE;
}

/*
 * Does the object hate shards?
 */
bool hates_shards(object_type * o_ptr)
{
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_PAPER:
		case STUFF_EARTH:
		case STUFF_CLOTH:
		case STUFF_LEATHER:
		case STUFF_FLESH:
		case STUFF_WOOD:
		case STUFF_GLASS:
		case STUFF_GRAPHITE:
		case STUFF_AMBER:
		case STUFF_SULFUR:

			return TRUE;
	}

	return FALSE;
}

/*
 * Does the object hate sound?
 */
bool hates_sound(object_type * o_ptr)
{
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_EARTH:
		case STUFF_GLASS:
		case STUFF_CRYSTAL:
		case STUFF_GRAPHITE:
		case STUFF_AMBER:
		case STUFF_SULFUR:
		case STUFF_RUBY:
		case STUFF_SAPPHIRE:
		case STUFF_EMERALD:
		case STUFF_OPAL:
		case STUFF_GARNET:
		case STUFF_QUARTZ:

			return TRUE;
	}

	return FALSE;
}

/*
 * Does the object hate impact? (i.e. does it rip or shatter?)
 */
bool hates_impact(object_type * o_ptr)
{
	switch (o_ptr->stuff)
	{
		case STUFF_ETHER:
		case STUFF_PAPER:
		case STUFF_EARTH:
		case STUFF_WOOD:
		case STUFF_GLASS:
		case STUFF_CRYSTAL:
		case STUFF_SULFUR:
		case STUFF_AMBER:

			return TRUE;
	}

	return FALSE;
}


/*
 * This seems like a pretty standard "typedef"
 */
typedef bool(*inven_func) (object_type *);

/*
 * Loops through the whole inventory, and damages those items that
 * match the given funciton.
 */
void inven_damage(inven_func typ, int dam, cptr verb)
{
	object_type *o_ptr = inventory;
	object_type *o_nxt;

	/* Scan through the slots. */
	while (o_ptr != NULL)
	{

		/* Pre-load next object. */
		o_nxt = o_ptr->next;

		/* Skip non-objects */
		if (!o_ptr->k_idx)
		{
			o_ptr = o_nxt;
			continue;
		}

		/* Give this item slot a shot at death */
		if ((*typ) (o_ptr))
		{

			if (protect_equipment)
			{
				bool skip = FALSE;
				int i;

				for (i = 0; i < EQUIP_MAX; i++)
				{
					if (equipment[i] == o_ptr)
						skip = TRUE;
				}

				if (skip)
				{
					o_ptr = o_nxt;
					continue;
				}
			}

			/* Damage it. */
			object_take_hit(o_ptr, dam, verb);

		}

		o_ptr = o_nxt;
	}
}



/*
 * Hurt the player with Acid
 */
void acid_dam(int dam, cptr kb_str)
{
	/* Total Immunity */
	if (p_ptr->immune_acid || (dam <= 0))
		return;

	/* Resist the damage */
	if (p_ptr->resist_acid)
		dam = (dam + 2) / 3;
	if (p_ptr->oppose_acid)
		dam = (dam + 2) / 3;

	/* If any armor gets hit, defend the player */
	if (damage_armor(dam / 2 + 1, TRUE))
		dam = (dam + 1) / 2;

	/* Take damage */
	take_hit(dam, kb_str);

	/* Inventory damage */
	inven_damage(hates_acid, dam, "melted");
}


/*
 * Hurt the player with electricity
 */
void elec_dam(int dam, cptr kb_str)
{
	/* Total immunity */
	if (p_ptr->immune_elec || (dam <= 0))
		return;

	/* Resist the damage */
	if (p_ptr->oppose_elec)
		dam = (dam + 2) / 3;
	if (p_ptr->resist_elec)
		dam = (dam + 2) / 3;

	/* Take damage */
	take_hit(dam, kb_str);

	/* Inventory damage */
	inven_damage(hates_elec, dam, NULL);
}




/*
 * Hurt the player with Fire
 */
void fire_dam(int dam, cptr kb_str)
{
	/* Totally immune */
	if (p_ptr->immune_fire || (dam <= 0))
		return;

	/* Resist the damage */
	if (p_ptr->resist_fire)
		dam = (dam + 2) / 3;
	if (p_ptr->oppose_fire)
		dam = (dam + 2) / 3;

	/* Take damage */
	take_hit(dam, kb_str);

	/* Inventory damage */
	inven_damage(hates_fire, dam, "burned");
}


/*
 * Hurt the player with Cold
 */
void cold_dam(int dam, cptr kb_str)
{
	/* Total immunity */
	if (p_ptr->immune_cold || (dam <= 0))
		return;

	/* Resist the damage */
	if (p_ptr->resist_cold)
		dam = (dam + 2) / 3;
	if (p_ptr->oppose_cold)
		dam = (dam + 2) / 3;

	/* Take damage */
	take_hit(dam, kb_str);

	/* Inventory damage */
	inven_damage(hates_cold, dam, NULL);
}





/*
 * Increase a stat by one randomized level
 *
 * Most code will "restore" a stat before calling this function,
 * in particular, stat potions will always restore the stat and
 * then increase the fully restored value.
 */
bool inc_stat(int stat)
{
	int value, gain;

	/* Then augment the current/max stat */
	value = p_ptr->stat_cur[stat];

	/* Cannot go above 18/100 */
	if (value < 18 + 100)
	{
		/* Gain one (sometimes two) points */
		if (value < 18)
		{
			gain = ((rand_int(100) < 75) ? 1 : 2);
			value += gain;
		}
		/* Gain 1/6 to 1/3 of distance to 18/100 */
		else if (value < 18 + 98)
		{
			/* Approximate gain value */
			gain = (((18 + 100) - value) / 2 + 3) / 2;

			/* Paranoia */
			if (gain < 1)
				gain = 1;

			/* Apply the bonus */
			value += randint(gain) + gain / 2;

			/* Maximal value */
			if (value > 18 + 99)
				value = 18 + 99;
		}
		/* Gain one point at a time */
		else
		{
			value++;
		}

		/* Save the new value */
		p_ptr->stat_cur[stat] = value;

		/* Bring up the maximum too */
		if (value > p_ptr->stat_max[stat])
		{
			p_ptr->stat_max[stat] = value;
		}
		/* Recalculate bonuses */
		p_ptr->update |= (PU_BONUS);

		/* Success */
		return (TRUE);
	}
	/* Nothing to gain */
	return (FALSE);
}



/*
 * Decreases a stat by an amount indended to vary from 0 to 100 percent.
 *
 * Note that "permanent" means that the *given* amount is permanent,
 * not that the new value becomes permanent.  This may not work exactly
 * as expected, due to "weirdness" in the algorithm, but in general,
 * if your stat is already drained, the "max" value will not drop all
 * the way down to the "cur" value.
 */
bool dec_stat(int stat, int amount, int permanent)
{
	int cur, max, loss, same, res = FALSE;


	/* Acquire current value */
	cur = p_ptr->stat_cur[stat];
	max = p_ptr->stat_max[stat];

	/* Note when the values are identical */
	same = (cur == max);

	/* Damage "current" value */
	if (cur > 3)
	{
		/* Handle "low" values */
		if (cur <= 18)
		{
			if (amount > 90)
				cur--;
			if (amount > 50)
				cur--;
			if (amount > 20)
				cur--;
			cur--;
		}
		/* Handle "high" values */
		else
		{
			/* Hack -- Decrement by a random amount between one-quarter */
			/* and one-half of the stat bonus times the percentage, with a */
			/* minimum damage of half the percentage. -CWS */
			loss = (((cur - 18) / 2 + 1) / 2 + 1);

			/* Paranoia */
			if (loss < 1)
				loss = 1;

			/* Randomize the loss */
			loss = ((randint(loss) + loss) * amount) / 100;

			/* Maximal loss */
			if (loss < amount / 2)
				loss = amount / 2;

			/* Lose some points */
			cur = cur - loss;

			/* Hack -- Only reduce stat to 17 sometimes */
			if (cur < 18)
				cur = (amount <= 20) ? 18 : 17;
		}

		/* Prevent illegal values */
		if (cur < 3)
			cur = 3;

		/* Something happened */
		if (cur != p_ptr->stat_cur[stat])
			res = TRUE;
	}
	/* Damage "max" value */
	if (permanent && (max > 3))
	{
		/* Handle "low" values */
		if (max <= 18)
		{
			if (amount > 90)
				max--;
			if (amount > 50)
				max--;
			if (amount > 20)
				max--;
			max--;
		}
		/* Handle "high" values */
		else
		{
			/* Hack -- Decrement by a random amount between one-quarter */
			/* and one-half of the stat bonus times the percentage, with a */
			/* minimum damage of half the percentage. -CWS */
			loss = (((max - 18) / 2 + 1) / 2 + 1);
			loss = ((randint(loss) + loss) * amount) / 100;
			if (loss < amount / 2)
				loss = amount / 2;

			/* Lose some points */
			max = max - loss;

			/* Hack -- Only reduce stat to 17 sometimes */
			if (max < 18)
				max = (amount <= 20) ? 18 : 17;
		}

		/* Hack -- keep it clean */
		if (same || (max < cur))
			max = cur;

		/* Something happened */
		if (max != p_ptr->stat_max[stat])
			res = TRUE;
	}
	/* Apply changes */
	if (res)
	{
		/* Actually set the stat to its new value. */
		p_ptr->stat_cur[stat] = cur;
		p_ptr->stat_max[stat] = max;

		/* Recalculate bonuses */
		p_ptr->update |= (PU_BONUS);
	}
	/* Done */
	return (res);
}


/*
 * Restore a stat.  Return TRUE only if this actually makes a difference.
 */
bool res_stat(int stat)
{
	/* Restore if needed */
	if (p_ptr->stat_cur[stat] != p_ptr->stat_max[stat])
	{
		/* Restore */
		p_ptr->stat_cur[stat] = p_ptr->stat_max[stat];

		/* Recalculate bonuses */
		p_ptr->update |= (PU_BONUS);

		/* Success */
		return (TRUE);
	}
	/* Nothing to restore */
	return (FALSE);
}


/*
 * Disenchant some item.
 */

static bool disen_item(object_type * o_ptr, int t)
{
	char o_name[80];


	/* No item, nothing happens */
	if (!o_ptr || !o_ptr->k_idx)
		return (FALSE);

	/* Nothing to disenchant */
	if ((o_ptr->to_h <= 0) && (o_ptr->to_d <= 0) && (o_ptr->to_a <= 0))
	{
		/* Nothing to notice */
		return (FALSE);
	}

	/* Describe the object */
	object_desc(o_name, o_ptr, FALSE, 0);


	/* Artifacts have 60% chance to resist */
	if (artifact_p(o_ptr) && (rand_int(100) < 60))
	{
		/* Message */
		if (o_ptr->stack == STACK_INVEN)
			msg_format("Your %s resist%s disenchantment!", o_name,
				((o_ptr->number != 1) ? "" : "s"));

		/* Notice */
		return (TRUE);
	}

	/* Disenchant tohit */
	if (o_ptr->to_h > 0)
		o_ptr->to_h--;
	if ((o_ptr->to_h > 5) && (rand_int(100) < 20))
		o_ptr->to_h--;

	/* Disenchant todam */
	if (o_ptr->to_d > 0)
		o_ptr->to_d--;
	if ((o_ptr->to_d > 5) && (rand_int(100) < 20))
		o_ptr->to_d--;

	/* Disenchant toac */
	if (o_ptr->to_a > 0)
		o_ptr->to_a--;
	if ((o_ptr->to_a > 5) && (rand_int(100) < 20))
		o_ptr->to_a--;

	/* Message */
	if (o_ptr->stack == STACK_INVEN)
	{
		if (t)
		{
			mformat(MSG_WARNING, "Your %s %s disenchanted!", o_name,
				((o_ptr->number != 1) ? "were" : "was"));
		}
		else
		{
			mformat(MSG_WARNING, "Your %s %s disenchanted!", o_name,
				((o_ptr->number != 1) ? "were" : "was"));
		}
	}

	/* Recalculate bonuses */
	p_ptr->update |= (PU_BONUS);

	/* Window stuff */
	p_ptr->window |= (PW_EQUIP | PW_SPELL | PW_PLAYER);

	/* Notice */
	return (TRUE);
}

/*
 * Apply disenchantment to the player's stuff
 *
 * XXX XXX XXX This function is also called from the "melee" code
 *
 * The "mode" is currently unused.
 *
 * Return "TRUE" if the player notices anything
 */
bool apply_disenchant(int mode)
{
	int t = 0;

	object_type *o_ptr;


	/* Unused */
	(void)mode;


	/* Pick a random slot */
	switch (randint(8))
	{
		case 1:
			t = EQUIP_WIELD;
			break;
		case 2:
			t = EQUIP_BOW;
			break;
		case 3:
			t = EQUIP_BODY;
			break;
		case 4:
			t = EQUIP_OUTER;
			break;
		case 5:
			t = EQUIP_ARM;
			break;
		case 6:
			t = EQUIP_HEAD;
			break;
		case 7:
			t = EQUIP_HANDS;
			break;
		case 8:
			t = EQUIP_FEET;
			break;
	}

	/* Get the item */
	o_ptr = equipment[t];

	return disen_item(o_ptr, t);
}


/*
 * Apply Nexus
 */
static void apply_nexus(monster_type * m_ptr)
{
	int max1, cur1, max2, cur2, ii, jj;

	switch (randint(7))
	{
		case 1:
		case 2:
		case 3:
		{
			teleport_player(200);
			break;
		}

		case 4:
		case 5:
		{
			teleport_player_to(m_ptr->fy, m_ptr->fx);
			break;
		}

		case 6:
		{
			if (rand_int(100) < p_ptr->skill_sav)
			{
				msg_print("You resist the effects!");
				break;
			}
			/* Teleport Level */
			teleport_player_level();
			break;
		}

		case 8:
		{
			if (rand_int(100) < p_ptr->skill_sav)
			{
				msg_print("You resist the effects!");
				break;
			}
			mprint(MSG_WARNING, "Your body starts to scramble...");

			/* Pick a pair of stats */
			ii = rand_int(6);
			for (jj = ii; jj == ii; jj = rand_int(6)) /* loop */
				;

			max1 = p_ptr->stat_max[ii];
			cur1 = p_ptr->stat_cur[ii];
			max2 = p_ptr->stat_max[jj];
			cur2 = p_ptr->stat_cur[jj];

			p_ptr->stat_max[ii] = max2;
			p_ptr->stat_cur[ii] = cur2;
			p_ptr->stat_max[jj] = max1;
			p_ptr->stat_cur[jj] = cur1;

			p_ptr->update |= (PU_BONUS);

			break;
		}
	}
}


/*
 * Split the damage between physical/mental and apply it.
 * Changed to pure physical damage — sanity is only damaged by
 * explicit mental attack effects (GF_BRAIN_SMASH, GF_MIND_BLAST,
 * GF_CAUSE_INSANITY, RBE_INSANITY), not by weird damage types
 * like nether/chaos/nexus/time/quake.
 */

static void apply_weird_damage(int dam, cptr killer)
{
	take_hit(dam, killer);
}


/*
 * Twiddle the terrain up/down one level.
 */
static void twiddle_terrain(int y, int x)
{
	int rn = randint(100);
	byte feat = cave_feat[y][x];

	/* Destroy "valid" grids */
	if (!cave_valid_bold(y, x) || !cave_naked_bold(y, x))
		return;

	/* Lose room and vault */
	cave_info[y][x] &= ~(CAVE_ROOM | CAVE_ICKY);

	/* Lose light and knowledge */
	cave_info[y][x] &= ~(CAVE_MARK | CAVE_GLOW);


	if (feat == FEAT_RUBBLE || (feat >= FEAT_DOOR_HEAD &&
			feat <= FEAT_DOOR_TAIL))
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_FLOOR);
		else
			cave_set_feat(y, x, FEAT_WALL_SOLID);


	}
	else if (feat >= FEAT_WALL_EXTRA && feat <= FEAT_WALL_SOLID)
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_RUBBLE);
		else
			cave_set_feat(y, x, FEAT_MOUNTAIN);

	}
	else if (feat == FEAT_MOUNTAIN)
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_WALL_SOLID);
		else
			cave_set_feat(y, x, FEAT_CHAOS_FOG);


	}
	else if (feat == FEAT_CHAOS_FOG)
	{
		/* Do nothing */

	}
	else if (feat == FEAT_TREES)
	{
		if (rn < 33)
			cave_set_feat(y, x, FEAT_FLOOR);
		else if (rn < 66)
		{ /* Do nothing */
		}
		else
			cave_set_feat(y, x, FEAT_WALL_SOLID);

	}
	else if (feat == FEAT_SHAL_WATER)
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_FLOOR);
		else
			cave_set_feat(y, x, FEAT_DEEP_WATER);

	}
	else if (feat == FEAT_DEEP_WATER)
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_SHAL_WATER);
		else
			cave_set_feat(y, x, FEAT_SHAL_LAVA);

	}
	else if (feat == FEAT_SHAL_LAVA)
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_DEEP_WATER);
		else
			cave_set_feat(y, x, FEAT_DEEP_LAVA);

	}
	else if (feat == FEAT_DEEP_LAVA)
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_SHAL_LAVA);
		else
			cave_set_feat(y, x, FEAT_CHAOS_FOG);

	}
	else
	{
		if (rn < 50)
			cave_set_feat(y, x, FEAT_SHAL_WATER);
		else
			cave_set_feat(y, x, FEAT_RUBBLE);
	}

	/* Update some stuff */
	p_ptr->update |= (PU_VIEW | PU_LITE | PU_MONSTERS | PU_FLOW);
}



/*
 * Ring of power effects. (On the player, that is.)
 */

static void ring_of_power(s16b dam)
{

	/* Pick random effect. */
	switch (randint(10))
	{
		case 1:
		case 2:
		case 3:
		case 4:
			set_confused(p_ptr->confused + dam);
			set_afraid(p_ptr->afraid + dam);
			mprint(MSG_URGENT,
				"Horrible visions of a giant blood-red Eye invade "
				"your mind!");
			break;

		case 5:
			dec_stat(A_WIS, 50, TRUE);
			dec_stat(A_INT, 50, TRUE);
			mprint(MSG_URGENT,
				"Your mind melts under the stress of the Red Eye's "
				"mental invasion.");
			mprint(MSG_URGENT,
				"All of a sudden the word ``precious'' echoes over "
				"and over in your mind.");
			break;

		case 6:
			dec_stat(A_STR, 50, TRUE);
			dec_stat(A_DEX, 50, TRUE);
			mprint(MSG_URGENT,
				"It seems like you have a giant weight around your "
				"neck now.");
			break;

		case 7:
			dec_stat(A_STR, 50, TRUE);
			dec_stat(A_INT, 50, TRUE);
			dec_stat(A_WIS, 50, TRUE);
			dec_stat(A_DEX, 50, TRUE);
			dec_stat(A_CON, 50, TRUE);
			dec_stat(A_CHR, 50, TRUE);
			mprint(MSG_URGENT,
				"Your body cannot tolerate the constant barrage from "
				"the Red Eye.");
			break;

		case 8:
			/* Lose some experience (permanently) */
			p_ptr->exp -= (p_ptr->exp / 4);
			p_ptr->max_exp -= (p_ptr->exp / 4);
			check_experience();

			mprint(MSG_URGENT,
				"Your mental defenses crumble as the Red Eye invades "
				"your mind.");
			break;

		case 9:
		case 10:
			if (summon_specific(p_ptr->py, p_ptr->px, 1, SUMMON_SAURON))
			{
				mprint(MSG_DEADLY,
					"The Master of the Ring has heard your call.");
				mprint(MSG_DEADLY, "Prepare to die.");
			}
			break;
	}
}


/*
 * Attempt to raise a corpse from the dead.
 *
 * Returns TRUE if the corpse should be destroyed.
 *
 */
static bool raise_dead(object_type * o_ptr, int chance)
{

	/* Paranoia. */
	if (o_ptr->tval != TV_CORPSE)
		return FALSE;

	/* It's not organic anymore. */
	if (o_ptr->stuff != STUFF_FLESH)
	{
		msg_print
			("The corpse doesn't seem to have any living essense left in it.");
		return FALSE;
	}

	/* Small body parts have a lesser chance. */
	switch (o_ptr->sval)
	{
		case SV_CORPSE_HEAD:
		case SV_CORPSE_HEART:
			chance += 5;
			break;

		case SV_CORPSE_WING:
			chance -= 5;
			break;

		case SV_CORPSE_LIVER:
		case SV_CORPSE_TONGUE:
			chance -= 10;
			break;

		case SV_CORPSE_SKIN:
		case SV_CORPSE_SCALE:
		case SV_CORPSE_HAIR:
			chance -= 15;
			break;
	}

	/* Many body parts together increase the chance. */
	if (o_ptr->number > 2)
		chance *= (o_ptr->number / 2) + 1;

	/* Success. */
	if (magik(chance))
	{
		if (place_monster_aux(o_ptr->iy, o_ptr->ix, o_ptr->pval,
				(MON_ALLOC_PET | MON_ALLOC_JUST_ONE)))
		{

			mprint(MSG_BONUS,
				"You have successfully brought back to life a willing slave.");
		}
		else
		{
			msg_print
				("The corpse tries to rise, but then crumples to dust.");
		}

		return TRUE;

	}
	else
	{

		switch (randint(6))
		{
			case 1:
				msg_print("Nothing happened.");
				return FALSE;
				break;

			case 2:
				mprint(MSG_STUPID, "The corpse rots away.");
				return TRUE;
				break;

			case 3:
				if (place_monster_aux(o_ptr->iy, o_ptr->ix, o_ptr->pval,
						(MON_ALLOC_JUST_ONE)))
				{
					mprint(MSG_WARNING,
						"The corpse rises, a murderous glint in it's eye!");
				}
				else
				{
					msg_print
						("The corpse tries to rise, but then crumples to dust.");
				}

				return TRUE;
				break;

			case 4:
				mprint(MSG_WARNING,
					"The corpse explodes in a shower of rotting flesh!");
				project(-100, 5, o_ptr->iy, o_ptr->ix, damroll(2,
						p_ptr->lev + 1), GF_MANA,
					PROJECT_KILL | PROJECT_ITEM | PROJECT_BLAST);
				return TRUE;
				break;

			case 5:
				msg_print("The corpse mutates horribly!");
				apply_magic(o_ptr, p_ptr->lev, FALSE, FALSE, FALSE);
				return FALSE;

			case 6:
				mprint(MSG_WARNING,
					"A valevolent spirit rises from the corpse!");
				mprint(MSG_WARNING, "You feel your sanity slipping away.");
				take_sanity_hit(damroll(3, p_ptr->lev + 1),
					"disturbing the underworld");
				return TRUE;

		}

	}

	return FALSE;
}

/*
 * Mega-Hack -- track "affected" monsters (see "project()" comments)
 */
static int project_m_n;
static int project_m_x;
static int project_m_y;


/*
 * We are called from "project()" to "damage" terrain features
 *
 * We are called both for "beam" effects and "ball" effects.
 *
 * The "r" parameter is the "distance from ground zero".
 *
 * Note that we determine if the player can "see" anything that happens
 * by taking into account: blindness, line-of-sight, and illumination.
 *
 * We return "TRUE" if the effect of the projection is "obvious".
 *
 * Hack -- We also "see" grids which are "memorized".
 *
 * Perhaps we should affect doors and/or walls. XXX XXX
 */
static void project_ice_spread(int y, int x, int dam, int typ) {
    if (dam <= 0) return;
    if (!in_bounds(y, x)) return;
    if (cave_feat[y][x] != FEAT_ICE && cave_feat[y][x] != FEAT_WALL_ICE) return;
    /* Use CAVE_TEMP to avoid loops */
    if (cave_info[y][x] & CAVE_TEMP) return;

    cave_info[y][x] |= CAVE_TEMP;

    /* Hit grid */
    project(-1, 0, y, x, dam, typ, PROJECT_KILL | PROJECT_ITEM | PROJECT_GRID);

    /* Recurse */
    project_ice_spread(y+1, x, dam-1, typ);
    project_ice_spread(y-1, x, dam-1, typ);
    project_ice_spread(y, x+1, dam-1, typ);
    project_ice_spread(y, x-1, dam-1, typ);
    project_ice_spread(y+1, x+1, dam-1, typ);
    project_ice_spread(y-1, x-1, dam-1, typ);
    project_ice_spread(y+1, x-1, dam-1, typ);
    project_ice_spread(y-1, x+1, dam-1, typ);
}

static void project_ice_clear(int y, int x) {
    if (!in_bounds(y, x)) return;
    if (cave_feat[y][x] != FEAT_ICE && cave_feat[y][x] != FEAT_WALL_ICE) return;
    if (!(cave_info[y][x] & CAVE_TEMP)) return;

    cave_info[y][x] &= ~(CAVE_TEMP);

    /* Recurse */
    project_ice_clear(y+1, x);
    project_ice_clear(y-1, x);
    project_ice_clear(y, x+1);
    project_ice_clear(y, x-1);
    project_ice_clear(y+1, x+1);
    project_ice_clear(y-1, x-1);
    project_ice_clear(y+1, x-1);
    project_ice_clear(y-1, x+1);
}

static void project_water_spread(int y, int x, int dam, int typ) {
    if (dam <= 0) return;
    if (!in_bounds(y, x)) return;
    if (cave_feat[y][x] != FEAT_SHAL_WATER && cave_feat[y][x] != FEAT_DEEP_WATER) return;
    /* Use CAVE_TEMP to avoid loops */
    if (cave_info[y][x] & CAVE_TEMP) return;

    cave_info[y][x] |= CAVE_TEMP;

    /* Hit grid */
    project(-1, 0, y, x, dam, typ, PROJECT_KILL | PROJECT_ITEM | PROJECT_GRID);

    /* Recurse */
    project_water_spread(y+1, x, dam-1, typ);
    project_water_spread(y-1, x, dam-1, typ);
    project_water_spread(y, x+1, dam-1, typ);
    project_water_spread(y, x-1, dam-1, typ);
    project_water_spread(y+1, x+1, dam-1, typ);
    project_water_spread(y-1, x-1, dam-1, typ);
    project_water_spread(y+1, x-1, dam-1, typ);
    project_water_spread(y-1, x+1, dam-1, typ);
}

static void project_water_clear(int y, int x) {
    if (!in_bounds(y, x)) return;
    if (cave_feat[y][x] != FEAT_SHAL_WATER && cave_feat[y][x] != FEAT_DEEP_WATER) return;
    if (!(cave_info[y][x] & CAVE_TEMP)) return;

    cave_info[y][x] &= ~(CAVE_TEMP);

    /* Recurse */
    project_water_clear(y+1, x);
    project_water_clear(y-1, x);
    project_water_clear(y, x+1);
    project_water_clear(y, x-1);
    project_water_clear(y+1, x+1);
    project_water_clear(y-1, x-1);
    project_water_clear(y+1, x-1);
    project_water_clear(y-1, x+1);
}

/*
 * Helper: ignite oil or melt ice at (y,x) by project heat.
 * Sets cave_info|CAVE_TEMP, burns oil, melts ice to water.
 */
static void project_f_ignite(int y, int x)
{
	byte *feat = &cave_feat[y][x];

	if (*feat == FEAT_ICE)
	{
		cave_set_feat(y, x, FEAT_SHAL_WATER);
		return;
	}
	if (feat_is_oil(*feat))
	{
		ignite_oil_tile(y, x);
		cave_info[y][x] |= CAVE_TEMP;
	}
}

/*
 * Helper: detect a feature, mark and light it.
 * Returns TRUE if something was detected (obvious).
 */
static bool project_f_detect_mark(int y, int x, int feat_type)
{
	switch (feat_type)
	{
		case FEAT_INVIS:
		case FEAT_SECRET:
			return FALSE; /* handled by caller */
		case FEAT_LESS:
		case FEAT_MORE:
		case FEAT_SHAFT:
		case FEAT_MAGMA_K:
		case FEAT_QUARTZ_K:
		case FEAT_HIDDEN_FLOOR:
			break; /* fall through to mark path */
		default:
			/* Detectable range: traps or doors */
			if ((feat_type >= FEAT_TRAP_HEAD && feat_type <= FEAT_TRAP_TAIL) ||
				(feat_type >= FEAT_DOOR_HEAD && feat_type <= FEAT_DOOR_TAIL) ||
				feat_type == FEAT_OPEN || feat_type == FEAT_BROKEN)
			{
				break;
			}
			return FALSE; /* not detectable */
	}

	cave_info[y][x] |= CAVE_MARK;
	lite_spot(y, x);
	return TRUE;
}

/*
 * Helper: random terrain destruction (Word of Destruction, Quake).
 */
static void project_f_destroy_terrain(int y, int x, byte target_feat)
{
	int t;

	cave_info[y][x] &= ~(CAVE_ROOM | CAVE_ICKY | CAVE_MARK | CAVE_GLOW);

	if (!cave_valid_bold(y, x) || cave_m_idx[y][x] != 0)
		return;

	t = rand_int(200);

	if (t < 20)
		cave_set_feat(y, x, FEAT_WALL_EXTRA);
	else if (t < 70)
		cave_set_feat(y, x, FEAT_QUARTZ);
	else if (t < 100)
		cave_set_feat(y, x, FEAT_MAGMA);
	else
		cave_set_feat(y, x, target_feat);
}

/*
 * Helper: lite the grid (GF_LITE_WEAK / GF_LITE / GF_RING_OF_POWER).
 */
static void project_f_lite(int y, int x)
{
	cave_info[y][x] |= CAVE_GLOW;
	note_spot(y, x);
	lite_spot(y, x);
	if (cave_m_idx[y][x] > 0)
		update_mon(cave_m_idx[y][x], FALSE);
}

/*
 * Helper: dark the grid (GF_DARK_WEAK / GF_DARK).
 */
static void project_f_dark(int y, int x)
{
	cave_info[y][x] &= ~(CAVE_GLOW);
	if (cave_feat[y][x] <= FEAT_INVIS)
	{
		cave_info[y][x] &= ~(CAVE_MARK);
		note_spot(y, x);
	}
	lite_spot(y, x);
	if (cave_m_idx[y][x] > 0)
		update_mon(cave_m_idx[y][x], FALSE);
}

static bool project_f(int who, int r, int y, int x, int dam, int typ)
{
	bool obvious = FALSE;
	byte *feat = &cave_feat[y][x];

	/* Reduce damage by distance */
	dam = (dam + r) / (r + 1);

	/* Analyze the type */
	switch (typ)
	{
		case GF_PSIONIC_SPARK:
		{
			if ((*feat == FEAT_ICE || *feat == FEAT_WALL_ICE) && !(cave_info[y][x] & CAVE_TEMP)) {
				project_ice_spread(y, x, dam, typ);
				project_ice_clear(y, x);
			}
			if ((*feat == FEAT_SHAL_WATER || *feat == FEAT_DEEP_WATER) && !(cave_info[y][x] & CAVE_TEMP)) {
				project_water_spread(y, x, dam, typ);
				project_water_clear(y, x);
			}
			project_f_ignite(y, x);
			if (feat_is_burning_oil(*feat))
			{
				msg_print("The oil erupts into flames!");
				lite_spot(y, x);
				obvious = TRUE;
			}
			break;
		}

		case GF_FIRE:
		{
			project_f_ignite(y, x);
			break;
		}

		case GF_ECHO_PULSE:
		{
			if (*feat == FEAT_RUIN_DOOR ||
			    (*feat >= FEAT_DOOR_HEAD && *feat <= FEAT_PERM_SOLID))
			{
				cave_info[y][x] |= CAVE_MARK;
				lite_spot(y, x);
				obvious = TRUE;
			}
			break;
		}

		case GF_TELEPORT_TO_MERCHANT:
		{
			int i;
			int m_idx = 0;
			monster_type *m_ptr;
			for (i = 1; i < m_max; i++)
			{
				m_ptr = &m_list[i];
				if (!m_ptr->r_idx) continue;
				if (m_ptr->r_idx == R_IDX_MERCHANT)
				{
					m_idx = i;
					break;
				}
			}
			if (m_idx)
			{
				m_ptr = &m_list[m_idx];
				msg_print("You are yanked towards the merchant!");
				teleport_player_to(m_ptr->fy, m_ptr->fx);
			}
			else
			{
				msg_print("The merchant is not here.");
			}
			break;
		}

		case GF_ELEC:
		{
			if (feat_is_oil(*feat))
			{
				ignite_oil_tile(y, x);
				cave_info[y][x] |= CAVE_TEMP;
				obvious = TRUE;
			}
			if ((*feat == FEAT_ICE || *feat == FEAT_WALL_ICE) && !(cave_info[y][x] & CAVE_TEMP)) {
				project_ice_spread(y, x, dam, typ);
				project_ice_clear(y, x);
			}
			if ((*feat == FEAT_SHAL_WATER || *feat == FEAT_DEEP_WATER) && !(cave_info[y][x] & CAVE_TEMP)) {
				project_water_spread(y, x, dam, typ);
				project_water_clear(y, x);
			}
			break;
		}

		case GF_QUAKE:
		{
			cave_info[y][x] &= ~(CAVE_ROOM | CAVE_ICKY | CAVE_MARK | CAVE_GLOW);
			if (p_ptr->py == y && p_ptr->px == x)
				break;
			if (cave_valid_bold(y, x) && cave_naked_bold(y, x))
			{
				int t = randint(200);
				if (t < 20) cave_set_feat(y, x, FEAT_WALL_EXTRA);
				else if (t < 70) cave_set_feat(y, x, FEAT_QUARTZ);
				else if (t < 100) cave_set_feat(y, x, FEAT_MAGMA);
				else if (t < 125) cave_set_feat(y, x, FEAT_SHAL_WATER);
				else if (t < 150) cave_set_feat(y, x, FEAT_SHAL_LAVA);
				else cave_set_feat(y, x, FEAT_FLOOR);
				p_ptr->update |= (PU_VIEW | PU_LITE | PU_MONSTERS | PU_FLOW);
			}
			if (player_can_see_bold(y, x)) obvious = TRUE;
			break;
		}

		case GF_KILL_TRAP:
		{
			if (*feat == FEAT_INVIS || (*feat >= FEAT_TRAP_HEAD && *feat <= FEAT_TRAP_TAIL))
			{
				if (player_has_los_bold(y, x))
				{
					msg_print("There is a bright flash of light!");
					obvious = TRUE;
				}
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_FLOOR);
			}
			else if (*feat == FEAT_SECRET ||
			         (*feat >= FEAT_DOOR_HEAD + 0x01 && *feat <= FEAT_DOOR_HEAD + 0x07))
			{
				cave_set_feat(y, x, FEAT_DOOR_HEAD + 0x00);
				if (player_has_los_bold(y, x))
				{
					msg_print("Click!");
					obvious = TRUE;
				}
			}
			break;
		}

		case GF_KILL_DOOR:
		{
			if (*feat == FEAT_OPEN || *feat == FEAT_BROKEN || *feat == FEAT_INVIS ||
			    (*feat >= FEAT_TRAP_HEAD && *feat <= FEAT_TRAP_TAIL) ||
			    (*feat >= FEAT_DOOR_HEAD && *feat <= FEAT_DOOR_TAIL))
			{
				if (player_has_los_bold(y, x))
				{
					msg_print("There is a bright flash of light!");
					obvious = TRUE;
					if (*feat >= FEAT_DOOR_HEAD && *feat <= FEAT_DOOR_TAIL)
						p_ptr->update |= (PU_VIEW | PU_LITE | PU_MONSTERS);
				}
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_FLOOR);
			}
			break;
		}

		case GF_WALL_TO_CHAOS:
		{
			if (cave_floor_bold(y, x) || *feat >= FEAT_PERM_EXTRA)
				break;
			if (*feat >= FEAT_WALL_EXTRA || *feat >= FEAT_MAGMA_H ||
			    *feat >= FEAT_MAGMA || *feat == FEAT_RUBBLE ||
			    *feat >= FEAT_DOOR_HEAD)
			{
				if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_CHAOS_FOG);
			}
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_FLOW | PU_MONSTERS);
			break;
		}

		case GF_KILL_WALL:
		{
			byte *f = feat;
			if (cave_floor_bold(y, x) || *f >= FEAT_PERM_EXTRA || is_sanctum_wall(y, x))
				break;

			/* Granite */
			if (*f >= FEAT_WALL_EXTRA)
			{
				if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_FLOOR);
			}
			/* Quartz / Magma with treasure */
			else if (*f >= FEAT_MAGMA_H)
			{
				if (cave_info[y][x] & CAVE_MARK)
				{
					mprint(MSG_BONUS, "You have found something!");
					obvious = TRUE;
				}
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_FLOOR);
				place_object(y, x, FALSE, FALSE);
			}
			/* Quartz / Magma */
			else if (*f >= FEAT_MAGMA)
			{
				if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_FLOOR);
			}
			/* Rubble */
			else if (*f == FEAT_RUBBLE)
			{
				if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_FLOOR);
				if (rand_int(100) < 10 && player_can_see_bold(y, x))
				{
					mprint(MSG_BONUS, "There was something buried in the rubble!");
					obvious = TRUE;
					place_object(y, x, FALSE, FALSE);
				}
			}
			/* Doors */
			else
			{
				if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
				cave_info[y][x] &= ~CAVE_MARK;
				cave_set_feat(y, x, FEAT_FLOOR);
			}
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_FLOW | PU_MONSTERS);
			break;
		}

		case GF_MAKE_MONSTER:
		{
			if (dam < SUMMON_ANT || dam > SUMMON_UNDEAD_KOBOLD) dam = 0;
			if (summon_specific(y, x, p_ptr->depth, dam)) obvious = TRUE;
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_FLOW | PU_MONSTERS);
			break;
		}

		case GF_MAKE_PET:
		{
			if (p_ptr->inside_special == SPECIAL_ARENA) break;
			if (p_ptr->number_pets > adj_chr_pet_summon[p_ptr->stat_ind[A_CHR]]) break;
			if (dam < SUMMON_ANT || dam > SUMMON_MOLD) dam = 0;
			if (summon_specific_friendly(y, x, p_ptr->depth, dam))
			{
				p_ptr->number_pets++;
				obvious = TRUE;
			}
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_FLOW | PU_MONSTERS);
			break;
		}

		case GF_MAKE_PET_SCALING:
		{
			int i;
			if (p_ptr->inside_special == SPECIAL_ARENA) break;
			if (p_ptr->number_pets >= adj_chr_pet_summon[p_ptr->stat_ind[A_CHR]])
			{
				if (who == -1) msg_print("You have too many pets!");
				break;
			}
			if (dam > 10) dam = 10;
			for (i = 0; i < dam; i++)
			{
				if (summon_specific_friendly(y, x, p_ptr->depth, 0))
				{
					p_ptr->number_pets++;
					obvious = TRUE;
				}
			}
			if (!obvious && who == -1) msg_print("The summoning fails!");
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_FLOW | PU_MONSTERS);
			break;
		}

		case GF_MAKE_WALL:
		{
			if (!cave_naked_bold(y, x)) break;
			cave_set_feat(y, x, FEAT_WALL_EXTRA);
			if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_FLOW | PU_MONSTERS);
			break;
		}

		case GF_MAKE_GLYPH:
		{
			if (!cave_clean_bold(y, x)) break;
			cave_set_feat(y, x, FEAT_GLYPH);
			if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
			break;
		}

		case GF_MAKE_STAIR:
		{
			if (cave_valid_bold(y, x) && !p_ptr->inside_special)
			{
				if (!p_ptr->depth)
					cave_set_feat(y, x, FEAT_MORE);
				else if (p_ptr->depth >= MAX_DEPTH - 1)
					cave_set_feat(y, x, FEAT_LESS);
				else if (rand_int(100) < 50)
					cave_set_feat(y, x, FEAT_MORE);
				else
					cave_set_feat(y, x, FEAT_LESS);
				break;
			}
			if (player_can_see_bold(y, x)) obvious = TRUE;
			break;
		}

		case GF_MAKE_DOOR:
		{
			if (!cave_naked_bold(y, x)) break;
			cave_set_feat(y, x, FEAT_DOOR_HEAD + 0x00);
			if (cave_info[y][x] & CAVE_MARK) obvious = TRUE;
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_MONSTERS);
			break;
		}

		case GF_MAKE_TRAP:
		{
			if (!cave_naked_bold(y, x)) break;
			place_trap(y, x);
			if (player_can_see_bold(y, x)) obvious = TRUE;
			break;
		}

		case GF_LITE_WEAK:
		case GF_LITE:
		case GF_RING_OF_POWER:
		{
			project_f_lite(y, x);
			if (player_can_see_bold(y, x)) obvious = TRUE;
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_MONSTERS);
			break;
		}

		case GF_DARK_WEAK:
		case GF_DARK:
		{
			project_f_dark(y, x);
			break;
		}

		case GF_WORD_OF_DESTRUCTION:
		{
			project_f_destroy_terrain(y, x, FEAT_FLOOR);
			if (player_can_see_bold(y, x)) obvious = TRUE;
			p_ptr->update |= (PU_VIEW | PU_LITE | PU_MONSTERS | PU_FLOW);
			break;
		}

		case GF_CHAOS_DESTRUCTION:
		{
			cave_info[y][x] &= ~(CAVE_ROOM | CAVE_ICKY | CAVE_MARK | CAVE_GLOW);
			if (cave_valid_bold(y, x) && cave_m_idx[y][x] == 0)
			{
				cave_set_feat(y, x, FEAT_CHAOS_FOG);
				if (player_can_see_bold(y, x)) obvious = TRUE;
			}
			break;
		}

		case GF_ALTER:
		case GF_EARTHQUAKE:
		{
			twiddle_terrain(y, x);
			if (player_can_see_bold(y, x)) obvious = TRUE;
			break;
		}

		case GF_DETECT_TRAP:
		{
			if (*feat == FEAT_INVIS) pick_trap(y, x);
			if (*feat >= FEAT_TRAP_HEAD && *feat <= FEAT_TRAP_TAIL)
			{
				cave_info[y][x] |= CAVE_MARK;
				lite_spot(y, x);
				obvious = TRUE;
			}
			break;
		}

		case GF_DETECT_DOOR:
		{
			if (*feat == FEAT_SECRET)
			{
				cave_set_feat(y, x, FEAT_DOOR_HEAD + 0x00);
			}
			if ((*feat >= FEAT_DOOR_HEAD && *feat <= FEAT_DOOR_TAIL) ||
			    *feat == FEAT_OPEN || *feat == FEAT_BROKEN)
			{
				cave_info[y][x] |= CAVE_MARK;
				lite_spot(y, x);
				obvious = TRUE;
			}
			break;
		}

		case GF_DETECT_STAIR:
		{
			if (*feat == FEAT_LESS || *feat == FEAT_MORE || *feat == FEAT_SHAFT)
				obvious = project_f_detect_mark(y, x, *feat);
			break;
		}

		case GF_DETECT_TREASURE:
		{
			if (*feat == FEAT_MAGMA_H || *feat == FEAT_QUARTZ_H)
				*feat += 0x02;
			if (*feat == FEAT_MAGMA_K || *feat == FEAT_QUARTZ_K)
				obvious = project_f_detect_mark(y, x, *feat);
			break;
		}

		case GF_DETECT_ANY:
		{
			if (*feat == FEAT_HIDDEN_FLOOR) break;
			if (*feat != FEAT_FLOOR &&
			    (*feat < FEAT_WALL_EXTRA || *feat > FEAT_WALL_SOLID))
			{
				cave_info[y][x] |= CAVE_MARK;
				lite_spot(y, x);
				obvious = TRUE;
			}
			break;
		}

		case GF_DETECT_GRIDS:
		{
			int x1, y1;
			if (*feat == FEAT_HIDDEN_FLOOR) break;
			for (y1 = -1; y1 <= 1; y1++)
			{
				for (x1 = -1; x1 <= 1; x1++)
				{
					if (in_bounds(y + y1, x + x1) &&
					    *feat != cave_feat[y + y1][x + x1])
					{
						cave_info[y][x] |= CAVE_MARK;
						lite_spot(y, x);
						obvious = TRUE;
					}
				}
			}
			break;
		}

		default:
			break;
	}

	/* Return "Anything seen?" */
	return (obvious);
}



/*
 * We are called from "project()" to "damage" objects
 *
 * We are called both for "beam" effects and "ball" effects.
 *
 * Perhaps we should only SOMETIMES damage things on the ground.
 *
 * The "r" parameter is the "distance from ground zero".
 *
 * Note that we determine if the player can "see" anything that happens
 * by taking into account: blindness, line-of-sight, and illumination.
 *
 * Hack -- We also "see" objects which are "memorized".
 *
 * We return "TRUE" if the effect of the projection is "obvious".
 */

/*
 * Hack -- track if telekinesis fetched an item
 */
static bool telekinesis_fetched = FALSE;

bool telekinetic_toss_aux(int y, int x, int ny, int nx, s16b target_o_idx, bool is_monster)
{
	if (is_monster)
	{
		int m_idx = cave_m_idx[y][x];
		monster_type *m_ptr;
		monster_race *r_ptr;
		char m_name[80];
		int player_power, monster_resist;

		if (m_idx <= 0) return FALSE;

		m_ptr = &m_list[m_idx];
		r_ptr = &r_info[m_ptr->r_idx];
		monster_desc(m_name, m_ptr, 0);

		/* Check: (Player INT + Player Level) vs (Monster Level + 1d20) */
		/* INT is 3-18/100. 18/100 is treated as 118. */
		player_power = p_ptr->stat_use[A_INT] + p_ptr->lev;
		monster_resist = r_ptr->level + randint(20);

		/* Unique monsters are harder */
		if (r_ptr->flags1 & RF1_UNIQUE) monster_resist += 50;

		if (player_power <= monster_resist)
		{
			msg_format("%^s resists your mental grip!", m_name);
			return FALSE;
		}

		/* Announce the throw up front so the impact/damage messages that
		 * follow (wall slam, burning in the stream, death) read in the
		 * right order: hurl first, then the consequences. */
		msg_format("You seize %s and hurl them!", m_name);

		/* Case: Occupied by Monster */
		if (cave_m_idx[ny][nx] > 0)
		{
			int target_m_idx = cave_m_idx[ny][nx];
			monster_type *target_ptr;
			char target_name[80];
			bool fear = FALSE;
			bool dead_slammer = FALSE;
			int i, dy, dx;

			if (m_idx == target_m_idx) return FALSE;

			target_ptr = &m_list[target_m_idx];
			monster_desc(target_name, target_ptr, 0);
			msg_format("%^s crashes into %s!", m_name, target_name);

			/* Damage both */
			dead_slammer = mon_take_hit(m_idx, damroll(5, 10), &fear, " is crushed.", TRUE, FALSE);
			mon_take_hit(target_m_idx, damroll(5, 10), &fear, " is crushed.", TRUE, FALSE);

			/* Displacement: Find adjacent empty square */
			if (!dead_slammer)
			{
				for (i = 0; i < 8; i++)
				{
					dy = ny + ddy_ddd[i];
					dx = nx + ddx_ddd[i];

					if (cave_empty_bold(dy, dx))
					{
						monster_swap(y, x, dy, dx);
						update_mon(m_idx, TRUE);
						lite_spot(y, x);
						lite_spot(dy, dx);
						break;
					}
				}
			}

			/* Aggro Shift */
			if (!dead_slammer)
			{
				target_ptr->ty = m_ptr->fy;
				target_ptr->tx = m_ptr->fx;
			}

			return TRUE;
		}
		/* Case: Elemental stream / hazard destination -- drop the monster in */
		else if (cave_feat[ny][nx] == FEAT_SHAL_LAVA || cave_feat[ny][nx] == FEAT_DEEP_LAVA ||
			cave_feat[ny][nx] == FEAT_ACID || feat_is_oil(cave_feat[ny][nx]) ||
			cave_feat[ny][nx] == FEAT_SHAL_WATER || cave_feat[ny][nx] == FEAT_DEEP_WATER)
		{
			/* Move */
			monster_swap(y, x, ny, nx);

			/* Update visual feedback */
			update_mon(m_idx, TRUE);
			lite_spot(y, x);
			lite_spot(ny, nx);

			/* Check environmental effects */
			if (cave_feat[ny][nx] == FEAT_DEEP_LAVA || cave_feat[ny][nx] == FEAT_SHAL_LAVA)
			{
				msg_format("%^s burns in the lava!", m_name);
				project(0, 0, ny, nx, damroll(5, 10), GF_FIRE, PROJECT_KILL);
			}
			else if (cave_feat[ny][nx] == FEAT_ACID)
			{
				if (!(r_ptr->flags3 & RF3_IM_ACID))
				{
					msg_format("%^s dissolves in the acid!", m_name);
				}
				project(0, 0, ny, nx, damroll(5, 10), GF_ACID, PROJECT_KILL);
			}
			else if (feat_is_oil(cave_feat[ny][nx]))
			{
				msg_format("%^s is covered in oil!", m_name);
				m_ptr->mflag |= MFLAG_OIL_SOAKED;
			}
			else if (cave_feat[ny][nx] == FEAT_DEEP_WATER || cave_feat[ny][nx] == FEAT_SHAL_WATER)
			{
				/* Remove oil if dipped in water */
				if (m_ptr->mflag & MFLAG_OIL_SOAKED)
				{
					msg_format("The oil washes off %^s.", m_name);
					m_ptr->mflag &= ~(MFLAG_OIL_SOAKED);
				}
			}

			return TRUE;
		}
		/* Case: Wall -- slam the monster into it */
		else if (!cave_floor_bold(ny, nx))
		{
			bool fear = FALSE;
			int dam = damroll(10, 6);
			msg_format("%^s slams into the wall!", m_name);
			mon_take_hit(m_idx, dam, &fear, " is crushed.", TRUE, FALSE);
			return TRUE;
		}
		/* Case: Empty floor */
		else
		{
			/* Move */
			monster_swap(y, x, ny, nx);

			/* Update visual feedback */
			update_mon(m_idx, TRUE);
			lite_spot(y, x);
			lite_spot(ny, nx);

			/* Check for a trap: Override pet safety */
			if (cave_feat[ny][nx] >= FEAT_TRAP_HEAD && cave_feat[ny][nx] <= FEAT_TRAP_TAIL)
			{
				msg_format("%^s is forced onto the glowing tile!", m_name);
				mon_hit_trap(m_idx, ny, nx);
			}

			return TRUE;
		}
	}
	else
	{
		object_type *o_ptr = cave_o_idx[y][x];
		object_type *prev_o_ptr = NULL;

		while (o_ptr)
		{
			if ((s16b)(o_ptr - o_list) == target_o_idx)
			{
				char o_name[80];

				/* Describe before moving */
				object_desc(o_name, o_ptr, TRUE, 3);
				msg_format("You lift the %s and move it.", o_name);

				/* Manual unlinking */
				if (prev_o_ptr)
				{
					prev_o_ptr->next = o_ptr->next;
				}
				else
				{
					cave_o_idx[y][x] = o_ptr->next;
				}

				if (o_ptr->next)
				{
					o_ptr->next->prev = prev_o_ptr;
				}

				o_ptr->next = NULL;
				o_ptr->prev = NULL;
				o_ptr->in_list = FALSE;
				o_ptr->stack = STACK_NONE;

				/* Place at destination */
				drop_near(o_ptr, FALSE, ny, nx);

				/* Traps/Environment */
				if (cave_feat[ny][nx] >= FEAT_TRAP_HEAD &&
					cave_feat[ny][nx] <= FEAT_TRAP_TAIL)
				{
					msg_print("The item lands on a trap!");
					if (cave_o_idx[ny][nx])
						obj_hit_trap(ny, nx, cave_o_idx[ny][nx]);
				}

				if (cave_feat[ny][nx] == FEAT_DEEP_LAVA ||
					cave_feat[ny][nx] == FEAT_SHAL_LAVA)
				{
					msg_print("The item is consumed by lava!");
					if (cave_o_idx[ny][nx])
						remove_object(cave_o_idx[ny][nx]);
				}
				else if (cave_feat[ny][nx] == FEAT_ACID)
				{
					msg_print("The item dissolves in acid!");
					if (cave_o_idx[ny][nx])
						remove_object(cave_o_idx[ny][nx]);
				}

				lite_spot(y, x);
				lite_spot(ny, nx);

				return TRUE;
			}

			prev_o_ptr = o_ptr;
			o_ptr = o_ptr->next;
		}
		return FALSE;
	}
}

static bool project_o(int who, int r, int y, int x, int dam, int typ)
{
	object_type *o_ptr;
	object_type *o_nxt;

	bool obvious = FALSE;

	u32b f1, f2, f3;

	/* Reduce damage by distance */
	dam = (dam + r) / (r + 1);

	/* Scan all objects in the grid */
	o_ptr = cave_o_idx[y][x];

	while (TRUE)
	{
		bool is_art = FALSE;
		bool plural = FALSE;
		bool do_kill = FALSE;

		cptr note_kill = NULL;

		char o_name[80];

		/* Finished. */
		if (o_ptr == NULL)
			break;

		/* Get the next object beforehand. */
		o_nxt = o_ptr->next;

		/* Item is ``dead''. */
		if (!o_ptr->k_idx)
		{

			/* Advance to the next one. */
			o_ptr = o_nxt;
			continue;
		}

		object_desc(o_name, o_ptr, TRUE, 3);

		/* Extract the flags */
		object_flags(o_ptr, &f1, &f2, &f3);

		/* Get the "plural"-ness */
		if (o_ptr->number > 1)
			plural = TRUE;

		/* Check for artifact */
		if (artifact_p(o_ptr))
			is_art = TRUE;

		/* Analyze the type */
		switch (typ)
		{
				/* Acid -- Lots of things */
			case GF_ACID:
			{
				if (hates_acid(o_ptr))
				{
					do_kill = TRUE;
					note_kill = "melted";
				}
				break;
			}

				/* Elec -- Rings and Wands */
			case GF_ELEC:
			{
				if (hates_elec(o_ptr))
				{
					do_kill = TRUE;
					note_kill = NULL;
				}
				break;
			}

				/* Fire -- Flammable objects */
			case GF_FIRE:
			{
				/* Melt ice, burn oil */
				if (cave_feat[y][x] == FEAT_ICE)
				{
					cave_set_feat(y, x, FEAT_SHAL_WATER);
					obvious = TRUE;
				}
				else if (feat_is_oil(cave_feat[y][x]))
				{
					ignite_oil_tile(y, x);
					cave_info[y][x] |= CAVE_TEMP;
					obvious = TRUE;
				}

				if (hates_fire(o_ptr))
				{
					do_kill = TRUE;
					note_kill = "burned";
				}
				break;
			}

				/* Cold -- potions and flasks */
			case GF_COLD:
			{
				/* Freeze water */
				if (cave_feat[y][x] == FEAT_SHAL_WATER ||
					cave_feat[y][x] == FEAT_DEEP_WATER)
				{
					cave_set_feat(y, x, FEAT_ICE);
					obvious = TRUE;
				}

				if (hates_cold(o_ptr))
				{
					note_kill = "shattered";
					do_kill = TRUE;
				}
				break;
			}

				/* Fire + Elec */
			case GF_PLASMA:
			{
				if (hates_plasma(o_ptr))
				{
					do_kill = TRUE;
					note_kill = "vaporized";
				}
				break;
			}

				/* Fire + Cold */
			case GF_METEOR:
			{
				if (hates_meteor(o_ptr))
				{
					do_kill = TRUE;
					note_kill = "broke apart";
				}
				break;
			}

				/* Hack -- break potions and such */
			case GF_ICE:
			{
				/* Freeze water */
				if (cave_feat[y][x] == FEAT_SHAL_WATER ||
					cave_feat[y][x] == FEAT_DEEP_WATER)
				{
					cave_set_feat(y, x, FEAT_ICE);
					obvious = TRUE;
				}

				if (hates_shards(o_ptr))
				{
					note_kill = "shattered";
					do_kill = TRUE;
				}
				break;
			}

			case GF_SHARD:
			{
				if (hates_shards(o_ptr))
				{
					note_kill = "shattered";
					do_kill = TRUE;
				}
				break;
			}

			case GF_FORCE:
			case GF_SOUND:
			{
				if (hates_sound(o_ptr))
				{
					note_kill = "shattered";
					do_kill = TRUE;
				}
				break;
			}

				/* Mana -- destroys everything */
				/* Earthquake -- ditto. */
			case GF_MANA:
			case GF_QUAKE:
			{
				do_kill = TRUE;
				dam = o_ptr->chp + 1;
				note_kill = NULL;
				break;
			}

				/* Holy Orb -- destroys cursed non-artifacts */
			case GF_BLESS:
			case GF_HOLY_ORB:
			case GF_PROT_EVIL:
			{
				if (cursed_p(o_ptr))
				{
					do_kill = TRUE;
					dam = o_ptr->chp + 1;
					note_kill = NULL;
				}
				break;
			}

				/* Ruination -- destroy everything BUT cursed stuff. */
			case GF_RUINATION:
			{
				if (!cursed_p(o_ptr))
				{
					do_kill = TRUE;
					dam = o_ptr->chp + 1;
					note_kill = "withered in the liquid essence of Ruin";
				}

				break;
			}

				/* Unlock chests */
			case GF_KILL_TRAP:
			case GF_KILL_DOOR:
			{
				/* Chests are noticed only if trapped or locked */
				if (o_ptr->tval == TV_CHEST)
				{
					/* Disarm/Unlock traps */
					if (o_ptr->pval > 0)
					{
						/* Disarm or Unlock */
						o_ptr->pval = (0 - o_ptr->pval);

						/* Identify */
						object_known(o_ptr);

						/* Notice */
						if (o_ptr->marked)
						{
							msg_print("Click!");
							obvious = TRUE;
						}
					}
				}
				break;
			}

			case GF_CHAOS_DESTRUCTION:
			case GF_WORD_OF_DESTRUCTION:
			case GF_EARTHQUAKE:
			{
				do_kill = TRUE;
				dam = o_ptr->chp + 1;
				note_kill = "disintegrated";
				break;
			}


			case GF_DETECT_GOLD:
			{
				if (o_ptr->tval == TV_GOLD)
				{
					/* Memorize the gold */
					o_ptr->marked = TRUE;

					/* Draw it */
					lite_spot(o_ptr->iy, o_ptr->ix);
					obvious = TRUE;
				}
				break;
			}

			case GF_DETECT_OBJECT:
			{
				if (o_ptr->tval != TV_GOLD)
				{
					/* Memorize it */
					o_ptr->marked = TRUE;

					/* Draw it */
					lite_spot(o_ptr->iy, o_ptr->ix);
					obvious = TRUE;
				}
				break;
			}

			case GF_DETECT_MAGIC:
			{
				int tv = o_ptr->tval;

				/* Artifacts, misc magic items, or enchanted wearables */
				if (artifact_p(o_ptr) || ego_item_p(o_ptr) ||
					tv == TV_AMULET || tv == TV_RING || tv == TV_STAFF ||
					tv == TV_WAND || tv == TV_ROD || tv == TV_SCROLL ||
					tv == TV_POTION || tv == TV_SPELLBOOK ||
					tv == TV_MIMIC_BOOK || o_ptr->to_a > 0 ||
					o_ptr->to_h + o_ptr->to_d > 0)
				{
					/* Memorize the item */
					o_ptr->marked = TRUE;

					/* Redraw */
					lite_spot(y, x);
					obvious = TRUE;
				}
				break;
			}

			case GF_DETECT_ANY:
			{
				o_ptr->marked = TRUE;
				lite_spot(y, x);
				obvious = TRUE;
				break;
			}

				/* Polymorph an object. */
			case GF_ALTER:
			case GF_POLY:
			{
				if (!is_art)
				{

					/* Delete the current object. */
					remove_object(o_ptr);

					/* Make a new one. */
					place_object(y, x, FALSE, FALSE);
					lite_spot(y, x);

					if (player_has_los_bold(y, x))
						obvious = TRUE;
				}
				break;
			}

				/* Teleport an item to the player. */
			case GF_RECALL:
			{
				if (fetch_item(dam, y, x))
					obvious = TRUE;
				break;
			}

			case GF_UNCURSE:
			{
				if (uncurse_item(o_ptr, FALSE))
					obvious = TRUE;
				break;
			}

			case GF_TRANSMUTE:
			case GF_HEAVY_TRANSMUTE:
			{
				if (transmute_random(o_ptr, dam))
					obvious = TRUE;
				break;
			}

			case GF_HEAVY_UNCURSE:
			{
				if (uncurse_item(o_ptr, TRUE))
					obvious = TRUE;
				break;
			}

			case GF_SHIELD:
			case GF_ENCHANT_AC:
			{
				if (enchant(o_ptr, dam, ENCH_TOAC))
					obvious = TRUE;
				break;
			}

			case GF_HEROISM:
			case GF_ENCHANT_TO_HIT:
			{
				if (enchant(o_ptr, dam, ENCH_TOHIT))
					obvious = TRUE;
				break;
			}

			case GF_ENCHANT_TO_DAM:
			{
				if (enchant(o_ptr, dam, ENCH_TODAM))
					obvious = TRUE;
				break;
			}

			case GF_ENCHANT_EGO_ITEM:
			{
				if (enchant(o_ptr, dam, ENCH_MAKE_EGO))
					obvious = TRUE;
				break;
			}

			case GF_ENCHANT_ARTIFACT:
			{
				if (enchant(o_ptr, dam, ENCH_MAKE_ART))
					obvious = TRUE;
				break;
			}

			case GF_IDENT:
			{
				/* Identify it fully */
				object_aware(o_ptr);
				object_known(o_ptr);

				if (player_has_los_bold(y, x))
					obvious = TRUE;
				break;
			}

			case GF_DISENCHANT:
			{
				disen_item(o_ptr, 0);

				if (player_has_los_bold(y, x))
					obvious = TRUE;
				break;
			}

			case GF_HEAVY_IDENT:
			case GF_SUPER_IDENT:
			case GF_RING_OF_POWER:
			{
				/* Identify it fully */
				object_aware(o_ptr);
				object_known(o_ptr);

				/* Mark the item as fully known */
				o_ptr->ident |= (IDENT_MENTAL);

				if (player_has_los_bold(y, x))
					obvious = TRUE;
				break;
			}

			case GF_RECHARGE:
			{
				recharge_item(dam, o_ptr);

				if (player_has_los_bold(y, x))
					obvious = TRUE;
				break;
			}

			case GF_MAKE_ITEM:
			{
				acquirement(y, x, dam, TRUE);
				break;
			}

				/* Only works on corpses. */
			case GF_RAISE_DEAD:
			{
				if (o_ptr->tval == TV_CORPSE)
				{
					if (raise_dead(o_ptr, dam))
					{
						do_kill = TRUE;
						dam = o_ptr->chp + 1;
					}

					obvious = TRUE;
				}
				break;
			}

				/* Repair item. */
			case GF_REPAIR:
			{
				if (repair_object(o_ptr, dam) && player_has_los_bold(y, x))
				{
					obvious = TRUE;
				}
				break;
			}

			/* Bone Armor — consume corpse for temp AC (Necromancer) */
			case GF_BONE_ARMOR:
			{
				if (o_ptr && o_ptr->tval == TV_CORPSE)
				{
					int duration = dam > 0 ? dam : 50 + p_ptr->lev * 5;
					msg_print("The corpse crumbles into bone plates that fuse to your skin.");
					set_shield(p_ptr->shield + duration);
					do_kill = TRUE;
					obvious = TRUE;
				}
				else
				{
					msg_print("You need a corpse to animate.");
				}
				break;
			}

/* Telekinetic Toss for Items */
case GF_TELEKINESIS:
{
    int ny, nx;
    char o_name[80];

    /* If we already grabbed a monster or another item in this spellcast, skip */
    if (telekinesis_fetched) break;

    /* Get item description for the message */
    object_desc(o_name, o_ptr, TRUE, 3);

    /* Destination Phase: The Shove */
    msg_format("You grab %s! Throw where?", o_name);

    /* Use the target_set function to pick a destination grid */
    if (target_set(TARGET_GRID | TARGET_FREE))
    {
        ny = p_ptr->target_row;
        nx = p_ptr->target_col;

        /* Execute the toss (using the helper for physics/damage) */
        if (telekinetic_toss_aux(y, x, ny, nx, 0, FALSE))
        {
            telekinesis_fetched = TRUE;
            obvious = TRUE;

            /* The item is moved/deleted inside toss_aux,
             * so we stop processing this specific grid. */
            return (TRUE);
        }
    }
    else
    {
        /* Player cancelled targeting */
        msg_print("You release your grip.");
    }

    break;
}

		/* Psionic Spark (Ignite Oil) */
		case GF_PSIONIC_SPARK:
		{
			/* Items in oil might get burned? Leaving simple for now */
			break;
		}

		case GF_ECHO_PULSE:
		{
			if (o_ptr->tval == TV_TOME || o_ptr->tval == TV_UNSTABLE_SCROLL)
			{
				o_ptr->marked = TRUE;
				lite_spot(y, x);
				obvious = TRUE;

				if (o_ptr->tval == TV_UNSTABLE_SCROLL && p_ptr->lev >= 40)
				{
					object_aware(o_ptr);
					object_known(o_ptr);
				}
			}
			break;
		}

			default:
			{
				break;
			}

		}


		/* Attempt to destroy the object */
		if (do_kill)
		{
			/* Damage the object. */
			object_take_hit(o_ptr, dam, note_kill);

			/* Redraw */
			lite_spot(y, x);
		}

		/* Advance to the next one. */
		o_ptr = o_nxt;
	}

	/* Return "Anything seen?" */
	return (obvious);
}



/* Hack to allow deflected projectiles to be attributed to the original attacker */
static int forced_projectile_source_idx = 0;

/*
 * Helper function for "project()" below.
 *
 * Handle a beam/bolt/ball causing damage to a monster.
 *
 * This routine takes a "source monster" (by index) which is mostly used to
 * determine if the player is causing the damage, and a "radius" (see below),
 * which is used to decrease the power of explosions with distance, and a
 * location, via integers which are modified by certain types of attacks
 * (polymorph and teleport being the obvious ones), a default damage, which
 * is modified as needed based on various properties, and finally a "damage
 * type" (see below).
 *
 * Note that this routine can handle "no damage" attacks (like teleport) by
 * taking a "zero" damage, and can even take "parameters" to attacks (like
 * confuse) by accepting a "damage", using it to calculate the effect, and
 * then setting the damage to zero.  Note that the "damage" parameter is
 * divided by the radius, so monsters not at the "epicenter" will not take
 * as much damage (or whatever)...
 *
 * Note that "polymorph" is dangerous, since a failure in "place_monster()"'
 * may result in a dereference of an invalid pointer.  XXX XXX XXX
 *
 * Various messages are produced, and damage is applied.
 *
 * Just "casting" a substance (i.e. plasma) does not make you immune, you must
 * actually be "made" of that substance, or "breathe" big balls of it.
 *
 * We assume that "Plasma" monsters, and "Plasma" breathers, are immune
 * to plasma.
 *
 * We assume "Nether" is an evil, necromantic force, so it doesn't hurt undead,
 * and hurts evil less.  If can breath nether, then it resists it as well.
 *
 * Damage reductions use the following formulas:
 *   Note that "dam = dam * 6 / (randint(6) + 6);"
 *     gives avg damage of .655, ranging from .858 to .500
 *   Note that "dam = dam * 5 / (randint(6) + 6);"
 *     gives avg damage of .544, ranging from .714 to .417
 *   Note that "dam = dam * 4 / (randint(6) + 6);"
 *     gives avg damage of .444, ranging from .556 to .333
 *   Note that "dam = dam * 3 / (randint(6) + 6);"
 *     gives avg damage of .327, ranging from .427 to .250
 *   Note that "dam = dam * 2 / (randint(6) + 6);"
 *     gives something simple.
 *
 * In this function, "result" messages are postponed until the end, where
 * the "note" string is appended to the monster name, if not NULL.  So,
 * to make a spell have "no effect" just set "note" to NULL.  You should
 * also set "notice" to FALSE, or the player will learn what the spell does.
 *
 * We attempt to return "TRUE" if the player saw anything "useful" happen.
 */
static bool project_m(int who, int r, int y, int x, int dam, int typ)
{
	int tmp;

	if (forced_projectile_source_idx) who = forced_projectile_source_idx;

	monster_type *m_ptr;
	monster_race *r_ptr;

	cptr name;

	/* Is the monster "seen"? */
	bool seen = FALSE;

	/* Ancient monsters are immune to everything but get enraged */
	/* We check this early to avoid side effects */
	/* But we need m_ptr first */

	/* Were the effects "obvious" (if seen)? */
	bool obvious = FALSE;

	/* Were the effects "irrelevant"? */
	bool skipped = FALSE;

	/* Polymorph setting (true or false) */
	int do_poly = 0;

	/* Teleport setting (max distance) */
	int do_dist = 0;

	/* Confusion setting (amount to confuse) */
	int do_conf = 0;

	/* Stunning setting (amount to stun) */
	int do_stun = 0;

	/* Sleep amount (amount to sleep) */
	int do_sleep = 0;

	/* Fear amount (amount to fear) */
	int do_fear = 0;

	/* Delete the monster, not kill it. */
	bool do_wipe = FALSE;

	/* Wake up the monster, true/false */
	bool do_wake = FALSE;

	/* Recall monster, boolean. */
	bool do_dist_player = FALSE;

	/* Hold the monster name */
	char m_name[80];

	/* Assume no note */
	cptr note = NULL;

	/* Assume a default death */
	cptr note_dies = " dies.";


	/* Walls protect monsters */
	/* Gag -- ugly hack, kill things through chaos fog. */
	if (!cave_floor_bold(y, x) && cave_feat[y][x] != FEAT_CHAOS_FOG)
		return (FALSE);


	/* No monster here */
	if (!(cave_m_idx[y][x] > 0))
		return (FALSE);

	/* Never affect projector */
	if (cave_m_idx[y][x] == who)
		return (FALSE);


	/* Obtain monster info */
	m_ptr = &m_list[cave_m_idx[y][x]];
	r_ptr = &r_info[m_ptr->r_idx];
	name = (r_name + r_ptr->name);
	if (m_ptr->ml)
		seen = TRUE;

	/* Infighting: smart monster hit by another monster's spell */
	if ((who > 0) && !m_ptr->is_pet)
	{
		monster_type *attacker = &m_list[who];
		if (!attacker->is_pet &&
		    (r_ptr->flags2 & RF2_SMART) &&
		    !(r_ptr->flags2 & RF2_STUPID))
		{
			trigger_infighting(cave_m_idx[y][x], who);
		}
	}

	if ((r_ptr->flags7 & (RF7_ANCIENT)))
	{
		dam = 0;

		/* Don't get mad at detection spells */
		if (typ >= GF_DETECT_DOOR && typ <= GF_DETECT_ANY) return FALSE;
		if (typ == GF_DETECT_GRIDS) return FALSE;

		/* Enrage */
		if (!(m_ptr->mflag & (MFLAG_ANCIENT_ENRAGED)))
		{
			m_ptr->mflag |= (MFLAG_ANCIENT_ENRAGED);
			m_ptr->csleep = 0;
			msg_format("The %s awakens in fury!", r_name + r_ptr->name);
		}
		return FALSE;
	}

	/* Reduce damage by distance */
	dam = (dam + r) / (r + 1);

	/* Pet / Friendly Immunity from player's Psionic Spark */
	if (typ == GF_PSIONIC_SPARK && who <= 0 && (m_ptr->is_pet || (r_ptr->flags3 & RF3_FRIENDLY)))
	{
		dam = 0;
		skipped = TRUE;
	}

	/* Get the monster name (BEFORE polymorphing) */
	monster_desc(m_name, m_ptr, 0);


	/* Some monsters get "destroyed" */
	if ((r_ptr->flags3 & (RF3_DEMON)) || (r_ptr->flags3 & (RF3_UNDEAD)) ||
		(r_ptr->flags2 & (RF2_STUPID)) || (strchr("Evg", r_ptr->d_char)))
	{
		/* Special note at death */
		note_dies = " is destroyed.";
	}




	/* Analyze the damage type */
	switch (typ)
	{

	case GF_NOTHING:
	  {
	    dam = 0;

	    if (seen)
	      obvious = TRUE;
	    break;
	  }
	    
			/* Magic Missile -- pure damage */
		case GF_MISSILE:
		{
			if (seen)
				obvious = TRUE;
			break;
		}

			/* Acid */
		case GF_ACID:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags3 & (RF3_IM_ACID))
			{
				note = " resists a lot.";
				dam /= 9;
				if (seen)
					r_ptr->r_flags3 |= (RF3_IM_ACID);
			}
			break;
		}


			/* Electricity */
		case GF_ELEC:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags3 & (RF3_IM_ELEC))
			{
				note = " resists a lot.";
				dam /= 9;
				if (seen)
					r_ptr->r_flags3 |= (RF3_IM_ELEC);
			}
			break;
		}

			/* Fire damage */
		case GF_FIRE:
		{
			if (seen)
				obvious = TRUE;

			/* Immunity */
			if ((r_ptr->flags4 & RF4_BR_FIRE) || (r_ptr->flags3 & RF3_IM_FIRE))
			{
				note = " is unaffected.";
				dam = 0;
				if (seen)
				{
					if (r_ptr->flags3 & RF3_IM_FIRE) r_ptr->r_flags3 |= (RF3_IM_FIRE);
					if (r_ptr->flags4 & RF4_BR_FIRE) r_ptr->r_flags4 |= (RF4_BR_FIRE);
				}
			}
			/* Vulnerability */
			else if ((r_ptr->flags3 & RF3_HURT_FIRE) ||
					 (r_ptr->d_char == 'M' && (r_ptr->flags3 & RF3_UNDEAD)) ||
					 (r_ptr->d_char == 'I') ||
					 (strchr("j,m", r_ptr->d_char)))
			{
				note = " is consumed by the hungry flames!";
				dam = dam * 3 / 2;
				if (seen && (r_ptr->flags3 & RF3_HURT_FIRE))
					r_ptr->r_flags3 |= RF3_HURT_FIRE;
			}
			/* Resistance/Inert */
			else if ((r_ptr->flags2 & RF2_REGENERATE) || (r_ptr->d_char == 'g'))
			{
				note = NULL; /* Let message_pain handle it */
				dam /= 4;
				if (seen && (r_ptr->flags2 & RF2_REGENERATE))
					r_ptr->r_flags2 |= RF2_REGENERATE;
			}

			if (m_ptr->mflag & MFLAG_OIL_SOAKED)
			{
				if (seen) msg_format("%^s's oil-soaked fur ignites!", m_name);
				note = NULL;
				dam *= 2;
				project(who, 2, m_ptr->fy, m_ptr->fx, dam, GF_FIRE, PROJECT_GRID | PROJECT_ITEM | PROJECT_KILL);
				m_ptr->mflag &= ~(MFLAG_OIL_SOAKED);
			}

			/* Ignite the monster */
			m_ptr->mflag |= MFLAG_ON_FIRE;
			break;
		}

			/* Cold */
		case GF_COLD:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags3 & (RF3_IM_COLD))
			{
				note = " resists a lot.";
				dam /= 9;
				if (seen)
					r_ptr->r_flags3 |= (RF3_IM_COLD);
			}

			if (r_ptr->flags3 & RF3_HURT_COLD)
			{
				note = " is hit hard!";
				dam *= 2;
				if (seen)
					r_ptr->r_flags3 |= RF3_HURT_COLD;
			}
			break;
		}

			/* Poison */
		case GF_POIS:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags3 & (RF3_IM_POIS))
			{
				note = " resists a lot.";
				dam /= 9;
				if (seen)
					r_ptr->r_flags3 |= (RF3_IM_POIS);
			}
			break;
		}

			/* Holy Orb -- hurts Evil */
		case GF_HOLY_ORB:
		case GF_PROT_EVIL:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags3 & (RF3_EVIL))
			{
				dam *= 2;
				note = " is hit hard.";
				if (seen)
					r_ptr->r_flags3 |= (RF3_EVIL);
			}
			break;
		}

			/* Arrow -- XXX no defense */
		case GF_ARROW:
		{
			if (seen)
				obvious = TRUE;
			break;
		}

			/* Plasma -- XXX perhaps check ELEC or FIRE */
		case GF_PLASMA:
		{
			if (seen)
				obvious = TRUE;
			if (prefix(name, "Plasma") || (r_ptr->flags4 & (RF4_BR_PLAS)))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Nether -- see above */
		case GF_NETHER:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags3 & (RF3_UNDEAD))
			{
				note = " is immune.";
				dam = 0;
				if (seen)
					r_ptr->r_flags3 |= (RF3_UNDEAD);
			}
			else if (r_ptr->flags4 & (RF4_BR_NETH))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			else if (r_ptr->flags3 & (RF3_EVIL))
			{
				dam /= 2;
				note = " resists somewhat.";
				if (seen)
					r_ptr->r_flags3 |= (RF3_EVIL);
			}
			break;
		}

			/* Water (acid) damage -- Water spirits/elementals are immune */
		case GF_WATER:
		{
			if (seen)
				obvious = TRUE;
			if ((r_ptr->d_char == 'E') && prefix(name, "W"))
			{
				note = " is immune.";
				dam = 0;
			}
			break;
		}

			/* Cause mutation -- non-chaos breathers get polymorphed. */
		case GF_CAUSE_MUTATION:
		{
			if (!(r_ptr->flags1 & RF1_UNIQUE) &&
				r_ptr->flags4 & RF4_BR_CHAO)
			{

				do_poly = TRUE;
				note = " mutates!";
				dam = 0;

			}
			else
			{
				dam = 0;
				skipped = TRUE;
			}

			break;
		}

			/* Cure mutation -- polymorph and damage chaos breathers. */
		case GF_HEAL_MUTATION:
		{
			if (!(r_ptr->flags1 & RF1_UNIQUE) &&
				r_ptr->flags4 & RF4_BR_CHAO)
			{

				do_poly = TRUE;
				note = " writhes under the power of Order!";

			}
			else
			{
				skipped = TRUE;
				dam = 0;
			}

			break;
		}

			/* Chaos -- Chaos breathers resist */
		case GF_CHAOS:
		{
			if (seen)
				obvious = TRUE;
			/* Start with the assumption that the monster will be
			 * confused.  From GJW -KMW- */
			do_conf = (5 + randint(11) + r) / (r + 1);

			/* Then, factor in special powers.  From GJW -KMW- */
			if ((r_ptr->flags3 & RF3_NO_CONF) ||
				(r_ptr->flags1 & RF1_UNIQUE))
			{
				if (rand_int(100) < 70)
					do_conf = 0;
			}
			if (r_ptr->flags4 & (RF4_BR_CHAO))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			/* 60% chance to attempt polymorph; then monster gets a
			 * saving throw.  Note that the chaos-wielder's level
			 * is irrelevant, as is the damage done.  From GJW -KMW- */
			else
			{
				if (rand_int(100) < 60)
				{
					if (rand_int(3000) > r_ptr->level * r_ptr->level)
						do_poly = TRUE;
				}
			}
			break;
		}

			/* Shards -- Shard breathers resist */
		case GF_SHARD:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags4 & (RF4_BR_SHAR))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Sound -- Sound breathers resist */
		case GF_SOUND:
		{
			if (seen)
				obvious = TRUE;
			do_stun = (10 + randint(15) + r) / (r + 1);
			if (r_ptr->flags4 & (RF4_BR_SOUN))
			{
				note = " resists.";
				dam *= 2;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Confusion */
		case GF_CONFUSION:
		{
			if (seen)
				obvious = TRUE;
			do_conf = (10 + randint(15) + r) / (r + 1);
			if (r_ptr->flags4 & (RF4_BR_CONF))
			{
				note = " resists.";
				dam *= 2;
				dam /= (randint(6) + 6);
			}
			else if (r_ptr->flags3 & (RF3_NO_CONF))
			{
				note = " resists somewhat.";
				dam /= 2;
				do_conf /= 2; /* Can now be confused!  From GJW -KMW- */
			}
			break;
		}

			/* Disenchantment -- Breathers and Disenchanters resist */
		case GF_DISENCHANT:
		{
			if (seen)
				obvious = TRUE;
			if ((r_ptr->flags4 & (RF4_BR_DISE)) || prefix(name, "Disen"))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Nexus -- Breathers and Existers resist */
		case GF_NEXUS:
		{
			if (seen)
				obvious = TRUE;
			if ((r_ptr->flags4 & (RF4_BR_NEXU)) || prefix(name, "Nexus"))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Force */
		case GF_FORCE:
		{
			if (seen)
				obvious = TRUE;
			do_stun = (randint(15) + r) / (r + 1);
			if (r_ptr->flags4 & (RF4_BR_WALL))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Inertia -- breathers resist */
		case GF_INERTIA:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags4 & (RF4_BR_INER))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Time -- breathers resist */
		case GF_TIME:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags4 & (RF4_BR_TIME))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
			}
			break;
		}

			/* Gravity -- breathers resist */
		case GF_GRAVITY:
		{
			if (seen)
				obvious = TRUE;
			do_dist = 10 - (r_ptr->level / 20);	/* From GJW -KMW- */
			if (r_ptr->flags4 & (RF4_BR_GRAV))
			{
				note = " resists.";
				dam *= 3;
				dam /= (randint(6) + 6);
				do_dist = 0;
			}
			break;
		}

			/* Space-time warp */
		case GF_QUAKE:
		{
			if (seen)
				obvious = TRUE;
			if (magik(30))
			{
				note = " holds together!";
				dam = 0;
			}
			note = " is scrambled!";
			note_dies = " disintegrates!";
			break;
		}

			/* Pure damage */
		case GF_MANA:
		{
			if (seen)
				obvious = TRUE;
			break;
		}

			/* Meteor -- powerful magic missile */
		case GF_METEOR:
		{
			if (seen)
				obvious = TRUE;
			break;
		}

			/* Ice -- Cold + Cuts + Stun */
		case GF_ICE:
		{
			if (seen)
				obvious = TRUE;
			do_stun = (randint(15) + 1) / (r + 1);
			if (r_ptr->flags3 & (RF3_IM_COLD))
			{
				note = " resists a lot.";
				dam /= 9;
				if (seen)
					r_ptr->r_flags3 |= (RF3_IM_COLD);
			}

			if (r_ptr->flags3 & RF3_HURT_COLD)
			{
				note = " is hit hard!";
				dam *= 2;
				if (seen)
					r_ptr->r_flags3 |= RF3_HURT_COLD;
			}
			break;
		}


			/* Drain Life */
		case GF_RUINATION:
		case GF_DRAIN:
		{
			if (seen)
				obvious = TRUE;
			if ((r_ptr->flags3 & (RF3_UNDEAD)) ||
				(r_ptr->flags3 & (RF3_DEMON)) ||
				(strchr("Egv", r_ptr->d_char)))
			{
				if (r_ptr->flags3 & (RF3_UNDEAD))
				{
					if (seen)
						r_ptr->r_flags3 |= (RF3_UNDEAD);
				}
				if (r_ptr->flags3 & (RF3_DEMON))
				{
					if (seen)
						r_ptr->r_flags3 |= (RF3_DEMON);
				}
				note = " is unaffected!";
				obvious = FALSE;
				dam = 0;
			}
			break;
		}

			/* Polymorph monster (Use "dam" as "power") */
		case GF_ALTER:
		case GF_POLY:
		{
			if (seen)
				obvious = TRUE;

			/* Attempt to polymorph (see below) */
			do_poly = TRUE;

			/* Powerful monsters can resist */
			if ((r_ptr->flags1 & (RF1_UNIQUE)) ||
				(r_ptr->level > randint((dam - 10) <
						1 ? 1 : (dam - 10)) + 10))
			{
				note = " is unaffected!";
				do_poly = FALSE;
				obvious = FALSE;
			}
			/* No "real" damage */
			dam = 0;

			break;
		}


			/* Clone monsters (Ignore "dam") */
		case GF_CLONE:
		{
			if (seen)
				obvious = TRUE;

			/* Heal fully */
			m_ptr->hp = m_ptr->maxhp;

			/* Speed up */
			if (m_ptr->mspeed < 150)
				m_ptr->mspeed += 10;

			/* Attempt to clone. */
			if (multiply_monster(cave_m_idx[y][x]))
			{
				note = " spawns!";
			}
			/* No "real" damage */
			dam = 0;

			break;
		}


			/* Heal Monster (use "dam" as amount of healing) */
		case GF_HEAL:
		{
			if (seen)
				obvious = TRUE;

			/* Wake up */
			m_ptr->csleep = 0;

			/* Heal */
			m_ptr->hp += dam;

			/* No overflow */
			if (m_ptr->hp > m_ptr->maxhp)
				m_ptr->hp = m_ptr->maxhp;

			/* Redraw (later) if needed */
			if (p_ptr->health_who == cave_m_idx[y][x])
				p_ptr->redraw |= (PR_HEALTH);

			/* Message */
			note = " looks healthier.";

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Speed Monster (Ignore "dam") */
		case GF_SPEED:
		{
			if (seen)
				obvious = TRUE;

			/* Speed up */
			if (m_ptr->mspeed < 150)
				m_ptr->mspeed += 10;
			note = " starts moving faster.";

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Slow Monster (Use "dam" as "power") */
		case GF_SLOW:
		{
			if (seen)
				obvious = TRUE;

			/* Powerful monsters can resist */
			if ((r_ptr->flags1 & (RF1_UNIQUE)) ||
				(r_ptr->level > randint((dam - 10) <
						1 ? 1 : (dam - 10)) + 10))
			{
				note = " is unaffected!";
				obvious = FALSE;
			}
			/* Normal monsters slow down */
			else
			{
				if (m_ptr->mspeed > 60)
					m_ptr->mspeed -= 10;
				note = " starts moving slower.";
			}

			/* No "real" damage */
			dam = 0;
			break;
		}

			/* Awaken. */
		case GF_WAKE:
		{
			if (seen)
				obvious = TRUE;

			note = " awakens!";
			do_sleep = -dam;
			break;
		}

			/* Sleep (Use "dam" as "power") */
		case GF_SLEEP:
		{
			if (seen)
				obvious = TRUE;

			/* Attempt a saving throw */
			if ((r_ptr->flags1 & (RF1_UNIQUE)) ||
				(r_ptr->flags3 & (RF3_NO_SLEEP)) ||
				(r_ptr->level > randint((dam - 10) <
						1 ? 1 : (dam - 10)) + 10))
			{

				/* Memorize a flag */
				if (r_ptr->flags3 & (RF3_NO_SLEEP))
				{
					if (seen)
						r_ptr->r_flags3 |= (RF3_NO_SLEEP);
				}

				/* No obvious effect */
				note = " is unaffected!";
				obvious = FALSE;

			}
			else
			{
				/* Go to sleep (much) later */
				note = " falls asleep!";
				do_sleep = 500;
			}

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Confusion (Use "dam" as "power") */
		case GF_CONF:
		{
			if (seen)
				obvious = TRUE;

			/* Get confused later */
			do_conf = damroll(3, (dam / 2)) + 1;

			/* Attempt a saving throw */
			if ((r_ptr->flags1 & (RF1_UNIQUE)) ||
				(r_ptr->flags3 & (RF3_NO_CONF)) ||
				(r_ptr->level > randint((dam - 10) <
						1 ? 1 : (dam - 10)) + 10))
			{
				/* Memorize a flag */
				if (r_ptr->flags3 & (RF3_NO_CONF))
				{
					if (seen)
						r_ptr->r_flags3 |= (RF3_NO_CONF);
				}
				/* Resist */
				do_conf = 0;

				/* No obvious effect */
				note = " is unaffected!";
				obvious = FALSE;
			}
			/* No "real" damage */
			dam = 0;
			break;
		}



			/* Lite, but only hurts susceptible creatures */
		case GF_LITE_WEAK:
		{
			/* Hurt by light */
			if (r_ptr->flags3 & (RF3_HURT_LITE))
			{
				/* Obvious effect */
				if (seen)
					obvious = TRUE;

				/* Memorize the effects */
				if (seen)
					r_ptr->r_flags3 |= (RF3_HURT_LITE);

				/* Special effect */
				note = " cringes from the light!";
				note_dies = " shrivels away in the light!";
			}
			/* Normally no damage */
			else
			{
				/* No damage */
				dam = 0;
			}

			/* Try to wake up the monster. */
			do_wake = TRUE;

			break;
		}



			/* Lite -- opposite of Dark */
		case GF_LITE:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags4 & (RF4_BR_LITE))
			{
				note = " resists.";
				dam *= 2;
				dam /= (randint(6) + 6);
			}
			else if (r_ptr->flags3 & (RF3_HURT_LITE))
			{
				if (seen)
					r_ptr->r_flags3 |= (RF3_HURT_LITE);
				note = " cringes from the light!";
				note_dies = " shrivels away in the light!";
				dam *= 2;
			}

			/* Try to wake up the monster. */
			do_wake = TRUE;

			break;
		}


			/* Dark -- opposite of Lite */
		case GF_DARK:
		{
			if (seen)
				obvious = TRUE;
			if (r_ptr->flags4 & (RF4_BR_DARK))
			{
				note = " resists.";
				dam *= 2;
				dam /= (randint(6) + 6);
			}
			break;
		}


			/* Stone to Mud */
		case GF_KILL_WALL:
		{
			/* Hurt by rock remover */
			if (r_ptr->flags3 & (RF3_HURT_ROCK))
			{
				/* Notice effect */
				if (seen)
					obvious = TRUE;

				/* Memorize the effects */
				if (seen)
					r_ptr->r_flags3 |= (RF3_HURT_ROCK);

				/* Cute little message */
				note = " loses some skin!";
				note_dies = " dissolves!";
			}
			/* Usually, ignore the effects */
			else
			{
				/* No damage */
				dam = 0;
			}

			break;
		}


			/* Teleport undead (Use "dam" as "power") */
		case GF_AWAY_UNDEAD:
		{
			/* Only affect undead */
			if (r_ptr->flags3 & (RF3_UNDEAD))
			{
				if (seen)
					obvious = TRUE;
				if (seen)
					r_ptr->r_flags3 |= (RF3_UNDEAD);
				do_dist = dam;
			}
			/* Others ignore */
			else
			{
				/* Irrelevant */
				skipped = TRUE;
			}

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Teleport evil (Use "dam" as "power") */
		case GF_AWAY_EVIL:
		{
			/* Only affect undead */
			if (r_ptr->flags3 & (RF3_EVIL))
			{
				if (seen)
					obvious = TRUE;
				if (seen)
					r_ptr->r_flags3 |= (RF3_EVIL);
				do_dist = dam;
			}
			/* Others ignore */
			else
			{
				/* Irrelevant */
				skipped = TRUE;
			}

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Teleport monster (Use "dam" as "power") */
		case GF_AWAY_ALL:
		{
			/* Obvious */
			if (seen)
				obvious = TRUE;

			/* Prepare to teleport */
			do_dist = dam;

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Turn undead (Use "dam" as "power") */
		case GF_TURN_UNDEAD:
		{
			/* Only affect undead */
			if (r_ptr->flags3 & (RF3_UNDEAD))
			{
				/* Learn about type */
				if (seen)
					r_ptr->r_flags3 |= (RF3_UNDEAD);

				/* Obvious */
				if (seen)
					obvious = TRUE;

				/* Apply some fear */
				do_fear = damroll(3, (dam / 2)) + 1;

				/* Attempt a saving throw. Changed by GJW -KMW- */
				if (monster_saves(r_ptr->level, dam))
				{
					/* No obvious effect */
					note = " is unaffected!";
					obvious = FALSE;
					do_fear = 0;
				}
			}
			/* Others ignore */
			else
			{
				/* Irrelevant */
				skipped = TRUE;
			}

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Turn evil (Use "dam" as "power") */
		case GF_TURN_EVIL:
		{
			/* Only affect evil */
			if (r_ptr->flags3 & (RF3_EVIL))
			{
				/* Learn about type */
				if (seen)
					r_ptr->r_flags3 |= (RF3_EVIL);

				/* Obvious */
				if (seen)
					obvious = TRUE;

				/* Apply some fear */
				do_fear = damroll(3, (dam / 2)) + 1;

				/* Attempt a saving throw. Changed by GJW -KMW- */
				if (monster_saves(r_ptr->level, dam))
				{
					/* No obvious effect */
					note = " is unaffected!";
					obvious = FALSE;
					do_fear = 0;
				}
			}
			/* Others ignore */
			else
			{
				/* Irrelevant */
				skipped = TRUE;
			}

			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Turn monster (Use "dam" as "power") */
		case GF_TURN_ALL:
		{
			/* Obvious */
			if (seen)
				obvious = TRUE;

			/* Apply some fear */
			do_fear = damroll(3, (dam / 2)) + 1;

			/* Attempt a saving throw */
			if ((r_ptr->flags1 & (RF1_UNIQUE)) ||
				(r_ptr->flags3 & (RF3_NO_FEAR)) ||
				(r_ptr->level > randint((dam - 10) <
						1 ? 1 : (dam - 10)) + 10))
			{
				/* No obvious effect */
				note = " is unaffected!";
				obvious = FALSE;
				do_fear = 0;
			}
			/* No "real" damage */
			dam = 0;
			break;
		}


			/* Dispel undead */
		case GF_DISP_UNDEAD:
		{
			/* Only affect undead */
			if (r_ptr->flags3 & (RF3_UNDEAD))
			{
				/* Learn about type */
				if (seen)
					r_ptr->r_flags3 |= (RF3_UNDEAD);

				/* Obvious */
				if (seen)
					obvious = TRUE;

				/* Message */
				note = " shudders.";
				note_dies = " dissolves!";
			}
			/* Others ignore */
			else
			{
				/* Irrelevant */
				skipped = TRUE;

				/* No damage */
				dam = 0;
			}

			break;
		}


			/* Dispel evil */
		case GF_BLESS:
		case GF_UNCURSE:
		case GF_HEAVY_UNCURSE:
		case GF_DISP_EVIL:
		{
			/* Only affect evil */
			if (r_ptr->flags3 & (RF3_EVIL))
			{
				/* Learn about type */
				if (seen)
					r_ptr->r_flags3 |= (RF3_EVIL);

				/* Obvious */
				if (seen)
					obvious = TRUE;

				/* Message */
				note = " shudders.";
				note_dies = " dissolves!";
			}
			/* Others ignore */
			else
			{
				/* Irrelevant */
				skipped = TRUE;

				/* No damage */
				dam = 0;
			}

			break;
		}


			/* Dispel monster */
		case GF_DISP_ALL:
		{
			/* Obvious */
			if (seen)
				obvious = TRUE;

			/* Message */
			note = " shudders.";
			note_dies = " dissolves!";

			break;
		}

			/* Brain smashes */
		case GF_BRAIN_SMASH:
		{
			if (seen)
				obvious = TRUE;

			if (randint(100) < r_ptr->level || r_ptr->flags2 & RF2_STUPID
				|| r_ptr->flags2 & RF2_WEIRD_MIND ||
				r_ptr->flags2 & RF2_EMPTY_MIND)
			{
				note = " resists.";
				dam = 0;
			}
			else
			{
				note = " looks stupider.";
				note_dies = " collapses, a mindless husk.";
				do_stun = dam;
				do_conf = dam;
			}
			break;
		}

			/* Mind blast */
		case GF_MIND_BLAST:
		{
			if (seen)
				obvious = TRUE;

			if (randint(100) < r_ptr->level || r_ptr->flags2 & RF2_STUPID
				|| r_ptr->flags2 & RF2_WEIRD_MIND ||
				r_ptr->flags2 & RF2_EMPTY_MIND)
			{
				note = " resists.";
				dam = 0;
			}
			else
			{
				note = " is blasted by psionic energy.";
				note_dies = " collapses, a mindless husk.";
				do_conf = dam;
			}
			break;
		}

		case GF_CHAOS_DESTRUCTION:
		case GF_WORD_OF_DESTRUCTION:
		{
			if (seen)
				obvious = TRUE;

			/* Delete the monster, not kill it. */
			do_wipe = TRUE;
			note = " disintegrates!";
			break;
		}

		case GF_AWAY_ALL_VERT:
		{
			if (seen)
				obvious = TRUE;

			do_wipe = TRUE;

			if (randint(100) < 50 || p_ptr->depth == 0)
			{
				note = " sinks though the floor!";
			}
			else
			{
				note = " rises through the ceiling!";
			}
			break;
		}

		case GF_RECALL:
		{
			if (seen)
				obvious = TRUE;

			do_dist_player = TRUE;
			break;
		}

		case GF_HEAL_FEAR:
		{
			if (seen)
				obvious = TRUE;

			do_fear = -dam;
			dam = 0;
			break;
		}

		case GF_HEAL_STUN:
		{
			if (seen)
				obvious = TRUE;

			do_stun = -dam;
			dam = 0;
			break;
		}

		case GF_HEAL_CONF:
		{
			if (seen)
				obvious = TRUE;

			do_conf = -dam;
			dam = 0;
			break;
		}

		case GF_EARTHQUAKE:
		{
			if (seen)
				obvious = TRUE;

			/* Delete the monster. */
			if (magik(dam))
			{
				do_wipe = TRUE;
				note = " falls into a chasm!";
			}
			else
			{
				skipped = TRUE;
			}
			break;
		}


		case GF_DETECT_MONSTER:
		{
			if (!(r_ptr->flags2 & RF2_INVISIBLE))
			{
				/* Optimize -- Repair flags */
				repair_mflag_mark = repair_mflag_show = TRUE;

				/* Hack -- Detect the monster */
				m_ptr->mflag |= (MFLAG_MARK | MFLAG_SHOW);

				obvious = TRUE;
			}
			dam = 0;
			break;
		}

		case GF_DETECT_INVIS:
		{
			if (r_ptr->flags2 & RF2_INVISIBLE)
			{
				/* Take note that they are invisible */
				r_ptr->r_flags2 |= (RF2_INVISIBLE);

				/* Optimize -- Repair flags */
				repair_mflag_mark = repair_mflag_show = TRUE;

				/* Hack -- Detect the monster */
				m_ptr->mflag |= (MFLAG_MARK | MFLAG_SHOW);

				obvious = TRUE;
			}
			dam = 0;
			break;
		}

		case GF_DETECT_EVIL:
		{
			if (r_ptr->flags2 & RF3_EVIL)
			{
				/* Take note that they are evil */
				r_ptr->r_flags2 |= (RF3_EVIL);

				/* Optimize -- Repair flags */
				repair_mflag_mark = repair_mflag_show = TRUE;

				/* Hack -- Detect the monster */
				m_ptr->mflag |= (MFLAG_MARK | MFLAG_SHOW);

				obvious = TRUE;
			}
			dam = 0;
			break;
		}

		case GF_DETECT_ANY:
		{
			/* Optimize -- Repair flags */
			repair_mflag_mark = repair_mflag_show = TRUE;

			/* Hack -- Detect the monster */
			m_ptr->mflag |= (MFLAG_MARK | MFLAG_SHOW);

			obvious = TRUE;
			dam = 0;
			break;
		}

			/* Probing */
		case GF_IDENT:
		case GF_HEAVY_IDENT:
		case GF_SUPER_IDENT:
		{
			if (seen)
				obvious = TRUE;

			lore_do_probe(cave_m_idx[y][x]);
			dam = 0;
			break;
		}

			/* Genocide */
		case GF_GENOCIDE:
		{
			do_wipe = TRUE;

			/* Take some damage */
			take_hit(randint(4), "the strain of casting Genocide");
			break;
		}

			/* Mass Genocide */
		case GF_MASS_GENOCIDE:
		{
			if (m_ptr->cdis > MAX_SIGHT)
			{
				skipped = TRUE;
				dam = 0;
			}
			else
			{
				do_wipe = TRUE;

				take_hit(randint(3),
					"the strain of casting Mass Genocide");
			}
			break;
		}


			/* Ring of Power. */
		case GF_RING_OF_POWER:
		{
			if (r_ptr->flags1 & RF1_UNIQUE)
			{
				skipped = TRUE;
				dam = 0;
				break;
			}

			if (monster_saves(r_ptr->level, p_ptr->lev))
			{
				note = " resists your evil influence!";
				do_conf = dam;
				do_fear = dam;
				dam = 0;

			}
			else
			{
				maintain_pet_limit();
				note = " bows down to your supreme evilness!";
				m_ptr->is_pet = TRUE;
				dam = 0;
			}
			break;
		}

			/* Imprison soul -- make sure a corpse will be generated at death.
			 * This won't work on uniques. Maybe monsters should be allowed a chance
			 * to resist. Or maybe not - you still have to kill the monster to get
			 * any effect. */
		case GF_SOUL_PRISON:
		{
			dam = 0;

			if (r_ptr->flags1 & RF1_UNIQUE)
			{
				note = " resists!";

			}
			else
			{
				note = " looks duller.";

				m_ptr->mflag |= MFLAG_DROP_CORPSE;
			}
			break;
		}


			/* Drain Life — heal caster for portion of damage dealt (Necromancer) */
			case GF_DRAIN_LIFE:
			{
				int heal_amt = dam / 2;
				if (heal_amt < 1) heal_amt = 1;
				hp_player(heal_amt);
				note_dies = " expires, lifeforce drained.";
				obvious = TRUE;
				break;
			}

			/* Corpse Explosion — damage and detonate if killed (Necromancer) */
			case GF_CORPSE_EXPLOSION:
			{
				/* Apply necrotic damage directly */
				m_ptr->hp -= dam;
				obvious = TRUE;
				/* If killed by this damage, explode */
				if (m_ptr->hp < 0)
				{
					note_dies = " erupts in a shower of bone!";
					/* AoE shard blast */
					project(0, 2, y, x, damroll(5, 10), GF_SHARD,
						PROJECT_KILL);
				}
				else
				{
					note = " shudders.";
				}
				dam = 0; /* Don't apply damage again */
				break;
			}

		/* Telekinetic Toss for Monsters */
		case GF_TELEKINESIS:
		{
			int ny, nx;

			/* If we already threw something in this 'project' call, stop. */
			if (telekinesis_fetched) break;

			/* Destination Phase: The Shove */
			msg_format("You grab %s! Throw where?", m_name);

			/* Use the target_set function to pick a destination */
			if (target_set(TARGET_GRID | TARGET_FREE))
			{
				ny = p_ptr->target_row;
				nx = p_ptr->target_col;

				/* Execute the toss */
				if (telekinetic_toss_aux(y, x, ny, nx, 0, TRUE))
				{
					telekinesis_fetched = TRUE;
					obvious = TRUE;
				}
			}
			else
			{
				/* Player cancelled targeting */
				msg_print("You release your grip.");
				skipped = TRUE;
			}

			dam = 0; /* Grab doesn't do damage; the 'slam' in
		 toss_aux does. */
			break;
		}

		/* Psionic Spark */
		case GF_PSIONIC_SPARK:
		{
			if (seen)
				obvious = TRUE;

			/* Oil Interaction */
			if (m_ptr->mflag & MFLAG_OIL_SOAKED)
			{
				/* Output message: "The oil on the [monster] ignites!" */
				if (seen)
				{
					msg_format("The oil on %s ignites!", m_name);
				}

				/* Add bonus fire damage (suggested: damroll(3, 6)) */
				dam += damroll(3, 6);

				/* Clear the MFLAG_OIL_SOAKED flag */
				m_ptr->mflag &= ~(MFLAG_OIL_SOAKED);
			}

			/* Stun Chance: Implement a 30% chance to add to the monster's m_ptr->stunned value. */
			if (rand_int(100) < 30)
			{
				do_stun = (randint(15) + 1) / (r + 1);
			}

			/* Feedback: Set the note string to " is shocked!" */
			note = " is shocked!";

			break;
		}

		case GF_ECHO_PULSE:
		{
			if ((r_ptr->flags2 & RF2_SMART) || (r_ptr->flags3 & RF3_ANIMAL))
			{
				/* Wake up */
				m_ptr->csleep = 0;
				do_wake = TRUE;

				/* Aggravate/Haste */
				if (m_ptr->mspeed < r_ptr->speed + 10)
					m_ptr->mspeed = r_ptr->speed + 10;

				note = " answers back from the dark.";
				obvious = TRUE;
			}
			dam = 0;
			break;
		}

			/* Default */
		default:
		{
			/* Irrelevant */
			skipped = TRUE;

			/* No damage */
			dam = 0;

			break;
		}
	}





	/* Absolutely no effect */
	if (skipped)
		return (FALSE);

	/* "Unique" monsters cannot be polymorphed */
	if (r_ptr->flags1 & (RF1_UNIQUE))
		do_poly = FALSE;


	/* "Unique" monsters can only be "killed" by the player */
	if (r_ptr->flags1 & (RF1_UNIQUE))
	{
		/* Uniques may only be killed by the player */
		if (who != -1 && dam > m_ptr->hp)
			dam = m_ptr->hp;
	}

	/* Check for death */
	if (dam > m_ptr->hp)
	{
		/* Extract method of death */
		note = note_dies;
	}


	/* Handle deletion. No deletion in the magical arena! */
	if (do_wipe && !(r_ptr->flags1 & RF1_UNIQUE) &&
		p_ptr->inside_special != SPECIAL_MAGIC_ARENA &&
		!(m_ptr->mflag & MFLAG_QUEST))
	{

		if (seen && note)
			msg_format("%^s%s", m_name, note);

		delete_monster_idx(cave_m_idx[y][x]);
		return TRUE;
	}


	/* Handle awakening */
	if (do_wake)
	{
		int chance = 25;

		/* Stupid monsters rarely wake up */
		if (r_ptr->flags2 & (RF2_STUPID))
			chance = 10;

		/* Smart monsters always wake up */
		if (r_ptr->flags2 & (RF2_SMART))
			chance = 100;

		/* Sometimes monsters wake up */
		if (m_ptr->csleep && (rand_int(100) < chance))
		{
			/* Wake up! */
			m_ptr->csleep = 0;

			note = " wakes up!";
		}
	}

	/* Mega-Hack -- Handle "polymorph" -- monsters get a saving throw */
	if (do_poly && (randint(90) > r_ptr->level))
	{
		/* Default -- assume no polymorph */
		note = " is unaffected!";

		/* Pick a "new" monster race */
		tmp = poly_r_idx(m_ptr->r_idx);

		/* Handle polymorh */
		if (tmp != m_ptr->r_idx)
		{
			/* Obvious */
			if (seen)
				obvious = TRUE;

			/* Monster polymorphs */
			note = " changes!";

			/* Note DON'T Turn off the damage! We want poly + damage at the
			 * same time. 
			 * dam = 0; */

			/* "Kill" the "old" monster */
			delete_monster_idx(cave_m_idx[y][x]);

			/* Create a new monster (no groups) */
			place_monster_aux(y, x, tmp, MON_ALLOC_JUST_ONE);

			/* XXX XXX XXX Hack -- Assume success */

			/* Hack -- Get new monster */
			m_ptr = &m_list[cave_m_idx[y][x]];

			/* Hack -- Get new race */
			r_ptr = &r_info[m_ptr->r_idx];
		}
	}

	/* Handle "teleport" */
	if (do_dist)
	{
		/* Obvious */
		if (seen)
			obvious = TRUE;

		/* Message */
		note = " disappears!";

		/* Teleport */
		teleport_away(cave_m_idx[y][x], do_dist);

		/* Hack -- get new location */
		y = m_ptr->fy;
		x = m_ptr->fx;
	}

	/* Handle "teleport to player" */
	if (do_dist_player)
	{
		if (seen)
			obvious = TRUE;

		note = " is yanked towards you!";

		teleport_away_to(cave_m_idx[y][x], p_ptr->py, p_ptr->px);

		/* Hack -- update the new location */
		y = m_ptr->fy;
		x = m_ptr->fx;
	}

	/* Sound and Impact breathers never stun */
	if (do_stun && !(r_ptr->flags4 & (RF4_BR_SOUN)) &&
		!(r_ptr->flags4 & (RF4_BR_WALL)))
	{
		bool is_stunned = FALSE;

		/* Obvious */
		if (seen)
			obvious = TRUE;

		/* Get confused */
		if (m_ptr->stunned)
		{
			tmp = m_ptr->stunned + (do_stun / 2);
			is_stunned = TRUE;
			note = " is more dazed.";
		}
		else
		{
			tmp = do_stun;
			note = " is dazed.";
		}

		if (tmp < 0)
			tmp = 0;
		else if (tmp > 200)
			tmp = 200;

		/* Apply stun */
		m_ptr->stunned = tmp;

		if (is_stunned && !m_ptr->stunned)
		{
			note = " looks less stunned.";
		}
	}

	/* Confusion and Chaos breathers (and sleepers) never confuse */
	if (do_conf && !(r_ptr->flags3 & (RF3_NO_CONF)) &&
		!(r_ptr->flags4 & (RF4_BR_CONF)) &&
		!(r_ptr->flags4 & (RF4_BR_CHAO)))
	{
		bool is_confused = FALSE;

		/* Obvious */
		if (seen)
			obvious = TRUE;

		/* Already partially confused */
		if (m_ptr->confused)
		{
			note = " looks more confused.";
			tmp = m_ptr->confused + (do_conf / 2);
			is_confused = TRUE;
		}
		/* Was not confused */
		else
		{
			tmp = do_conf;
			note = " looks confused.";
		}

		if (tmp < 0)
			tmp = 0;
		else if (tmp > 200)
			tmp = 200;

		/* Apply confusion */
		m_ptr->confused = tmp;

		if (is_confused && !m_ptr->confused)
		{
			note = " looks less confused.";
		}
	}

	/* Fear */
	if (do_fear)
	{
		/* Increase fear */
		tmp = m_ptr->monfear + do_fear;

		if (tmp < 0)
			tmp = 0;
		else if (tmp > 200)
			tmp = 200;

		/* Set fear */
		m_ptr->monfear = 200;
	}

	/* Hack -- handle sleep */
	if (do_sleep < 0)
	{
		m_ptr->csleep -= do_sleep;

		if (m_ptr->csleep < 0)
			m_ptr->csleep = 0;

	}
	else if (do_sleep > 0)
	{
		m_ptr->csleep += do_sleep;
	}


	/* Important -- need a monster to hurt! 
	 * In a few rare cases monsters disappear, i.e. when polymorphing, 
	 * for example.
	 */

	if (!cave_m_idx[y][x])
	{
		lite_spot(y, x);
		return (obvious);
	}

	/* If another monster did the damage, hurt the monster by hand */
	/* Handle the case of pet breathers killing w/ spells correctly */

	if (who > 0 && !m_list[who].is_pet)
	{
		/* Redraw (later) if needed */
		if (p_ptr->health_who == cave_m_idx[y][x])
			p_ptr->redraw |= (PR_HEALTH);

		/* Wake the monster up */
		if (!do_sleep)
			m_ptr->csleep = 0;

		/* Hurt the monster */
		m_ptr->hp -= dam;

		/* Dead monster */
		if (m_ptr->hp < 0)
		{
			/* Generate treasure, etc */
			monster_death(cave_m_idx[y][x]);

			/* Delete the monster */
			delete_monster_idx(cave_m_idx[y][x]);

			/* Give detailed messages if destroyed */
			if (note)
				msg_format("%^s%s", m_name, note);
		}

		/* Damaged monster */
		else
		{
			/* Give detailed messages if visible or destroyed */
			if (note && seen)
				msg_format("%^s%s", m_name, note);

			/* Hack -- Pain message */
			else if (dam > 0 && seen)
				message_pain(cave_m_idx[y][x], dam);
		}
	}

	/* If the player did it, give him experience, check fear */
	else
	{
		bool fear = FALSE;
		bool by_pet = FALSE;
		bool give_exp = TRUE;

		if (who > 0)
			by_pet = TRUE;

		if (who < -1)
			give_exp = FALSE;

		/* Hurt the monster, check for fear and death */
		if (mon_take_hit(cave_m_idx[y][x], dam, &fear, note_dies, give_exp,
				by_pet))
		{
			/* Dead monster */
		}

		/* Damaged monster */
		else
		{
			/* Give detailed messages if visible or destroyed */
			if (note && seen)
				msg_format("%^s%s", m_name, note);

			/* Hack -- Pain message */
			else if (dam > 0 && seen)
				message_pain(cave_m_idx[y][x], dam);

			/* Take note */
			if ((fear || do_fear) && (m_ptr->ml))
			{
				/* Sound */
				sound(SOUND_FLEE);

				/* Message */
				msg_format("%^s flees in terror!", m_name);
			}

			/* Pet care. */
			if (dam > 0 && m_ptr->is_pet && !by_pet && give_exp)
			{
				hostile_monsters(cave_m_idx[y][x]);
			}
		}
	}

	/* Verify this code XXX XXX XXX */

	/* Update the monster */
	update_mon(cave_m_idx[y][x], FALSE);

	/* Redraw the monster grid */
	lite_spot(y, x);


	/* Update monster recall window */
	if (p_ptr->monster_race_idx == m_ptr->r_idx)
	{
		/* Window stuff */
		p_ptr->window |= (PW_MONSTER);
	}

	/* Track it */
	project_m_n++;
	project_m_x = x;
	project_m_y = y;


	/* Return "Anything seen?" */
	return (obvious);
}






/*
 * Helper function for "project()" below.
 *
 * Handle a beam/bolt/ball causing damage to the player.
 *
 * This routine takes a "source monster" (by index), a "distance", a default
 * "damage", and a "damage type".  See "project_m()" above.
 *
 * If "rad" is non-zero, then the blast was centered elsewhere, and the damage
 * is reduced (see "project_m()" above).  This can happen if a monster breathes
 * at the player and hits a wall instead.
 *
 * We return "TRUE" if any "obvious" effects were observed.  XXX XXX Actually,
 * we just assume that the effects were obvious, for historical reasons.
 *
 * Changed this to allow attacks from gods.
 *
 */
static bool project_p(int who, int r, int y, int x, int dam, int typ)
{
	int k = 0;

	/* Hack -- assume obvious */
	bool obvious = TRUE;

	/* Player blind-ness */
	bool blind = (p_ptr->blind ? TRUE : FALSE);

	/* Player needs a "description" (he is blind) */
	bool fuzzy = FALSE;

	/* Source monster */
	monster_type *m_ptr = NULL;

	/* Monster name (for attacks) */
	char m_name[80] = "something strange";

	/* Monster name (for damage) */
	char killer[80] = "something strange";

	/* Hack -- messages */
	cptr act = NULL;


	/* No player here */
	if (!(cave_m_idx[y][x] < 0))
		return (FALSE);

	/* Never affect projector */
	if (cave_m_idx[y][x] == who)
		return (FALSE);

	/* Track attacks by enemies */
	if (who > 0 && !m_list[who].is_pet)
	{
		p_ptr->last_attacked_turn = turn;
	}

	/* Psionic Deflection for Mutant Corrupted */
	if ((who > 0) && (p_ptr->prace == RACE_MUTANT) && (p_ptr->pclass == CLASS_CORRUPTED))
	{
		monster_type *m_ptr = &m_list[who];
		monster_race *r_ptr = &r_info[m_ptr->r_idx];

		/* Check: (Intelligence + Player Level) vs (Monster Level) */
		/* Added some randomness to the check */
		if ((p_ptr->stat_use[A_INT] + p_ptr->lev) > (r_ptr->level + randint(20)))
		{
			int dir;
			int dirs[3];
			int tx, ty;

			msg_print("You deflect the attack with your mind!");

			/* Calculate direction back to source */
			dir = motion_dir(y, x, m_ptr->fy, m_ptr->fx);

			/* Default to "back at source" */
			dirs[0] = dir;
			dirs[1] = dir;
			dirs[2] = dir;

			/* Calculate adjacent directions (approximate) */
			/* Cycle: 1 2 3 6 9 8 7 4 */
			if (dir > 0)
			{
				/* Brute force adjacency */
				switch (dir)
				{
					case 8: dirs[1] = 7; dirs[2] = 9; break;
					case 9: dirs[1] = 8; dirs[2] = 6; break;
					case 6: dirs[1] = 9; dirs[2] = 3; break;
					case 3: dirs[1] = 6; dirs[2] = 2; break;
					case 2: dirs[1] = 3; dirs[2] = 1; break;
					case 1: dirs[1] = 2; dirs[2] = 4; break;
					case 4: dirs[1] = 1; dirs[2] = 7; break;
					case 7: dirs[1] = 4; dirs[2] = 8; break;
				}
			}

			/* Pick one randomly */
			dir = dirs[rand_int(3)];

			/* Fire the deflected projectile */
			/* We use '-1' as who (player) to avoid hurting self, but we want to hit monsters */
			/* Use PROJECT_STOP | PROJECT_KILL | PROJECT_GRID | PROJECT_ITEM */

			/* Fire beam/bolt from player position */
			/* Note: we need to use a function that starts at player and goes in 'dir' */
			/* project_hook uses p_ptr->py/px and ddy[dir]/ddx[dir] */

			/* We can call project directly but we need target coordinates */
			/* Let's compute target 99 grids away in dir */

			if (dir > 0 && dir < 10 && dir != 5) {
				tx = p_ptr->px + 99 * ddx[dir];
				ty = p_ptr->py + 99 * ddy[dir];

				forced_projectile_source_idx = who;
				project(-1, 0, ty, tx, dam, typ, PROJECT_STOP | PROJECT_KILL | PROJECT_GRID | PROJECT_ITEM);
				forced_projectile_source_idx = 0;
			}

			return (TRUE);
		}
	}


	/* XXX XXX XXX */
	/* Limit maximum damage */

	/* Reduce damage by distance */
	dam = (dam + r) / (r + 1);


	/* If the player is blind, be more descriptive */
	if (blind)
		fuzzy = TRUE;

	/* Did ``God'' do it? */
	if (who >= -99 && who <= -1)
	{
		byte god = who + 99;

		sprintf(killer, "%s, God%s of %s", deity_info[god].name,
			(deity_info[god].female ? "dess" : ""),
			deity_info[god].god_of);

	}
	else if (who == -100)
	{
		char foo[80];

		strcpy(killer, "an explosion of ");
		describe_attack(typ, foo);
		strcat(killer, foo);
	}
	else
	{

		/* Get the source monster */
		m_ptr = &m_list[who];

		/* Get the monster name */
		monster_desc(m_name, m_ptr, 0);

		/* Get the monster's real name */
		monster_desc(killer, m_ptr, 0x88);
	}


	/* Analyze the damage */
	switch (typ)
	{

	case GF_NOTHING:
	  {
	    if (fuzzy) {
	      msg_print("You feel something.");
	    }
	    break;
	  }


			/* Standard damage -- hurts inventory too */
		case GF_ACID:
		{
			if (fuzzy)
				msg_print("You are hit by acid!");
			acid_dam(dam, killer);
			break;
		}

			/* Standard damage -- hurts inventory too */
		case GF_FIRE:
		{
			if (fuzzy)
				msg_print("You are hit by fire!");
			fire_dam(dam, killer);

			break;
		}

			/* Standard damage -- hurts inventory too */
		case GF_COLD:
		{
			if (fuzzy)
				msg_print("You are hit by cold!");
			cold_dam(dam, killer);
			break;
		}

			/* Standard damage -- hurts inventory too */
		case GF_ELEC:
		{
			if (fuzzy)
				msg_print("You are hit by lightning!");
			elec_dam(dam, killer);
			break;
		}

			/* Standard damage -- also poisons player */
		case GF_POIS:
		{
			if (fuzzy)
				msg_print("You are hit by poison!");
			if (p_ptr->resist_pois)
				dam = (dam + 2) / 3;
			if (p_ptr->oppose_pois)
				dam = (dam + 2) / 3;
			take_hit(dam, killer);
			if (!(p_ptr->resist_pois || p_ptr->oppose_pois))
			{
				(void) set_poisoned(p_ptr->poisoned + rand_int(dam) + 10);
			}
			break;
		}

			/* Standard damage */
		case GF_MISSILE:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			take_hit(dam, killer);
			break;
		}

			/* Holy Orb -- Player only takes partial damage */
		case GF_HOLY_ORB:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			dam /= 2;
			take_hit(dam, killer);
			break;
		}

			/* Arrow -- XXX no dodging */
		case GF_ARROW:
		{
			if (fuzzy)
				msg_print("You are hit by something sharp!");
			take_hit(dam, killer);
			break;
		}

			/* Plasma -- XXX No resist */
		case GF_PLASMA:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			take_hit(dam, killer);
			if (!p_ptr->resist_sound)
			{
				int k = (randint((dam > 40) ? 35 : (dam * 3 / 4 + 5)));

				(void) set_stun(p_ptr->stun + k);
			}
			break;
		}

			/* Nether -- drain experience */
		case GF_NETHER:
		{
			if (fuzzy)
				msg_print("You are hit by something strange!");
			if (p_ptr->resist_nethr)
			{
				dam *= 6;
				dam /= (randint(6) + 6);
			}
			else
			{
				if (p_ptr->hold_life && (rand_int(100) < 75))
				{
					msg_print("You keep hold of your life force!");
				}
				else if (p_ptr->hold_life)
				{
					mprint(MSG_WARNING,
						"You feel your life slipping away!");
					lose_exp(200 + (p_ptr->exp / 1000) * MON_DRAIN_LIFE);
				}
				else
				{
					mprint(MSG_WARNING,
						"You feel your life draining away!");
					lose_exp(200 + (p_ptr->exp / 100) * MON_DRAIN_LIFE);
				}
			}
			apply_weird_damage(dam, killer);
			break;
		}

			/* Water -- stun/confuse */
		case GF_WATER:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			if (!p_ptr->resist_sound)
			{
				(void) set_stun(p_ptr->stun + randint(40));
			}
			if (!p_ptr->resist_confu)
			{
				(void) set_confused(p_ptr->confused + randint(5) + 5);
			}
			take_hit(dam, killer);
			break;
		}

			/* Chaos -- many effects */
		case GF_CHAOS:
		{
			if (fuzzy)
				msg_print("You are hit by something strange!");

			if (p_ptr->resist_chaos)
			{
				dam *= 6;
				dam /= (randint(6) + 6);
			}

			if (!p_ptr->resist_confu)
			{
				(void) set_confused(p_ptr->confused + rand_int(20) + 10);
			}

			if (!p_ptr->resist_chaos)
			{
				(void) set_image(p_ptr->image + randint(10));

				if (rand_int(2))
				{
					mprint(MSG_WARNING, "Your body mutates!");
					generate_mutation(FALSE);
				}
			}

			if (!p_ptr->resist_nethr && !p_ptr->resist_chaos)
			{
				if (p_ptr->hold_life && (rand_int(100) < 75))
				{
					msg_print("You keep hold of your life force!");
				}
				else if (p_ptr->hold_life)
				{
					mprint(MSG_WARNING,
						"You feel your life slipping away!");
					lose_exp(500 + (p_ptr->exp / 1000) * MON_DRAIN_LIFE);
				}
				else
				{
					mprint(MSG_WARNING,
						"You feel your life draining away!");
					lose_exp(5000 + (p_ptr->exp / 100) * MON_DRAIN_LIFE);
				}
			}

			apply_weird_damage(dam, killer);
			break;
		}

			/* Shards -- mostly cutting */
		case GF_SHARD:
		{
			if (fuzzy)
				msg_print("You are hit by something sharp!");
			if (p_ptr->resist_shard)
			{
				dam *= 6;
				dam /= (randint(6) + 6);
			}
			else
			{
				(void) set_cut(p_ptr->cut + dam);
			}
			take_hit(dam, killer);
			break;
		}

			/* Sound -- mostly stunning */
		case GF_SOUND:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			if (p_ptr->resist_sound)
			{
				dam *= 5;
				dam /= (randint(6) + 6);
			}
			else
			{
				int k = (randint((dam > 90) ? 35 : (dam / 3 + 5)));

				(void) set_stun(p_ptr->stun + k);
			}
			take_hit(dam, killer);
			break;
		}

			/* Pure confusion */
		case GF_CONFUSION:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			if (p_ptr->resist_confu)
			{
				dam *= 5;
				dam /= (randint(6) + 6);
			}
			if (!p_ptr->resist_confu && rand_int(100) >= p_ptr->skill_sav)
			{
				(void) set_confused(p_ptr->confused + randint(20) + 10);
			}
			take_hit(dam, killer);
			break;
		}

			/* Disenchantment -- see above */
		case GF_DISENCHANT:
		{
			if (fuzzy)
				msg_print("You are hit by something strange!");
			if (p_ptr->resist_disen)
			{
				dam *= 6;
				dam /= (randint(6) + 6);
			}
			else
			{
				(void) apply_disenchant(0);
			}
			take_hit(dam, killer);
			break;
		}

			/* Nexus -- see above */
		case GF_NEXUS:
		{
			if (fuzzy)
				msg_print("You are hit by something strange!");
			if (p_ptr->resist_nexus)
			{
				dam *= 6;
				dam /= (randint(6) + 6);
			}
			else
			{
				if (who < 0)
					break;
				apply_nexus(m_ptr);
			}
			apply_weird_damage(dam, killer);
			break;
		}

			/* Force -- mostly stun */
		case GF_FORCE:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			if (!p_ptr->resist_sound)
			{
				(void) set_stun(p_ptr->stun + randint(20));
			}
			take_hit(dam, killer);
			break;
		}

			/* Inertia -- slowness */
		case GF_INERTIA:
		{
			if (fuzzy)
				msg_print("You are hit by something strange!");
			(void) set_slow(p_ptr->slow + rand_int(4) + 4);
			take_hit(dam, killer);
			break;
		}

		case GF_LITE_WEAK:
		{
			if (dam && p_ptr->hates_light)
			{
				mprint(MSG_TEMP, "The cruel light scorches your skin!");
				take_hit(dam, killer);
			}
			else
			{
				dam = 0;
			}
			break;
		}


			/* Lite -- blinding */
		case GF_LITE:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			if (p_ptr->resist_lite)
			{
				dam *= 4;
				dam /= (randint(6) + 6);
			}
			else if (!blind && !p_ptr->resist_blind)
			{
				(void) set_blind(p_ptr->blind + randint(5) + 2);
			}

			if (dam && p_ptr->hates_light)
			{
				mprint(MSG_TEMP, "The cruel light scorches your skin!");
				dam *= 2;
			}

			take_hit(dam, killer);
			break;
		}

			/* Dark -- blinding */
		case GF_DARK:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			if (p_ptr->resist_dark || rand_int(100) < p_ptr->skill_sav)
			{
				dam *= 4;
				dam /= (randint(6) + 6);
			}
			else if (!blind && !p_ptr->resist_blind)
			{
				(void) set_blind(p_ptr->blind + randint(5) + 2);
			}
			take_hit(dam, killer);
			break;
		}

			/* Time -- bolt fewer effects XXX */
		case GF_TIME:
		{
			if (fuzzy)
				msg_print("You are hit by something strange!");

			switch (randint(10))
			{
				case 1:
				case 2:
				case 3:
				case 4:
				case 5:
				{
					mprint(MSG_URGENT, "You feel life has clocked back.");
					lose_exp(100 + (p_ptr->exp / 100) * MON_DRAIN_LIFE);
					break;
				}

				case 6:
				case 7:
				case 8:
				case 9:
				{
					switch (randint(6))
					{
						case 1:
							k = A_STR;
							act = "strong";
							break;
						case 2:
							k = A_INT;
							act = "bright";
							break;
						case 3:
							k = A_WIS;
							act = "wise";
							break;
						case 4:
							k = A_DEX;
							act = "agile";
							break;
						case 5:
							k = A_CON;
							act = "hale";
							break;
						case 6:
							k = A_CHR;
							act = "beautiful";
							break;
					}

					mformat(MSG_URGENT,
						"You're not as %s as you used to be...", act);

					p_ptr->stat_cur[k] = (p_ptr->stat_cur[k] * 3) / 4;
					if (p_ptr->stat_cur[k] < 3)
						p_ptr->stat_cur[k] = 3;
					p_ptr->update |= (PU_BONUS);
					break;
				}

				case 10:
				{
					mprint(MSG_URGENT,
						"You're not as powerful as you used to be...");

					for (k = 0; k < 6; k++)
					{
						p_ptr->stat_cur[k] = (p_ptr->stat_cur[k] * 3) / 4;
						if (p_ptr->stat_cur[k] < 3)
							p_ptr->stat_cur[k] = 3;
					}
					p_ptr->update |= (PU_BONUS);
					break;
				}
			}
			apply_weird_damage(dam, killer);
			break;
		}

			/* Gravity -- stun plus slowness plus teleport */
		case GF_GRAVITY:
		{
			if (fuzzy)
				msg_print("You are hit by something strange!");
			msg_print("Gravity warps around you.");
			teleport_player(5);
			(void) set_slow(p_ptr->slow + rand_int(4) + 4);
			if (!p_ptr->resist_sound)
			{
				int k = (randint((dam > 90) ? 35 : (dam / 3 + 5)));

				(void) set_stun(p_ptr->stun + k);
			}
			take_hit(dam, killer);
			break;
		}

			/* Space-time warp */
		case GF_QUAKE:
		{
			if (magik(70))
			{
				mprint(MSG_WARNING,
					"The molecules of your body scramble!");
				apply_weird_damage(dam, killer);
			}
			break;
		}

			/* Pure damage */
		case GF_MANA:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			take_hit(dam, killer);
			break;
		}

			/* Pure damage */
		case GF_METEOR:
		{
			if (fuzzy)
				msg_print("You are hit by something!");
			take_hit(dam, killer);
			break;
		}

			/* Ice -- cold plus stun plus cuts */
		case GF_ICE:
		{
			if (fuzzy)
				msg_print("You are hit by something sharp!");
			cold_dam(dam, killer);
			if (!p_ptr->resist_shard)
			{
				(void) set_cut(p_ptr->cut + damroll(5, 8));
			}
			if (!p_ptr->resist_sound)
			{
				(void) set_stun(p_ptr->stun + randint(15));
			}
			break;
		}

		case GF_BRAIN_SMASH:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You feel your brain melt!");

			if (who > 0 && m_ptr)
			{
				monster_race *r_ptr = &r_info[m_ptr->r_idx];
				int m_int = r_ptr->level;
				if (r_ptr->flags2 & RF2_SMART) m_int += 10;
				if (r_ptr->flags2 & RF2_STUPID) m_int -= 10;

				if (m_int < p_ptr->stat_use[A_INT] - 5)
				{
					dam /= 4;
					msg_format("The %s tries to be profound, but you are merely bored.", m_name);
				}
			}

			if (rand_int(100) < p_ptr->skill_sav)
			{
				msg_print("You resist the effects!");
			}
			else
			{
				take_sanity_hit(dam, killer);

				if (!p_ptr->resist_blind)
				{
					(void) set_blind(p_ptr->blind + 8 + rand_int(8));
				}
				if (!p_ptr->resist_confu)
				{
					(void) set_confused(p_ptr->confused + rand_int(4) + 4);
				}
				if (!p_ptr->free_act)
				{
					(void) set_paralyzed(p_ptr->paralyzed + rand_int(4) +
						4);
				}
				(void) set_slow(p_ptr->slow + rand_int(4) + 4);
			}

			break;
		}

		case GF_MIND_BLAST:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are blasted by psionic energy!");

			if (who > 0 && m_ptr)
			{
				monster_race *r_ptr = &r_info[m_ptr->r_idx];
				int m_int = r_ptr->level;
				if (r_ptr->flags2 & RF2_SMART) m_int += 10;
				if (r_ptr->flags2 & RF2_STUPID) m_int -= 10;

				if (m_int < p_ptr->stat_use[A_INT] - 5)
				{
					dam /= 4;
					msg_format("The %s tries to be profound, but you are merely bored.", m_name);
				}
			}

			if (rand_int(100) < p_ptr->skill_sav)
			{
				msg_print("You resist the effects!");
			}
			else
			{
				take_sanity_hit(dam, killer);

				if (!p_ptr->resist_confu)
				{
					(void) set_confused(p_ptr->confused + rand_int(4) + 4);
				}
			}

			break;
		}

		case GF_AWAY_ALL_VERT:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You have a wrenching sensation.");

			teleport_player_level();
			break;
		}

		case GF_RECALL:
		{
            if (p_ptr->inside_special == SPECIAL_DREAM) {
                msg_print("The dream holds you fast!");
                break;
            }

			if (p_ptr->word_recall == 0)
			{
				p_ptr->word_recall = dam;
				mprint(MSG_BONUS, "The air about you becomes charged...");
			}
			else
			{
				p_ptr->word_recall = 0;
				msg_print("A tension leaves the air around you...");
			}
			break;
		}

		case GF_HEAL:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating!");
			(void) hp_player(dam);
			break;
		}

		case GF_HEAL_INSANITY:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating!");
			heal_insanity(dam);
			break;
		}

		case GF_CAUSE_INSANITY:
		{
			mprint(MSG_WARNING, "Your brain feels like it's rotting!");

			if (who > 0 && m_ptr)
			{
				monster_race *r_ptr = &r_info[m_ptr->r_idx];
				int m_int = r_ptr->level;
				if (r_ptr->flags2 & RF2_SMART) m_int += 10;
				if (r_ptr->flags2 & RF2_STUPID) m_int -= 10;

				if (m_int < p_ptr->stat_use[A_INT] - 5)
				{
					dam /= 4;
					msg_format("The %s tries to be profound, but you are merely bored.", m_name);
				}
			}

			take_sanity_hit(dam, killer);
			break;
		}

		case GF_CAUSE_HALLUC:
		{
			set_image(p_ptr->image + dam);
			break;
		}

		case GF_HEAL_HALLUC:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_image(p_ptr->image - dam);
			break;
		}

		case GF_HEAL_FEAR:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_afraid(p_ptr->afraid - dam);
			break;
		}

		case GF_CAUSE_FEAR:
		{
			if (fuzzy)
				mprint(MSG_WARNING,
					"You are hit by something very scary!");

			set_afraid(p_ptr->afraid + dam);
			break;
		}

		case GF_HEAL_CUT:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_cut(p_ptr->cut - dam);
			break;
		}

		case GF_CAUSE_CUT:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something sharp.");

			set_cut(p_ptr->cut + dam);
			break;
		}

		case GF_HEAL_STUN:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_stun(p_ptr->stun - dam);
			break;
		}

		case GF_CAUSE_STUN:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			set_stun(p_ptr->stun + dam);
			break;
		}

		case GF_HEAL_POISON:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_poisoned(p_ptr->poisoned - dam);
			break;
		}

		case GF_CAUSE_POISON:
		{
			if (fuzzy)
				mprint(MSG_WARNING,
					"You are hit by something disgustingly slimy.");

			set_poisoned(p_ptr->poisoned + dam);
			break;
		}

		case GF_HEAL_CONF:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_confused(p_ptr->confused - dam);
			break;
		}

		case GF_CAUSE_CONF:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something confusing.");

			set_confused(p_ptr->confused + dam);
			break;
		}

		case GF_HEAL_BLIND:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_blind(p_ptr->blind - dam);
			break;
		}

		case GF_CAUSE_BLIND:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			set_blind(p_ptr->blind + dam);
			break;
		}

		case GF_HEAL_DEX:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			do_res_stat(A_DEX);
			break;
		}

		case GF_HEAL_CHR:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			do_res_stat(A_CHR);
			break;
		}

		case GF_HEAL_STR:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			do_res_stat(A_STR);
			break;
		}

		case GF_HEAL_CON:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			do_res_stat(A_CON);
			break;
		}

		case GF_HEAL_WIS:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			do_res_stat(A_WIS);
			break;
		}

		case GF_HEAL_INT:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			do_res_stat(A_INT);
			break;
		}





		case GF_DEC_DEX:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			do_dec_stat(A_DEX);
			break;
		}

		case GF_DEC_CHR:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			do_dec_stat(A_CHR);
			break;
		}

		case GF_DEC_STR:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			do_dec_stat(A_STR);
			break;
		}

		case GF_DEC_CON:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			do_dec_stat(A_CON);
			break;
		}

		case GF_DEC_WIS:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			do_dec_stat(A_WIS);
			break;
		}

		case GF_DEC_INT:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			do_dec_stat(A_INT);
			break;
		}



		case GF_INC_STR:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating.");

			do_inc_stat(A_STR);
			break;
		}

		case GF_INC_CON:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating.");

			do_inc_stat(A_CON);
			break;
		}

		case GF_INC_WIS:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating.");

			do_inc_stat(A_WIS);
			break;
		}

		case GF_INC_DEX:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating.");

			do_inc_stat(A_DEX);
			break;
		}

		case GF_INC_INT:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating.");

			do_inc_stat(A_INT);
			break;
		}

		case GF_INC_CHR:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating.");

			do_inc_stat(A_CHR);
			break;
		}



		case GF_HEAL_LIFE:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			restore_level();
			break;
		}

		case GF_HEAL_MUTATION:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			remove_mutation();
			break;
		}

		case GF_CAUSE_MUTATION:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something!");

			mprint(MSG_WARNING, "Your body mutates!");
			generate_mutation(FALSE);
			break;
		}

		case GF_SHIELD:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_shield(p_ptr->shield + dam);
			break;
		}

		case GF_HEROISM:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_hero(p_ptr->hero + dam);
			break;
		}

		case GF_LICH_FORM:
		{
			int dur = dam > 0 ? dam : 50 + p_ptr->lev * 3;
			msg_print("Your flesh withers! You become a lich!");
			set_hero(p_ptr->hero + dur);
			set_shero(p_ptr->shero + dur);
			set_shield(p_ptr->shield + dur);
			set_poisoned(0);
			set_blind(0);
			set_confused(0);
			set_afraid(0);
			break;
		}

		case GF_BERSERK:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_shero(p_ptr->shero + dam);
			break;
		}

		case GF_BLESS:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			set_blessed(p_ptr->blessed + dam);
			break;
		}

		case GF_PROT_EVIL:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_protevil(p_ptr->protevil + dam);
			break;
		}

		case GF_FOOD:
		{
			set_food(p_ptr->food + dam);
			break;
		}

		case GF_MINUS_FOOD:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by something.");

			set_food(p_ptr->food - dam);
			break;
		}

		case GF_INFRA:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_tim_infra(p_ptr->tim_infra + dam);
			break;
		}

		case GF_SEE_INVIS:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_tim_invis(p_ptr->tim_invis + dam);
			break;
		}

		case GF_TRANSMUTE:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "Your skin starts tingling.");

			transmute_spell(FALSE);
			break;
		}

		case GF_HEAVY_TRANSMUTE:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "Your skin starts tingling.");

			transmute_spell(TRUE);
			break;
		}


		case GF_UNCURSE:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			remove_curse();
			break;
		}

		case GF_CURSE_ARMOR:
		{
			if (fuzzy)
				mprint(MSG_WARNING,
					"You are hit by something very dangerous!");

			curse_armor();
			break;
		}

		case GF_CURSE_WEAPON:
		{
			if (fuzzy)
				mprint(MSG_WARNING,
					"You are hit by something very dangerous!");

			curse_weapon();
			break;
		}

		case GF_HEAVY_UNCURSE:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something soothing.");

			remove_all_curse();
			break;
		}

		case GF_RECHARGE:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			recharge(dam);
			break;
		}

		case GF_IDENT:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			ident_spell();
			break;
		}

		case GF_HEAVY_IDENT:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			identify_fully();
			break;
		}

		case GF_SUPER_IDENT:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			self_knowledge();
			break;
		}

		case GF_RES_FIRE:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_oppose_fire(p_ptr->oppose_fire + dam);
			break;
		}

		case GF_RES_COLD:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_oppose_cold(p_ptr->oppose_cold + dam);
			break;
		}

		case GF_RES_ELEC:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_oppose_elec(p_ptr->oppose_elec + dam);
			break;
		}

		case GF_RES_ACID:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_oppose_acid(p_ptr->oppose_acid + dam);
			break;
		}

		case GF_RES_POIS:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			set_oppose_pois(p_ptr->oppose_pois + dam);
			break;
		}

			/* Mass Genocide -- Kill the player, tee hee hee... */
		case GF_MASS_GENOCIDE:
		{
			mformat(MSG_DEADLY, "Your life essence is snuffed...");

			/* Commit suicide */
			p_ptr->is_dead = TRUE;

			/* Stop playing */
			p_ptr->playing = FALSE;

			/* Leaving */
			p_ptr->leaving = TRUE;

			/* Cause of death */
			strcpy(p_ptr->died_from, "Liquid Death");
			break;
		}

		case GF_ENCHANT_TO_HIT:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			enchant_spell(dam, 0, 0);
			break;
		}

		case GF_ENCHANT_TO_DAM:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			enchant_spell(0, dam, 0);
			break;
		}

		case GF_ENCHANT_AC:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			enchant_spell(0, 0, dam);
			break;
		}

		case GF_ENCHANT_EGO_ITEM:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			enchant_spell2(dam, ENCH_MAKE_EGO);
			break;
		}

		case GF_ENCHANT_ARTIFACT:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			enchant_spell2(dam, ENCH_MAKE_ART);
			break;
		}

		case GF_BRAND_AMMO:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			brand_ammo(0, 0);
			break;
		}

		case GF_BRAND_WEAPON:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something.");

			brand_weapon();
			break;
		}

		case GF_ALTER:
		{
			msg_print("The world changes!");
			p_ptr->leaving = TRUE;
			break;
		}

		case GF_SPEED:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something!");
			(void) set_fast(p_ptr->fast + dam);
			break;
		}

		case GF_SLOW:
		{
			if (fuzzy)
				msg_print("You are hit by something slow!");

			if (!p_ptr->free_act || rand_int(100) >= p_ptr->skill_sav)
			{
				(void) set_slow(p_ptr->slow + dam);
			}
			break;
		}

		case GF_SLEEP:
		{
			if (p_ptr->free_act)
				break;
			if (fuzzy)
				msg_print("You fall asleep!");

			if (!p_ptr->free_act || rand_int(100) >= p_ptr->skill_sav)
			{
				set_paralyzed(p_ptr->paralyzed + dam);
			}
			break;
		}

		case GF_AWAY_ALL:
		{
			if (fuzzy)
				msg_print("You are hit by something very fast!");

			teleport_player(dam);
			break;
		}

		case GF_DISP_ALL:
		{
			if (fuzzy)
				msg_print("You are hit by holy chants!");

			if (rand_int(100) < p_ptr->skill_sav)
			{
				msg_print("You resist the effects!");
			}
			else
			{
				take_hit(dam, killer);
			}
			break;
		}

		case GF_TURN_ALL:
		{
			if (fuzzy)
				msg_print("You hear some very scary noises!");

			if (p_ptr->resist_fear)
			{
				msg_print("You refuse to be frightened.");
			}
			else if (rand_int(100) < p_ptr->skill_sav)
			{
				msg_print("You refuse to be frightened.");
			}
			else
			{
				(void) set_afraid(p_ptr->afraid + dam);
			}
			break;
		}


		case GF_CHAOS_DESTRUCTION:
		case GF_WORD_OF_DESTRUCTION:
		{
			/* Message if not blind */
			if (!fuzzy)
				mprint(MSG_WARNING, "There is a searing blast of light!");

			/* Blind the player */
			if (!p_ptr->resist_blind && !p_ptr->resist_lite)
			{
				/* Become blind */
				(void) set_blind(p_ptr->blind + 10 + randint(10));
			}
			break;
		}

		case GF_EARTHQUAKE:
		{
			int foo = randint(3);

			switch (foo)
			{
				case 1:
					mprint(MSG_WARNING,
						"The cave quakes!  You are pummeled with debris!");
					break;

				case 2:
					mprint(MSG_WARNING,
						"The cave floor twists in an unnatural way!");
					break;

				default:
					mprint(MSG_WARNING, "The cave ceiling collapses!");
					break;
			}

			switch (randint(3))
			{
				case 1:
					mprint(MSG_BONUS, "You nimbly dodge the blast!");
					break;

				case 2:
					mprint(MSG_URGENT, "You are bashed by rubble!");

					take_hit(dam, "an earthquake");
					(void) set_stun(p_ptr->stun + randint(dam));
					break;

				case 3:
					mprint(MSG_URGENT,
						"You are crushed between the floor and ceiling!");
					take_hit(dam, "an earthquake");
					(void) set_stun(p_ptr->stun + randint(dam));
					break;
			}
			break;
		}


		case GF_RING_OF_POWER:
		{
			ring_of_power(dam);
			break;
		}

			/* Lose "p_ptr->exp/dam" experience points. */
		case GF_DRAIN:
		{
			if (dam)
			{
				mprint(MSG_WARNING, "You feel incompetent.");
				lose_exp((p_ptr->exp / dam) + 1);
			}

			break;
		}

			/* Gain "p_ptr->exp/dam" experience points. */
		case GF_GAIN_EXP:
		{
			if (dam)
			{
				long foo = p_ptr->exp / dam;

				if (foo < 10)
					foo = 10;
				if (foo > 100000L)
					foo = 100000L;

				gain_exp(foo);
			}

			break;
		}

			/* Learn "dam" number of recipes. */
		case GF_LEARN_RECIPE:
		{
			int i, j, k, num = 0;

			for (k = 0; k < dam; k++)
			{

				for (j = 0; j < 100; j++)
				{
					i = rand_int(MAX_RECIPES);

					if (!recipe_recall[i] && recipe_info[i].result_kind)
					{
						recipe_recall[i] = 1;
						num++;
						break;
					}
				}
			}

			mformat(MSG_BONUS, "You have learned %d arcane formulae.",
				num);
			break;
		}

			/* Activate ``glowing hands''. */
		case GF_GLOWING_HANDS:
		{
			if (!p_ptr->confusing)
			{
				p_ptr->confusing = 1;

				mprint(MSG_BONUS, "Your hands begin to glow.");
			}

			break;
		}

		case GF_RUINATION:
		{
			mprint(MSG_URGENT,
				"Your nerves and muscles feel weak and lifeless.");

			take_hit(dam, "Liquid Ruin");

			dec_stat(A_STR, 50, TRUE);
			dec_stat(A_INT, 50, TRUE);
			dec_stat(A_WIS, 50, TRUE);
			dec_stat(A_DEX, 50, TRUE);
			dec_stat(A_CON, 50, TRUE);
			dec_stat(A_CHR, 50, TRUE);

			break;
		}

			/* Heal mana. */
		case GF_HEAL_MANA:
		{
			if (fuzzy)
				mprint(MSG_BONUS,
					"You are hit by something invigorating!");

			p_ptr->csp += dam;

			if (p_ptr->csp > p_ptr->msp)
			{
				p_ptr->csp = p_ptr->msp;
				p_ptr->csp_frac = 0;
			}

			p_ptr->redraw |= (PR_MANA);
			p_ptr->window |= (PW_SPELL | PW_PLAYER);
		}

			/* Polymorph self. */
		case GF_POLY:
		{
			if (fuzzy)
				mprint(MSG_WARNING, "You are hit by pure chaos!");

			if (dam >= 1 && dam <= MAX_SHAPES)
			{
				change_shape(dam);
			}

			break;
		}

			/* Repair item. */
		case GF_REPAIR:
		{
			if (fuzzy)
				mprint(MSG_BONUS, "You are hit by something orderly.");

			repair_spell(dam);
			break;
		}

		/* Telekinetic Toss (Item Fetch) */
		case GF_TELEKINESIS:
		{
			/* No effect on player directly */
			break;
		}

		/* Psionic Spark */
		case GF_PSIONIC_SPARK:
		{
			/* Small damage to player */
			if (fuzzy) msg_print("You feel a static shock.");
			take_hit(dam, killer);
			break;
		}

		/* Deity Invocation: Shroud — darkness + fear aura */
		case GF_INVOKE_SHROUD:
		{
			int i;
			msg_print("Darkness folds around you like a cloak!");
			set_shield(p_ptr->shield + 30 + p_ptr->lev);
			/* Fear nearby monsters */
			for (i = 1; i < m_max; i++)
			{
				monster_type *m_ptr = &m_list[i];
				if (!m_ptr->r_idx) continue;
				if (distance(p_ptr->py, p_ptr->px, m_ptr->fy, m_ptr->fx) > 8) continue;
				if (m_ptr->csleep) continue;
				fear_monster(i, 10 + dam);
			}
			dam = 0;
			break;
		}

		/* Deity Invocation: Radiance — light room + blind enemies */
		case GF_INVOKE_RADIANCE:
		{
			int y, x;
			msg_print("A brilliant radiance erupts from you!");
			for (y = p_ptr->py - 5; y <= p_ptr->py + 5; y++)
			{
				for (x = p_ptr->px - 5; x <= p_ptr->px + 5; x++)
				{
					if (!in_bounds(y, x)) continue;
					cave_info[y][x] |= CAVE_GLOW;
					if (cave_m_idx[y][x] > 0) {
						monster_type *m_ptr = &m_list[cave_m_idx[y][x]];
						if (m_ptr->r_idx) m_ptr->csleep = 0;
					}
				}
			}
			/* Blind nearby foes */
			project(0, 3, p_ptr->py, p_ptr->px, dam, GF_LITE_WEAK, PROJECT_KILL);
			dam = 0;
			break;
		}

		/* Deity Invocation: Immolate — self-centered fire ball */
		case GF_INVOKE_IMMOLATE:
		{
			msg_print("You erupt in divine flames!");
			project(0, 3, p_ptr->py, p_ptr->px, dam, GF_FIRE, PROJECT_KILL);
			dam = 0;
			break;
		}

		/* Deity Invocation: Bloodlust — damage visible + heal */
		case GF_INVOKE_BLOODLUST:
		{
			int i, hit = 0;
			msg_print("Blood-red energy lashes out from you!");
			for (i = 1; i < m_max; i++)
			{
				monster_type *m_ptr = &m_list[i];
				if (!m_ptr->r_idx) continue;
				if (!player_has_los_bold(m_ptr->fy, m_ptr->fx)) continue;
				if (distance(p_ptr->py, p_ptr->px, m_ptr->fy, m_ptr->fx) > 7) continue;
				m_ptr->hp -= damroll(1, dam);
				hit++;
			}
			if (hit > 0) {
				hp_player(hit * 3);
				msg_print("You drink deep of the spilled life!");
			}
			dam = 0;
			break;
		}

		/* Deity Invocation: Verdant — summon friendly plants/creatures */
		case GF_INVOKE_VERDANT:
		{
			int i, count = (dam > 0) ? dam : 2;
			msg_print("Verdant growth erupts around you!");
			for (i = 0; i < count; i++)
			{
				int my = p_ptr->py + rand_spread(0, 3);
				int mx = p_ptr->px + rand_spread(0, 3);
				if (in_bounds(my, mx) && cave_empty_bold(my, mx)) {
					(void)alloc_monster(10 + p_ptr->lev, TRUE);
				}
			}
			dam = 0;
			break;
		}

		/* Deity Invocation: Tempest — lightning AoE */
		case GF_INVOKE_TEMPEST:
		{
			msg_print("A divine tempest howls around you!");
			project(0, 3, p_ptr->py, p_ptr->px, dam, GF_ELEC, PROJECT_KILL);
			dam = 0;
			break;
		}

		/* Deity Invocation: Stoneskin — massive shield + AC */
		case GF_INVOKE_STONESKIN:
		{
			msg_print("Your skin hardens into living stone!");
			set_shield(p_ptr->shield + dam);
			set_oppose_acid(p_ptr->oppose_acid + dam);
			set_oppose_cold(p_ptr->oppose_cold + dam);
			set_oppose_elec(p_ptr->oppose_elec + dam);
			set_oppose_fire(p_ptr->oppose_fire + dam);
			dam = 0;
			break;
		}

		/* Deity Invocation: Time Warp — haste self */
		case GF_INVOKE_TIME_WARP:
		{
			msg_print("Time slows to a crawl around you!");
			set_fast(p_ptr->fast + dam);
			set_hero(p_ptr->hero + dam);
			dam = 0;
			break;
		}

		/* Deity Invocation: Void Gaze — phase+confuse all visible enemies */
		case GF_INVOKE_VOID_GAZE:
		{
			int i;
			msg_print("You gaze into the void — and it gazes back!");
			for (i = 1; i < m_max; i++)
			{
				monster_type *m_ptr = &m_list[i];
				if (!m_ptr->r_idx) continue;
				if (!player_has_los_bold(m_ptr->fy, m_ptr->fx)) continue;
				if (distance(p_ptr->py, p_ptr->px, m_ptr->fy, m_ptr->fx) > 10) continue;
				m_ptr->confused += dam;
				teleport_away(i, 10);
			}
			dam = 0;
			break;
		}

		/* Deity Invocation: Mind Blast — psi damage as ball */
		case GF_INVOKE_MIND_BLAST:
		{
			msg_print("A wave of psychic force erupts from your mind!");
			project(0, 2, p_ptr->py, p_ptr->px, dam, GF_PSIONIC_SPARK, PROJECT_KILL);
			dam = 0;
			break;
		}

		/* Deity Invocation: Warp — teleport all nearby enemies away */
		case GF_INVOKE_WARP:
		{
			int i;
			msg_print("Space twists around you!");
			for (i = 1; i < m_max; i++)
			{
				monster_type *m_ptr = &m_list[i];
				monster_race *r_ptr;
				if (!m_ptr->r_idx) continue;
				r_ptr = &r_info[m_ptr->r_idx];
				if (distance(p_ptr->py, p_ptr->px, m_ptr->fy, m_ptr->fx) > 8) continue;
				if (r_ptr->flags1 & RF1_UNIQUE) continue;
				teleport_away(i, 20 + dam);
			}
			dam = 0;
			break;
		}

		/* Deity Invocation: Avatar — summon powerful ally */
		case GF_INVOKE_AVATAR:
		{
			msg_print("A divine avatar materializes to aid you!");
			(void)summon_specific_friendly(p_ptr->py, p_ptr->px, p_ptr->lev + dam, 0);
			dam = 0;
			break;
		}

		/* Deity Invocation: Racial Call — summon racial allies */
		case GF_INVOKE_RACIAL_CALL:
		{
			int i, count = (dam > 0) ? dam : 3;
			msg_print("Your kin answer the call!");
			for (i = 0; i < count; i++)
			{
				int my = p_ptr->py + rand_spread(0, 3);
				int mx = p_ptr->px + rand_spread(0, 3);
				if (in_bounds(my, mx) && cave_empty_bold(my, mx)) {
					(void)alloc_monster(5 + p_ptr->lev, TRUE);
				}
			}
			dam = 0;
			break;
		}

		/* Deity Invocation: Being — full heal + cure all */
		case GF_INVOKE_BEING:
		{
			msg_print("Divine energy suffuses your being!");
			hp_player(dam);
			set_poisoned(0);
			set_blind(0);
			set_confused(0);
			set_afraid(0);
			set_stun(0);
			set_cut(0);
			set_image(0);
			set_paralyzed(0);
			dam = 0;
			break;
		}

		/* Deity Invocation: Stasis — mass slow + hold */
		case GF_INVOKE_STASIS:
		{
			int i;
			msg_print("Time freezes around you!");
			for (i = 1; i < m_max; i++)
			{
				monster_type *m_ptr = &m_list[i];
				monster_race *r_ptr;
				if (!m_ptr->r_idx) continue;
				r_ptr = &r_info[m_ptr->r_idx];
				if (distance(p_ptr->py, p_ptr->px, m_ptr->fy, m_ptr->fx) > 8) continue;
				if (r_ptr->flags1 & RF1_UNIQUE) continue;
				m_ptr->mspeed = m_ptr->mspeed - dam;
				m_ptr->confused += dam;
			}
			dam = 0;
			break;
		}

			/* Default */
		default:
		{
			/* No damage */
			dam = 0;

			break;
		}
	}


	/* Disturb */
	disturb(1, 0);


	/* Return "Anything seen?" */
	return (obvious);
}









/*
 * Find the char to use to draw a moving bolt
 * It is moving (or has moved) from (x,y) to (nx,ny).
 * If the distance is not "one", we (may) return "*".
 */
static char bolt_char(int y, int x, int ny, int nx)
{
	if ((ny == y) && (nx == x))
		return '*';
	if (ny == y)
		return '-';
	if (nx == x)
		return '|';
	if ((ny - y) == (x - nx))
		return '/';
	if ((ny - y) == (nx - x))
		return '\\';
	return '*';
}



/*
 * The list of grids affected by the project_aux_foo fns.
 * x, y are points on the map, r is the ``radius'' -- i.e. power
 *
 * There are just enough grids to cover the whole level. If there are
 * nested ``project'' calls, the array of grids will be shared between them.
 */
static s16b cave_proj_x[MAX_PROJECT_GRIDS];
static s16b cave_proj_y[MAX_PROJECT_GRIDS];
static byte cave_proj_r[MAX_PROJECT_GRIDS];
static s16b cave_proj_dam[MAX_PROJECT_GRIDS];

static s16b max_project_grid = 0;


/* 
 * Add a new grid to the array.
 */
static bool project_grid(int y, int x, int r, int dam)
{
	if (max_project_grid < MAX_PROJECT_GRIDS)
	{
		cave_proj_y[max_project_grid] = y;
		cave_proj_x[max_project_grid] = x;
		cave_proj_r[max_project_grid] = r;
		cave_proj_dam[max_project_grid] = dam;
		max_project_grid++;
		return TRUE;

	}
	else
	{
		return FALSE;
	}
}


/*
 * Draw some visual effects for spells.
 */

static void draw_spell_effects(int y, int x, int y2, int x2, int typ,
	int rad)
{
	if (!p_ptr->blind && player_has_los_bold(y, x))
	{

		/* Draw */
		print_rel(bolt_char(y, x, y2, x2), spell_color(typ), y, x);
		Term_fresh();
		Term_xtra(TERM_XTRA_DELAY,
			op_ptr->delay_factor * op_ptr->delay_factor / (rad + 1));
	}
}

/*
 * Affect all the projected grids.
 * Returns TRUE is any grid was affected.
 */
static bool project_finalize(s16b start, int who, int dam, int typ_inp,
	u32b flg)
{
	int i;
	int r, x, y, typ = typ_inp;
	int current_dam = dam;
	bool ret = FALSE;

	/* Mega-Hack */
	project_m_n = 0;
	project_m_x = 0;
	project_m_y = 0;

	if (start == max_project_grid)
		return FALSE;

	/* Reset telekinesis flag */
	if (typ_inp == GF_TELEKINESIS)
	{
		telekinesis_fetched = FALSE;
	}

	for (i = start; i < max_project_grid; i++)
	{
		y = cave_proj_y[i];
		x = cave_proj_x[i];
		r = cave_proj_r[i];
		if (cave_proj_dam[i] > -1) current_dam = cave_proj_dam[i];
		else current_dam = dam;

		/* Mega-hack: Handle the ``RANDOM'' attack type. */
		if (typ_inp == GF_RANDOM)
		{
			typ = rand_range(GF_ARROW, GF_EARTHQUAKE);
		}

		/* Affect features. */
		if (flg & PROJECT_GRID)
		{
			if (project_f(who, r, y, x, current_dam, typ))
				ret = TRUE;
		}

		/* Affect items */
		if (flg & PROJECT_ITEM)
		{
			if (project_o(who, r, y, x, current_dam, typ))
				ret = TRUE;
		}

		/* Affect monsters */
		if (flg & PROJECT_KILL)
		{
			if (project_m(who, r, y, x, current_dam, typ))
				ret = TRUE;
			if (project_p(who, r, y, x, current_dam, typ))
				ret = TRUE;
		}
	}


	/* Player affected one monster */
	if (who == -1 && project_m_n == 1)
	{
		/* Location */
		x = project_m_x;
		y = project_m_y;

		/* Track if possible */
		if (cave_m_idx[y][x] > 0)
		{
			monster_type *m_ptr = &m_list[cave_m_idx[y][x]];

			/* Hack -- auto-recall */
			if (m_ptr->ml)
				monster_race_track(m_ptr->r_idx);

			/* Hack - auto-track */
			if (m_ptr->ml)
				health_track(cave_m_idx[y][x]);
		}
	}

	/* Hack -- we're done with these grids. */
	max_project_grid = start;

	return ret;
}




/*
 * Project in the traditional ball/beam/bolt style.
 *
 */

static void project_bolt_beam_ball_aux(int who, int rad, int y, int x,
	int typ, u32b flg, int dam)
{
	int dist;
	int y9, x9;
	int y1, x1;
	int y2, x2;
	int current_dam = dam;
	int bounces = 0;
	int y_old, x_old;

	/* Start at player */
	if (who == -1)
	{
		x1 = p_ptr->px;
		y1 = p_ptr->py;
	}

	/* Start at monster */
	else if (who > 0)
	{
		x1 = m_list[who].fx;
		y1 = m_list[who].fy;
	}

	/* Oops */
	else
	{
		x1 = x;
		y1 = y;
	}


	/* Default "destination" */
	y2 = y;
	x2 = x;


	/* Hack -- Handle stuff */
	handle_stuff();

	/* Start at the source */
	x = x1;
	y = y1;
	dist = 0;
	y_old = y;
	x_old = x;

	/* Project until done */
	while (1)
	{
		/* Reached the destination, useful only if there is no real source. */
		if ((who < -1 || (flg & PROJECT_AIM)) && x == x2 && y == y2)
			break;

		/* Paranoia. */
		if (!in_bounds_fully(y, x))
			break;

		/* Check for bounce BEFORE wall check */
		if (rad == 0 && bounces < 3 && !cave_floor_bold(y, x))
		{
			int dy = y - y_old;
			int dx = x - x_old;
			int ny2 = y2;
			int nx2 = x2;
			int feat = cave_feat[y][x];
			bool bounce = FALSE;

			if (feat == FEAT_WALL_ICE || feat == FEAT_WALL_MIRROR_V)
			{
				/* Vertical reflection */
				if (dx)
				{
					nx2 = x_old - dx * 100;
					ny2 = y_old + dy * 100;
					bounce = TRUE;
				}
			}
			else if (feat == FEAT_WALL_MIRROR_H)
			{
				/* Horizontal reflection */
				if (dy)
				{
					nx2 = x_old + dx * 100;
					ny2 = y_old - dy * 100;
					bounce = TRUE;
				}
			}
			else if (feat == FEAT_WALL_MIRROR_DA)
			{
				/* / reflection: (0,1)->(-1,0), (1,0)->(0,-1), (0,-1)->(1,0), (-1,0)->(0,1) */
				/* dx' = -dy, dy' = -dx */
				nx2 = x_old - dy * 100;
				ny2 = y_old - dx * 100;
				bounce = TRUE;
			}
			else if (feat == FEAT_WALL_MIRROR_DB)
			{
				/* \ reflection: (0,1)->(1,0), (1,0)->(0,1), (0,-1)->(-1,0), (-1,0)->(0,-1) */
				/* dx' = dy, dy' = dx */
				nx2 = x_old + dy * 100;
				ny2 = y_old + dx * 100;
				bounce = TRUE;
			}

			if (bounce)
			{
				/* Update damage */
				current_dam -= 2;
				if (current_dam < 1) current_dam = 1;

				/* Visual feedback */
				print_rel('*', TERM_WHITE, y, x);
				Term_fresh();
				Term_xtra(TERM_XTRA_DELAY, 50);
				lite_spot(y, x);

				if (bounces == 0) msg_print("It ricochets!");

				/* Reset loop to reflect off the wall */
				y1 = y_old;
				x1 = x_old;
				y2 = ny2;
				x2 = nx2;
				y = y_old;
				x = x_old;
				dist = 0;
				bounces++;
				continue;
			}
		}

		/* Never pass through walls */
		/* Hack - Yuck -- Spells pass through chaos fog. */

		if ((!(flg & PROJECT_ETHER) || cave_perma_bold(y, x)) && dist &&
			!cave_floor_bold(y, x) && cave_feat[y][x] != FEAT_CHAOS_FOG)
			break;

		/* If allowed, and we have moved at all, stop when we hit anybody */
		if ((flg & PROJECT_STOP) && !(flg & PROJECT_THRU) && dist && (cave_m_idx[y][x] != 0))
			break;

		/* Calculate the new location */
		y9 = y;
		x9 = x;

		mmove2(&y9, &x9, y1, x1, y2, x2);

		/* Paranoia. */
		if (!in_bounds_fully(y9, x9))
			break;

		/* Hack -- Balls explode BEFORE reaching walls or doors */
		if ((!(flg & PROJECT_ETHER) || cave_perma_bold(y, x)) &&
			!cave_floor_bold(y9, x9) && (rad > 0))
			break;

		/* Keep track of the distance traveled */
		dist++;

		/* Nothing can travel further than the maximal distance */
		if (dist > MAX_RANGE)
			break;


		/* Gather beam grids, draw spell effects */

		if (flg & PROJECT_BEAM)
		{
			project_grid(y, x, 0, current_dam);
			draw_spell_effects(y, x, y, x, typ, 0);
		}
		else
		{
			draw_spell_effects(y, x, y9, x9, typ, 0);
		}

		/* Erase what was drawn. */
		lite_spot(y, x);
		Term_fresh();

		/* Save the new location */
		y_old = y;
		x_old = x;
		y = y9;
		x = x9;
	}


	/* Save the "blast epicenter" */
	y2 = y;
	x2 = x;

	/* Determine the blast area, work from the inside out */
	for (dist = 0; dist <= rad; dist++)
	{

		/* Scan the maximal blast area of radius "dist" */
		for (y = y2 - dist; y <= y2 + dist; y++)
		{
			for (x = x2 - dist; x <= x2 + dist; x++)
			{

				/* Ignore "illegal" locations */
				if (!in_bounds(y, x))
					continue;

				/* Enforce a "circular" explosion */
				if (distance(y2, x2, y, x) != dist)
					continue;

				/*  Ball explosions are stopped by walls */
				if ((!(flg & PROJECT_ETHER) || cave_perma_bold(y, x)) &&
					!los(y2, x2, y, x))
					continue;

				/* Save this grid */
				project_grid(y, x, dist, current_dam);

				/* Draw spell effects */
				draw_spell_effects(y, x, y, x, typ, dist);
			}
		}

		prt_map();
	}
}



/*
 * Affect all visible monsters. 
 * This function does not display spell effects.
 */
static void project_viewable_aux(void)
{
	int i, y, x;
	monster_type *m_ptr;


	/* Affect all (nearby) monsters */
	for (i = 1; i < m_max; i++)
	{
		m_ptr = &m_list[i];

		/* Paranoia -- Skip dead monsters */
		if (!m_ptr->r_idx)
			continue;

		/* Location */
		y = m_ptr->fy;
		x = m_ptr->fx;

		/* Require line of sight */
		if (!player_has_los_bold(y, x))
			continue;

		/* Mark this grid */
		project_grid(y, x, 0, -1);
	}
}


/*
 * Large blast of destruction.
 */

static void project_blast_aux(int y1, int x1, int rad, int typ, u32b flg)
{
	int x, y, k, i, j;

	/* Big area of affect */
	for (y = (y1 - rad); y <= (y1 + rad); y++)
	{
		for (x = (x1 - rad); x <= (x1 + rad); x++)
		{

			/* Skip illegal grids */
			if (!in_bounds_fully(y, x))
				continue;

			/* Extract the distance */
			k = distance(y1, x1, y, x);

			/* Stay in the circle of death */
			if (k > rad)
				continue;

			/* Stop if we hit a wall */
			if ((!(flg & PROJECT_ETHER) || cave_perma_bold(y, x)) &&
				!los(y1, x1, y, x))
				continue;

			/* Mark this grid */
			project_grid(y, x, k, -1);
		}
	}

	/* Special effects */
	for (i = 1; i <= rad; i++)
	{
		for (j = 0; j < 5; j++)
		{
			while (TRUE)
			{
				y = rand_range(y1 - rad, y1 + rad);
				x = rand_range(x1 - rad, x1 + rad);

				if (in_bounds_fully(y, x) && distance(y1, x1, y, x) == i)
					break;
			}

			/* Show spell effect */
			draw_spell_effects(y, x, y, x, typ, 1);
		}
	}

	prt_map();
}


/*
 * Cover the whole level, randomly, with one-grid blasts.
 */

static void project_meteor_shower_aux(int typ)
{
	int x, y;
	int i;
	int num = rand_range(1000, 3000);

	for (i = 0; i < num; i++)
	{
		y = rand_range(1, DUNGEON_HGT - 1);
		x = rand_range(1, DUNGEON_WID - 1);

		project_grid(y, x, 0, -1);
		draw_spell_effects(y, x, y, x, typ, 4);
		Term_fresh();
		lite_spot(y, x);
	}
}


/*
 * Affect everything outside the player's current view, out to a short
 * distance past the edge of view -- the complement of a "View" spell.
 *
 * "View" spells hit every grid the player can currently see (CAVE_VIEW);
 * this hits every grid the player cannot see within the same reach, so
 * the two never overlap.  Unlike the whole-level meteor shower it is
 * bounded, and since the player's own grid is always viewable it can
 * never hit the caster.
 */
static void project_area_aux(int typ)
{
	int y, x;
	int py = p_ptr->py;
	int px = p_ptr->px;
	int view = 0;
	int outer;

	/* Find the furthest currently-viewable grid (the edge of view) */
	for (y = py - MAX_SIGHT; y <= py + MAX_SIGHT; y++)
	{
		for (x = px - MAX_SIGHT; x <= px + MAX_SIGHT; x++)
		{
			if (!in_bounds(y, x)) continue;
			if (!(cave_info[y][x] & CAVE_VIEW)) continue;

			int d = distance(py, px, y, x);
			if (d > view) view = d;
		}
	}

	/* Reach PROJECT_AREA_BUFFER tiles past the viewable area */
	outer = view + PROJECT_AREA_BUFFER;
	if (outer > MAX_SIGHT + PROJECT_AREA_BUFFER)
		outer = MAX_SIGHT + PROJECT_AREA_BUFFER;

	/* Mark every grid out there that the player cannot currently see */
	for (y = py - outer; y <= py + outer; y++)
	{
		for (x = px - outer; x <= px + outer; x++)
		{
			/* Skip illegal grids */
			if (!in_bounds(y, x)) continue;

			/* Stay inside the circle */
			if (distance(py, px, y, x) > outer) continue;

			/* Paranoia -- never hit the player's own grid */
			if (y == py && x == px) continue;

			/* The viewable area is covered by "View" spells, not this one */
			if (cave_info[y][x] & CAVE_VIEW) continue;

			/* Mark this grid */
			project_grid(y, x, 0, -1);
		}
	}
}


/*
 * Affect all grids in the panel.
 */

static void project_panel_aux(void)
{
	int y, x;

	/* Scan the current panel */
	for (y = p_ptr->wy; y < p_ptr->wy + SCREEN_HGT; y++)
	{
		for (x = p_ptr->wx; x < p_ptr->wx + SCREEN_WID; x++)
		{
			project_grid(y, x, 0, -1);
		}
	}
}


/*
 * Affect every grid in the level. WARNING: This could fail to
 * cover the level in it's entirety if MAX_PROJECT_GRIDS is lower than
 * the entire level area.
 */

static void project_all_aux(void)
{
	int x, y;

	for (y = 1; y < DUNGEON_HGT - 1; y++)
	{
		for (x = 1; x < DUNGEON_WID - 1; x++)
		{
			project_grid(y, x, 0, -1);
		}
	}
}


/*
 * Affect every monster matching a certain letter.
 */

static void project_genocide_aux(void)
{
	int i;
	char typ;

	get_com("Choose a monster race (by symbol): ", &typ);

	for (i = 1; i < m_max; i++)
	{
		monster_type *m_ptr = &m_list[i];
		monster_race *r_ptr = &r_info[m_ptr->r_idx];

		/* Skip dead monsters. */
		if (!m_ptr->r_idx)
			continue;

		if (r_ptr->d_char != typ)
			continue;

		project_grid(m_ptr->fy, m_ptr->fx, 0, -1);
	}
}

/*
 * Wrapper to actually project a spell over some grids.
 * This function calls various project_foo_aux fns. that will 
 * mark various grids and draw spell effects. Then project_finalize will
 * be called, which will go through the marked grids and apply spell
 * effects to them.
 */

bool project(int who, int rad, int y, int x, int dam, int typ, u32b flg)
{
	/* Mega-Hack -- Starting number of grids. This allows nested ``project''
	 * calls. */
	s16b start_grids = max_project_grid;
	bool ret = FALSE;

	/* Project noise for loud spells */
	if ((rad > 0) && (flg & (PROJECT_KILL)))
	{
		project_noise(y, x, rad + 3, dam > 200 ? 200 : dam);
	}

	/* Hack -- only one type of area effect for now. */
	if (flg & PROJECT_VIEWABLE)
	{
		project_viewable_aux();

	}
	else if (flg & PROJECT_BLAST)
	{
		project_blast_aux(y, x, rad, typ, flg);

	}
	else if (flg & PROJECT_PLAYER)
	{
		project_grid(p_ptr->py, p_ptr->px, 0, -1);
		draw_spell_effects(p_ptr->py, p_ptr->px, p_ptr->py, p_ptr->px, typ,
			0);
		lite_spot(p_ptr->py, p_ptr->px);

	}
	else if (flg & PROJECT_METEOR_SHOWER)
	{
		project_meteor_shower_aux(typ);

	}
	else if (flg & PROJECT_AREA)
	{
		project_area_aux(typ);

	}
	else if (flg & PROJECT_PANEL)
	{
		project_panel_aux();

	}
	else if (flg & PROJECT_ALL)
	{
		project_all_aux();

	}
	else if (flg & PROJECT_GENOCIDE)
	{
		/* Hack -- assume ``dam'' will hold the monster char. */
		project_genocide_aux();

	}
	else
	{
		project_bolt_beam_ball_aux(who, rad, y, x, typ, flg, dam);
	}

	ret = project_finalize(start_grids, who, dam, typ, flg);

	return ret;
}

/*
 * Ghost Data
 */
void ghost_data(void)
{
	/* Hallucinate */
	if (p_ptr->image)
	{
		(void)set_image(p_ptr->image + 50);
	}
	else
	{
		(void)set_image(50);
	}
	msg_print("Ghost data floods your mind!");
}
