#include <stdio.h>
#include <stdlib.h>
#include "defs.h"

/* Initializes a hunter in the building's entry room. */
int hunter_init(struct Hunter* hunter, struct Building* building, int turns, int fear_max)
{
    if (hunter == NULL || building == NULL || building->entry == NULL) {
        return C_ERR_BAD_ARG;
    }

    /* Give the hunter its starting information. */
    hunter->room = building->entry;
    hunter->device = EV_NONE;
    hunter->found = EV_NONE;
    hunter->fear = 0;
    hunter->fear_max = fear_max;
    hunter->turns_left = turns;
    hunter->heading_back = false;
    hunter->trail = NULL;

    /* Open the hunter's own recording file. */
    int rc = recorder_open(&hunter->recorder, ENTITY_HUNTER, hunter->index);

    if (rc != C_OK) {
        return rc;
    }

    /* Place the hunter in the entry room and record REC_INIT. */
    room_place(hunter->room, &hunter->recorder, 0);

    return C_OK;
}

/* Adds a room to the top of the hunter's trail. */
static int trail_push(struct Hunter* hunter, struct Room* room)
{
    /* Allocate memory for a new breadcrumb. */
    struct Trail* node = malloc(sizeof(struct Trail));

    if (node == NULL) {
        return C_ERR_ALLOC;
    }

    /* Store the room we're leaving. */
    node->room = room;

    /* Connect new node to the previous top. */
    node->next = hunter->trail;

    /* Make new node the top of the stack. */
    hunter->trail = node;

    return C_OK;
}

/* Removes the top breadcrumb and returns its room. */
static struct Room* trail_pop(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->trail == NULL) {
        return NULL;
    }

    /* Save the top breadcrumb. */
    struct Trail* top = hunter->trail;

    struct Room* room = top->room;

    hunter->trail = top->next;

    free(top);

    return room;
}

/* Removes and frees every breadcrumb in the trail. */
static void trail_clear(struct Hunter* hunter)
{
    if (hunter == NULL) {
        return;
    }

    while (hunter->trail != NULL) {
        trail_pop(hunter);
    }
}



/* Moves a hunter to a connected room or follows its trail home. */
void hunter_move(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->room == NULL) {
        return;
    }

    struct Room* current = hunter->room;
    struct Room* next = NULL;
    bool followed_trail = false;

    if (hunter->heading_back) {

        /* Follow the most recent breadcrumb. */
        next = trail_pop(hunter);

        if (next == NULL) {
            return;
        }

        followed_trail = true;
    }
    else {

        /* Stay if there are no connected rooms. */
        if (current->connection_count == 0) {
            return;
        }

        /* Choose a connected room randomly. */
        int index = tools_rand_int(0, current->connection_count);
        next = current->connections[index];

        /* Remember the room we're leaving. */
        if (trail_push(hunter, current) != C_OK) {
            return;
        }
    }

    /* Move between the rooms. */
    room_leave(current, &hunter->recorder);
    room_enter(next, &hunter->recorder, followed_trail);

    hunter->room = next;

    /* Reaching the van clears the trail. */
    if (hunter->room->van != NULL) {
        trail_clear(hunter);
        hunter->heading_back = false;
    }
}

/* Gives a hunter an available device from the van. */
bool hunter_checkout(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->room == NULL) {
        return false;
    }

    /* Devices can only be taken at the van. */
    struct Van* van = hunter->room->van;

    if (van == NULL || hunter->device != EV_NONE) {
        return false;
    }

    /* Start at a random device type. */
    int start = tools_rand_int(0, EVIDENCE_TYPE_COUNT);

    /* Look for an available device. */
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
        int index = (start + i) % EVIDENCE_TYPE_COUNT;

        if (van->devices[index] > 0) {

            /* Take one device from the van. */
            van->devices[index]--;

            hunter->device = evidence_from_index(index);

            /* Record the checkout immediately. */
            record_event(&hunter->recorder, REC_CHECKOUT,
                         hunter->room->index, hunter->device);

            return true;
        }
    }

    /* If no device is available. */
    return false;
}

/* Returns the hunter's device to the van. */
void hunter_return(struct Hunter* hunter)
{
    /* Check that the hunter exists and has a room. */
    if (hunter == NULL || hunter->room == NULL) {
        return;
    }

    /* The hunter must be at the van. */
    struct Van* van = hunter->room->van;

    if (van == NULL || hunter->device == EV_NONE) {
        return;
    }

    /* Find the device's index. */
    int index = evidence_index(hunter->device);

    /* Record the return before putting the device back. */
    record_event(&hunter->recorder, REC_RETURN,
                 hunter->room->index, hunter->device);

    /* Return one device to the van. */
    van->devices[index]++;

    /* The hunter is no longer holding a device. */
    hunter->device = EV_NONE;
}


/* Searches the current room using the hunter's device. */
void hunter_search(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->room == NULL ||
        hunter->device == EV_NONE) {
        return;
    }

    /* Search the room for matching evidence. */
    EvidenceByte found = room_search(
        hunter->room,
        &hunter->recorder,
        hunter->device
    );

    /* Remember any evidence discovered. */
    if (found != EV_NONE) {
        hunter->found |= found;

        hunter->heading_back = true;
    }
}

/* Reports the hunter's evidence to the van's case board. */
void hunter_report(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->room == NULL) {
        return;
    }

    /* The hunter must be at the van. */
    struct Van* van = hunter->room->van;

    if (van == NULL) {
        return;
    }

    /* Only report evidence that was actually found. */
    if (hunter->found == EV_NONE) {
        return;
    }

    /* Add the evidence to the case board. */
    van->case_board |= hunter->found;

    /* Record what the hunter reported. */
    record_event(&hunter->recorder, REC_REPORT,
                 hunter->room->index, hunter->found);

    /* Clear the hunter's unreported evidence. */
    hunter->found = EV_NONE;
    hunter->heading_back = false;
}


/* Checks whether the van's evidence identifies a ghost. */
bool hunter_case_solved(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->room == NULL) {
        return false;
    }

    struct Van* van = hunter->room->van;

    if (van == NULL) {
        return false;
    }

    /* Store the identified ghost type here. */
    enum GhostType identified;

    /* Check whether the evidence identifies a ghost. */
    return evidence_identifies_ghost(van->case_board, &identified);
}

/* Removes a hunter from the simulation. */
static void hunter_exit(struct Hunter* hunter, enum ExitReason reason)
{
    if (hunter == NULL || hunter->room == NULL) {
        return;
    }

    /* Record the hunter leaving for the last time. */
    room_exit(hunter->room, &hunter->recorder, reason);

    trail_clear(hunter);

    /* Mark the hunter as outside the building. */
    hunter->room = NULL;
}

/* Checks whether a hunter must leave due to fear or dawn. */
static bool hunter_check_exit(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->room == NULL) {
        return true;
    }

    /* Fear increases when the ghost is in the same room. */
    if (hunter->room->ghost_present) {
        hunter->fear++;
    }

    /* The hunter leaves if their fear reaches the limit. */
    if (hunter->fear >= hunter->fear_max) {
        hunter_exit(hunter, EXIT_AFRAID);
        return true;
    }

    /* Reduce the remaining turn budget. */
    hunter->turns_left--;

    /* Leave when the turn budget reaches zero. */
    if (hunter->turns_left <= 0) {
        hunter_exit(hunter, EXIT_DAWN);
        return true;
    }

    return false;
}


/* Performs one complete turn for a hunter. */
void hunter_turn(struct Hunter* hunter)
{
    if (hunter == NULL || hunter->room == NULL) {
        return;
    }

    /* Check fear and the turn budget. */
    if (hunter_check_exit(hunter)) {
        return;
    }

    if (hunter->room->van != NULL) {

        /* Report any evidence the hunter found. */
        hunter_report(hunter);

        /* Exit if the case board identifies the ghost. */
        if (hunter_case_solved(hunter)) {
            hunter_exit(hunter, EXIT_EVIDENCE);
            return;
        }

        hunter_return(hunter);

        hunter_checkout(hunter);
    }

    /* Only search and move when holding a device. */
    if (hunter->device != EV_NONE) {

        /* Search the current room for evidence. */
        hunter_search(hunter);

        /* Move, following the trail if heading back. */
        hunter_move(hunter);
    }

    record_end_turn(&hunter->recorder);
}





