/* room.c: every change to a room (placing, entering, leaving, exiting, haunting and
 * searching) and the record of that change, shared by the ghost and the hunters.
 * Nothing else changes a room directly. Each function locks the room's own lock around
 * the change and its record, so a record always lands in the same critical section as
 * its change. A thread holds at most one room's lock at a time, and none of these
 * functions calls another that locks. */
#include "defs.h"

/* Puts the acting entity (ghost or hunter, as the recorder says) into the room. The room must be locked. */
static void add_entity(struct Room *room, const struct Recorder *rec)
{
    if (rec->kind == ENTITY_GHOST)
        room->ghost_present = true;
    else
        room->hunter_count++;
}

/* Takes the acting entity out of the room. The room must be locked. */
static void remove_entity(struct Room *room, const struct Recorder *rec)
{
    if (rec->kind == ENTITY_GHOST)
        room->ghost_present = false;
    else
        room->hunter_count--;
}

void room_place(struct Room *room, struct Recorder *rec, int arg)
{
    pthread_mutex_lock(&room->lock);
    add_entity(room, rec);
    record_event(rec, REC_INIT, room->index, arg);
    pthread_mutex_unlock(&room->lock);
}

void room_enter(struct Room *room, struct Recorder *rec, bool followed_trail)
{
    pthread_mutex_lock(&room->lock);
    add_entity(room, rec);
    record_event(rec, REC_ENTER, room->index, followed_trail ? 1 : 0);
    pthread_mutex_unlock(&room->lock);
}

void room_leave(struct Room *room, struct Recorder *rec)
{
    pthread_mutex_lock(&room->lock);
    remove_entity(room, rec);
    record_event(rec, REC_LEAVE, room->index, 0);
    pthread_mutex_unlock(&room->lock);
}

void room_exit(struct Room *room, struct Recorder *rec, int reason)
{
    pthread_mutex_lock(&room->lock);
    remove_entity(room, rec);
    record_event(rec, REC_EXIT, room->index, reason);
    pthread_mutex_unlock(&room->lock);
}

void room_haunt(struct Room *room, struct Recorder *rec, enum EvidenceType evidence)
{
    pthread_mutex_lock(&room->lock);
    room->evidence |= evidence;
    record_event(rec, REC_HAUNT, room->index, evidence);
    pthread_mutex_unlock(&room->lock);
}

EvidenceByte room_search(struct Room *room, struct Recorder *rec, enum EvidenceType device)
{
    pthread_mutex_lock(&room->lock);
    record_event(rec, REC_READ, room->index, device);

    // Each device detects the one kind of evidence that has its own bit.
    EvidenceByte found = room->evidence & device;
    if (found != EV_NONE)
        record_event(rec, REC_FOUND, room->index, found);
    pthread_mutex_unlock(&room->lock);
    return found;
}

bool room_leave_if_no_hunters(struct Room *room, struct Recorder *rec)
{
    // The check and the leave share one critical section (G4): no hunter can enter in between.
    pthread_mutex_lock(&room->lock);
    bool can_leave = room->hunter_count == 0;
    if (can_leave)
    {
        remove_entity(room, rec);
        record_event(rec, REC_LEAVE, room->index, 0);
    }
    pthread_mutex_unlock(&room->lock);
    return can_leave;
}

bool room_has_ghost(struct Room *room)
{
    pthread_mutex_lock(&room->lock);
    bool present = room->ghost_present;
    pthread_mutex_unlock(&room->lock);
    return present;
}