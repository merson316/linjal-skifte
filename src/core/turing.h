#ifndef TURING_H
#define TURING_H
#include "basics.h"

/* What only Turing goes by (TuringSchema in Linjal's schema.ts). */
enum { TURING_MAZE, TURING_SPOTS, TURING_HOLES, TURING_STRIPES, TURING_FINGERPRINT, TURING_ROSETTES, TURING_CIRCUIT, TURING_HONEY, TURING_RINGS, TURING_FADE,
	TURING_RIDGES, TURING_SCALES, TURING_STYLES };
enum { COURSE_AUTO, COURSE_NONE, COURSE_STRAIGHT, COURSE_WAVES, COURSE_PRINT, COURSE_RINGS };
enum { TURNS_AUTO, TURNS_FREE, TURNS_SQUARE, TURNS_HEX, TURNS_OCTAGON };
enum { STARTS_NOISE, STARTS_MIDDLE, STARTS_ROWS, STARTS_GRID, STARTS_STAR };
enum { INK_FILLED, INK_LINES, INK_DOTS };
enum { TINTED_ACROSS, TINTED_ISLANDS, TINTED_LAYERS, TINTED_PATCHES };
enum { MIRROR_NONE, MIRROR_SIDES, MIRROR_ENDS, MIRROR_FOUR }; /* a bit each */
enum { PLACE_INK, PLACE_BARE, PLACE_COARSE, PLACE_FINE, PLACE_WHORL };
enum { MOST_TURING_PLACES = 24 };

typedef struct {
	char id[ID_ROOM];
	int kind;
	double x, y, size, strength;
} TuringPlace;

typedef struct {
	int course, turns, starts_from, drawn_as, coloring, mirror, place_count;
	double ink, bleed, ink_drift, size_drift, age, course_strength, wander, layer_count, hollow, wear, swell, swell_length, sway, dot_gap;
	TuringPlace places[MOST_TURING_PLACES];
} Turing;

#endif
