#include <stdio.h>
#include <stdlib.h>

#include "defs.h"
#include "tools.h"

/* Initializes the ghost in a random room other than the entry. */
int ghost_init(struct Ghost* ghost, struct Building* building, int turns)
{
    /* Check that the pointers and building are valid. */
    if (ghost == NULL || building == NULL ||
        building->rooms == NULL || building->entry == NULL ||
        building->room_count < 2) {
        return C_ERR_BAD_ARG;
    }

    /* Choose the ghost's type and remaining turns. */
    ghost->type = ghost_random();
    ghost->turns_left = turns;

    /* Choose a random room, excluding the entry room. */
    int room_index;

    do {
        room_index = tools_rand_int(0, building->room_count);
    } while (&building->rooms[room_index] == building->entry);

    ghost->room = &building->rooms[room_index];

    /* Open the ghost's recording file. */
    int result = recorder_open(&ghost->recorder, ENTITY_GHOST, 0);

    if (result != C_OK) {
        return result;
    }

    /* Place the ghost and record its initialization. */
    room_place(ghost->room, &ghost->recorder, ghost->type);

    return C_OK;
}