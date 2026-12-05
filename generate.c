/* generate.c: a separate program (not part of hunt) that writes a .bldg file.
 *   ./generate <output.bldg>         a 32-room building like the TAs' test building
 *   ./generate <output.bldg> tiny    the 4-room tiny.bldg from the worksheet
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define NAME_SIZE     24
#define BIG_ROOMS     32
#define TINY_ROOMS    4
#define DEVICE_TYPES  5
#define BIG_ENTRY     5
#define RING_STEP     8   /* every fourth room also links to the room this far ahead */
#define CHORD_EVERY   4

/* 16 bytes: matches the header table from Step 1 */
struct header {
    char     magic[4];                /* bytes 0-3   "BLDG" */
    uint8_t  version;                 /* byte 4              */
    uint8_t  entry;                   /* byte 5: the entry room's index */
    uint16_t room_count;              /* bytes 6-7           */
    uint8_t  devices[DEVICE_TYPES];   /* bytes 8-12: emf, radio, temperature, fingerprints, writing */
    uint8_t  reserved[3];             /* bytes 13-15         */
};

/* 28 bytes: name field then connections */
struct room {
    char     name[NAME_SIZE]; /* 24 bytes, null padded */
    uint32_t connections;     /* bit j set = connects to room j */
};

/* Fills the header fields that every building shares. */
static void init_header(struct header* h, int entry, int room_count)
{
    memset(h, 0, sizeof *h);
    memcpy(h->magic, "BLDG", 4);
    h->version = 1;
    h->entry = (uint8_t)entry;
    h->room_count = (uint16_t)room_count;
}

/* Sets a room's name, leaving at least one terminating zero byte. */
static void set_name(struct room* r, const char* name)
{
    strncpy(r->name, name, NAME_SIZE - 1);
}

/* Connects rooms a and b in both directions. */
static void link_rooms(struct room* rooms, int a, int b)
{
    rooms[a].connections |= 1u << b;
    rooms[b].connections |= 1u << a;
}

/* Writes the header and then each room record. */
static int write_building(const char* path, const struct header* h, const struct room* rooms, int count)
{
    FILE* f = fopen(path, "wb");
    if (!f) { perror(path); return 1; }
    fwrite(h, sizeof *h, 1, f);
    for (int i = 0; i < count; i++) fwrite(&rooms[i], sizeof rooms[i], 1, f);
    fclose(f);
    return 0;
}

/* The worksheet's building: 4 rooms, entry 0. */
static int make_tiny(const char* path)
{
    struct header h;
    init_header(&h, 0, TINY_ROOMS);
    const uint8_t devices[DEVICE_TYPES] = {2, 1, 3, 1, 2};
    memcpy(h.devices, devices, sizeof devices);

    struct room rooms[TINY_ROOMS] = {0};
    set_name(&rooms[0], "Entry");
    set_name(&rooms[1], "Parlour");
    set_name(&rooms[2], "Kitchen");
    set_name(&rooms[3], "Cellar");
    link_rooms(rooms, 0, 1);
    link_rooms(rooms, 0, 2);
    link_rooms(rooms, 1, 2);
    link_rooms(rooms, 2, 3);
    return write_building(path, &h, rooms, TINY_ROOMS);
}

/* 32 rooms, an entry that isn't room 0, loops, a 23-character name, different device counts. */
static int make_big(const char* path)
{
    struct header h;
    init_header(&h, BIG_ENTRY, BIG_ROOMS);
    for (int i = 0; i < DEVICE_TYPES; i++) h.devices[i] = (uint8_t)(i + 1);

    struct room rooms[BIG_ROOMS] = {0};
    for (int i = 0; i < BIG_ROOMS; i++) snprintf(rooms[i].name, NAME_SIZE, "Room %d", i);
    set_name(&rooms[BIG_ROOMS - 1], "The Very Long Room Name");

    for (int i = 0; i < BIG_ROOMS; i++) {
        link_rooms(rooms, i, (i + 1) % BIG_ROOMS);                    /* a ring */
        if (i % CHORD_EVERY == 0) link_rooms(rooms, i, (i + RING_STEP) % BIG_ROOMS); /* shortcuts make loops */
    }
    return write_building(path, &h, rooms, BIG_ROOMS);
}

int main(int argc, char* argv[])
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <output.bldg> [tiny]\n", argv[0]);
        return 2;
    }
    printf("sizeof(struct header) = %zu\n", sizeof(struct header));
    printf("sizeof(struct room)   = %zu\n", sizeof(struct room));

    if (argc > 2 && strcmp(argv[2], "tiny") == 0) return make_tiny(argv[1]);
    return make_big(argv[1]);
}
