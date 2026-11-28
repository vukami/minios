#include "sched/workload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/util.h"

const char *state_name(proc_state s)
{
    static const char *names[] = {"NEW", "READY", "RUNNING", "WAITING", "TERMINATED"};
    return names[s];
}

static int cmp_pid(const void *a, const void *b)
{
    const pcb_t *x = a, *y = b;
    return (x->pid > y->pid) - (x->pid < y->pid);
}

/* Parse one non-comment line: "P<n> arrival priority burst burst ..." */
static void parse_line(char *line, int lineno, pcb_t *p)
{
    char *tok = strtok(line, " \t\r\n");
    if (tok[0] != 'P' || parse_nonneg_int(tok + 1, &p->pid) != 0)
        die("line %d: bad pid '%s' (expected P<number>)", lineno, tok);

    char *arr = strtok(NULL, " \t\r\n");
    char *pri = strtok(NULL, " \t\r\n");
    if (!arr || !pri || parse_nonneg_int(arr, &p->arrival) != 0 ||
        parse_nonneg_int(pri, &p->prio_orig) != 0)
        die("line %d: bad arrival or priority", lineno);

    int cap = 8, n = 0;
    p->bursts = malloc(cap * sizeof(int));
    if (!p->bursts)
        die("out of memory");
    char *b;
    while ((b = strtok(NULL, " \t\r\n")) != NULL) {
        int v;
        if (parse_nonneg_int(b, &v) != 0 || v == 0)
            die("line %d: bad burst '%s' (bursts must be positive integers)", lineno, b);
        if (n == cap) {
            cap *= 2;
            p->bursts = realloc(p->bursts, cap * sizeof(int));
            if (!p->bursts)
                die("out of memory");
        }
        p->bursts[n++] = v;
    }
    if (n == 0 || n % 2 == 0)
        die("line %d: bursts must alternate CPU and I/O, starting and ending with CPU", lineno);
    p->nbursts = n;
}

void workload_load(const char *path, workload_t *w)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die("cannot open '%s'", path);

    int cap = 8;
    w->n = 0;
    w->procs = malloc(cap * sizeof(pcb_t));
    if (!w->procs)
        die("out of memory");

    char line[4096];
    int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *s = line + strspn(line, " \t");
        if (*s == '#' || *s == '\n' || *s == '\r' || *s == '\0')
            continue; /* comment or empty line */
        if (w->n == cap) {
            cap *= 2;
            w->procs = realloc(w->procs, cap * sizeof(pcb_t));
            if (!w->procs)
                die("out of memory");
        }
        memset(&w->procs[w->n], 0, sizeof(pcb_t));
        parse_line(s, lineno, &w->procs[w->n]);
        w->n++;
    }
    fclose(f);

    if (w->n == 0)
        die("'%s' contains no processes", path);
    qsort(w->procs, w->n, sizeof(pcb_t), cmp_pid);
    for (int i = 1; i < w->n; i++)
        if (w->procs[i].pid == w->procs[i - 1].pid)
            die("duplicate pid P%d", w->procs[i].pid);
    workload_reset(w);
}

void workload_reset(workload_t *w)
{
    for (int i = 0; i < w->n; i++) {
        pcb_t *p = &w->procs[i];
        p->prio = p->prio_orig;
        p->burst_idx = 0;
        p->remaining = p->bursts[0];
        p->state = NEW;
        p->ready_seq = 0;
        p->io_done_at = 0;
        p->aging_ticks = 0;
        p->first_dispatch = -1;
        p->completion = 0;
        p->waiting = 0;
    }
}

void workload_free(workload_t *w)
{
    for (int i = 0; i < w->n; i++)
        free(w->procs[i].bursts);
    free(w->procs);
    w->procs = NULL;
    w->n = 0;
}
