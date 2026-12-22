#include <string.h>

#include "mesh_parts.h"
#include "table.h"

/* Rays out from a middle that curl as they go: each built of short pieces along its way out, each
 * piece cut by the box, and the pieces joined again into one outline, or several where a ray
 * leaves the box and comes back. */

#define PIECES 48

typedef struct {
	int from, to;
} Side;

typedef struct {
	Mesh *m;
	Table places, known; /* corners by where they are; sides of this ray by their ends */
	Vec *spots;
	int spot_count;
	Side *sides;
	int side_count, *next; /* the first side out of each corner, counted from 1 */
	int *after;            /* of each side, the next out of the same corner */
} Joiner;

static void add_piece(Joiner *j, const Vec *cell, int count) {
	Vec kept[64];
	memcpy(kept, cell, (size_t)count * sizeof(Vec));
	count = corners_in_box(kept, count, j->m->w, j->m->h);
	if (count < 3 || poly_area((Poly){kept, count}) <= 1e-4) return;
	int at[64];
	for (int i = 0; i < count; i++) {
		at[i] = table_near(&j->places, kept[i], 200, j->spot_count);
		if (at[i] == j->spot_count) j->spots[j->spot_count++] = kept[i];
	}
	for (int i = 0; i < count; i++) {
		int from = at[i], to = at[(i + 1) % count];
		if (from != to && table_get(&j->known, from, to, j->side_count) == j->side_count)
			j->sides[j->side_count++] = (Side){from, to};
	}
}

/* The outlines round what was added, a place each in the tiling. */
static void finish_ray(Joiner *j, Tiling *t, int ray) {
	Vec *loop = arena_alloc(j->m->arena, ((size_t)j->side_count + 1) * sizeof(Vec));
	int *order = arena_alloc(j->m->arena, ((size_t)j->side_count + 1) * sizeof(int)), count = 0;
	for (int i = 0; i < j->side_count; i++) {
		Side side = j->sides[i];
		/* A side whose way back is also a side is inside the ray. */
		if (table_find(&j->known, side.to, side.from) >= 0) continue;
		order[count++] = side.from;
		j->after[i] = j->next[side.from];
		j->next[side.from] = i + 1;
	}
	for (int i = 0; i < count; i++) {
		int n = 0;
		for (int at = order[i]; j->next[at];) {
			int side = j->next[at] - 1;
			loop[n++] = j->spots[at];
			j->next[at] = j->after[side];
			at = j->sides[side].to;
		}
		n = corners_tidy(loop, n);
		if (n >= 3 && poly_area((Poly){loop, n}) > 0.5) tiling_put(j->m, t, loop, n, ray);
	}
}

Tiling tiling_twisted_rays(Mesh *m) {
	int count = m->p->count < 3 ? 3 : m->p->count > 360 ? 360 : m->p->count;
	Vec middle = center_of(m);
	double far = farthest(m->w, m->h, middle) * 1.01, turns[361];
	int most = 0, widest = 0;
	ray_turns(m, count, turns);
	for (int i = 0; i < count; i++) {
		int across = (int)fmax(ceil((turns[i + 1] - turns[i]) * 12), 1);
		most += across;
		if (across > widest) widest = across;
	}
	/* A piece has up to four corners, and the box may cut each of them. */
	size_t corners = (size_t)most * PIECES * 8;
	Joiner j = {.m = m, .places = table_new(m->arena, (int)corners),
		.spots = arena_alloc(m->arena, corners * sizeof(Vec)),
		.sides = arena_alloc(m->arena, (size_t)widest * PIECES * 8 * sizeof(Side)),
		.next = arena_alloc(m->arena, corners * sizeof(int)),
		.after = arena_alloc(m->arena, (size_t)widest * PIECES * 8 * sizeof(int))};
	Tiling t = {0};
	for (int i = 0; i < count; i++) {
		double from = turns[i], to = turns[i + 1];
		/* A wide ray is cut across as well, so its outer side keeps to the curve. */
		int across = (int)fmax(ceil((to - from) * 12), 1);
		j.known = table_new(m->arena, across * PIECES * 8);
		j.side_count = 0;
		for (int piece = 0; piece < PIECES; piece++) {
			double inner = (double)piece / PIECES, outer = (piece + 1.0) / PIECES;
			for (int k = 0; k < across; k++) {
				double a = from + (to - from) * k / across, b = from + (to - from) * (k + 1) / across;
				const double at[4][2] = {{a, inner}, {a, outer}, {b, outer}, {b, inner}};
				Vec cell[4];
				for (int c = 0; c < 4; c++) {
					double angle = at[c][0] + m->p->twist * M_PI * 2 * at[c][1];
					cell[c] = (Vec){middle.x + cos(angle) * far * at[c][1],
						middle.y + sin(angle) * far * at[c][1]};
				}
				add_piece(&j, cell, piece == 0 ? 3 : 4);
			}
		}
		finish_ray(&j, &t, i);
	}
	return t;
}
