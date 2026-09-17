#include "angband.h"

/*
 * Implementation of Sanctums and Puzzles.
 */

/*
 * Determine if a grid is a sanctum wall
 */
bool is_sanctum_wall(int y, int x)
{
    return (cave_feat[y][x] == FEAT_SANCTUM_WALL);
}

/*
 * Initialize the puzzle state for a new level
 */
void reset_puzzle_state(void)
{
    int i;
    for (i = 0; i < 8; i++) {
        p_ptr->puzzle_solution[i] = 0;
        p_ptr->puzzle_attempt[i] = 0;
    }
    p_ptr->puzzle_next = 0;
}

/*
 * Open the Sanctum Door
 */
static void open_sanctum_door(void)
{
    int y, x;
    bool opened = FALSE;

    /* Find the sanctum door(s) and open them */
    /* Since we don't store the door location, scan the level?
       Or just scan near the player since they must be at the puzzle.
       Scanning the whole level is safe enough for 66x198 or similar sizes. */

    for (y = 0; y < DUNGEON_HGT; y++) {
        for (x = 0; x < DUNGEON_WID; x++) {
            if (cave_feat[y][x] == FEAT_SANCTUM_DOOR || cave_feat[y][x] == FEAT_SANCTUM_WALL) {
                /* Only open if it looks like a door (connected to floor on both sides?)
                   For now, just convert all Sanctum Doors to floor.
                   We rely on the generation to place FEAT_SANCTUM_DOOR specifically. */
                if (cave_feat[y][x] == FEAT_SANCTUM_DOOR) {
                    cave_set_feat(y, x, FEAT_FLOOR);
                    note_spot(y, x);
                    lite_spot(y, x);
                    opened = TRUE;
                }
            }
        }
    }

    if (opened) {
        msg_print("The sanctum seal fades away!");
    }
}

/*
 * Handle Rune Interaction (Echo Lock)
 */
void interaction_rune(int y, int x)
{
    int rune_id = cave_feat[y][x] - FEAT_RUNE_A;
    if (rune_id < 0 || rune_id > 4) return;

    /*
     * If the resonance cascade is set up (puzzle_timer tracks it),
     * dispatch to the cascade handler instead.
     * puzzle_solution[7] acts as puzzle type marker: 1 = cascade.
     */
    if (p_ptr->puzzle_timer > 0 ||
        p_ptr->puzzle_solution[7] == 1) {
        interaction_cascade_rune(y, x);
        return;
    }

    /* Standard echo-lock logic */
    if (rune_id == p_ptr->puzzle_solution[p_ptr->puzzle_next]) {
        msg_print("The rune glows brightly.");
        p_ptr->puzzle_next++;

        /* Check for completion */
        if (p_ptr->puzzle_solution[p_ptr->puzzle_next] == 255) {
            msg_print("The sequence is complete!");
            open_sanctum_door();
            reset_puzzle_state();
        }
    } else {
        msg_print("The runes flicker and darken. You feel a psychic backlash!");
        take_sanity_hit(damroll(1, 4), "a puzzle trap");
        p_ptr->puzzle_next = 0;
    }
}

/*
 * Build the Echo Lock Puzzle
 */
static void build_echo_lock(int y, int x)
{
    /*
     * Echo Lock:
     * Place 3-5 runes.
     */
    int num_runes = 3 + rand_int(3); /* 3 to 5 */
    int i;
    int runes[5];

    /* Find spots for runes near the center */
    for (i = 0; i < num_runes; i++) {
        int ry, rx;
        int d = 0;
        while (d < 100) {
            ry = rand_spread(y, 3);
            rx = rand_spread(x, 3);
            if (in_bounds(ry, rx) && cave_clean_bold(ry, rx)) {
                cave_feat[ry][rx] = FEAT_RUNE_A + i;
                runes[i] = i; /* Rune index 0-4 */
                break;
            }
            d++;
        }
    }

    /* Shuffle solution */
    for (i = 0; i < num_runes; i++) {
        int j = rand_int(num_runes);
        int temp = runes[i];
        runes[i] = runes[j];
        runes[j] = temp;
    }

    /* Store solution */
    for (i = 0; i < num_runes; i++) {
        p_ptr->puzzle_solution[i] = runes[i];
    }
    p_ptr->puzzle_solution[num_runes] = 255; /* Terminator */
    p_ptr->puzzle_next = 0;
    p_ptr->puzzle_solution[7] = 0; /* type: echo lock */
}

/*
 * Build Flow Conduit
 */
static void build_flow_conduit(int y, int x)
{
    /*
     * Simple version: 2 levers. Both must be pulled to open.
     * We use puzzle_solution to track state.
     * [0] = Left Lever State (0/1)
     * [1] = Right Lever State (0/1)
     * Target: Both 1.
     */

    /* Place Levers */
    int i;
    for (i = 0; i < 2; i++) {
        int ly, lx;
        int d = 0;
        while (d < 100) {
            ly = rand_spread(y, 3);
            lx = rand_spread(x, 3);
            if (in_bounds(ly, lx) && cave_clean_bold(ly, lx)) {
                cave_feat[ly][lx] = (i == 0) ? FEAT_LEVER_LEFT : FEAT_LEVER_RIGHT;
                break;
            }
            d++;
        }
    }

    /* Place Acid Flow (Visual only for now, or hazardous) */
    /* Block the path to the door */
    cave_feat[y][x-1] = FEAT_FLOW_ACID;
    cave_feat[y][x+1] = FEAT_FLOW_ACID;
}

/*
 * Handle Lever Interaction
 */
void interaction_lever(int y, int x)
{
    /* Toggle lever state */
    if (cave_feat[y][x] == FEAT_LEVER_LEFT) {
        p_ptr->puzzle_attempt[0] = !p_ptr->puzzle_attempt[0];
        msg_print("You pull the lever.");
    } else if (cave_feat[y][x] == FEAT_LEVER_RIGHT) {
        p_ptr->puzzle_attempt[1] = !p_ptr->puzzle_attempt[1];
        msg_print("You pull the lever.");
    }

    /* Check solution (Both on) */
    if (p_ptr->puzzle_attempt[0] && p_ptr->puzzle_attempt[1]) {
        msg_print("The acid drains away!");
        open_sanctum_door();

        /* Remove Acid */
        /* Scan nearby */
        int dy, dx;
        for (dy = -5; dy <= 5; dy++) {
            for (dx = -5; dx <= 5; dx++) {
                if (in_bounds(y+dy, x+dx) && cave_feat[y+dy][x+dx] == FEAT_FLOW_ACID) {
                    cave_set_feat(y+dy, x+dx, FEAT_FLOOR);
                }
            }
        }
    }
}


/*
 * Build Mirror Alignment
 */
static void build_mirror_alignment(int y, int x)
{
    /* Place Emitter and Crystal */
    cave_feat[y-2][x] = FEAT_EMITTER;
    cave_feat[y+2][x] = FEAT_CRYSTAL;

    /* Place a Plate that "rotates" mirrors (or just checks alignment) */
    cave_feat[y][x] = FEAT_MIRROR_PLATE;
}

/*
 * Raycast for Mirror Puzzle
 */
static bool check_mirror_beam(int y, int x) {
    int dy = 1; /* Beam starts moving South from Emitter at y-2 */
    int dx = 0;
    int cur_y = y - 1; /* Start one step south of Emitter */
    int cur_x = x;
    int dist = 0;

    while (dist < 20) {
        if (!in_bounds(cur_y, cur_x)) return FALSE;

        int feat = cave_feat[cur_y][cur_x];

        /* Hit Crystal? */
        if (feat == FEAT_CRYSTAL) return TRUE;

        /* Hit Mirror? */
        if (feat == FEAT_MIRROR_PLATE) {
            /* Basic logic: Plate acts as a mirror here for simplicity */
            /* Or maybe we just say the plate activates the beam */
            return TRUE; /* Simplified: Plate activates beam, if clear line to crystal */
        }

        /* Hit Wall? */
        if (!cave_floor_bold(cur_y, cur_x) && feat != FEAT_SANCTUM_WALL) {
             /* Stop */
             return FALSE;
        }

        cur_y += dy;
        cur_x += dx;
        dist++;
    }
    return FALSE;
}

void interaction_plate(int y, int x)
{
    msg_print("You step on the pressure plate. A beam of light shoots forth!");

    /* Check if beam hits crystal */
    /* Emitter is at y-2, Crystal at y+2. */
    /* Beam path: y-1, y, y+1. */
    /* Player is at y,x. */

    if (check_mirror_beam(y, x)) {
        msg_print("The crystal hums with power!");
        open_sanctum_door();
    } else {
        msg_print("The beam fizzles out.");
    }
}


/*
 * ==========================================================================
 * Puzzle #4: Pressure Grid
 * ==========================================================================
 * A 3x3 grid of pressure plates. Each step toggles a plate on/off.
 * The player must press all 9 plates down to unlock the door.
 * Stepping on an already-pressed plate resets the puzzle with a zap.
 *
 * Uses puzzle_attempt[] bits: bit i (0-8) = plate i is pressed.
 * puzzle_attempt[0] holds bits 0-7, puzzle_attempt[1] bit 8.
 */

static int pressure_origin_y = 0;
static int pressure_origin_x = 0;

static int plate_to_bit(int i) { return (1 << (i % 8)); }
static int plate_is_down(int plate)
{
    if (plate < 8)
        return (p_ptr->puzzle_attempt[0] & plate_to_bit(plate)) != 0;
    else
        return (p_ptr->puzzle_attempt[1] & plate_to_bit(plate)) != 0;
}
static void plate_set_down(int plate, int down)
{
    if (plate < 8) {
        if (down)
            p_ptr->puzzle_attempt[0] |= plate_to_bit(plate);
        else
            p_ptr->puzzle_attempt[0] &= ~plate_to_bit(plate);
    } else {
        if (down)
            p_ptr->puzzle_attempt[1] |= plate_to_bit(plate);
        else
            p_ptr->puzzle_attempt[1] &= ~plate_to_bit(plate);
    }
}

static void build_pressure_grid(int y, int x)
{
    int dy, dx, plate = 0;
    int gy = y - 2;
    int gx = x - 2;

    pressure_origin_y = gy;
    pressure_origin_x = gx;

    for (dy = 0; dy < 3; dy++) {
        for (dx = 0; dx < 3; dx++) {
            int py = gy + dy;
            int px = gx + dx;
            if (in_bounds(py, px) && cave_floor_bold(py, px)) {
                cave_feat[py][px] = FEAT_PRESSURE_PLATE;
                plate++;
            }
        }
    }

    /* Initialize all plates as UP */
    p_ptr->puzzle_attempt[0] = 0;
    p_ptr->puzzle_attempt[1] = 0;

    /* Mark number of plates in solution */
    p_ptr->puzzle_solution[0] = plate; /* count of plates */
    p_ptr->puzzle_next = 0;
}

void interaction_pressure_plate(int y, int x)
{
    int plate = (y - pressure_origin_y) * 3 + (x - pressure_origin_x);

    if (plate < 0 || plate > 8) return;

    if (plate_is_down(plate)) {
        /* Already pressed - reset the whole puzzle */
        msg_print("The plates all spring back up with a crackling shock!");
        take_sanity_hit(damroll(2, 3), "a puzzle backlash");
        p_ptr->puzzle_attempt[0] = 0;
        p_ptr->puzzle_attempt[1] = 0;
        return;
    }

    plate_set_down(plate, TRUE);
    msg_print("The plate sinks with a satisfying click.");

    /* Check if all plates are down */
    {
        int total = p_ptr->puzzle_solution[0];
        int pressed = 0;
        int i;
        for (i = 0; i < total; i++) {
            if (plate_is_down(i)) pressed++;
        }
        if (pressed >= total) {
            msg_print("All plates are depressed - the seal shatters!");
            open_sanctum_door();
            reset_puzzle_state();
        }
    }
}


/*
 * ==========================================================================
 * Puzzle #5: Light Reflection
 * ==========================================================================
 * A proper beam-reflection puzzle. An emitter fires South.
 * The player can rotate diagonal mirrors (FEAT_MIRROR_NE, FEAT_MIRROR_NW)
 * by bumping into them. The beam must reach a crystal to unlock.
 * Mirrors redirect the beam: '/' (NE) reflects S->E and N->W, E->S and W->N.
 * '\' (NW) reflects S->W and N->E, W->S and E->N.
 */

static int reflect_origin_y, reflect_origin_x;

static void build_light_reflection(int y, int x)
{
    int i;

    reflect_origin_y = y - 3;
    reflect_origin_x = x;

    /* Emitter at top, crystal at bottom */
    cave_feat[y - 3][x] = FEAT_EMITTER;
    cave_feat[y + 2][x] = FEAT_CRYSTAL;

    /* Place 2-3 mirrors in the path at random */
    for (i = 0; i < 3; i++) {
        int my = y - 1 + rand_int(3);
        int mx = x - 1 + rand_int(3);
        if (in_bounds(my, mx) && cave_floor_bold(my, mx)) {
            cave_feat[my][mx] = (rand_int(2)) ? FEAT_MIRROR_NE : FEAT_MIRROR_NW;
        }
    }

    /* Puzzle solution: 1 = beam reaches crystal */
    p_ptr->puzzle_solution[0] = 0; /* unlocked flag */
    p_ptr->puzzle_next = 0;
}

static int reflect_beam(int y, int x, int dy, int dx)
{
    int cur_y = y;
    int cur_x = x;
    int cur_dy = dy;
    int cur_dx = dx;
    int dist;

    for (dist = 0; dist < 30; dist++) {
        cur_y += cur_dy;
        cur_x += cur_dx;

        if (!in_bounds(cur_y, cur_x)) return FALSE;

        {
            int feat = cave_feat[cur_y][cur_x];

            if (feat == FEAT_CRYSTAL) return TRUE;

            if (feat == FEAT_MIRROR_NE) {
                /* '/' - swap direction: S<->E, N<->W */
                if (cur_dy == 1 && cur_dx == 0)      { cur_dy = 0; cur_dx = 1; }  /* S->E */
                else if (cur_dy == -1 && cur_dx == 0) { cur_dy = 0; cur_dx = -1; } /* N->W */
                else if (cur_dy == 0 && cur_dx == 1)  { cur_dy = 1; cur_dx = 0; }  /* E->S */
                else if (cur_dy == 0 && cur_dx == -1) { cur_dy = -1; cur_dx = 0; } /* W->N */
                continue;
            }

            if (feat == FEAT_MIRROR_NW) {
                /* '\' - swap direction: S<->W, N<->E */
                if (cur_dy == 1 && cur_dx == 0)      { cur_dy = 0; cur_dx = -1; } /* S->W */
                else if (cur_dy == -1 && cur_dx == 0) { cur_dy = 0; cur_dx = 1; }  /* N->E */
                else if (cur_dy == 0 && cur_dx == 1)  { cur_dy = -1; cur_dx = 0; } /* E->N */
                else if (cur_dy == 0 && cur_dx == -1) { cur_dy = 1; cur_dx = 0; }  /* W->S */
                continue;
            }

            /* Hit a wall that isn't a mirror or emitter? */
            if (!cave_floor_bold(cur_y, cur_x) &&
                feat != FEAT_SANCTUM_WALL &&
                feat != FEAT_EMITTER) {
                return FALSE;
            }
        }
    }
    return FALSE;
}

void interaction_mirror(int y, int x)
{
    /* Rotate mirror: NE<->NW */
    if (cave_feat[y][x] == FEAT_MIRROR_NE) {
        cave_feat[y][x] = FEAT_MIRROR_NW;
        msg_print("You rotate the mirror.");
    } else if (cave_feat[y][x] == FEAT_MIRROR_NW) {
        cave_feat[y][x] = FEAT_MIRROR_NE;
        msg_print("You rotate the mirror.");
    }

    /* Check if beam reaches crystal now */
    if (reflect_beam(reflect_origin_y, reflect_origin_x, 1, 0)) {
        msg_print("The beam strikes the crystal! The seal shatters!");
        open_sanctum_door();
    } else {
        msg_print("The beam fades before reaching the crystal.");
    }
}


/*
 * ==========================================================================
 * Puzzle #6: Teleport Maze
 * ==========================================================================
 * A 5x5 maze where every tile is a teleport trap paired to another tile.
 * The player must find the correct sequence through the maze to reach
 * the exit crystal. Touching the crystal opens the door.
 */

static int maze_origin_y, maze_origin_x;
static int maze_exit_y, maze_exit_x;

static void build_teleport_maze(int y, int x)
{
    int gy = y - 3;
    int gx = x - 3;
    int i;

    maze_origin_y = gy;
    maze_origin_x = gx;

    /* Setup the exit crystal at center-bottom */
    maze_exit_y = gy + 4;
    maze_exit_x = gx + 2;
    cave_feat[maze_exit_y][maze_exit_x] = FEAT_EMITTER;
    cave_feat[maze_exit_y + 1][maze_exit_x] = FEAT_CRYSTAL;

    /* Place 4-5 gate tiles randomly in the 5x5 area */
    for (i = 0; i < 5; i++) {
        int my = gy + rand_int(5);
        int mx = gx + rand_int(5);
        if (in_bounds(my, mx) && cave_floor_bold(my, mx) &&
            !(my == maze_exit_y && mx == maze_exit_x)) {
            cave_feat[my][mx] = FEAT_MAZE_GATE;
        }
    }

    /* Mark "solved" flag in puzzle state */
    p_ptr->puzzle_solution[0] = 0; /* 0 = not yet found exit */
    p_ptr->puzzle_solution[7] = 4; /* type: teleport maze */
}

/*
 * Teleport to a random cell within the maze
 */
static void maze_teleport(void)
{
    int ty = maze_origin_y + rand_int(5);
    int tx = maze_origin_x + rand_int(5);

    /*
     * 15% chance to land near the exit emitter
     */
    if (rand_int(7) == 0) {
        ty = maze_exit_y - 1 + rand_int(2);
        tx = maze_exit_x - 1 + rand_int(3);
    }

    if (in_bounds(ty, tx) && cave_floor_bold(ty, tx)) {
        msg_print("The maze twists around you...");
        teleport_player_to(ty, tx);
    }
}

void interaction_maze_tile(int y, int x)
{
    /* Step on exit emitter */
    if (y == maze_exit_y && x == maze_exit_x) {
        msg_print("The crystal pulses with energy as you touch it!");
        p_ptr->puzzle_solution[0] = 1;
        msg_print("The seal shatters!");
        open_sanctum_door();
        reset_puzzle_state();
        return;
    }

    /* Gate tile — teleport randomly */
    maze_teleport();
}


/*
 * ==========================================================================
 * Puzzle #7: Resonance Cascade (Timed Sequence)
 * ==========================================================================
 * A timed echo-lock variant. Stepping on the first rune starts a 12-turn
 * countdown. The player must touch 4 runes in correct order before time
 * runs out. Failure = psychic backlash + reset. Success = door opens.
 */

static int cascade_origin_y, cascade_origin_x;
static int cascade_rune_count;

static void build_resonance_cascade(int y, int x)
{
    int num_runes = 4;
    int runes[4];
    int i;

    cascade_origin_y = y;
    cascade_origin_x = x;
    cascade_rune_count = num_runes;

    /* Place 4 runes */
    for (i = 0; i < num_runes; i++) {
        int ry, rx, d = 0;
        while (d < 100) {
            ry = rand_spread(y, 3);
            rx = rand_spread(x, 3);
            if (in_bounds(ry, rx) && cave_clean_bold(ry, rx)) {
                cave_feat[ry][rx] = FEAT_RUNE_A + i;
                runes[i] = i;
                break;
            }
            d++;
        }
    }

    /* Shuffle solution */
    for (i = 0; i < num_runes; i++) {
        int j = rand_int(num_runes);
        int temp = runes[i];
        runes[i] = runes[j];
        runes[j] = temp;
    }

    /* Store solution */
    for (i = 0; i < num_runes; i++) {
        p_ptr->puzzle_solution[i] = runes[i];
    }
    p_ptr->puzzle_solution[num_runes] = 255;
    p_ptr->puzzle_next = 0;

    /* Timer starts when first rune is touched (handled in interaction) */
    p_ptr->puzzle_timer = 0;
    p_ptr->puzzle_solution[7] = 1; /* type marker: cascade */
}

void interaction_cascade_rune(int y, int x)
{
    int rune_id = cave_feat[y][x] - FEAT_RUNE_A;

    if (rune_id < 0 || rune_id > 3) return;

    /* Start timer on first touch */
    if (p_ptr->puzzle_timer == 0 && p_ptr->puzzle_next == 0) {
        p_ptr->puzzle_timer = 12;
        msg_print("The runes begin to resonate! Hurry - the cascade will collapse!");
    }

    /* Check sequence */
    if (rune_id == p_ptr->puzzle_solution[p_ptr->puzzle_next]) {
        msg_print("The rune sings in harmony.");
        p_ptr->puzzle_next++;

        if (p_ptr->puzzle_solution[p_ptr->puzzle_next] == 255) {
            msg_print("The cascade reaches crescendo! The seal shatters!");
            open_sanctum_door();
            p_ptr->puzzle_timer = 0;
            reset_puzzle_state();
        }
    } else {
        msg_print("The runes clash in discord! Psychic feedback wracks you!");
        take_sanity_hit(damroll(3, 5), "a resonance cascade backlash");
        p_ptr->puzzle_timer = 0;
        p_ptr->puzzle_next = 0;
    }
}

/*
 * Called from process_world(). Decrements puzzle timer.
 * If it hits 0 while active, the cascade collapses.
 */
void tick_puzzle_timer(void)
{
    if (p_ptr->puzzle_timer == 0) return;

    p_ptr->puzzle_timer--;

    if (p_ptr->puzzle_timer == 5)
        msg_print("The resonance weakens! Only moments remain!");
    else if (p_ptr->puzzle_timer == 0) {
        msg_print("The cascade collapses in a wave of psychic static!");
        take_sanity_hit(damroll(2, 8), "a collapsed resonance cascade");
        p_ptr->puzzle_next = 0;
    }
}


/*
 * Build the Sanctum Vault
 */
void build_sanctum_vault(int y, int x)
{
    int y1 = y - 6;
    int y2 = y + 6;
    int x1 = x - 10;
    int x2 = x + 10;
    int i, j;

    /* Verify bounds */
    if (!in_bounds(y1, x1) || !in_bounds(y2, x2)) return;

    /* Clear area */
    for (i = y1; i <= y2; i++) {
        for (j = x1; j <= x2; j++) {
            cave_feat[i][j] = FEAT_FLOOR;
            cave_info[i][j] |= (CAVE_ROOM | CAVE_GLOW);
        }
    }

    /* Outer Walls (Sanctum Wall) */
    for (i = y1; i <= y2; i++) {
        cave_feat[i][x1] = FEAT_SANCTUM_WALL;
        cave_feat[i][x2] = FEAT_SANCTUM_WALL;
    }
    for (j = x1; j <= x2; j++) {
        cave_feat[y1][j] = FEAT_SANCTUM_WALL;
        cave_feat[y2][j] = FEAT_SANCTUM_WALL;
    }

    /* Inner Reward Room */
    int ry1 = y - 2;
    int ry2 = y + 2;
    int rx1 = x - 3;
    int rx2 = x + 3;

    for (i = ry1; i <= ry2; i++) {
        cave_feat[i][rx1] = FEAT_WALL_INNER;
        cave_feat[i][rx2] = FEAT_WALL_INNER;
    }
    for (j = rx1; j <= rx2; j++) {
        cave_feat[ry1][j] = FEAT_WALL_INNER;
        cave_feat[ry2][j] = FEAT_WALL_INNER;
    }

    /* Divider wall */
    int div_x = x - 4;
    for (i = y1 + 1; i < y2; i++) {
        cave_feat[i][div_x] = FEAT_SANCTUM_WALL;
    }

    /* Door in divider (The Sealed Arch) */
    cave_feat[y][div_x] = FEAT_SANCTUM_DOOR;

    /* Pick a puzzle type */
    int puzzle_type = rand_int(7);
    int p_center_x = x1 + (div_x - x1)/2;

    reset_puzzle_state();

    if (puzzle_type == 0) {
        build_echo_lock(y, p_center_x);
    } else if (puzzle_type == 1) {
        build_flow_conduit(y, p_center_x);
    } else if (puzzle_type == 2) {
        build_mirror_alignment(y, p_center_x);
    } else if (puzzle_type == 3) {
        build_pressure_grid(y, p_center_x);
    } else if (puzzle_type == 4) {
        build_light_reflection(y, p_center_x);
    } else if (puzzle_type == 5) {
        build_teleport_maze(y, p_center_x);
    } else {
        build_resonance_cascade(y, p_center_x);
    }

    /* Reward */
    /* Select reward type */
    int reward_type = rand_int(5);
    int rx = x + 3;

    switch (reward_type) {
        case 0: /* Chamber of Clarity (Stat Potion) */
            /* Place Potion of Augmentation or similar */
            place_object(y, rx, TRUE, TRUE); /* Simplified */
            break;
        case 1: /* Vault of Scrolls */
            place_object(y, rx, TRUE, TRUE);
            place_object(y, rx + 1, TRUE, TRUE);
            break;
        case 2: /* Armory of Echoes */
            place_object(y, rx, TRUE, TRUE); /* Artifacts have chance */
            break;
        case 3: /* Quiet Market */
            /* Summon a shopkeeper or place store entrance? */
            /* For now, just a pile of gold */
            place_object(y, rx, FALSE, FALSE);
            break;
        case 4: /* Threshold of Whispers */
            cave_feat[y][rx] = FEAT_DREAM_PORTAL;
            break;
    }

    /* Hint NPC/Idol */
    cave_feat[y1+1][x1+1] = FEAT_WHISPERING_IDOL;
}

/*
 * Build Folly Vault
 */
void build_folly_vault(int y, int x)
{
    /* Big room */
    int y1 = y - 10;
    int y2 = y + 10;
    int x1 = x - 20;
    int x2 = x + 20;
    int i, j;

    if (!in_bounds(y1, x1) || !in_bounds(y2, x2)) return;

    for (i = y1; i <= y2; i++) {
        for (j = x1; j <= x2; j++) {
            cave_feat[i][j] = FEAT_FLOOR;
            cave_info[i][j] |= (CAVE_ROOM | CAVE_GLOW);
        }
    }

    /* Walls */
    for (i = y1; i <= y2; i++) {
        cave_feat[i][x1] = FEAT_FOLLY_WALL;
        cave_feat[i][x2] = FEAT_FOLLY_WALL;
    }
    for (j = x1; j <= x2; j++) {
        cave_feat[y1][j] = FEAT_FOLLY_WALL;
        cave_feat[y2][j] = FEAT_FOLLY_WALL;
    }

    /* Monsters */
    for (i = 0; i < 20; i++) {
        place_monster(y + rand_range(-5, 5), x + rand_range(-10, 10), MON_ALLOC_PIT | MON_ALLOC_HORDE);
    }

    /* Traps */
    for (i = 0; i < 10; i++) {
        place_trap(y + rand_range(-8, 8), x + rand_range(-15, 15));
    }

    /* Loot */
    for (i = 0; i < 5; i++) {
        place_object(y + rand_range(-5, 5), x + rand_range(-10, 10), TRUE, TRUE);
    }
}

/*
 * Handle Hints
 */
void interaction_idol(int y, int x)
{
    if (p_ptr->au >= 5000) {
        if (get_check("Offer 5000 gold for a hint? ")) {
            int rune_idx = p_ptr->puzzle_solution[p_ptr->puzzle_next];

            p_ptr->au -= 5000;

            if (rune_idx == 255) {
                msg_print("The idol whispers: 'You have already solved the riddle.'");
            } else {
                char hint[80];
                /* 0-4 are runes A-E */
                sprintf(hint, "The idol whispers: 'Seek the Rune of %c...'", 'A' + rune_idx);
                msg_print(hint);
            }
        }
    } else {
        msg_print("The idol remains silent. You feel poor.");
    }
}
