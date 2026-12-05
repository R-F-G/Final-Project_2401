#include <stdio.h>
#include "defs.h"

/* Loads the building and crew, then frees everything. The drill itself comes in later parts. */
int main(int argc, char* argv[])
{
    struct Config config;
    if (tools_parse_args(argc, argv, &config) != C_OK) return 1;

    struct Building building;
    int rc = building_load(&building, config.building);
    if (rc != C_OK) {
        fprintf(stderr, "%s: %s\n", config.building, c_strerror(rc));
        return 1;
    }

    // TODO: place the ghost and the hunters.
    rc = load_crew(&building, config.crew);
    if (rc != C_OK) {
        fprintf(stderr, "%s: %s\n", config.crew, c_strerror(rc));
        building_cleanup(&building);
        return 1;
    }
    printf("Loaded %d rooms and %d hunters\n", building.room_count, building.hunter_count);

    struct Ghost ghost;
    rc = ghost_init(&ghost, &building, 200);;
    if (rc != C_OK) {
        fprintf(stderr, "Failed to initialize ghost: %s\n",
                c_strerror(rc));
        building_cleanup(&building);
        return 1;
    }

    printf("Ghost: %s\n", ghost_to_string(ghost.type));
    printf("Starting room: %s\n", ghost.room->name);

    
    /* Initialize every hunter in crew order. */
    for (int i = 0; i < building.hunter_count; i++) {
        struct Hunter* hunter = building.hunters[i];
        rc = hunter_init(hunter, &building, 200, config.fear_max);
        if (rc != C_OK) {
            fprintf(stderr, "Failed to initialize hunter: %s\n",
                    c_strerror(rc));

            /* Close any recorders opened before the failure. */
            for (int j = 0; j < i; j++) {
                recorder_close(&building.hunters[j]->recorder);
            }
            recorder_close(&ghost.recorder);
            building_cleanup(&building);
            return 1;
        }

        printf("Initialized hunter: %s in %s\n",
            hunter->name, hunter->room->name);
    }


    // TODO: run the drill: sequential, or threaded with --threaded.
    /* Keep running until the ghost and all hunters have exited. */
    bool simulation_running = true;

    while (simulation_running) {

        /* The ghost takes its turn first. */
        if (ghost.room != NULL) {
            ghost_turn(&ghost);
        }

        /* Each hunter takes one turn in crew order. */
        for (int i = 0; i < building.hunter_count; i++) {

            struct Hunter* hunter = building.hunters[i];

            if (hunter->room != NULL) {
                hunter_turn(hunter);
            }
        }

        /* Check whether anyone is still in the building. */
        simulation_running = (ghost.room != NULL);

        for (int i = 0; i < building.hunter_count; i++) {
            if (building.hunters[i]->room != NULL) {
                simulation_running = true;
            }
        }
    }

    // TODO: print the results.

    /* Close the ghost's recorder. */
    recorder_close(&ghost.recorder);

    /* Close every hunter's recorder. */
    for (int i = 0; i < building.hunter_count; i++) {
        recorder_close(&building.hunters[i]->recorder);
    }
    
    building_cleanup(&building);
}
