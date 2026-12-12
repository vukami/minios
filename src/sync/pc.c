/* B2. Bounded buffer: ./minios sync pc -p PRODUCERS -c CONSUMERS -b BUFFER -n ITEMS [--seed S]
 *
 * Three synchronisation objects:
 *   empty  (csem, starts at B) = free slots. A producer waits on it before putting.
 *   full   (csem, starts at 0) = filled slots. A consumer waits on it before taking.
 *   lock   (mutex)             = protects the buffer indices and count.
 * Order matters: wait on the semaphore FIRST, then take the mutex. The other way
 * round, a producer could sleep on a full buffer while holding the mutex, and no
 * consumer could ever get in to empty it (deadlock). */
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/clock.h"
#include "common/util.h"
#include "sync/csem.h"
#include "sync/sync_cmd.h"

static int *buf;          /* circular buffer of size B */
static int bsize;         /* B */
static int in, out;       /* next slot to put into / take from */
static int count;         /* items in the buffer now: 0..B */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static csem_t empty, full;

static int nitems;        /* N */
static int next_item;     /* next item number a producer will make (1..N); under lock */
static int takes_claimed; /* how many takes consumers have claimed (0..N); under lock */
static int *seen;         /* seen[i] = how many times item i was consumed; under lock */
static long checksum;     /* sum of consumed items; under lock */
static uint32_t seed;

typedef struct {
    int id;   /* 1-based, for the log */
    rng_t rng;
} worker_t;

static void *producer(void *arg)
{
    worker_t *w = arg;
    for (;;) {
        /* Claim the next item number. Producers share the numbers 1..N. */
        pthread_mutex_lock(&lock);
        int item = next_item <= nitems ? next_item++ : 0;
        pthread_mutex_unlock(&lock);
        if (item == 0)
            break;                        /* all N items are made */

        sleep_ms((int)rng_next(&w->rng, 3)); /* "make" the item: 0-2 ms */

        csem_wait(&empty);                /* wait for a free slot */
        pthread_mutex_lock(&lock);
        buf[in] = item;
        in = (in + 1) % bsize;
        count++;
        assert(count >= 0 && count <= bsize);
        printf("[%.4f] P%d put item %d (count=%d/%d)\n", clock_elapsed(), w->id, item, count, bsize);
        pthread_mutex_unlock(&lock);
        csem_post(&full);                 /* one more filled slot */
    }
    return NULL;
}

static void *consumer(void *arg)
{
    worker_t *w = arg;
    for (;;) {
        /* Claim one of the N takes first, so exactly N takes happen in total
         * and every consumer knows when to stop. */
        pthread_mutex_lock(&lock);
        int mine = takes_claimed < nitems;
        if (mine)
            takes_claimed++;
        pthread_mutex_unlock(&lock);
        if (!mine)
            break;

        csem_wait(&full);                 /* wait for a filled slot */
        pthread_mutex_lock(&lock);
        int item = buf[out];
        out = (out + 1) % bsize;
        count--;
        assert(count >= 0 && count <= bsize);
        assert(item >= 1 && item <= nitems);
        seen[item]++;
        checksum += item;
        printf("[%.4f] C%d took item %d (count=%d/%d)\n", clock_elapsed(), w->id, item, count, bsize);
        pthread_mutex_unlock(&lock);
        csem_post(&empty);                /* one more free slot */

        sleep_ms((int)rng_next(&w->rng, 3)); /* "use" the item: 0-2 ms */
    }
    return NULL;
}

int sync_pc(int argc, char *argv[])
{
    int np = -1, nc = -1;
    bsize = -1;
    nitems = -1;
    seed = 1;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-p") == 0)
            np = sync_int_arg(argc, argv, &i, "-p", 1);
        else if (strcmp(argv[i], "-c") == 0)
            nc = sync_int_arg(argc, argv, &i, "-c", 1);
        else if (strcmp(argv[i], "-b") == 0)
            bsize = sync_int_arg(argc, argv, &i, "-b", 1);
        else if (strcmp(argv[i], "-n") == 0)
            nitems = sync_int_arg(argc, argv, &i, "-n", 1);
        else if (strcmp(argv[i], "--seed") == 0)
            seed = (uint32_t)sync_int_arg(argc, argv, &i, "--seed", 0);
        else
            die("unknown option '%s' (usage: sync pc -p P -c C -b B -n N [--seed S])", argv[i]);
    }
    if (np < 0 || nc < 0 || bsize < 0 || nitems < 0)
        die("usage: sync pc -p PRODUCERS -c CONSUMERS -b BUFFER -n ITEMS [--seed S]");
    if (np + nc > SYNC_MAX_THREADS - 1)
        die("-p + -c must be at most %d (limit of %d threads)", SYNC_MAX_THREADS - 1, SYNC_MAX_THREADS);

    buf = malloc(sizeof(int) * (size_t)bsize);
    seen = calloc((size_t)nitems + 1, sizeof(int));
    if (buf == NULL || seen == NULL)
        die("out of memory");
    in = out = count = 0;
    next_item = 1;
    takes_claimed = 0;
    checksum = 0;
    csem_init(&empty, bsize);
    csem_init(&full, 0);

    pthread_t tid[SYNC_MAX_THREADS];
    worker_t w[SYNC_MAX_THREADS];
    clock_elapsed(); /* start the log clock at 0 */
    for (int i = 0; i < np + nc; i++) {
        int is_prod = i < np;
        w[i].id = is_prod ? i + 1 : i - np + 1;
        /* Each thread gets its own random stream, derived from --seed. */
        rng_seed(&w[i].rng, seed * 1000u + (uint32_t)i);
        pthread_create(&tid[i], NULL, is_prod ? producer : consumer, &w[i]);
    }
    for (int i = 0; i < np + nc; i++)
        pthread_join(tid[i], NULL);

    /* Final check: every item 1..N consumed exactly once, buffer empty. */
    int ok = 1, consumed = 0;
    for (int i = 1; i <= nitems; i++) {
        consumed += seen[i];
        if (seen[i] != 1) {
            printf("item %d consumed %d times\n", i, seen[i]);
            ok = 0;
        }
    }
    long want = (long)nitems * (nitems + 1) / 2;
    if (checksum != want || count != 0)
        ok = 0;
    printf("consumed %d/%d items, checksum %ld (expected %ld), final count %d\n",
           consumed, nitems, checksum, want, count);
    printf("%s\n", ok ? "VERIFIED" : "FAILED");

    csem_destroy(&empty);
    csem_destroy(&full);
    free(buf);
    free(seen);
    return ok ? 0 : 1;
}
