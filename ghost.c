/* ghost.c: the ghost's placement and turns: idling, haunting a room with its own
 * evidence, moving to a connected room (never out of a room with a hunter in it),
 * and leaving at dawn. */
#include <stdio.h>
#include <stdlib.h>

#include "defs.h"
#include "tools.h"

/* Initializes the ghost in a random room other than the entry. */
int ghost_init(struct Ghost *ghost, struct Building *building, int turns)
{
    /* Check that the pointers and building are valid. */
    if (ghost == NULL || building == NULL ||
        building->rooms == NULL || building->entry == NULL ||
        building->room_count < 2)
    {
        return C_ERR_BAD_ARG;
    }

    /* Choose the ghost's type and remaining turns. */
    ghost->type = ghost_random();
    ghost->turns_left = turns;

    int room_index;

    do
    {
        room_index = tools_rand_int(0, building->room_count);
    } while (&building->rooms[room_index] == building->entry);

    ghost->room = &building->rooms[room_index];

    /* Open the ghost's recording file. */
    int result = recorder_open(&ghost->recorder, ENTITY_GHOST, 0);

    if (result != C_OK)
    {
        return result;
    }

    room_place(ghost->room, &ghost->recorder, ghost->type);

    return C_OK;
}

/* Attempt to move the ghost to a connected room. */
void ghost_move(struct Ghost *ghost)
{
    struct Room *current = ghost->room;

    if (current->connection_count == 0)
    {
        return;
    }

    /* Choose a random connected room. */
    int index = tools_rand_int(0, current->connection_count);

    struct Room *next = current->connections[index];

    /* Try leaving the current room. */
    if (!room_leave_if_no_hunters(current, &ghost->recorder))
    {
        return;
    }

    /* Enter the new room. */
    room_enter(next, &ghost->recorder, false);

    ghost->room = next;
}

/* Makes the ghost leave one of its evidence types. */
static void ghost_haunt(struct Ghost *ghost)
{
    enum EvidenceType possible[3];
    int count = 0;

    /* Find the three evidence types belonging to this ghost. */
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++)
    {

        enum EvidenceType evidence = evidence_from_index(i);

        if (ghost->type & evidence)
        {
            possible[count] = evidence;
            count++;
        }
    }

    int index = tools_rand_int(0, count);

    room_haunt(ghost->room, &ghost->recorder, possible[index]);
}

/* Performs one turn for the ghost. */
void ghost_turn(struct Ghost *ghost)
{
    if (ghost == NULL || ghost->room == NULL)
    {
        return;
    }

    /* Use one turn from the ghost's budget. */
    ghost->turns_left--;

    /* Leave the building when time runs out. */
    if (ghost->turns_left <= 0)
    {
        room_exit(ghost->room, &ghost->recorder, 0);
        ghost->room = NULL;
        return;
    }

    /* Choose between idling, haunting, and moving. */
    int action = tools_rand_int(0, 3);

    if (action == 0)
    {
        /* Ghost is idle, hence remain in the current room. */
    }
    else if (action == 1)
    {
        /* Leave evidence in the current room. */
        ghost_haunt(ghost);
    }
    else
    {
        /* Attempt to move to another room. */
        ghost_move(ghost);
    }

    record_end_turn(&ghost->recorder);
}
