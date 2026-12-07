/* building.c: loads a .bldg file into rooms and a van, prints and frees the building,
 * and loads the crew of hunters from a .crew file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "defs.h"

/* ---- Loading the building ---- */

/* Reads exactly size bytes. A file that ends too soon is bad input; a failed read is an I/O error. */
static int read_exact(FILE *file, void *buffer, size_t size)
{
    if (fread(buffer, size, 1, file) == 1)
        return C_OK;
    return ferror(file) ? C_ERR_IO : C_ERR_BAD_INPUT;
}

/* Allocates the rooms and gives each one its lock. */
static int create_rooms(struct Building *building, int room_count)
{
    building->rooms = calloc(room_count, sizeof(struct Room));
    if (building->rooms == NULL)
        return C_ERR_ALLOC;

    for (int i = 0; i < room_count; i++)
    {
        if (pthread_mutex_init(&building->rooms[i].lock, NULL) != 0)
        {
            while (i-- > 0)
                pthread_mutex_destroy(&building->rooms[i].lock);
            free(building->rooms);
            building->rooms = NULL;
            return C_ERR_ALLOC;
        }
    }
    building->room_count = room_count;
    return C_OK;
}

/* Allocates the van, with its case board lock and one counting semaphore per device type. */
static int create_van(struct Building *building, const uint8_t devices[EVIDENCE_TYPE_COUNT])
{
    struct Van *van = calloc(1, sizeof(struct Van));
    if (van == NULL)
        return C_ERR_ALLOC;

    if (pthread_mutex_init(&van->board_lock, NULL) != 0)
    {
        free(van);
        return C_ERR_ALLOC;
    }
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++)
    {
        if (sem_init(&van->devices[i], 0, devices[i]) != 0)
        {
            while (i-- > 0)
                sem_destroy(&van->devices[i]);
            pthread_mutex_destroy(&van->board_lock);
            free(van);
            return C_ERR_ALLOC;
        }
    }
    building->van = van;
    return C_OK;
}

/* Destroys the van's lock and semaphores, then frees it. */
static void destroy_van(struct Van *van)
{
    if (van == NULL)
        return;
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++)
        sem_destroy(&van->devices[i]);
    pthread_mutex_destroy(&van->board_lock);
    free(van);
}

/* Reads and checks the header, then allocates the rooms and the van it describes. */
static int load_header(struct Building *building, FILE *file)
{
    struct BldgHeader header;
    int rc = read_exact(file, &header, sizeof header);
    if (rc != C_OK)
        return rc;

    if (memcmp(header.magic, BLDG_MAGIC, BLDG_MAGIC_LEN) != 0)
        return C_ERR_BAD_INPUT;
    if (header.room_count == 0 || header.room_count > BLDG_MAX_ROOMS)
        return C_ERR_BAD_INPUT;
    if (header.entry >= header.room_count)
        return C_ERR_BAD_INPUT;

    rc = create_rooms(building, header.room_count);
    if (rc != C_OK)
        return rc;
    building->entry = &building->rooms[header.entry];

    return create_van(building, header.devices);
}

/* Reads each room's name, and keeps its connection bits in masks for connect_rooms(). */
static int load_rooms(struct Building *building, FILE *file, uint32_t masks[BLDG_MAX_ROOMS])
{
    for (int i = 0; i < building->room_count; i++)
    {
        struct BldgRoomRec record;
        int rc = read_exact(file, &record, sizeof record);
        if (rc != C_OK)
            return rc;

        struct Room *room = &building->rooms[i];
        memcpy(room->name, record.name, NAME_SIZE);
        room->name[NAME_SIZE - 1] = '\0';
        room->index = i;
        masks[i] = record.connections;
    }
    return C_OK;
}

/* Returns true if bit j of the mask is set. */
static bool mask_has(uint32_t mask, int j)
{
    return ((mask >> j) & 1u) != 0;
}

/* Turns each room's connection bits into pointers to its neighbours, and parks the van in the entry. */
static int connect_rooms(struct Building *building, const uint32_t masks[BLDG_MAX_ROOMS])
{
    for (int i = 0; i < building->room_count; i++)
    {
        struct Room *room = &building->rooms[i];

        int count = 0;
        for (int j = 0; j < building->room_count; j++)
            if (mask_has(masks[i], j))
                count++;
        if (count == 0)
            continue;

        room->connections = malloc(count * sizeof(struct Room *));
        if (room->connections == NULL)
            return C_ERR_ALLOC;
        for (int j = 0; j < building->room_count; j++)
            if (mask_has(masks[i], j))
                room->connections[room->connection_count++] = &building->rooms[j];
    }
    building->entry->van = building->van;
    return C_OK;
}

int building_load(struct Building *building, const char *path)
{
    memset(building, 0, sizeof *building);

    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return C_ERR_IO;

    uint32_t masks[BLDG_MAX_ROOMS];
    int rc = load_header(building, file);
    if (rc == C_OK)
        rc = load_rooms(building, file, masks);
    fclose(file);
    if (rc == C_OK)
        rc = connect_rooms(building, masks);

    if (rc != C_OK)
        building_cleanup(building);
    return rc;
}

/* ---- Printing and cleanup ---- */
void building_print(const struct Building *building)
{
    printf("Building: %d rooms, entry: %s\n", building->room_count, building->entry->name);
    for (int i = 0; i < building->room_count; i++)
    {
        const struct Room *room = &building->rooms[i];
        printf("[%d] %s -> ", room->index, room->name);
        for (int j = 0; j < room->connection_count; j++)
            printf("%s%s", j > 0 ? ", " : "", room->connections[j]->name);
        printf("\n");
    }
}

/* Frees a hunter and the trail it still holds. */
static void hunter_free(struct Hunter *hunter)
{
    while (hunter->trail != NULL)
    {
        struct Trail *next = hunter->trail->next;
        free(hunter->trail);
        hunter->trail = next;
    }
    free(hunter);
}

void building_cleanup(struct Building *building)
{
    for (int i = 0; i < building->hunter_count; i++)
        hunter_free(building->hunters[i]);
    free(building->hunters);

    for (int i = 0; i < building->room_count; i++)
    {
        pthread_mutex_destroy(&building->rooms[i].lock);
        free(building->rooms[i].connections);
    }
    free(building->rooms);
    destroy_van(building->van);

    memset(building, 0, sizeof *building);
}

/* ---- The crew ---- */

struct Hunter *hunter_create(const char *name, int index)
{
    struct Hunter *hunter = calloc(1, sizeof(struct Hunter));
    if (hunter == NULL)
        return NULL;

    memcpy(hunter->name, name, NAME_SIZE);
    hunter->name[NAME_SIZE - 1] = '\0';
    hunter->index = index;
    hunter->device = EV_NONE;
    return hunter;
}

int hunters_append(struct Building *building, struct Hunter *hunter)
{
    if (building->hunter_count == building->hunter_capacity)
    {
        int capacity = building->hunter_capacity == 0 ? HUNTER_START_CAPACITY : building->hunter_capacity * 2;
        struct Hunter **bigger = malloc(capacity * sizeof(struct Hunter *));
        if (bigger == NULL)
            return C_ERR_ALLOC;

        for (int i = 0; i < building->hunter_count; i++)
            bigger[i] = building->hunters[i];
        free(building->hunters);
        building->hunters = bigger;
        building->hunter_capacity = capacity;
    }
    building->hunters[building->hunter_count++] = hunter;
    return C_OK;
}

/* Creates one hunter from a name and adds it to the building, freeing it if that fails. */
static int add_hunter(struct Building *building, const char *name)
{
    struct Hunter *hunter = hunter_create(name, building->hunter_count);
    if (hunter == NULL)
        return C_ERR_ALLOC;

    int rc = hunters_append(building, hunter);
    if (rc != C_OK)
        free(hunter);
    return rc;
}

int load_crew(struct Building *building, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return C_ERR_IO;

    int rc = C_OK;
    char name[NAME_SIZE];
    size_t got = fread(name, 1, NAME_SIZE, file);
    while (rc == C_OK && got == NAME_SIZE)
    {
        rc = add_hunter(building, name);
        if (rc == C_OK)
            got = fread(name, 1, NAME_SIZE, file);
    }

    if (rc == C_OK && ferror(file))
        rc = C_ERR_IO;
    else if (rc == C_OK && got != 0)
        rc = C_ERR_BAD_INPUT; // a name cut short at the end
    fclose(file);
    return rc;
}