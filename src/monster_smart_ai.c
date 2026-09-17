/* File: monster_smart_ai.c */

/*
 * Smart Monster AI State Machine
 *
 * Extends RF2_SMART monsters with a persistent state machine:
 *   WANDER -> TRACK -> STALK -> ATTACK -> RETREAT
 *
 * Allocated lazily via m_smart_ai[] parallel array (like m_guard[]).
 * Hook: execute_smart_ai() is called from process_monster() in melee2.c.
 * Returns TRUE if the monster's entire turn was handled.
 */

#include "angband.h"

/*
 * Forward declarations
 */
static void smart_ai_enter_state(int m_idx, byte new_state);
static bool smart_ai_handle_wander(int m_idx);
static bool smart_ai_handle_track(int m_idx);
static bool smart_ai_handle_stalk(int m_idx);
static bool smart_ai_handle_attack(int m_idx);
static bool smart_ai_handle_retreat(int m_idx);


/*
 * Allocate smart AI meta data for a monster.
 * Follows the same pattern as alloc_guard_data().
 */
smart_ai_meta *alloc_smart_ai(int m_idx)
{
    if (m_smart_ai[m_idx] == NULL)
    {
        m_smart_ai[m_idx] = ZNEW(smart_ai_meta);

        /* Defaults: wander, no target */
        m_smart_ai[m_idx]->state = SMART_STATE_WANDER;
        m_smart_ai[m_idx]->target_m_idx = -1;
        m_smart_ai[m_idx]->patience_timer = 0;
        m_smart_ai[m_idx]->hate_target = 0;
        m_smart_ai[m_idx]->hate_timer = 0;
    }
    return m_smart_ai[m_idx];
}


/*
 * Free smart AI meta data.
 */
void free_smart_ai(int m_idx)
{
    if (m_smart_ai[m_idx] != NULL)
    {
        KILL(m_smart_ai[m_idx], smart_ai_meta);
    }
}


/*
 * Determine if a monster qualifies for smart AI.
 * Must be RF2_SMART, not a pet, not stupid, not pacifist.
 */
static bool monster_has_smart_ai(int m_idx)
{
    monster_type *m_ptr = &m_list[m_idx];
    monster_race *r_ptr = &r_info[m_ptr->r_idx];

    if (m_ptr->is_pet) return FALSE;
    if (r_ptr->flags2 & RF2_STUPID) return FALSE;
    if (!(r_ptr->flags2 & RF2_SMART)) return FALSE;
    if (m_ptr->mflag & MFLAG_PACIFIST) return FALSE;

    return TRUE;
}


/* ==========================================================================
 * Noise Grid Functions
 * ========================================================================== */


/*
 * Decay the noise grid each turn.
 * Called at the start of process_monsters() in melee2.c.
 * Each cell decays by ~6 per turn (noise fades over ~4 turns).
 */
void decay_noise(void)
{
    int y, x;
    for (y = 0; y < DUNGEON_HGT; y++)
    {
        for (x = 0; x < DUNGEON_WID; x++)
        {
            if (cave_noise[y][x] > 6)
                cave_noise[y][x] -= 6;
            else
                cave_noise[y][x] = 0;
        }
    }
}


/*
 * Project noise values outward from a point.
 * Called when a loud spell/effect lands at (y, x).
 * Noise radiates outward, decaying with distance and blocked by walls.
 */
void project_noise(int y, int x, int radius, int strength)
{
    int dy, dx;
    int dist;

    if (radius < 1) radius = 1;
    if (strength < 1) strength = 1;

    for (dy = -radius; dy <= radius; dy++)
    {
        for (dx = -radius; dx <= radius; dx++)
        {
            int ny = y + dy;
            int nx = x + dx;

            if (!in_bounds(ny, nx)) continue;

            dist = ABS(dy) + ABS(dx);
            if (dist > radius) continue;

            /* Blocked by walls (thick walls deaden sound) */
            if (!cave_floor_bold(ny, nx))
            {
                /* Allow some sound through (1/3 strength) */
                int value = (strength * 2 / 3) - (dist * strength / radius);
                if (value < 0) value = 0;
                if (value > 255) value = 255;
                if (value > cave_noise[ny][nx])
                    cave_noise[ny][nx] = (byte)value;
                continue;
            }

            /* Open floor: full strength with distance decay */
            {
                int value = strength - (dist * strength / radius);
                if (value < 0) value = 0;
                if (value > 255) value = 255;
                if (value > cave_noise[ny][nx])
                    cave_noise[ny][nx] = (byte)value;
            }
        }
    }
}


/* ==========================================================================
 * Corpse Trail Detection
 * ========================================================================== */


/*
 * Get the freshest (highest) turn_of_death on a given tile.
 * Returns 0 if no corpses present.
 */
static s16b get_tile_freshest_corpse(int y, int x)
{
    object_type *o_ptr = cave_o_idx[y][x];
    s16b best = 0;

    while (o_ptr)
    {
        if (o_ptr->tval == TV_CORPSE && o_ptr->k_idx && o_ptr->turn_of_death > best)
        {
            best = o_ptr->turn_of_death;
        }
        o_ptr = o_ptr->next;
    }
    return best;
}


/*
 * Follow the corpse trail gradient: scan 8 adjacent tiles for corpses
 * fresher than the one under the monster's feet. Move toward the
 * adjacent tile with the highest (most recent) turn_of_death.
 *
 * This naturally chains through corridors — each step moves to the
 * next tile whose corpse has a higher timestamp, creating a flowing
 * trail-following behavior without recursion or pathfinding.
 *
 * Returns TRUE and sets (*ty, *tx) to the adjacent tile to move toward.
 */
static bool check_corpse_trail(monster_type *m_ptr, int *ty, int *tx)
{
    s16b here_turn;
    int dy, dx;
    s16b best_adj_turn = 0;
    int best_y = 0, best_x = 0;

    /* 1. Get the freshest corpse on the monster's own tile */
    here_turn = get_tile_freshest_corpse(m_ptr->fy, m_ptr->fx);

    /* 2. Scan the 8 adjacent tiles */
    for (dy = -1; dy <= 1; dy++)
    {
        for (dx = -1; dx <= 1; dx++)
        {
            int ny = m_ptr->fy + dy;
            int nx = m_ptr->fx + dx;

            if (!in_bounds(ny, nx)) continue;
            if (dy == 0 && dx == 0) continue;

            /* Get the freshest corpse on this adjacent tile */
            {
                s16b adj_turn = get_tile_freshest_corpse(ny, nx);

                /*
                 * Gradient rule: only move to an adjacent tile if its
                 * freshest corpse is STRICTLY FRESHER than the freshest
                 * corpse where we're standing.  If there's no corpse here,
                 * any adjacent corpse qualifies (here_turn == 0).
                 *
                 * This ensures the monster moves up the temporal gradient:
                 * fresher → fresher → freshest.
                 */
                if (adj_turn > here_turn && adj_turn > best_adj_turn)
                {
                    best_adj_turn = adj_turn;
                    best_y = ny;
                    best_x = nx;
                }
            }
        }
    }

    if (best_adj_turn > here_turn)
    {
        *ty = best_y;
        *tx = best_x;
        return TRUE;
    }

    /* No fresher corpse adjacent — trail ends here (for now) */
    return FALSE;
}


/* ==========================================================================
 * Noise Trail Detection
 * ========================================================================== */


/*
 * Scan adjacent tiles for noise values and find the direction of
 * the highest noise. Updates ty/tx toward the loudest tile.
 * Returns TRUE if noise was found and direction was set.
 */
static bool check_noise_trail(monster_type *m_ptr, int *ty, int *tx)
{
    int dy, dx;
    byte best_noise = 0;
    int best_y = 0, best_x = 0;
    bool found = FALSE;

    /* Only react to significant noise */
    if (cave_noise[m_ptr->fy][m_ptr->fx] < 10)
        return FALSE;

    for (dy = -1; dy <= 1; dy++)
    {
        for (dx = -1; dx <= 1; dx++)
        {
            int ny = m_ptr->fy + dy;
            int nx = m_ptr->fx + dx;

            if (!in_bounds(ny, nx)) continue;
            if (dy == 0 && dx == 0) continue;

            if (cave_noise[ny][nx] > best_noise)
            {
                best_noise = cave_noise[ny][nx];
                best_y = ny;
                best_x = nx;
                found = TRUE;
            }
        }
    }

    if (found && best_noise > cave_noise[m_ptr->fy][m_ptr->fx])
    {
        /* Move toward higher noise */
        *ty = p_ptr->py + 16 * (best_y - m_ptr->fy);
        *tx = p_ptr->px + 16 * (best_x - m_ptr->fx);
        return TRUE;
    }

    return FALSE;
}


/* ==========================================================================
 * Infighting
 * ========================================================================== */


/*
 * Called from project_m() in spells1.c when a smart monster is hit
 * by a friendly monster's spell. There's a percentage chance based on
 * the target's intelligence that it will switch aggro to the attacker.
 */
void trigger_infighting(int target_m_idx, int attacker_m_idx)
{
    monster_type *t_ptr = &m_list[target_m_idx];
    monster_race *t_r_ptr = &r_info[t_ptr->r_idx];
    smart_ai_meta *ai;

    /* Both must be smart monsters */
    if (!(t_r_ptr->flags2 & RF2_SMART)) return;
    if (t_r_ptr->flags2 & RF2_STUPID) return;
    if (t_ptr->is_pet) return;

    /* Get or allocate smart AI data */
    ai = alloc_smart_ai(target_m_idx);

    /* Already hates someone else — skip */
    if (ai->hate_timer > 0 && ai->hate_target != attacker_m_idx)
        return;

    /* Chance to start infighting: higher for smarter monsters */
    /* Base 30% + 2% per monster level */
    {
        int chance = 30 + t_r_ptr->level * 2;
        if (chance > 80) chance = 80;

        if (rand_int(100) < chance)
        {
            ai->hate_target = attacker_m_idx;
            ai->hate_timer = SMART_HATE_TIMER;
            ai->state = SMART_STATE_ATTACK;
        }
    }
}


/*
 * Entry point: called from process_monster().
 * Returns TRUE if this monster's turn was fully handled,
 * FALSE if the caller should fall through to normal movement.
 */
bool execute_smart_ai(int m_idx)
{
    monster_type *m_ptr = &m_list[m_idx];
    smart_ai_meta *ai;
    bool turn_handled = FALSE;

    /* Quick disqualifications */
    if (!monster_has_smart_ai(m_idx)) return FALSE;

    /* Allocate lazily */
    ai = alloc_smart_ai(m_idx);

    /* Decrement timers */
    if (ai->patience_timer > 0) ai->patience_timer--;
    if (ai->hate_timer > 0) ai->hate_timer--;
    if (ai->hate_timer == 0) ai->hate_target = 0;

    /* --- Infighting check (friendly fire aggro) --- */
    if (ai->hate_target > 0 && ai->hate_timer > 0)
    {
        monster_type *hate_ptr = &m_list[ai->hate_target];

        /* Check if the hate target still exists and is alive */
        if (hate_ptr->r_idx && hate_ptr->hp > 0)
        {
            /* Override target to the infighting target */
            m_ptr->ty = hate_ptr->fy;
            m_ptr->tx = hate_ptr->fx;
            ai->state = SMART_STATE_ATTACK;
        }
        else
        {
            /* Target died — forget the grudge */
            ai->hate_target = 0;
            ai->hate_timer = 0;
        }
    }

    /* Run the current state handler */
    switch (ai->state)
    {
        case SMART_STATE_WANDER:
            turn_handled = smart_ai_handle_wander(m_idx);
            break;

        case SMART_STATE_TRACK:
            turn_handled = smart_ai_handle_track(m_idx);
            break;

        case SMART_STATE_STALK:
            turn_handled = smart_ai_handle_stalk(m_idx);
            break;

        case SMART_STATE_ATTACK:
            turn_handled = smart_ai_handle_attack(m_idx);
            break;

        case SMART_STATE_RETREAT:
            turn_handled = smart_ai_handle_retreat(m_idx);
            break;

        default:
            /* Unknown state — reset to wander */
            smart_ai_enter_state(m_idx, SMART_STATE_WANDER);
            return FALSE;
    }

    return turn_handled;
}


/*
 * Transition to a new AI state.
 */
static void smart_ai_enter_state(int m_idx, byte new_state)
{
    smart_ai_meta *ai = m_smart_ai[m_idx];
    if (!ai) return;

    ai->state = new_state;

    switch (new_state)
    {
        case SMART_STATE_TRACK:
            ai->patience_timer = SMART_TRACK_TIMEOUT;
            break;
        case SMART_STATE_STALK:
            ai->patience_timer = SMART_STALK_TIMER;
            break;
        case SMART_STATE_RETREAT:
            ai->patience_timer = 8; /* Retreat for 8 turns */
            break;
        default:
            break;
    }
}


/* ==========================================================================
 * State Handlers
 * ========================================================================== */


/*
 * WANDER state — no known target.
 * Checks for player LOS, corpses, sounds.
 * Returns TRUE if the monster's turn was handled.
 */
static bool smart_ai_handle_wander(int m_idx)
{
    monster_type *m_ptr = &m_list[m_idx];
    smart_ai_meta *ai = m_smart_ai[m_idx];

    /* 1. Player in LOS → switch to ATTACK or STALK */
    if (player_has_los_bold(m_ptr->fy, m_ptr->fx))
    {
        m_ptr->ty = p_ptr->py;
        m_ptr->tx = p_ptr->px;
        ai->target_m_idx = 0;

        if (m_ptr->cdis <= 1)
        {
            smart_ai_enter_state(m_idx, SMART_STATE_ATTACK);
        }
        else
        {
            smart_ai_enter_state(m_idx, SMART_STATE_STALK);
        }
        /* Fall through to movement via get_moves below */
    }

    /* 2. Check for corpse trail (freshest corpse nearby) */
    if (ai->state == SMART_STATE_WANDER)
    {
        int corpse_ty = 0, corpse_tx = 0;
        if (check_corpse_trail(m_ptr, &corpse_ty, &corpse_tx))
        {
            m_ptr->ty = corpse_ty;
            m_ptr->tx = corpse_tx;
            smart_ai_enter_state(m_idx, SMART_STATE_TRACK);
        }
    }

    /* 3. Check for noise trail (recent spell/explosion) */
    if (ai->state == SMART_STATE_WANDER)
    {
        int noise_ty = 0, noise_tx = 0;
        if (check_noise_trail(m_ptr, &noise_ty, &noise_tx))
        {
            m_ptr->ty = noise_ty;
            m_ptr->tx = noise_tx;
            smart_ai_enter_state(m_idx, SMART_STATE_TRACK);
        }
    }

    /* 4. No target — just wander (use normal movement) */
    /* Return FALSE so process_monster() handles the movement */
    return FALSE;
}


/*
 * TRACK state — following a trail.
 * Target coordinates are in m_ptr->ty/tx.
 * If we gain LOS, escalate to STALK or ATTACK.
 */
static bool smart_ai_handle_track(int m_idx)
{
    monster_type *m_ptr = &m_list[m_idx];
    smart_ai_meta *ai = m_smart_ai[m_idx];

    /* 1. Player in LOS → upgrade state */
    if (player_has_los_bold(m_ptr->fy, m_ptr->fx))
    {
        m_ptr->ty = p_ptr->py;
        m_ptr->tx = p_ptr->px;
        ai->target_m_idx = 0;

        if (m_ptr->cdis <= 1)
        {
            smart_ai_enter_state(m_idx, SMART_STATE_ATTACK);
        }
        else
        {
            smart_ai_enter_state(m_idx, SMART_STATE_STALK);
        }
    }

    /* 2. Follow noise toward the source (hill-climbing) */
    {
        int noise_ty = 0, noise_tx = 0;
        if (check_noise_trail(m_ptr, &noise_ty, &noise_tx))
        {
            m_ptr->ty = noise_ty;
            m_ptr->tx = noise_tx;
        }
    }

    /* 3. Check for fresh corpse trail while tracking */
    {
        int corpse_ty = 0, corpse_tx = 0;
        if (check_corpse_trail(m_ptr, &corpse_ty, &corpse_tx))
        {
            m_ptr->ty = corpse_ty;
            m_ptr->tx = corpse_tx;
        }
    }

    /* 4. Patience expired? Give up and go back to wandering */
    if (ai->patience_timer <= 0 &&
        !player_has_los_bold(m_ptr->fy, m_ptr->fx))
    {
        smart_ai_enter_state(m_idx, SMART_STATE_WANDER);
    }

    /* Return FALSE — let process_monster() handle movement via get_moves(). */
    return FALSE;
}


/*
 * STALK state — we know where the target is.
 * Move strategically: flank, gain elevation, circle around.
 * When patience_timer expires → ATTACK.
 */
static bool smart_ai_handle_stalk(int m_idx)
{
    monster_type *m_ptr = &m_list[m_idx];
    smart_ai_meta *ai = m_smart_ai[m_idx];

    /* 1. Target lost → TRACK */
    if (!player_has_los_bold(m_ptr->fy, m_ptr->fx))
    {
        /* Target vanished — last known position is still in ty/tx */
        smart_ai_enter_state(m_idx, SMART_STATE_TRACK);
        return FALSE;
    }

    /* 2. Adjacent to target → ATTACK immediately */
    if (m_ptr->cdis <= 1)
    {
        smart_ai_enter_state(m_idx, SMART_STATE_ATTACK);
        return FALSE;
    }

    /* 3. Patience timer expired → ATTACK */
    if (ai->patience_timer <= 0)
    {
        smart_ai_enter_state(m_idx, SMART_STATE_ATTACK);
        return FALSE;
    }

    /* 4. Stalking: Use tactical movement (flanking, elevation) */

    /* Try to gain elevation if at disadvantage */
    {
        int self_elev = get_elevation(m_ptr->fy, m_ptr->fx);
        int target_elev = get_elevation(p_ptr->py, p_ptr->px);

        if (self_elev < target_elev)
        {
            int best_y = m_ptr->fy;
            int best_x = m_ptr->fx;
            int best_elev = self_elev;
            int dy, dx;

            for (dy = -1; dy <= 1; dy++)
            {
                for (dx = -1; dx <= 1; dx++)
                {
                    int ny = m_ptr->fy + dy;
                    int nx = m_ptr->fx + dx;
                    if (in_bounds(ny, nx) && (dy != 0 || dx != 0))
                    {
                        int elev = get_elevation(ny, nx);
                        if (elev > best_elev && cave_floor_bold(ny, nx))
                        {
                            best_elev = elev;
                            best_y = ny;
                            best_x = nx;
                        }
                    }
                }
            }

            if (best_elev > self_elev)
            {
                /* Move toward higher ground (override target) */
                m_ptr->ty = best_y;
                m_ptr->tx = best_x;
                return FALSE; /* Let process_monster handle movement */
            }
        }
    }

    /* Default: keep target as player, move via normal pathfinding */
    m_ptr->ty = p_ptr->py;
    m_ptr->tx = p_ptr->px;
    return FALSE;
}


/*
 * ATTACK state — direct engagement.
 * The monster uses spells and melee.
 * process_monster() already handles spells and melee, so we just
 * ensure the target is set and decide when to retreat.
 */
static bool smart_ai_handle_attack(int m_idx)
{
    monster_type *m_ptr = &m_list[m_idx];
    smart_ai_meta *ai = m_smart_ai[m_idx];
    monster_race *r_ptr = &r_info[m_ptr->r_idx];

    /* 1. Target lost → TRACK */
    if (!player_has_los_bold(m_ptr->fy, m_ptr->fx))
    {
        smart_ai_enter_state(m_idx, SMART_STATE_TRACK);
        return FALSE;
    }

    /* 2. Low HP → RETREAT (only if not adjacent) */
    if (m_ptr->hp < (m_ptr->maxhp * SMART_RETREAT_HP) / 100 &&
        m_ptr->cdis > 1 &&
        !m_ptr->monfear)
    {
        /* Check if we have any remaining ranged options */
        bool has_ranged = FALSE;
        u32b f4 = r_ptr->flags4 & ~m_ptr->failed_f4;
        u32b f5 = r_ptr->flags5 & ~m_ptr->failed_f5;
        u32b f6 = r_ptr->flags6 & ~m_ptr->failed_f6;

        if (f4 || f5 || f6) has_ranged = TRUE;

        if (!has_ranged)
        {
            /* No spells left and low HP — retreat */
            smart_ai_enter_state(m_idx, SMART_STATE_RETREAT);
            return FALSE;
        }
    }

    /* 3. Ensure target is set for spell/melee handling */
    m_ptr->ty = p_ptr->py;
    m_ptr->tx = p_ptr->px;
    ai->target_m_idx = 0;

    /* Return FALSE — let process_monster() handle spell casting
     * (make_attack_spell) and movement (get_moves). We just set state. */
    return FALSE;
}


/*
 * RETREAT state — fleeing to regroup.
 * Move away from the target until safe distance, then transition.
 */
static bool smart_ai_handle_retreat(int m_idx)
{
    monster_type *m_ptr = &m_list[m_idx];
    smart_ai_meta *ai = m_smart_ai[m_idx];

    /* 1. Timer expired or safe distance → back to WANDER or TRACK */
    if (ai->patience_timer <= 0 || m_ptr->cdis > SMART_RETREAT_RADIUS)
    {
        if (player_has_los_bold(m_ptr->fy, m_ptr->fx))
        {
            /* Can still see the player — keep the last known position */
            smart_ai_enter_state(m_idx, SMART_STATE_TRACK);
        }
        else
        {
            smart_ai_enter_state(m_idx, SMART_STATE_WANDER);
        }
        return FALSE;
    }

    /* 2. Invert the move direction (flee from target) */
    /* We set the target to be the opposite direction from the player
     * by using the fear/flight logic already in get_moves(). */
    if (player_has_los_bold(m_ptr->fy, m_ptr->fx))
    {
        /* Move away from player — set target behind us */
        m_ptr->ty = m_ptr->fy + (m_ptr->fy - p_ptr->py);
        m_ptr->tx = m_ptr->fx + (m_ptr->fx - p_ptr->px);
    }
    else
    {
        /* Can't see player — just wander */
        smart_ai_enter_state(m_idx, SMART_STATE_WANDER);
        return FALSE;
    }

    return FALSE;
}
