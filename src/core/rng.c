// The MSVC C runtime's rand(), which the original game used for everything.
#include "rng.h"

static uint32_t holdrand = 1;

void rng_seed(uint32_t seed)
{
    holdrand = seed;
}

uint32_t rng_state(void)
{
    return holdrand;
}

int rng(void)
{
    holdrand = holdrand * 0x343fdu + 0x269ec3u;
    return (int)((holdrand >> 16) & 0x7fff);
}
