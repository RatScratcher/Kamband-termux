/* File: generate.c */

/*
 * Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke
 *
 * This software may be copied and distributed for educational, research,
 * and not for profit purposes provided that this copyright and statement
 * are included in all such copies.  Other copyrights may also apply.
 */

#include "angband.h"
#include "pursuit.h"
#include <math.h>

/* Stamp structure for building organic features */
typedef struct {
    int feat;          /* The terrain feature (FEAT_HILL, FEAT_PIT, etc.) */
    int elev;          /* Elevation level (ELEV_HIGH, ELEV_LOW, etc.) */
    int radius;        /* How far the stamp reaches */
    int threshold;     /* 0-100: Base probability of a tile spawning */
    int roughness;     /* How much the edges "jitter" (0 = perfect circle) */
    bool overwrite;    /* If FALSE, won't stamp over other special features */
    bool circular;     /* TRUE for blobs, FALSE for square brushes */
} stamp_type;

static int sind(int angle)
{
    return (int)(sin((double)angle * 3.14159265 / 128.0) * 256.0);
}

static int cosd(int angle)
{
    return (int)(cos((double)angle * 3.14159265 / 128.0) * 256.0);
}

/*
 * The universal stamp function drops features into the dungeon level.
 */
static void universal_stamp(int y0, int x0, stamp_type s)
{
    int dy, dx;

    for (dy = -s.radius; dy <= s.radius; dy++)
    {
        for (dx = -s.radius; dx <= s.radius; dx++)
        {
            int y = y0 + dy;
            int x = x0 + dx;

            if (!in_bounds(y, x)) continue;

            /* 1. Shape Check */
            if (s.circular)
            {
                if (distance(y0, x0, y, x) > s.radius) continue;
            }

            /* 2. Collision Check: Don't stomp on existing non-floor features unless allowed */
            if (!s.overwrite && get_elevation(y, x) != ELEV_GROUND) continue;
            if (!s.overwrite && (cave_info[y][x] & CAVE_ROOM)) continue;

            /* Never stamp terrain onto vaults, even with overwrite (the shifting
             * maze wall stamp and plaza bridge stamp must not breach special rooms
             * and liberate their out-of-depth guardians). */
            if (cave_info[y][x] & CAVE_ICKY) continue;

            /* Never stamp terrain onto a monster (guards, folly vaults and
             * ambushes are placed before sectors and must not be buried in
             * walls or dropped into hazards). */
            if (cave_m_idx[y][x] != 0) continue;

            /* Never stamp terrain onto Dark Maze sectors */
            if (cave_sector[y][x] == SECTOR_DARK) continue;

            /* 3. The Organic Math: Probability + Noise */
            /* We reduce the chance of spawning as we get further from the center */
            int dist = distance(y0, x0, y, x);
            int falloff = (s.radius - dist) * 10;
            int noise = rand_int(s.roughness + 1);

            /* If the threshold + noise + falloff is greater than rand_int(100), spawn the tile */
            /* The user actually intended `s.threshold` to act as probability base, where higher threshold = higher spawn chance.
             * Let's fix the logic so the base spawn chance is s.threshold (0-100), enhanced by noise, reduced by falloff.
             */
            if ((rand_int(100) < (s.threshold + noise - (dist * 5))) || (s.threshold >= 100))
            {
                cave_feat[y][x] = s.feat;
                set_elevation(y, x, s.elev);

                /* Visual Flare: Hills glow, pits are dark */
                if (s.elev == ELEV_HIGH) cave_info[y][x] |= (CAVE_GLOW | CAVE_MARK);
                else if (s.elev == ELEV_LOW) cave_info[y][x] &= ~CAVE_GLOW;
            }
        }
    }
}

/*
 * Note that Level generation is *not* an important bottleneck,
 * though it can be annoyingly slow on older machines...  Thus
 * we emphasize "simplicity" and "correctness" over "speed".
 *
 * This entire file is only needed for generating levels.
 * This may allow smart compilers to only load it when needed.
 *
 * Consider the "v_info.txt" file for vault generation.
 *
 * In this file, we use the "special" granite and perma-wall sub-types,
 * where "basic" is normal, "inner" is inside a room, "outer" is the
 * outer wall of a room, and "solid" is the outer wall of the dungeon
 * or any walls that may not be pierced by corridors.  Thus the only
 * wall type that may be pierced by a corridor is the "outer granite"
 * type.  The "basic granite" type yields the "actual" corridors.
 *
 * Note that we use the special "solid" granite wall type to prevent
 * multiple corridors from piercing a wall in two adjacent locations,
 * which would be messy, and we use the special "outer" granite wall
 * to indicate which walls "surround" rooms, and may thus be "pierced"
 * by corridors entering or leaving the room.
 *
 * Note that a tunnel which attempts to leave a room near the "edge"
 * of the dungeon in a direction toward that edge will cause "silly"
 * wall piercings, but will have no permanently incorrect effects,
 * as long as the tunnel can *eventually* exit from another side.
 * And note that the wall may not come back into the room by the
 * hole it left through, so it must bend to the left or right and
 * then optionally re-enter the room (at least 2 grids away).  This
 * is not a problem since every room that is large enough to block
 * the passage of tunnels is also large enough to allow the tunnel
 * to pierce the room itself several times.
 *
 * Note that no two corridors may enter a room through adjacent grids,
 * they must either share an entryway or else use entryways at least
 * two grids apart.  This prevents "large" (or "silly") doorways.
 *
 * To create rooms in the dungeon, we first divide the dungeon up
 * into "blocks" of 11x11 grids each, and require that all rooms
 * occupy a rectangular group of blocks.  As long as each room type
 * reserves a sufficient number of blocks, the room building routines
 * will not need to check bounds.  Note that most of the normal rooms
 * actually only use 23x11 grids, and so reserve 33x11 grids.
 *
 * Note that the use of 11x11 blocks (instead of the 33x11 panels)
 * allows more variability in the horizontal placement of rooms, and
 * at the same time has the disadvantage that some rooms (two thirds
 * of the normal rooms) may be "split" by panel boundaries.  This can
 * induce a situation where a player is in a room and part of the room
 * is off the screen.  This can be so annoying that the player must set
 * a special option to enable "non-aligned" room generation.
 *
 * Note that the dungeon generation routines are much different (2.7.5)
 * and perhaps "DUN_ROOMS" should be less than 50.
 *
 * XXX XXX XXX Note that it is possible to create a room which is only
 * connected to itself, because the "tunnel generation" code allows a
 * tunnel to leave a room, wander around, and then re-enter the room.
 *
 * XXX XXX XXX Note that it is possible to create a set of rooms which
 * are only connected to other rooms in that set, since there is nothing
 * explicit in the code to prevent this from happening.  But this is less
 * likely than the "isolated room" problem, because each room attempts to
 * connect to another room, in a giant cycle, thus requiring at least two
 * bizarre occurances to create an isolated section of the dungeon.
 *
 * Note that (2.7.9) monster pits have been split into monster "nests"
 * and monster "pits".  The "nests" have a collection of monsters of a
 * given type strewn randomly around the room (jelly, animal, or undead),
 * while the "pits" have a collection of monsters of a given type placed
 * around the room in an organized manner (orc, troll, giant, dragon, or
 * demon).  Note that both "nests" and "pits" are now "level dependant",
 * and both make 16 "expensive" calls to the "get_mon_num()" function.
 *
 * Note that the cave grid flags changed in a rather drastic manner
 * for Angband 2.8.0 (and 2.7.9+), in particular, dungeon terrain
 * features, such as doors and stairs and traps and rubble and walls,
 * are all handled as a set of 64 possible "terrain features", and
 * not as "fake" objects (440-479) as in pre-2.8.0 versions.
 *
 * The 64 new "dungeon features" will also be used for "visual display"
 * but we must be careful not to allow, for example, the user to display
 * hidden traps in a different way from floors, or secret doors in a way
 * different from granite walls, or even permanent granite in a different
 * way from granite.  XXX XXX XXX
 */


/*
 * Dungeon generation values
 */
#define DUN_ROOMS	200 /* Number of rooms to attempt */
#define DUN_UNUSUAL	200	/* Level/chance of unusual room */
#define DUN_DEST	15 /* 1/chance of having a destroyed level */

#define DUN_OPEN_FLOOR  10 /* Chance of having an open level */
#define DUN_OPEN_WATER  10
#define DUN_OPEN_CHAOS  10
#define DUN_OPEN_MAZE   10
#define DUN_OPEN_FOG    10

/* Chance (percent) that an ordinary dungeon level becomes a compact 100x100
 * "relief" level instead of a full-sized cave. */
#define DUN_SMALL_LEVEL 10

#define DUN_WILD_STAIRS 30 /* Chance of finding FEAT_SHAFT in the wild. */
#define DUN_WILD_VAULT  100	/* Chance of finding a wilderness vault. */

/*
 * Dungeon tunnel generation values
 */
#define DUN_TUN_RND	10 /* Chance of random direction */
#define DUN_TUN_CHG	30 /* Chance of changing direction */
#define DUN_TUN_CON	15 /* Chance of extra tunneling */
#define DUN_TUN_PEN	25 /* Chance of doors at room entrances */
#define DUN_TUN_JCT	90 /* Chance of doors at tunnel junctions */

/*
 * Dungeon streamer generation values
 */
#define DUN_STR_DEN	5 /* Density of streamers */
#define DUN_STR_RNG	2 /* Width of streamers */
#define DUN_STR_MAG	3 /* Number of magma streamers */
#define DUN_STR_MC	90 /* 1/chance of treasure per magma */
#define DUN_STR_QUA	2 /* Number of quartz streamers */
#define DUN_STR_QC	40 /* 1/chance of treasure per quartz */
#define DUN_STR_WLW	1 /* Width of lava & water streamers -KMW- */
#define DUN_STR_DWLW	8 /* Density of water & lava streams -KMW- */

/*
 * Dungeon treasure allocation values
 */
#define DUN_AMT_ROOM	100 /* Amount of objects for rooms */
#define DUN_AMT_ITEM	50 /* Amount of objects for rooms/corridors */
#define DUN_AMT_ALTAR   3 /* Amount of altars */


/*
 * Hack -- Dungeon allocation "places"
 */
#define ALLOC_SET_CORR		1 /* Hallway */
#define ALLOC_SET_ROOM		2 /* Room */
#define ALLOC_SET_BOTH		3 /* Anywhere */

/*
 * Hack -- Dungeon allocation "types"
 */
#define ALLOC_TYP_RUBBLE	1 /* Rubble */
#define ALLOC_TYP_TRAP		3 /* Trap */
#define ALLOC_TYP_OBJECT	4 /* Object */
#define ALLOC_TYP_ALTAR         5 /* Altar */


/*
 * Maximum numbers of rooms along each axis (currently 6x18)
 */
#define MAX_ROOMS_ROW	(DUNGEON_HGT / BLOCK_HGT)
#define MAX_ROOMS_COL	(DUNGEON_WID / BLOCK_WID)


/*
 * Bounds on some arrays used in the "dun_data" structure.
 * These bounds are checked, though usually this is a formality.
 */
#define CENT_MAX	1000
#define DOOR_MAX	1000
#define WALL_MAX	8000
#define TUNN_MAX	30000


/*
 * Maximal number of room types
 */
#define ROOM_MAX	20


/*
 * Simple structure to hold a map location
 */

typedef struct coord coord;

struct coord
{
	s16b y;
	s16b x;
};


/*
 * Room type information
 */

typedef struct room_data room_data;

struct room_data
{
	/* Required size in blocks */
	s16b dy1, dy2, dx1, dx2;

	/* Hack -- minimum level */
	s16b level;
};


/*
 * Structure to hold all "dungeon generation" data
 */

typedef struct dun_data dun_data;

struct dun_data
{
	/* Array of centers of rooms */
	int cent_n;
	coord cent[CENT_MAX];

	/* Array of possible door locations */
	int door_n;
	coord door[DOOR_MAX];

	/* Array of wall piercing locations */
	int wall_n;
	coord wall[WALL_MAX];

	/* Array of tunnel grids */
	int tunn_n;
	coord tunn[TUNN_MAX];

	/* Number of blocks along each axis */
	int row_rooms;
	int col_rooms;

	/* Array of which blocks are used */
	bool room_map[MAX_ROOMS_ROW][MAX_ROOMS_COL];

	/* Array of sector types for each block */
	byte sector_map[MAX_ROOMS_ROW][MAX_ROOMS_COL];

	/* Array of biome types for each block */
	byte biome_map[MAX_ROOMS_ROW][MAX_ROOMS_COL];

	/* Hack -- there is a pit/nest on this level */
	bool crowded;
};


/*
 * Dungeon generation data -- see "cave_gen()"
 */
static dun_data *dun;

/* Extern for sanctum */
extern void build_sanctum_vault(int y, int x);

static void build_tunnel(int row1, int col1, int row2, int col2);

/*
 * Array of room types (assumes 11x11 blocks)
 */
static room_data room[ROOM_MAX] = {
	{0, 0, 0, 0, 0}, /* 0 = Nothing */
	{0, 0, -1, 1, 1}, /* 1 = Simple (33x11) */
	{0, 0, -1, 1, 1}, /* 2 = Overlapping (33x11) */
	{0, 0, -1, 1, 3}, /* 3 = Crossed (33x11) */
	{0, 0, -1, 1, 3}, /* 4 = Large (33x11) */
	{0, 0, -1, 1, 5}, /* 5 = Monster nest (33x11) */
	{0, 0, -1, 1, 5}, /* 6 = Monster pit (33x11) */
	{0, 1, -1, 1, 5}, /* 7 = Lesser vault (33x22) */
	{-1, 2, -2, 3, 10},	/* 8 = Greater vault (66x44) */
	{-1, 2, -2, 3, 5}, /* 9 = Themed vault. */
    {-1, 2, -2, 3, 40}, /* 10 = Sanctum (Depth 40+) */
    {-1, 3, -3, 3, 30}, /* 11 = Folly Vault (Depth 30+) */
    {-2, 2, -2, 2, 1}, /* 12 = Circular (55x55) */
    {-2, 2, -2, 2, 1}, /* 13 = Composite (55x55) */
    {-2, 2, -2, 2, 1}, /* 14 = Cavern (55x55) */
    {0, 0, 0, 0, 0},   /* 15 = Unused */
    {0, 0, 0, 0, 0},   /* 16 = Unused */
    {0, 0, -1, 1, 5}, /* 17 = Guard Post Room (33x11) */
    {0, 0, -1, 1, 5}, /* 18 = Ambush Corridor (33x11) */
    {0, 0, 0, 0, 0},   /* 19 = Unused */
};



/*
 * Per-biome generation parameters.
 *
 * Option 1: centralize the previously scattered per-biome styling into a
 * single data-driven table so the sector builders, caverns and the CA
 * smoothing pass all read from one place.  Weighted tables use cumulative
 * chance thresholds against a rand_int(100) roll, preserving the original
 * "if (roll < X)" semantics exactly.
 */
typedef struct
{
    byte pct;   /* Cumulative threshold: pick this entry when roll < pct */
    byte value; /* Feature or sector type to select */
} biome_weight_choice;

typedef struct
{
    byte count;                   /* Number of weighted choices */
    biome_weight_choice choice[8]; /* Ascending pct order (up to 7 sector types) */
    byte fallback;                /* Used when roll >= last pct (or count == 0) */
} biome_weight_table;

/*
 * One biome streamer entry: an independent (feature, chance) streamer roll,
 * depth-gated the same way as the classic Angband passes.
 */
typedef struct
{
    byte feat;      /* Streamer feature */
    byte passes;    /* Independent streamer calls */
    byte chance;    /* % chance per call */
    byte killwall;  /* 1 = may cut through walls (deep hazards) */
    byte min_depth; /* Only if p_ptr->depth >= min_depth */
    byte max_depth; /* Only if p_ptr->depth <= max_depth (255 = any) */
} biome_stream_entry;

typedef struct
{
    byte count;                /* Number of entries */
    biome_stream_entry entry[12];
} biome_stream_table;

typedef struct
{
    biome_weight_table floor_fill;   /* Populated sector floor styling */
    biome_weight_table cavern_fill;  /* Cavern sector floor styling */
    biome_weight_table pit_fill;     /* ELEV_LOW pit fill feature */
    biome_weight_table debris;       /* Tactical debris / atmosphere detail */
    biome_weight_table pillar;       /* Cavern pillar / stalagmite stamps */
    byte wall_outer;                 /* Wall feature for populated sectors */
    byte wall_inner;                 /* Wall feature for caverns / smoothing */
    byte ca_noise;                   /* Cavern initial wall density (%) */
    byte ca_iterations;              /* Cavern CA passes */
    byte ca_wall_min;                /* Neighbor walls (incl self) to keep a wall */
    byte ca_wall_max;                /* Upper cap (9 = no cap) */
    byte ca_floor_min;               /* Neighbor walls needed to grow a wall */
    bool ca_floor_exact;             /* TRUE: grow only when walls == ca_floor_min */
    biome_weight_table sector_roll;  /* Sector type selection thresholds (Option 2a) */
    biome_weight_table plaza_stream; /* Plaza hazard channel feature (Option 2b) */
    biome_weight_table plaza_detail; /* Plaza decorative detail stamps (Option 2b) */
    biome_stream_table streamer;     /* Streamer profile (Option 3) */
    byte residents;                  /* Biome-affiliated monsters per sector (Option 4) */
} biome_gen_data;

/*
 * Pick a value from a weighted biome table.  Rolls 0..99 and returns
 * the first entry whose cumulative threshold exceeds the roll; falls
 * back to tbl->fallback when nothing matches (count == 0).
 */
static byte biome_pick_value(const biome_weight_table *tbl)
{
    int roll = rand_int(100);
    int i;

    for (i = 0; i < tbl->count; i++)
    {
        if (roll < tbl->choice[i].pct)
            return tbl->choice[i].value;
    }

    return tbl->fallback;
}

/*
 * Clamp a biome value to the valid range.  Defensive: savefiles may
 * contain out-of-range biome bytes; the original switch statements had
 * "default:" cases for the same reason.
 */
static byte biome_clamp(int biome)
{
    if (biome < BIOME_STONE || biome > BIOME_FUNGAL)
        return BIOME_STONE;
    return (byte)biome;
}

/*
 * Determine the level's dominant biome ("mood") by scanning the block-level
 * biome map.  Used to bias streamer selection (Option 3).  Ties go to the
 * lowest biome index, so stone wins ties and keeps the classic baseline.
 */
static byte level_biome_mood(void)
{
    int counts[BIOME_FUNGAL + 1] = {0};
    int y, x, best = BIOME_STONE;

    for (y = 0; y < dun->row_rooms; y++)
    {
        for (x = 0; x < dun->col_rooms; x++)
        {
            counts[biome_clamp(dun->biome_map[y][x])]++;
        }
    }

    for (y = BIOME_STONE + 1; y <= BIOME_FUNGAL; y++)
    {
        if (counts[y] > counts[best]) best = y;
    }

    return (byte)best;
}

/*
 * Indexed directly by BIOME_* constants
 * (BIOME_STONE=0, BIOME_LAVA=1, BIOME_ICE=2, BIOME_SWAMP=3, BIOME_FUNGAL=4).
 */
static const biome_gen_data biome_table[5] =
{
    /* BIOME_STONE: classic stone dungeons, no special styling */
    {
        {0, {{0, 0}}, FEAT_FLOOR},      /* floor_fill */
        {0, {{0, 0}}, FEAT_FLOOR},      /* cavern_fill */
        {4, {{20, FEAT_SWAMP}, {40, FEAT_OIL}, {60, FEAT_SHAL_WATER}, {80, FEAT_SHAL_LAVA}}, FEAT_PIT}, /* pit_fill */
        {6, {{20, FEAT_STONE_PILLAR}, {40, FEAT_RUBBLE}, {60, FEAT_TREES}, {80, FEAT_GRASS}, {90, FEAT_BOULDER}, {100, FEAT_TALL_GRASS}}, FEAT_TALL_GRASS}, /* debris */
        {0, {{0, 0}}, FEAT_WALL_INNER}, /* pillar */
        FEAT_WALL_OUTER,                /* wall_outer */
        FEAT_WALL_INNER,                /* wall_inner */
        45, 4,                          /* ca_noise, ca_iterations */
        4, 9, 5, FALSE,                 /* ca_wall_min, ca_wall_max, ca_floor_min, ca_floor_exact */
        {7, {{15, SECTOR_PLAZA}, {40, SECTOR_RUINS}, {55, SECTOR_DARK}, {65, SECTOR_SHIFTING}, {75, SECTOR_HILL}, {80, SECTOR_PIT}, {100, SECTOR_CAVERN}}, SECTOR_CAVERN}, /* sector_roll (baseline) */
        {3, {{33, FEAT_SHAL_LAVA}, {66, FEAT_ACID}, {100, FEAT_ICE}}, FEAT_ICE},                 /* plaza_stream */
        {2, {{50, FEAT_RUBBLE}, {100, FEAT_GRASS}}, FEAT_GRASS}                                  /* plaza_detail */,
        {10, {{FEAT_SHAL_WATER, 2, 40, 0, 0, 19}, {FEAT_DEEP_WATER, 2, 25, 1, 0, 19}, {FEAT_SHAL_LAVA, 2, 40, 0, 20, 255}, {FEAT_DEEP_LAVA, 2, 25, 1, 20, 255}, {FEAT_CHAOS_FOG, 2, 30, 1, 0, 255}, {FEAT_OIL, 6, 70, 0, 0, 255}, {FEAT_ICE, 6, 70, 0, 0, 255}, {FEAT_ACID, 6, 70, 0, 0, 255}, {FEAT_SHAL_WATER, 6, 30, 0, 0, 255}, {FEAT_SHAL_LAVA, 6, 30, 0, 0, 255}}} /* streamer (classic baseline) */,
        0                                   /* residents: none */
    },

    /* BIOME_LAVA: volcanic rock, fire and molten pools */
    {
        {2, {{6, FEAT_SHAL_LAVA}, {8, FEAT_DEEP_LAVA}}, FEAT_FLOOR},
        {2, {{8, FEAT_SHAL_LAVA}, {12, FEAT_DEEP_LAVA}}, FEAT_FLOOR},
        {1, {{50, FEAT_SHAL_LAVA}}, FEAT_DEEP_LAVA},
        {4, {{30, FEAT_RUBBLE}, {60, FEAT_BOULDER}, {85, FEAT_SHAL_LAVA}, {100, FEAT_FIRE}}, FEAT_FIRE},
        {2, {{50, FEAT_DEEP_LAVA}, {100, FEAT_WALL_INNER}}, FEAT_WALL_INNER},
        FEAT_WALL_OUTER,
        FEAT_WALL_INNER,
        38, 3,
        3, 5, 5, TRUE,
        {7, {{10, SECTOR_PLAZA}, {30, SECTOR_RUINS}, {42, SECTOR_DARK}, {52, SECTOR_SHIFTING}, {62, SECTOR_HILL}, {68, SECTOR_PIT}, {100, SECTOR_CAVERN}}, SECTOR_CAVERN}, /* sector_roll: volcanic caverns */
        {2, {{50, FEAT_SHAL_LAVA}, {100, FEAT_DEEP_LAVA}}, FEAT_DEEP_LAVA},                       /* plaza_stream */
        {2, {{50, FEAT_RUBBLE}, {100, FEAT_SHAL_LAVA}}, FEAT_SHAL_LAVA}                           /* plaza_detail */,
        {6, {{FEAT_SHAL_LAVA, 3, 70, 0, 0, 255}, {FEAT_DEEP_LAVA, 3, 40, 1, 0, 255}, {FEAT_OIL, 4, 50, 0, 0, 255}, {FEAT_ACID, 4, 40, 0, 0, 255}, {FEAT_CHAOS_FOG, 2, 15, 1, 0, 255}, {FEAT_SHAL_WATER, 2, 15, 0, 0, 255}}} /* streamer: volcanic */,
        3                                   /* residents */
    },

    /* BIOME_ICE: frozen wastes */
    {
        {1, {{12, FEAT_ICE}}, FEAT_FLOOR},
        {1, {{12, FEAT_ICE}}, FEAT_FLOOR},
        {0, {{0, 0}}, FEAT_ICE},
        {4, {{30, FEAT_ICE}, {60, FEAT_BOULDER}, {80, FEAT_STONE_PILLAR}, {100, FEAT_FOG}}, FEAT_FOG},
        {0, {{0, 0}}, FEAT_WALL_ICE},
        FEAT_WALL_ICE,
        FEAT_WALL_ICE,
        42, 4,
        4, 6, 5, FALSE,
        {7, {{10, SECTOR_PLAZA}, {32, SECTOR_RUINS}, {45, SECTOR_DARK}, {55, SECTOR_SHIFTING}, {65, SECTOR_HILL}, {71, SECTOR_PIT}, {100, SECTOR_CAVERN}}, SECTOR_CAVERN}, /* sector_roll: glacial caverns */
        {2, {{50, FEAT_ICE}, {100, FEAT_SHAL_WATER}}, FEAT_SHAL_WATER},                            /* plaza_stream */
        {3, {{40, FEAT_ICE}, {70, FEAT_RUBBLE}, {100, FEAT_FOG}}, FEAT_FOG}                       /* plaza_detail */,
        {6, {{FEAT_ICE, 4, 80, 0, 0, 255}, {FEAT_SHAL_WATER, 3, 50, 0, 0, 255}, {FEAT_DEEP_WATER, 3, 25, 1, 0, 255}, {FEAT_CHAOS_FOG, 2, 40, 1, 0, 255}, {FEAT_OIL, 3, 25, 0, 0, 255}, {FEAT_ACID, 3, 25, 0, 0, 255}}} /* streamer: glacial */,
        2                                   /* residents */
    },

    /* BIOME_SWAMP: mire, mud and standing water */
    {
        {3, {{5, FEAT_SWAMP}, {8, FEAT_MUD}, {10, FEAT_SHAL_WATER}}, FEAT_FLOOR},
        {3, {{10, FEAT_SWAMP}, {15, FEAT_MUD}, {20, FEAT_SHAL_WATER}}, FEAT_FLOOR},
        {3, {{33, FEAT_SWAMP}, {66, FEAT_MUD}, {100, FEAT_SHAL_WATER}}, FEAT_SHAL_WATER},
        {4, {{35, FEAT_SWAMP}, {65, FEAT_TREES}, {85, FEAT_MUD}, {100, FEAT_TALL_GRASS}}, FEAT_TALL_GRASS},
        {2, {{50, FEAT_TREES}, {100, FEAT_WALL_INNER}}, FEAT_WALL_INNER},
        FEAT_WALL_OUTER,
        FEAT_WALL_INNER,
        48, 4,
        3, 7, 5, FALSE,
        {7, {{15, SECTOR_PLAZA}, {30, SECTOR_RUINS}, {42, SECTOR_DARK}, {52, SECTOR_SHIFTING}, {64, SECTOR_HILL}, {72, SECTOR_PIT}, {100, SECTOR_CAVERN}}, SECTOR_CAVERN}, /* sector_roll: marshy hillocks */
        {2, {{50, FEAT_SHAL_WATER}, {100, FEAT_MUD}}, FEAT_MUD},                                  /* plaza_stream */
        {3, {{40, FEAT_SWAMP}, {70, FEAT_TREES}, {100, FEAT_TALL_GRASS}}, FEAT_TALL_GRASS}       /* plaza_detail */,
        {6, {{FEAT_SHAL_WATER, 3, 60, 0, 0, 255}, {FEAT_MUD, 3, 50, 0, 0, 255}, {FEAT_DEEP_WATER, 3, 20, 1, 0, 255}, {FEAT_TREES, 3, 40, 1, 0, 255}, {FEAT_OIL, 3, 30, 0, 0, 255}, {FEAT_ACID, 3, 30, 0, 0, 255}}} /* streamer: mire */,
        3                                   /* residents */
    },

    /* BIOME_FUNGAL: overgrown fungal growth */
    {
        {2, {{8, FEAT_GRASS}, {10, FEAT_SHRUB}}, FEAT_FLOOR},
        {2, {{12, FEAT_GRASS}, {16, FEAT_SHRUB}}, FEAT_FLOOR},
        {2, {{50, FEAT_GRASS}, {100, FEAT_SHRUB}}, FEAT_SHRUB},
        {4, {{35, FEAT_GRASS}, {60, FEAT_SHRUB}, {80, FEAT_TALL_GRASS}, {100, FEAT_TREES}}, FEAT_TREES},
        {2, {{50, FEAT_TREES}, {100, FEAT_SHRUB}}, FEAT_SHRUB},
        FEAT_WALL_OUTER,
        FEAT_WALL_INNER,
        52, 5,
        4, 9, 5, FALSE,
        {7, {{15, SECTOR_PLAZA}, {30, SECTOR_RUINS}, {44, SECTOR_DARK}, {54, SECTOR_SHIFTING}, {66, SECTOR_HILL}, {74, SECTOR_PIT}, {100, SECTOR_CAVERN}}, SECTOR_CAVERN}, /* sector_roll: spore-filled dark caves */
        {2, {{50, FEAT_GRASS}, {100, FEAT_SHRUB}}, FEAT_SHRUB},                                  /* plaza_stream */
        {3, {{40, FEAT_GRASS}, {70, FEAT_SHRUB}, {100, FEAT_TREES}}, FEAT_TREES}                 /* plaza_detail */,
        {6, {{FEAT_TREES, 3, 50, 1, 0, 255}, {FEAT_GRASS, 3, 40, 0, 0, 255}, {FEAT_SHRUB, 3, 30, 0, 0, 255}, {FEAT_TALL_GRASS, 3, 30, 0, 0, 255}, {FEAT_CHAOS_FOG, 2, 35, 1, 0, 255}, {FEAT_ACID, 3, 30, 0, 0, 255}}} /* streamer: overgrown */,
        3                                   /* residents */
    },
};



/*
 * Place biome-affiliated monster residents in each non-stone sector
 * (Option 4).  The main allocation pass stays unfiltered for variety;
 * this injects a few themed monsters per biome sector instead.  Runs
 * after the level layout is final so rooms/tunnels cannot overwrite
 * the residents.
 */
static void place_biome_residents(void)
{
	int y, x;

	for (y = 0; y < dun->row_rooms; y += 2)
	{
		for (x = 0; x < dun->col_rooms; x += 2)
		{
			int biome = biome_clamp(dun->biome_map[y][x]);
			int residents = biome_table[biome].residents;
			int placed = 0, tries;

			if (residents <= 0) continue;

			set_monster_biome_filter((byte)biome);

			for (tries = 0; tries < 24 && placed < residents; tries++)
			{
				int ty = y * BLOCK_HGT + rand_int(BLOCK_HGT * 2);
				int tx = x * BLOCK_WID + rand_int(BLOCK_WID * 2);

				if (!in_bounds(ty, tx)) continue;
				if (!cave_monster_safe_bold(ty, tx)) continue;

				if (place_biome_resident(ty, tx))
					placed++;
			}
		}
	}

	/* Reset the filter for anything that follows */
	set_monster_biome_filter(BIOME_STONE);
}

/*
 * Always picks a correct direction
 */
static void correct_dir(int *rdir, int *cdir, int y1, int x1, int y2,
	int x2)
{
	/* Extract vertical and horizontal directions */
	*rdir = (y1 == y2) ? 0 : (y1 < y2) ? 1 : -1;
	*cdir = (x1 == x2) ? 0 : (x1 < x2) ? 1 : -1;

	/* Never move diagonally */
	if (*rdir && *cdir)
	{
		if (rand_int(100) < 50)
		{
			*rdir = 0;
		}
		else
		{
			*cdir = 0;
		}
	}
}


/*
 * Pick a random direction
 */
static void rand_dir(int *rdir, int *cdir)
{
	/* Pick a random direction */
	int i = rand_int(4);

	/* Extract the dy/dx components */
	*rdir = ddy_ddd[i];
	*cdir = ddx_ddd[i];
}


/*
 * Returns random co-ordinates for player/monster/object
 */
static void new_player_spot(void)
{
	int y = p_ptr->py, x = p_ptr->px;
	int i;

	/* Find level start (up stairs) to seed loot generation logic */
	int start_feat = (!p_ptr->depth) ? FEAT_MORE : FEAT_LESS;
	if (!p_ptr->depth && p_ptr->inside_special == SPECIAL_WILD) start_feat = FEAT_SHAFT;

	/* Try to place the player on a staircase */
	temp_n = 0;
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			if (cave_feat[y][x] == start_feat && cave_naked_bold(y, x))
			{
				/* Save the location */
				temp_y[temp_n] = y;
				temp_x[temp_n] = x;
				temp_n++;
			}
		}
	}

	if (temp_n > 0)
	{
		i = rand_int(temp_n);
		y = temp_y[i];
		x = temp_x[i];
		player_place(y, x);
		return;
	}

	/* Place the player */
	while (1)
	{
		/* Pick a legal spot */
		y = rand_range(1, DUNGEON_HGT - 2);
		x = rand_range(1, DUNGEON_WID - 2);

		/* Must be a "safe", "naked" floor grid, or a natural feature (grass, trees, mud, swamp) that is empty of monsters and items */
		if (!cave_safe_bold(y, x))
		{
			if (cave_m_idx[y][x] == 0 && cave_o_idx[y][x] == 0 &&
			    (cave_feat[y][x] == FEAT_GRASS || cave_feat[y][x] == FEAT_TREES ||
			     cave_feat[y][x] == FEAT_SWAMP || cave_feat[y][x] == FEAT_MUD ||
			     cave_feat[y][x] == FEAT_SHAL_WATER || cave_feat[y][x] == FEAT_HILL_TOP))
			{
				/* Accept natural features */
			}
			else
			{
				continue;
			}
		}

		/* Refuse to start on anti-teleport grids */
		if (cave_info[y][x] & (CAVE_ICKY))
			continue;

		/* Done */
		break;
	}

	/* Place the player */
	player_place(y, x);
}


/*
 * Move the player, but try to keep centered on some location.
 */
static void old_player_spot(void)
{
	int y = p_ptr->py, x = p_ptr->px;
	int d = 4;

	/* Place the player */
	while (1)
	{
		d++;
		scatter(&y, &x, p_ptr->py, p_ptr->px, d / 5, 0);

		/* Must be a "naked" floor grid, or a natural feature */
		if (!cave_naked_bold(y, x))
		{
			if (cave_m_idx[y][x] == 0 && cave_o_idx[y][x] == 0 &&
			    (cave_feat[y][x] == FEAT_GRASS || cave_feat[y][x] == FEAT_TREES ||
			     cave_feat[y][x] == FEAT_SWAMP || cave_feat[y][x] == FEAT_MUD ||
			     cave_feat[y][x] == FEAT_SHAL_WATER || cave_feat[y][x] == FEAT_HILL_TOP))
			{
				/* Accept natural features */
			}
			else
			{
				continue;
			}
		}

		/* Refuse to start on anti-teleport grids */
		if (cave_info[y][x] & (CAVE_ICKY))
			continue;

		/* Done */
		break;
	}

	/* Place the player */
	player_place(y, x);
}


/*
 * Count the number of walls adjacent to the given grid.
 *
 * Note -- Assumes "in_bounds_fully(y, x)"
 *
 * We count only granite walls and permanent walls.
 */
static int next_to_walls(int y, int x)
{
	int k = 0;

	if (cave_feat[y + 1][x] >= FEAT_WALL_EXTRA)
		k++;
	if (cave_feat[y - 1][x] >= FEAT_WALL_EXTRA)
		k++;
	if (cave_feat[y][x + 1] >= FEAT_WALL_EXTRA)
		k++;
	if (cave_feat[y][x - 1] >= FEAT_WALL_EXTRA)
		k++;

	return (k);
}



/*
 * Convert existing terrain type to rubble
 */
static void place_rubble(int y, int x)
{
	/* Create rubble */
	cave_feat[y][x] = FEAT_RUBBLE;
}



/*
 * Convert existing terrain type to "up stairs"
 */
static void place_up_stairs(int y, int x)
{
	/* Create up stairs */
	cave_feat[y][x] = FEAT_LESS;
}


/*
 * Convert existing terrain type to "down stairs"
 */
static void place_down_stairs(int y, int x)
{
	/* Create down stairs */
  if (p_ptr->inside_special == SPECIAL_WILD) {
    cave_feat[y][x] = FEAT_SHAFT;

  } else {
    cave_feat[y][x] = FEAT_MORE;
  }
}





/*
 * Place an up/down staircase at given location
 */
static void place_random_stairs(int y, int x)
{
	/* Paranoia */
	if (!cave_clean_bold(y, x))
		return;

	/* Choose a staircase */
	if (!p_ptr->depth)
	{
		place_down_stairs(y, x);
	}
	else if (p_ptr->inside_special || (p_ptr->depth >= MAX_DEPTH - 1))
	{
		place_up_stairs(y, x);
	}
	else if (rand_int(100) < 50)
	{
		place_down_stairs(y, x);
	}
	else
	{
		place_up_stairs(y, x);
	}
}

/*
 * Place an altar at the given location
 */
static void place_altar(int y, int x)
{
	int alt, rar;

	while (TRUE)
	{
		alt = rand_int(MAX_GODS);
		rar = deity_info[alt].rarity % 4;

		if (p_ptr->depth < randnor(rar * 10, 3) || rand_int(rar) > 0)
			continue;

		break;
	}

	cave_feat[y][x] = FEAT_ALTAR_HEAD + alt;
}


/*
 * Place a locked door at the given location
 */
static void place_locked_door(int y, int x)
{
	/* Create locked door */
	cave_feat[y][x] = FEAT_DOOR_HEAD + randint(7);
}


/*
 * Place a secret door at the given location
 */
static void place_secret_door(int y, int x)
{
	/* Create secret door */
	cave_feat[y][x] = FEAT_SECRET;
}


/*
 * Place a random type of door at the given location
 */
static void place_random_door(int y, int x)
{
	int tmp;

	/* Choose an object */
	tmp = rand_int(1000);

	/* Open doors (300/1000) */
	if (tmp < 300)
	{
		/* Create open door */
		cave_feat[y][x] = FEAT_OPEN;
	}

	/* Broken doors (100/1000) */
	else if (tmp < 400)
	{
		/* Create broken door */
		cave_feat[y][x] = FEAT_BROKEN;
	}

	/* Secret doors (200/1000) */
	else if (tmp < 600)
	{
		/* Create secret door */
		cave_feat[y][x] = FEAT_SECRET;
	}

	/* Closed doors (300/1000) */
	else if (tmp < 900)
	{
		/* Create closed door */
		cave_feat[y][x] = FEAT_DOOR_HEAD + 0x00;
	}

	/* Locked doors (99/1000) */
	else if (tmp < 999)
	{
		/* Create locked door */
		cave_feat[y][x] = FEAT_DOOR_HEAD + randint(7);
	}

	/* Stuck doors (1/1000) */
	else
	{
		/* Create jammed door */
		cave_feat[y][x] = FEAT_DOOR_HEAD + 0x08 + rand_int(8);
	}
}



/*
 * Places some staircases near walls
 */
static void alloc_stairs(int feat, int num, int walls, bool force_room)
{
	int y, x, j, sy, sx;

	/* The walls and num parameters are mostly unused in the sector-based version */
	(void)walls;
	(void)num;

    if (p_ptr->inside_special == SPECIAL_DREAM) {
        /* Only place one exit */
        if (feat == FEAT_LESS) return; /* No up stairs */
        if (feat == FEAT_MORE) {
             /* Place Dream Exit instead of down stairs */
             feat = FEAT_DREAM_EXIT;
        }

        /* Place one randomly and exit */
        for (j = 0; j < 3000; j++) {
            y = rand_int(DUNGEON_HGT);
            x = rand_int(DUNGEON_WID);
            if (!cave_safe_bold(y, x)) continue;
            cave_feat[y][x] = feat;
            cave_info[y][x] |= CAVE_GLOW;
            return;
        }
        return;
    }

	/* Fallback for Town/Wilderness generation where 'dun' is not initialized */
	if (!dun)
	{
		for (j = 0; j < 3000; j++)
		{
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);
			if (!cave_safe_bold(y, x)) continue;

			if (!p_ptr->depth) {
				if (p_ptr->inside_special == SPECIAL_WILD) cave_feat[y][x] = FEAT_SHAFT;
				else cave_feat[y][x] = FEAT_MORE;
			} else if (p_ptr->inside_special == SPECIAL_QUEST || (p_ptr->depth >= MAX_DEPTH - 1)) {
				cave_feat[y][x] = FEAT_LESS;
			} else {
				cave_feat[y][x] = feat;
			}
			cave_info[y][x] |= CAVE_GLOW;
			return;
		}
		return;
	}

	/* Allocate exactly 1 stair per 2x2 block sector */
	for (sy = 0; sy < dun->row_rooms; sy += 2)
	{
		for (sx = 0; sx < dun->col_rooms; sx += 2)
		{
			int y1 = sy * BLOCK_HGT;
			int x1 = sx * BLOCK_WID;
			int y2 = y1 + (2 * BLOCK_HGT) - 1;
			int x2 = x1 + (2 * BLOCK_WID) - 1;

			/* Boundary check just in case */
			if (y2 >= DUNGEON_HGT) y2 = DUNGEON_HGT - 1;
			if (x2 >= DUNGEON_WID) x2 = DUNGEON_WID - 1;

			for (j = 0; j < 200; j++)
			{
				y = rand_range(y1, y2);
				x = rand_range(x1, x2);

				if (!cave_safe_bold(y, x))
					continue;

				/* Never land stairs in impassable deep water
				 * (common in swamp/ice biomes, Option 7) */
				if (cave_feat[y][x] == FEAT_DEEP_WATER)
					continue;

				if (force_room && !(cave_info[y][x] & CAVE_ROOM))
					continue;

				/* Town -- must go down */
				if (!p_ptr->depth)
				{
				  if (p_ptr->inside_special == SPECIAL_WILD) {
				    cave_feat[y][x] = FEAT_SHAFT;
				  } else {
				    cave_feat[y][x] = FEAT_MORE;
				  }
				}
				/* Quest -- must go up */
				else if (p_ptr->inside_special == SPECIAL_QUEST ||
					(p_ptr->depth >= MAX_DEPTH - 1))
				{
					cave_feat[y][x] = FEAT_LESS;
				}
				/* Requested type */
				else
				{
					cave_feat[y][x] = feat;
				}

				/* Make stairs visible from afar */
				cave_info[y][x] |= CAVE_GLOW;

				break;
			}
		}
	}
}




/*
 * Allocates some objects (using "place" and "type")
 */
static void alloc_object(int set, int typ, int num)
{
	int y, x, k;

	/* Place some objects */
	for (k = 0; k < num; k++)
	{
		/* Pick a "legal" spot */
		while (TRUE)
		{
			bool room;

			/* Location */
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);

			/* Require safe, naked floor grid */
			if (!cave_safe_bold(y, x))
				continue;

			/* Check for "room" */
			room = (cave_info[y][x] & (CAVE_ROOM)) ? TRUE : FALSE;

			/* Require corridor? */
			if ((set == ALLOC_SET_CORR) && room)
				continue;

			/* Require room? */
			if ((set == ALLOC_SET_ROOM) && !room)
				continue;

			/* Accept it */
			break;
		}

		/* Place something */
		switch (typ)
		{
			case ALLOC_TYP_RUBBLE:
			{
				place_rubble(y, x);
				break;
			}

			case ALLOC_TYP_TRAP:
			{
				place_trap(y, x);
				break;
			}

			case ALLOC_TYP_OBJECT:
			{
				place_object(y, x, FALSE, FALSE);
				break;
			}

			case ALLOC_TYP_ALTAR:
			{
				place_altar(y, x);
				break;
			}
		}
	}
}



/*
 * Places "streamers" of rock through dungeon
 *
 * Note that their are actually six different terrain features used
 * to represent streamers.  Three each of magma and quartz, one for
 * basic vein, one with hidden gold, and one with known gold.  The
 * hidden gold types are currently unused.
 */
static void build_streamer(int feat, int chance, int max_len)
{
	int i, tx, ty;
	int y, x, dir;
	int len = 0;


	/* Hack -- Choose starting point */
	y = rand_range(1, DUNGEON_HGT - 2);
	x = rand_range(1, DUNGEON_WID - 2);

	/* Choose a random compass direction */
	dir = ddd[rand_int(8)];

	/* Place streamer into dungeon */
	while (TRUE)
	{
		if (len >= max_len) break;
		len++;

		/* One grid per density */
		for (i = 0; i < DUN_STR_DEN; i++)
		{
			int d = DUN_STR_RNG;

			/* Pick a nearby grid */
			while (1)
			{
				ty = rand_spread(y, d);
				tx = rand_spread(x, d);
				if (!in_bounds(ty, tx))
					continue;
				break;
			}

			/* Only convert "granite" walls */
			if (cave_feat[ty][tx] < FEAT_WALL_EXTRA)
				continue;
			if (cave_feat[ty][tx] > FEAT_WALL_SOLID)
				continue;

			/* Clear previous contents, add proper vein type */
			cave_feat[ty][tx] = feat;

			/* Hack -- Add some (known) treasure */
			if (rand_int(chance) == 0)
				cave_feat[ty][tx] += 0x04;
		}

		/* Advance the streamer */
		y += ddy[dir];
		x += ddx[dir];

		/* Stop at dungeon edge */
		if (!in_bounds(y, x))
			break;
	}
}


/*
 *  Place streams of water, lava, & trees -KMW-
 * This routine varies the placement based on dungeon level
 * otherwise is similar to build_streamer
 */
static void build_streamer2(int feat, int killwall)
{
	int i, j, mid, tx, ty;
	int y, x, dir;
	int poolchance;
	int poolsize;

	poolchance = rand_int(100);

	/* Hack -- Choose starting point */
	y = rand_range(1, DUNGEON_HGT - 2);
	x = rand_range(1, DUNGEON_WID - 2);

	if (poolchance >= 5) /* 95% chance to be a streamer (poolchance < 5 is 5% lake) */
	{
		/* Agent-based Drunkard's Walk */
		int life = 500 + randint(1000);

		int current_sector = cave_sector[y][x];

		int steps_between_blobs = rand_range(2, 10);
		int blob_length_remaining = 0;
		int current_blob_radius = 0;

			while (life > 0)
			{
				if (blob_length_remaining > 0) {
					blob_length_remaining--;
				} else {
					steps_between_blobs--;
					if (steps_between_blobs <= 0) {
						blob_length_remaining = rand_range(2, 10);
						steps_between_blobs = rand_range(2, 10);
						current_blob_radius = rand_range(2, 5) / 2;
					} else {
						current_blob_radius = 0;
					}
				}
				bool is_blob = (current_blob_radius > 0);
				bool placed_island = FALSE;

				if (is_blob && rand_int(100) < 25)
				{
					placed_island = TRUE;
				}

				for (int dy = -current_blob_radius; dy <= current_blob_radius; dy++)
				{
					for (int dx = -current_blob_radius; dx <= current_blob_radius; dx++)
					{
						int cy = y + dy;
						int cx = x + dx;

						/* Do not mess up vaults */
						if (in_bounds(cy, cx) && !(cave_info[cy][cx] & CAVE_ICKY))
						{
							bool valid = TRUE;

							/* Streams can overwrite plain walls but not permanent walls, doors, stairs, or access points */
							if (cave_feat[cy][cx] >= FEAT_PERM_EXTRA || cave_feat[cy][cx] == FEAT_LESS || cave_feat[cy][cx] == FEAT_MORE || (cave_feat[cy][cx] >= FEAT_DOOR_HEAD && cave_feat[cy][cx] <= FEAT_DOOR_TAIL) || (cave_feat[cy][cx] >= FEAT_SLOPE && cave_feat[cy][cx] <= FEAT_ESCAPE_PIT))
							{
								valid = FALSE;
							}

							/* Streams cannot cut through True Dark Mazes */
							if (valid && in_bounds(cy, cx) && cave_sector[cy][cx] == SECTOR_DARK)
							{
								valid = FALSE;
							}

							/* Never cover a monster -- creatures placed earlier
							 * (guards, folly vaults, ambushes) would instantly die
							 * or get stuck in the stream. */
							if (valid && in_bounds(cy, cx) && cave_m_idx[cy][cx] != 0)
							{
								valid = FALSE;
							}

							if (valid)
							{
								if (dy == 0 && dx == 0 && placed_island)
								{
									cave_feat[cy][cx] = FEAT_FLOOR;
								}
								else
								{
									cave_feat[cy][cx] = feat;
								}
							}
						}
					}
				}

			/* Move to random adjacent tile */
			dir = ddd[rand_int(8)];
			int ny = y + ddy[dir];
			int nx = x + ddx[dir];

			if (in_bounds(ny, nx))
			{
				int next_sector = cave_sector[ny][nx];

				/* Sector overflow check (40% chance to overflow, 60% to stay within sector) */
				if (next_sector != current_sector)
				{
					if (rand_int(100) < 40)
					{
						current_sector = next_sector; /* Overflow allowed, update sector */
						y = ny;
						x = nx;
					}
					else
					{
						/* Try another direction next turn */
						continue;
					}
				}
				else
				{
					y = ny;
					x = nx;
				}
			}

			life--;
		}
	}
	else if (feat != FEAT_CHAOS_FOG)
	{ /* create pool */
		poolsize = 5 + randint(10);
		mid = poolsize / 2;
		/* One grid per density */
		for (i = 0; i < poolsize; i++)
		{
			for (j = 0; j < poolsize; j++)
			{
				tx = x + j;
				ty = y + i;

				if (!in_bounds(ty, tx))
					continue;

				if (i < mid)
				{
					if (j < mid)
					{
						if ((i + j + 1) < mid)
							continue;
					}
					else if (j > (mid + i))
						continue;
				}
				else if (j < mid)
				{
					if (i > (mid + j))
						continue;
				}
				else if ((i + j) > ((mid * 3) - 1))
					continue;

				/* Do not mess up vaults */
				if (cave_info[ty][tx] & CAVE_ICKY)
					continue;

				/* Only convert non-permanent features */
				if (cave_feat[ty][tx] >= FEAT_PERM_EXTRA)
					continue;
				if (cave_feat[ty][tx] == FEAT_LESS)
					continue;
				if (cave_feat[ty][tx] == FEAT_MORE)
					continue;
				if (cave_feat[ty][tx] >= FEAT_DOOR_HEAD && cave_feat[ty][tx] <= FEAT_DOOR_TAIL)
					continue;
				if (cave_feat[ty][tx] >= FEAT_SLOPE && cave_feat[ty][tx] <= FEAT_ESCAPE_PIT)
					continue;
				/* Never cover a monster with the pool. */
				if (cave_m_idx[ty][tx] != 0)
					continue;
				/* Clear previous contents, add proper vein type */
				cave_feat[ty][tx] = feat;
			}
		}
	}
}


/*
 * Build a destroyed level
 */
static void destroy_level(void)
{
	int y1, x1, y, x, k, t, n;

	object_type *o_ptr;
	object_type *o_nxt;


	/* Note destroyed levels */
	if (cheat_room)
		msg_print("Destroyed Level");

	/* Drop a few epi-centers (usually about two) */
	for (n = 0; n < randint(5); n++)
	{
		/* Pick an epi-center */
		x1 = rand_range(5, DUNGEON_WID - 1 - 5);
		y1 = rand_range(5, DUNGEON_HGT - 1 - 5);

		/* Big area of affect */
		for (y = (y1 - 15); y <= (y1 + 15); y++)
		{
			for (x = (x1 - 15); x <= (x1 + 15); x++)
			{
				/* Skip illegal grids */
				if (!in_bounds_fully(y, x))
					continue;

				/* Extract the distance */
				k = distance(y1, x1, y, x);

				/* Stay in the circle of death */
				if (k >= 16)
					continue;

				/* Delete the monster (if any) */
				delete_monster(y, x);

				/* Destroy valid grids */
				if (cave_valid_bold(y, x))
				{

					/* Delete objects */
					o_ptr = cave_o_idx[y][x];

					while (TRUE)
					{
						if (!o_ptr)
							break;

						o_nxt = o_ptr->next;
						remove_object(o_ptr);
						o_ptr = o_nxt;
					}

					/* Wall (or floor) type */
					t = rand_int(200);

					/* Granite */
					if (t < 20)
					{
						/* Create granite wall */
						cave_feat[y][x] = FEAT_WALL_EXTRA;
					}

					/* Quartz */
					else if (t < 70)
					{
						/* Create quartz vein */
						cave_feat[y][x] = FEAT_QUARTZ;
					}

					/* Magma */
					else if (t < 100)
					{
						/* Create magma vein */
						cave_feat[y][x] = FEAT_MAGMA;
					}

					/* Floor */
					else
					{
						/* Create floor */
						cave_feat[y][x] = FEAT_FLOOR;
					}

					/* No longer part of a room or vault */
					cave_info[y][x] &= ~(CAVE_ROOM | CAVE_ICKY);

					/* No longer illuminated or known */
					cave_info[y][x] &= ~(CAVE_MARK | CAVE_GLOW);
				}
			}
		}
	}
}
/*
 * Create up to "num" objects near the given coordinates
 * Only really called by some of the "vault" routines.
 */
static void vault_objects(int y, int x, int num)
{
	int i, j, k;

	/* Attempt to place 'num' objects */
	for (; num > 0; --num)
	{
		/* Try up to 11 spots looking for empty space */
		for (i = 0; i < 11; ++i)
		{
			/* Pick a random location */
			while (1)
			{
				j = rand_spread(y, 2);
				k = rand_spread(x, 3);
				if (!in_bounds(j, k))
					continue;
				break;
			}

			/* Require "clean" floor space */
			if (!cave_clean_bold(j, k))
				continue;

			/* Place an item */
			place_object(j, k, FALSE, FALSE);

			/* Placement accomplished */
			break;
		}
	}
}


/*
 * Place a trap with a given displacement of point
 */
static void vault_trap_aux(int y, int x, int yd, int xd)
{
	int count, y1, x1;

	/* Place traps */
	for (count = 0; count <= 5; count++)
	{
		/* Get a location */
		while (1)
		{
			y1 = rand_spread(y, yd);
			x1 = rand_spread(x, xd);
			if (!in_bounds(y1, x1))
				continue;
			break;
		}

		/* Require "naked" floor grids */
		if (!cave_naked_bold(y1, x1))
			continue;

		/* Place the trap */
		place_trap(y1, x1);

		/* Done */
		break;
	}
}


/*
 * Place some traps with a given displacement of given location
 */
static void vault_traps(int y, int x, int yd, int xd, int num)
{
	int i;

	for (i = 0; i < num; i++)
	{
		vault_trap_aux(y, x, yd, xd);
	}
}


/*
 * Hack -- Place some sleeping monsters near the given location
 */
static void vault_monsters(int y1, int x1, int flags)
{
	/* Place the monster (allow groups) */
	monster_level = p_ptr->depth + 2;
	place_monster(y1, x1, flags);
	monster_level = p_ptr->depth;
}


/*
 * Room building routines.
 *
 * Six basic room types:
 *   1 -- normal
 *   2 -- overlapping
 *   3 -- cross shaped
 *   4 -- large room with features
 *   5 -- monster nests
 *   6 -- monster pits
 *   7 -- simple vaults
 *   8 -- greater vaults
 *   9 -- themed vaults
 */


/*
 * Place a patrolling monster or guard
 */
static void place_guard(int y, int x, int r_idx, int guard_type)
{
    int m_idx = place_monster_aux(y, x, r_idx, MON_ALLOC_SLEEP);

    if (m_idx > 0) {
        setup_guard_post(m_idx, guard_type, y, x);
    }
}

/*
 * Place a patrol
 */
static void place_patrol(int y, int x, int r_idx, int patrol_type)
{
    int m_idx = place_monster_aux(y, x, r_idx, MON_ALLOC_SLEEP);

    if (m_idx > 0) {
        setup_monster_patrol(m_idx, patrol_type);
    }
}

/*
 * Generate guard posts in a room
 */
static void populate_guard_posts(int y1, int x1, int y2, int x2)
{
    int num_guards = 1 + rand_int(3);
    int i;

    for (i = 0; i < num_guards; i++) {
        int y, x;
        int tries = 0;

        while (tries++ < 100) {
            y = y1 + rand_int(y2 - y1);
            x = x1 + rand_int(x2 - x1);

            if (!cave_floor_bold(y, x)) continue;

            /* Prefer high value locations */
            if (rand_int(100) < 50) {
                /* Guard doorways */
                int dy, dx;
                for (dy = -1; dy <= 1; dy++) {
                    for (dx = -1; dx <= 1; dx++) {
                        if (cave_feat[y+dy][x+dx] >= FEAT_DOOR_HEAD &&
                            cave_feat[y+dy][x+dx] <= FEAT_DOOR_TAIL + 7) {
                            place_guard(y, x, 0, GUARD_POST_DOOR);
                            return;
                        }
                    }
                }
            }

            /* Guard high ground */
            if (get_elevation(y, x) > ELEV_GROUND && rand_int(100) < 60) {
                place_guard(y, x, 0, GUARD_POST_HIGHGROUND);
                return;
            }

            /* Regular guard post */
            place_guard(y, x, 0, GUARD_POST_ROOM);
            return;
        }
    }
}

/*
 * Type 1 -- normal rectangular rooms
 */
static void build_type1(int yval, int xval)
{
	int y, x, y2, x2;
	int y1, x1;
	byte *feat_row;
	u16b *info_row;

	bool light;


	/* Choose lite or dark */
	light = (p_ptr->depth <= randint(25));


	/* Pick a room size */
	y1 = yval - randint(4);
	y2 = yval + randint(3);
	x1 = xval - randint(11);
	x2 = xval + randint(11);


	/* Place a full floor under the room */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		feat_row = cave_feat[y];
		info_row = cave_info[y];
		for (x = x1 - 1; x <= x2 + 1; x++)
		{
			feat_row[x] = FEAT_FLOOR;
			info_row[x] |= (CAVE_ROOM);
			if (light)
				info_row[x] |= (CAVE_GLOW);
		}
	}

	/* Walls around the room */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		feat_row = cave_feat[y];
		feat_row[x1 - 1] = FEAT_WALL_OUTER;
		feat_row[x2 + 1] = FEAT_WALL_OUTER;
	}

	{
		byte *feat_row_top = cave_feat[y1 - 1];
		byte *feat_row_bottom = cave_feat[y2 + 1];
		for (x = x1 - 1; x <= x2 + 1; x++)
		{
			feat_row_top[x] = FEAT_WALL_OUTER;
			feat_row_bottom[x] = FEAT_WALL_OUTER;
		}
	}


	/* Hack -- Occasional pillar room */
	if (rand_int(20) == 0)
	{
		for (y = y1; y <= y2; y += 2)
		{
			feat_row = cave_feat[y];
			for (x = x1; x <= x2; x += 2)
			{
				feat_row[x] = FEAT_WALL_INNER;
			}
		}
	}

	/* Hack -- Occasional ragged-edge room */
	else if (rand_int(50) == 0)
	{
		for (y = y1 + 2; y <= y2 - 2; y += 2)
		{
			feat_row = cave_feat[y];
			feat_row[x1] = FEAT_WALL_INNER;
			feat_row[x2] = FEAT_WALL_INNER;
		}

		{
			byte *feat_row_top_ragged = cave_feat[y1];
			byte *feat_row_bottom_ragged = cave_feat[y2];
			for (x = x1 + 2; x <= x2 - 2; x += 2)
			{
				feat_row_top_ragged[x] = FEAT_WALL_INNER;
				feat_row_bottom_ragged[x] = FEAT_WALL_INNER;
			}
		}
	}

    /* Add guards to some rooms */
    if (rand_int(100) < 30 && p_ptr->depth > 5) {
        populate_guard_posts(y1, x1, y2, x2);
    }
}


/*
 * Type 2 -- Overlapping rectangular rooms
 */
static void build_type2(int yval, int xval)
{
	int y, x;
	int y1a, x1a, y2a, x2a;
	int y1b, x1b, y2b, x2b;

	bool light;



	/* Choose lite or dark */
	light = (p_ptr->depth <= randint(25));


	/* Determine extents of the first room */
	y1a = yval - randint(4);
	y2a = yval + randint(3);
	x1a = xval - randint(11);
	x2a = xval + randint(10);

	/* Determine extents of the second room */
	y1b = yval - randint(3);
	y2b = yval + randint(4);
	x1b = xval - randint(10);
	x2b = xval + randint(11);


	/* Place a full floor for room "a" */
	for (y = y1a - 1; y <= y2a + 1; y++)
	{
		for (x = x1a - 1; x <= x2a + 1; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
			cave_info[y][x] |= (CAVE_ROOM);
			if (light)
				cave_info[y][x] |= (CAVE_GLOW);
		}
	}

	/* Place a full floor for room "b" */
	for (y = y1b - 1; y <= y2b + 1; y++)
	{
		for (x = x1b - 1; x <= x2b + 1; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
			cave_info[y][x] |= (CAVE_ROOM);
			if (light)
				cave_info[y][x] |= (CAVE_GLOW);
		}
	}


	/* Place the walls around room "a" */
	for (y = y1a - 1; y <= y2a + 1; y++)
	{
		cave_feat[y][x1a - 1] = FEAT_WALL_OUTER;
		cave_feat[y][x2a + 1] = FEAT_WALL_OUTER;
	}
	for (x = x1a - 1; x <= x2a + 1; x++)
	{
		cave_feat[y1a - 1][x] = FEAT_WALL_OUTER;
		cave_feat[y2a + 1][x] = FEAT_WALL_OUTER;
	}

	/* Place the walls around room "b" */
	for (y = y1b - 1; y <= y2b + 1; y++)
	{
		cave_feat[y][x1b - 1] = FEAT_WALL_OUTER;
		cave_feat[y][x2b + 1] = FEAT_WALL_OUTER;
	}
	for (x = x1b - 1; x <= x2b + 1; x++)
	{
		cave_feat[y1b - 1][x] = FEAT_WALL_OUTER;
		cave_feat[y2b + 1][x] = FEAT_WALL_OUTER;
	}



	/* Replace the floor for room "a" */
	for (y = y1a; y <= y2a; y++)
	{
		for (x = x1a; x <= x2a; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
		}
	}

	/* Replace the floor for room "b" */
	for (y = y1b; y <= y2b; y++)
	{
		for (x = x1b; x <= x2b; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
		}
	}
}



/*
 * Type 3 -- Cross shaped rooms
 *
 * Builds a room at a row, column coordinate
 *
 * Room "a" runs north/south, and Room "b" runs east/east
 * So the "central pillar" runs from x1a,y1b to x2a,y2b.
 *
 * Note that currently, the "center" is always 3x3, but I think that
 * the code below will work (with "bounds checking") for 5x5, or even
 * for unsymetric values like 4x3 or 5x3 or 3x4 or 3x5, or even larger.
 */
static void build_type3(int yval, int xval)
{
	int y, x, dy, dx, wy, wx;
	int y1a, x1a, y2a, x2a;
	int y1b, x1b, y2b, x2b;

	bool light;



	/* Choose lite or dark */
	light = (p_ptr->depth <= randint(25));


	/* For now, always 3x3 */
	wx = wy = 1;

	/* Pick max vertical size (at most 4) */
	dy = rand_range(3, 4);

	/* Pick max horizontal size (at most 15) */
	dx = rand_range(3, 11);


	/* Determine extents of the north/south room */
	y1a = yval - dy;
	y2a = yval + dy;
	x1a = xval - wx;
	x2a = xval + wx;

	/* Determine extents of the east/west room */
	y1b = yval - wy;
	y2b = yval + wy;
	x1b = xval - dx;
	x2b = xval + dx;


	/* Place a full floor for room "a" */
	for (y = y1a - 1; y <= y2a + 1; y++)
	{
		for (x = x1a - 1; x <= x2a + 1; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
			cave_info[y][x] |= (CAVE_ROOM);
			if (light)
				cave_info[y][x] |= (CAVE_GLOW);
		}
	}

	/* Place a full floor for room "b" */
	for (y = y1b - 1; y <= y2b + 1; y++)
	{
		for (x = x1b - 1; x <= x2b + 1; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
			cave_info[y][x] |= (CAVE_ROOM);
			if (light)
				cave_info[y][x] |= (CAVE_GLOW);
		}
	}


	/* Place the walls around room "a" */
	for (y = y1a - 1; y <= y2a + 1; y++)
	{
		cave_feat[y][x1a - 1] = FEAT_WALL_OUTER;
		cave_feat[y][x2a + 1] = FEAT_WALL_OUTER;
	}
	for (x = x1a - 1; x <= x2a + 1; x++)
	{
		cave_feat[y1a - 1][x] = FEAT_WALL_OUTER;
		cave_feat[y2a + 1][x] = FEAT_WALL_OUTER;
	}

	/* Place the walls around room "b" */
	for (y = y1b - 1; y <= y2b + 1; y++)
	{
		cave_feat[y][x1b - 1] = FEAT_WALL_OUTER;
		cave_feat[y][x2b + 1] = FEAT_WALL_OUTER;
	}
	for (x = x1b - 1; x <= x2b + 1; x++)
	{
		cave_feat[y1b - 1][x] = FEAT_WALL_OUTER;
		cave_feat[y2b + 1][x] = FEAT_WALL_OUTER;
	}


	/* Replace the floor for room "a" */
	for (y = y1a; y <= y2a; y++)
	{
		for (x = x1a; x <= x2a; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
		}
	}

	/* Replace the floor for room "b" */
	for (y = y1b; y <= y2b; y++)
	{
		for (x = x1b; x <= x2b; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
		}
	}



	/* Special features (3/4) */
	switch (rand_int(4))
	{
			/* Large solid middle pillar */
		case 1:
		{
			for (y = y1b; y <= y2b; y++)
			{
				for (x = x1a; x <= x2a; x++)
				{
					cave_feat[y][x] = FEAT_WALL_INNER;
				}
			}
			break;
		}

			/* Inner treasure vault */
		case 2:
		{
			/* Build the vault */
			for (y = y1b; y <= y2b; y++)
			{
				cave_feat[y][x1a] = FEAT_WALL_INNER;
				cave_feat[y][x2a] = FEAT_WALL_INNER;
			}
			for (x = x1a; x <= x2a; x++)
			{
				cave_feat[y1b][x] = FEAT_WALL_INNER;
				cave_feat[y2b][x] = FEAT_WALL_INNER;
			}

			/* Place a secret door on the inner room */
			switch (rand_int(4))
			{
				case 0:
					place_secret_door(y1b, xval);
					break;
				case 1:
					place_secret_door(y2b, xval);
					break;
				case 2:
					place_secret_door(yval, x1a);
					break;
				case 3:
					place_secret_door(yval, x2a);
					break;
			}

			/* Place a treasure in the vault */
			place_object(yval, xval, FALSE, FALSE);

			/* Let's guard the treasure well */
			vault_monsters(yval, xval, MON_ALLOC_SLEEP | MON_ALLOC_HORDE);

			/* Traps naturally */
			vault_traps(yval, xval, 4, 4, rand_int(3) + 2);

			break;
		}

			/* Something else */
		case 3:
		{
			/* Occasionally pinch the center shut */
			if (rand_int(3) == 0)
			{
				/* Pinch the east/west sides */
				for (y = y1b; y <= y2b; y++)
				{
					if (y == yval)
						continue;
					cave_feat[y][x1a - 1] = FEAT_WALL_INNER;
					cave_feat[y][x2a + 1] = FEAT_WALL_INNER;
				}

				/* Pinch the north/south sides */
				for (x = x1a; x <= x2a; x++)
				{
					if (x == xval)
						continue;
					cave_feat[y1b - 1][x] = FEAT_WALL_INNER;
					cave_feat[y2b + 1][x] = FEAT_WALL_INNER;
				}

				/* Sometimes shut using secret doors */
				if (rand_int(3) == 0)
				{
					place_secret_door(yval, x1a - 1);
					place_secret_door(yval, x2a + 1);
					place_secret_door(y1b - 1, xval);
					place_secret_door(y2b + 1, xval);
				}
			}

			/* Occasionally put a "plus" in the center */
			else if (rand_int(3) == 0)
			{
				cave_feat[yval][xval] = FEAT_WALL_INNER;
				cave_feat[y1b][xval] = FEAT_WALL_INNER;
				cave_feat[y2b][xval] = FEAT_WALL_INNER;
				cave_feat[yval][x1a] = FEAT_WALL_INNER;
				cave_feat[yval][x2a] = FEAT_WALL_INNER;
			}

			/* Occasionally put a pillar in the center */
			else if (rand_int(3) == 0)
			{
				cave_feat[yval][xval] = FEAT_WALL_INNER;
			}

			break;
		}
	}
}


/*
 * Type 4 -- Large room with inner features
 *
 * Possible sub-types:
 *	1 - Just an inner room with one door
 *	2 - An inner room within an inner room
 *	3 - An inner room with pillar(s)
 *	4 - Inner room has a maze
 *	5 - A set of four inner rooms
 */
static void build_type4(int yval, int xval)
{
	int y, x, y1, x1;
	int y2, x2, tmp;

	bool light;



	/* Choose lite or dark */
	light = (p_ptr->depth <= randint(25));


	/* Large room */
	y1 = yval - 4;
	y2 = yval + 4;
	x1 = xval - 11;
	x2 = xval + 11;


	/* Place a full floor under the room */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		for (x = x1 - 1; x <= x2 + 1; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
			cave_info[y][x] |= (CAVE_ROOM);
			if (light)
				cave_info[y][x] |= (CAVE_GLOW);
		}
	}

	/* Outer Walls */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		cave_feat[y][x1 - 1] = FEAT_WALL_OUTER;
		cave_feat[y][x2 + 1] = FEAT_WALL_OUTER;
	}
	for (x = x1 - 1; x <= x2 + 1; x++)
	{
		cave_feat[y1 - 1][x] = FEAT_WALL_OUTER;
		cave_feat[y2 + 1][x] = FEAT_WALL_OUTER;
	}


	/* The inner room */
	y1 = y1 + 2;
	y2 = y2 - 2;
	x1 = x1 + 2;
	x2 = x2 - 2;

	/* The inner walls */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		cave_feat[y][x1 - 1] = FEAT_WALL_INNER;
		cave_feat[y][x2 + 1] = FEAT_WALL_INNER;
	}
	for (x = x1 - 1; x <= x2 + 1; x++)
	{
		cave_feat[y1 - 1][x] = FEAT_WALL_INNER;
		cave_feat[y2 + 1][x] = FEAT_WALL_INNER;
	}


	/* Inner room variations */
	switch (randint(5))
	{
			/* Just an inner room with a monster */
		case 1:

			/* Place a secret door */
			switch (randint(4))
			{
				case 1:
					place_secret_door(y1 - 1, xval);
					break;
				case 2:
					place_secret_door(y2 + 1, xval);
					break;
				case 3:
					place_secret_door(yval, x1 - 1);
					break;
				case 4:
					place_secret_door(yval, x2 + 1);
					break;
			}

			/* Place a monster in the room */
			vault_monsters(yval, xval, MON_ALLOC_SLEEP);

			break;


			/* Treasure Vault (with a door) */
		case 2:

			/* Place a secret door */
			switch (randint(4))
			{
				case 1:
					place_secret_door(y1 - 1, xval);
					break;
				case 2:
					place_secret_door(y2 + 1, xval);
					break;
				case 3:
					place_secret_door(yval, x1 - 1);
					break;
				case 4:
					place_secret_door(yval, x2 + 1);
					break;
			}

			/* Place another inner room */
			for (y = yval - 1; y <= yval + 1; y++)
			{
				for (x = xval - 1; x <= xval + 1; x++)
				{
					if ((x == xval) && (y == yval))
						continue;
					cave_feat[y][x] = FEAT_WALL_INNER;
				}
			}

			/* Place a locked door on the inner room */
			switch (randint(4))
			{
				case 1:
					place_locked_door(yval - 1, xval);
					break;
				case 2:
					place_locked_door(yval + 1, xval);
					break;
				case 3:
					place_locked_door(yval, xval - 1);
					break;
				case 4:
					place_locked_door(yval, xval + 1);
					break;
			}

			/* Monsters to guard the "treasure" */
			vault_monsters(yval, xval, MON_ALLOC_SLEEP | MON_ALLOC_HORDE);

			/* Object (80%) */
			if (rand_int(100) < 80)
			{
				place_object(yval, xval, FALSE, FALSE);
			}

			/* Stairs (20%) */
			else
			{
				place_random_stairs(yval, xval);
			}

			/* Traps to protect the treasure */
			vault_traps(yval, xval, 4, 10, 2 + randint(3));

			break;


			/* Inner pillar(s). */
		case 3:

			/* Place a secret door */
			switch (randint(4))
			{
				case 1:
					place_secret_door(y1 - 1, xval);
					break;
				case 2:
					place_secret_door(y2 + 1, xval);
					break;
				case 3:
					place_secret_door(yval, x1 - 1);
					break;
				case 4:
					place_secret_door(yval, x2 + 1);
					break;
			}

			/* Large Inner Pillar */
			for (y = yval - 1; y <= yval + 1; y++)
			{
				for (x = xval - 1; x <= xval + 1; x++)
				{
					cave_feat[y][x] = FEAT_WALL_INNER;
				}
			}

			/* Occasionally, two more Large Inner Pillars */
			if (rand_int(2) == 0)
			{
				tmp = randint(2);
				for (y = yval - 1; y <= yval + 1; y++)
				{
					for (x = xval - 5 - tmp; x <= xval - 3 - tmp; x++)
					{
						cave_feat[y][x] = FEAT_WALL_INNER;
					}
					for (x = xval + 3 + tmp; x <= xval + 5 + tmp; x++)
					{
						cave_feat[y][x] = FEAT_WALL_INNER;
					}
				}
			}

			/* Occasionally, some Inner rooms */
			if (rand_int(3) == 0)
			{
				/* Long horizontal walls */
				for (x = xval - 5; x <= xval + 5; x++)
				{
					cave_feat[yval - 1][x] = FEAT_WALL_INNER;
					cave_feat[yval + 1][x] = FEAT_WALL_INNER;
				}

				/* Close off the left/right edges */
				cave_feat[yval][xval - 5] = FEAT_WALL_INNER;
				cave_feat[yval][xval + 5] = FEAT_WALL_INNER;

				/* Secret doors (random top/bottom) */
				place_secret_door(yval - 3 + (randint(2) * 2), xval - 3);
				place_secret_door(yval - 3 + (randint(2) * 2), xval + 3);

				/* Monsters */
				vault_monsters(yval, xval - 2,
					MON_ALLOC_SLEEP | MON_ALLOC_HORDE);
				vault_monsters(yval, xval + 2,
					MON_ALLOC_SLEEP | MON_ALLOC_HORDE);

				/* Objects */
				if (rand_int(3) == 0)
					place_object(yval, xval - 2, FALSE, FALSE);
				if (rand_int(3) == 0)
					place_object(yval, xval + 2, FALSE, FALSE);
			}

			break;


			/* Maze inside. */
		case 4:

			/* Place a secret door */
			switch (randint(4))
			{
				case 1:
					place_secret_door(y1 - 1, xval);
					break;
				case 2:
					place_secret_door(y2 + 1, xval);
					break;
				case 3:
					place_secret_door(yval, x1 - 1);
					break;
				case 4:
					place_secret_door(yval, x2 + 1);
					break;
			}

			/* Maze (really a checkerboard) */
			for (y = y1; y <= y2; y++)
			{
				for (x = x1; x <= x2; x++)
				{
					if (0x1 & (x + y))
					{
						cave_feat[y][x] = FEAT_WALL_INNER;
					}
				}
			}

			/* Monsters just love mazes. */
			vault_monsters(yval, xval - 5,
				MON_ALLOC_SLEEP | MON_ALLOC_HORDE);
			vault_monsters(yval, xval + 5,
				MON_ALLOC_SLEEP | MON_ALLOC_HORDE);

			/* Traps make them entertaining. */
			vault_traps(yval, xval - 3, 2, 8, randint(3));
			vault_traps(yval, xval + 3, 2, 8, randint(3));

			/* Mazes should have some treasure too. */
			vault_objects(yval, xval, 3);

			break;


			/* Four small rooms. */
		case 5:

			/* Inner "cross" */
			for (y = y1; y <= y2; y++)
			{
				cave_feat[y][xval] = FEAT_WALL_INNER;
			}
			for (x = x1; x <= x2; x++)
			{
				cave_feat[yval][x] = FEAT_WALL_INNER;
			}

			/* Doors into the rooms */
			if (rand_int(100) < 50)
			{
				int i = randint(10);
				place_secret_door(y1 - 1, xval - i);
				place_secret_door(y1 - 1, xval + i);
				place_secret_door(y2 + 1, xval - i);
				place_secret_door(y2 + 1, xval + i);
			}
			else
			{
				int i = randint(3);
				place_secret_door(yval + i, x1 - 1);
				place_secret_door(yval - i, x1 - 1);
				place_secret_door(yval + i, x2 + 1);
				place_secret_door(yval - i, x2 + 1);
			}

			/* Treasure, centered at the center of the cross */
			vault_objects(yval, xval, 2 + randint(2));

			/* Gotta have some monsters. */
			vault_monsters(yval + 1, xval - 4,
				MON_ALLOC_SLEEP | MON_ALLOC_HORDE);
			vault_monsters(yval + 1, xval + 4,
				MON_ALLOC_SLEEP | MON_ALLOC_HORDE);
			vault_monsters(yval - 1, xval - 4,
				MON_ALLOC_SLEEP | MON_ALLOC_HORDE);
			vault_monsters(yval - 1, xval + 4,
				MON_ALLOC_SLEEP | MON_ALLOC_HORDE);

			break;
	}
}

/*
 * Type 5 -- Monster nests
 *
 * A monster nest is a "big" room, with an "inner" room, containing
 * a "collection" of monsters of a given type strewn about the room.
 *
 * The monsters are chosen from a set of 64 randomly selected monster
 * races, to allow the nest creation to fail instead of having "holes".
 *
 * Note the use of the "get_mon_num_prep()" function, and the special
 * "get_mon_num_hook()" restriction function, to prepare the "monster
 * allocation table" in such a way as to optimize the selection of
 * "appropriate" non-unique monsters for the nest.
 *
 * Currently, a monster nest is one of
 *   a nest of "jelly" monsters   (Dungeon level 5 and deeper)
 *   a nest of "animal" monsters  (Dungeon level 30 and deeper)
 *   a nest of "undead" monsters  (Dungeon level 50 and deeper)
 *
 * Note that the "get_mon_num()" function may (rarely) fail, in which
 * case the nest will be empty, and will not affect the level rating.
 *
 * Note that "monster nests" will never contain "unique" monsters.
 */
static void build_type5(int yval, int xval)
{
	int y, x, y1, x1, y2, x2;
	int biome = biome_clamp(cave_biome[yval][xval]);
	const biome_gen_data *bi = &biome_table[biome];

	if (seed_dungeon)
	{
		Rand_quick = FALSE;
	}


	/* Large room */
	y1 = yval - 4;
	y2 = yval + 4;
	x1 = xval - 11;
	x2 = xval + 11;


	/* Place the floor area (biome-styled approach, Option 5) */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		for (x = x1 - 1; x <= x2 + 1; x++)
		{
			byte feat = biome_pick_value(&bi->floor_fill);
			/* Never block the approach with impassable hazards */
			if (feat == FEAT_DEEP_LAVA || feat == FEAT_DEEP_WATER)
				feat = FEAT_FLOOR;
			cave_feat[y][x] = feat;
			cave_info[y][x] |= (CAVE_ROOM);
		}
	}

	/* Place the outer walls */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		cave_feat[y][x1 - 1] = FEAT_WALL_OUTER;
		cave_feat[y][x2 + 1] = FEAT_WALL_OUTER;
	}
	for (x = x1 - 1; x <= x2 + 1; x++)
	{
		cave_feat[y1 - 1][x] = FEAT_WALL_OUTER;
		cave_feat[y2 + 1][x] = FEAT_WALL_OUTER;
	}


	/* Advance to the center room */
	y1 = y1 + 2;
	y2 = y2 - 2;
	x1 = x1 + 2;
	x2 = x2 - 2;

	/* Keep the inner sanctum plain so the pit monster always has a spawn tile */
	for (y = y1; y <= y2; y++)
	{
		for (x = x1; x <= x2; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
		}
	}

	/* The inner walls (biome-styled) */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		cave_feat[y][x1 - 1] = bi->wall_inner;
		cave_feat[y][x2 + 1] = bi->wall_inner;
	}
	for (x = x1 - 1; x <= x2 + 1; x++)
	{
		cave_feat[y1 - 1][x] = bi->wall_inner;
		cave_feat[y2 + 1][x] = bi->wall_inner;
	}


	/* Place a secret door */
	switch (randint(4))
	{
		case 1:
			place_secret_door(y1 - 1, xval);
			break;
		case 2:
			place_secret_door(y2 + 1, xval);
			break;
		case 3:
			place_secret_door(yval, x1 - 1);
			break;
		case 4:
			place_secret_door(yval, x2 + 1);
			break;
	}

	/* Place a biome-themed monster, ensure escorts (Option 5). */
	place_biome_pit(yval, xval, MON_ALLOC_PIT, biome);

	/* Describe */
	if (cheat_room)
	{
		/* Room type */
		msg_format("Monster nest");
	}


	/* Increase the level rating */
	rating += 10;

	/* (Sometimes) Cause a "special feeling" (for "Monster Nests") */
	if ((p_ptr->depth <= 40) &&
		(randint(p_ptr->depth * p_ptr->depth + 1) < 300))
	{
		good_item_flag = TRUE;
	}


	if (seed_dungeon)
	{
		Rand_quick = TRUE;
	}
}



/*
 * Type 6 -- Monster pits
 *
 * A monster pit is a "big" room, with an "inner" room, containing
 * a "collection" of monsters of a given type organized in the room.
 *
 */
static void build_type6(int yval, int xval)
{
	int y, x, y1, x1, y2, x2;
	int biome = biome_clamp(cave_biome[yval][xval]);
	const biome_gen_data *bi = &biome_table[biome];


	/* Large room */
	y1 = yval - 4;
	y2 = yval + 4;
	x1 = xval - 11;
	x2 = xval + 11;

	if (seed_dungeon)
	{
		Rand_quick = FALSE;
	}


	/* Place the floor area (biome-styled approach, Option 5) */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		for (x = x1 - 1; x <= x2 + 1; x++)
		{
			byte feat = biome_pick_value(&bi->floor_fill);
			/* Never block the approach with impassable hazards */
			if (feat == FEAT_DEEP_LAVA || feat == FEAT_DEEP_WATER)
				feat = FEAT_FLOOR;
			cave_feat[y][x] = feat;
			cave_info[y][x] |= (CAVE_ROOM);
		}
	}

	/* Place the outer walls */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		cave_feat[y][x1 - 1] = FEAT_WALL_OUTER;
		cave_feat[y][x2 + 1] = FEAT_WALL_OUTER;
	}
	for (x = x1 - 1; x <= x2 + 1; x++)
	{
		cave_feat[y1 - 1][x] = FEAT_WALL_OUTER;
		cave_feat[y2 + 1][x] = FEAT_WALL_OUTER;
	}


	/* Advance to the center room */
	y1 = y1 + 2;
	y2 = y2 - 2;
	x1 = x1 + 2;
	x2 = x2 - 2;

	/* Keep the inner sanctum plain so the pit monster always has a spawn tile */
	for (y = y1; y <= y2; y++)
	{
		for (x = x1; x <= x2; x++)
		{
			cave_feat[y][x] = FEAT_FLOOR;
		}
	}

	/* The inner walls (biome-styled) */
	for (y = y1 - 1; y <= y2 + 1; y++)
	{
		cave_feat[y][x1 - 1] = bi->wall_inner;
		cave_feat[y][x2 + 1] = bi->wall_inner;
	}
	for (x = x1 - 1; x <= x2 + 1; x++)
	{
		cave_feat[y1 - 1][x] = bi->wall_inner;
		cave_feat[y2 + 1][x] = bi->wall_inner;
	}


	/* Place a secret door */
	switch (randint(4))
	{
		case 1:
			place_secret_door(y1 - 1, xval);
			break;
		case 2:
			place_secret_door(y2 + 1, xval);
			break;
		case 3:
			place_secret_door(yval, x1 - 1);
			break;
		case 4:
			place_secret_door(yval, x2 + 1);
			break;
	}

	/* Place biome-themed monsters, ensure escorts and groups (Option 5). */
	place_biome_pit(yval, xval, MON_ALLOC_PIT | MON_ALLOC_GROUP, biome);

	/* Message */
	if (cheat_room)
	{
		/* Room type */
		msg_format("Monster pit");
	}


	/* Increase the level rating */
	rating += 10;

	/* (Sometimes) Cause a "special feeling" (for "Monster Pits") */
	if ((p_ptr->depth <= 40) &&
		(randint(p_ptr->depth * p_ptr->depth + 1) < 300))
	{
		good_item_flag = TRUE;
	}

	if (seed_dungeon)
	{
		Rand_quick = TRUE;
	}
}








static char hook_vault_monster_param;
static char hook_vault_object_param;

static bool hook_vault_place_player = FALSE;


static bool hook_vault_monster(int r_idx)
{
	if (r_info[r_idx].d_char == hook_vault_monster_param)
		return TRUE;
	return FALSE;
}

static bool hook_vault_object(int k_idx)
{
	if (k_info[k_idx].d_char == hook_vault_object_param)
		return TRUE;
	return FALSE;
}

/*
 * Hack -- fill in "vault" rooms
 * Added parameter for quest type -KMW-
 * Modified to read extended vault information -KMW-
 */
static void build_vault(int yval, int xval, vault_type* v_ptr) {
	int xmax = v_ptr->wid;
	int ymax = v_ptr->hgt;
	cptr data = v_text + v_ptr->text;
	cptr mdata = vm_text + v_ptr->m_text;
	cptr t = data;
	cptr t2 = mdata;

	int dx, dy, x, y, i, j;


	bool town_symb = (v_ptr->typ == 10 || v_ptr->typ == 11 ||
			  v_ptr->typ == 12);

	bool wild_symb = (v_ptr->typ == 13);

	char datum;
	byte number;

	int mode = MON_ALLOC_SLEEP;

	i = 0;
	j = 0;

	/* Flag quest monsters as such. */
	if (v_ptr->typ == 99)
	{
		mode |= MON_ALLOC_QUEST;
	}

	/* Vaults are different even in persistent dungeons. */
	if (seed_dungeon)
	{
		Rand_quick = FALSE;
	}

	/* Get the first chunk of data. */
	datum = t[0];
	number = t[1];

	/* Place dungeon features. */
	for (dy = 0; dy < ymax; dy++) {
	  for (dx = 0; dx < xmax; dx++) {

	    /* Extract the location */
	    x = xval - (xmax / 2) + dx;
	    y = yval - (ymax / 2) + dy;


	    /* Place some dungeon features. */
	    if (datum != ' ' && datum != '-') {

	      /* Lay down a floor */
	      cave_feat[y][x] = FEAT_FLOOR;

	      /* Part of a vault */
	      cave_info[y][x] |= (CAVE_ROOM);

	      if (!town_symb && !wild_symb) {
		cave_info[y][x] |= (CAVE_ICKY);
	      }

	      /* Shop, 0-7 */
	      if (isdigit(datum) && datum < '8') {
		int feat = FEAT_SHOP_HEAD + (datum - '0');

		cave_feat[y][x] = feat;
	      }

	      /* Building, a-z */
	      if (islower(datum)) {
		int feat = FEAT_BLDG_HEAD + (datum - 'a');

		cave_feat[y][x] = feat;
	      }

	      /* Analyze the grid */
	      switch (datum) {

		/* Granite wall (outer) */
	      case '%':
		cave_feat[y][x] = FEAT_WALL_OUTER;
		break;

		/* Granite wall (inner) */
	      case '#':
		cave_feat[y][x] = FEAT_WALL_INNER;
		break;

		/* Rubble. */
	      case ':':
		cave_feat[y][x] = FEAT_RUBBLE;
		break;

		/* Magma. */
	      case '&':
		cave_feat[y][x] = FEAT_MAGMA;
		break;

		/* Quartz. */
	      case '$':
		cave_feat[y][x] = FEAT_QUARTZ;
		break;

		/* Permanent wall (inner) */
	      case 'X':
		cave_feat[y][x] = FEAT_PERM_INNER;
		break;

		/* Quest Entrance */
	      case 'Q':
		cave_feat[y][x] = FEAT_QUEST_ENTER;
		break;

		/* Quest Exit -KMW- */
	      case 'E':
		cave_feat[y][x] = FEAT_QUEST_EXIT;
		break;

		/* Stairs up (exit without completing) -KMW- */
	      case '<':
		cave_feat[y][x] = FEAT_LESS;
		break;

		/* Stairs down */
	      case '>':
		cave_feat[y][x] = FEAT_MORE;
		break;

		/* Random altar. */
	      case 'O':
		place_altar(y, x);
		break;

		/* Grass. */
	      case 'A':
		cave_feat[y][x] = FEAT_GRASS;
		break;

		/* Swamp. */
	      case 'B':
		cave_feat[y][x] = FEAT_SWAMP;
		break;

		/* Mud. */
	      case 'C':
		cave_feat[y][x] = FEAT_MUD;
		break;

		/* Shrub. */
	      case 'H':
		cave_feat[y][x] = FEAT_SHRUB;
		break;

		/* Rocky hill */
	      case 'I':
		cave_feat[y][x] = FEAT_ROCKY_HILL;
		break;

		/* Water (shallow) -KMW- */
	      case 'V':
		cave_feat[y][x] = FEAT_SHAL_WATER;
		break;

		/* Water (deep) -KMW- */
	      case 'W':
		cave_feat[y][x] = FEAT_DEEP_WATER;
		break;

		/* Fog. */
	      case 'J':
		cave_feat[y][x] = FEAT_FOG;
		break;

		/* Lava (shallow) -KMW- */
	      case 'K':
		cave_feat[y][x] = FEAT_SHAL_LAVA;
		break;

		/* Lava (deep) -KMW- */
	      case 'L':
		cave_feat[y][x] = FEAT_DEEP_LAVA;
		break;

		/* Chaos fog */
	      case 'F':
		cave_feat[y][x] = FEAT_CHAOS_FOG;
		break;

		/* Glyph of warding */
	      case ';':
		/* Always permanent */
		cave_info[y][x] |= (CAVE_ICKY);
		cave_feat[y][x] = FEAT_GLYPH;
		break;

		/* Trees */
	      case 'Y':
		cave_feat[y][x] = FEAT_TREES;
		break;

		/* Treasure/trap */
	      case '*':
		if (rand_int(100) < 50) {
		  place_trap(y, x);
		}
		break;

		/* Secret doors */
	      case '+':
		place_secret_door(y, x);
		break;

		/* Regular doors */
	      case 'D':
		/* Unlocked doors in the town. */
		if (town_symb)
		  cave_feat[y][x] = FEAT_DOOR_HEAD;
		else
		  cave_feat[y][x] = FEAT_DOOR_HEAD + randint(4);
		break;

		/* Trap */
	      case '^':
		place_trap(y, x);
		break;

		/* Generator */
	      case 'G':
		if (v_ptr->mon[0]) {
		  create_generator(v_ptr->mon[0], y, x);
		}
		break;

	      case 'M':
		cave_feat[y][x] = FEAT_MOUNTAIN;
		break;

		/* Store exit. */
	      case 'S':
		cave_feat[y][x] = FEAT_STORE_EXIT;
		break;

		/* Shaft. */
	      case 'U':
		cave_feat[y][x] = FEAT_SHAFT;
		break;
	      }
	    }


	    /* Advance. */
	    number--;

	    /* End of a run. */
	    if (!number) {
	      t += 2;

	      datum = t[0];
	      number = t[1];
	    }
	  }
	}


	/* Get the first chunk of data. */
	datum = t2[0];
	number = t2[1];

	/* Place dungeon monsters and objects. */
	for (dy = 0; dy < ymax; dy++) {
	  for (dx = 0; dx < xmax; dx++) {


	    /* Extract the location */
	    x = xval - (xmax / 2) + dx;
	    y = yval - (ymax / 2) + dy;


	    /* 
	     * Place some monsters/objects. 
	     */
	    if (datum != ' ' && datum != '-') {

	      /* Monsters, 0-9 */
	      if (isdigit(datum)) {
		int i = v_ptr->mon[(datum - '0')];

		/* What a disgusting hack -- allow unfair monsters in */
		/* vaults and such. */
		bool um_opt = unfair_monsters;

		unfair_monsters = TRUE;
		place_monster_aux(y, x, i, mode);
		unfair_monsters = um_opt;
	      }

	      /* Monsters, a-z, A-Z */
	      if (isalpha(datum)) {
		s16b r_idx;

		hook_vault_monster_param = datum;
		get_mon_num_hook = hook_vault_monster;
		get_mon_num_prep();

		r_idx = get_mon_num(p_ptr->depth);

		if (r_idx) {
		  /* What a disgusting hack -- allow unfair monsters in */
		  /* vaults and such. */
		  bool um_opt = unfair_monsters;

		  unfair_monsters = TRUE;
		  place_monster_aux(y, x, r_idx, mode);
		  unfair_monsters = um_opt;
		}

		get_mon_num_hook = NULL;
		get_mon_num_prep();
	      }

	      /* Place the object with that picture. */
	      if (strchr("!\"$(),~'/=?[\\]_{|}", datum)) {
		s16b k_idx;

		hook_vault_object_param = datum;
		get_obj_num_hook = hook_vault_object;
		get_obj_num_prep();

		k_idx = get_obj_num(p_ptr->depth);

		if (k_idx) {
		  object_type *o_ptr = new_object();

		  object_prep(o_ptr, k_idx);
		  apply_magic(o_ptr, p_ptr->depth, TRUE, FALSE, FALSE);

		  floor_carry(y, x, o_ptr);
		}

		get_obj_num_hook = NULL;
		get_obj_num_prep();
	      }

	      switch (datum) {
		/* Treasure/trap */
	      case '*':
		if (rand_int(100) < 50) {
		  place_object(y, x, FALSE, FALSE);
		}
		break;

		/* Treasure -KMW- (Was: 'T') */
	      case '.':
		if (rand_int(100) < 75) {
		  place_object(y, x, FALSE, FALSE);

		} else if (rand_int(100) < 80) {
		  place_object(y, x, TRUE, FALSE);

		} else {
		  place_object(y, x, TRUE, TRUE);
		}
		break;

		/* [Arena] Monster */
	      case '&':
		if (town_symb) {
		  place_monster_aux(y, x, 
				    arena_monsters[p_ptr->which_arena]
				    [p_ptr->arena_number[p_ptr->which_arena]],
				    MON_ALLOC_ARENA | MON_ALLOC_JUST_ONE);
		} else {
		  monster_level = p_ptr->depth + 5;
		  place_monster(y, x, mode);
		  monster_level = p_ptr->depth;
		}
		break;

		/* Meaner monster (Was: '@') */
	      case ';':
		monster_level = p_ptr->depth + 11;
		place_monster(y, x, mode);
		monster_level = p_ptr->depth;
		break;

		/* Meaner monster, plus treasure (Was: '9') */
	      case '#':
		monster_level = p_ptr->depth + 9;
		place_monster(y, x, mode);
		monster_level = p_ptr->depth;
		object_level = p_ptr->depth + 7;
		place_object(y, x, TRUE, FALSE);
		object_level = p_ptr->depth;
		break;

		/* Nasty monster and treasure (Was: '8') */
	      case '^':
		monster_level = p_ptr->depth + 40;
		place_monster(y, x, mode);
		monster_level = p_ptr->depth;
		object_level = p_ptr->depth + 20;
		place_object(y, x, TRUE, TRUE);
		object_level = p_ptr->depth;
		break;

		/* Monster and/or object (Was: ',') */
	      case ':':
		if (rand_int(100) < 50) {
		  monster_level = p_ptr->depth + 3;
		  place_monster(y, x, mode);
		  monster_level = p_ptr->depth;
		}
		
		if (rand_int(100) < 50) {
		  object_level = p_ptr->depth + 7;
		  place_object(y, x, FALSE, FALSE);
		  object_level = p_ptr->depth;
		}
		break;

		/* Player position for quests (Was: 'P') */
	      case '@':
		if (p_ptr->inside_special != SPECIAL_WILD ||
		    hook_vault_place_player) {
		  player_place(y, x);
		}

		break;
	      }
	    }


	    /* Advance. */
	    number--;

	    /* End of a run. */
	    if (!number) {
	      t2 += 2;

	      datum = t2[0];
	      number = t2[1];
	    }

	  }
	}

	if (seed_dungeon)
	{
		Rand_quick = TRUE;
	}
}



/*
 * Type 7 -- simple vaults (see "v_info.txt")
 */
static void build_type7(int yval, int xval)
{
	vault_type *v_ptr;

	/* Pick a lesser vault */
	while (TRUE)
	{
		/* Access a random vault record */
		v_ptr = &v_info[rand_int(MAX_V_IDX)];

		/* Accept the first lesser vault */
		if (v_ptr->typ == 7)
			break;
	}

	/* Message */
	if (cheat_room)
		msg_print("Lesser Vault");

	/* Boost the rating */
	rating += v_ptr->rat;

	/* (Sometimes) Cause a special feeling */
	if ((p_ptr->depth <= 50) ||
		(randint((p_ptr->depth - 40) * (p_ptr->depth - 40) + 1) < 400))
	{
		good_item_flag = TRUE;
	}

	/* Hack -- Build the vault */
	build_vault(yval, xval, v_ptr);
}



/*
 * Type 8 -- greater vaults (see "v_info.txt")
 */
static void build_type8(int yval, int xval)
{
	vault_type *v_ptr;

	/* Pick a lesser vault */
	while (TRUE)
	{
		/* Access a random vault record */
		v_ptr = &v_info[rand_int(MAX_V_IDX)];

		/* Accept the first greater vault */
		if (v_ptr->typ == 8)
			break;
	}

	/* Message */
	if (cheat_room)
		msg_print("Greater Vault");

	/* Boost the rating */
	rating += v_ptr->rat;

	/* (Sometimes) Cause a special feeling */
	if ((p_ptr->depth <= 50) ||
		(randint((p_ptr->depth - 40) * (p_ptr->depth - 40) + 1) < 400))
	{
		good_item_flag = TRUE;
	}

	/* Hack -- Build the vault */
	build_vault(yval, xval, v_ptr);
}


/*
 * Type 9 -- themed vaults (see "v_info.txt")
 */
static void build_type9(int yval, int xval)
{
	vault_type *v_ptr;
	int vindex;

	/* Pick a lesser vault */
	while (TRUE)
	{
		/* Access a random vault record */
		vindex = rand_int(MAX_V_IDX);
		v_ptr = &v_info[vindex];

		/* Accept the first greater vault */
		if (v_ptr->typ == 9)
			break;
	}

	/* Message */
	if (cheat_room)
		msg_format("Themed Vault %d", vindex);

	/* Boost the rating */
	rating += v_ptr->rat;

	/* (Sometimes) Cause a special feeling */
	if ((p_ptr->depth <= 50) ||
		(randint((p_ptr->depth - 40) * (p_ptr->depth - 40) + 1) < 400))
	{
		good_item_flag = TRUE;
	}

	/* Hack -- Build the vault */
	build_vault(yval, xval, v_ptr);
}



/*
 * Constructs a tunnel using a drunken walker algorithm
 */
static void build_tunnel_winding(int row1, int col1, int row2, int col2)
{
	int y, x;
	int loop_max = 20000;
	int loop = 0;

	bool door_flag = FALSE;

	/* Reset the arrays */
	dun->tunn_n = 0;
	dun->wall_n = 0;
    dun->door_n = 0;

	y = row1;
	x = col1;

	while ((y != row2 || x != col2) && loop < loop_max)
	{
		loop++;

		int dir_y = 0;
		int dir_x = 0;

		/* 60% chance to move towards target */
		if (rand_int(100) < 60)
		{
			if (y < row2) dir_y = 1;
			else if (y > row2) dir_y = -1;

			if (x < col2) dir_x = 1;
			else if (x > col2) dir_x = -1;

			if (y == row2) dir_y = 0;
			if (x == col2) dir_x = 0;

			/* If diagonal, pick one component randomly */
			if (dir_y != 0 && dir_x != 0)
			{
				if (rand_int(2) == 0) dir_x = 0;
				else dir_y = 0;
			}
		}
		else
		{
			/* Random move */
			int d = rand_int(4);
			dir_y = ddy_ddd[d];
			dir_x = ddx_ddd[d];
		}

		if (!in_bounds(y + dir_y, x + dir_x)) continue;

		/* Move */
		y += dir_y;
		x += dir_x;

		/* Logic from build_tunnel to handle walls/doors/etc */

		/* Avoid the edge of the dungeon */
		if (cave_feat[y][x] == FEAT_PERM_SOLID) continue;
		if (cave_feat[y][x] == FEAT_PERM_OUTER) continue;
		if (cave_feat[y][x] == FEAT_WALL_SOLID) continue;

		/* Avoid tunneling through hills and pits -- route around them
		 * (see build_tunnel). */
		if (cave_feat[y][x] == FEAT_HILL_TOP ||
			cave_feat[y][x] == FEAT_ROCKY_HILL ||
			cave_feat[y][x] == FEAT_PIT ||
			cave_feat[y][x] == FEAT_OIL_HILL ||
			cave_feat[y][x] == FEAT_OIL_BURNING_HILL ||
			cave_feat[y][x] == FEAT_OIL_PIT ||
			cave_feat[y][x] == FEAT_OIL_BURNING_PIT)
			continue;

		/* Pierce "outer" walls of rooms */
		if (cave_feat[y][x] == FEAT_WALL_OUTER)
		{
			/* Never pierce vault outer walls. */
			if (cave_info[y][x] & CAVE_ICKY)
				continue;

			if (dun->wall_n >= WALL_MAX - 1) break;

            /* Check next step to avoid immediate re-entry? */
            /* Simplified: just mark as wall piercing */

			/* Save the wall location */
			if (dun->wall_n < WALL_MAX)
			{
				dun->wall[dun->wall_n].y = y;
				dun->wall[dun->wall_n].x = x;
				dun->wall_n++;
			}

            /* We don't implement the complex solid wall conversion here for simplicity,
               or we should? The original code does it to prevent silly doors.
               Let's skip it for now or copy it if needed.
               The user asked for winding corridors. */
		}
		/* Travel quickly through rooms */
		else if (cave_info[y][x] & (CAVE_ROOM))
		{
			/* Do nothing, just pass through */
		}
		/* Tunnel through all other walls */
		else if (cave_feat[y][x] >= FEAT_WALL_EXTRA)
		{
			/* Never carve through vault walls. */
			if (cave_info[y][x] & CAVE_ICKY)
				continue;

			if (dun->tunn_n >= TUNN_MAX - 1) break;

			if (dun->tunn_n < TUNN_MAX)
			{
				dun->tunn[dun->tunn_n].y = y;
				dun->tunn[dun->tunn_n].x = x;
				dun->tunn_n++;
			}
			door_flag = FALSE;
		}
		/* Handle corridor intersections */
		else
		{
			if (!door_flag)
			{
				if (dun->door_n < DOOR_MAX)
				{
					dun->door[dun->door_n].y = y;
					dun->door[dun->door_n].x = x;
					dun->door_n++;
				}
				door_flag = TRUE;
			}
		}
	}

    /* Fallback if failed to reach target */
    if (loop >= loop_max) {
        build_tunnel(row1, col1, row2, col2);
        return;
    }

	/* Apply changes */
	int i;
	for (i = 0; i < dun->tunn_n; i++)
	{
		/* A dug corridor is ground-level: reset elevation so a tunnel cut
		 * through a hill is flat, walkable ground rather than an elevated
		 * ridge that needs access features. */
		set_elevation(dun->tunn[i].y, dun->tunn[i].x, ELEV_GROUND);
		cave_feat[dun->tunn[i].y][dun->tunn[i].x] = FEAT_FLOOR;
	}
	for (i = 0; i < dun->wall_n; i++)
	{
		set_elevation(dun->wall[i].y, dun->wall[i].x, ELEV_GROUND);
		cave_feat[dun->wall[i].y][dun->wall[i].x] = FEAT_FLOOR;
		if (rand_int(100) < DUN_TUN_PEN) place_random_door(dun->wall[i].y, dun->wall[i].x);
	}
}

/*
 * Constructs a tunnel between two points
 *
 * This function must be called BEFORE any streamers are created,
 * since we use the special "granite wall" sub-types to keep track
 * of legal places for corridors to pierce rooms.
 *
 * We use "door_flag" to prevent excessive construction of doors
 * along overlapping corridors.
 *
 * We queue the tunnel grids to prevent door creation along a corridor
 * which intersects itself.
 *
 * We queue the wall piercing grids to prevent a corridor from leaving
 * a room and then coming back in through the same entrance.
 *
 * We "pierce" grids which are "outer" walls of rooms, and when we
 * do so, we change all adjacent "outer" walls of rooms into "solid"
 * walls so that no two corridors may use adjacent grids for exits.
 *
 * The "solid" wall check prevents corridors from "chopping" the
 * corners of rooms off, as well as "silly" door placement, and
 * "excessively wide" room entrances.
 *
 * Useful "feat" values:
 *   FEAT_WALL_EXTRA -- granite walls
 *   FEAT_WALL_INNER -- inner room walls
 *   FEAT_WALL_OUTER -- outer room walls
 *   FEAT_WALL_SOLID -- solid room walls
 *   FEAT_PERM_EXTRA -- shop walls (perma)
 *   FEAT_PERM_INNER -- inner room walls (perma)
 *   FEAT_PERM_OUTER -- outer room walls (perma)
 *   FEAT_PERM_SOLID -- dungeon border (perma)
 */
static void build_tunnel(int row1, int col1, int row2, int col2)
{
	int i, y, x;
	int tmp_row, tmp_col;
	int row_dir, col_dir;
	int start_row, start_col;
	int main_loop_count = 0;

	bool door_flag = FALSE;



	/* Reset the arrays */
	dun->tunn_n = 0;
	dun->wall_n = 0;

	/* Save the starting location */
	start_row = row1;
	start_col = col1;

	/* Start out in the correct direction */
	correct_dir(&row_dir, &col_dir, row1, col1, row2, col2);

	/* Keep going until done (or bored) */
	while ((row1 != row2) || (col1 != col2))
	{
		/* Mega-Hack -- Paranoia -- prevent infinite loops */
		if (main_loop_count++ > 2000)
			break;

		/* Allow bends in the tunnel */
		if (rand_int(100) < DUN_TUN_CHG)
		{
			/* Acquire the correct direction */
			correct_dir(&row_dir, &col_dir, row1, col1, row2, col2);

			/* Random direction */
			if (rand_int(100) < DUN_TUN_RND)
			{
				rand_dir(&row_dir, &col_dir);
			}
		}

		/* Get the next location */
		tmp_row = row1 + row_dir;
		tmp_col = col1 + col_dir;


		/* Do not leave the dungeon!!! XXX XXX */
		while (!in_bounds_fully(tmp_row, tmp_col))
		{
			/* Acquire the correct direction */
			correct_dir(&row_dir, &col_dir, row1, col1, row2, col2);

			/* Random direction */
			if (rand_int(100) < DUN_TUN_RND)
			{
				rand_dir(&row_dir, &col_dir);
			}

			/* Get the next location */
			tmp_row = row1 + row_dir;
			tmp_col = col1 + col_dir;
		}


		/* Avoid the edge of the dungeon */
		if (cave_feat[tmp_row][tmp_col] == FEAT_PERM_SOLID)
			continue;

		/* Avoid the edge of vaults */
		if (cave_feat[tmp_row][tmp_col] == FEAT_PERM_OUTER)
			continue;

		/* Avoid "solid" granite walls */
		if (cave_feat[tmp_row][tmp_col] == FEAT_WALL_SOLID)
			continue;

		/* Avoid tunneling through hills and pits -- they are elevated
		 * terrain to be climbed (via ramps/stairs), not rock to be dug
		 * through.  Routing around them keeps hills intact instead of
		 * isolating sections or leaving blocked corridor stubs. */
		if (cave_feat[tmp_row][tmp_col] == FEAT_HILL_TOP ||
			cave_feat[tmp_row][tmp_col] == FEAT_ROCKY_HILL ||
			cave_feat[tmp_row][tmp_col] == FEAT_PIT ||
			cave_feat[tmp_row][tmp_col] == FEAT_OIL_HILL ||
			cave_feat[tmp_row][tmp_col] == FEAT_OIL_BURNING_HILL ||
			cave_feat[tmp_row][tmp_col] == FEAT_OIL_PIT ||
			cave_feat[tmp_row][tmp_col] == FEAT_OIL_BURNING_PIT)
			continue;

		/* Pierce "outer" walls of rooms */
		if (cave_feat[tmp_row][tmp_col] == FEAT_WALL_OUTER)
		{
			/* Never pierce the outer walls of vaults -- generation tunnels
			 * must not open special rooms holding out-of-depth monsters. */
			if (cave_info[tmp_row][tmp_col] & CAVE_ICKY)
				continue;

			/* Acquire the "next" location */
			y = tmp_row + row_dir;
			x = tmp_col + col_dir;

			/* Hack -- Avoid outer/solid permanent walls */
			if (cave_feat[y][x] == FEAT_PERM_SOLID)
				continue;
			if (cave_feat[y][x] == FEAT_PERM_OUTER)
				continue;

			/* Hack -- Avoid outer/solid granite walls */
			if (cave_feat[y][x] == FEAT_WALL_OUTER)
				continue;
			if (cave_feat[y][x] == FEAT_WALL_SOLID)
				continue;

			/* Accept this location */
			row1 = tmp_row;
			col1 = tmp_col;

			/* Save the wall location */
			if (dun->wall_n < WALL_MAX)
			{
				dun->wall[dun->wall_n].y = row1;
				dun->wall[dun->wall_n].x = col1;
				dun->wall_n++;
			}

			/* Forbid re-entry near this piercing */
			for (y = row1 - 1; y <= row1 + 1; y++)
			{
				for (x = col1 - 1; x <= col1 + 1; x++)
				{
					/* Convert adjacent "outer" walls as "solid" walls */
					if (cave_feat[y][x] == FEAT_WALL_OUTER)
					{
						/* Change the wall to a "solid" wall */
						cave_feat[y][x] = FEAT_WALL_SOLID;
					}
				}
			}
		}

		/* Travel quickly through rooms */
		else if (cave_info[tmp_row][tmp_col] & (CAVE_ROOM))
		{
			/* Accept the location */
			row1 = tmp_row;
			col1 = tmp_col;
		}

		/* Tunnel through all other walls */
		else if (cave_feat[tmp_row][tmp_col] >= FEAT_WALL_EXTRA)
		{
			/* Never carve through vault walls either. */
			if (cave_info[tmp_row][tmp_col] & CAVE_ICKY)
				continue;

			/* Accept this location */
			row1 = tmp_row;
			col1 = tmp_col;

			/* Save the tunnel location */
			if (dun->tunn_n < TUNN_MAX)
			{
				dun->tunn[dun->tunn_n].y = row1;
				dun->tunn[dun->tunn_n].x = col1;
				dun->tunn_n++;
			}

			/* Allow door in next grid */
			door_flag = FALSE;
		}

		/* Handle corridor intersections or overlaps */
		else
		{
			/* Accept the location */
			row1 = tmp_row;
			col1 = tmp_col;

			/* Collect legal door locations */
			if (!door_flag)
			{
				/* Save the door location */
				if (dun->door_n < DOOR_MAX)
				{
					dun->door[dun->door_n].y = row1;
					dun->door[dun->door_n].x = col1;
					dun->door_n++;
				}

				/* No door in next grid */
				door_flag = TRUE;
			}

			/* Hack -- allow pre-emptive tunnel termination */
			if (rand_int(100) >= DUN_TUN_CON)
			{
				/* Distance between row1 and start_row */
				tmp_row = row1 - start_row;
				if (tmp_row < 0)
					tmp_row = (-tmp_row);

				/* Distance between col1 and start_col */
				tmp_col = col1 - start_col;
				if (tmp_col < 0)
					tmp_col = (-tmp_col);

				/* Terminate the tunnel */
				if ((tmp_row > 10) || (tmp_col > 10))
					break;
			}
		}
	}


	/* Turn the tunnel into corridor */
	for (i = 0; i < dun->tunn_n; i++)
	{
		/* Access the grid */
		y = dun->tunn[i].y;
		x = dun->tunn[i].x;

		/* A dug corridor is ground-level: reset elevation so a tunnel cut
		 * through a hill is flat, walkable ground. */
		set_elevation(y, x, ELEV_GROUND);

		/* Clear previous contents, add a floor */
		cave_feat[y][x] = FEAT_FLOOR;
	}


	/* Apply the piercings that we found */
	for (i = 0; i < dun->wall_n; i++)
	{
		/* Access the grid */
		y = dun->wall[i].y;
		x = dun->wall[i].x;

		/* A pierced wall opening is ground-level too. */
		set_elevation(y, x, ELEV_GROUND);

		/* Convert to floor grid */
		cave_feat[y][x] = FEAT_FLOOR;

		/* Occasional doorway */
		if (rand_int(100) < DUN_TUN_PEN)
		{
			/* Place a random door */
			place_random_door(y, x);
		}
	}
}




/*
 * Count the number of "corridor" grids adjacent to the given grid.
 *
 * Note -- Assumes "in_bounds_fully(y1, x1)"
 *
 * This routine currently only counts actual "empty floor" grids
 * which are not in rooms.  We might want to also count stairs,
 * open doors, closed doors, etc.  XXX XXX
 */
static int next_to_corr(int y1, int x1)
{
	int i, y, x, k = 0;


	/* Scan adjacent grids */
	for (i = 0; i < 4; i++)
	{
		/* Extract the location */
		y = y1 + ddy_ddd[i];
		x = x1 + ddx_ddd[i];

		/* Skip non floors */
		if (!cave_floor_bold(y, x))
			continue;

		/* Skip non "empty floor" grids */
		if (cave_feat[y][x] != FEAT_FLOOR)
			continue;

		/* Skip grids inside rooms */
		if (cave_info[y][x] & (CAVE_ROOM))
			continue;

		/* Count these grids */
		k++;
	}

	/* Return the number of corridors */
	return (k);
}


/*
 * Determine if the given location is "between" two walls,
 * and "next to" two corridor spaces.  XXX XXX XXX
 *
 * Assumes "in_bounds_fully(y,x)"
 */
static bool possible_doorway(int y, int x)
{
	/* Count the adjacent corridors */
	if (next_to_corr(y, x) >= 2)
	{
		/* Check Vertical */
		if ((cave_feat[y - 1][x] >= FEAT_MAGMA) &&
			(cave_feat[y + 1][x] >= FEAT_MAGMA))
		{
			return (TRUE);
		}

		/* Check Horizontal */
		if ((cave_feat[y][x - 1] >= FEAT_MAGMA) &&
			(cave_feat[y][x + 1] >= FEAT_MAGMA))
		{
			return (TRUE);
		}
	}

	/* No doorway */
	return (FALSE);
}


/*
 * Places door at y, x position if at least 2 walls found
 */
static void try_door(int y, int x)
{
	/* Paranoia */
	if (!in_bounds(y, x))
		return;

	/* Ignore walls */
	if (cave_feat[y][x] >= FEAT_MAGMA)
		return;

	/* Ignore room grids */
	if (cave_info[y][x] & (CAVE_ROOM))
		return;

	/* Occasional door (if allowed) */
	if ((rand_int(100) < DUN_TUN_JCT) && possible_doorway(y, x))
	{
		/* Place a door */
		place_random_door(y, x);
	}
}




/*
 * Type 12 -- Circular rooms
 */
static void build_type12(int yval, int xval)
{
	int y, x, rad;
	bool light = (p_ptr->depth <= randint(25));

	/* Pick a radius */
	rad = rand_range(3, 7);

	/* Place floor */
	for (y = yval - rad; y <= yval + rad; y++)
	{
		for (x = xval - rad; x <= xval + rad; x++)
		{
			if (!in_bounds(y, x)) continue;
			if (distance(yval, xval, y, x) <= rad)
			{
				cave_feat[y][x] = FEAT_FLOOR;
				cave_info[y][x] |= (CAVE_ROOM);
				if (light) cave_info[y][x] |= (CAVE_GLOW);
			}
		}
	}

	/* Place walls */
	for (y = yval - rad - 1; y <= yval + rad + 1; y++)
	{
		for (x = xval - rad - 1; x <= xval + rad + 1; x++)
		{
			if (!in_bounds(y, x)) continue;
			/* If not floor, and next to floor, make wall */
			if (cave_feat[y][x] != FEAT_FLOOR)
			{
				bool next_to_floor = FALSE;
				int dy, dx;
				for (dy = -1; dy <= 1; dy++)
				{
					for (dx = -1; dx <= 1; dx++)
					{
						if (in_bounds(y+dy, x+dx) && cave_feat[y+dy][x+dx] == FEAT_FLOOR)
						{
							next_to_floor = TRUE;
						}
					}
				}
				if (next_to_floor)
				{
					cave_feat[y][x] = FEAT_WALL_OUTER;
				}
			}
		}
	}
}

/*
 * Type 13 -- Composite Rooms (L and T shapes)
 */
static void build_type13(int yval, int xval)
{
	int i;
	int num_rects = rand_range(2, 3);
	bool light = (p_ptr->depth <= randint(25));

	/* We want them to overlap or touch to form a single room */

	for (i = 0; i < num_rects; i++)
	{
		int y1, x1, y2, x2;
		int h = rand_range(3, 9);
		int w = rand_range(3, 9);

		/* Offset from center */
		int oy = rand_range(-4, 4);
		int ox = rand_range(-4, 4);

		if (i == 0) { oy = 0; ox = 0; }

		y1 = yval + oy - h/2;
		y2 = y1 + h;
		x1 = xval + ox - w/2;
		x2 = x1 + w;

		/* Paint Floor */
		int y, x;
		for (y = y1; y <= y2; y++)
		{
			for (x = x1; x <= x2; x++)
			{
				if (!in_bounds(y, x)) continue;
				cave_feat[y][x] = FEAT_FLOOR;
				cave_info[y][x] |= (CAVE_ROOM);
				if (light) cave_info[y][x] |= (CAVE_GLOW);
			}
		}
	}

	/* Walls around the composite blob */
	int y, x;
	for (y = yval - 15; y <= yval + 15; y++)
	{
		for (x = xval - 15; x <= xval + 15; x++)
		{
			if (!in_bounds(y, x)) continue;
			if (cave_feat[y][x] == FEAT_FLOOR) continue;

			bool next_to_floor = FALSE;
			int dy, dx;
			for (dy = -1; dy <= 1; dy++)
			{
				for (dx = -1; dx <= 1; dx++)
				{
					if (in_bounds(y+dy, x+dx) && cave_feat[y+dy][x+dx] == FEAT_FLOOR)
					{
						next_to_floor = TRUE;
					}
				}
			}
			if (next_to_floor)
			{
				cave_feat[y][x] = FEAT_WALL_OUTER;
			}
		}
	}
}

/*
 * Type 14 -- Organic Cavern (Cellular Automata)
 */
static void build_type14(int yval, int xval)
{
	int y, x, i;
	bool light = (p_ptr->depth <= randint(25));

	int h = 20;
	int w = 20;
	int y1 = yval - h/2;
	int x1 = xval - w/2;

	/* Temp grid */
	bool grid[22][22];
	bool next_grid[22][22];

	/* Init random noise */
	for (y = 0; y < h+2; y++)
	{
		for (x = 0; x < w+2; x++)
		{
			if (y == 0 || y == h+1 || x == 0 || x == w+1)
				grid[y][x] = TRUE; /* Wall border */
			else
				grid[y][x] = (rand_int(100) < 45); /* 45% wall chance */
		}
	}

	/* CA iterations */
	for (i = 0; i < 4; i++)
	{
		for (y = 1; y <= h; y++)
		{
			for (x = 1; x <= w; x++)
			{
				int walls = 0;
				int dy, dx;
				for (dy = -1; dy <= 1; dy++)
					for (dx = -1; dx <= 1; dx++)
						if (grid[y+dy][x+dx]) walls++;

				if (grid[y][x])
					next_grid[y][x] = (walls >= 4);
				else
					next_grid[y][x] = (walls >= 5);
			}
		}
		/* Copy back */
		for (y = 1; y <= h; y++)
			for (x = 1; x <= w; x++)
				grid[y][x] = next_grid[y][x];
	}

	/* Transfer to dungeon */
	for (y = 0; y < h; y++)
	{
		for (x = 0; x < w; x++)
		{
			if (!grid[y+1][x+1]) /* If not wall -> floor */
			{
				int dy = y1 + y;
				int dx = x1 + x;
				if (!in_bounds(dy, dx)) continue;
				cave_feat[dy][dx] = FEAT_FLOOR;
				cave_info[dy][dx] |= (CAVE_ROOM);
				if (light) cave_info[dy][dx] |= (CAVE_GLOW);
			}
		}
	}

	/* Walls around */
	for (y = y1 - 1; y <= y1 + h + 1; y++)
	{
		for (x = x1 - 1; x <= x1 + w + 1; x++)
		{
			if (!in_bounds(y, x)) continue;
			if (cave_feat[y][x] == FEAT_FLOOR) continue;
			 bool next_to_floor = FALSE;
			 int dy, dx;
			 for (dy = -1; dy <= 1; dy++)
				 for (dx = -1; dx <= 1; dx++)
					 if (in_bounds(y+dy, x+dx) && cave_feat[y+dy][x+dx] == FEAT_FLOOR)
						 next_to_floor = TRUE;

			 if (next_to_floor) cave_feat[y][x] = FEAT_WALL_OUTER;
		}
	}
}


/*
 * Type 17 -- Guard Post Room
 * Room with fortified positions and alert guards
 */
static void build_type17(int yval, int xval)
{
    int y, x;
    int y1, x1, y2, x2;
    bool light = (p_ptr->depth <= randint(25));

    /* Build standard room */
    y1 = yval - 3;
    y2 = yval + 3;
    x1 = xval - 9;
    x2 = xval + 9;

    /* Floor and walls */
    for (y = y1 - 1; y <= y2 + 1; y++) {
        for (x = x1 - 1; x <= x2 + 1; x++) {
            cave_feat[y][x] = FEAT_FLOOR;
            cave_info[y][x] |= CAVE_ROOM;
            if (light) cave_info[y][x] |= CAVE_GLOW;
        }
    }

    /* Outer walls */
    for (y = y1 - 1; y <= y2 + 1; y++) {
        cave_feat[y][x1 - 1] = FEAT_WALL_OUTER;
        cave_feat[y][x2 + 1] = FEAT_WALL_OUTER;
    }
    for (x = x1 - 1; x <= x2 + 1; x++) {
        cave_feat[y1 - 1][x] = FEAT_WALL_OUTER;
        cave_feat[y2 + 1][x] = FEAT_WALL_OUTER;
    }

    /* Place guard posts at corners */
    place_guard(y1 + 1, x1 + 1, 0, GUARD_POST_HIGHGROUND);
    if (p_ptr->depth >= 10) {
        place_guard(y2 - 1, x2 - 1, 0, GUARD_POST_HIGHGROUND);
    }

    /* Central patrol */
    place_patrol(yval, xval, 0, PATROL_TYPE_CIRCUIT);

    /* Cover features */
    cave_feat[y1 + 2][x1 + 2] = FEAT_BOULDER;
    cave_feat[y2 - 2][x2 - 2] = FEAT_BOULDER;
    cave_feat[y1 + 2][x2 - 2] = FEAT_STONE_PILLAR;
    cave_feat[y2 - 2][x1 + 2] = FEAT_STONE_PILLAR;
}

/*
 * Type 18 -- Ambush Corridor
 * Narrow passage with hidden monsters
 */
static void build_type18(int yval, int xval)
{
    int y, x;
    int y1 = yval - 2;
    int y2 = yval + 2;
    int x1 = xval - 11;
    int x2 = xval + 11;

    /* Long corridor */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (y == yval) {
                cave_feat[y][x] = FEAT_FLOOR;
            } else {
                cave_feat[y][x] = FEAT_TALL_GRASS; /* Concealment */
            }
            cave_info[y][x] |= CAVE_ROOM;
        }
    }

    /* Walls */
    for (x = x1 - 1; x <= x2 + 1; x++) {
        cave_feat[y1 - 1][x] = FEAT_WALL_OUTER;
        cave_feat[y2 + 1][x] = FEAT_WALL_OUTER;
    }

    /* Ambushers in tall grass */
    int num_ambushers = (p_ptr->depth < 10) ? (1 + rand_int(2)) : (2 + rand_int(3));
    for (int i = 0; i < num_ambushers; i++) {
        int my = (rand_int(2) == 0) ? y1 : y2;
        int mx = x1 + 2 + rand_int(x2 - x1 - 3);

        int m_idx = place_monster_aux(my, mx, 0, MON_ALLOC_SLEEP | MON_ALLOC_HIDE);
        if (m_idx > 0) {
            monster_guard_data *guard = alloc_guard_data(m_idx);
            guard->guard_state = GUARD_STATE_SLEEP;
            guard->patrol_type = PATROL_TYPE_STATIONARY;
            guard->home_y = my;
            guard->home_x = mx;
        }
    }
}


/*
 * Attempt to build a room of the given type at the given block
 *
 * Note that we restrict the number of "crowded" rooms to reduce
 * the chance of overflowing the monster list during level creation.
 */
static bool room_build(int y0, int x0, int typ)
{
	int y, x, y1, x1, y2, x2;


	/* Restrict level */
	if (p_ptr->depth < room[typ].level)
		return (FALSE);

	/* Restrict "crowded" rooms */
	if (dun->crowded && ((typ == 5) || (typ == 6)))
		return (FALSE);

	/* Extract blocks */
	y1 = y0 + room[typ].dy1;
	y2 = y0 + room[typ].dy2;
	x1 = x0 + room[typ].dx1;
	x2 = x0 + room[typ].dx2;

	/* Never run off the screen */
	if ((y1 < 0) || (y2 >= dun->row_rooms))
		return (FALSE);
	if ((x1 < 0) || (x2 >= dun->col_rooms))
		return (FALSE);

	/* Verify open space and sector permissions */
	for (y = y1; y <= y2; y++)
	{
		for (x = x1; x <= x2; x++)
		{
			if (dun->room_map[y][x])
				return (FALSE);
		}
	}

	/* XXX XXX XXX It is *extremely* important that the following */
	/* calculation is *exactly* correct to prevent memory errors */

	/* Acquire the location of the room */
	y = ((y1 + y2 + 1) * BLOCK_HGT) / 2;
	x = ((x1 + x2 + 1) * BLOCK_WID) / 2;

	/* Build a room */
	switch (typ)
	{
			/* Build an appropriate room */
        case 18:
            build_type18(y, x);
            break;
        case 17:
            build_type17(y, x);
            break;
        case 14:
            build_type14(y, x);
            break;
        case 13:
            build_type13(y, x);
            break;
        case 12:
            build_type12(y, x);
            break;
        case 11:
            build_folly_vault(y, x);
            break;
        case 10:
            build_sanctum_vault(y, x);
            break;
		case 8:
			build_type8(y, x);
			break;
		case 7:
			build_type7(y, x);
			break;
		case 9:
			build_type9(y, x);
			break;
		case 6:
			build_type6(y, x);
			break;
		case 5:
			build_type5(y, x);
			break;
		case 4:
			build_type4(y, x);
			break;
		case 3:
			build_type3(y, x);
			break;
		case 2:
			build_type2(y, x);
			break;
		case 1:
			build_type1(y, x);
			break;

			/* Paranoia */
		default:
			return (FALSE);
	}

	/* Save the room location */
	if (dun->cent_n < CENT_MAX)
	{
		dun->cent[dun->cent_n].y = y;
		dun->cent[dun->cent_n].x = x;
		dun->cent_n++;
	}

	/* Reserve some blocks */
	for (y = y1; y <= y2; y++)
	{
		for (x = x1; x <= x2; x++)
		{
			dun->room_map[y][x] = TRUE;
		}
	}

	/* Count "crowded" rooms */
	if ((typ == 5) || (typ == 6))
		dun->crowded = TRUE;

	/* Success */
	return (TRUE);
}


/*
 * Helper for plasma generation.
 */

static void perturb_point_mid(int x1, int x2, int x3, int x4, int xmid,
	int ymid, int rough, int depth_max)
{
	/* Average the four corners & perturb it a bit. */
	/* tmp is a random int +/- rough */
	int tmp2 = rough * 2 + 1;
	int tmp = randint(tmp2) - (rough + 1);

	int avg = ((x1 + x2 + x3 + x4) / 4) + tmp;

	/* Round up if needed. */
	if (((x1 + x2 + x3 + x4) % 4) > 1)
		avg++;

	/* Normalize */
	if (avg < 0)
		avg = 0;
	if (avg > depth_max)
		avg = depth_max;

	/* Set the new value. */
	cave_feat[ymid][xmid] = avg;
}


static void perturb_point_end(int x1, int x2, int x3, int xmid, int ymid,
	int rough, int depth_max)
{
	/* Average the three corners & perturb it a bit. */
	/* tmp is a random int +/- rough */
	int tmp2 = rough * 2 + 1;
	int tmp = randint(tmp2) - (rough + 1);

	int avg = ((x1 + x2 + x3) / 3) + tmp;

	/* Round up if needed. */
	if ((x1 + x2 + x3) % 3)
		avg++;

	/* Normalize */
	if (avg < 0)
		avg = 0;
	if (avg > depth_max)
		avg = depth_max;

	/* Set the new value. */
	cave_feat[ymid][xmid] = avg;
}


/*
 * A generic function to generate the plasma fractal.
 * Note that it uses ``cave_feat'' as temporary storage.
 * The values in ``cave_feat'' after this function
 * are NOT actual features; They are raw heights which
 * need to be converted to features.
 *
 *  A-----U-----B
 *  |           |
 *  L     M     R
 *  |           |
 *  C-----D-----D
 *
 * A, B, C, and D are given; the other five we calculate by
 * averaging the neighbors and adding a random offset.
 */

static void plasma_recursive(int x1, int y1, int x2, int y2, int depth_max,
	int rough)
{

	/* Find middle */
	int xmid = (x2 - x1) / 2 + x1;
	int ymid = (y2 - y1) / 2 + y1;

	/* Are we done? */
	if (x1 + 1 == x2)
	{
		return;
	}

	/* Calculate M */
	perturb_point_mid(cave_feat[y1][x1], cave_feat[y2][x1],
		cave_feat[y1][x2], cave_feat[y2][x2], xmid, ymid, rough,
		depth_max);

	/* Calculate U */
	perturb_point_end(cave_feat[y1][x1], cave_feat[y1][x2],
		cave_feat[ymid][xmid], xmid, y1, rough, depth_max);

	/* Calculate R */
	perturb_point_end(cave_feat[y1][x2], cave_feat[y2][x2],
		cave_feat[ymid][xmid], x2, ymid, rough, depth_max);

	/* Calculate B */
	perturb_point_end(cave_feat[y2][x2], cave_feat[y2][x1],
		cave_feat[ymid][xmid], xmid, y2, rough, depth_max);

	/* Calculate L */
	perturb_point_end(cave_feat[y2][x1], cave_feat[y1][x1],
		cave_feat[ymid][xmid], x1, ymid, rough, depth_max);


	/* Recurse the four quadrants */
	plasma_recursive(x1, y1, xmid, ymid, depth_max, rough);
	plasma_recursive(xmid, y1, x2, ymid, depth_max, rough);
	plasma_recursive(x1, ymid, xmid, y2, depth_max, rough);
	plasma_recursive(xmid, ymid, x2, y2, depth_max, rough);

}


/*
 * The default table in terrain level generation.
 */

static int terrain_table[2][22] = {
	/* Normal terrain table. */
	{
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,

			FEAT_SHAL_WATER,
			FEAT_SHAL_WATER,
			FEAT_SHAL_WATER,
			FEAT_SHAL_WATER,
			FEAT_SHAL_WATER,

			FEAT_MUD,

			FEAT_SWAMP,

			FEAT_GRASS,
			FEAT_GRASS,
			FEAT_GRASS,
			FEAT_GRASS,
			FEAT_GRASS,

			FEAT_SHRUB,
			FEAT_SHRUB,

			FEAT_TREES,
			FEAT_TREES,

			FEAT_ROCKY_HILL,

			FEAT_MOUNTAIN,
		},

	/* The watery terrain table. */
	{
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,
			FEAT_DEEP_WATER,

			FEAT_SHAL_WATER,
			FEAT_SHAL_WATER,
			FEAT_SHAL_WATER,
			FEAT_SHAL_WATER,

			FEAT_MUD,

			FEAT_SWAMP,

			FEAT_GRASS,
			FEAT_GRASS,
			FEAT_GRASS,
			FEAT_GRASS,
			FEAT_GRASS,
			FEAT_GRASS,

			FEAT_SHRUB,
		}
};



/*
 * The opposite procedure of the above table.
 */
static byte table_backwards(int feat, int type)
{
	switch (type)
	{
		case 0:

			switch (feat)
			{
				case FEAT_DEEP_WATER:
					return 0;
				case FEAT_SHAL_WATER:
					return 4;
				case FEAT_MUD:
					return 9;
				case FEAT_SWAMP:
					return 11;
				case FEAT_GRASS:
					return 13;
				case FEAT_SHRUB:
					return 16;
				case FEAT_TREES:
					return 18;
				case FEAT_ROCKY_HILL:
					return 20;
				case FEAT_MOUNTAIN:
					return 21;
				default:
					return 11;
			}

		case 1:

			switch (feat)
			{
				case FEAT_DEEP_WATER:
					return 0;
				case FEAT_SHAL_WATER:
					return 9;
				case FEAT_MUD:
					return 13;
				case FEAT_SWAMP:
					return 16;
				case FEAT_GRASS:
					return 19;
				case FEAT_SHRUB:
					return 21;
				default:
					return 11;
			}
	}

	/* Paranoia. */
	return 11;
}


/*
 * Create the light in the town -- i.e. handle day/night
 */
static void lite_up_town(bool daytime)
{
	int x, y, f, flg;

	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			/* Interesting grids */
			if (daytime || !cave_boring_bold(y, x))
			{
				/* Illuminate the grid */
				cave_info[y][x] |= (CAVE_GLOW);

				/* Wiz-lite if appropriate. */
				if (wiz_lite_town && 
				    p_ptr->wild_x == 0 && p_ptr->wild_y == 0)
				{
					/* Memorize the grid */
					cave_info[y][x] |= (CAVE_MARK);
				}
			}
		}
	}

	flg = CAVE_GLOW;
	if (wiz_lite_town)
		flg |= CAVE_MARK;

	/* Now add light in appropriate places */
	for (y = 1; y < DUNGEON_HGT - 1; y++)
	{
		for (x = 1; x < DUNGEON_WID - 1; x++)
		{
			/* If this is a shop, light it and surrounding squares */
			f = cave_feat[y][x];
			if ((f >= FEAT_SHOP_HEAD && f <= FEAT_SHOP_TAIL) ||
				(f >= FEAT_BLDG_HEAD && f <= FEAT_BLDG_TAIL) ||
				(f == FEAT_STORE_EXIT))
			{
				cave_info[y - 1][x - 1] |= flg;
				cave_info[y - 1][x] |= flg;
				cave_info[y - 1][x + 1] |= flg;
				cave_info[y][x - 1] |= flg;
				cave_info[y][x] |= flg;
				cave_info[y][x + 1] |= flg;
				cave_info[y + 1][x - 1] |= flg;
				cave_info[y + 1][x] |= flg;
				cave_info[y + 1][x + 1] |= flg;
			}
		}
	}
}


/*
 * Generate a terrain level using ``plasma'' fractals.
 *
 */
static void terrain_gen(void) {

  int i, k;
  int x, y;
  int depth;
  int table_type = 0;
  int table_size;
  int roughness;
  int level_bg;
  int scroll = 0;
  bool quick_prev = Rand_quick;
  u32b value_prev = Rand_value;

  bool daytime = FALSE;

  if ((turn % (10L * TOWN_DAWN)) < ((10L * TOWN_DAWN) / 2)) {
    daytime = TRUE;
  }


  /* HACK!!! */
  /* This is a total hack -- (0, 0) appears only right after birth. */
  if (p_ptr->px == 0 && p_ptr->py == 0) {
    hook_vault_place_player = TRUE;
  }

  /* Hack -- implement scrolly terrains. */
  if (!hook_vault_place_player && 
      ((p_ptr->py <= 2 || p_ptr->py >= DUNGEON_HGT - 3) || 
       (p_ptr->px <= 2 || p_ptr->px >= DUNGEON_WID - 3))) {

    /* Scroll up. */
    if (p_ptr->py <= 2) {
      scroll = 1;
      p_ptr->wild_y--;

      /* Scroll down. */
    } else if (p_ptr->py >= DUNGEON_HGT - 3) {
      scroll = 2;
      p_ptr->wild_y++;

      /* Scroll left. */
    } else if (p_ptr->px <= 2) {
      scroll = 3;
      p_ptr->wild_x--;

      /* Scroll right. */
    } else {
      scroll = 4;
      p_ptr->wild_x++;
    }
  }



  /* Initialize the four corners.
   * The corners are generated as permanent separately from the 
   * contents. This means that the wilderness is fairly "tileable".
   *
   * Again, the contents of the code below were taken arbitrarily,
   * I've no clear idea how predictable such a hashing function would be.
   */

  /* Set some generation parameters. */

  /* Table of terrain types, one for each depth. */
  /*
   * if (magik(30)) {
   * if (cheat_room) msg_print("Watery terrain level.");
   * }
   */

  table_size = 22;
  level_bg = 11;

  /* The roughness of the level. */
  roughness = 1;

  Rand_quick = TRUE;

#define HASH_CORNERS(X, Y) (((X) - (Y)) ^ (((X) + seed_wild) & (Y)))
#define HASH_LEVEL(X, Y)   (((Y) - (X)) ^ ((Y) & ((X) + seed_wild)))
  
  Rand_value = HASH_CORNERS(p_ptr->wild_x, p_ptr->wild_y);
  cave_feat[1][1] = rand_int(table_size);

  Rand_value = HASH_CORNERS(p_ptr->wild_x, p_ptr->wild_y + 1);
  cave_feat[DUNGEON_HGT - 2][1] = rand_int(table_size);

  Rand_value = HASH_CORNERS(p_ptr->wild_x + 1, p_ptr->wild_y);
  cave_feat[1][DUNGEON_WID - 2] = rand_int(table_size);

  Rand_value = HASH_CORNERS(p_ptr->wild_x + 1, p_ptr->wild_y + 1);
  cave_feat[DUNGEON_HGT - 2][DUNGEON_WID - 2] = rand_int(table_size);


  /* Terrain levels are always ``permanent''. 
   * Note the random bit shuffling to make a unique seed.
   * There's no real rationale behind this. Anyone know a good hashing
   * function for pairs of numbers? */
  Rand_quick = TRUE;
  Rand_value = HASH_LEVEL(p_ptr->wild_x, p_ptr->wild_y);

  /* Clear the rest of the level and sector map. */
  for (y = 0; y < DUNGEON_HGT; y++) {
    for (x = 0; x < DUNGEON_WID; x++) {
      cave_sector[y][x] = SECTOR_RUINS;
      if (y >= 2 && y < DUNGEON_HGT - 2 && x >= 2 && x < DUNGEON_WID - 2) {
        /* Create level background */
        cave_feat[y][x] = level_bg;
      }
    }
  }

  /* x1, y1, x2, y2, num_depths, roughness */

  plasma_recursive(1, 1, DUNGEON_WID - 2, DUNGEON_HGT - 2,
		   table_size - 1, roughness);



  /* Light all the grids.
   * HACK -- Assume that the starting town is known to the player
   * if "wiz_lite_town" is set.
   */

  for (y = 1; y < DUNGEON_HGT - 1; y++) {
    for (x = 1; x < DUNGEON_WID - 1; x++) {

      cave_feat[y][x] = terrain_table[table_type][cave_feat[y][x]];

      /* All grids are lit. */
      if (daytime) {
	cave_info[y][x] |= (CAVE_GLOW);

	if (wiz_lite_town && p_ptr->wild_x == 0 && p_ptr->wild_y == 0) {
	  cave_info[y][x] |= (CAVE_MARK);
	}
      }

      /* Nasty hack to allow pseudo-rooms */
      if (cave_floor_bold(y, x)) {
	cave_info[y][x] |= (CAVE_ROOM);
      }
    }
  }


  /* Special boundary walls -- Top */
  for (x = 0; x < DUNGEON_WID; x++) {
    y = 0;
    cave_feat[y][x] = FEAT_UNSEEN;
  }

  /* Special boundary walls -- Bottom */
  for (x = 0; x < DUNGEON_WID; x++) {
    y = DUNGEON_HGT - 1;
    cave_feat[y][x] = FEAT_UNSEEN;
  }

  /* Special boundary walls -- Left */
  for (y = 0; y < DUNGEON_HGT; y++) {
    x = 0;
    cave_feat[y][x] = FEAT_UNSEEN;
  }

  /* Special boundary walls -- Right */
  for (y = 0; y < DUNGEON_HGT; y++) {
    x = DUNGEON_WID - 1;
    cave_feat[y][x] = FEAT_UNSEEN;
  }

  /* Place a stairway down, sometimes. */
  if (rand_int(100) < DUN_WILD_STAIRS) {
    alloc_stairs(FEAT_SHAFT, 1, 0, FALSE);
  }


  /* Mega-hack: Pick a new depth. */
  if (scroll) {
    if (p_ptr->wild_x == 0 && p_ptr->wild_y == 0) {
      depth = 0;

    } else {
      depth = p_ptr->depth + randnor(0, 3);

      if (depth < 0)
	depth = 0;

      if (depth >= MAX_DEPTH)
	depth = MAX_DEPTH - 1;
    }

    p_ptr->depth = depth;

  } else {
    p_ptr->depth = p_ptr->wilderness_depth;
  }

  /* Generate a wilderness vault. (Or town) */
  if (magik(DUN_WILD_VAULT) || p_ptr->depth == 0) {
    int number = (p_ptr->depth ? randnor(0, 1) : 1);

    if (number < 0) {
      number = -number;
    }

    if (number == 0) {
      number = 1;
    }

    while (number) {
      vault_type *v_ptr = NULL;
      int vindex = -1, vy, vx;
      int i;

      /* Pick a wilderness vault */
      if (p_ptr->wild_x == 0 && p_ptr->wild_y == 0) {
	vindex = p_ptr->which_town;
	v_ptr = &v_info[vindex];

      } else {
	for (i = 0; i < 1000; i++) {
	  /* Access a random vault record */
	  vindex = rand_int(MAX_V_IDX);
	  v_ptr = &v_info[vindex];

	  /* Accept the first vault */
	  if (v_ptr->typ == (p_ptr->depth ? 13 : 10))
	    break;
	}
      }

      /* Message */
      if (cheat_room)
	msg_format("Wilderness Vault %d", vindex);

      /* Boost the rating */
      rating += v_ptr->rat;

      vy = rand_range((v_ptr->hgt / 2) + 1,
		      DUNGEON_HGT - (v_ptr->hgt / 2) - 1);
      vx = rand_range((v_ptr->wid / 2) + 1,
		      DUNGEON_WID - (v_ptr->wid / 2) - 1);

      /* Redundant code -- turn off persistent levels. */
      Rand_quick = FALSE;

      build_vault(vy, vx, v_ptr);

      number--;
    }
  }


  if (hook_vault_place_player) {
    hook_vault_place_player = FALSE;

  } else {
    /* Find a new place for the player. */
    switch (scroll) {
    case 1:
      p_ptr->py = DUNGEON_HGT - 3;
      old_player_spot();
      break;

    case 2:
      p_ptr->py = 2;
      old_player_spot();
      break;

    case 3:
      p_ptr->px = DUNGEON_WID - 3;
      old_player_spot();
      break;

    case 4:
      p_ptr->px = 2;
      old_player_spot();
      break;

    default:
      if (p_ptr->wilderness_px > 0 && p_ptr->wilderness_py > 0) {
	p_ptr->px = p_ptr->wilderness_px;
	p_ptr->py = p_ptr->wilderness_py;

	old_player_spot();

      } else {
	new_player_spot();
      }
      break;
    }
  }


  /* Turn off persistent levels. */
  Rand_quick = FALSE;


  /* Reset the monster generation level */
  monster_level = p_ptr->depth;

  /* Reset the object generation level */
  object_level = p_ptr->depth;

  /* Basic "amount" */
  k = (p_ptr->depth / 3);
  if (k > 10)
    k = 10;
  if (k < 2)
    k = 2;

  /* Pick a base number of monsters */
  i = ((daytime ? MIN_M_ALLOC_WILD_DAY : MIN_M_ALLOC_WILD_NIGHT) +
       randint(4)) * 8;

  /* Put some monsters in the dungeon */
  /* But not in the town! */
  if (p_ptr->depth > 0 || p_ptr->wild_x != 0 || p_ptr->wild_y != 0) {
    int count = i + k;
    if (op_ptr->opt[OPT_monster_few])
    {
      count = count / 2;
      if (count < 1) count = 1;
    }
    else if (op_ptr->opt[OPT_monster_lots])
    {
      count = count * 2;
    }

    for (; count > 0; count--) {
      alloc_monster(0, 0);
    }

    /* Put some water dwellers.
     * Yes, that's right -- this code assumes that all aquatic
     * monsters are nocturnal. */
    i = MIN_M_ALLOC_WILD_NIGHT + randint(4);

    int count_aquatic = i + k;
    if (op_ptr->opt[OPT_monster_few])
    {
      count_aquatic = count_aquatic / 2;
      if (count_aquatic < 1) count_aquatic = 1;
    }
    else if (op_ptr->opt[OPT_monster_lots])
    {
      count_aquatic = count_aquatic * 2;
    }

    for (; count_aquatic > 0; count_aquatic--) {
      alloc_monster(0, MON_ALLOC_AQUATIC);
    }
  }

  /* Put some objects in rooms */
  alloc_object(ALLOC_SET_ROOM, ALLOC_TYP_OBJECT, 
	       randnor(DUN_AMT_ROOM, 3));

  /* Put some altars */
  alloc_object(ALLOC_SET_ROOM, ALLOC_TYP_ALTAR, 
	       randnor(DUN_AMT_ALTAR, 3));

  /* Put some objects/gold in the dungeon */

  alloc_object(ALLOC_SET_ROOM, ALLOC_TYP_OBJECT, 
	       randnor(DUN_AMT_ITEM, 3));

  Rand_quick = quick_prev;
  Rand_value = value_prev;
}


/*
 * Place gold with specific value
 */
void place_gold(int y, int x, int gold_val)
{
	object_type *i_ptr;

	/* Allocate space for the new object. */
	i_ptr = new_object();

	/* Set up gold */
	i_ptr->tval = TV_GOLD;
	i_ptr->pval = gold_val;

	/* Drop the object */
	drop_near(i_ptr, FALSE, y, x);
}

/*
 * Places some small gold
 */
static void place_gold_small(int y, int x)
{
	object_type *i_ptr;

	/* 1. Get the object slot */
	i_ptr = new_object();

	/* 2. Use the built-in 'prep' function for N:480 (Copper) */
	/* This automatically clears 'Ethereal' and sets TVAL/SVAL correctly */
	object_prep(i_ptr, 480);

	/* 3. Set the amount (pval) */
	i_ptr->pval = 10 + rand_int(50);

	/* 4. Mark as known */
	i_ptr->ident |= (IDENT_KNOWN);

	/* 5. Drop it */
	drop_near(i_ptr, FALSE, y, x);
}

/*
 * Place traps near doors
 */
static void place_traps_near_doors(int chance)
{
	int i, y, x;
	int dy, dx;

	for (i = 0; i < dun->door_n; i++)
	{
		/* Door location */
		y = dun->door[i].y;
		x = dun->door[i].x;

		/* Try adjacent grids */
		for (dy = -1; dy <= 1; dy++)
		{
			for (dx = -1; dx <= 1; dx++)
			{
				/* Skip self */
				if (!dy && !dx) continue;

				/* Check chance */
				if (rand_int(100) >= chance) continue;

				/* Place trap */
				if (in_bounds(y + dy, x + dx) && cave_safe_bold(y + dy, x + dx))
				{
					place_trap(y + dy, x + dx);
				}
			}
		}
	}
}

/*
 * Place traps near chests
 */
static void place_traps_near_chests(int chance)
{
    int dy, dx;
    object_type *o_ptr;

    /* Walk the object linked list instead of scanning the full grid (203K tiles) */
    for (o_ptr = o_list; o_ptr != NULL; o_ptr = o_ptr->next_global)
    {
        int y = o_ptr->iy;
        int x = o_ptr->ix;

        /* Skip objects not on the map or not chests */
        if (!y || !x) continue;
        if (o_ptr->tval != TV_CHEST) continue;

        /* Try adjacent grids */
        for (dy = -1; dy <= 1; dy++)
        {
            for (dx = -1; dx <= 1; dx++)
            {
                /* Skip self */
                if (!dy && !dx) continue;

                /* Check chance */
                if (rand_int(100) >= chance) continue;

                /* Place trap */
                if (in_bounds(y + dy, x + dx) && cave_safe_bold(y + dy, x + dx))
                {
                    place_trap(y + dy, x + dx);
                }
            }
        }
    }
}

/*
 * Build a Cavern Sector using Plasma Fractal
 */

/*
 * Utility to place border cliffs and guaranteed access points
 */

/*
 * Single pass: identify connected components of both ELEV_HIGH and ELEV_LOW
 * simultaneously in one scan of the sector. Uses visited[] values 1 (high)
 * and 2 (low) to track both elevations in the same array — no memset needed.
 */
static void ensure_both_elevations_access(int y1, int x1, int y2, int x2)
{
    int y, x, dy, dx;
    int h = y2 - y1 + 1;
    int w = x2 - x1 + 1;
    int area = h * w;

    /* Single allocation for all buffers */
    int *visited = (int *)calloc(area, sizeof(int));
    int *q_y = (int *)malloc(area * sizeof(int));
    int *q_x = (int *)malloc(area * sizeof(int));
    int *edge_y = (int *)malloc(area * sizeof(int));
    int *edge_x = (int *)malloc(area * sizeof(int));

    if (!visited || !q_y || !q_x || !edge_y || !edge_x) {
        free(visited); free(q_y); free(q_x); free(edge_y); free(edge_x);
        return;
    }

#define EVA_VISITED(Y, X) visited[((Y) - y1) * w + ((X) - x1)]

    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;

            int elev = get_elevation(y, x);
            int target_elev;
            int edge_feat;
            int visited_val;  /* 1 = ELEV_HIGH, 2 = ELEV_LOW */

            if (elev == ELEV_HIGH) {
                target_elev = ELEV_HIGH;
                edge_feat = FEAT_CLIFF_UP;
                visited_val = 1;
            } else if (elev == ELEV_LOW) {
                target_elev = ELEV_LOW;
                edge_feat = FEAT_CLIFF_DOWN;
                visited_val = 2;
            } else {
                continue;  /* ELEV_GROUND — skip */
            }

            if (EVA_VISITED(y, x) == visited_val) continue;

            /* New connected component found */
            int edge_count = 0;
            int head = 0, tail = 0;

            q_y[tail] = y;
            q_x[tail] = x;
            tail++;
            EVA_VISITED(y, x) = visited_val;

            int comp_size = 0;

            while (head < tail) {
                int cy = q_y[head];
                int cx = q_x[head];
                head++;
                comp_size++;

                /* Check if this tile is an edge tile: has edge_feat and adjacent to ELEV_GROUND */
                if (cave_feat[cy][cx] == edge_feat) {
                    bool adjacent_to_ground = FALSE;
                    for (dy = -1; dy <= 1; dy++) {
                        for (dx = -1; dx <= 1; dx++) {
                            int ny = cy + dy, nx = cx + dx;
                            if (in_bounds(ny, nx) && get_elevation(ny, nx) == ELEV_GROUND) {
                                adjacent_to_ground = TRUE;
                                break;
                            }
                        }
                        if (adjacent_to_ground) break;
                    }
                    if (adjacent_to_ground) {
                        if (edge_count < area) {
                            edge_y[edge_count] = cy;
                            edge_x[edge_count] = cx;
                            edge_count++;
                        }
                    }
                }

                /* Expand to neighbors (8-way connected) */
                for (dy = -1; dy <= 1; dy++) {
                    for (dx = -1; dx <= 1; dx++) {
                        if (dy == 0 && dx == 0) continue;
                        int ny = cy + dy, nx = cx + dx;
                        if (in_bounds(ny, nx) && ny >= y1 && ny <= y2 && nx >= x1 && nx <= x2) {
                            if (get_elevation(ny, nx) == target_elev && EVA_VISITED(ny, nx) != visited_val) {
                                EVA_VISITED(ny, nx) = visited_val;
                                if (tail < area) {
                                    q_y[tail] = ny;
                                    q_x[tail] = nx;
                                    tail++;
                                }
                            }
                        }
                    }
                }
            }

            /* Now we have all edge tiles for this component. Pick one to carve access. */
            if (comp_size > 1 && edge_count > 0) {
                int pick = rand_int(edge_count);
                int cy = edge_y[pick];
                int cx = edge_x[pick];

                /* Unified transit features */
                int roll = rand_int(100);
                if (roll < 40) cave_feat[cy][cx] = FEAT_RAMP;
                else if (roll < 70) cave_feat[cy][cx] = FEAT_LADDER;
                else cave_feat[cy][cx] = FEAT_STAIRS;

                /* Clear hazards on ground or plateau landings */
                for (dy = -1; dy <= 1; dy++) {
                    for (dx = -1; dx <= 1; dx++) {
                        int ny = cy + dy, nx = cx + dx;
                        if (!in_bounds(ny, nx)) continue;

                        if (get_elevation(ny, nx) == ELEV_GROUND || get_elevation(ny, nx) == target_elev) {
                            if (cave_feat[ny][nx] != edge_feat &&
                                cave_feat[ny][nx] != FEAT_RAMP &&
                                cave_feat[ny][nx] != FEAT_LADDER &&
                                cave_feat[ny][nx] != FEAT_STAIRS) {

                                if (get_elevation(ny, nx) == ELEV_LOW)
                                    cave_feat[ny][nx] = FEAT_PIT;
                                else if (get_elevation(ny, nx) == ELEV_HIGH)
                                    cave_feat[ny][nx] = FEAT_HILL_TOP;
                                else
                                    cave_feat[ny][nx] = FEAT_FLOOR;
                            }
                        }
                    }
                }
            }
        }
    }

#undef EVA_VISITED

    free(q_y);
    free(q_x);
    free(edge_y);
    free(edge_x);
    free(visited);
}

static void apply_sector_borders_and_access(int y1, int x1, int y2, int x2,
                                            int elev_check, int edge_feat)
{
    int y, x, i;

    /* 1. Identify Edges for Cliffs */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (get_elevation(y, x) == elev_check) {
                bool is_edge = FALSE;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        int ny = y + dy, nx = x + dx;
                        if (in_bounds(ny, nx) && get_elevation(ny, nx) == ELEV_GROUND) {
                            is_edge = TRUE; break;
                        }
                    }
                    if (is_edge) break;
                }
                if (is_edge) cave_feat[y][x] = edge_feat;
            }
        }
    }

}


/*
 * Stays within a specified radius to create a standalone feature.
 * This can be called multiple times within one sector.
 */


/*
 * Identify distinct connected components of target_elev and ensure each has at least one access point.
 */


static void ensure_connectivity(int y1, int x1, int y2, int x2);
static bool is_passable_floor(int y, int x);
static void ensure_safe_connectivity(int y1, int x1, int y2, int x2);

/*
 * Tidy up single tiles.
 */
static void clean_isolated_features(int y1, int x1, int y2, int x2)
{
    int y, x, dy, dx;
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            int current_elev = get_elevation(y, x);

            /* Only check non-ground tiles (Hills/Pits) */
            if (current_elev == ELEV_GROUND) continue;

            int neighbors = 0;
            for (dy = -1; dy <= 1; dy++) {
                for (dx = -1; dx <= 1; dx++) {
                    if (dy == 0 && dx == 0) continue;
                    if (get_elevation(y + dy, x + dx) == current_elev) {
                        neighbors++;
                    }
                }
            }

            /* If a feature has fewer than 2 same-type neighbors, it's too small.
               Revert it to floor to maintain the 3-tile minimum rule. */
            if (neighbors < 2) {
                cave_feat[y][x] = FEAT_FLOOR;
                set_elevation(y, x, ELEV_GROUND);
                cave_info[y][x] &= ~(CAVE_GLOW); /* Remove hill glow */
            }
        }
    }
}

/*
 * Build a Populated Sector: Stamping organic features to fill empty space.
 */
static void build_sector_populated(int y0, int x0)
{
    int y1 = y0 * BLOCK_HGT;
    int x1 = x0 * BLOCK_WID;
    int y2 = (y0 + 2) * BLOCK_HGT - 1;
    int x2 = (x0 + 2) * BLOCK_WID - 1;
    int y, x, i;
    const biome_gen_data *bi = &biome_table[biome_clamp(dun->biome_map[y0][x0])];

    /* Safety */
    if (y2 >= DUNGEON_HGT) y2 = DUNGEON_HGT - 1;
    if (x2 >= DUNGEON_WID) x2 = DUNGEON_WID - 1;

    /* 1. Preliminary: Fill the sector with ground and floor */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;
            if (cave_info[y][x] & CAVE_ROOM) continue; /* Protect existing rooms */
            if (cave_m_idx[y][x] != 0) continue;       /* never fill over a monster */
            set_elevation(y, x, ELEV_GROUND);
            cave_feat[y][x] = biome_pick_value(&bi->floor_fill);
        }
    }

    /* 2. Primary Terrain: stamp tactical hills, pits, etc. */
    /* Random number of stamps, e.g., 1 to 4 */
    int num_stamps = rand_range(1, 4);
    for (i = 0; i < num_stamps; i++) {
        int s_type = rand_int(3);
        int ty = rand_range(y1 + 4, y2 - 4);
        int tx = rand_range(x1 + 4, x2 - 4);
        int rad = rand_range(8, 15);
        int threshold = 50;

        stamp_type st;
        st.radius = rad;
        st.threshold = threshold;
        st.roughness = 20;
        st.overwrite = FALSE;
        st.circular = TRUE;

        int sy1 = (ty - rad - 2 < y1) ? y1 : ty - rad - 2;
        int sx1 = (tx - rad - 2 < x1) ? x1 : tx - rad - 2;
        int sy2 = (ty + rad + 2 > y2) ? y2 : ty + rad + 2;
        int sx2 = (tx + rad + 2 > x2) ? x2 : tx + rad + 2;

        if (s_type == 0) {
            st.feat = FEAT_HILL_TOP;
            st.elev = ELEV_HIGH;
            universal_stamp(ty, tx, st);
            apply_sector_borders_and_access(sy1, sx1, sy2, sx2, ELEV_HIGH, FEAT_CLIFF_UP);
        } else if (s_type == 1) {
            st.feat = FEAT_PIT;
            st.elev = ELEV_LOW;
            universal_stamp(ty, tx, st);
            apply_sector_borders_and_access(sy1, sx1, sy2, sx2, ELEV_LOW, FEAT_CLIFF_DOWN);
        } else {
            st.feat = FEAT_ROCKY_HILL;
            st.elev = ELEV_HIGH;
            universal_stamp(ty, tx, st);
            apply_sector_borders_and_access(sy1, sx1, sy2, sx2, ELEV_HIGH, FEAT_CLIFF_UP);
        }
    }


    /* 2.4 Clean up single tiles and Ensure Elevation Access */
    clean_isolated_features(y1, x1, y2, x2);
    ensure_both_elevations_access(y1, x1, y2, x2);

    /* 2.5 Secondary Pass: Monsters, Items, Hazards, and Walls */
    int pit_feat = biome_pick_value(&bi->pit_fill);

    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;

            int current_elev = get_elevation(y, x);

            /* Transform Pit Features */
            if (current_elev == ELEV_LOW && cave_feat[y][x] == FEAT_PIT) {
                /* Check if we are not adjacent to a cliff/edge */
                bool is_edge = FALSE;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        int ny = y + dy;
                        int nx = x + dx;
                        if (in_bounds(ny, nx) && get_elevation(ny, nx) != ELEV_LOW) {
                            is_edge = TRUE;
                        }
                    }
                }

                if (!is_edge) {
                    cave_feat[y][x] = pit_feat;
                }

                /* Hazards, Monsters, Items in Pits */
                int hazard = rand_int(3);
                switch (hazard) {
                    case 0:
                        if (!is_edge && rand_int(100) < 30 && pit_feat == FEAT_PIT) cave_feat[y][x] = FEAT_SHAL_WATER;
                        break;
                    case 1:
                        if (!is_edge && rand_int(100) < 15) place_trap(y, x);
                        break;
                    case 2:
                        break;
                }
            }
        }
    }

    /* Add Outer Walls */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;

            if (cave_feat[y][x] != FEAT_FLOOR &&
                cave_feat[y][x] != FEAT_GRASS &&
                cave_feat[y][x] != FEAT_OIL &&
                cave_feat[y][x] != FEAT_ICE &&
                cave_feat[y][x] != FEAT_MUD &&
                cave_feat[y][x] != FEAT_SWAMP &&
                cave_feat[y][x] != FEAT_DEEP_LAVA &&
                cave_feat[y][x] != FEAT_SHAL_LAVA &&
                cave_feat[y][x] != FEAT_DEEP_WATER &&
                cave_feat[y][x] != FEAT_SHAL_WATER &&
                cave_feat[y][x] != FEAT_CLIFF_DOWN &&
                cave_feat[y][x] != FEAT_CLIFF_UP &&
                cave_feat[y][x] != FEAT_PIT &&
                cave_feat[y][x] != FEAT_HILL_TOP &&
                cave_feat[y][x] != FEAT_ROCKY_HILL &&
                cave_feat[y][x] != FEAT_ESCAPE_PIT &&
                cave_feat[y][x] != FEAT_LADDER &&
                cave_feat[y][x] != FEAT_STAIRS &&
                cave_feat[y][x] != FEAT_RAMP) {

                bool next_to_floor = FALSE;
                for (int dyy = -1; dyy <= 1; dyy++) {
                    for (int dxx = -1; dxx <= 1; dxx++) {
                        if (in_bounds(y+dyy, x+dxx) && get_elevation(y+dyy, x+dxx) <= ELEV_GROUND) {
                            next_to_floor = TRUE;
                        }
                    }
                }
                if (next_to_floor) {
                    cave_feat[y][x] = bi->wall_outer;
                }
            }
        }
    }

    /* 3. Tactical Debris & Atmospheric Detail: Filling the 'Empty' space */
    int num_debris = rand_range(1, 4);
    for (i = 0; i < num_debris; i++) {
        int ty = rand_range(y1 + 2, y2 - 2);
        int tx = rand_range(x1 + 2, x2 - 2);

        /* Only place if it's currently empty floor */
        if (in_bounds(ty, tx) && cave_naked_bold(ty, tx) &&
            (cave_feat[ty][tx] == FEAT_FLOOR || cave_feat[ty][tx] == FEAT_ICE || cave_feat[ty][tx] == FEAT_GRASS)) {
            cave_feat[ty][tx] = biome_pick_value(&bi->debris);
        }
    }

    /* 3.5 Tidy up single tiles (now done earlier) */

    /* 4. Ensure Connectivity */
    ensure_safe_connectivity(y1, x1, y2, x2);

    /* 5. Mark the wilderness as a room so monsters spawn and lights work */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;
            if (cave_feat[y][x] != FEAT_WALL_EXTRA) {
                cave_info[y][x] |= CAVE_ROOM;
            }
        }
    }
}

static void build_sector_cavern(int y0, int x0)
{
	int y1 = y0 * BLOCK_HGT;
	int x1 = x0 * BLOCK_WID;
	int y2 = (y0 + 2) * BLOCK_HGT - 1;
	int x2 = (x0 + 2) * BLOCK_WID - 1;
	int x, y, i;
	const biome_gen_data *bi = &biome_table[biome_clamp(dun->biome_map[y0][x0])];

	/* Safety */
	if (y2 >= DUNGEON_HGT) y2 = DUNGEON_HGT - 1;
	if (x2 >= DUNGEON_WID) x2 = DUNGEON_WID - 1;

	int h = y2 - y1 + 1;
	int w = x2 - x1 + 1;

	/* Cellular Automata Grid */
	bool grid[33][33];
	bool next_grid[33][33];

	int noise_density = bi->ca_noise;
	int iterations = bi->ca_iterations;

	/* Initialize grid with random noise + wall padding border */
	for (y = 0; y < h + 2; y++)
	{
		for (x = 0; x < w + 2; x++)
		{
			if (y == 0 || y == h + 1 || x == 0 || x == w + 1)
			{
				grid[y][x] = TRUE;
			}
			else
			{
				grid[y][x] = (rand_int(100) < noise_density);
			}
		}
	}

	/* Run Cellular Automata iterations */
	for (i = 0; i < iterations; i++)
	{
		for (y = 1; y <= h; y++)
		{
			for (x = 1; x <= w; x++)
			{
				int walls = 0;
				int dy, dx;
				for (dy = -1; dy <= 1; dy++)
				{
					for (dx = -1; dx <= 1; dx++)
					{
						if (grid[y + dy][x + dx]) walls++;
					}
				}

				bool is_wall = grid[y][x];
				bool next_state = is_wall;

				if (is_wall)
					next_state = (walls >= bi->ca_wall_min && walls <= bi->ca_wall_max);
				else if (bi->ca_floor_exact)
					next_state = (walls == bi->ca_floor_min);
				else
					next_state = (walls >= bi->ca_floor_min);

				next_grid[y][x] = next_state;
			}
		}

		/* Copy next_grid back to grid */
		for (y = 1; y <= h; y++)
		{
			for (x = 1; x <= w; x++)
			{
				grid[y][x] = next_grid[y][x];
			}
		}
	}

	/* Transfer grid to dungeon features with biome styling */
	for (y = 0; y < h; y++)
	{
		for (x = 0; x < w; x++)
		{
			int dy = y1 + y;
			int dx = x1 + x;
			if (!in_bounds(dy, dx)) continue;

			/* Leave vaults and pre-existing rooms intact -- the CA grid must
			 * not erase special rooms (and their out-of-depth guardians). */
			if (cave_info[dy][dx] & (CAVE_ICKY | CAVE_ROOM)) continue;
			if (cave_m_idx[dy][dx] != 0) continue;      /* never fill over a monster */

			if (!grid[y + 1][x + 1])
			{
				cave_feat[dy][dx] = FEAT_FLOOR;
				cave_info[dy][dx] |= CAVE_ROOM;
				set_elevation(dy, dx, ELEV_GROUND);

				/* Biome floor styling */
				cave_feat[dy][dx] = biome_pick_value(&bi->cavern_fill);
			}
			else
			{
				cave_feat[dy][dx] = bi->wall_inner;

				set_elevation(dy, dx, ELEV_GROUND);
			}
		}
	}

	/* Add themed stalagmites/pillars using stamps */
	int num_pillars = rand_range(2, 5);
	for (i = 0; i < num_pillars; i++)
	{
		int ty = rand_range(y1 + 2, y2 - 2);
		int tx = rand_range(x1 + 2, x2 - 2);
		if (!in_bounds(ty, tx)) continue;

		stamp_type pillar_stamp;
		pillar_stamp.elev = ELEV_GROUND;
		pillar_stamp.radius = 1;
		pillar_stamp.threshold = 40;
		pillar_stamp.roughness = 20;
		pillar_stamp.overwrite = FALSE;
		pillar_stamp.circular = TRUE;

		pillar_stamp.feat = biome_pick_value(&bi->pillar);
		universal_stamp(ty, tx, pillar_stamp);
	}
	ensure_safe_connectivity(y1, x1, y2, x2);
}

static bool is_passable_floor(int y, int x)
{
	int feat = cave_feat[y][x];
	/* Must be floor-like */
	if (!cave_floor_bold(y, x)) return FALSE;
	/* Must not be impassable hazards */
	if (feat == FEAT_DEEP_LAVA || feat == FEAT_DEEP_WATER)
	{
		return FALSE;
	}
	return TRUE;
}

static void ensure_safe_connectivity(int y1, int x1, int y2, int x2)
{
	int h = y2 - y1 + 1;
	int w = x2 - x1 + 1;
	int comp[33][33];
	int y, x;
	int comp_count = 0;
	int qy[1100], qx[1100];
	int qh, qt;
	int loop_safe = 0;

	/* Loop until fully connected */
	while (loop_safe++ < 20)
	{
		/* Reset comp map */
		for (y = 0; y < h; y++)
			for (x = 0; x < w; x++)
				comp[y][x] = 0;

		comp_count = 0;

		/* Find components using passable floor tiles */
		for (y = 0; y < h; y++) {
			for (x = 0; x < w; x++) {
				int gy = y1 + y;
				int gx = x1 + x;

				if (is_passable_floor(gy, gx) && comp[y][x] == 0) {
					comp_count++;
					qh = qt = 0;
					qy[qt] = y; qx[qt] = x; qt++;
					comp[y][x] = comp_count;

					while (qh != qt) {
						int cy = qy[qh]; int cx = qx[qh]; qh++;
						int d;
						for (d = 0; d < 4; d++) {
							int ny = cy + ddy_ddd[d];
							int nx = cx + ddx_ddd[d];
							if (ny >= 0 && ny < h && nx >= 0 && nx < w) {
								if (is_passable_floor(y1+ny, x1+nx) && comp[ny][nx] == 0) {
									comp[ny][nx] = comp_count;
									if (qt < 1099) {
										qy[qt] = ny; qx[qt] = nx; qt++;
									}
								}
							}
						}
					}
				}
			}
		}

		/* If there are no passable floor components, place a safe floor in the center */
		if (comp_count == 0)
		{
			int cy = h / 2;
			int cx = w / 2;
			if (!(cave_info[y1+cy][x1+cx] & CAVE_ICKY))
			{
				cave_feat[y1+cy][x1+cx] = FEAT_FLOOR;
				cave_info[y1+cy][x1+cx] |= CAVE_ROOM;
			}
			continue;
		}

		if (comp_count <= 1) break;

		/* Connect Component 1 to nearest other component with a safe bridge */
		{
			int min_dist = 9999;
			int py1 = -1, px1 = -1, py2 = -1, px2 = -1;
			int yy, xx;

			for (y = 0; y < h; y++) {
				for (x = 0; x < w; x++) {
					if (comp[y][x] == 1) {
						for (yy = 0; yy < h; yy++) {
							for (xx = 0; xx < w; xx++) {
								if (comp[yy][xx] > 1) {
									int dist = (y-yy)*(y-yy) + (x-xx)*(x-xx);
									if (dist < min_dist) {
										min_dist = dist;
										py1 = y; px1 = x;
										py2 = yy; px2 = xx;
									}
								}
							}
						}
					}
				}
			}

			if (py1 != -1) {
				/* Build Bridge: Only carve through walls and impassable hazards */
				int cy = py1, cx = px1;
				while (cy != py2 || cx != px2) {
					if (cy < py2) cy++; else if (cy > py2) cy--;
					if (cx < px2) cx++; else if (cx > px2) cx--;
					int f = cave_feat[y1+cy][x1+cx];
					/* Never bridge through vault walls -- special rooms must
					 * stay sealed so their out-of-depth guardians stay put. */
					if (cave_info[y1+cy][x1+cx] & CAVE_ICKY) continue;
					if (f == FEAT_WALL_INNER || f == FEAT_WALL_ICE || f == FEAT_WALL_OUTER || f == FEAT_WALL_EXTRA || f == FEAT_WALL_SOLID) {
						/* Dug passages are flat ground. */
						set_elevation(y1+cy, x1+cx, ELEV_GROUND);
						cave_feat[y1+cy][x1+cx] = FEAT_FLOOR;
						cave_info[y1+cy][x1+cx] |= CAVE_ROOM;
					} else if (f == FEAT_DEEP_LAVA) {
						cave_feat[y1+cy][x1+cx] = FEAT_SHAL_LAVA;
					} else if (f == FEAT_DEEP_WATER) {
						cave_feat[y1+cy][x1+cx] = FEAT_SHAL_WATER;
					}
				}
			} else {
				break;
			}
		}
	}
}

static void ensure_connectivity(int y1, int x1, int y2, int x2)
{
	int h = y2 - y1 + 1;
	int w = x2 - x1 + 1;
	int comp[33][33];
	int y, x;
	int comp_count = 0;
	int qy[1100], qx[1100];
	int qh, qt;
	int loop_safe = 0;

	/* Loop until fully connected (generous bound — real sectors connect in 1-3) */
	while (loop_safe++ < 20)
	{
		/* Reset comp map */
		for (y = 0; y < h; y++)
			for (x = 0; x < w; x++)
				comp[y][x] = 0;

		comp_count = 0;

		/* Find components */
		for (y = 0; y < h; y++) {
			for (x = 0; x < w; x++) {
				int gy = y1 + y;
				int gx = x1 + x;

				if (cave_floor_bold(gy, gx) && comp[y][x] == 0) {
					comp_count++;
					qh = qt = 0;
					qy[qt] = y; qx[qt] = x; qt++;
					comp[y][x] = comp_count;

					while (qh != qt) {
						int cy = qy[qh]; int cx = qx[qh]; qh++;
						int d;
						for (d = 0; d < 4; d++) {
							int ny = cy + ddy_ddd[d];
							int nx = cx + ddx_ddd[d];
							if (ny >= 0 && ny < h && nx >= 0 && nx < w) {
								if (cave_floor_bold(y1+ny, x1+nx) && comp[ny][nx] == 0) {
									comp[ny][nx] = comp_count;
									if (qt < 1099) {
										qy[qt] = ny; qx[qt] = nx; qt++;
									}
								}
							}
						}
					}
				}
			}
		}

		if (comp_count <= 1) break;

		/* Connect Component 1 to nearest other component */
		{
			int min_dist = 9999;
			int py1 = -1, px1 = -1, py2 = -1, px2 = -1;
			int yy, xx;

			for (y = 0; y < h; y++) {
				for (x = 0; x < w; x++) {
					if (comp[y][x] == 1) {
						for (yy = 0; yy < h; yy++) {
							for (xx = 0; xx < w; xx++) {
								if (comp[yy][xx] > 1) {
									int dist = (y-yy)*(y-yy) + (x-xx)*(x-xx);
									if (dist < min_dist) {
										min_dist = dist;
										py1 = y; px1 = x;
										py2 = yy; px2 = xx;
									}
								}
							}
						}
					}
				}
			}

			if (py1 != -1) {
				/* Build Bridge */
				int cy = py1, cx = px1;
				while (cy != py2 || cx != px2) {
					if (cy < py2) cy++; else if (cy > py2) cy--;
					if (cx < px2) cx++; else if (cx > px2) cx--;
					/* Never bridge through vault walls. */
					if (cave_info[y1+cy][x1+cx] & CAVE_ICKY) continue;
					/* Dug passages are flat ground. */
					set_elevation(y1+cy, x1+cx, ELEV_GROUND);
					cave_feat[y1+cy][x1+cx] = FEAT_FLOOR;
				}
			} else {
				/* Failed to find connection? Should not happen. */
				break;
			}
		}
	}
}

/*
 * Build a Plaza Sector with Hazards
 */
static void build_sector_plaza(int y0, int x0)
{
	int y1 = y0 * BLOCK_HGT;
	int x1 = x0 * BLOCK_WID;
	int y2 = (y0 + 2) * BLOCK_HGT - 1;
	int x2 = (x0 + 2) * BLOCK_WID - 1;
	int x, y, i;
	const biome_gen_data *bi = &biome_table[biome_clamp(dun->biome_map[y0][x0])];

	/* Safety */
	if (y2 >= DUNGEON_HGT) y2 = DUNGEON_HGT - 1;
	if (x2 >= DUNGEON_WID) x2 = DUNGEON_WID - 1;

	/* Fill with Floor */
	for (y = y1; y <= y2; y++)
	{
		for (x = x1; x <= x2; x++)
		{
			if (cave_m_idx[y][x] != 0) continue; /* never fill over a monster */
			cave_feat[y][x] = FEAT_FLOOR;
			set_elevation(y, x, ELEV_GROUND);
			cave_info[y][x] |= CAVE_ROOM;
		}
	}

	/* Select Hazard (biome-themed channel, Option 2b) */
	int hazard_type = biome_pick_value(&bi->plaza_stream);

	/* Generate Rivers (1-3): meandering, variable-width hazard channels.
	 * Each river flows from one plaza edge to the opposite edge, following
	 * an irregular compound-sine meander (like a real river) whose width
	 * swells at the apex of bends and narrows on the straights. */
	int num_streams = 1 + rand_int(3);
	for (i = 0; i < num_streams; i++)
	{
		int sy, sx, ey, ex;
		/* Random start/end on edges */
		if (rand_int(2) == 0) { /* Top/Bottom */
			sy = y1 + 1; sx = rand_range(x1 + 1, x2 - 1);
			ey = y2 - 1; ex = rand_range(x1 + 1, x2 - 1);
		} else { /* Left/Right */
			sy = rand_range(y1 + 1, y2 - 1); sx = x1 + 1;
			ey = rand_range(y1 + 1, y2 - 1); ex = x2 - 1;
		}

		/* Direct course from source to mouth */
		double ddx = (double)(ex - sx);
		double ddy = (double)(ey - sy);
		int steps = MAX(ABS(ex - sx), ABS(ey - sy));
		if (steps < 1) steps = 1;
		double len = (double)steps;

		/* Unit vector perpendicular to the direct course (meander sway) */
		double perp_x = -ddy / len;
		double perp_y = ddx / len;

		/* Irregular meander: two sine waves of different frequency/phase */
		int waves = rand_range(1, 2);
		double phase1 = (double)rand_int(6283) / 1000.0;
		double phase2 = (double)rand_int(6283) / 1000.0;
		double amp1 = 1.5 + (double)rand_int(16) / 10.0; /* 1.5..3.0 tiles */
		double amp2 = amp1 * 0.4; /* Compound ripple */

		/* Width: wide at bends, narrow on the straights */
		int width_amp = rand_range(1, 2);
		int pool_timer = 0;
		int hw = 1;
		int t, s;

		for (t = 0; t <= steps; t++)
		{
			double u = (double)t / len;
			double meander = sin(2.0 * 3.14159265 * waves * u + phase1);

			/* Occasionally dig a pool at a big bend */
			if (pool_timer > 0) pool_timer--;
			hw = 1 + (int)(width_amp * fabs(meander));
			if ((pool_timer == 0) && (fabs(meander) > 0.75) && (rand_int(100) < 15))
			{
				hw += 1;
				pool_timer = rand_range(2, 4);
			}
			if (hw > 3) hw = 3;

			/* Sub-sample the path so fast meanders never leave gaps */
			for (s = 0; s < 4; s++)
			{
				double uu = (double)(t + s * 0.25) / len;
				int cx, cy, wy, wx;

				if (uu > 1.0) break;

				/* Meander offset, tapered to zero at both banks */
				double m1 = sin(2.0 * 3.14159265 * waves * uu + phase1);
				double m2 = sin(2.0 * 3.14159265 * waves * 2.3 * uu + phase2);
				double off = (amp1 * m1 + amp2 * m2) * sin(3.14159265 * uu);

				cx = (int)(sx + ddx * uu + perp_x * off + 0.5);
				cy = (int)(sy + ddy * uu + perp_y * off + 0.5);

				/* Keep the river inside the plaza */
				if (cx < x1 + 1) cx = x1 + 1;
				if (cx > x2 - 1) cx = x2 - 1;
				if (cy < y1 + 1) cy = y1 + 1;
				if (cy > y2 - 1) cy = y2 - 1;

				/* Paint a rounded cross-section (diamond) of the current width */
				for (wy = -hw; wy <= hw; wy++)
				{
					for (wx = -hw; wx <= hw; wx++)
					{
						int ty = cy + wy;
						int tx = cx + wx;

						if (ABS(wy) + ABS(wx) > hw) continue;
						if (ty < y1 || ty > y2 || tx < x1 || tx > x2) continue;
						/* Never paint the river over a monster (guards, folly
						 * vaults and ambushes are placed before sectors and would
						 * instantly die or get stuck in the hazard). */
						if (cave_m_idx[ty][tx] != 0) continue;
						cave_feat[ty][tx] = hazard_type;
					}
				}
			}
		}
	}

    /* Add details using stamps (rubble/grass) */
    stamp_type detail_stamp;
    detail_stamp.elev = ELEV_GROUND;
    detail_stamp.radius = 2;
    detail_stamp.threshold = 30;
    detail_stamp.roughness = 40;
    detail_stamp.overwrite = FALSE;
    detail_stamp.circular = TRUE;

    for (i = 0; i < 4; i++) {
        detail_stamp.feat = biome_pick_value(&bi->plaza_detail);
        int ty = rand_range(y1 + 3, y2 - 3);
        int tx = rand_range(x1 + 3, x2 - 3);
        universal_stamp(ty, tx, detail_stamp);
    }

	/* Force Random Bridges (to ensure multiplicity).
	 * A bit wider than before so they comfortably span the new rivers. */
    stamp_type bridge_stamp;
    bridge_stamp.feat = FEAT_FLOOR;
    bridge_stamp.elev = ELEV_GROUND;
    bridge_stamp.radius = 2;
    bridge_stamp.threshold = 100; /* 100% chance */
    bridge_stamp.roughness = 0;
    bridge_stamp.overwrite = TRUE;
    bridge_stamp.circular = FALSE;

	for (i = 0; i < 2; i++)
	{
		int by = rand_range(y1 + 2, y2 - 2);
		int bx = rand_range(x1 + 2, x2 - 2);
        universal_stamp(by, bx, bridge_stamp);
	}

	/* Ensure Connectivity */
	ensure_safe_connectivity(y1, x1, y2, x2);
}

/*
 * Build a Dark Sector (Shifting Labyrinth)
 */
/*
 * Build a Shifting Maze Sector: Organic, hazardous, and rare.
 */
static void build_sector_shifting_maze(int y0, int x0)
{
    int y1 = y0 * BLOCK_HGT;
    int x1 = x0 * BLOCK_WID;
    int y2 = (y0 + 2) * BLOCK_HGT - 1;
    int x2 = (x0 + 2) * BLOCK_WID - 1;
    int x, y, i;
    const biome_gen_data *bi = &biome_table[biome_clamp(dun->biome_map[y0][x0])];

    int cy = (y1 + y2) / 2;
    int cx = (x1 + x2) / 2;

    /* Fill the sector with floor first, protecting existing rooms */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;
            if (cave_info[y][x] & CAVE_ROOM) continue;
            if (cave_m_idx[y][x] != 0) continue;
            cave_feat[y][x] = FEAT_FLOOR;
            /* The maze is ground-level terrain -- flatten any elevated
             * tiles that bled in from neighboring sector stamps. */
            set_elevation(y, x, ELEV_GROUND);
            cave_info[y][x] |= CAVE_ROOM;
        }
    }

    /* Build organic walls using overlapping blob stamps */
    stamp_type wall_stamp;
    wall_stamp.feat = FEAT_WALL_EXTRA;
    wall_stamp.elev = ELEV_GROUND;
    wall_stamp.radius = 3;
    wall_stamp.threshold = 40;
    wall_stamp.roughness = 30;
    wall_stamp.overwrite = TRUE;
    wall_stamp.circular = TRUE;

    int num_stamps = rand_range(10, 20);
    for (i = 0; i < num_stamps; i++) {
        int ty = rand_range(y1 + 3, y2 - 3);
        int tx = rand_range(x1 + 3, x2 - 3);
        universal_stamp(ty, tx, wall_stamp);
    }

    /* Mark only a sparse subset of walls as active to keep the maze feel
       without overwhelming the dungeon with wandering wall tiles. */
    {
        int count = 0, max_active = rand_range(12, 25);
        for (y = y1; y <= y2; y++) {
            for (x = x1; x <= x2; x++) {
                if (cave_feat[y][x] == FEAT_WALL_EXTRA
                    && !(cave_info[y][x] & CAVE_ICKY)
                    && count < max_active
                    && rand_int(3) == 0) {
                    cave_info[y][x] |= CAVE_ACTIVE;
                    count++;
                }
            }
        }
    }

    /* Biome floor styling (Option 2b): tint the maze floor.  Deep hazards
       are skipped so the maze's plain floor-based connectivity pass never
       sees impassable tiles. */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;
            if (cave_feat[y][x] != FEAT_FLOOR) continue;
            if (cave_m_idx[y][x] != 0) continue; /* don't tint a monster's tile */
            byte feat = biome_pick_value(&bi->floor_fill);
            if (feat != FEAT_DEEP_LAVA && feat != FEAT_DEEP_WATER)
                cave_feat[y][x] = feat;
        }
    }

    ensure_connectivity(y1, x1, y2, x2);

    /* Place the High-Value Object at the center */
    if (cave_floor_bold(cy, cx)) {
        object_level += 15; /* Significant boost for this rare sector */
        place_object(cy, cx, TRUE, TRUE);
        object_level -= 15;
        cave_feat[cy][cx] = FEAT_GLOWING_TILE;

    }
}

/*
 * Force a path to the center (11, 11) in the local CA grid to guarantee connectivity
 */
static void force_ca_path(bool ca_grid[22][22], int r_start, int c_start)
{
    int r = r_start;
    int c = c_start;
    while (r != 11 || c != 11)
    {
        ca_grid[r][c] = FALSE;
        if (r < 11) r++;
        else if (r > 11) r--;
        if (c < 11) c++;
        else if (c > 11) c--;
    }
    ca_grid[11][11] = FALSE;
}

/*
 * Recursive helper to carve the Dark Maze inside the CA cavern floor
 */
static void carve_maze_dark(int y, int x, int y1, int x1, int y2, int x2, bool ca_grid[22][22], byte wall_feat)
{
    int i, d;
    int dirs[4] = { 0, 1, 2, 3 };

    /* Shuffle directions */
    for (i = 0; i < 4; i++)
    {
        int j = rand_int(4);
        int temp = dirs[i];
        dirs[i] = dirs[j];
        dirs[j] = temp;
    }

    for (i = 0; i < 4; i++)
    {
        int dy = 0, dx = 0;
        d = dirs[i];
        if (d == 0) dy = -2;
        else if (d == 1) dy = 2;
        else if (d == 2) dx = -2;
        else if (d == 3) dx = 2;

        int ny = y + dy;
        int nx = x + dx;

        /* Check bounds and ensure we only carve into un-carved Dark Maze walls inside the CA floor */
        if (ny > y1 && ny < y2 && nx > x1 && nx < x2 && 
            cave_feat[ny][nx] == wall_feat &&
            cave_sector[ny][nx] == SECTOR_DARK &&
            !ca_grid[ny - y1][nx - x1])
        {
            cave_feat[ny][nx] = FEAT_FLOOR;
            set_elevation(ny, nx, ELEV_GROUND);
            cave_feat[y + dy / 2][x + dx / 2] = FEAT_FLOOR;
            set_elevation(y + dy / 2, x + dx / 2, ELEV_GROUND);
            carve_maze_dark(ny, nx, y1, x1, y2, x2, ca_grid, wall_feat);
        }
    }
}

/*
 * Build a Dark Maze Sector: An organic-shaped maze that restricts vision.
 *
 * The sector is no longer a solid rectangle.  A cellular-automata mask is
 * grown from the centre so the dark maze has an irregular, blob-like outline
 * like the cavern/plaza sectors.  The recursive-backtracker maze is carved
 * inside that organic outline, 1-3 access points are opened on the boundary,
 * and a connectivity pass guarantees that every part of the maze can be
 * reached from at least one access point.
 */
static void build_sector_dark(int y0, int x0)
{
    int y, x, r, c, iter;
    int y1 = y0 * BLOCK_HGT;
    int x1 = x0 * BLOCK_WID;
    int y2 = (y0 + 2) * BLOCK_HGT - 1;
    int x2 = (x0 + 2) * BLOCK_WID - 1;
    int h = y2 - y1 + 1;
    int w = x2 - x1 + 1;

    bool mask[22][22];      /* TRUE = tile belongs to the organic dark sector */
    bool ca_grid[22][22];   /* Internal CA grid for maze walls/floors */
    bool next_grid[22][22];

    int boundary_r[500], boundary_c[500], boundary_n;
    int access_placed, desired_access;
    int pick, ar, ac, d;
    int valid_dirs[4], valid_n;
    int out_r, out_c;
    int qy[500], qx[500], qh, qt;
    int comp[22][22];
    int comp_count, best_comp, best_size, size;
    const biome_gen_data *bi = &biome_table[biome_clamp(dun->biome_map[y0][x0])];

    /* 1. Generate a rounded, irregular boundary mask like cavern sectors.
     *    Start from a noisy circle/ellipse and let the CA smooth it into
     *    an organic blob rather than a rectangular block.
     */
    {
        int cy = h / 2;
        int cx = w / 2;
        int max_r = (cy < cx ? cy : cx) - 1;
        int base_r = max_r - rand_int(3);

        for (r = 0; r < h; r++)
        {
            for (c = 0; c < w; c++)
            {
                int dy = r - cy;
                int dx = c - cx;
                int d = distance(0, 0, dy, dx);

                if (d < base_r - 1)
                    mask[r][c] = TRUE;
                else if (d > base_r + 2)
                    mask[r][c] = FALSE;
                else
                    mask[r][c] = (rand_int(100) < 55);
            }
        }
    }

    /* Force a central open region so the maze always has a usable core */
    for (r = h / 2 - 3; r <= h / 2 + 3; r++)
    {
        for (c = w / 2 - 3; c <= w / 2 + 3; c++)
        {
            if (r >= 0 && r < h && c >= 0 && c < w)
                mask[r][c] = TRUE;
        }
    }

    /* Smooth the mask with cellular automata to create an organic blob */
    for (iter = 0; iter < 4; iter++)
    {
        for (r = 0; r < h; r++)
        {
            for (c = 0; c < w; c++)
            {
                int dr, dc;
                int neighbors = 0;

                if (r == 0 || r == h - 1 || c == 0 || c == w - 1)
                {
                    next_grid[r][c] = FALSE;
                    continue;
                }

                for (dr = -1; dr <= 1; dr++)
                {
                    for (dc = -1; dc <= 1; dc++)
                    {
                        if (mask[r + dr][c + dc])
                            neighbors++;
                    }
                }

                if (mask[r][c])
                    next_grid[r][c] = (neighbors >= 4);
                else
                    next_grid[r][c] = (neighbors >= 5);
            }
        }
        memcpy(mask, next_grid, sizeof(mask));
    }

    /* Keep only the largest connected component so the sector is one blob */
    for (r = 0; r < h; r++)
        for (c = 0; c < w; c++)
            comp[r][c] = 0;

    comp_count = 0;
    best_comp = -1;
    best_size = 0;

    for (r = 0; r < h; r++)
    {
        for (c = 0; c < w; c++)
        {
            if (!mask[r][c] || comp[r][c]) continue;

            comp_count++;
            qh = qt = 0;
            qy[qt] = r;
            qx[qt] = c;
            qt++;
            comp[r][c] = comp_count;
            size = 1;

            while (qh != qt)
            {
                int cr = qy[qh];
                int cc = qx[qh];
                qh++;

                for (d = 0; d < 4; d++)
                {
                    int nr = cr + ddy_ddd[d];
                    int nc = cc + ddx_ddd[d];

                    if (nr >= 0 && nr < h && nc >= 0 && nc < w &&
                        mask[nr][nc] && !comp[nr][nc])
                    {
                        comp[nr][nc] = comp_count;
                        size++;
                        if (qt < 499)
                        {
                            qy[qt] = nr;
                            qx[qt] = nc;
                            qt++;
                        }
                    }
                }
            }

            if (size > best_size)
            {
                best_size = size;
                best_comp = comp_count;
            }
        }
    }

    if (best_comp > 0)
    {
        for (r = 0; r < h; r++)
            for (c = 0; c < w; c++)
                if (mask[r][c] && comp[r][c] != best_comp)
                    mask[r][c] = FALSE;
    }

    /* 2. Generate internal CA pattern for the maze, constrained to the mask */
    for (r = 0; r < h; r++)
    {
        for (c = 0; c < w; c++)
        {
            if (!mask[r][c] || r == 0 || r == h - 1 || c == 0 || c == w - 1)
            {
                ca_grid[r][c] = TRUE;
            }
            else
            {
                ca_grid[r][c] = (rand_int(100) < 42);
            }
        }
    }

    /* Force a central open region */
    for (r = h / 2 - 2; r <= h / 2 + 2; r++)
    {
        for (c = w / 2 - 2; c <= w / 2 + 2; c++)
        {
            if (r >= 0 && r < h && c >= 0 && c < w && mask[r][c])
                ca_grid[r][c] = FALSE;
        }
    }

    /* Run CA iterations */
    for (iter = 0; iter < 4; iter++)
    {
        for (r = 0; r < h; r++)
        {
            for (c = 0; c < w; c++)
            {
                int dr, dc;
                int neighbors = 0;

                if (!mask[r][c] || r == 0 || r == h - 1 || c == 0 || c == w - 1)
                {
                    next_grid[r][c] = TRUE;
                    continue;
                }

                for (dr = -1; dr <= 1; dr++)
                {
                    for (dc = -1; dc <= 1; dc++)
                    {
                        if (ca_grid[r + dr][c + dc])
                            neighbors++;
                    }
                }

                next_grid[r][c] = (neighbors >= 5);
            }
        }
        memcpy(ca_grid, next_grid, sizeof(ca_grid));
    }

    /* 3. Apply the organic dark sector: only mask tiles become maze walls */
    for (y = y1; y <= y2; y++)
    {
        for (x = x1; x <= x2; x++)
        {
            if (!in_bounds(y, x)) continue;

            /* Never bury an existing vault or room under the dark maze --
             * their walls and occupants (e.g. guard posts) must stay intact. */
            if (cave_info[y][x] & (CAVE_ICKY | CAVE_ROOM)) continue;
            if (cave_m_idx[y][x] != 0) continue;        /* never fill over a monster */

            r = y - y1;
            c = x - x1;

            if (mask[r][c])
            {
                cave_feat[y][x] = bi->wall_inner;
                cave_info[y][x] |= CAVE_ROOM;
                cave_info[y][x] &= ~(CAVE_GLOW | CAVE_MARK);
                cave_sector[y][x] = SECTOR_DARK;
            }
        }
    }

    /* 4. Create 1-3 access points on the organic boundary */
    boundary_n = 0;
    for (r = 1; r < h - 1; r++)
    {
        for (c = 1; c < w - 1; c++)
        {
            if (!mask[r][c]) continue;

            if (!mask[r - 1][c] || !mask[r + 1][c] ||
                !mask[r][c - 1] || !mask[r][c + 1])
            {
                boundary_r[boundary_n] = r;
                boundary_c[boundary_n] = c;
                boundary_n++;
            }
        }
    }

    desired_access = rand_range(1, 3);
    access_placed = 0;

    while (access_placed < desired_access && boundary_n > 0)
    {
        int new_n, i;

        /* Pick a random boundary cell */
        pick = rand_int(boundary_n);
        ar = boundary_r[pick];
        ac = boundary_c[pick];

        /* Find valid outward directions (into non-mask space) */
        valid_n = 0;
        if (ar > 0 && !mask[ar - 1][ac]) valid_dirs[valid_n++] = 0;     /* north */
        if (ar < h - 1 && !mask[ar + 1][ac]) valid_dirs[valid_n++] = 1; /* south */
        if (ac > 0 && !mask[ar][ac - 1]) valid_dirs[valid_n++] = 2;     /* west */
        if (ac < w - 1 && !mask[ar][ac + 1]) valid_dirs[valid_n++] = 3; /* east */

        if (valid_n == 0)
        {
            /* Remove this cell and try again */
            boundary_n--;
            boundary_r[pick] = boundary_r[boundary_n];
            boundary_c[pick] = boundary_c[boundary_n];
            continue;
        }

        d = valid_dirs[rand_int(valid_n)];
        if (d == 0) { out_r = ar - 1; out_c = ac; }
        else if (d == 1) { out_r = ar + 1; out_c = ac; }
        else if (d == 2) { out_r = ar; out_c = ac - 1; }
        else { out_r = ar; out_c = ac + 1; }

        /* Make sure the tile just outside the maze is safe to open */
        if (!in_bounds(y1 + out_r, x1 + out_c) ||
            cave_perma_bold(y1 + out_r, x1 + out_c) ||
            cave_feat[y1 + out_r][x1 + out_c] == FEAT_SHAFT ||
            cave_feat[y1 + out_r][x1 + out_c] == FEAT_QUEST_ENTER ||
            cave_feat[y1 + out_r][x1 + out_c] == FEAT_QUEST_EXIT)
        {
            /* Remove this cell and try again */
            boundary_n--;
            boundary_r[pick] = boundary_r[boundary_n];
            boundary_c[pick] = boundary_c[boundary_n];
            continue;
        }

        /* Carve the access point into the maze and connect it to the centre */
        ca_grid[ar][ac] = FALSE;
        cave_feat[y1 + ar][x1 + ac] = FEAT_FLOOR;
        set_elevation(y1 + ar, x1 + ac, ELEV_GROUND);
        force_ca_path(ca_grid, ar, ac);

        /* Carve one tile outside the organic boundary so the access reaches the dungeon */
        cave_feat[y1 + out_r][x1 + out_c] = FEAT_FLOOR;
        set_elevation(y1 + out_r, x1 + out_c, ELEV_GROUND);
        cave_info[y1 + out_r][x1 + out_c] |= CAVE_ROOM;
        cave_info[y1 + out_r][x1 + out_c] &= ~(CAVE_GLOW | CAVE_MARK);

        access_placed++;

        /* Remove nearby boundary cells so access points are spread out */
        new_n = 0;
        for (i = 0; i < boundary_n; i++)
        {
            int dr = boundary_r[i] - ar;
            int dc = boundary_c[i] - ac;
            if (dr * dr + dc * dc >= 25)
            {
                boundary_r[new_n] = boundary_r[i];
                boundary_c[new_n] = boundary_c[i];
                new_n++;
            }
        }
        boundary_n = new_n;
    }

    /* Fallback: if the organic blob produced no usable boundary, force openings */
    if (access_placed == 0)
    {
        int forced[4][2] = { {1, 1}, {1, w - 2}, {h - 2, 1}, {h - 2, w - 2} };
        for (d = 0; d < 2; d++)
        {
            ar = forced[d][0];
            ac = forced[d][1];
            if (!mask[ar][ac]) continue;
            ca_grid[ar][ac] = FALSE;
            cave_feat[y1 + ar][x1 + ac] = FEAT_FLOOR;
            set_elevation(y1 + ar, x1 + ac, ELEV_GROUND);
            force_ca_path(ca_grid, ar, ac);
            access_placed++;
        }
    }

    /* 5. Carve the maze from the centre */
    cave_feat[y1 + h / 2][x1 + w / 2] = FEAT_FLOOR;
    set_elevation(y1 + h / 2, x1 + w / 2, ELEV_GROUND);
    carve_maze_dark(y1 + h / 2, x1 + w / 2, y1, x1, y2, x2, ca_grid, bi->wall_inner);

    /* 5.5 Biome floor styling (Option 2b): tint the dark maze floor.
       Deep hazards are safe here because ensure_safe_connectivity below
       bridges around impassable tiles. */
    for (y = y1; y <= y2; y++) {
        for (x = x1; x <= x2; x++) {
            if (!in_bounds(y, x)) continue;
            if (cave_feat[y][x] != FEAT_FLOOR) continue;
            if (cave_m_idx[y][x] != 0) continue; /* don't tint a monster's tile */
            cave_feat[y][x] = biome_pick_value(&bi->cavern_fill);
        }
    }

    /* 6. Ensure every floor tile in the sector is reachable */
    ensure_safe_connectivity(y1, x1, y2, x2);

    /* 7. Place exactly one good object randomly and add a few monsters */
    {
        int item_placed = 0;
        int monsters_placed = 0;
        int target_monsters = rand_range(2, 4);
        int tries;

        for (tries = 0; tries < 300 && (item_placed < 1 || monsters_placed < target_monsters); tries++)
        {
            y = rand_range(y1 + 1, y2 - 1);
            x = rand_range(x1 + 1, x2 - 1);

            if (cave_feat[y][x] == FEAT_FLOOR)
            {
                if (item_placed < 1)
                {
                    place_object(y, x, TRUE, FALSE); /* Good item */
                    item_placed++;
                }
                else if (monsters_placed < target_monsters)
                {
                    place_monster(y, x, MON_ALLOC_SLEEP);
                    monsters_placed++;
                }
            }
        }
    }
}

/*
 * Place Ancient Ruin
 */
static void place_ancient_ruin(void)
{
	int y, x, dy, dx;
	int y1, x1, y2, x2;
	int tries;

	for (tries = 0; tries < 100; tries++)
	{
		y = rand_range(10, DUNGEON_HGT - 30);
		x = rand_range(10, DUNGEON_WID - 30);

		/* Check space */
		bool safe = TRUE;
		for (dy = 0; dy < 20; dy++)
		{
			for (dx = 0; dx < 20; dx++)
			{
				if (!in_bounds(y + dy, x + dx)) { safe = FALSE; break; }
				if (cave_perma_bold(y + dy, x + dx)) { safe = FALSE; break; }
				if (cave_feat[y+dy][x+dx] == FEAT_SHAFT ||
				    cave_feat[y+dy][x+dx] == FEAT_QUEST_ENTER ||
				    cave_feat[y+dy][x+dx] == FEAT_QUEST_EXIT) { safe = FALSE; break; }
				/* Avoid existing rooms? */
				if (cave_info[y+dy][x+dx] & CAVE_ROOM) { safe = FALSE; break; }
			}
			if (!safe) break;
		}
		if (!safe) continue;

		/* Build */
		y1 = y; x1 = x;
		y2 = y + 19; x2 = x + 19;

		/* Base: Rubble and Floor mix */
		for (dy = 0; dy < 20; dy++) {
			for (dx = 0; dx < 20; dx++) {
				if (rand_int(100) < 70) cave_set_feat(y+dy, x+dx, FEAT_RUBBLE);
				else cave_set_feat(y+dy, x+dx, FEAT_FLOOR);
				cave_info[y+dy][x+dx] |= CAVE_ROOM; /* Mark as room so stairs avoid it */
			}
		}

		/* Streets: Cross */
		for (dy = 0; dy < 20; dy++) cave_set_feat(y+dy, x+10, FEAT_FLOOR);
		for (dx = 0; dx < 20; dx++) cave_set_feat(y+10, x+dx, FEAT_FLOOR);

		/* Points of Interest: Doors */
		int doors = rand_range(1, 3);
		int i;
		for (i = 0; i < doors; i++) {
			int ty, tx;
			int d_tries = 0;
			while (d_tries++ < 100) {
				ty = rand_range(y1 + 1, y2 - 1);
				tx = rand_range(x1 + 1, x2 - 1);
				if (cave_feat[ty][tx] == FEAT_RUBBLE) {
					cave_set_feat(ty, tx, FEAT_RUIN_DOOR);
					break;
				}
			}
		}

		if (cheat_room) msg_print("Ancient Ruin generated.");
		return;
	}
}

/*
 * Populate the level with cover features
 */
void populate_cover_features(void)
{
    int y, x, i;

    /* Place some cover in rooms */
    for (i = 0; i < dun->cent_n; i++) {
        y = dun->cent[i].y;
        x = dun->cent[i].x;

        /* 50% chance for cover in a room */
        if (rand_int(100) < 50) {
            int num_cover = 2 + rand_int(4);
            int j;
            for (j = 0; j < num_cover; j++) {
                int ty = rand_spread(y, 4);
                int tx = rand_spread(x, 4);

                if (!in_bounds(ty, tx)) continue;
                if (cave_naked_bold(ty, tx)) {
                    int roll = rand_int(100);
                    int feat = FEAT_BOULDER;
                    int dura = COVER_DURABILITY_BOULDER;
                    int type = COVER_MEDIUM;

                    if (roll < 30) {
                        feat = FEAT_CRATE;
                        dura = 20;
                        type = COVER_LIGHT;
                    } else if (roll < 50) {
                        feat = FEAT_BARREL;
                        dura = 20;
                        type = COVER_LIGHT;
                    } else if (roll < 70) {
                        feat = FEAT_STONE_PILLAR;
                        dura = COVER_DURABILITY_WALL;
                        type = COVER_HEAVY;
                    }

                    create_cover_at(ty, tx, type, dura, feat);
                }
            }
        }
    }
}

/*
 * Adds atmospheric "flavor" features to empty floor spaces to break up the void.
 */
static void scatter_ambient_detail(void)
{
    int y, x, i;
    /* Scaled density — /200 instead of /50 to avoid 75% wasted iterations */
    int density = (DUNGEON_HGT * DUNGEON_WID) / 200;

    for (i = 0; i < density; i++)
    {
        y = rand_int(DUNGEON_HGT);
        x = rand_int(DUNGEON_WID);

        /* Target empty floor tiles.
         * FIX: We removed the check for !(cave_info[y][x] & CAVE_ROOM)
         * so that fractal hills and cavern floors get detailed too.
         * Skip the dark maze so its limited vision is not undermined by
         * glowing crystals or campfires.
         */
        if (cave_naked_bold(y, x) && cave_feat[y][x] == FEAT_FLOOR &&
            cave_sector[y][x] != SECTOR_DARK)
        {
            int roll = rand_int(100);

            if (roll < 3) {
                /* An old, abandoned campsite */
                cave_feat[y][x] = FEAT_RUBBLE;
                /* Campfires/Embers glow in the dark! */
                cave_info[y][x] |= (CAVE_GLOW | CAVE_MARK);
            }
            else if (roll < 10) {
                /* Patches of moss or grass */
                cave_feat[y][x] = FEAT_GRASS;
            }
            else if (roll < 13) {
                /* A lone, mysterious pillar */
                cave_feat[y][x] = FEAT_STONE_PILLAR;
            }
            else if (roll < 16) {
                /* Natural glowing crystals - helps break up the "black void" */
                cave_feat[y][x] = FEAT_GLOWING_TILE;
                cave_info[y][x] |= (CAVE_GLOW | CAVE_MARK);
            }
            else if (roll < 20) {
                /* A puddle of water */
                cave_feat[y][x] = FEAT_SHAL_WATER;
            }
        }
    }
}

/*
 * Updated populate_features to be more aggressive with detail.
 */
static void populate_features(void)
{
	int y, x, i;

	/* Place Ancient Ruins (Rarely) */
	if (p_ptr->depth > 0 && rand_int(100) < 5)
	{
		place_ancient_ruin();
	}

	/* Place Glowing Tiles (Secret Discovery) */
	if (p_ptr->depth > 0)
	{
		for (i = 0; i < rand_range(3, 8); i++)
		{
			int d = 0;
			while (d < 1000) {
				d++;
				y = rand_range(1, DUNGEON_HGT - 2);
				x = rand_range(1, DUNGEON_WID - 2);
				if (cave_floor_bold(y, x) && cave_naked_bold(y, x) &&
				    cave_sector[y][x] != SECTOR_DARK) {
					cave_set_feat(y, x, FEAT_GLOWING_TILE);
					break;
				}
			}
		}
	}

	/* Place Fountains */
	for (i = 0; i < rand_range(2, 5); i++) {
		int d = 0;
		while (d < 1000) {
			d++;
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);
			if (cave_clean_bold(y, x) && (cave_info[y][x] & CAVE_ROOM) &&
			    cave_sector[y][x] != SECTOR_DARK) {
				cave_feat[y][x] = FEAT_FOUNTAIN;
				break;
			}
		}
	}

	/* Place Cartographer's Desk */
	if (rand_int(100) < 40) { /* 40% chance */
		int d = 0;
		while (d < 1000) {
			d++;
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);
			if (cave_clean_bold(y, x) && (cave_info[y][x] & CAVE_ROOM) &&
			    cave_sector[y][x] != SECTOR_DARK) {
				cave_feat[y][x] = FEAT_CARTOGRAPHER;
				break;
			}
		}
	}

	/* Place Heroic Remains in dead ends */
	for (i = 0; i < rand_range(1, 3); i++) {
		int d = 0;
		while (d < 1000) {
			d++;
			y = rand_range(1, DUNGEON_HGT - 2);
			x = rand_range(1, DUNGEON_WID - 2);
			if (cave_floor_bold(y, x) && cave_naked_bold(y, x)) {
				/* Check for 3 walls */
				if (next_to_walls(y, x) >= 3) {
					cave_feat[y][x] = FEAT_HEROIC_REMAINS;
					break;
				}
			}
		}
	}
}


/*
 * Choose the mirror wall feature for a wall tile based on the local floor
 * layout.  Mirrors are ordinary walls for movement/LOS, but beams and bolts
 * ricochet off them (see project_bolt_beam_ball_aux() in spells1.c).
 *
 *   - end/side wall of an east-west corridor run   -> '|'  (reflects horizontal)
 *   - end/side wall of a north-south corridor run  -> '-'  (reflects vertical)
 *   - corners / bends / open walls                 -> '/' or '\\' (diagonal)
 *
 * Returns 0 if the tile has no adjacent floor (not a usable wall).
 */
static int mirror_type_for_wall(int y, int x)
{
	bool fe, fw, fn, fs;

	fe = in_bounds(y, x + 1) && cave_floor_bold(y, x + 1);
	fw = in_bounds(y, x - 1) && cave_floor_bold(y, x - 1);
	fn = in_bounds(y - 1, x) && cave_floor_bold(y - 1, x);
	fs = in_bounds(y + 1, x) && cave_floor_bold(y + 1, x);

	/* Straight east-west run: floor only on the east/west sides */
	if ((fe || fw) && !fn && !fs)
		return FEAT_WALL_MIRROR_V;

	/* Straight north-south run: floor only on the north/south sides */
	if ((fn || fs) && !fe && !fw)
		return FEAT_WALL_MIRROR_H;

	/* Corners, bends and open (cavern) walls get a diagonal mirror */
	if (fe || fw || fn || fs)
		return (rand_int(2)) ? FEAT_WALL_MIRROR_DA : FEAT_WALL_MIRROR_DB;

	/* Diagonal-only adjacency (e.g. wall nib at a corridor bend) */
	if ((in_bounds(y - 1, x + 1) && cave_floor_bold(y - 1, x + 1)) ||
	    (in_bounds(y + 1, x + 1) && cave_floor_bold(y + 1, x + 1)) ||
	    (in_bounds(y + 1, x - 1) && cave_floor_bold(y + 1, x - 1)) ||
	    (in_bounds(y - 1, x - 1) && cave_floor_bold(y - 1, x - 1)))
		return (rand_int(2)) ? FEAT_WALL_MIRROR_DA : FEAT_WALL_MIRROR_DB;

	return 0;
}


/*
 * Place reflective mirror walls in the dungeon.
 *
 * Mirrors make spells/projectiles ricochet, which is most effective in
 * corridors and a genuine hazard in open caverns (your own bolt can come
 * back at you).  Most mirrors go on corridor walls; a few go on room /
 * cavern perimeter walls.  Vaults, sanctums and the shifting/dark mazes
 * are left untouched.
 */
static void place_mirror_walls(void)
{
	int attempts;
	int y, x, feat;

	/* Corridor mirrors (the main show) */
	for (attempts = 0; attempts < 90; attempts++)
	{
		y = rand_range(1, DUNGEON_HGT - 2);
		x = rand_range(1, DUNGEON_WID - 2);
		feat = cave_feat[y][x];

		/* Regular granite wall only */
		if (feat < FEAT_WALL_EXTRA || feat > FEAT_WALL_SOLID) continue;

		/* Never inside a vault/sanctum or the shifting/dark mazes */
		if (cave_info[y][x] & CAVE_ICKY) continue;
		if (cave_sector[y][x] == SECTOR_DARK ||
		    cave_sector[y][x] == SECTOR_SHIFTING) continue;

		/* Must sit next to a corridor floor (not a room interior) */
		{
			bool corridor = FALSE;
			int dy, dx;
			for (dy = -1; dy <= 1 && !corridor; dy++)
			{
				for (dx = -1; dx <= 1; dx++)
				{
					int ny = y + dy, nx = x + dx;
					if (dy == 0 && dx == 0) continue;
					if (!in_bounds(ny, nx)) continue;
					if (cave_floor_bold(ny, nx) &&
					    !(cave_info[ny][nx] & CAVE_ROOM))
					{
						corridor = TRUE;
						break;
					}
				}
			}
			if (!corridor) continue;
		}

		/* Orient the mirror to the local corridor axis */
		feat = mirror_type_for_wall(y, x);
		if (!feat) continue;

		cave_set_feat(y, x, feat);
	}

	/* A few mirrors on room / cavern perimeter walls */
	for (attempts = 0; attempts < 40; attempts++)
	{
		y = rand_range(1, DUNGEON_HGT - 2);
		x = rand_range(1, DUNGEON_WID - 2);
		feat = cave_feat[y][x];

		/* Regular granite wall only */
		if (feat < FEAT_WALL_EXTRA || feat > FEAT_WALL_SOLID) continue;
		if (cave_info[y][x] & CAVE_ICKY) continue;
		if (cave_sector[y][x] == SECTOR_DARK ||
		    cave_sector[y][x] == SECTOR_SHIFTING) continue;

		/* Must sit next to a room (cavern) floor */
		{
			bool room = FALSE;
			int dy, dx;
			for (dy = -1; dy <= 1 && !room; dy++)
			{
				for (dx = -1; dx <= 1; dx++)
				{
					int ny = y + dy, nx = x + dx;
					if (dy == 0 && dx == 0) continue;
					if (!in_bounds(ny, nx)) continue;
					if (cave_floor_bold(ny, nx) &&
					    (cave_info[ny][nx] & CAVE_ROOM))
					{
						room = TRUE;
						break;
					}
				}
			}
			if (!room) continue;
		}

		feat = mirror_type_for_wall(y, x);
		if (!feat) continue;

		cave_set_feat(y, x, feat);
	}
}


/*
 * Build a Hill Sector with ramps and paths
 */
/*
 * Build an organic, fractal-based pit sector with guaranteed escape routes.
 */

/*
 * Generate a new dungeon level
 *
 * Note that "dun_body" adds about 4000 bytes of memory to the stack.
 */

/*
 * Jitter sector boundaries to break up straight walls.
 */
static void jitter_sector_boundaries(void)
{
	int y, x;
	int dir;

	for (y = 1; y < DUNGEON_HGT - 1; y++)
	{
		for (x = 1; x < DUNGEON_WID - 1; x++)
		{
			if (cave_feat[y][x] < FEAT_WALL_EXTRA) continue;
			if (cave_feat[y][x] > FEAT_WALL_SOLID) continue;

			/* Never jitter vault walls open -- special rooms may hold out-of-depth
			 * guardians that must stay contained behind their intended walls. */
			if (cave_info[y][x] & CAVE_ICKY) continue;

			bool is_boundary = FALSE;
			int sect = cave_sector[y][x];

			if (cave_sector[y - 1][x] != sect) is_boundary = TRUE;
			if (cave_sector[y + 1][x] != sect) is_boundary = TRUE;
			if (cave_sector[y][x - 1] != sect) is_boundary = TRUE;
			if (cave_sector[y][x + 1] != sect) is_boundary = TRUE;

			/* Keep the dark maze's organic outline smooth; don't jitter it */
			if (sect == SECTOR_DARK) is_boundary = FALSE;

			if (is_boundary)
			{
				int roll = rand_int(100);
				if (roll < 33)
				{
					/* Offset -1: turn wall into floor */
					cave_feat[y][x] = FEAT_FLOOR;
					cave_info[y][x] |= CAVE_ROOM;
				}
				else if (roll < 66)
				{
					/* Offset +1: turn an adjacent floor into a wall, if it's safe */
					for (dir = 0; dir < 8; dir++)
					{
						int ny = y + ddy_ddd[dir];
						int nx = x + ddx_ddd[dir];
						if (in_bounds(ny, nx))
						{
							if (cave_feat[ny][nx] == FEAT_FLOOR)
							{
								/* Check if it's safe to turn into wall (not a corridor) */
								int floor_neighbors = 0;
								int ndir;
								for (ndir = 0; ndir < 8; ndir++)
								{
									int nny = ny + ddy_ddd[ndir];
									int nnx = nx + ddx_ddd[ndir];
									if (in_bounds(nny, nnx) && cave_feat[nny][nnx] == FEAT_FLOOR) floor_neighbors++;
								}
								if (floor_neighbors >= 5 && cave_m_idx[ny][nx] == 0)
								{
									cave_feat[ny][nx] = FEAT_WALL_INNER;
									cave_info[ny][nx] &= ~CAVE_ROOM;
									break; /* Only do one */
								}
							}
						}
					}
				}
			}
		}
	}
}


/*
 * Cellular Automata (CA) Cave Smoothing Pass.
 * Analyzes wall/floor neighbors and toggles them if they are overwhelmingly
 * one or the other. Softens the "boxiness" of cavern sectors.
 */
static void smooth_caverns(void)
{
	int i, y, x;
	int dir;
	byte temp_feat[DUNGEON_HGT][DUNGEON_WID];

	/* Run for 2 iterations */
	for (i = 0; i < 2; i++)
	{
		/* Copy current state to temp array to allow simultaneous updates */
		for (y = 1; y < DUNGEON_HGT - 1; y++)
		{
			for (x = 1; x < DUNGEON_WID - 1; x++)
			{
				temp_feat[y][x] = cave_feat[y][x];
			}
		}

		for (y = 1; y < DUNGEON_HGT - 1; y++)
		{
			for (x = 1; x < DUNGEON_WID - 1; x++)
			{
				/* Only apply to SECTOR_CAVERN to maintain other sector structures */
				if (cave_sector[y][x] != SECTOR_CAVERN) continue;

				/* Do not overwrite permanent features or stairs/doors */
				if (cave_feat[y][x] >= FEAT_PERM_EXTRA || cave_feat[y][x] == FEAT_LESS || cave_feat[y][x] == FEAT_MORE || (cave_feat[y][x] >= FEAT_DOOR_HEAD && cave_feat[y][x] <= FEAT_DOOR_TAIL)) continue;

				/* Do not smooth vault walls away (vaults may hold out-of-depth
				 * monsters that must not be released by the CA pass). */
				if (cave_info[y][x] & CAVE_ICKY) continue;

				int floor_count = 0;
				int wall_count = 0;
				int biome = cave_biome[y][x];
				const biome_gen_data *bi = &biome_table[biome_clamp(biome)];

				for (dir = 0; dir < 8; dir++)
				{
					int ny = y + ddy_ddd[dir];
					int nx = x + ddx_ddd[dir];
					if (ny > 0 && ny < DUNGEON_HGT - 1 && nx > 0 && nx < DUNGEON_WID - 1)
					{
						byte f = temp_feat[ny][nx];
						if (f == FEAT_FLOOR || f == FEAT_ICE || f == FEAT_GRASS || f == FEAT_SWAMP || f == FEAT_MUD || f == FEAT_SHAL_WATER || f == FEAT_SHAL_LAVA || f == FEAT_DEEP_WATER || f == FEAT_DEEP_LAVA)
						{
							floor_count++;
						}
						else if ((f >= FEAT_WALL_EXTRA && f <= FEAT_PERM_SOLID) || f == FEAT_WALL_ICE)
						{
							wall_count++;
						}
					}
				}

				bool is_wall = ((temp_feat[y][x] >= FEAT_WALL_EXTRA && temp_feat[y][x] <= FEAT_PERM_SOLID) || temp_feat[y][x] == FEAT_WALL_ICE);
				bool next_state = is_wall;

				/* Total neighbors including self */
				int walls = wall_count + (is_wall ? 1 : 0);

				if (is_wall)
					next_state = (walls >= bi->ca_wall_min && walls <= bi->ca_wall_max);
				else if (bi->ca_floor_exact)
					next_state = (walls == bi->ca_floor_min);
				else
					next_state = (walls >= bi->ca_floor_min);

				if (is_wall && !next_state)
				{
					/* Turn to floor (avoiding overwriting permanent or solid walls if they were excluded) */
					if ((cave_feat[y][x] <= FEAT_WALL_SOLID || cave_feat[y][x] == FEAT_WALL_ICE) &&
						cave_m_idx[y][x] == 0)
					{
						cave_feat[y][x] = FEAT_FLOOR;
						cave_info[y][x] |= CAVE_ROOM;
					}
				}
				else if (!is_wall && next_state)
				{
					/* Turn to wall -- never bury a monster */
					if (cave_m_idx[y][x] == 0)
					{
						cave_feat[y][x] = bi->wall_inner;
						cave_info[y][x] &= ~CAVE_ROOM;
					}
				}
			}
		}
	}
}

static void cave_gen(void)
{
	int i, k, y, x, y1, x1;

	bool destroyed = FALSE;

	bool lit_level = FALSE;

	dun_data *dun_body = malloc(sizeof(dun_data));
	if (!dun_body) return; /* safety fallback */

	byte level_bg = FEAT_WALL_EXTRA;
	int base_rooms = (p_ptr->depth < 10) ? DUN_ROOMS : (DUN_ROOMS + p_ptr->depth * 2);
	if (base_rooms > DUN_ROOMS * 3) base_rooms = DUN_ROOMS * 3;
	s16b dun_rooms = base_rooms * 2;

	/* Global data */
	dun = dun_body;

	/* Allow open levels. */

	if (allow_open_levels)
	{
		int chance1 = DUN_OPEN_FLOOR;
		int chance2 = DUN_OPEN_WATER;
		int chance3 = DUN_OPEN_CHAOS;
		int chance4 = DUN_OPEN_MAZE;
		int chance5 = DUN_OPEN_FOG;

		if (weirdness_is_rare)
		{
			chance1 /= 2;
			chance2 /= 2;
			chance3 /= 2;
			chance4 /= 2;
			chance5 /= 2;
		}

		if (magik(chance1))
		{
			level_bg = FEAT_FLOOR;
			lit_level = TRUE;
		}
		else if (magik(chance2))
		{
			level_bg = FEAT_SHAL_WATER;
			lit_level = TRUE;
		}
		else if (magik(chance3))
		{
			level_bg = FEAT_CHAOS_FOG;
		}
		else if (magik(chance4))
		{
			level_bg = FEAT_NONE;
			lit_level = TRUE;
		}
		else if (magik(chance5))
		{
			level_bg = FEAT_FOG;
		}
	}

	/* Hack -- Start with basic granite (or not) */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			byte bg = level_bg;

			/* Hack -- try to make something random if unspecified. */
			if (!level_bg)
			{
				switch ((x + y + randint(12)) % 12)
				{
					case 0:
					case 1:
					case 2:
					case 3:
					case 4:
					case 5:
					case 6:
					case 7:
					case 8:
						bg = FEAT_FLOOR;
						break;
					case 9:
						bg = FEAT_WALL_EXTRA;
						break;
					case 10:
						bg = FEAT_QUARTZ;
						break;
					case 11:
						bg = FEAT_MAGMA;
						break;
				}
			}

			/* Create level background */
			cave_feat[y][x] = bg;
		}
	}

	/* Possible "destroyed" level */
	if ((p_ptr->depth > 10) && (rand_int(DUN_DEST) == 0))
		destroyed = TRUE;

	/* Actual maximum number of rooms on this level */
	dun->row_rooms = DUNGEON_HGT / BLOCK_HGT;
	dun->col_rooms = DUNGEON_WID / BLOCK_WID;

	/* Initialize the room table */
	for (y = 0; y < dun->row_rooms; y++)
	{
		for (x = 0; x < dun->col_rooms; x++)
		{
			dun->room_map[y][x] = FALSE;
		}
	}

	/* Initialize Elevation */
	init_elevation();

	/* Initialize Sector Map to RUINS by default for all blocks */
	for (y = 0; y < dun->row_rooms; y++)
	{
		for (x = 0; x < dun->col_rooms; x++)
		{
			dun->sector_map[y][x] = SECTOR_RUINS;
		}
	}

	/* Build some rooms */
	for (i = 0; i < dun_rooms; i++)
	{
		/* Pick a block for the room */
		y = rand_int(dun->row_rooms);
		x = rand_int(dun->col_rooms);

		/* Align dungeon rooms */
		if (dungeon_align)
		{
			/* Slide some rooms right */
			if ((x % 3) == 0)
				x++;

			/* Slide some rooms left */
			if ((x % 3) == 2)
				x--;
		}

		/* Destroyed levels are boring */
		if (destroyed)
		{
			/* Attempt a "trivial" room */
			if (room_build(y, x, 1))
				continue;

			/* Never mind */
			continue;
		}


		/* Attempt a themed vault */
		if (allow_theme_vaults)
		{
			int chance = 70;

			if (weirdness_is_rare)
				chance = 10;

			if (magik(chance))
			{
				if (room_build(y, x, 9))
					continue;
			}
		}

		/* Attempt an "unusual" room */
		if (rand_int(DUN_UNUSUAL) < (p_ptr->depth + 20)) /* Added +20 to boost structure frequency */
		{
			/* Roll for room type */
			k = rand_int(100);

			/* Higher priority for Guard Posts and Sanctums */
			if ((k < 15) && (p_ptr->depth >= 5) && room_build(y, x, 17)) /* Guard Post */
				continue;

			/* Increase frequency of Large Rooms (Type 4) */
			if ((k < 40) && room_build(y, x, 4))
				continue;

			/* Attempt a very unusual room */
			if (rand_int(DUN_UNUSUAL) < p_ptr->depth)
			{
                /* Type 17 -- Guard Post Room (5% if depth >= 5) */
                if ((k < 5) && (p_ptr->depth >= 5) && room_build(y, x, 17))
                    continue;

                /* Type 18 -- Ambush Corridor (5% if depth >= 5) */
                if ((k < 10) && (p_ptr->depth >= 5) && room_build(y, x, 18))
                    continue;

                /* Type 11 -- Folly Vault (10% if depth > 30) */
                if ((k < 20) && (p_ptr->depth >= 30) && room_build(y, x, 11))
                    continue;

                /* Type 10 -- Sanctum (10% if depth > 40) */
                if ((k < 20) && (p_ptr->depth >= 40) && room_build(y, x, 10))
                    continue;

				/* Type 8 -- Greater vault (10%) */
				if ((k < 20) && room_build(y, x, 8))
					continue;

				/* Type 7 -- Lesser vault (15%) */
				if ((k < 25) && room_build(y, x, 7))
					continue;

				/* Type 6 -- Monster pit (25%) */
				if ((k < 50) && room_build(y, x, 6))
					continue;

				/* Type 5 -- Monster nest (30%) */
				if ((k < 80) && room_build(y, x, 5))
					continue;
			}

			/* Type 4 -- Large room (25%) */
			if ((k < 25) && room_build(y, x, 4))
				continue;

			/* Type 3 -- Cross room (25%) */
			if ((k < 50) && room_build(y, x, 3))
				continue;

			/* Type 2 -- Overlapping (50%) */
			if ((k < 100) && room_build(y, x, 2))
				continue;
		}

		/* Attempt a trivial room */
		if (room_build(y, x, 1))
		{
			/* If we successfully built a simple room in RUINS, try to cluster a neighborhood */
			if (dun->sector_map[y][x] == SECTOR_RUINS)
			{
				int cy, cx;
				for (cy = y - 1; cy <= y + 1; cy++)
				{
					for (cx = x - 1; cx <= x + 1; cx++)
					{
						if (cy >= 0 && cy < dun->row_rooms && cx >= 0 && cx < dun->col_rooms)
						{
							if (cy == y && cx == x) continue;
							if (rand_int(100) < 50) /* 50% chance to spawn an adjacent room */
							{
								room_build(cy, cx, 1);
							}
						}
					}
				}
			}
			continue;
		}
	}


	/* Destroy the level if necessary */
	if (destroyed)
		destroy_level();


	/* Initialize Sector Map & Biome Map */
	for (y = 0; y < dun->row_rooms; y += 2)
	{
		for (x = 0; x < dun->col_rooms; x += 2)
		{
			/* Determine biome type first (Clustered using neighbor inheritance) */
			int biome_type = BIOME_STONE;
			if (p_ptr->depth > 1)
			{
				int adjacent_biome = -1;
				if (x > 0 && rand_int(100) < 65) adjacent_biome = dun->biome_map[y][x-2];
				else if (y > 0 && rand_int(100) < 65) adjacent_biome = dun->biome_map[y-2][x];

				if (adjacent_biome >= BIOME_STONE && adjacent_biome <= BIOME_FUNGAL)
				{
					biome_type = adjacent_biome;
				}
				else
				{
					int b_roll = rand_int(100);
					if (b_roll < 40) biome_type = BIOME_STONE;
					else if (b_roll < 55) biome_type = BIOME_LAVA;
					else if (b_roll < 70) biome_type = BIOME_ICE;
					else if (b_roll < 85) biome_type = BIOME_SWAMP;
					else biome_type = BIOME_FUNGAL;
				}
			}

			/* Assign to all blocks in the 2x2 sector group */
			dun->biome_map[y][x] = biome_type;
			if (y + 1 < dun->row_rooms) dun->biome_map[y+1][x] = biome_type;
			if (x + 1 < dun->col_rooms) dun->biome_map[y][x+1] = biome_type;
			if (y + 1 < dun->row_rooms && x + 1 < dun->col_rooms) dun->biome_map[y+1][x+1] = biome_type;

			/* Choose sector type, biased by biome (Option 2a) */
			const biome_gen_data *bi = &biome_table[biome_clamp(biome_type)];
			int sect_type = biome_pick_value(&bi->sector_roll);

			/* Assign to all blocks in the 2x2 sector group */
			dun->sector_map[y][x] = sect_type;
			if (y + 1 < dun->row_rooms) dun->sector_map[y+1][x] = sect_type;
			if (x + 1 < dun->col_rooms) dun->sector_map[y][x+1] = sect_type;
			if (y + 1 < dun->row_rooms && x + 1 < dun->col_rooms) dun->sector_map[y+1][x+1] = sect_type;
		}
	}

	/* No "crowded" rooms yet */
	dun->crowded = FALSE;

	/* Sync Sector Map and Biome Map to Global arrays (Tile-mapped) */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			cave_sector[y][x] = dun->sector_map[y / BLOCK_HGT][x / BLOCK_WID];
			cave_biome[y][x] = dun->biome_map[y / BLOCK_HGT][x / BLOCK_WID];
		}
	}

	/* No rooms yet */
	dun->cent_n = 0;

	/* Build Special Sectors (Caverns and Plazas) */
	for (y = 0; y < dun->row_rooms; y += 2)
	{
		for (x = 0; x < dun->col_rooms; x += 2)
		{
			int sect = dun->sector_map[y][x];
			if (sect == SECTOR_SHIFTING)
				{
					build_sector_shifting_maze(y, x);
					/* Mark blocks as used */
					dun->room_map[y][x] = TRUE;
					if (y + 1 < dun->row_rooms) dun->room_map[y + 1][x] = TRUE;
					if (x + 1 < dun->col_rooms) dun->room_map[y][x + 1] = TRUE;
					if (y + 1 < dun->row_rooms && x + 1 < dun->col_rooms) dun->room_map[y + 1][x + 1] = TRUE;

					/* Add center for tunnels */
					if (dun->cent_n < CENT_MAX) {
						dun->cent[dun->cent_n].y = (y * BLOCK_HGT) + BLOCK_HGT;
						dun->cent[dun->cent_n].x = (x * BLOCK_WID) + BLOCK_WID;
						dun->cent_n++;
					}
				}
				else if (sect == SECTOR_DARK)
				{
					build_sector_dark(y, x);

					/* FIX: Mark blocks as used so winding tunnels don't gut the maze */
					dun->room_map[y][x] = TRUE;
					if (y + 1 < dun->row_rooms) dun->room_map[y + 1][x] = TRUE;
					if (x + 1 < dun->col_rooms) dun->room_map[y][x + 1] = TRUE;
					if (y + 1 < dun->row_rooms && x + 1 < dun->col_rooms) dun->room_map[y + 1][x + 1] = TRUE;

					/* Optional: Add center for tunnels to connect TO the maze */
					if (dun->cent_n < CENT_MAX) {
						dun->cent[dun->cent_n].y = (y * BLOCK_HGT) + BLOCK_HGT;
						dun->cent[dun->cent_n].x = (x * BLOCK_WID) + BLOCK_WID;
						dun->cent_n++;
					}
				}
				else if (sect == SECTOR_CAVERN)
				{
					build_sector_cavern(y, x);

					/* Mark blocks as used */
					dun->room_map[y][x] = TRUE;
					if (y + 1 < dun->row_rooms) dun->room_map[y + 1][x] = TRUE;
					if (x + 1 < dun->col_rooms) dun->room_map[y][x + 1] = TRUE;
					if (y + 1 < dun->row_rooms && x + 1 < dun->col_rooms) dun->room_map[y + 1][x + 1] = TRUE;

					/* Add center for tunnels */
					if (dun->cent_n < CENT_MAX) {
						dun->cent[dun->cent_n].y = (y * BLOCK_HGT) + BLOCK_HGT;
						dun->cent[dun->cent_n].x = (x * BLOCK_WID) + BLOCK_WID;
						dun->cent_n++;
					}
				}
				else if (sect == SECTOR_PLAZA)
				{
					build_sector_plaza(y, x);

					/* Mark blocks as used */
					dun->room_map[y][x] = TRUE;
					if (y + 1 < dun->row_rooms) dun->room_map[y + 1][x] = TRUE;
					if (x + 1 < dun->col_rooms) dun->room_map[y][x + 1] = TRUE;
					if (y + 1 < dun->row_rooms && x + 1 < dun->col_rooms) dun->room_map[y + 1][x + 1] = TRUE;

					/* Add center for tunnels */
					if (dun->cent_n < CENT_MAX) {
						dun->cent[dun->cent_n].y = (y * BLOCK_HGT) + BLOCK_HGT;
						dun->cent[dun->cent_n].x = (x * BLOCK_WID) + BLOCK_WID;
						dun->cent_n++;
					}
				}
				else if (sect == SECTOR_HILL || sect == SECTOR_PIT)
				{
					build_sector_populated(y, x);

					/* Do not mark blocks as used, allow rooms to be stamped over them */

					/* Add center for tunnels */
					if (dun->cent_n < CENT_MAX) {
						dun->cent[dun->cent_n].y = (y * BLOCK_HGT) + BLOCK_HGT;
						dun->cent[dun->cent_n].x = (x * BLOCK_WID) + BLOCK_WID;
						dun->cent_n++;
					}
				}
		}
	}

	/* Special boundary walls -- Top */
	for (x = 0; x < DUNGEON_WID; x++)
	{
		y = 0;

		/* Clear previous contents, add "solid" perma-wall */
		cave_feat[y][x] = FEAT_PERM_SOLID;
	}

	/* Special boundary walls -- Bottom */
	for (x = 0; x < DUNGEON_WID; x++)
	{
		y = DUNGEON_HGT - 1;

		/* Clear previous contents, add "solid" perma-wall */
		cave_feat[y][x] = FEAT_PERM_SOLID;
	}

	/* Special boundary walls -- Left */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		x = 0;

		/* Clear previous contents, add "solid" perma-wall */
		cave_feat[y][x] = FEAT_PERM_SOLID;
	}

	/* Special boundary walls -- Right */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		x = DUNGEON_WID - 1;

		/* Clear previous contents, add "solid" perma-wall */
		cave_feat[y][x] = FEAT_PERM_SOLID;
	}

	/* Jitter sector boundaries to reduce boxiness */
	jitter_sector_boundaries();

	/* Cellular Automata cave smoothing pass */
	smooth_caverns();

	/* Hack -- Scramble the room order */
	for (i = 0; i < dun->cent_n; i++)
	{
		int pick1 = rand_int(dun->cent_n);
		int pick2 = rand_int(dun->cent_n);
		y1 = dun->cent[pick1].y;
		x1 = dun->cent[pick1].x;
		dun->cent[pick1].y = dun->cent[pick2].y;
		dun->cent[pick1].x = dun->cent[pick2].x;
		dun->cent[pick2].y = y1;
		dun->cent[pick2].x = x1;
	}

	/* Start with no tunnel doors */
	dun->door_n = 0;

	/* Hack -- connect the first room to the last room */
	y = dun->cent[dun->cent_n - 1].y;
	x = dun->cent[dun->cent_n - 1].x;

	/* Connect all the rooms together */
	for (i = 0; i < dun->cent_n; i++)
	{
		/* Connect the room to the previous room */
        if (rand_int(100) < 30) /* 30% chance for winding tunnel */
		    build_tunnel_winding(dun->cent[i].y, dun->cent[i].x, y, x);
        else
            build_tunnel(dun->cent[i].y, dun->cent[i].x, y, x);

		/* Remember the "previous" room */
		y = dun->cent[i].y;
		x = dun->cent[i].x;
	}

    /* Interconnectivity: Connect some random rooms */
    for (i = 0; i < dun->cent_n; i++)
    {
        if (rand_int(100) < 40) /* 40% chance */
        {
            int target = rand_int(dun->cent_n);
            if (target != i)
            {
                build_tunnel_winding(dun->cent[i].y, dun->cent[i].x, dun->cent[target].y, dun->cent[target].x);
            }
        }
    }

	/* Place intersection doors */
	if (level_bg == FEAT_WALL_EXTRA) {
	  for (i = 0; i < dun->door_n; i++) {
	    /* Extract junction location */
	    y = dun->door[i].y;
	    x = dun->door[i].x;

	    /* Try placing doors */
	    try_door(y, x - 1);
	    try_door(y, x + 1);
	    try_door(y - 1, x);
	    try_door(y + 1, x);
	  }
	}





	/* Hack -- Add some magma streamers */

	if (level_bg == FEAT_WALL_EXTRA)
	{
		u32b level_area = (u32b)DUNGEON_HGT * DUNGEON_WID;
		u32b standard_area = 64 * 64;
		int scale = (level_area + standard_area - 1) / standard_area;

		for (i = 0; i < DUN_STR_MAG * scale; i++)
		{
			build_streamer(FEAT_MAGMA, DUN_STR_MC, 32 + randint(32));
		}

		/* Hack -- Add some quartz streamers */
		for (i = 0; i < DUN_STR_QUA * scale; i++)
		{
			build_streamer(FEAT_QUARTZ, DUN_STR_QC, 32 + randint(32));
		}
	}
	/* Add streamers of trees, water, or lava -KMW- */
	if ((p_ptr->depth <= 2) && (randint(20) > 15))
		for (i = 0; i < randint(DUN_STR_QUA); i++)
			build_streamer2(FEAT_TREES, 1);
	/* Biome-themed streamers (Option 3): the level's dominant biome
	 * ("mood") decides which streams appear.  Stone keeps the classic
	 * depth-gated mix; lava/ice/swamp/fungal levels lean into their own
	 * terrain.  Each entry is an independent streamer roll. */
	{
		const biome_gen_data *mood_bi = &biome_table[level_biome_mood()];
		const biome_stream_table *st = &mood_bi->streamer;
		int e, pass;

		for (e = 0; e < st->count; e++)
		{
			const biome_stream_entry *entry = &st->entry[e];

			/* Depth gate */
			if (p_ptr->depth < entry->min_depth) continue;
			if (p_ptr->depth > entry->max_depth) continue;

			for (pass = 0; pass < entry->passes; pass++)
			{
				if (rand_int(100) < entry->chance)
					build_streamer2(entry->feat, entry->killwall);
			}
		}
	}

	/* Place 1 down stairs per sector (approx 420 total) */
	alloc_stairs(FEAT_MORE, 420, 0, (level_bg == FEAT_FOG || level_bg == FEAT_CHAOS_FOG));

	/* Place 1 up stairs per sector (approx 420 total) */
	alloc_stairs(FEAT_LESS, 420, 0, (level_bg == FEAT_FOG || level_bg == FEAT_CHAOS_FOG));

	/* Place exactly 10 FEAT_SHAFTs for regular dungeon levels */
	if (p_ptr->depth > 0 && p_ptr->inside_special != SPECIAL_WILD)
	{
		int i, j;
		for (i = 0; i < 10; i++)
		{
			for (j = 0; j < 3000; j++)
			{
				int y = rand_int(DUNGEON_HGT);
				int x = rand_int(DUNGEON_WID);
				if (!cave_safe_bold(y, x)) continue;
				cave_feat[y][x] = FEAT_SHAFT;
				cave_info[y][x] |= CAVE_GLOW;
				break;
			}
		}
	}

	/* Find level start (up stairs) to seed loot generation logic */
	{
		int sy, sx;
		bool found_start = FALSE;
		/* Scan for up stairs (FEAT_LESS) usually */
		int start_feat = (!p_ptr->depth) ? FEAT_MORE : FEAT_LESS;
		if (!p_ptr->depth && p_ptr->inside_special == SPECIAL_WILD) start_feat = FEAT_SHAFT;

		for (sy = 0; sy < DUNGEON_HGT; sy++) {
			for (sx = 0; sx < DUNGEON_WID; sx++) {
				if (cave_feat[sy][sx] == start_feat) {
					set_generation_origin(sy, sx);
					found_start = TRUE;
					break;
				}
			}
			if (found_start) break;
		}
		if (!found_start) {
			/* Fallback to center */
			set_generation_origin(DUNGEON_HGT / 2, DUNGEON_WID / 2);
		}
	}

	/* Determine the character location */
	new_player_spot();

	/* Monsters and objects change even in persistent dungeons. */
	if (seed_dungeon)
	{
		Rand_quick = FALSE;
	}

	/* Depth-based difficulty scaling */
	k = (p_ptr->depth / 3);
	if (k > 10)
		k = 10;
	if (k < 2)
		k = 2;


	/* Pick a base number of monsters.
	 * Each alloc_monster may spawn extra monsters via groups/pits/hordes,
	 * so we keep the base count modest and rely on the overflow guard. */
	i = (MIN_M_ALLOC_LEVEL + randint(8)) * 32;

	if (!dun->crowded) i += 480;

	i = i + k;

	/* Option-based density scaling */
	if (op_ptr->opt[OPT_monster_few])
	{
		i = i / 2;
		if (i < 1) i = 1;
	}
	else if (op_ptr->opt[OPT_monster_lots])
	{
		i = i * 2;
	}

	/* Place biome-affiliated residents in each non-stone sector (Option 4).
	 * The main pass below stays unfiltered so levels keep their variety;
	 * this injects a few themed monsters per biome sector. */
	place_biome_residents();

	/* Put some monsters in the dungeon */
	for (; i > 0; i--)
	{
		/* Stop early if the monster list is nearly full — leave room
		 * for groups/pits/hordes spawned by the current iteration. */
		if (m_max >= MAX_M_IDX - 100)
			break;

		/* Hack -- flooded levels get fishy inhabitants (aquatic only). */
		if (level_bg == FEAT_SHAL_WATER)
		{
			alloc_monster(0, MON_ALLOC_SLEEP | MON_ALLOC_AQUATIC);
		}
		else
		{
			alloc_monster(0, MON_ALLOC_SLEEP);
		}
	}

	/* Place some good items */
	for (i = 0; i < 12; i++)
	{
		int y, x;
		int d = 0;
		while (d < 1000)
		{
			d++;
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);
			if (cave_safe_bold(y, x))
			{
				place_object(y, x, TRUE, FALSE);
				break;
			}
		}
	}

	/* Place some small gold piles */
	for (i = 0; i < 400; i++)
	{
		int y, x;
		int d = 0;
		while (d < 1000)
		{
			d++;
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);
			if (cave_safe_bold(y, x))
			{
				place_gold_small(y, x);
				break;
			}
		}
	}

	/* Place some traps in the dungeon */
	{
		/* Scaled Density */
		u32b level_area = (u32b)DUNGEON_HGT * DUNGEON_WID;
		u32b standard_area = 64 * 64;
		int scale = (level_area + standard_area - 1) / standard_area;
		int base_traps, total_traps;

		if (scale < 1) scale = 1;

		/* Original was randint(k), where k approx 2-10. */
		/* New target: 5-10 per 64x64 unit. */
		base_traps = 5 + rand_int(6);
		total_traps = base_traps * scale;

		alloc_object(ALLOC_SET_BOTH, ALLOC_TYP_TRAP, total_traps / 2);
		/* Corridors get extra love */
		alloc_object(ALLOC_SET_CORR, ALLOC_TYP_TRAP, total_traps / 2);

		/* High traffic areas */
		place_traps_near_doors(20);
		place_traps_near_chests(40);
	}

	/* Put some rubble in corridors */
	alloc_object(ALLOC_SET_CORR, ALLOC_TYP_RUBBLE, randint(k) * 2);

	/* Put some objects in rooms */
	alloc_object(ALLOC_SET_ROOM, ALLOC_TYP_OBJECT, randnor(DUN_AMT_ROOM * 2,
			3));

	/* Put some altars */
	alloc_object(ALLOC_SET_ROOM, ALLOC_TYP_ALTAR, randnor(DUN_AMT_ALTAR * 2,
			3));

	/* Put some objects/gold in the dungeon */
	alloc_object(ALLOC_SET_BOTH, ALLOC_TYP_OBJECT, randnor(DUN_AMT_ITEM * 2,
			3));

	/* Populate with new features */
	populate_features();
    populate_cover_features();
	scatter_ambient_detail();

	/* Reflective mirror walls (beams/bolts ricochet off them) */
	place_mirror_walls();

	/* Do not light floors inside rooms. */
	/* Floors outside rooms or walls are lit. */

	if (lit_level)
	{
		for (y = 0; y < DUNGEON_HGT; y++)
		{
			for (x = 0; x < DUNGEON_WID; x++)
			{
				if (!(cave_info[y][x] & CAVE_ROOM) ||
					!(cave_floor_bold(y, x)))
				{
					cave_info[y][x] |= (CAVE_GLOW);
				}
			}
		}
	}

	free(dun_body);
	dun = NULL;
}


/*
 * Compact 100x100 "relief" layouts.
 *
 * These carve a small playable region in the middle of the normal map and
 * leave everything outside it as solid rock, giving the player a short,
 * focused level after a run of full-sized ones.  generate_cave() rolls for
 * one of them via DUN_SMALL_LEVEL.
 */
#define SMALL_LEVEL_SIZE 100

/*
 * Shared start-up for the compact layouts: allocate the dungeon scratch
 * data, point the global `dun` at it, and clear per-tile state that the
 * normal cave_gen() would otherwise leave stale from the previous level.
 */
static dun_data *small_level_begin(void)
{
	int y, x;
	dun_data *dun_body = malloc(sizeof(dun_data));

	if (!dun_body) return NULL;

	dun = dun_body;
	dun->row_rooms = DUNGEON_HGT / BLOCK_HGT;
	dun->col_rooms = DUNGEON_WID / BLOCK_WID;
	dun->crowded = FALSE;
	dun->cent_n = 0;

	/* Every tile on these layouts is flat ground. */
	init_elevation();

	/* Scrub sector/biome maps so a previous level can't bleed through. */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			cave_sector[y][x] = SECTOR_RUINS;
			cave_biome[y][x] = BIOME_STONE;
		}
	}

	return dun_body;
}


/*
 * Shared finish for the compact layouts.  Finds the up staircase, places
 * the player, and sprinkles monsters, items and small gold.
 */
static void small_level_finish(void)
{
	int y, x, i, k;
	bool found_start = FALSE;
	int start_feat = (!p_ptr->depth) ? FEAT_MORE : FEAT_LESS;

	if (!p_ptr->depth && p_ptr->inside_special == SPECIAL_WILD) start_feat = FEAT_SHAFT;

	/* Anchor loot generation at the up staircase. */
	for (y = 0; y < DUNGEON_HGT && !found_start; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			if (cave_feat[y][x] == start_feat)
			{
				set_generation_origin(y, x);
				found_start = TRUE;
				break;
			}
		}
	}
	if (!found_start) set_generation_origin(DUNGEON_HGT / 2, DUNGEON_WID / 2);

	/* Determine the character location */
	new_player_spot();

	/* Place monsters */
	k = (p_ptr->depth / 3);
	if (k > 10) k = 10;
	if (k < 2) k = 2;
	i = (MIN_M_ALLOC_LEVEL + randint(8)) * 4;
	if (!dun->crowded) i += 100;
	for (i = i + k; i > 0; i--)
		alloc_monster(0, MON_ALLOC_SLEEP);

	/* Place some items */
	for (i = 0; i < 6; i++)
	{
		int d = 0;
		while (d < 1000)
		{
			d++;
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);
			if (cave_naked_bold(y, x))
			{
				place_object(y, x, TRUE, FALSE);
				break;
			}
		}
	}

	/* Place some small gold piles */
	for (i = 0; i < 100; i++)
	{
		int d = 0;
		while (d < 200)
		{
			d++;
			y = rand_int(DUNGEON_HGT);
			x = rand_int(DUNGEON_WID);
			if (cave_naked_bold(y, x))
			{
				place_gold_small(y, x);
				break;
			}
		}
	}
}


/*
 * Compact open cavern built with a short cellular-automata pass.
 */
static void cave_gen_open_areas(void)
{
	int y, x, i, j, iters;
	dun_data *dun_body = small_level_begin();
	int gen_y0 = (DUNGEON_HGT - SMALL_LEVEL_SIZE) / 2;
	int gen_x0 = (DUNGEON_WID - SMALL_LEVEL_SIZE) / 2;
	int gen_y1 = gen_y0 + SMALL_LEVEL_SIZE;
	int gen_x1 = gen_x0 + SMALL_LEVEL_SIZE;
	byte *temp_feat;

	if (!dun_body) return;

	/* Initialize with solid rock */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			cave_feat[y][x] = FEAT_WALL_EXTRA;
			cave_info[y][x] |= CAVE_ROOM;
		}
	}

	/* Randomize for cellular automata (45% floor initially) */
	for (y = gen_y0; y < gen_y1; y++)
	{
		for (x = gen_x0; x < gen_x1; x++)
		{
			if (rand_int(100) < 45) cave_feat[y][x] = FEAT_FLOOR;
		}
	}

	/* Run cellular automata smoothing */
	temp_feat = malloc(SMALL_LEVEL_SIZE * SMALL_LEVEL_SIZE);
	if (!temp_feat)
	{
		free(dun_body);
		dun = NULL;
		return;
	}

	for (iters = 0; iters < 2; iters++)
	{
		for (y = gen_y0; y < gen_y1; y++)
		{
			for (x = gen_x0; x < gen_x1; x++)
			{
				int count = 0;
				int idx = (y - gen_y0) * SMALL_LEVEL_SIZE + (x - gen_x0);
				for (i = -1; i <= 1; i++)
				{
					for (j = -1; j <= 1; j++)
					{
						if (i == 0 && j == 0) continue;
						if (cave_feat[y+i][x+j] == FEAT_WALL_EXTRA ||
						    cave_feat[y+i][x+j] == FEAT_PERM_SOLID)
						{
							count++;
						}
					}
				}

				if (count >= 5) temp_feat[idx] = FEAT_WALL_EXTRA;
				else if (count <= 2) temp_feat[idx] = FEAT_FLOOR;
				else temp_feat[idx] = cave_feat[y][x];
			}
		}

		for (y = gen_y0; y < gen_y1; y++)
		{
			for (x = gen_x0; x < gen_x1; x++)
			{
				cave_feat[y][x] = temp_feat[(y - gen_y0) * SMALL_LEVEL_SIZE + (x - gen_x0)];
			}
		}
	}
	free(temp_feat);

	/* Ensure borders are wall */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		cave_feat[y][0] = FEAT_PERM_SOLID;
		cave_feat[y][DUNGEON_WID-1] = FEAT_PERM_SOLID;
	}
	for (x = 0; x < DUNGEON_WID; x++)
	{
		cave_feat[0][x] = FEAT_PERM_SOLID;
		cave_feat[DUNGEON_HGT-1][x] = FEAT_PERM_SOLID;
	}

	/* Place up/down stairs only in the generation region */
	{
		int si;
		for (si = 0; si < 3; si++)
		{
			int tries;
			for (tries = 0; tries < 200; tries++)
			{
				y = rand_range(gen_y0+1, gen_y1-1);
				x = rand_range(gen_x0+1, gen_x1-1);
				if (cave_naked_bold(y, x))
				{
					cave_feat[y][x] = FEAT_LESS;
					cave_info[y][x] |= CAVE_GLOW;
					break;
				}
			}
		}
		for (si = 0; si < 3; si++)
		{
			int tries;
			for (tries = 0; tries < 200; tries++)
			{
				y = rand_range(gen_y0+1, gen_y1-1);
				x = rand_range(gen_x0+1, gen_x1-1);
				if (cave_naked_bold(y, x))
				{
					cave_feat[y][x] = FEAT_MORE;
					cave_info[y][x] |= CAVE_GLOW;
					break;
				}
			}
		}
	}

	/* Place some boulders for cover in the generation region */
	for (i = 0; i < 100; i++)
	{
		y = rand_range(gen_y0+1, gen_y1-1);
		x = rand_range(gen_x0+1, gen_x1-1);
		if (cave_floor_bold(y, x)) cave_feat[y][x] = FEAT_BOULDER;
	}

	/* Rating used by auto-scum acceptance */
	rating = rand_range(15, 30);

	small_level_finish();

	free(dun_body);
	dun = NULL;
}


/*
 * Compact twisting maze carved by drunken walks.
 */
static void cave_gen_maze(void)
{
	int y, x;
	dun_data *dun_body = small_level_begin();
	int gen_y0 = (DUNGEON_HGT - SMALL_LEVEL_SIZE) / 2;
	int gen_x0 = (DUNGEON_WID - SMALL_LEVEL_SIZE) / 2;
	int gen_y1 = gen_y0 + SMALL_LEVEL_SIZE;
	int gen_x1 = gen_x0 + SMALL_LEVEL_SIZE;
	int paths;

	if (!dun_body) return;

	/* Initialize with solid rock */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			cave_feat[y][x] = FEAT_WALL_EXTRA;
			cave_info[y][x] |= CAVE_ROOM;
		}
	}

	/* Start at center of the region */
	y = (gen_y0 + gen_y1) / 2;
	x = (gen_x0 + gen_x1) / 2;
	cave_feat[y][x] = FEAT_FLOOR;

	/* Drunken walks create the maze-like paths. */
	for (paths = 0; paths < 6000; paths++)
	{
		int d = rand_int(4);
		int dist = rand_range(5, 20);
		int dy = 0, dx = 0;
		int step;

		if (d == 0) dy = -1;
		else if (d == 1) dy = 1;
		else if (d == 2) dx = -1;
		else dx = 1;

		for (step = 0; step < dist; step++)
		{
			if (y + dy > gen_y0 && y + dy < gen_y1 - 1 &&
			    x + dx > gen_x0 && x + dx < gen_x1 - 1)
			{
				/* Check to make sure we don't open too wide */
				int count = 0;
				int ii, jj;
				for (ii = -1; ii <= 1; ii++)
				{
					for (jj = -1; jj <= 1; jj++)
					{
						if (cave_feat[y+dy+ii][x+dx+jj] == FEAT_FLOOR) count++;
					}
				}
				if (count <= 2 || rand_int(10) == 0) /* Allow some intersections */
				{
					y += dy;
					x += dx;
					cave_feat[y][x] = FEAT_FLOOR;
				}
				else break;
			}
			else break;
		}

		/* Occasionally pick a new random floor spot to branch from */
		if (rand_int(3) == 0)
		{
			int tries;
			for (tries = 0; tries < 200; tries++)
			{
				int ty = rand_range(gen_y0+1, gen_y1-1);
				int tx = rand_range(gen_x0+1, gen_x1-1);
				if (cave_feat[ty][tx] == FEAT_FLOOR)
				{
					y = ty;
					x = tx;
					break;
				}
			}
		}
	}

	/* Ensure borders are wall */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		cave_feat[y][0] = FEAT_PERM_SOLID;
		cave_feat[y][DUNGEON_WID-1] = FEAT_PERM_SOLID;
	}
	for (x = 0; x < DUNGEON_WID; x++)
	{
		cave_feat[0][x] = FEAT_PERM_SOLID;
		cave_feat[DUNGEON_HGT-1][x] = FEAT_PERM_SOLID;
	}

	/* Place up/down stairs only in the generation region */
	{
		int si;
		for (si = 0; si < 3; si++)
		{
			int tries;
			for (tries = 0; tries < 200; tries++)
			{
				y = rand_range(gen_y0+1, gen_y1-1);
				x = rand_range(gen_x0+1, gen_x1-1);
				if (cave_naked_bold(y, x))
				{
					cave_feat[y][x] = FEAT_LESS;
					cave_info[y][x] |= CAVE_GLOW;
					break;
				}
			}
		}
		for (si = 0; si < 3; si++)
		{
			int tries;
			for (tries = 0; tries < 200; tries++)
			{
				y = rand_range(gen_y0+1, gen_y1-1);
				x = rand_range(gen_x0+1, gen_x1-1);
				if (cave_naked_bold(y, x))
				{
					cave_feat[y][x] = FEAT_MORE;
					cave_info[y][x] |= CAVE_GLOW;
					break;
				}
			}
		}
	}

	/* Rating used by auto-scum acceptance */
	rating = rand_range(15, 30);

	small_level_finish();

	free(dun_body);
	dun = NULL;
}


/*
 * Compact forest glade with trees, ponds, thickets and paths.
 *
 * The original design used brambles; this build has no FEAT_BRAMBLE, so
 * dense shrub is used for the thickets instead.
 */
static void cave_gen_forest(void)
{
	int y, x, i, j;
	dun_data *dun_body = small_level_begin();
	int gen_y0 = (DUNGEON_HGT - SMALL_LEVEL_SIZE) / 2;
	int gen_x0 = (DUNGEON_WID - SMALL_LEVEL_SIZE) / 2;
	int gen_y1 = gen_y0 + SMALL_LEVEL_SIZE;
	int gen_x1 = gen_x0 + SMALL_LEVEL_SIZE;

	if (!dun_body) return;

	/* Initialize with walls outside region, grass inside */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			if (y >= gen_y0 && y < gen_y1 && x >= gen_x0 && x < gen_x1)
				cave_feat[y][x] = FEAT_GRASS;
			else
				cave_feat[y][x] = FEAT_WALL_EXTRA;
			cave_info[y][x] |= CAVE_ROOM;
		}
	}

	/* Add trees */
	for (y = gen_y0; y < gen_y1; y++)
	{
		for (x = gen_x0; x < gen_x1; x++)
		{
			if (rand_int(100) < 40) cave_feat[y][x] = FEAT_TREES;
		}
	}

	/* Add ponds */
	{
		int num_ponds = rand_range(4, 8);
		for (i = 0; i < num_ponds; i++)
		{
			int py = rand_range(gen_y0 + 15, gen_y1 - 15);
			int px = rand_range(gen_x0 + 15, gen_x1 - 15);
			int r = rand_range(4, 8);
			byte water_type = (rand_int(2) == 0) ? FEAT_SHAL_WATER : FEAT_DEEP_WATER;

			for (y = py - r; y <= py + r; y++)
			{
				for (x = px - r; x <= px + r; x++)
				{
					if (distance(py, px, y, x) <= r && y >= gen_y0 && y < gen_y1 && x >= gen_x0 && x < gen_x1)
					{
						cave_feat[y][x] = water_type;
					}
				}
			}

			/* Clear paths around ponds */
			for (y = py - r - 2; y <= py + r + 2; y++)
			{
				for (x = px - r - 2; x <= px + r + 2; x++)
				{
					int dist = distance(py, px, y, x);
					if (dist > r && dist <= r + 2 && y >= gen_y0 && y < gen_y1 && x >= gen_x0 && x < gen_x1)
					{
						if (rand_int(100) < 50) cave_feat[y][x] = FEAT_GRASS;
					}
				}
			}
		}
	}

	/* Add thickets and swamps */
	for (i = 0; i < 20; i++)
	{
		int py = rand_range(gen_y0 + 10, gen_y1 - 10);
		int px = rand_range(gen_x0 + 10, gen_x1 - 10);
		int r = rand_range(3, 6);
		byte feat_type = (rand_int(2) == 0) ? FEAT_SHRUB : FEAT_SWAMP;

		for (y = py - r; y <= py + r; y++)
		{
			for (x = px - r; x <= px + r; x++)
			{
				if (distance(py, px, y, x) <= r && y >= gen_y0 && y < gen_y1 && x >= gen_x0 && x < gen_x1)
				{
					/* Don't overwrite water */
					if (cave_feat[y][x] != FEAT_SHAL_WATER && cave_feat[y][x] != FEAT_DEEP_WATER)
					{
						cave_feat[y][x] = feat_type;
					}
				}
			}
		}

		/* Clear paths around thickets */
		if (feat_type == FEAT_SHRUB)
		{
			for (y = py - r - 2; y <= py + r + 2; y++)
			{
				for (x = px - r - 2; x <= px + r + 2; x++)
				{
					int dist = distance(py, px, y, x);
					if (dist > r && dist <= r + 2 && y >= gen_y0 && y < gen_y1 && x >= gen_x0 && x < gen_x1)
					{
						if (rand_int(100) < 50) cave_feat[y][x] = FEAT_GRASS;
					}
				}
			}
		}
	}

	/* Cut a few wide paths */
	for (i = 0; i < 15; i++)
	{
		y = rand_range(gen_y0+2, gen_y1-3);
		x = rand_range(gen_x0+2, gen_x1-3);
		{
			int d = rand_int(4);
			int dist = rand_range(20, 50);
			int dy = 0, dx = 0;

			if (d == 0) dy = -1;
			else if (d == 1) dy = 1;
			else if (d == 2) dx = -1;
			else dx = 1;

			for (j = 0; j < dist; j++)
			{
				if (y > gen_y0+2 && y < gen_y1-3 && x > gen_x0+2 && x < gen_x1-3)
				{
					/* Path width */
					cave_feat[y][x] = FEAT_GRASS;
					cave_feat[y+1][x] = FEAT_GRASS;
					cave_feat[y][x+1] = FEAT_GRASS;
					cave_feat[y+1][x+1] = FEAT_GRASS;
					if (dy == 0) x += (rand_int(2) == 0) ? 1 : -1;
					if (dx == 0) y += (rand_int(2) == 0) ? 1 : -1;
					y += dy;
					x += dx;
				}
			}
		}
	}

	/* Ensure borders are wall */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		cave_feat[y][0] = FEAT_PERM_SOLID;
		cave_feat[y][DUNGEON_WID-1] = FEAT_PERM_SOLID;
	}
	for (x = 0; x < DUNGEON_WID; x++)
	{
		cave_feat[0][x] = FEAT_PERM_SOLID;
		cave_feat[DUNGEON_HGT-1][x] = FEAT_PERM_SOLID;
	}

	/* Place up/down stairs only in the generation region */
	{
		int si;
		for (si = 0; si < 3; si++)
		{
			int tries;
			for (tries = 0; tries < 200; tries++)
			{
				y = rand_range(gen_y0+1, gen_y1-1);
				x = rand_range(gen_x0+1, gen_x1-1);
				if (cave_naked_bold(y, x))
				{
					cave_feat[y][x] = FEAT_LESS;
					cave_info[y][x] |= CAVE_GLOW;
					break;
				}
			}
		}
		for (si = 0; si < 3; si++)
		{
			int tries;
			for (tries = 0; tries < 200; tries++)
			{
				y = rand_range(gen_y0+1, gen_y1-1);
				x = rand_range(gen_x0+1, gen_x1-1);
				if (cave_naked_bold(y, x))
				{
					cave_feat[y][x] = FEAT_MORE;
					cave_info[y][x] |= CAVE_GLOW;
					break;
				}
			}
		}
	}

	/* Rating used by auto-scum acceptance */
	rating = rand_range(15, 30);

	small_level_finish();

	free(dun_body);
	dun = NULL;
}


/*
 * Generate a shop.
 *
 * This is an ugly hack.
 */
static void store_gen(void)
{
	bool daytime;
	vault_type *v_ptr;
	int x, y, i, good_y = 0, good_x = 0;

	object_type *o_ptr = NULL;
	store_type *st_ptr = &store[p_ptr->s_idx];

	/* Day time */
	if ((turn % (10L * TOWN_DAWN)) < ((10L * TOWN_DAWN) / 2))
	{
		daytime = TRUE;
		/* Night time */
	}
	else
	{
		daytime = FALSE;
	}

	/* Start with rock */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			cave_feat[y][x] = FEAT_PERM_SOLID;
		}
	}

	v_ptr = &v_info[st_ptr->vault];

	y = (v_ptr->hgt / 2) + 2;
	x = (v_ptr->wid / 2) + 2;

	build_vault(y, x, v_ptr);

	/* Create the sun. */
	lite_up_town(daytime);

	/* Hack -- don't punish thefts. */
	hack_punish_theft = FALSE;

	/* Scatter the store's contents. */
	for (o_ptr = st_ptr->stock; o_ptr != NULL; o_ptr = o_ptr->next_global)
	{

		if (o_ptr->iy && o_ptr->ix)
		{
			floor_carry(o_ptr->iy, o_ptr->ix, o_ptr);

		}
		else
		{

			for (i = 0; i < 2000; i++)
			{
				y = randnor(y, 1);
				x = randnor(x, 1);

				if (in_bounds_fully(y, x) && cave_floor_bold(y, x))
				{

					good_y = y;
					good_x = x;

					if (cave_o_idx[y][x] == NULL || magik(25))
						break;
				}
			}


			if (good_y && good_x)
				floor_carry(good_y, good_x, o_ptr);

		}
	}

	/* Undo the hack. */
	hack_punish_theft = TRUE;

}





/*
 * Town logic flow for generation of arena -KMW-
 */
static void arena_gen(void)
{
	bool daytime;
	vault_type *v_ptr;
	int x, y;

	/* Day time */
	if ((turn % (10L * TOWN_DAWN)) < ((10L * TOWN_DAWN) / 2))
	{
		daytime = TRUE;
		/* Night time */
	}
	else
	{
		daytime = FALSE;
	}

	/* Start with rock */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		for (x = 0; x < DUNGEON_WID; x++)
		{
			cave_feat[y][x] = FEAT_PERM_SOLID;
		}
	}

	v_ptr = &v_info[p_ptr->which_arena_layout];
	build_vault((v_ptr->hgt / 2) + 2, (v_ptr->wid / 2) + 2, v_ptr);

	/* Create the sun. */
	lite_up_town(daytime);
}



/*
 * Town logic flow for generation of new town
 *
 * We start with a fully wiped cave of normal floors.
 *
 * Note that town_gen_hack() plays games with the R.N.G.
 *
 * This function does NOT do anything about the owners of the stores,
 * nor the contents thereof.  It only handles the physical layout.
 *
 * We place the player on the stairs at the same time we make them.
 *
 * Hack -- since the player always leaves the dungeon by the stairs,
 * he is always placed on the stairs, even if he left the dungeon via
 * word of recall or teleport level.
 *
 * Note that the above is completely false.
 */
static void town_gen(void) {

  p_ptr->inside_special = SPECIAL_WILD;

  terrain_gen();

  /* Grant Ghosts WoR */
  if (p_ptr->prace == RACE_GHOST && !p_ptr->prace_info) {
    p_ptr->prace_info = 1;
    p_ptr->max_depth = 0;
    msg_print("You return to your corporeal form.");
  }

  /* Place the Scholar */
  {
      int y, x, i;
      for (i = 0; i < 1000; i++) {
          y = rand_range(20, DUNGEON_HGT - 20);
          x = rand_range(20, DUNGEON_WID - 20);
          if (cave_floor_bold(y, x) && cave_naked_bold(y, x)) {
              place_monster_aux(y, x, R_IDX_SCHOLAR, MON_ALLOC_JUST_ONE);
              break;
          }
      }
  }
}


/*
 * Generate a quest level -KMW-
 */
static void quest_gen(void)
{
	int x, y;
	vault_type *v_ptr;

	/* Paranoia */
	if (p_ptr->which_quest == 0)
		return;

	v_ptr = q_v_ptrs[p_ptr->which_quest - 1];

	/* Start with perm walls, if we want normal generation. */

	if (v_ptr->gen_info != 1)
	{
		for (y = 0; y < DUNGEON_HGT; y++)
		{
			for (x = 0; x < DUNGEON_WID; x++)
			{

				if (v_ptr->gen_info == 2)
				{
					cave_feat[y][x] = FEAT_FOG;
				}
				else
				{
					cave_feat[y][x] = FEAT_PERM_SOLID;
				}
			}
		}

	}
	else if (v_ptr->gen_info == 1)
	{
		p_ptr->wild_x = rand_range(-100, 100);
		p_ptr->wild_y = rand_range(-100, 100);
		terrain_gen();

	}

	/* Find a random place for the vault. */
	if (seed_dungeon)
	{
		Rand_quick = TRUE;
	}

	y =
		rand_range((v_ptr->hgt / 2) + 1,
		DUNGEON_HGT - (v_ptr->hgt / 2) - 1);
	x =
		rand_range((v_ptr->wid / 2) + 1,
		DUNGEON_WID - (v_ptr->wid / 2) - 1);

	if (seed_dungeon)
	{
		Rand_quick = FALSE;
	}

	build_vault(y, x, v_ptr);

	/* Quest is now officially in progress */
	quest_status[p_ptr->which_quest - 1] = QUEST_IN_PROGRESS;
}


/*
 * Place the traveling merchant.
 * If he exists, move him. If not, create him.
 */
void place_dungeon_merchant(int y, int x)
{
	int i;
	int m_idx = 0;

	/* Check if he is already alive */
	for (i = 1; i < m_max; i++)
	{
		monster_type *m_ptr = &m_list[i];
		if (!m_ptr->r_idx) continue;
		if (m_ptr->r_idx == R_IDX_MERCHANT)
		{
			m_idx = i;
			break;
		}
	}

	if (m_idx)
	{
		/* He exists, move him here */
		teleport_away_to(m_idx, y, x);
	}
	else
	{
		/* Create him */
		if (!place_monster_aux(y, x, R_IDX_MERCHANT, MON_ALLOC_JUST_ONE))
		{
			int d, ny, nx;
			for (d = 1; d < 10; d++)
			{
				scatter(&ny, &nx, y, x, d, 0);
				if (place_monster_aux(ny, nx, R_IDX_MERCHANT, MON_ALLOC_JUST_ONE)) break;
			}
		}
	}
}


/*
 * Generate a dream dimension level.
 *
 * Dreams use plasma fractal terrain with high roughness for surreal,
 * organic geometry — floating islands of floor in a sea of fog and
 * broken walls. Deeper dream levels are more chaotic.
 */
static void dream_gen(void)
{
	int y, x;
	int roughness;
	int mid_val;
	bool quick_prev = Rand_quick;
	u32b value_prev = Rand_value;

	/* Dream flavor */
	msg_print("Reality dissolves into a fever-dream...");

	/* Roughness scales with dream depth — more chaos deeper in */
	roughness = 3 + (p_ptr->depth / 10);
	if (roughness > 6) roughness = 6;
	mid_val = 11;

	/* Seed RNG for reproducible-to-save terrain */
	Rand_quick = TRUE;
	Rand_value = rand_int(0x10000000L);

	/* Init all cells to mid-value for plasma */
	for (y = 1; y < DUNGEON_HGT - 1; y++)
	{
		for (x = 1; x < DUNGEON_WID - 1; x++)
		{
			cave_feat[y][x] = mid_val;
		}
	}

	/* Run plasma fractal */
	plasma_recursive(1, 1, DUNGEON_WID - 2, DUNGEON_HGT - 2,
		22 - 1, roughness);

	/* Convert plasma values to features */
	for (y = 1; y < DUNGEON_HGT - 1; y++)
	{
		for (x = 1; x < DUNGEON_WID - 1; x++)
		{
			int v = cave_feat[y][x];

			if (v < 8)
			{
				/* Open dream floor */
				cave_feat[y][x] = FEAT_FLOOR;
			}
			else if (v < 13)
			{
				/* Dream fog — hazy passable terrain */
				cave_feat[y][x] = FEAT_FOG;
			}
			else if (v < 16)
			{
				/* Dream rubble — memory debris */
				cave_feat[y][x] = FEAT_RUBBLE;
			}
			else
			{
				/* Dream walls — hardened thought */
				cave_feat[y][x] = FEAT_WALL_SOLID;
			}

			/* All lit — dreams glow from within */
			cave_info[y][x] |= CAVE_GLOW;
		}
	}

	/* Border walls */
	for (y = 0; y < DUNGEON_HGT; y++)
	{
		cave_feat[y][0] = FEAT_PERM_SOLID;
		cave_feat[y][DUNGEON_WID - 1] = FEAT_PERM_SOLID;
	}
	for (x = 0; x < DUNGEON_WID; x++)
	{
		cave_feat[0][x] = FEAT_PERM_SOLID;
		cave_feat[DUNGEON_HGT - 1][x] = FEAT_PERM_SOLID;
	}

	/* Restore RNG state */
	Rand_quick = quick_prev;
	Rand_value = value_prev;
}


/*
 * Generate a random dungeon level
 *
 * Hack -- regenerate any "overflow" levels
 *
 * Hack -- allow auto-scumming via a gameplay option.
 *
 * Allow quasi-persistent dungeons using a seeded RNG.
 */
static void shuffle_unstable_scrolls(void);
void generate_cave(void)
{
	int num;
	int w, h;
	const char *msg = "Generating level... please wait.";

	/* Clear the screen and alert the player */
	Term_clear();
	Term_get_size(&w, &h);
	Term_putstr((w - strlen(msg)) / 2, h / 2, -1, TERM_WHITE, msg);
	Term_fresh();

	/* The dungeon is not ready */
	character_dungeon = FALSE;
	reset_dread();
    init_cover_system();
	/* Shuffle unstable scrolls */
	shuffle_unstable_scrolls();

	/* Seed the RNG if appropriate */
	if (seed_dungeon)
	{
		Rand_quick = TRUE;
		Rand_value = seed_dungeon + p_ptr->depth;
	}

				/* Generate */
				for (num = 0; num < 5; num++)
				{
					bool okay = TRUE;
		bool load = FALSE;

		cptr why = NULL;


		/* XXX XXX XXX XXX */
		o_max = 1;
		m_max = 1;

		/* Start with a blank cave */
		memset(cave_info, 0, sizeof(cave_info));
		memset(cave_o_idx, 0, sizeof(cave_o_idx));
		memset(cave_m_idx, 0, sizeof(cave_m_idx));
		memset(cave_elev, 0, sizeof(cave_elev));
#ifdef MONSTER_FLOW
		memset(cave_cost, 0, sizeof(cave_cost));
		memset(cave_when, 0, sizeof(cave_when));
#endif /* MONSTER_FLOW */


		/* Hack -- illegal panel */
		p_ptr->wy = DUNGEON_HGT;
		p_ptr->wx = DUNGEON_WID;


		/* Reset the monster generation level */
		monster_level = p_ptr->depth;

		/* Reset the object generation level */
		object_level = p_ptr->depth;

		/* Nothing special here yet */
		good_item_flag = FALSE;

		/* Nothing good here yet */
		rating = 0;
		pet_rating = 0;

		/* Restore an old dungeon. */
		if (p_ptr->load_dungeon)
		{
			if (load_dungeon(p_ptr->load_dungeon - 1))
			{
				mprint(MSG_ERROR, "Could not load temporary dungeon!");
			}
			else
			{
				load = TRUE;
			}

			p_ptr->load_dungeon = 0;

			/* Mega-hack: prevent autoscum. */
			num = 100;
		}

		if (!load)
		{
			/* Build the arena -KMW- */
			if (p_ptr->inside_special == SPECIAL_ARENA ||
			    p_ptr->inside_special == SPECIAL_MAGIC_ARENA)
			{
				arena_gen();
			}

			/* Quest levels -KMW- */
			else if (p_ptr->inside_special == SPECIAL_QUEST)
			{
				quest_gen();
			}

			/* Shop vault. */
			else if (p_ptr->inside_special == SPECIAL_STORE)
			{
				store_gen();
			}

			/* Build the wilderness */
			else if (p_ptr->inside_special == SPECIAL_WILD)
			{
				terrain_gen();
			}

			/* Build the town */
			else if (!p_ptr->depth)
			{
				/* Make a town */
				town_gen();
			}

            /* Build a Dream Level */
            else if (p_ptr->inside_special == SPECIAL_DREAM)
            {
                dream_gen();
            }

			/* Build a real level */
			else
			{
				/* Occasionally roll one of the compact 100x100 levels. */
				if (rand_int(100) < DUN_SMALL_LEVEL)
				{
					switch (rand_int(3))
					{
						case 0:  cave_gen_open_areas(); break;
						case 1:  cave_gen_maze(); break;
						default: cave_gen_forest(); break;
					}
				}
				else
				{
					cave_gen();
				}
			}
		}

		/* Extract the feeling */
		if (rating > 100)
			feeling = 2;
		else if (rating > 80)
			feeling = 3;
		else if (rating > 60)
			feeling = 4;
		else if (rating > 40)
			feeling = 5;
		else if (rating > 30)
			feeling = 6;
		else if (rating > 20)
			feeling = 7;
		else if (rating > 10)
			feeling = 8;
		else if (rating > 0)
			feeling = 9;
		else
			feeling = 10;

		/* Normalize the pet rating. */
		if (pet_rating > 10)
			pet_rating = 10;

		/* Hack -- Have a special feeling sometimes */
		if (good_item_flag && !p_ptr->preserve)
			feeling = 1;

		/* It takes 1000 game turns for "feelings" to recharge */
		if ((turn - old_turn) < 1000)
			feeling = 0;

		/* Hack -- no feeling in the town */
		if (!p_ptr->depth)
			feeling = 0;


		/* Prevent object over-flow */
		if (o_max >= MAX_O_IDX)
		{
			/* Message */
			why = "too many objects";

			/* Message */
			okay = FALSE;
		}

		/* Prevent monster over-flow.  The allocator (m_pop) already refuses to
		 * grow past MAX_M_IDX, so reaching the cap simply means the level is
		 * full.  Do NOT restart the level here: with the high monster quotas
		 * the buffer is routinely filled, and the restart used to wipe the
		 * level every attempt, leaving it completely empty after 5 tries. */
		if (m_max >= MAX_M_IDX)
		{
			m_max = MAX_M_IDX;
		}

		/* Mega-Hack -- "auto-scum" */
		if (auto_scum && (num < 100) && !p_ptr->inside_special)
		{
			/* Require "goodness" */
			if ((feeling > 9) || ((p_ptr->depth >= 5) && (feeling > 8)) ||
				((p_ptr->depth >= 10) && (feeling > 7)) ||
				((p_ptr->depth >= 20) && (feeling > 6)) ||
				((p_ptr->depth >= 40) && (feeling > 5)))
			{
				/* Give message to cheaters */
				if (cheat_room || cheat_hear || cheat_peek || cheat_xtra)
				{
					/* Message */
					why = "boring level";
				}

				/* Try again */
				okay = FALSE;
			}
		}

		/* Accept */
		if (okay)
		{
			/* Morgoth-style hard-spawn for the Merchant */
			if (!p_ptr->inside_special && p_ptr->depth >= 6 && p_ptr->depth < 100)
			{
				int ty, tx;
				int i;

				/* Try to place him on a nice clean floor grid */
				for (i = 0; i < 1000; i++)
				{
					ty = rand_int(DUNGEON_HGT);
					tx = rand_int(DUNGEON_WID);

					if (cave_naked_bold(ty, tx))
					{
						place_dungeon_merchant(ty, tx);
						break;
					}
				}
			}

			/* Handle Ancients following between levels */
			if (ancient_of_days_is_chasing)
			{
				int i, x, y, d;
				int spawned = 0;
				/* Try to spawn near player */
				for (i = 0; i < 100; i++)
				{
					d = 3;
					scatter(&y, &x, p_ptr->py, p_ptr->px, d, 0);
					if (cave_floor_bold(y, x))
					{
						/* Find RF7_ANCIENT race index. We added it as 692. */
						/* But let's scan for it to be safe or use defined index if possible */
						/* Since we can't easily scan by flag here efficiently without iterating all r_info */
						/* We'll iterate. */
						int r_idx = 0;
						int k;
						for (k = 1; k < MAX_R_IDX; k++)
						{
							if (r_info[k].flags7 & RF7_ANCIENT)
							{
								r_idx = k;
								break;
							}
						}

						if (r_idx > 0)
						{
							if (place_monster_aux(y, x, r_idx, MON_ALLOC_JUST_ONE))
							{
								/* Enrage it immediately */
								if (cave_m_idx[y][x] > 0)
								{
									m_list[cave_m_idx[y][x]].mflag |= MFLAG_ANCIENT_ENRAGED;
									spawned++;
									/* We only spawn one for now to represent "following" */
									break;
								}
							}
						}
					}
				}
				if (spawned) ancient_of_days_is_chasing = FALSE;
			}
			break;
		}


		/* Message */
		if (why)
			msg_format("Generation restarted (%s)", why);

		/* Wipe the objects */
		wipe_o_list();

		/* Wipe the monsters */
		wipe_m_list();

	}

	/* The dungeon is ready */
	character_dungeon = TRUE;


	/* Build the floor-tile cache for fast random placement */
	rebuild_floor_cache();

	/* Set per-level activity flags (scan the freshly generated map so that
	 * streamers/vaults placed via direct cave_feat[] writes are counted) */
	level_has_oil = FALSE;
	level_has_boulders = FALSE;
	level_has_pools = FALSE;
	level_has_hazards = FALSE;
	{
		int yy, xx;
		for (yy = 0; yy < DUNGEON_HGT; yy++) {
			for (xx = 0; xx < DUNGEON_WID; xx++) {
				int f = cave_feat[yy][xx];
				if (feat_is_burning_oil(f))
					level_has_oil = TRUE;
				if (feat_is_pool_with_timer(f))
					level_has_pools = TRUE;
				if (feat_is_elemental_hazard(f))
					level_has_hazards = TRUE;
			}
		}
	}

	/* Remember when this level was "created" */
	old_turn = turn;

	/* OK to summon more monsters. */
	p_ptr->number_pets = 0;

	/* Handle ``all-seeing'' flag */
	if (p_ptr->allseeing)
	{
		msg_print("You sense the living rock beneath your feet.");
		wiz_lite();
	}

	/* Handle criminal players. */
	if (!p_ptr->depth && p_ptr->sc < 1 && p_ptr->s_idx != 7 &&
		p_ptr->inside_special != SPECIAL_ARENA &&
		p_ptr->inside_special != SPECIAL_MAGIC_ARENA)
	{
		mprint(MSG_WARNING,
			"It seems your criminal tendencies aren't " "welcome here.");
		activate_generators();
	}


	if (p_ptr->prace == RACE_MUNCHKIN)
	{
		acquirement(p_ptr->py, p_ptr->px, 10, TRUE);
	}

	if (seed_dungeon)
	{
		Rand_quick = FALSE;
	}

	execute_staircase_pursuit();
	execute_recall_ambush();

	/* Reset old_biome so transition messages trigger on the new level */
	p_ptr->old_biome = 255;
	p_ptr->old_sector = 255;
}

/*
 * Shuffle the Unstable Scroll mapping.
 * Each sval (0-14) maps to one of the 15 effects.
 */
static void shuffle_unstable_scrolls(void)
{
	int i;
	for (i = 0; i < 15; i++)
		unstable_scroll_map[i] = i;
	for (i = 0; i < 15; i++)
	{
		int j = rand_int(15);
		byte temp = unstable_scroll_map[i];
		unstable_scroll_map[i] = unstable_scroll_map[j];
		unstable_scroll_map[j] = temp;
	}
}
