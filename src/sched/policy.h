#ifndef SCHED_POLICY_H
#define SCHED_POLICY_H

#include "sched/pcb.h"

/*
 * A scheduling policy plugs into the single simulation loop in sim.c.
 * The loop never asks "which algorithm is this?"; it only calls these hooks.
 *
 *  key        - what the policy minimises when choosing from READY
 *               (smaller key runs first; ties: earlier into READY, then smaller pid)
 *  preemptive - if 1, a READY process with a strictly smaller key takes the CPU
 *  quantum    - if > 0, the running process leaves the CPU after this many ticks
 *  aging      - if > 0, a READY process gains one priority level every `aging` ticks
 */
typedef struct {
    const char *name;
    int (*key)(const pcb_t *p);
    int preemptive;
    int quantum;
    int aging;
} policy_t;

/* Fill *pol for an algorithm name. Returns 0 on success, -1 for an unknown name. */
int policy_lookup(const char *name, int quantum, int aging, policy_t *pol);

/* Index of the process to dispatch among ready[0..n-1] (n > 0). */
int policy_pick_next(const policy_t *pol, pcb_t **ready, int n);

#endif
