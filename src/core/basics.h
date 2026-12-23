#ifndef BASICS_H
#define BASICS_H
#include <stdbool.h>
#include <stdint.h>

/* What the settings of every kind are made of. */

typedef struct {
	uint8_t r, g, b, a;
} Rgba;

#define MOST_COLORS 12 /* in links; a set has 5 at most */
#define ID_ROOM 25     /* the name of one of a list, in Linjal's links */
#define MOST_LOTS 6    /* of most lists */

#endif
