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

    rc = load_crew(&building, config.crew);
    if (rc != C_OK) {
        fprintf(stderr, "%s: %s\n", config.crew, c_strerror(rc));
        building_cleanup(&building);
        return 1;
    }
    printf("Loaded %d rooms and %d hunters\n", building.room_count, building.hunter_count);

    // TODO: place the ghost and the hunters.
    // TODO: run the drill: sequential, or threaded with --threaded.
    // TODO: print the results.

    building_cleanup(&building);
    return 0;
}
