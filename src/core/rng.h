#ifndef MM_RNG_H
#define MM_RNG_H
#include <stdint.h>

void rng_seed(uint32_t seed);
uint32_t rng_state(void);
int rng(void);

#endif
