#include "deadlock/deadlock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/util.h"

int deadlock_main(int argc, char *argv[])
{
    if (argc != 2)
        die("usage: ./minios deadlock bank|detect FILE");
    if (strcmp(argv[0], "bank") == 0)
        return deadlock_bank(argv[1]);
    if (strcmp(argv[0], "detect") == 0) {
        fprintf(stderr, "not implemented\n");   /* C2 comes in the next commit */
        return 1;
    }
    die("unknown deadlock command '%s' (use bank or detect)", argv[0]);
    return 1;
}

int vec_le(const int *a, const int *b, int m)
{
    for (int j = 0; j < m; j++)
        if (a[j] > b[j])
            return 0;
    return 1;
}

void vec_add(int *a, const int *b, int m)
{
    for (int j = 0; j < m; j++)
        a[j] += b[j];
}

void vec_sub(int *a, const int *b, int m)
{
    for (int j = 0; j < m; j++)
        a[j] -= b[j];
}

int vec_sum(const int *a, int m)
{
    int s = 0;
    for (int j = 0; j < m; j++)
        s += a[j];
    return s;
}

int vec_is_zero(const int *a, int m)
{
    return vec_sum(a, m) == 0;
}

void vec_print(const char *label, const int *a, int m)
{
    fputs(label, stdout);
    for (int j = 0; j < m; j++)
        printf(" %d", a[j]);
    putchar('\n');
}

void mat_print(const char *title, int a[][DL_MAXR], int n, int m)
{
    printf("%s:\n", title);
    for (int i = 0; i < n; i++) {
        char label[16];
        snprintf(label, sizeof label, "  T%d", i);
        vec_print(label, a[i], m);
    }
}

static int in_list(const char *kw, const char *const list[])
{
    for (int i = 0; list[i] != NULL; i++)
        if (strcmp(kw, list[i]) == 0)
            return 1;
    return 0;
}

/* Parse "T<i>" with 0 <= i < n. */
static int parse_pid(const char *tok, int n, int lineno)
{
    int pid;
    if (tok == NULL || tok[0] != 'T' || parse_nonneg_int(tok + 1, &pid) != 0 || pid >= n)
        die("line %d: bad process name '%s' (expected T0..T%d)", lineno, tok ? tok : "", n - 1);
    return pid;
}

void dl_read(const char *path, dl_size_t *sz, const char *const kw_plain[],
             const char *const kw_with_pid[], dl_line_fn handle, void *ctx)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die("cannot open '%s'", path);
    char line[1024];
    int lineno = 0, have_size = 0;
    sz->n = sz->m = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *tok = strtok(line, " \t\r\n");
        if (tok == NULL || tok[0] == '#')
            continue;
        if (!have_size) {
            char *t2 = strtok(NULL, " \t\r\n");
            if (parse_nonneg_int(tok, &sz->n) != 0 || t2 == NULL ||
                parse_nonneg_int(t2, &sz->m) != 0 || strtok(NULL, " \t\r\n") != NULL)
                die("line %d: first line must be \"<processes> <resource types>\"", lineno);
            if (sz->n < 1 || sz->n > DL_MAXP || sz->m < 1 || sz->m > DL_MAXR)
                die("line %d: need 1..%d processes and 1..%d resource types", lineno, DL_MAXP, DL_MAXR);
            have_size = 1;
            continue;
        }
        const char *kw = tok;
        int pid = -1;
        if (in_list(kw, kw_with_pid))
            pid = parse_pid(strtok(NULL, " \t\r\n"), sz->n, lineno);
        else if (!in_list(kw, kw_plain))
            die("line %d: unknown keyword '%s'", lineno, kw);
        int v[DL_MAXR], k = 0;
        char *num;
        while ((num = strtok(NULL, " \t\r\n")) != NULL) {
            if (k == sz->m)
                die("line %d: more than %d numbers", lineno, sz->m);
            if (parse_nonneg_int(num, &v[k]) != 0)
                die("line %d: bad number '%s'", lineno, num);
            k++;
        }
        if (k != sz->m)
            die("line %d: expected %d numbers, got %d", lineno, sz->m, k);
        handle(ctx, lineno, kw, pid, v, sz->m);
    }
    fclose(f);
    if (!have_size)
        die("'%s' is empty", path);
}
