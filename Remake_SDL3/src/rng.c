/* Four generators, all the same lagged sum (docs/simulation.md section 2). */
#include "sim.h"
static int16_t A[7]  = {0x0002, 0x03FA, 0x11A9, 0x00CA, (int16_t)0xFE5D, 0x0003, (int16_t)0x9BA8};
static int16_t SA[7] = {0, 0x03FA, 0x11A9, 0x00CA, (int16_t)0xFE5D, 0x0003, (int16_t)0x9BA8};
static int16_t TA[7] = {0, 0x03FA, 0x11A9, 0x00CA, (int16_t)0xFE5D, 0x0003, (int16_t)0x9BA8};
static int16_t EA[5] = {1018, 4521, 202, 419, 3};

static int16_t next6(int16_t a[7]) {            /* a[1..6]; a[6] falls off the end */
    uint16_t sum = 0;
    for (int i = 6; i >= 1; i--) { sum = (uint16_t)(sum + (uint16_t)a[i]); if (i < 6) a[i + 1] = a[i]; }
    a[1] = (int16_t)sum;
    return a[1];
}
static int scale(int16_t sum, int n) {
    int r = (sum & 0x7FFF) / (0x7FFF / (n + 1));
    return r > n ? n : r;
}
/* The game reseeds only the second word, from the BIOS timer. */
void rng_seed(uint16_t ticks) { A[2] = (int16_t)ticks; }
int Rand(int n)  { return scale(next6(A), n); }
int Rand16(void) { return next6(A); }
int SRand(int n) { return scale(next6(SA), n); }
int TRand(int n) { return scale(next6(TA), n); }
/* ERand sums words 0..3 before shifting them into 1..4. */
void erand_seed(uint16_t s) { EA[0] = (int16_t)s; }
int ERand(int n) {
    uint16_t sum = 0;
    for (int i = 4; i >= 1; i--) { EA[i] = EA[i - 1]; sum = (uint16_t)(sum + (uint16_t)EA[i]); }
    EA[0] = (int16_t)sum;
    return scale(EA[0], n);
}
