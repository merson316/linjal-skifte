#ifndef BLACKHOLE_H
#define BLACKHOLE_H
#include "basics.h"

/* What only Black hole goes by (BlackHoleSchema in Linjal's blackHole/blackHoleSchema.ts). */
enum HoleScene { HOLE_HORIZON, HOLE_HALO, HOLE_CLOSE_UP, HOLE_PAIR, HOLE_SWARM, HOLE_STORM, HOLE_JETS, HOLE_TORN, HOLE_LENS, HOLE_RINGS };
enum HoleSky { HOLE_STARS, HOLE_CLOUD, HOLE_STRIPES, HOLE_GRID, HOLE_ROUNDS, HOLE_CHECKS, HOLE_NO_SKY, HOLE_SKIES };
enum HoleMarks { HOLE_SPECKS, HOLE_DOTS, HOLE_INK, HOLE_SCAN, HOLE_ORBITS };
enum HoleColoring { HOLE_BY_LIGHT, HOLE_BY_SIDE, HOLE_BY_DISTANCE };
enum { MOST_HOLES = 12 };

typedef struct {
	char id[ID_ROOM];
	bool is_reversed;
	double x, y, size, tilt, turn, inner, outer, light, jet_strength, jet_length;
} DarkHole;

typedef struct {
	bool deals_holes; /* the style and the seed put them in: then `holes` aren't there */
	int sky, coloring, drawn_with, method, hole_count;
	double hole_scale, bend, lopsided, disk_fade, thickness, ring_strength, ring_count, ring_contrast, angularity, streaks, streak_length, arm_count,
		arm_strength, arm_winding, wave_count, wave_strength, haze, brightness, contrast, sky_strength, sky_scale, sky_angle, dithering, noise, slip,
		ghost_strength, ghost_shift, lost_rows, washed;
	DarkHole holes[MOST_HOLES];
} BlackHole;

extern const DarkHole USUAL_HOLE;

#endif
