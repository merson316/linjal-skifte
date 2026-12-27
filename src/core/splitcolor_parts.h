#ifndef SPLITCOLOR_PARTS_H
#define SPLITCOLOR_PARTS_H
#include "scene_parts.h"

/* What the files of Split colour share. */

static inline double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double lerp(double a, double b, double t) { return a + (b - a) * t; }

/* A place in a figure's own room: across, down and towards whoever looks. */
typedef struct {
	double x, y, z;
} Spot;
Spot spot_mixed(Spot a, Spot b, double share);

/* A side: its outlines in its own plane, and where that lies. */
typedef struct {
	Polys loops;
	Spot middle, across, down, facing;
	bool is_solid; /* else it's seen from both sides */
} FigureSide;
typedef struct {
	FigureSide v[15];
	int n;
} FigureSides;

/* A figure is round, solid or flat, in the order that they're named in. */
static inline bool split_is_round(int figure) { return figure <= SPLIT_CLOTH; }
static inline bool split_is_flat(int figure) { return figure >= SPLIT_DISC; }

FigureSides split_sides(Maker *m, const SplitFigure *f); /* of one that isn't round */
/* Of a round one: a place so far `along` it, from 0 to 1, and `round` it, in whole turns; how long it is next to its height, which
 * says how many turns of the line it takes; and how many times longer it is along than round. */
Spot split_place(int figure, double along, double round);
double split_length(int figure);
double split_slenderness(int figure);

#endif
