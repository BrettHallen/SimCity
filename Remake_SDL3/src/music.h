#ifndef MUSIC_H
#define MUSIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool music_open(const uint8_t *xmi, size_t n, const uint8_t *timbres, size_t tn, int sample_rate);
void music_render(float *out, int frames);
#endif
