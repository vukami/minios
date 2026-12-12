/* B4 (variant, §8.4). Sleeping barber:
 *   ./minios sync barber -c CHAIRS -n CUSTOMERS [--seed S]
 *
 * One barber thread, one thread per customer. Shared state under `lock`:
 *   queue  - ids of the customers sitting in the waiting chairs (FIFO)
 *   waiting = number of people in the queue (0..CHAIRS)
 * Semaphores (csem_t):
 *   customers  - counts customers who sat down. The barber sleeps on it.
 *   done[id]   - one per customer, starts at 0. The customer sleeps on it
 *                until the barber has finished their haircut.
 *   live       - at most LIVE customer threads exist at once (64-thread rule).
 *
 * Why no customer is ever lost: a customer first takes a chair (under the lock),
 * THEN posts `customers`. csem_post is counted, so even if the barber is not yet
 * asleep, the post is remembered and his next csem_wait passes at once.
 * This is the "lost wakeup" that a plain "is the barber asleep?" check gets wrong. */
#include <assert.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/clock.h"
#include "common/util.h"
#include "sync/csem.h"
#include "sync/sync_cmd.h"

#define LIVE 60 /* customer threads alive at once; + barber + arrivals + main = 63 */

enum cstate { ARRIVING, WAITING, IN_CHAIR, SERVED, TURNED_AWAY };

static int chairs, ncust;
static uint32_t seed;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; /* protects everything below */
static int *queue;         /* circular FIFO of customer ids, size CHAIRS */
static int qhead, waiting; /* waiting = customers in the waiting chairs */
static enum cstate *state; /* state of each customer */
static int served, turned_away, max_waiting;
static int closed;         /* set by main when every customer is done */

static csem_t customers;   /* barber sleeps here until someone sits down */
static csem_t *done;       /* done[id]: customer sleeps until the haircut ends */
static csem_t live;        /* limits live customer threads */

/* Called with `lock` held, so log lines appear in the same order as the
 * state changes they describe. */
static void log_locked(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    printf("[%.4f] ", clock_elapsed());
    vprintf(fmt, ap);
    printf(" (waiting=%d/%d)\n", waiting, chairs);
    va_end(ap);
}

static void check_invariants_locked(void)
{
    assert(waiting >= 0 && waiting <= chairs);         /* never more than CHAIRS waiting */
    assert(served + turned_away <= ncust);
    if (waiting > max_waiting)
        max_waiting = waiting;
}

static void *barber(void *arg)
{
    rng_t rng;
    rng_seed(&rng, *(uint32_t *)arg);
    for (;;) {
        pthread_mutex_lock(&lock);
        if (waiting == 0 && !closed)
            log_locked("barber sleeps");
        pthread_mutex_unlock(&lock);

        csem_wait(&customers);              /* sleep until a customer sits down */

        pthread_mutex_lock(&lock);
        if (waiting == 0) {
            /* Woken without a customer: only main does that, after the last one. */
            assert(closed);
            pthread_mutex_unlock(&lock);
            break;
        }
        int id = queue[qhead];              /* first in line */
        qhead = (qhead + 1) % chairs;
        waiting--;
        assert(state[id] == WAITING);       /* never cut without a customer */
        state[id] = IN_CHAIR;
        log_locked("barber cuts C%d", id);
        check_invariants_locked();
        pthread_mutex_unlock(&lock);

        sleep_ms(2 + (int)rng_next(&rng, 4)); /* the haircut: 2-5 ms, no lock held */

        pthread_mutex_lock(&lock);
        assert(state[id] == IN_CHAIR);
        state[id] = SERVED;
        served++;
        log_locked("barber finished C%d", id);
        check_invariants_locked();
        pthread_mutex_unlock(&lock);
        csem_post(&done[id]);               /* let the customer leave */
    }
    return NULL;
}

static void *customer(void *arg)
{
    int id = (int)(long)arg;
    pthread_mutex_lock(&lock);
    assert(state[id] == ARRIVING);
    if (waiting < chairs) {
        /* Take a chair: join the end of the queue. */
        queue[(qhead + waiting) % chairs] = id;
        waiting++;
        state[id] = WAITING;
        log_locked("C%d sits down", id);
        check_invariants_locked();
        pthread_mutex_unlock(&lock);

        csem_post(&customers);  /* wake the barber (or let his next wait pass) */
        csem_wait(&done[id]);   /* sleep until my haircut is finished */

        pthread_mutex_lock(&lock);
        assert(state[id] == SERVED);
        log_locked("C%d leaves with a haircut", id);
        pthread_mutex_unlock(&lock);
    } else {
        /* All chairs taken: leave at once. */
        state[id] = TURNED_AWAY;
        turned_away++;
        log_locked("C%d finds no free chair and leaves", id);
        check_invariants_locked();
        pthread_mutex_unlock(&lock);
    }
    csem_post(&live);
    return NULL;
}

int sync_barber(int argc, char *argv[])
{
    chairs = -1;
    ncust = -1;
    seed = 1;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-c") == 0)
            chairs = sync_int_arg(argc, argv, &i, "-c", 1);
        else if (strcmp(argv[i], "-n") == 0)
            ncust = sync_int_arg(argc, argv, &i, "-n", 1);
        else if (strcmp(argv[i], "--seed") == 0)
            seed = (uint32_t)sync_int_arg(argc, argv, &i, "--seed", 0);
        else
            die("unknown option '%s' (usage: sync barber -c CHAIRS -n CUSTOMERS [--seed S])", argv[i]);
    }
    if (chairs < 0 || ncust < 0)
        die("usage: sync barber -c CHAIRS -n CUSTOMERS [--seed S]");
    if (ncust > 100000)
        die("-n must be at most 100000");

    queue = malloc(sizeof(int) * (size_t)chairs);
    state = calloc((size_t)ncust + 1, sizeof(enum cstate));
    done = malloc(sizeof(csem_t) * ((size_t)ncust + 1));
    pthread_t *tid = malloc(sizeof(pthread_t) * ((size_t)ncust + 1));
    if (!queue || !state || !done || !tid)
        die("out of memory");
    for (int i = 1; i <= ncust; i++)
        csem_init(&done[i], 0);
    csem_init(&customers, 0);
    csem_init(&live, LIVE);
    qhead = waiting = served = turned_away = max_waiting = closed = 0;

    printf("sleeping barber: %d chairs, %d customers, seed %u\n", chairs, ncust, seed);
    fflush(stdout);
    clock_elapsed();
    pthread_t bt;
    uint32_t bseed = seed * 1000u;
    pthread_create(&bt, NULL, barber, &bseed);

    /* Main thread is the door: customers arrive at random intervals (0-3 ms). */
    rng_t rng;
    rng_seed(&rng, seed);
    for (int i = 1; i <= ncust; i++) {
        sleep_ms((int)rng_next(&rng, 4));
        csem_wait(&live);              /* keep within the thread limit */
        pthread_create(&tid[i], NULL, customer, (void *)(long)i);
    }
    for (int i = 1; i <= ncust; i++)
        pthread_join(tid[i], NULL);

    /* Every customer is served or gone: tell the barber to go home. */
    pthread_mutex_lock(&lock);
    closed = 1;
    pthread_mutex_unlock(&lock);
    csem_post(&customers);
    pthread_join(bt, NULL);

    assert(waiting == 0);
    assert(served + turned_away == ncust);   /* served + turned away = CUSTOMERS */
    printf("served %d, turned away %d, total %d/%d, most waiting at once %d/%d\n",
           served, turned_away, served + turned_away, ncust, max_waiting, chairs);
    printf("VERIFIED\n");

    for (int i = 1; i <= ncust; i++)
        csem_destroy(&done[i]);
    csem_destroy(&customers);
    csem_destroy(&live);
    free(queue);
    free(state);
    free(done);
    free(tid);
    return 0;
}
