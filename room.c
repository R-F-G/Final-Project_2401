/* room.c: every change to a room (placing, entering, leaving, exiting, haunting and
 * searching) and the record of that change, shared by the ghost and the hunters.
 * Nothing else changes a room directly. In Part B, a room's lock goes inside these
 * functions, around the change and its record, and nowhere else. */
#include "defs.h"

/* Puts the acting entity (ghost or hunter, as the recorder says) into the room. */
static void add_entity(struct Room* room, const struct Recorder* rec)
{
    if (rec->kind == ENTITY_GHOST) room->ghost_present = true;
    else room->hunter_count++;
}

/* Takes the acting entity out of the room. */
static void remove_entity(struct Room* room, const struct Recorder* rec)
{
    if (rec->kind == ENTITY_GHOST) room->ghost_present = false;
    else room->hunter_count--;
}

void room_place(struct Room* room, struct Recorder* rec, int arg)
{
    add_entity(room, rec);
    record_event(rec, REC_INIT, room->index, arg);
}

void room_enter(struct Room* room, struct Recorder* rec, bool followed_trail)
{
    add_entity(room, rec);
    record_event(rec, REC_ENTER, room->index, followed_trail ? 1 : 0);
}

void room_leave(struct Room* room, struct Recorder* rec)
{
    remove_entity(room, rec);
    record_event(rec, REC_LEAVE, room->index, 0);
}

void room_exit(struct Room* room, struct Recorder* rec, int reason)
{
    remove_entity(room, rec);
    record_event(rec, REC_EXIT, room->index, reason);
}

void room_haunt(struct Room* room, struct Recorder* rec, enum EvidenceType evidence)
{
    room->evidence |= evidence;
    record_event(rec, REC_HAUNT, room->index, evidence);
}

EvidenceByte room_search(struct Room* room, struct Recorder* rec, enum EvidenceType device)
{
    record_event(rec, REC_READ, room->index, device);

    // Each device detects the one kind of evidence that has its own bit.
    EvidenceByte found = room->evidence & device;
    if (found != EV_NONE) record_event(rec, REC_FOUND, room->index, found);
    return found;
}

bool room_leave_if_no_hunters(struct Room* room, struct Recorder* rec)
{
    // The check and the leave stay in one critical section in Part B (G4).
    if (room->hunter_count > 0) return false;
    room_leave(room, rec);
    return true;
}
