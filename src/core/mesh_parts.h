#ifndef MESH_PARTS_H
#define MESH_PARTS_H
#include <math.h>
#include <stdbool.h>

#include "geom.h"
#include "num.h"
#include "pattern.h"

/* What the mesh kinds share. Only for mesh.c, shards.c and splinters.c. */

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

#endif
