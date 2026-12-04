/* The message line: a queue of up to 20, most urgent first (simulation.md section 12). Times are in BIOS ticks (18.2 a second). */
#include "sim.h"
#include <stdlib.h>
#include <string.h>
enum { QUEUE = 20, SHOW_TICKS = 90, ONCE_TICKS = 1080 };
static struct { int n; bool siren; } q[QUEUE];
static int count;
static uint32_t shown, lastOnce;
static bool onceUsed;

static int type_of(int n) {
    static const uint8_t type[47] = {0, 2,2,2,2,2,4,2,2,2, 3,3,3,3,3, 5, 3, 4, 3,3, 6,6,6, 7, 6,6,6,6, 3, 5, 3, 2, 6, 9,9, 5,5,5,5,5,5, 8, 6,6, 9,9, 8};
    return n >= 1 && n <= 46 ? type[n] : 0;
}
void msg_clear(void) { count = 0; onceUsed = false; }
int msg_current(void) { return count ? q[0].n : 0; }
static void show(uint32_t now) {
    shown = now;
    if (!count || q[0].siren) return;
    int t = type_of(q[0].n);
    if ((t == 6 || t == 7) && q[0].n != 32) sound(SND_SIREN);
    q[0].siren = true;
}
void msg_add(int n, uint32_t now) {
    if (n == -10 || n == -11 || n == -12) {
        if (onceUsed && now - lastOnce < ONCE_TICKS) return;
        onceUsed = true; lastOnce = now;
    }
    n = abs(n);
    int t = type_of(n), at = 0;
    if (!t) return;
    if (t < 6 || t > 8) for (int i = 0; i < count; i++) if (q[i].n == n) return;
    while (at < count && type_of(q[at].n) >= t) at++;
    if (at >= QUEUE) return;
    if (count < QUEUE) count++;
    memmove(q + at + 1, q + at, (size_t)(count - 1 - at) * sizeof q[0]);
    q[at].n = n; q[at].siren = false;
    if (!at) show(now);
}
void msg_tick(uint32_t now) {
    if (!count || now - shown < SHOW_TICKS) return;
    count--;
    memmove(q, q + 1, (size_t)count * sizeof q[0]);
    show(now);
}
