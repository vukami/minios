#include "sync/sync_cmd.h"

#include <stdio.h>
#include <string.h>

#include "common/util.h"

int sync_int_arg(int argc, char *argv[], int *i, const char *opt, int min)
{
    int v;
    if (*i + 1 >= argc)
        die("%s needs a value", opt);
    if (parse_nonneg_int(argv[*i + 1], &v) != 0 || v < min)
        die("%s must be an integer >= %d, got '%s'", opt, min, argv[*i + 1]);
    (*i)++;
    return v;
}

int sync_main(int argc, char *argv[])
{
    if (argc < 1)
        die("usage: ./minios sync race|pc|philo|barber ... (see README)");
    const char *p = argv[0];
    if (strcmp(p, "race") == 0)
        return sync_race(argc - 1, argv + 1);
    if (strcmp(p, "pc") == 0)
        return sync_pc(argc - 1, argv + 1);
    if (strcmp(p, "philo") == 0)
        return sync_philo(argc - 1, argv + 1);
    /* Not built yet in this milestone. */
    if (strcmp(p, "barber") == 0) {
        fprintf(stderr, "not implemented\n");
        return 1;
    }
    /* Variant problems that are not mine (brief §3). */
    if (strcmp(p, "rw") == 0 || strcmp(p, "smokers") == 0) {
        fprintf(stderr, "not implemented\n");
        return 1;
    }
    die("unknown sync problem '%s' (use race, pc, philo or barber)", p);
    return 1;
}
