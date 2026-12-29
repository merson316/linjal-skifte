#ifndef BLACKHOLE_PARTS_H
#define BLACKHOLE_PARTS_H
#include "cards.h"
#include "scene_parts.h"
#include "throws.h"

/* What Black hole's files share. */

/* How light goes past a black hole. Lengths are in how large the hole itself is, and `off` is how far off its middle a ray would pass. */
typedef struct {
	double edge, inside_step; /* the edge: how far off a ray passes that's only just caught */
	float *near;
	double *turns, bend;
} Lensing;
Lensing lensing_make(Arena *arena, double bend);
double far_past(const Lensing *l, double off, double angle); /* how far from the middle a ray is once it's that far round: 0 where it's gone */
double turn_past(const Lensing *l, double off);                 /* how far a ray is turned in all, in radians */

/* A picture as it's asked for: its holes as large as they're drawn. */
typedef struct {
	Maker *m;
	BlackHole own;
	double size, short_side;
	Lensing lensing;
	Arena *arena;
} HoleView;
double hole_unit(const HoleView *v, const DarkHole *hole); /* px to how large the hole itself is, so its dark is as wide as it says */
void disk_edges(const HoleView *v, const DarkHole *hole, double *from, double *to); /* where it starts and ends */

/* How bright a disk is, by where between its edges and how far round. It's rings that each go round a whole number of times a loop. */
typedef struct {
	const BlackHole *own;
	double flow;
	int rings;
	float *levels, *pushes, *streaks;
} DiskLight;
DiskLight disk_light(const HoleView *v, int index);
double disk_at(const DiskLight *d, double share, double around);

/* What's to be seen at every place of a grid: how light it is, and which of the colours it has where that isn't by how light it is. */
typedef struct {
	int columns, rows;
	double *tones;
	float *tints;
} Sight;
Sight seen_on(const HoleView *v, int columns, int rows);
int holes_deal(const Pattern *p, DarkHole *out);

static inline double turned_round(double value, double by) { return fmod(fmod(value, by) + by, by); }
static inline double smooth_share(double share) {
	const double t = between(share, 0, 1);
	return t * t * (3 - 2 * t);
}

#endif
