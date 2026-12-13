/* Banker's algorithm (brief §6 C1): deadlock avoidance.
 *
 * Input file:
 *   n m                      processes and resource types
 *   TOTAL a b c ...          total instances of each resource type
 *   MAX   T<i> a b c ...     maximum claim of process i (one line per process)
 *   ALLOC T<i> a b c ...     current allocation of process i (one line per process)
 *   REQ   T<i> a b c ...     requests, handled in file order
 */
#include <stdio.h>
#include <string.h>

#include "common/util.h"
#include "deadlock/deadlock.h"

#define MAXREQ 256

typedef struct {
    int n, m;
    int total[DL_MAXR];
    int max[DL_MAXP][DL_MAXR];
    int alloc[DL_MAXP][DL_MAXR];
    int need[DL_MAXP][DL_MAXR];
    int avail[DL_MAXR];
    int have_total, have_max[DL_MAXP], have_alloc[DL_MAXP];
    int nreq, req_pid[MAXREQ], req[MAXREQ][DL_MAXR];
} bank_t;

static void on_line(void *ctx, int lineno, const char *kw, int pid, const int *v, int m)
{
    bank_t *b = ctx;
    size_t sz = m * sizeof(int);
    if (strcmp(kw, "TOTAL") == 0) {
        memcpy(b->total, v, sz);
        b->have_total = 1;
    } else if (strcmp(kw, "MAX") == 0) {
        memcpy(b->max[pid], v, sz);
        b->have_max[pid] = 1;
    } else if (strcmp(kw, "ALLOC") == 0) {
        memcpy(b->alloc[pid], v, sz);
        b->have_alloc[pid] = 1;
    } else { /* REQ */
        if (b->nreq == MAXREQ)
            die("line %d: more than %d requests", lineno, MAXREQ);
        b->req_pid[b->nreq] = pid;
        memcpy(b->req[b->nreq], v, sz);
        b->nreq++;
    }
}

/* Safety algorithm. Rule from the brief: repeatedly choose the LOWEST-numbered
 * unfinished process whose Need <= Work, so after every pick we start the scan
 * again from T0. Fills seq[] and returns 1 if every process can finish. */
static int is_safe(const bank_t *b, int seq[])
{
    int work[DL_MAXR], finish[DL_MAXP] = {0};
    memcpy(work, b->avail, b->m * sizeof(int));
    for (int done = 0; done < b->n; done++) {
        int pick = -1;
        for (int i = 0; i < b->n && pick < 0; i++)
            if (!finish[i] && vec_le(b->need[i], work, b->m))
                pick = i;
        if (pick < 0)
            return 0;                 /* nobody can finish with what is left */
        vec_add(work, b->alloc[pick], b->m);  /* it finishes and returns everything */
        finish[pick] = 1;
        seq[done] = pick;
    }
    return 1;
}

static void print_safety(const bank_t *b)
{
    int seq[DL_MAXP];
    if (is_safe(b, seq)) {
        fputs("Safe sequence:", stdout);
        for (int i = 0; i < b->n; i++)
            printf(" T%d", seq[i]);
        putchar('\n');
    } else {
        puts("UNSAFE");
    }
}

/* Handle one request. Returns the message printed after the arrow. */
static const char *handle_request(bank_t *b, int p, const int *r)
{
    int seq[DL_MAXP];
    if (!vec_le(r, b->need[p], b->m))
        return "DENIED: exceeds need";        /* asks for more than it declared */
    if (!vec_le(r, b->avail, b->m))
        return "WAIT: resources not available";
    /* Pretend to grant, then check whether the new state is still safe. */
    vec_sub(b->avail, r, b->m);
    vec_add(b->alloc[p], r, b->m);
    vec_sub(b->need[p], r, b->m);
    if (is_safe(b, seq))
        return "GRANTED";
    /* Unsafe: roll back, the state stays exactly as before. */
    vec_add(b->avail, r, b->m);
    vec_sub(b->alloc[p], r, b->m);
    vec_add(b->need[p], r, b->m);
    return "DENIED: unsafe state";
}

int deadlock_bank(const char *path)
{
    static bank_t b;
    memset(&b, 0, sizeof b);
    static const char *const plain[] = {"TOTAL", NULL};
    static const char *const with_pid[] = {"MAX", "ALLOC", "REQ", NULL};
    dl_size_t sz;
    dl_read(path, &sz, plain, with_pid, on_line, &b);
    b.n = sz.n;
    b.m = sz.m;

    if (!b.have_total)
        die("missing TOTAL line");
    for (int i = 0; i < b.n; i++) {
        if (!b.have_max[i] || !b.have_alloc[i])
            die("missing MAX or ALLOC line for T%d", i);
        if (!vec_le(b.alloc[i], b.max[i], b.m))
            die("T%d: allocation is larger than its maximum", i);
        memcpy(b.need[i], b.max[i], b.m * sizeof(int));
        vec_sub(b.need[i], b.alloc[i], b.m);       /* Need = Max - Allocation */
    }
    memcpy(b.avail, b.total, b.m * sizeof(int));
    for (int i = 0; i < b.n; i++)
        vec_sub(b.avail, b.alloc[i], b.m);         /* Available = Total - sum(Allocation) */
    for (int j = 0; j < b.m; j++)
        if (b.avail[j] < 0)
            die("allocations exceed TOTAL for resource %d", j);

    vec_print("Available:", b.avail, b.m);
    mat_print("Need", b.need, b.n, b.m);
    print_safety(&b);

    for (int k = 0; k < b.nreq; k++) {
        int p = b.req_pid[k];
        printf("REQ T%d", p);
        for (int j = 0; j < b.m; j++)
            printf(" %d", b.req[k][j]);
        const char *res = handle_request(&b, p, b.req[k]);
        printf(" -> %s\n", res);
        if (strcmp(res, "GRANTED") == 0) {
            vec_print("  Available:", b.avail, b.m);
            fputs("  ", stdout);
            print_safety(&b);
        }
    }
    return 0;
}
