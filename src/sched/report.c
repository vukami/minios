#include "sched/report.h"

#include <stdio.h>

/* turnaround = completion - arrival; waiting = ticks in READY; response = first dispatch - arrival */
static int turnaround(const pcb_t *p) { return p->completion - p->arrival; }
static int response(const pcb_t *p) { return p->first_dispatch - p->arrival; }

void report_summary(const workload_t *w, const sim_result_t *r, summary_t *out)
{
    long tt = 0, wt = 0, rt = 0;
    for (int i = 0; i < w->n; i++) {
        tt += turnaround(&w->procs[i]);
        wt += w->procs[i].waiting;
        rt += response(&w->procs[i]);
    }
    out->avg_turnaround = (double)tt / w->n;
    out->avg_waiting = (double)wt / w->n;
    out->avg_response = (double)rt / w->n;
    out->utilization = r->end_time > 0 ? 100.0 * r->busy / r->end_time : 0.0;
    out->throughput = r->end_time > 0 ? 100.0 * w->n / r->end_time : 0.0;
    out->switches = r->switches;
}

/* Gantt chart: consecutive ticks with the same owner form one segment. */
void report_gantt(const sim_result_t *r)
{
    printf("|");
    int start = 0;
    for (int t = 1; t <= r->end_time; t++) {
        if (t == r->end_time || r->timeline[t] != r->timeline[start]) {
            if (r->timeline[start] < 0)
                printf(" IDLE %d-%d |", start, t);
            else
                printf(" P%d %d-%d |", r->timeline[start], start, t);
            start = t;
        }
    }
    printf("\n");
}

void report_table(const workload_t *w)
{
    printf("%-6s %8s %11s %11s %8s %9s\n", "PID", "Arrival", "Completion", "Turnaround", "Waiting",
           "Response");
    for (int i = 0; i < w->n; i++) {
        const pcb_t *p = &w->procs[i];
        printf("P%-5d %8d %11d %11d %8d %9d\n", p->pid, p->arrival, p->completion, turnaround(p),
               p->waiting, response(p));
    }
}

void report_summary_lines(const summary_t *s)
{
    printf("Average turnaround: %.2f\n", s->avg_turnaround);
    printf("Average waiting:    %.2f\n", s->avg_waiting);
    printf("Average response:   %.2f\n", s->avg_response);
    printf("CPU utilization:    %.2f%%\n", s->utilization);
    printf("Throughput:         %.2f processes per 100 ticks\n", s->throughput);
    printf("Context switches:   %d\n", s->switches);
}

void report_csv(const workload_t *w)
{
    printf("pid,arrival,completion,turnaround,waiting,response\n");
    for (int i = 0; i < w->n; i++) {
        const pcb_t *p = &w->procs[i];
        printf("P%d,%d,%d,%d,%d,%d\n", p->pid, p->arrival, p->completion, turnaround(p), p->waiting,
               response(p));
    }
}
