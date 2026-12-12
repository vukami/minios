/* B1. Race condition: ./minios sync race -t THREADS -n INCREMENTS [--unsafe]
 *
 * T threads each add 1 to a shared counter N times.
 * Safe mode: a mutex protects "counter++", so the total is always T*N.
 * Unsafe mode: no lock. counter++ is really three steps (load, add, store);
 * two threads can load the same old value, both add 1, both store, and one
 * increment is lost. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "common/clock.h"
#include "common/util.h"
#include "sync/sync_cmd.h"

static long counter;                 /* the shared counter */
static pthread_mutex_t counter_lock = PTHREAD_MUTEX_INITIALIZER;
static int increments;
static int unsafe;

static void *worker(void *arg)
{
    (void)arg;
    for (int i = 0; i < increments; i++) {
        if (unsafe) {
            /* Deliberate data race: load, add, store with no lock. volatile
             * stops the compiler from turning the loop into one big addition,
             * so the lost updates really happen. */
            volatile long *c = &counter;
            long v = *c;   /* load  */
            v = v + 1;     /* add   */
            *c = v;        /* store */
        } else {
            pthread_mutex_lock(&counter_lock);
            counter++;
            pthread_mutex_unlock(&counter_lock);
        }
    }
    return NULL;
}

int sync_race(int argc, char *argv[])
{
    int threads = -1;
    increments = -1;
    unsafe = 0;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0)
            threads = sync_int_arg(argc, argv, &i, "-t", 1);
        else if (strcmp(argv[i], "-n") == 0)
            increments = sync_int_arg(argc, argv, &i, "-n", 1);
        else if (strcmp(argv[i], "--unsafe") == 0)
            unsafe = 1;
        else
            die("unknown option '%s' (usage: sync race -t THREADS -n INCREMENTS [--unsafe])", argv[i]);
    }
    if (threads < 0 || increments < 0)
        die("usage: sync race -t THREADS -n INCREMENTS [--unsafe]");
    if (threads > SYNC_MAX_THREADS - 1)
        die("-t must be at most %d (limit of %d threads)", SYNC_MAX_THREADS - 1, SYNC_MAX_THREADS);

    pthread_t tid[SYNC_MAX_THREADS];
    counter = 0;
    double t0 = clock_elapsed();
    for (int i = 0; i < threads; i++)
        pthread_create(&tid[i], NULL, worker, NULL);
    for (int i = 0; i < threads; i++)
        pthread_join(tid[i], NULL);
    double t1 = clock_elapsed();

    long expected = (long)threads * increments;
    printf("mode:     %s\n", unsafe ? "unsafe (no lock)" : "safe (mutex)");
    printf("expected: %ld\n", expected);
    printf("actual:   %ld\n", counter);
    printf("lost:     %ld\n", expected - counter);
    printf("elapsed:  %.4f s\n", t1 - t0);
    return 0;
}
