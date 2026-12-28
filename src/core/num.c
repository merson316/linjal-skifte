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
		if (count == 19) {
			fits = fits && *c == '0';
			power += whole;
		} else {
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
	/* Long division, on until there are more bits than a double holds. The last says whether anything is left. */
	unsigned __int128 over = digits, by = 1;
	for (int i = 0; i < 19 && power > 0; i++, power--) over *= 10;
	for (int i = 0; i < 37 && power < 0; i++, power++) by *= 10;
	unsigned __int128 quotient = over / by, rest = over % by;
	int halved = 0;
	for (; digits && quotient >> 54 == 0; halved++) {
		rest *= 2;
		quotient = quotient * 2 + (rest >= by);
		if (rest >= by) rest -= by;
	}
	double value = ldexp((double)(quotient | (rest != 0 || !fits)), -halved);
	/* So large or small that it's no size of anything: near enough will do. */
	for (; power > 0 && value != 0 && isfinite(value); power--) value *= 10;
	for (; power < 0 && value != 0; power++) value /= 10;
	return *text == '-' ? -value : value;
}

double hash_unit(const char *text) {
	uint32_t hash = 2166136261u;
	for (; *text; text++) hash = (hash ^ (uint8_t)*text) * 16777619u;
	return hash / 4294967296.0;
}

double js_hypot(double x, double y) {
	double most = fmax(fabs(x), fabs(y)), sum = 0, left = 0;
	if (most == 0) return 0;
	const double v[] = {fabs(x), fabs(y)};
	for (int i = 0; i < 2; i++) {
		double n = v[i] / most, add = n * n - left, next = sum + add;
		left = (next - sum) - add, sum = next;
	}
	return sqrt(sum) * most;
}
