#include "sched/policy.h"

#include <string.h>

/* FCFS and RR: every READY process has the same key, so only the tie rule
 * (earlier into READY, then smaller pid) decides. That is exactly FIFO order. */
static int key_fifo(const pcb_t *p)
{
    (void)p;
    return 0;
}

/* SJF and SRTF: length of the current CPU burst that is still left.
 * For SJF (non-preemptive) a READY process always has an untouched burst,
 * so this equals the length of its next CPU burst. */
static int key_remaining(const pcb_t *p)
{
    return p->remaining;
}

/* Priority: lower number = higher priority. */
static int key_priority(const pcb_t *p)
{
    return p->prio;
}

int policy_lookup(const char *name, int quantum, int aging, policy_t *pol)
{
    memset(pol, 0, sizeof *pol);
    pol->name = name;
    if (strcmp(name, "fcfs") == 0) {
        pol->key = key_fifo;
    } else if (strcmp(name, "sjf") == 0) {
        pol->key = key_remaining;
    } else if (strcmp(name, "srtf") == 0) {
        pol->key = key_remaining;
        pol->preemptive = 1;
    } else if (strcmp(name, "prio") == 0) {
        pol->key = key_priority;
        pol->preemptive = 1;
        pol->aging = aging;
    } else if (strcmp(name, "rr") == 0) {
        pol->key = key_fifo;
        pol->quantum = quantum;
    } else {
        return -1;
    }
    return 0;
}

/* Returns 1 if a should be dispatched before b. */
static int runs_before(const policy_t *pol, const pcb_t *a, const pcb_t *b)
{
    int ka = pol->key(a), kb = pol->key(b);
    if (ka != kb)
        return ka < kb;
    if (a->ready_seq != b->ready_seq)
        return a->ready_seq < b->ready_seq;
    return a->pid < b->pid;
}

int policy_pick_next(const policy_t *pol, pcb_t **ready, int n)
{
    int best = 0;
    for (int i = 1; i < n; i++)
        if (runs_before(pol, ready[i], ready[best]))
            best = i;
    return best;
}
