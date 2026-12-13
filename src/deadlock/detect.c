/* Deadlock detection and recovery (brief §6 C2), several instances per resource type.
 *
 * Input file:
 *   n m                      processes and resource types
 *   AVAIL a b c ...          free instances of each resource type
 *   ALLOC   T<i> a b c ...   what process i holds (one line per process)
 *   REQUEST T<i> a b c ...   what process i is waiting for (one line per process)
 *
 * Recovery: while a deadlock exists, terminate the deadlocked process holding the
 * fewest resources in total (ties: higher pid), give its resources back to
 * Available and run detection again.
 */
#include <stdio.h>
#include <string.h>

#include "common/util.h"
#include "deadlock/deadlock.h"

typedef struct {
    int n, m;
    int avail[DL_MAXR];
    int alloc[DL_MAXP][DL_MAXR];
    int request[DL_MAXP][DL_MAXR];
    int killed[DL_MAXP];
    int have_avail, have_alloc[DL_MAXP], have_req[DL_MAXP];
} det_t;

static void on_line(void *ctx, int lineno, const char *kw, int pid, const int *v, int m)
{
    (void)lineno;
    det_t *d = ctx;
    size_t sz = m * sizeof(int);
    if (strcmp(kw, "AVAIL") == 0) {
        memcpy(d->avail, v, sz);
        d->have_avail = 1;
    } else if (strcmp(kw, "ALLOC") == 0) {
        memcpy(d->alloc[pid], v, sz);
        d->have_alloc[pid] = 1;
    } else { /* REQUEST */
        memcpy(d->request[pid], v, sz);
        d->have_req[pid] = 1;
    }
}

/* Detection algorithm. A process that holds nothing cannot be part of a deadlock,
 * so it starts as finished. Then, like the Banker's safety check but with
 * Request instead of Need: repeatedly take the lowest-numbered unfinished process
 * whose Request <= Work, assume it finishes and returns its allocation.
 * Whoever is left unfinished is deadlocked. Returns how many are deadlocked. */
static int detect(const det_t *d, int deadlocked[], int order[], int *norder)
{
    int work[DL_MAXR], finish[DL_MAXP];
    memcpy(work, d->avail, d->m * sizeof(int));
    for (int i = 0; i < d->n; i++)
        finish[i] = d->killed[i] || vec_is_zero(d->alloc[i], d->m);
    *norder = 0;
    for (;;) {
        int pick = -1;
        for (int i = 0; i < d->n && pick < 0; i++)
            if (!finish[i] && vec_le(d->request[i], work, d->m))
                pick = i;
        if (pick < 0)
            break;
        vec_add(work, d->alloc[pick], d->m);
        finish[pick] = 1;
        order[(*norder)++] = pick;
    }
    int k = 0;
    for (int i = 0; i < d->n; i++)
        if (!finish[i])
            deadlocked[k++] = i;
    return k;
}

static void print_list(const char *label, const int *pids, int k)
{
    fputs(label, stdout);
    if (k == 0)
        fputs(" -", stdout);
    for (int i = 0; i < k; i++)
        printf(" T%d", pids[i]);
    putchar('\n');
}

int deadlock_detect(const char *path)
{
    static det_t d;
    memset(&d, 0, sizeof d);
    static const char *const plain[] = {"AVAIL", NULL};
    static const char *const with_pid[] = {"ALLOC", "REQUEST", NULL};
    dl_size_t sz;
    dl_read(path, &sz, plain, with_pid, on_line, &d);
    d.n = sz.n;
    d.m = sz.m;
    if (!d.have_avail)
        die("missing AVAIL line");
    for (int i = 0; i < d.n; i++)
        if (!d.have_alloc[i] || !d.have_req[i])
            die("missing ALLOC or REQUEST line for T%d", i);

    for (int step = 1;; step++) {
        int dead[DL_MAXP], order[DL_MAXP], norder;
        printf("Detection %d:\n", step);
        vec_print("  Available:", d.avail, d.m);
        int k = detect(&d, dead, order, &norder);
        print_list("  Can finish:", order, norder);
        if (k == 0) {
            puts("  NO DEADLOCK");
            return 0;
        }
        print_list("  DEADLOCKED:", dead, k);

        /* Victim: fewest resources held in total; on a tie the higher pid. */
        int victim = dead[0];
        for (int i = 1; i < k; i++) {
            int p = dead[i];
            if (vec_sum(d.alloc[p], d.m) <= vec_sum(d.alloc[victim], d.m))
                victim = p;   /* dead[] is in increasing pid order, so <= prefers the higher pid */
        }
        printf("  Recovery: terminate T%d (holds %d resources),", victim, vec_sum(d.alloc[victim], d.m));
        vec_print(" releases", d.alloc[victim], d.m);
        vec_add(d.avail, d.alloc[victim], d.m);
        memset(d.alloc[victim], 0, sizeof d.alloc[victim]);
        memset(d.request[victim], 0, sizeof d.request[victim]);
        d.killed[victim] = 1;
    }
}
