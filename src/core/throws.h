#ifndef THROWS_H
#define THROWS_H
#include <math.h>

#include "own.h"

/* The ways to throw a number, a choice or a chance, all from one seed, as Linjal's shared/throws.ts. */
static inline double throw_between(Rng *rng, double from, double to) { return js_round((from + rng_next(rng) * (to - from)) * 1000) / 1000 + 0.0; }
static inline double throw_whole(Rng *rng, double from, double to) { return floor(from + rng_next(rng) * (to - from + 1)); }
static inline bool throw_chance(Rng *rng, double share) { return rng_next(rng) < share; }
#define THROW_OF(rng, ...) ((const double[]){__VA_ARGS__})[pick_by(rng_next(rng), (int)(sizeof((const double[]){__VA_ARGS__}) / sizeof(double)))]

/* What goes together to change how a picture looks: some of its settings, by the number of the look they're of. */
enum LookHow {
	LOOK_SET, /* to `low` */
	LOOK_BETWEEN,
	LOOK_SIGNED, /* the same, either way */
	LOOK_WHOLE,
	LOOK_WIDE, /* between whole numbers, which `low` and `high` are in place of thousandths, as they are of a LOOK_WHOLE */
};
typedef struct {
	uint16_t at; /* the setting, a double, in what holds it */
	uint8_t look, how;
	int16_t low, high; /* thousandths */
} LookThrow;
/* Throws all of one look, each to a hundredth. */
void throw_look(Rng *rng, const LookThrow *all, int count, int look, void *held);

#endif
