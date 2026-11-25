#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define NAME_SIZE 24

/* 16 bytes: matches the header table from Step 1 */
struct header {
    char     magic[4];        /* bytes 0-3   "BLDG" */
    uint8_t  version;         /* byte 4              */
    uint8_t  room_count;      /* byte 5              */
    uint16_t entry_room;      /* bytes 6-7           */
    uint8_t  emf;             /* byte 8              */
    uint8_t  radio;           /* byte 9              */
    uint8_t  temperature;     /* byte 10             */
    uint8_t  fingerprints;    /* byte 11             */
    uint8_t  writing;         /* byte 12             */
    uint8_t  reserved[3];     /* bytes 13-15         */
};

/* 28 bytes: name field then connections */
struct room {
    char     name[NAME_SIZE]; /* 24 bytes, null padded */
    uint32_t connections;     /* bit j set = connects to room j */
};

int main(void) {
    printf("sizeof(struct header) = %zu\n", sizeof(struct header));
    printf("sizeof(struct room)   = %zu\n", sizeof(struct room));

    struct header h = {0};
    memcpy(h.magic, "BLDG", 4);
    h.version      = 1;
    h.room_count   = 0;   /* byte 5 in tiny.bldg is 00 */
    h.entry_room   = 4;   /* bytes 6-7 are 04 00 (little-endian) */
    h.emf          = 2;
    h.radio        = 1;
    h.temperature  = 3;
    h.fingerprints = 1;
    h.writing      = 2;

    struct room rooms[4] = {0};
    strncpy(rooms[0].name, "Entry",   NAME_SIZE); rooms[0].connections = 6;
    strncpy(rooms[1].name, "Parlour", NAME_SIZE); rooms[1].connections = 5;
    strncpy(rooms[2].name, "Kitchen", NAME_SIZE); rooms[2].connections = 11;
    strncpy(rooms[3].name, "Cellar",  NAME_SIZE); rooms[3].connections = 4;

    FILE *f = fopen("generated.bldg", "wb");
    if (!f) { perror("generated.bldg"); return 1; }
    fwrite(&h, sizeof h, 1, f);
    for (int i = 0; i < 4; i++)
        fwrite(&rooms[i], sizeof rooms[i], 1, f);
    fclose(f);
    return 0;
}