#ifndef DEFS_H
#define DEFS_H

#include <pthread.h>
#include <semaphore.h>

#include "common.h"
#include "tools.h"

/*
    Your definitions, structures and function declarations go in this file.

    test_bldg.c needs struct Building and the three declarations below, so keep
    them, with these names and parameters. Everything else is yours to design.
*/

#define BLDG_MAGIC "BLDG"
#define BLDG_MAGIC_LEN 4
#define NAME_SIZE 24            // bytes in a room or hunter name, terminator included
#define HUNTER_START_CAPACITY 4 // how many hunters the array holds before its first growth
#define TURN_BUDGET 200         // turns the ghost and each hunter get before dawn

/* ---- File layouts: each matches its bytes in the file, so one fread() loads it ---- */

struct BldgHeader
{
    char magic[BLDG_MAGIC_LEN];           // bytes 0-3: "BLDG", no terminator
    uint8_t version;                      // byte 4
    uint8_t entry;                        // byte 5: the entry room's index
    uint16_t room_count;                  // bytes 6-7
    uint8_t devices[EVIDENCE_TYPE_COUNT]; // bytes 8-12: devices of each type, in evidence_index() order
    uint8_t reserved[3];                  // bytes 13-15
};

struct BldgRoomRec
{
    char name[NAME_SIZE]; // null-terminated, zero padded
    uint32_t connections; // bit j is set when this room connects to room j
};

_Static_assert(sizeof(struct BldgHeader) == 16, "header must be 16 bytes");
_Static_assert(sizeof(struct BldgRoomRec) == 28, "room record must be 28 bytes");

/* ---- The simulation ---- */

struct Room;

/* One breadcrumb in a hunter's trail: a stack, newest on top. */
struct Trail
{
    struct Room *room;  // a room the hunter came from
    struct Trail *next; // the breadcrumb below this one
};

/* The hunters' base: its devices and the case board. */
struct Van
{
    sem_t devices[EVIDENCE_TYPE_COUNT]; // free devices of each type (a counting semaphore each)
    pthread_mutex_t board_lock;         // protects case_board
    EvidenceByte case_board;            // evidence reported so far
};

struct Room
{
    char name[NAME_SIZE];
    int index;                 // position in the building's rooms
    struct Room **connections; // the rooms this one connects to, in room order
    int connection_count;
    struct Van *van;      // the van in the entry room, NULL everywhere else
    pthread_mutex_t lock; // protects ghost_present, hunter_count and evidence
    bool ghost_present;
    int hunter_count;
    EvidenceByte evidence; // evidence the ghost has left here
};

struct Ghost
{
    enum GhostType type;      // The ghost's type
    struct Room *room;        // The room it is currently in
    int turns_left;           // Remaining turns before exiting
    struct Recorder recorder; // Records the ghost's actions
};

struct Hunter
{
    char name[NAME_SIZE];
    int index; // position in crew order
    struct Room *room;
    enum EvidenceType device; // the device held, or EV_NONE
    EvidenceByte found;       // evidence found but not yet reported
    int fear;
    int fear_max;
    int turns_left;
    bool heading_back;
    enum ExitReason exit_reason; // why the hunter left, EXIT_NONE while it is still inside
    struct Trail *trail;         // top of the trail's stack
    struct Recorder recorder;
};

struct Building
{
    struct Room *rooms; // room_count rooms, in file order
    int room_count;
    struct Room *entry; // the room with the van
    struct Van *van;
    struct Hunter **hunters; // growable array of pointers
    int hunter_count;
    int hunter_capacity;
};

/* Loads the rooms and van from a .bldg file; returns C_OK, C_ERR_IO or C_ERR_BAD_INPUT, freeing everything on failure. */
int building_load(struct Building *building, const char *path);

/* Prints the building's rooms and their connections, in file order. */
void building_print(const struct Building *building);

/* Frees everything the building owns: rooms, van and hunters. */
void building_cleanup(struct Building *building);

/* Allocates one hunter with the given 24-byte name and crew index. Returns NULL if out of memory. */
struct Hunter *hunter_create(const char *name, int index);

/* Adds a hunter to the building's growable array, growing it by allocate, copy, free. */
int hunters_append(struct Building *building, struct Hunter *hunter);

/* Loads every hunter from a .crew file, reading until the end of the file. */
int load_crew(struct Building *building, const char *path);

/* ---- Room changes (room.c): each makes its change and records it. The recorder says who acts. ---- */

/* Place an entity in its starting room and records REC_INIT (arg: the ghost's type, or 0). */
void room_place(struct Room *room, struct Recorder *rec, int arg);

/* Add an entity to the room and records REC_ENTER (arg 1 if a hunter is following its trail back). */
void room_enter(struct Room *room, struct Recorder *rec, bool followed_trail);

/* Remove an entity from the room and records REC_LEAVE. */
void room_leave(struct Room *room, struct Recorder *rec);

/* Remove an entity from the room for the last time and records REC_EXIT with its exit reason (0 for the ghost). */
void room_exit(struct Room *room, struct Recorder *rec, int reason);

/* Leaves one kind of evidence in the room and records REC_HAUNT. */
void room_haunt(struct Room *room, struct Recorder *rec, enum EvidenceType evidence);

/* Uses a device on the room, recording REC_READ and, if it finds its evidence, REC_FOUND; returns what it found. */
EvidenceByte room_search(struct Room *room, struct Recorder *rec, enum EvidenceType device);

/* Leaves the room only if no hunter is in it, checking and leaving as one step; returns whether it left. */
bool room_leave_if_no_hunters(struct Room *room, struct Recorder *rec);

/* Returns whether the ghost is in the room. */
bool room_has_ghost(struct Room *room);

/* ---- The van (van.c): its lock and semaphores live in these functions ---- */

/* Adds a hunter's found evidence to the case board and records REC_REPORT. */
void van_report(struct Van *van, struct Recorder *rec, int room, EvidenceByte evidence);

/* Returns whether the case board names a ghost, and which one in ghost (may be NULL). */
bool van_solved(struct Van *van, enum GhostType *ghost);

/* Tries to take a free device (starting from a random type) without waiting, records REC_CHECKOUT, and returns it, or EV_NONE if none is free. */
enum EvidenceType van_take(struct Van *van, struct Recorder *rec, int room);

/* Records REC_RETURN, then gives the device back to the van. */
void van_return(struct Van *van, struct Recorder *rec, int room, enum EvidenceType device);

/* Initializes the ghost in a random non-entry room. */
int ghost_init(struct Ghost *ghost, struct Building *building, int turns);

/* Attempt to move the ghost to a connected room. */
void ghost_move(struct Ghost *ghost);

/* Perform one turn of the ghost's simulation. */
void ghost_turn(struct Ghost *ghost);

/* Initializes a hunter at the entry room. */
int hunter_init(struct Hunter *hunter, struct Building *building, int turns, int fear_max);

/* Moves a hunter to a randomly selected connected room. */
void hunter_move(struct Hunter *hunter);

/* Takes an available device from the van, if possible. */
bool hunter_checkout(struct Hunter *hunter);

/* Returns a hunter's device to the van. */
void hunter_return(struct Hunter *hunter);

/* Searches the hunter's current room for evidence. */
void hunter_search(struct Hunter *hunter);

/* Reports a hunter's discovered evidence at the van. */
void hunter_report(struct Hunter *hunter);

/* Checks whether the case board identifies a ghost. */
bool hunter_case_solved(struct Hunter *hunter);

/* Performs one complete turn for a hunter. */
void hunter_turn(struct Hunter *hunter);

#endif