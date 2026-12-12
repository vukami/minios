/* B3. Dining philosophers:
 *   ./minios sync philo -n PHILOSOPHERS -m MEALS --strategy naive|ordered|waiter [--seed S]
 *
 * Philosopher i sits between fork i (left) and fork (i+1)%n (right).
 * Each fork is a csem_t with value 1 (free) or 0 (taken).
 *   naive:   left, then right. If everyone takes their left fork at the same
 *            time, everyone waits for a right fork that is never released:
 *            a deadlock. The watchdog notices and exits with status 2.
 *   ordered: lower fork number first. Breaks "circular wait": the last
 *            philosopher takes fork 0 before fork n-1, so the cycle cannot close.
 *   waiter:  a csem "table" lets at most n-1 philosophers try to eat. With one
 *            seat empty, at least one philosopher can always get both forks. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/clock.h"
#include "common/util.h"
#include "sync/csem.h"
#include "sync/sync_cmd.h"

enum strategy { NAIVE, ORDERED, WAITER };

static int n, meals;
static enum strategy strat;
static csem_t *forks;
static csem_t table;          /* waiter: n-1 seats */

/* State shown by the watchdog; all fields under state_lock. */
static pthread_mutex_t state_lock = PTHREAD_MUTEX_INITIALIZER;
static int *holds_first;      /* fork held while waiting for the second, or -1 */
static int *waits_for;        /* fork being waited for, or -1 */
static int *eaten;            /* meals eaten */
static double *longest_wait;  /* longest hungry -> eating time, seconds */
static long progress;         /* bumps on every meal; watchdog watches it */
static int finished;          /* philosophers that ate all their meals */

typedef struct {
    int id;
    rng_t rng;
} philo_t;

static void set_state(int id, int holds, int waits)
{
    pthread_mutex_lock(&state_lock);
    holds_first[id] = holds;
    waits_for[id] = waits;
    pthread_mutex_unlock(&state_lock);
}

static void *philosopher(void *arg)
{
    philo_t *p = arg;
    int left = p->id, right = (p->id + 1) % n;
    int first = left, second = right;
    if (strat == ORDERED && second < first) {
        first = right;   /* always lower number first */
        second = left;
    }
    for (int m = 0; m < meals; m++) {
        sleep_ms((int)rng_next(&p->rng, 5));            /* think 0-4 ms */
        double hungry = clock_elapsed();
        if (strat == WAITER)
            csem_wait(&table);                          /* ask the waiter for a seat */

        set_state(p->id, -1, first);
        csem_wait(&forks[first]);
        set_state(p->id, first, second);
        if (strat == NAIVE)
            sleep_ms(10); /* pause between forks: makes the deadlock show up quickly */
        csem_wait(&forks[second]);
        set_state(p->id, -1, -1);

        double waited = clock_elapsed() - hungry;
        sleep_ms(1 + (int)rng_next(&p->rng, 3));        /* eat 1-3 ms */

        csem_post(&forks[second]);
        csem_post(&forks[first]);
        if (strat == WAITER)
            csem_post(&table);

        pthread_mutex_lock(&state_lock);
        eaten[p->id]++;
        if (waited > longest_wait[p->id])
            longest_wait[p->id] = waited;
        progress++;
        pthread_mutex_unlock(&state_lock);
    }
    pthread_mutex_lock(&state_lock);
    finished++;
    pthread_mutex_unlock(&state_lock);
    return NULL;
}

/* Checks progress every 100 ms. No meal for 2 s while someone is still
 * hungry = deadlock suspected: print who holds what and exit with status 2. */
static void *watchdog(void *arg)
{
    (void)arg;
    long last = -1;
    double last_change = clock_elapsed();
    for (;;) {
        sleep_ms(100);
        pthread_mutex_lock(&state_lock);
        if (finished == n) {
            pthread_mutex_unlock(&state_lock);
            return NULL;
        }
        if (progress != last) {
            last = progress;
            last_change = clock_elapsed();
        } else if (clock_elapsed() - last_change >= 2.0) {
            printf("DEADLOCK suspected: no philosopher has eaten for 2 seconds\n");
            for (int i = 0; i < n; i++) {
                if (holds_first[i] >= 0)
                    printf("P%d holds fork %d and waits for fork %d\n", i, holds_first[i], waits_for[i]);
                else if (waits_for[i] >= 0)
                    printf("P%d holds nothing and waits for fork %d\n", i, waits_for[i]);
            }
            fflush(stdout);
            exit(2); /* the other threads are stuck; end the whole program */
        }
        pthread_mutex_unlock(&state_lock);
    }
}

int sync_philo(int argc, char *argv[])
{
    n = -1;
    meals = -1;
    const char *s = NULL;
    uint32_t seed = 1;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0)
            n = sync_int_arg(argc, argv, &i, "-n", 2);
        else if (strcmp(argv[i], "-m") == 0)
            meals = sync_int_arg(argc, argv, &i, "-m", 1);
        else if (strcmp(argv[i], "--strategy") == 0 && i + 1 < argc)
            s = argv[++i];
        else if (strcmp(argv[i], "--seed") == 0)
            seed = (uint32_t)sync_int_arg(argc, argv, &i, "--seed", 0);
        else
            die("unknown option '%s' (usage: sync philo -n N -m MEALS --strategy naive|ordered|waiter [--seed S])", argv[i]);
    }
    if (n < 0 || meals < 0 || s == NULL)
        die("usage: sync philo -n PHILOSOPHERS -m MEALS --strategy naive|ordered|waiter [--seed S]");
    if (strcmp(s, "naive") == 0)
        strat = NAIVE;
    else if (strcmp(s, "ordered") == 0)
        strat = ORDERED;
    else if (strcmp(s, "waiter") == 0)
        strat = WAITER;
    else
        die("unknown strategy '%s' (use naive, ordered or waiter)", s);
    if (n > SYNC_MAX_THREADS - 2)
        die("-n must be at most %d (philosophers + watchdog + main <= %d threads)", SYNC_MAX_THREADS - 2, SYNC_MAX_THREADS);

    forks = malloc(sizeof(csem_t) * (size_t)n);
    holds_first = malloc(sizeof(int) * (size_t)n);
    waits_for = malloc(sizeof(int) * (size_t)n);
    eaten = calloc((size_t)n, sizeof(int));
    longest_wait = calloc((size_t)n, sizeof(double));
    if (!forks || !holds_first || !waits_for || !eaten || !longest_wait)
        die("out of memory");
    for (int i = 0; i < n; i++) {
        csem_init(&forks[i], 1);
        holds_first[i] = waits_for[i] = -1;
    }
    csem_init(&table, n - 1);
    progress = 0;
    finished = 0;

    printf("strategy: %s, %d philosophers, %d meals each\n", s, n, meals);
    fflush(stdout);
    clock_elapsed();
    pthread_t tid[SYNC_MAX_THREADS], wd;
    philo_t ph[SYNC_MAX_THREADS];
    for (int i = 0; i < n; i++) {
        ph[i].id = i;
        rng_seed(&ph[i].rng, seed * 1000u + (uint32_t)i);
        pthread_create(&tid[i], NULL, philosopher, &ph[i]);
    }
    pthread_create(&wd, NULL, watchdog, NULL);
    for (int i = 0; i < n; i++)
        pthread_join(tid[i], NULL);
    pthread_join(wd, NULL);

    double worst = 0;
    int total = 0;
    for (int i = 0; i < n; i++) {
        printf("P%d ate %d meals, longest wait %.4f s\n", i, eaten[i], longest_wait[i]);
        total += eaten[i];
        if (longest_wait[i] > worst)
            worst = longest_wait[i];
    }
    printf("total meals %d/%d, longest wait overall %.4f s\n", total, n * meals, worst);
    printf("%s\n", total == n * meals ? "VERIFIED" : "FAILED");

    for (int i = 0; i < n; i++)
        csem_destroy(&forks[i]);
    csem_destroy(&table);
    free(forks);
    free(holds_first);
    free(waits_for);
    free(eaten);
    free(longest_wait);
    return total == n * meals ? 0 : 1;
}
