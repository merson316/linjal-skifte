#ifndef MESH_PARTS_H
#define MESH_PARTS_H
#include <math.h>
#include <stdbool.h>

#include "geom.h"
#include "mesh.h"
#include "num.h"
#include "pattern.h"

/* What the mesh kinds share. Only for mesh.c, tilings.c, twisted.c, shards.c and splinters.c. */

#define TAU 6.283185307179586
#define MOST_CELLS 4000

typedef struct {
	Arena *arena;
	const Pattern *p;
	double w, h;
} Mesh;

/* The size to go by so that no more than MOST_CELLS cells of it fit the box. */
static inline double size_for(const Mesh *m, double size, double per_square) {
	return fmax(fmax(size, sqrt(m->w * m->h * per_square / MOST_CELLS)), 2);
}

static inline int parts(double length, double size) { return (int)fmax(js_round(length / size), 1); }

/* A random step of up to `reach` either way, or none (and no draw) for a point that stays. */
static inline double nudge(Rng *rng, bool stays, double reach) {
	return stays ? 0 : (rng_next(rng) - 0.5) * 2 * reach;
}

typedef struct {
	Vec *spots;
	int (*corner)[3]; /* of each shard, as places in `spots` */
	int n;
} Shards;

Shards shards_make(Mesh *m, double size);
Polys splinters(Mesh *m);

/* A cell and its place in the tiling, which the caller turns into a colour. */
void tiling_put(Mesh *m, Tiling *tiling, const Vec *corners, int count, int place);
/* The same with what's outside the box cut off. Nothing if hardly any is left. */
void tiling_cut(Mesh *m, Tiling *tiling, const Vec *corners, int count, int place);

Tiling tiling_cells(Mesh *m);
Tiling tiling_cubes(Mesh *m);
Tiling tiling_bricks(Mesh *m);
Tiling tiling_herringbone(Mesh *m);
Tiling tiling_chevrons(Mesh *m);
Tiling tiling_quilt(Mesh *m);
Tiling tiling_penrose(Mesh *m);
Tiling tiling_twisted_rays(Mesh *m);

/* Where the band or ray of a number starts, for those that take the colours in turn, each as wide
 * as its colour's share: `width` on average, number 0 starting at 0. */
double band_start(const Pattern *pattern, int number, double width);
/* The angles that rays start at, all round once, and at the end the first again. */
void ray_turns(const Mesh *m, int count, double *turns);

static inline Vec center_of(const Mesh *m) {
	return (Vec){m->w * m->p->center_x, m->h * m->p->center_y};
}

/* How far a box's farthest corner is from a place in it. */
static inline double farthest(double w, double h, Vec at) {
	return hypot(fmax(at.x, w - at.x), fmax(at.y, h - at.y));
}

static inline int mod(int value, int by) { return (value % by + by) % by; }

#endif
