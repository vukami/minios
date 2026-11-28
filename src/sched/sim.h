#ifndef SCHED_SIM_H
#define SCHED_SIM_H

#include <stdio.h>

#include "sched/policy.h"
#include "sched/workload.h"

typedef struct {
    int *timeline;   /* timeline[t] = pid running in [t, t+1), or -1 for IDLE */
    int end_time;    /* tick at which the last process terminated */
    int busy;        /* ticks in which a process ran */
    int switches;    /* number of context switches */
} sim_result_t;

/*
 * Run one simulation of the workload under the policy.
 * switch_cost: idle ticks charged for every context switch (-c).
 * trace: if not NULL, every state transition is printed there ("t=5 P2 READY -> RUNNING").
 */
void sim_run(workload_t *w, const policy_t *pol, int switch_cost, FILE *trace, sim_result_t *res);

void sim_result_free(sim_result_t *res);

#endif
