#include "sched/sim.h"

#include <stdlib.h>

#include "common/util.h"

typedef struct {
    workload_t *w;
    const policy_t *pol;
    FILE *trace;
    int t;
    long next_seq;      /* incremented every time a process enters READY */
    pcb_t **ready;      /* the READY set (order does not matter; the policy picks) */
    int nready;
    pcb_t *running;     /* NULL when the CPU is free */
    int slice_used;     /* ticks the running process has run in this dispatch (RR quantum) */
    int switch_left;    /* idle ticks left in the current context switch */
    int last_ran;       /* pid that last used the CPU, -1 at the start */
    int finished;
} sim_t;

static void set_state(sim_t *s, pcb_t *p, proc_state to)
{
    if (s->trace)
        fprintf(s->trace, "t=%d P%d %s -> %s\n", s->t, p->pid, state_name(p->state), state_name(to));
    p->state = to;
}

/* Put p at the tail of READY: it gets a newer sequence number than everyone there. */
static void enter_ready(sim_t *s, pcb_t *p)
{
    set_state(s, p, READY);
    p->ready_seq = s->next_seq++;
    p->aging_ticks = 0;
    s->ready[s->nready++] = p;
}

static void remove_ready(sim_t *s, int i)
{
    s->ready[i] = s->ready[--s->nready];
}

/* Step 1: arrivals at t and I/O completions at t enter READY in increasing pid order. */
static void admit_arrivals_and_io(sim_t *s)
{
    for (int i = 0; i < s->w->n; i++) {
        pcb_t *p = &s->w->procs[i];
        if (p->state == NEW && p->arrival == s->t) {
            enter_ready(s, p);
        } else if (p->state == WAITING && p->io_done_at == s->t) {
            p->burst_idx++;                      /* move on to the next CPU burst */
            p->remaining = p->bursts[p->burst_idx];
            enter_ready(s, p);
        }
    }
}

/* Step 2: the running process may finish its burst, use up its quantum or be preempted. */
static void handle_running(sim_t *s)
{
    pcb_t *p = s->running;
    if (p == NULL || s->switch_left > 0)
        return;

    if (p->remaining == 0) {
        p->prio = p->prio_orig;                  /* aging boost ends with the CPU burst */
        s->running = NULL;
        if (p->burst_idx == p->nbursts - 1) {
            set_state(s, p, TERMINATED);
            p->completion = s->t;
            s->finished++;
        } else {
            p->burst_idx++;                      /* now in the I/O burst */
            p->io_done_at = s->t + p->bursts[p->burst_idx];
            set_state(s, p, WAITING);
        }
        return;
    }

    if (s->pol->quantum > 0 && s->slice_used >= s->pol->quantum) {
        s->running = NULL;
        enter_ready(s, p);                       /* quantum expired: tail of READY */
        return;
    }

    if (s->pol->preemptive && s->nready > 0) {
        int best = policy_pick_next(s->pol, s->ready, s->nready);
        if (s->pol->key(s->ready[best]) < s->pol->key(p)) {
            s->running = NULL;
            enter_ready(s, p);                   /* preempted: tail of READY */
        }
    }
}

/* Step 3: if the CPU is free, the policy chooses who runs next. */
static void dispatch(sim_t *s, int switch_cost, sim_result_t *res)
{
    if (s->running != NULL || s->nready == 0)
        return;
    int i = policy_pick_next(s->pol, s->ready, s->nready);
    pcb_t *p = s->ready[i];
    remove_ready(s, i);

    if (s->last_ran != -1 && s->last_ran != p->pid) {
        res->switches++;
        s->switch_left = switch_cost;
    }
    set_state(s, p, RUNNING);
    if (p->first_dispatch < 0)
        p->first_dispatch = s->t;
    s->running = p;
    s->slice_used = 0;
}

/* The CPU works for one tick [t, t+1); READY processes wait and age. */
static void execute_tick(sim_t *s, sim_result_t *res)
{
    int who = -1;
    if (s->running != NULL) {
        if (s->switch_left > 0) {
            s->switch_left--;                    /* switch overhead shows as IDLE */
        } else {
            s->running->remaining--;
            s->slice_used++;
            res->busy++;
            s->last_ran = who = s->running->pid;
        }
    }
    res->timeline[s->t] = who;

    for (int i = 0; i < s->nready; i++) {
        pcb_t *p = s->ready[i];
        p->waiting++;
        if (s->pol->aging > 0 && ++p->aging_ticks >= s->pol->aging) {
            if (p->prio > 0)
                p->prio--;
            p->aging_ticks = 0;
        }
    }
}

void sim_run(workload_t *w, const policy_t *pol, int switch_cost, FILE *trace, sim_result_t *res)
{
    workload_reset(w);

    /* Upper bound on the length of the run: the last arrival, then every burst back to back,
     * with at most one context switch after every executed tick. */
    long bound = 1, work = 0;
    for (int i = 0; i < w->n; i++) {
        if (w->procs[i].arrival > bound)
            bound = w->procs[i].arrival;
        for (int b = 0; b < w->procs[i].nbursts; b++)
            work += w->procs[i].bursts[b];
    }
    bound += work * (1 + (long)switch_cost);
    res->timeline = malloc((bound + 1) * sizeof(int));
    if (!res->timeline)
        die("out of memory");
    res->busy = res->switches = 0;

    sim_t s = {.w = w, .pol = pol, .trace = trace, .last_ran = -1};
    s.ready = malloc(w->n * sizeof(pcb_t *));
    if (!s.ready)
        die("out of memory");

    for (s.t = 0;; s.t++) {
        admit_arrivals_and_io(&s);
        handle_running(&s);
        dispatch(&s, switch_cost, res);
        if (s.finished == w->n)
            break;
        if (s.t >= bound)
            die("simulation did not finish (internal error)");
        execute_tick(&s, res);
    }
    res->end_time = s.t;
    free(s.ready);
}

void sim_result_free(sim_result_t *res)
{
    free(res->timeline);
    res->timeline = NULL;
}
