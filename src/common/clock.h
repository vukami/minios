#ifndef COMMON_CLOCK_H
#define COMMON_CLOCK_H

#include <stdint.h>

/* Seconds since the first call (monotonic clock). Used for the [0.0123] log stamps. */
double clock_elapsed(void);

/* Sleep for ms milliseconds. */
void sleep_ms(int ms);

/* Small per-thread random generator. Same formula as the brief's gen_next (§8.2),
 * but the state lives in the caller, so threads never share it (no data race). */
typedef struct {
    uint32_t x;
} rng_t;

void rng_seed(rng_t *r, uint32_t seed);
uint32_t rng_next(rng_t *r, uint32_t k); /* 0 .. k-1 */

#endif
