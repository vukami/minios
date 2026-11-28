#ifndef SCHED_PCB_H
#define SCHED_PCB_H

typedef enum { NEW, READY, RUNNING, WAITING, TERMINATED } proc_state;

/* Process control block: everything the simulator knows about one process. */
typedef struct {
    int pid;            /* number after the 'P' in the input, e.g. 3 for P3 */
    int arrival;
    int prio_orig;      /* priority from the input (lower number = higher priority) */
    int prio;           /* current priority, lowered by aging */
    int *bursts;        /* CPU, I/O, CPU, ..., CPU */
    int nbursts;        /* always odd */
    int burst_idx;      /* index of the current burst */
    int remaining;      /* ticks left in the current burst */
    proc_state state;

    long ready_seq;     /* order of entry into READY: tie-break for "earlier into READY" */
    int io_done_at;     /* tick at which the current I/O burst ends */
    int aging_ticks;    /* ticks waited in READY since the last aging step */

    /* timestamps and counters for the metrics */
    int first_dispatch; /* -1 until the process runs for the first time */
    int completion;
    int waiting;        /* total ticks spent in READY */
} pcb_t;

const char *state_name(proc_state s);

#endif
