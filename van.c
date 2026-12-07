/* van.c: the van's case board and devices: reporting evidence, taking a device and
 * returning it. The board has its own lock, and each device type is a counting
 * semaphore. A thread holds at most one lock at a time. */
#include "defs.h"

void van_report(struct Van *van, struct Recorder *rec, int room, EvidenceByte evidence)
{
    pthread_mutex_lock(&van->board_lock);
    van->case_board |= evidence;
    record_event(rec, REC_REPORT, room, evidence);
    pthread_mutex_unlock(&van->board_lock);
}

bool van_solved(struct Van *van, enum GhostType *ghost)
{
    pthread_mutex_lock(&van->board_lock);
    bool solved = evidence_identifies_ghost(van->case_board, ghost);
    pthread_mutex_unlock(&van->board_lock);
    return solved;
}

enum EvidenceType van_take(struct Van *van, struct Recorder *rec, int room)
{
    // Start from a random type so that hunters don't all fight over the same device.
    int start = tools_rand_int(0, EVIDENCE_TYPE_COUNT);
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++)
    {
        int index = (start + i) % EVIDENCE_TYPE_COUNT;

        // Hunters don't queue for a device: sem_trywait() fails at once if none is free.
        if (sem_trywait(&van->devices[index]) == 0)
        {
            enum EvidenceType device = evidence_from_index(index);
            record_event(rec, REC_CHECKOUT, room, device);
            return device;
        }
    }
    return EV_NONE;
}

void van_return(struct Van *van, struct Recorder *rec, int room, enum EvidenceType device)
{
    // Record first: once the semaphore is posted, another hunter may take the device and record that.
    record_event(rec, REC_RETURN, room, device);
    sem_post(&van->devices[evidence_index(device)]);
}