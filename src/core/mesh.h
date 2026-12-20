#ifndef MESH_H
#define MESH_H
#include "geom.h"
#include "pattern.h"

typedef struct {
	Polys cells;
	int *tile;     /* the colour of each by its place in the tiling, neighbours never alike; NULL if
	                * this one has no such order */
	double *shade; /* how much lighter or darker each is drawn, whatever its colour; may be NULL */
	int room;
} Tiling;

/* The cells of a mesh kind, in a box from 0,0 to w,h. */
Tiling mesh_tiling(Arena *arena, const Pattern *pattern, double w, double h);

#endif
