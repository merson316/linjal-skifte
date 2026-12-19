#include "mesh.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "num.h"

#define TAU 6.283185307179586
#define MOST_CELLS 4000

typedef struct {
	Arena *arena;
	const Pattern *p;
	double w, h;
} Mesh;

/* The size to go by so that no more than MOST_CELLS cells of it fit the box. */
static double size_for(const Mesh *m, double size, double per_square) {
	return fmax(fmax(size, sqrt(m->w * m->h * per_square / MOST_CELLS)), 2);
}

static int parts(double length, double size) { return (int)fmax(js_round(length / size), 1); }

/* A random step of up to `reach` either way, or none (and no draw) for a point that stays. */
static double nudge(Rng *rng, bool stays, double reach) {
	return stays ? 0 : (rng_next(rng) - 0.5) * 2 * reach;
}

static void add_if_large(Mesh *m, Polys *cells, Poly cell) {
	if (cell.n >= 3 && poly_area(cell) > 0.5) polys_add(m->arena, cells, cell.p, cell.n);
}

static Polys triangles(Mesh *m) {
	Rng rng = rng_make(m->p->seed);
	double side = size_for(m, m->p->size, 2.3);
	int columns = parts(m->w, side), rows = parts(m->h, side * sqrt(3) / 2);
	double reach = fmin(m->w / columns, m->h / rows) * m->p->stray * 0.42;
	/* Every other row is half a cell along, with a point at each end of the box as well. */
	int stride = columns + 2;
	Vec *grid = arena_alloc(m->arena, (size_t)(rows + 1) * stride * sizeof(Vec));
	for (int row = 0; row <= rows; row++) {
		bool odd = row % 2;
		int count = columns + 1 + odd;
		for (int c = 0; c < count; c++) {
			bool end = c == 0 || c == count - 1;
			double x = c == 0 ? 0 : c == count - 1 ? m->w : (c - (odd ? 0.5 : 0)) * m->w / columns;
			Vec *at = &grid[row * stride + c];
			at->x = x + nudge(&rng, end, reach);
			at->y = row * m->h / rows + nudge(&rng, row == 0 || row == rows, reach);
		}
	}
	Polys cells = {0};
	for (int row = 0; row < rows; row++) {
		const Vec *upper = &grid[row * stride], *lower = upper + stride;
		int last_upper = columns + row % 2, last_lower = columns + (row + 1) % 2;
		for (int i = 0, j = 0; i < last_upper || j < last_lower;) {
			/* On along whichever row's next point comes first. */
			if (j >= last_lower || (i < last_upper && upper[i + 1].x <= lower[j + 1].x)) {
				polys_add(m->arena, &cells, (Vec[]){upper[i], upper[i + 1], lower[j]}, 3);
				i++;
			} else {
				polys_add(m->arena, &cells, (Vec[]){upper[i], lower[j + 1], lower[j]}, 3);
				j++;
			}
		}
	}
	return cells;
}

static Polys squares(Mesh *m) {
	Rng rng = rng_make(m->p->seed);
	double side = size_for(m, m->p->size, 1);
	int columns = parts(m->w, side), rows = parts(m->h, side), stride = columns + 1;
	double reach = fmin(m->w / columns, m->h / rows) * m->p->stray * 0.4;
	Vec *grid = arena_alloc(m->arena, (size_t)(rows + 1) * stride * sizeof(Vec));
	for (int row = 0; row <= rows; row++) {
		for (int c = 0; c <= columns; c++) {
			Vec *at = &grid[row * stride + c];
			at->x = c * m->w / columns + nudge(&rng, c == 0 || c == columns, reach);
			at->y = row * m->h / rows + nudge(&rng, row == 0 || row == rows, reach);
		}
	}
	Polys cells = {0};
	for (int row = 0; row < rows; row++) {
		for (int c = 0; c < columns; c++) {
			const Vec *at = &grid[row * stride + c];
			polys_add(m->arena, &cells, (Vec[]){at[0], at[1], at[stride + 1], at[stride]}, 4);
		}
	}
	return cells;
}

static Polys hexagons(Mesh *m) {
	double across = size_for(m, m->p->size, 1.2), radius = across / sqrt(3);
	Polys cells = {0};
	for (int row = 0; row * radius * 1.5 - radius < m->h; row++) {
		double shift = row % 2 ? across / 2 : 0;
		for (int c = 0; c * across + shift - across / 2 < m->w; c++) {
			Vec corners[6];
			for (int i = 0; i < 6; i++) {
				double angle = TAU * (i + 0.5) / 6;
				corners[i] = (Vec){c * across + shift + cos(angle) * radius,
					row * radius * 1.5 + sin(angle) * radius};
			}
			add_if_large(m, &cells, poly_in_box(m->arena, (Poly){corners, 6}, m->w, m->h));
		}
	}
	return cells;
}

static Poly whole_box(Mesh *m) {
	Vec *p = arena_alloc(m->arena, 4 * sizeof(Vec));
	memcpy(p, (Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4 * sizeof(Vec));
	return (Poly){p, 4};
}

static Polys stripes(Mesh *m) {
	Rng rng = rng_make(m->p->seed);
	double turn = m->p->angle * TAU / 360;
	/* Stripes run along the angle; they follow one another across it. */
	Vec across = {-sin(turn), cos(turn)}, back = {-across.x, -across.y};
	Poly box = whole_box(m);
	double low = INFINITY, high = -INFINITY;
	for (int i = 0; i < 4; i++) {
		double at = box.p[i].x * across.x + box.p[i].y * across.y;
		low = fmin(low, at);
		high = fmax(high, at);
	}
	double width = fmax(fmax(m->p->size, (high - low) / 600), 2);
	Polys cells = {0};
	for (double from = low; from < high - 1e-6;) {
		double to = fmin(from + width * (1 + (rng_next(&rng) - 0.5) * 1.6 * m->p->stray), high);
		Poly strip = poly_clip(m->arena, box, (Vec){across.x * to, across.y * to}, across);
		add_if_large(m, &cells,
			poly_clip(m->arena, strip, (Vec){across.x * from, across.y * from}, back));
		from = to;
	}
	return cells;
}

static Polys rays(Mesh *m) {
	Rng rng = rng_make(m->p->seed);
	int count = m->p->count < 3 ? 3 : m->p->count > 360 ? 360 : m->p->count;
	Vec middle = {m->w / 2, m->h / 2};
	double step = TAU / count, turns[361];
	for (int i = 0; i < count; i++)
		turns[i] = i * step + (rng_next(&rng) - 0.5) * step * 0.8 * m->p->stray;
	turns[count] = turns[0] + TAU;
	Polys cells = {0};
	for (int i = 0; i < count; i++) {
		/* Between two lines through the middle: the box cut by each. */
		double from = turns[i], to = turns[i + 1];
		Poly wedge = poly_clip(m->arena, whole_box(m), middle, (Vec){sin(from), -cos(from)});
		add_if_large(m, &cells, poly_clip(m->arena, wedge, middle, (Vec){-sin(to), cos(to)}));
	}
	return cells;
}

typedef struct {
	int corner[3];
	double x, y, reach; /* the circle through the corners; reach is its radius squared */
} Triangle;

typedef struct {
	Triangle *v;
	int n;
} Triangles;

static bool triangle_of(const Vec *all, int ia, int ib, int ic, Triangle *made) {
	Vec a = all[ia], b = all[ib], c = all[ic];
	double d = 2 * (a.x * (b.y - c.y) + b.x * (c.y - a.y) + c.x * (a.y - b.y));
	if (fabs(d) < 1e-9) return false;
	double aa = a.x * a.x + a.y * a.y, bb = b.x * b.x + b.y * b.y, cc = c.x * c.x + c.y * c.y;
	double x = (aa * (b.y - c.y) + bb * (c.y - a.y) + cc * (a.y - b.y)) / d;
	double y = (aa * (c.x - b.x) + bb * (a.x - c.x) + cc * (b.x - a.x)) / d;
	*made = (Triangle){{ia, ib, ic}, x, y, (a.x - x) * (a.x - x) + (a.y - y) * (a.y - y)};
	return true;
}

/* Triangles joining the spots so that none is long and thin where a rounder one would do.
 * `all` has room for three more points after the spots. */
static Triangles join(Arena *arena, Vec *all, int count) {
	double min_x = INFINITY, min_y = INFINITY, max_x = -INFINITY, max_y = -INFINITY;
	for (int i = 0; i < count; i++) {
		min_x = fmin(min_x, all[i].x);
		max_x = fmax(max_x, all[i].x);
		min_y = fmin(min_y, all[i].y);
		max_y = fmax(max_y, all[i].y);
	}
	double span = fmax(fmax(max_x - min_x, max_y - min_y), 1);
	Vec middle = {(max_x + min_x) / 2, (max_y + min_y) / 2};
	/* One triangle round everything to begin with; what touches it is taken out at the end. */
	all[count] = (Vec){middle.x - span * 20, middle.y - span};
	all[count + 1] = (Vec){middle.x, middle.y + span * 20};
	all[count + 2] = (Vec){middle.x + span * 20, middle.y - span};
	size_t most = (size_t)count * 2 + 8;
	Triangles list = {arena_alloc(arena, most * sizeof(Triangle)), 0};
	struct Side {
		int from, to;
		bool shared;
	} *sides = arena_alloc(arena, most * 3 * sizeof *sides);
	list.n = triangle_of(all, count, count + 1, count + 2, &list.v[0]);
	for (int spot = 0; spot < count; spot++) {
		/* Every triangle whose circle holds the new point goes; the hole is joined to the point. */
		int kept = 0, side_count = 0;
		for (int i = 0; i < list.n; i++) {
			Triangle t = list.v[i];
			double dx = all[spot].x - t.x, dy = all[spot].y - t.y;
			if (dx * dx + dy * dy >= t.reach) {
				list.v[kept++] = t;
				continue;
			}
			for (int k = 0; k < 3; k++) {
				int from = t.corner[k], to = t.corner[(k + 1) % 3], known = 0;
				while (known < side_count && (sides[known].shared ||
					!((sides[known].from == from && sides[known].to == to) ||
						(sides[known].from == to && sides[known].to == from))))
					known++;
				/* A side two of them share is inside the hole. */
				if (known < side_count) sides[known].shared = true;
				else sides[side_count++] = (struct Side){from, to, false};
			}
		}
		list.n = kept;
		for (int i = 0; i < side_count; i++)
			if (!sides[i].shared && (size_t)list.n < most &&
				triangle_of(all, sides[i].from, sides[i].to, spot, &list.v[list.n]))
				list.n++;
	}
	int kept = 0;
	for (int i = 0; i < list.n; i++) {
		const int *c = list.v[i].corner;
		if (c[0] < count && c[1] < count && c[2] < count) list.v[kept++] = list.v[i];
	}
	list.n = kept;
	return list;
}

/* The least a shard's height is, as a share of its longest side: thinner reads as a splinter. */
#define THINNEST_SHARD 0.22

typedef struct {
	double w, h, from_edge;
} Inner;

static bool is_inside(const Inner *in, Vec at) {
	return at.x >= in->from_edge && in->w - at.x >= in->from_edge && at.y >= in->from_edge &&
		in->h - at.y >= in->from_edge;
}

/* Moves points that lie all but on the side across from them off it. True if any moved. */
static bool round_out(const Inner *in, Triangles list, Vec *spots, const Vec *before,
	const bool *fixed) {
	bool moved = false;
	for (int i = 0; i < list.n; i++) {
		const int *corner = list.v[i].corner;
		double lengths[3];
		int longest = 0;
		for (int k = 0; k < 3; k++) {
			Vec a = before[corner[k]], b = before[corner[(k + 1) % 3]];
			lengths[k] = hypot(a.x - b.x, a.y - b.y);
			if (lengths[k] > lengths[longest]) longest = k;
		}
		int at = corner[(longest + 2) % 3];
		Vec from = before[corner[longest]], to = before[corner[(longest + 1) % 3]], tip = before[at];
		Vec along = {(to.x - from.x) / lengths[longest], (to.y - from.y) / lengths[longest]};
		double off = (tip.x - from.x) * -along.y + (tip.y - from.y) * along.x;
		double wanted = lengths[longest] * THINNEST_SHARD;
		bool gone = spots[at].x != tip.x || spots[at].y != tip.y; /* moved already */
		if (fabs(off) >= wanted || gone || fixed[at]) continue;
		double push = (wanted - fabs(off)) * (off < 0 ? -1 : 1) * 1.1;
		Vec next = {tip.x - along.y * push, tip.y + along.x * push};
		if (is_inside(in, next)) {
			spots[at] = next;
			moved = true;
		}
	}
	return moved;
}

static Polys shards(Mesh *m, double size) {
	Rng rng = rng_make(m->p->seed);
	/* Joining is slow for a great many points, so fewer here than in the even meshes. */
	double side = fmax(size_for(m, size, 2), size_for(m, 2, 2) * 1.6);
	int columns = parts(m->w, side), rows = parts(m->h, side), total = (columns + 1) * (rows + 1);
	Vec *spots = arena_alloc(m->arena, (size_t)(total + 3) * sizeof(Vec));
	Vec *before = arena_alloc(m->arena, (size_t)(total + 3) * sizeof(Vec));
	bool *fixed = arena_alloc(m->arena, (size_t)total * sizeof(bool));
	/* Never quite even: points in a row all on one circle can't be joined one right way. */
	double reach = 0.12 + m->p->stray * 0.42, cell = fmin(m->w / columns, m->h / rows);
	/* Points that land close together, or close to an edge, make slivers: a point is thrown
	 * again until it keeps its distance from the ones before it and from the box's edges. */
	double apart = cell * 0.5;
	Inner in = {m->w, m->h, cell * 0.4};
	int count = 0;
	for (int row = 0; row <= rows; row++) {
		for (int c = 0; c <= columns; c++) {
			bool on_side = c == 0 || c == columns, on_end = row == 0 || row == rows;
			Vec spot = {0};
			for (int tries = 0; tries <= 16; tries++) {
				spot.x = (c + nudge(&rng, on_side, reach)) * m->w / columns;
				spot.y = (row + nudge(&rng, on_end, reach)) * m->h / rows;
				bool clear = on_side || on_end || is_inside(&in, spot);
				for (int i = count > columns + 3 ? count - columns - 3 : 0; clear && i < count; i++)
					clear = hypot(spots[i].x - spot.x, spots[i].y - spot.y) >= apart;
				if (clear) break;
			}
			fixed[count] = on_side || on_end;
			spots[count++] = spot;
		}
	}
	Triangles list = join(m->arena, spots, count);
	for (int pass = 0; pass < 4; pass++) {
		memcpy(before, spots, (size_t)count * sizeof(Vec));
		if (!round_out(&in, list, spots, before, fixed)) break;
		list = join(m->arena, spots, count);
	}
	Polys cells = {0};
	for (int i = 0; i < list.n; i++) {
		const int *c = list.v[i].corner;
		Vec corners[3] = {spots[c[0]], spots[c[1]], spots[c[2]]};
		if (poly_area((Poly){corners, 3}) > 0.01) polys_add(m->arena, &cells, corners, 3);
	}
	return cells;
}

Polys mesh_cells(Arena *arena, const Pattern *pattern, double w, double h) {
	Mesh m = {arena, pattern, w, h};
	switch (pattern->kind) {
	case K_TRIANGLES: return triangles(&m);
	case K_SHARDS: return shards(&m, pattern->size);
	case K_SQUARES: return squares(&m);
	case K_HEXAGONS: return hexagons(&m);
	case K_STRIPES: return stripes(&m);
	case K_RAYS: return rays(&m);
	default: return (Polys){0};
	}
}
