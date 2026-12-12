#define _POSIX_C_SOURCE 200809L
#include "common/clock.h"

#include <pthread.h>
#include <time.h>

static struct timespec start;
static pthread_once_t start_once = PTHREAD_ONCE_INIT;

static void set_start(void)
{
    clock_gettime(CLOCK_MONOTONIC, &start);
}

double clock_elapsed(void)
{
    pthread_once(&start_once, set_start);
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)(now.tv_sec - start.tv_sec) + (now.tv_nsec - start.tv_nsec) / 1e9;
}

void sleep_ms(int ms)
{
    if (ms <= 0)
        return;
    struct timespec ts = {ms / 1000, (long)(ms % 1000) * 1000000L};
    while (nanosleep(&ts, &ts) != 0)
        ; /* interrupted: sleep the rest */
}

void rng_seed(rng_t *r, uint32_t seed)
{
    r->x = seed & 0x7fffffffu;
}

uint32_t rng_next(rng_t *r, uint32_t k)
{
    r->x = (r->x * 1103515245u + 12345u) & 0x7fffffffu;
    return (r->x >> 16) % k;
}
