#include "topology.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "num.h"
#include "table.h"

/* A side walked one way is a half: side `n` is 2n from its `a` to its `b`, and 2n+1 back. */
typedef struct {
	int half;
	double angle;
} Out;

typedef struct {
	Vec *points;
	int (*side)[2];
	int point_count, side_count;
	int *first;   /* where each point's halves start in the lists below; one more at the end */
	Out *turning; /* the halves leaving each point, by angle */
	int *joined;  /* the sides at each point, in the order they were made */
	int *order;   /* the points, in the order the sides came to them */
	int *place;   /* where each half is in `turning` */
} Graph;

static int start_of(const Graph *g, int half) { return g->side[half / 2][half % 2]; }
static int end_of(const Graph *g, int half) { return g->side[half / 2][1 - half % 2]; }
static int degree(const Graph *g, int point) { return g->first[point + 1] - g->first[point]; }

static int by_angle(const void *a, const void *b) {
	const Out *x = a, *y = b;
	if (x->angle != y->angle) return x->angle < y->angle ? -1 : 1;
	return x->half - y->half;
}

static Graph graph_of(Arena *arena, Polys cells, int how, Topology *topology) {
	int corners = 0;
	for (int i = 0; i < cells.n; i++) corners += cells.v[i].n;
	size_t most = (size_t)corners + 1;
	Graph g = {.points = arena_alloc(arena, most * sizeof(Vec)),
		.side = arena_alloc(arena, most * sizeof(int[2]))};
	Table points = table_new(arena, corners), sides = table_new(arena, corners);
	bool *shared = arena_alloc(arena, most);
	topology->sides = arena_alloc(arena, ((size_t)cells.n + 1) * sizeof(Sides));
	for (int i = 0; i < cells.n; i++) {
		Poly cell = cells.v[i];
		int *at = arena_alloc(arena, (size_t)cell.n * sizeof(int));
		Sides *mine = &topology->sides[i];
		*mine = (Sides){arena_alloc(arena, (size_t)cell.n * sizeof(int)), 0};
		for (int k = 0; k < cell.n; k++) {
			if (how & T_OLD)
				at[k] = table_get(&points, (int64_t)js_round(cell.p[k].x * 100),
					(int64_t)js_round(cell.p[k].y * 100), g.point_count);
			else at[k] = table_near(&points, cell.p[k], 100, g.point_count);
			if (at[k] == g.point_count) g.points[g.point_count++] = cell.p[k];
		}
		for (int k = 0; k < cell.n - (how & T_OPEN ? 1 : 0); k++) {
			int a = at[k], b = at[(k + 1) % cell.n];
			if (a == b) continue;
			int known = table_get(&sides, a < b ? a : b, a < b ? b : a, g.side_count);
			mine->v[mine->n++] = known;
			if (known < g.side_count) {
				shared[known] = true;
				continue;
			}
			g.side[g.side_count][0] = a;
			g.side[g.side_count++][1] = b;
		}
		if (how & (T_OLD | T_OPEN)) continue;
		/* The cell again, by the points it shares. */
		Vec *merged = arena_alloc(arena, (size_t)cell.n * sizeof(Vec));
		int n = 0;
		for (int k = 0; k < cell.n; k++)
			if (at[k] != at[(k + 1) % cell.n]) merged[n++] = g.points[at[k]];
		polys_add(arena, &topology->cells, merged, n);
	}
	topology->side_count = g.side_count;
	if (how & T_DROP_SHARED) {
		int kept = 0;
		for (int i = 0; i < g.side_count; i++) {
			if (shared[i]) continue;
			g.side[kept][0] = g.side[i][0];
			g.side[kept++][1] = g.side[i][1];
		}
		g.side_count = kept;
	}
	size_t halves = (size_t)g.side_count * 2 + 1;
	g.first = arena_alloc(arena, ((size_t)g.point_count + 2) * sizeof(int));
	g.turning = arena_alloc(arena, halves * sizeof(Out));
	g.joined = arena_alloc(arena, halves * sizeof(int));
	g.place = arena_alloc(arena, halves * sizeof(int));
	g.order = arena_alloc(arena, most * sizeof(int));
	for (int h = 0; h < g.side_count * 2; h++) g.first[start_of(&g, h) + 1]++;
	for (int i = 0; i < g.point_count; i++) g.first[i + 1] += g.first[i];
	int *filled = arena_alloc(arena, most * sizeof(int)), reached = 0;
	for (int h = 0; h < g.side_count * 2; h++) {
		int from = start_of(&g, h), at = g.first[from] + filled[from]++;
		Vec a = g.points[from], b = g.points[end_of(&g, h)];
		g.turning[at] = (Out){h, atan2(b.y - a.y, b.x - a.x)};
		g.joined[at] = h / 2;
		if (filled[from] == 1) g.order[reached++] = from;
	}
	g.point_count = reached;
	for (int i = 0; i < reached; i++)
		qsort(&g.turning[g.first[i]], (size_t)degree(&g, i), sizeof(Out), by_angle);
	for (int i = 0; i < g.side_count * 2; i++) g.place[g.turning[i].half] = i;
	return g;
}

static Polys find_cells(Arena *arena, const Graph *g) {
	Polys cells = {0};
	bool *visited = arena_alloc(arena, (size_t)g->side_count * 2 + 1);
	Vec *walk = arena_alloc(arena, ((size_t)g->side_count * 2 + 1) * sizeof(Vec));
	for (int i = 0; i < g->point_count; i++) {
		int point = g->order[i];
		for (int k = g->first[point]; k < g->first[point + 1]; k++) {
			int start = g->turning[k].half, half = start, n = 0;
			if (visited[start]) continue;
			double twice = 0;
			do {
				visited[half] = true;
				Vec a = walk[n++] = g->points[start_of(g, half)], b = g->points[end_of(g, half)];
				twice += a.x * b.y - b.x * a.y;
				/* At its end, on along the side just before the one walked in by. */
				int at = end_of(g, half), low = g->first[at], place = g->place[half ^ 1];
				half = g->turning[place == low ? g->first[at + 1] - 1 : place - 1].half;
			} while (half != start);
			/* Round the other way is the outside. */
			if (twice / 2 > 1e-6) polys_add(arena, &cells, walk, n);
		}
	}
	return cells;
}

static Chain walk_line(Arena *arena, const Graph *g, bool *visited, Vec *walk, int start, int side) {
	int here = start, n = 0;
	bool closed = false;
	walk[n++] = g->points[start];
	while (side >= 0) {
		visited[side] = true;
		here = g->side[side][0] == here ? g->side[side][1] : g->side[side][0];
		walk[n++] = g->points[here];
		if (degree(g, here) != 2) break;
		const int *around = &g->joined[g->first[here]];
		side = !visited[around[0]] ? around[0] : !visited[around[1]] ? around[1] : -1;
		closed = side < 0 && here == start && n > 2;
	}
	if (closed) n--;
	Chain chain = {arena_alloc(arena, (size_t)n * sizeof(Vec)), n, closed};
	memcpy(chain.p, walk, (size_t)n * sizeof(Vec));
	return chain;
}

static void find_chains(Arena *arena, const Graph *g, Topology *topology) {
	size_t most = (size_t)g->side_count + 1;
	topology->chains = arena_alloc(arena, most * sizeof(Chain));
	bool *visited = arena_alloc(arena, most);
	Vec *walk = arena_alloc(arena, (most + 1) * sizeof(Vec));
	/* Lines first, from their loose ends and from the places where several meet. */
	for (int i = 0; i < g->point_count; i++) {
		int point = g->order[i];
		if (degree(g, point) == 2) continue;
		for (int k = g->first[point]; k < g->first[point + 1]; k++)
			if (!visited[g->joined[k]])
				topology->chains[topology->chain_count++] =
					walk_line(arena, g, visited, walk, point, g->joined[k]);
	}
	/* Then what's left is closed rings. */
	for (int side = 0; side < g->side_count; side++)
		if (!visited[side])
			topology->chains[topology->chain_count++] =
				walk_line(arena, g, visited, walk, g->side[side][0], side);
}

Topology topology_find(Arena *arena, Polys cells, int how) {
	Topology topology = {0};
	if (how & T_APART) {
		topology.chains = arena_alloc(arena, ((size_t)cells.n + 1) * sizeof(Chain));
		for (; topology.chain_count < cells.n; topology.chain_count++) {
			const Poly *cell = &cells.v[topology.chain_count];
			topology.chains[topology.chain_count] = (Chain){cell->p, cell->n, true};
		}
		return topology;
	}
	Graph g = graph_of(arena, cells, how, &topology);
	if (how & T_OLD) topology.cells = find_cells(arena, &g);
	find_chains(arena, &g, &topology);
	return topology;
}
