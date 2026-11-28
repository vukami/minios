#ifndef SCHED_REPORT_H
#define SCHED_REPORT_H

#include "sched/sim.h"
#include "sched/workload.h"

typedef struct {
    double avg_turnaround;
    double avg_waiting;
    double avg_response;
    double utilization;   /* percent */
    double throughput;    /* processes per 100 ticks */
    int switches;
} summary_t;

void report_summary(const workload_t *w, const sim_result_t *r, summary_t *out);

void report_gantt(const sim_result_t *r);
void report_table(const workload_t *w);
void report_summary_lines(const summary_t *s);
void report_csv(const workload_t *w);

#endif
