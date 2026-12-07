/* main.c: loads the building and crew, runs the drill (rounds, or one thread per
 * entity with --threaded), prints the results, and frees everything. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "defs.h"

/* Places the ghost, then every hunter at the entry, in crew order. */
static int place_everyone(struct Building *building, struct Ghost *ghost, int fear_max)
{
    int rc = ghost_init(ghost, building, TURN_BUDGET);
    for (int i = 0; rc == C_OK && i < building->hunter_count; i++)
        rc = hunter_init(building->hunters[i], building, TURN_BUDGET, fear_max);
    return rc;
}

/* Returns true while the ghost or any hunter is still in the building. */
static bool anyone_inside(const struct Building *building, const struct Ghost *ghost)
{
    if (ghost->room != NULL)
        return true;
    for (int i = 0; i < building->hunter_count; i++)
        if (building->hunters[i]->room != NULL)
            return true;
    return false;
}

/* Part A: runs rounds, the ghost then each hunter in crew order, until everyone has left. */
static void run_rounds(struct Building *building, struct Ghost *ghost)
{
    while (anyone_inside(building, ghost))
    {
        if (ghost->room != NULL)
            ghost_turn(ghost);

        for (int i = 0; i < building->hunter_count; i++)
        {
            struct Hunter *hunter = building->hunters[i];
            if (hunter->room != NULL)
                hunter_turn(hunter);
        }
    }
}

/* The ghost's thread: takes turns until the ghost leaves. The argument is the ghost. */
static void *ghost_thread(void *arg)
{
    struct Ghost *ghost = arg;
    while (ghost->room != NULL)
        ghost_turn(ghost);
    return NULL;
}

/* A hunter's thread: takes turns until the hunter leaves. The argument is the hunter. */
static void *hunter_thread(void *arg)
{
    struct Hunter *hunter = arg;
    while (hunter->room != NULL)
        hunter_turn(hunter);
    return NULL;
}

/* Part B: runs the ghost and every hunter on its own thread, and waits for all of them. */
static int run_threads(struct Building *building, struct Ghost *ghost)
{
    int thread_count = building->hunter_count + 1; // the ghost, then one per hunter
    pthread_t *threads = malloc(thread_count * sizeof(pthread_t));
    if (threads == NULL)
        return C_ERR_ALLOC;

    int rc = C_OK;
    int started = 0;
    while (started < thread_count && rc == C_OK)
    {
        int created;
        if (started == 0)
            created = pthread_create(&threads[started], NULL, ghost_thread, ghost);
        else
            created = pthread_create(&threads[started], NULL, hunter_thread, building->hunters[started - 1]);

        if (created == 0)
            started++;
        else
            rc = C_ERR_ALLOC;
    }

    for (int i = 0; i < started; i++)
        pthread_join(threads[i], NULL);
    free(threads);
    return rc;
}

/* Prints why each hunter left, the ghost the case board names (if any), and the actual ghost. */
static void print_results(const struct Building *building, const struct Ghost *ghost)
{
    printf("Results:\n");
    for (int i = 0; i < building->hunter_count; i++)
    {
        const struct Hunter *hunter = building->hunters[i];
        printf("  %s: %s\n", hunter->name, exit_reason_to_string(hunter->exit_reason));
    }

    enum GhostType identified;
    if (van_solved(building->van, &identified))
        printf("The case board identifies: %s\n", ghost_to_string(identified));
    else
        printf("The case board identifies: no ghost\n");
    printf("The actual ghost: %s\n", ghost_to_string(ghost->type));
}

/* Closes the ghost's recording and every hunter's recording. */
static void close_recordings(struct Building *building, struct Ghost *ghost)
{
    recorder_close(&ghost->recorder);
    for (int i = 0; i < building->hunter_count; i++)
        recorder_close(&building->hunters[i]->recorder);
}

/* Loads the building and crew, runs the drill, prints the results, and frees everything. */
int main(int argc, char *argv[])
{
    struct Config config;
    if (tools_parse_args(argc, argv, &config) != C_OK)
        return 1;

    struct Building building;
    int rc = building_load(&building, config.building);
    if (rc != C_OK)
    {
        fprintf(stderr, "%s: %s\n", config.building, c_strerror(rc));
        return 1;
    }

    rc = load_crew(&building, config.crew);
    if (rc != C_OK)
    {
        fprintf(stderr, "%s: %s\n", config.crew, c_strerror(rc));
        building_cleanup(&building);
        return 1;
    }

    struct Ghost ghost = {0}; // zeroed so that closing a recorder that never opened is safe
    rc = place_everyone(&building, &ghost, config.fear_max);
    if (rc != C_OK)
        fprintf(stderr, "Failed to place everyone: %s\n", c_strerror(rc));
    else
    {
        if (config.threaded)
            rc = run_threads(&building, &ghost);
        else
            run_rounds(&building, &ghost);

        if (rc != C_OK)
            fprintf(stderr, "Failed to start the threads: %s\n", c_strerror(rc));
        print_results(&building, &ghost);
    }

    close_recordings(&building, &ghost);
    building_cleanup(&building);
    return rc == C_OK ? 0 : 1;
}