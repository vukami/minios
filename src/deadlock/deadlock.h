#ifndef DEADLOCK_DEADLOCK_H
#define DEADLOCK_DEADLOCK_H

/* Entry point of "./minios deadlock ...". argv starts after "deadlock". */
int deadlock_main(int argc, char *argv[]);
int deadlock_bank(const char *path);
int deadlock_detect(const char *path);

#define DL_MAXP 32   /* processes T0..T31 */
#define DL_MAXR 16   /* resource types    */

/* Small vector helpers over m resource types. */
int  vec_le(const int *a, const int *b, int m);          /* a <= b, element by element */
void vec_add(int *a, const int *b, int m);               /* a += b */
void vec_sub(int *a, const int *b, int m);               /* a -= b */
int  vec_sum(const int *a, int m);
int  vec_is_zero(const int *a, int m);
void vec_print(const char *label, const int *a, int m);  /* "label 1 2 3\n" */
void mat_print(const char *title, int a[][DL_MAXR], int n, int m);

/* Input reading shared by bank and detect.
 * The first non-comment line is "n m". Every other line starts with a keyword;
 * dl_read calls handle() with that keyword and the numbers that follow it. */
typedef struct {
    int n, m;
} dl_size_t;

/* m is the number of resource types, so the handler knows how many of v[] to use. */
typedef void (*dl_line_fn)(void *ctx, int lineno, const char *kw, int pid, const int *v, int m);

/* kw_with_pid[] lists keywords whose second token is a process name T<i>. */
void dl_read(const char *path, dl_size_t *sz, const char *const kw_plain[],
             const char *const kw_with_pid[], dl_line_fn handle, void *ctx);

#endif
