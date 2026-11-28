#ifndef SCHED_WORKLOAD_H
#define SCHED_WORKLOAD_H

#include "sched/pcb.h"

typedef struct {
    pcb_t *procs;   /* sorted by pid */
    int n;
} workload_t;

/* Read a workload file (format of brief §4 A1). Exits with status 1 on any error. */
void workload_load(const char *path, workload_t *w);

/* Reset every process to its initial state so the same workload can be run again. */
void workload_reset(workload_t *w);

void workload_free(workload_t *w);

#endif
