#include "num.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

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

double number_at(const char *text, char **end) {
	const char *c = text + (*text == '-' || *text == '+');
	uint64_t digits = 0;
	int count = 0, power = 0;
	bool any = false, whole = true, fits = true;
	for (;; c++) {
		if (*c == '.' && whole) {
			whole = false;
			continue;
		}
		if (*c < '0' || *c > '9') break;
		any = true;
		if (count == 19) fits = fits && *c == '0' && !whole;
		else {
			digits = digits * 10 + (uint64_t)(*c - '0');
			count += digits != 0;
			power -= !whole;
		}
	}
	if (end) *end = (char *)(any ? c : text);
	if (!any) return 0;
	if (*c == 'e' || *c == 'E') {
		const char *e = c + 1 + (c[1] == '-' || c[1] == '+');
		if (*e >= '0' && *e <= '9') {
			int by = 0;
			for (; *e >= '0' && *e <= '9'; e++) by = by < 10000 ? by * 10 + *e - '0' : by;
			power += c[1] == '-' ? -by : by;
			if (end) *end = (char *)e;
		}
	}
	if (!fits || power > 0 || power < -18) return strtod(text, NULL);
	/* Long division, on until there are more bits than a double holds. The last says whether anything is left. */
	uint64_t by = 1;
	for (; power < 0; power++) by *= 10;
	uint64_t quotient = digits / by, rest = digits % by;
	int halved = 0;
	for (; digits && quotient >> 54 == 0; halved++) {
		rest *= 2;
		quotient = quotient * 2 + (rest >= by);
		if (rest >= by) rest -= by;
	}
	double value = ldexp((double)(quotient | (rest != 0)), -halved);
	return *text == '-' ? -value : value;
}

double hash_unit(const char *text) {
	uint32_t hash = 2166136261u;
	for (; *text; text++) hash = (hash ^ (uint8_t)*text) * 16777619u;
	return hash / 4294967296.0;
}
