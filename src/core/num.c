#include "num.h"

#include <math.h>

Rng rng_make(double seed) {
	double rest = fmod(trunc(seed), 4294967296.0);
	if (rest < 0) rest += 4294967296.0;
	return (Rng){(uint32_t)rest};
}

double rng_next(Rng *rng) {
	rng->state += 0x6d2b79f5u;
	uint32_t t = rng->state;
	t = (t ^ (t >> 15)) * (t | 1);
	t ^= t + (t ^ (t >> 7)) * (t | 61);
	return (t ^ (t >> 14)) / 4294967296.0;
}

double js_round(double x) { return floor(x + 0.5); }

double hash_unit(const char *text) {
	uint32_t hash = 2166136261u;
	for (; *text; text++) hash = (hash ^ (uint8_t)*text) * 16777619u;
	return hash / 4294967296.0;
}
