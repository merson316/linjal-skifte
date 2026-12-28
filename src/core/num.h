#ifndef NUM_H
#define NUM_H
#include <stdint.h>

/* Numbers made the way Linjal's JavaScript makes them, so a seed gives the same picture. */

typedef struct {
	uint32_t state;
} Rng;

Rng rng_make(double seed);
double rng_next(Rng *rng); /* 0 up to, not including, 1 */
double js_round(double x);
/* The number a text starts with, as strtod has it, but without spaces before it, hex, inf or nan. To the last bit, which
 * not every strtod is, from 1e-37 to 1e37 and with up to 19 digits; near enough beyond. */
double number_at(const char *text, char **end);
double hash_unit(const char *text); /* 0 to 1, the same for the same text */

/* As V8 works it out, to the last bit: what's as far one way as the other has to stay so. */
double js_hypot(double x, double y);

#endif
