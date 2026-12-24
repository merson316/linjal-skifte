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

/* The sides round a cell, by number. */
typedef struct {
	int *v, n;
} Sides;

typedef struct {
	Polys cells;
	Sides *sides; /* of each cell that was given */
	int side_count;
	Chain *chains;
	int chain_count;
} Topology;

enum {
	T_OLD = 1,         /* the cells in the order that Linjal finds them in, which decided who got which
	                    * colour at first; otherwise in the order given */
	T_DROP_SHARED = 2, /* no line where two cells meet */
	T_OPEN = 4,        /* lines instead of cells: each from its first place to its last */
	T_APART = 8,       /* each cell's own line round it, whatever else has the same sides or corners */
};

/* Cells with the corners and sides they share made one, and the sides strung together into lines. */
Topology topology_find(Arena *arena, Polys cells, int how);

#endif
