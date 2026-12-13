#ifndef VARIANT_GEN_H
#define VARIANT_GEN_H

#include <stdint.h>

/* The brief's generator (§8.2), copied exactly: a linear congruential
 * generator kept to 31 bits. gen_next(k) returns a number in 0..k-1. */
void     gen_seed(uint32_t seed);
uint32_t gen_next(uint32_t k);

#endif
