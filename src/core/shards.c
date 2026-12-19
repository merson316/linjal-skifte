#include <string.h>

#include "mesh_parts.h"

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

Shards shards_make(Mesh *m, double size) {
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
	int(*corner)[3] = arena_alloc(m->arena, (size_t)(list.n + 1) * sizeof *corner);
	Shards made = {spots, corner, 0};
	for (int i = 0; i < list.n; i++) {
		const int *c = list.v[i].corner;
		if (poly_area((Poly){(Vec[]){spots[c[0]], spots[c[1]], spots[c[2]]}, 3}) > 0.01)
			memcpy(corner[made.n++], c, sizeof *corner);
	}
	return made;
}
