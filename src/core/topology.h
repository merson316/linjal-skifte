#ifndef TOPOLOGY_H
#define TOPOLOGY_H
#include <stdbool.h>

#include "geom.h"

/* A line through some points; closed when it comes back round to the first. */
typedef struct {
	Vec *p;
	int n;
	bool closed;
} Chain;

typedef struct {
	Polys cells;
	Chain *chains;
	int chain_count;
} Topology;

/* Cells with the corners and sides they share made one: the cells in the order Linjal finds
 * them in (which decides who gets which colour), and the sides strung together into lines. */
Topology topology_find(Arena *arena, Polys cells);

#endif
