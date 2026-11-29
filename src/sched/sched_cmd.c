#include "sched/sched_cmd.h"

#include <stdio.h>
#include <string.h>

#include "common/util.h"
#include "sched/policy.h"
#include "sched/report.h"
#include "sched/sim.h"
#include "sched/workload.h"

#define DEFAULT_QUANTUM 4

static const char *USAGE =
    "usage: ./minios sched -a fcfs|sjf|srtf|prio|rr [-q QUANTUM] [-c SWITCH_COST] [--aging N] "
    "[--trace] [--csv] FILE  |  ./minios sched --compare [-q QUANTUM] FILE";

static int option_value(int argc, char *argv[], int *i, const char *opt)
{
    if (*i + 1 >= argc)
        die("%s needs a value", opt);
    int v;
    if (parse_nonneg_int(argv[++*i], &v) != 0)
        die("%s must be a non-negative integer, got '%s'", opt, argv[*i]);
    return v;
}

static void run_compare(workload_t *w, int quantum, int switch_cost, int aging)
{
    static const char *algs[] = {"fcfs", "sjf", "srtf", "prio", "rr"};
    printf("%-6s %10s %10s %10s %12s %11s %9s\n", "Algo", "Avg TAT", "Avg Wait", "Avg Resp",
           "Util (%)", "Thru/100", "Switches");
    for (int i = 0; i < 5; i++) {
        policy_t pol;
        policy_lookup(algs[i], quantum, aging, &pol);
        sim_result_t r;
        sim_run(w, &pol, switch_cost, NULL, &r);
        summary_t s;
        report_summary(w, &r, &s);
        printf("%-6s %10.2f %10.2f %10.2f %12.2f %11.2f %9d\n", algs[i], s.avg_turnaround,
               s.avg_waiting, s.avg_response, s.utilization, s.throughput, s.switches);
        sim_result_free(&r);
    }
}

int sched_main(int argc, char *argv[])
{
    const char *alg = NULL, *file = NULL;
    int quantum = DEFAULT_QUANTUM, switch_cost = 0, aging = 0;
    int trace = 0, csv = 0, compare = 0;

    for (int i = 0; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-a") == 0) {
            if (i + 1 >= argc)
                die("-a needs an algorithm name");
            alg = argv[++i];
        } else if (strcmp(a, "-q") == 0) {
            quantum = option_value(argc, argv, &i, "-q");
            if (quantum == 0)
                die("-q must be at least 1");
        } else if (strcmp(a, "-c") == 0) {
            switch_cost = option_value(argc, argv, &i, "-c");
        } else if (strcmp(a, "--aging") == 0) {
            aging = option_value(argc, argv, &i, "--aging");
        } else if (strcmp(a, "--trace") == 0) {
            trace = 1;
        } else if (strcmp(a, "--csv") == 0) {
            csv = 1;
        } else if (strcmp(a, "--compare") == 0) {
            compare = 1;
        } else if (a[0] == '-') {
            die("unknown option '%s'. %s", a, USAGE);
        } else if (file == NULL) {
            file = a;
        } else {
            die("more than one input file given");
        }
    }
    if (file == NULL)
        die("missing input file. %s", USAGE);
    if (!compare && alg == NULL)
        die("missing -a ALGORITHM. %s", USAGE);

    /* Variant schedulers are due with the Final (brief §8.3). */
    if (alg && (strcmp(alg, "hrrn") == 0 || strcmp(alg, "lottery") == 0 || strcmp(alg, "mlfq") == 0)) {
        fprintf(stderr, "not implemented\n");
        return 1;
    }

    policy_t pol;
    if (alg && policy_lookup(alg, quantum, aging, &pol) != 0)
        die("unknown algorithm '%s' (use fcfs, sjf, srtf, prio or rr)", alg);

    workload_t w;
    workload_load(file, &w);

    if (compare) {
        run_compare(&w, quantum, switch_cost, aging);
        workload_free(&w);
        return 0;
    }

    sim_result_t r;
    sim_run(&w, &pol, switch_cost, (trace && !csv) ? stdout : NULL, &r);

    if (csv) {
        report_csv(&w);               /* --csv: only the CSV rows (used by hidden tests) */
    } else {
        summary_t s;
        report_summary(&w, &r, &s);
        printf("Gantt chart:\n");
        report_gantt(&r);
        printf("\n");
        report_table(&w);
        printf("\n");
        report_summary_lines(&s);
    }
    sim_result_free(&r);
    workload_free(&w);
    return 0;
}
