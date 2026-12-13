#include <stdio.h>
#include <string.h>

#include "sched/sched_cmd.h"
#include "sync/sync_cmd.h"
#include "deadlock/deadlock.h"
#include "variant/variant.h"

static void usage(void)
{
    fprintf(stderr, "usage: ./minios sched|mem|sync|deadlock|variant|run|fs ... (see README)\n");
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        usage();
        return 1;
    }
    const char *cmd = argv[1];
    if (strcmp(cmd, "sched") == 0)
        return sched_main(argc - 2, argv + 2);
    if (strcmp(cmd, "sync") == 0)
        return sync_main(argc - 2, argv + 2);
    if (strcmp(cmd, "deadlock") == 0)
        return deadlock_main(argc - 2, argv + 2);
    if (strcmp(cmd, "variant") == 0)
        return variant_main(argc - 2, argv + 2);

    /* Modules that come in later milestones. */
    if (strcmp(cmd, "mem") == 0 || strcmp(cmd, "run") == 0 || strcmp(cmd, "fs") == 0) {
        fprintf(stderr, "not implemented\n");
        return 1;
    }
    fprintf(stderr, "error: unknown command '%s'\n", cmd);
    return 1;
}
