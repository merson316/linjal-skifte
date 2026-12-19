#include "mesh.h"

#include <string.h>

#include "mesh_parts.h"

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

static Polys shards(Mesh *m) {
	Shards made = shards_make(m, m->p->size);
	Polys cells = {0};
	for (int i = 0; i < made.n; i++) {
		const int *c = made.corner[i];
		polys_add(m->arena, &cells, (Vec[]){made.spots[c[0]], made.spots[c[1]], made.spots[c[2]]}, 3);
	}
	return cells;
}

Polys mesh_cells(Arena *arena, const Pattern *pattern, double w, double h) {
	Mesh m = {arena, pattern, w, h};
	switch (pattern->kind) {
	case K_TRIANGLES: return triangles(&m);
	case K_SHARDS: return shards(&m);
	case K_SPLINTERS: return splinters(&m);
	case K_SQUARES: return squares(&m);
	case K_HEXAGONS: return hexagons(&m);
	case K_STRIPES: return stripes(&m);
	case K_RAYS: return rays(&m);
	default: return (Polys){0};
	}
}
