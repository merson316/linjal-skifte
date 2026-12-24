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
 * not every strtod is. */
double number_at(const char *text, char **end);
double hash_unit(const char *text); /* 0 to 1, the same for the same text */

#endif
