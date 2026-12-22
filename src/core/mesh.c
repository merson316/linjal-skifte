#include "mesh.h"

#include <string.h>

#include "mesh_parts.h"

void tiling_put(Mesh *m, Tiling *t, const Vec *corners, int count, int place) {
	if (t->cells.n == t->room) {
		int room = t->room ? t->room * 2 : 64;
		int *grown = arena_alloc(m->arena, (size_t)room * sizeof(int));
		if (t->cells.n) memcpy(grown, t->tile, (size_t)t->cells.n * sizeof(int));
		t->tile = grown;
		t->room = room;
	}
	t->tile[t->cells.n] = place;
	polys_add(m->arena, &t->cells, corners, count);
}

static void put_if_large(Mesh *m, Tiling *t, Poly cell, int place) {
	if (cell.n >= 3 && poly_area(cell) > 0.5) tiling_put(m, t, cell.p, cell.n, place);
}

void tiling_cut(Mesh *m, Tiling *t, const Vec *corners, int count, int place) {
	Vec kept[64];
	memcpy(kept, corners, (size_t)count * sizeof(Vec));
	put_if_large(m, t, (Poly){kept, corners_in_box(kept, count, m->w, m->h)}, place);
}

static Tiling triangles(Mesh *m) {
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
	Tiling t = {0};
	for (int row = 0; row < rows; row++) {
		const Vec *upper = &grid[row * stride], *lower = upper + stride;
		int last_upper = columns + row % 2, last_lower = columns + (row + 1) % 2;
		for (int i = 0, j = 0; i < last_upper || j < last_lower;) {
			/* On along whichever row's next point comes first. */
			if (j >= last_lower || (i < last_upper && upper[i + 1].x <= lower[j + 1].x)) {
				tiling_put(m, &t, (Vec[]){upper[i], upper[i + 1], lower[j]}, 3, 1);
				i++;
			} else {
				tiling_put(m, &t, (Vec[]){upper[i], lower[j + 1], lower[j]}, 3, 0);
				j++;
			}
		}
	}
	return t;
}

static Tiling squares(Mesh *m) {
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
	Tiling t = {0};
	for (int row = 0; row < rows; row++) {
		for (int c = 0; c < columns; c++) {
			const Vec *at = &grid[row * stride + c];
			/* Checks for two colours; for more, each row two along, so no neighbours are alike. */
			int place = c + (m->p->color_count == 2 ? 1 : 2) * row;
			tiling_put(m, &t, (Vec[]){at[0], at[1], at[stride + 1], at[stride]}, 4, place);
		}
	}
	return t;
}

static Tiling hexagons(Mesh *m) {
	double across = size_for(m, m->p->size, 1.2), radius = across / sqrt(3);
	Tiling t = {0};
	for (int row = 0; row * radius * 1.5 - radius < m->h; row++) {
		double shift = row % 2 ? across / 2 : 0;
		for (int c = 0; c * across + shift - across / 2 < m->w; c++) {
			Vec corners[6];
			for (int i = 0; i < 6; i++) {
				double angle = TAU * (i + 0.5) / 6;
				corners[i] = (Vec){c * across + shift + cos(angle) * radius,
					row * radius * 1.5 + sin(angle) * radius};
			}
			/* Three colours, each by where it is, keep every neighbour apart. */
			tiling_cut(m, &t, corners, 6, mod(c - row / 2 - row, 3));
		}
	}
	return t;
}

static Poly whole_box(Mesh *m) {
	Vec *p = arena_alloc(m->arena, 4 * sizeof(Vec));
	memcpy(p, (Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4 * sizeof(Vec));
	return (Poly){p, 4};
}

static int color_at(const Pattern *p, int number) {
	return p->share_count ? mod(number, p->share_count) : 0;
}

/* How wide a band is beside the average one. */
static double band_width(const Pattern *p, int number) {
	return p->share_count ? pattern_share(p, color_at(p, number)) * p->share_count : 1;
}

double band_start(const Pattern *p, int number, double width) {
	double at = number - color_at(p, number);
	for (int i = 0; i < color_at(p, number); i++) at += band_width(p, i);
	return at * width;
}

void ray_turns(const Mesh *m, int count, double *turns) {
	Rng rng = rng_make(m->p->seed);
	double whole = band_start(m->p, count, 1);
	/* With fewer rays than colours there may be none with a share: then they're all alike. */
	bool alike = whole <= 0;
	for (int i = 0; i < count; i++) {
		/* A line strays by no more than the narrower of the two beside it allows. */
		double room = alike ? 1.0 / count :
			fmin(band_width(m->p, i), band_width(m->p, (i + count - 1) % count)) / whole;
		turns[i] = (alike ? (double)i / count : band_start(m->p, i, 1) / whole) * TAU +
			(rng_next(&rng) - 0.5) * room * TAU * 0.8 * m->p->stray;
	}
	turns[count] = turns[0] + TAU;
}

static Tiling stripes(Mesh *m) {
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
	Tiling t = {0};
	double from = low;
	for (int band = 0; from < high - 1e-6; band++) {
		double own = width * band_width(m->p, band);
		double to = fmin(from + own * (1 + (rng_next(&rng) - 0.5) * 1.6 * m->p->stray), high);
		Poly strip = poly_clip(m->arena, box, (Vec){across.x * to, across.y * to}, across);
		put_if_large(m, &t,
			poly_clip(m->arena, strip, (Vec){across.x * from, across.y * from}, back), band);
		from = to;
	}
	return t;
}

static Tiling rays(Mesh *m) {
	int count = m->p->count < 3 ? 3 : m->p->count > 360 ? 360 : m->p->count;
	Vec middle = center_of(m);
	double turns[361];
	ray_turns(m, count, turns);
	/* Two cuts can't leave more than half a turn: a wider ray is put together from pieces. */
	for (int i = 0; i < count; i++)
		if (turns[i + 1] - turns[i] >= M_PI) return tiling_twisted_rays(m);
	Tiling t = {0};
	for (int i = 0; i < count; i++) {
		/* Between two lines through the middle: the box cut by each. */
		double from = turns[i], to = turns[i + 1];
		Poly wedge = poly_clip(m->arena, whole_box(m), middle, (Vec){sin(from), -cos(from)});
		wedge = poly_clip(m->arena, wedge, middle, (Vec){-sin(to), cos(to)});
		if (wedge.n < 3 || poly_area(wedge) <= 0.5) continue;
		tiling_put(m, &t, wedge.p, corners_tidy(wedge.p, wedge.n), i);
	}
	return t;
}

static Tiling shards(Mesh *m) {
	Shards made = shards_make(m, m->p->size);
	Tiling t = {0};
	for (int i = 0; i < made.n; i++) {
		const int *c = made.corner[i];
		polys_add(m->arena, &t.cells, (Vec[]){made.spots[c[0]], made.spots[c[1]], made.spots[c[2]]}, 3);
	}
	return t;
}

static Tiling tiling_of(Mesh *m) {
	switch (m->p->kind) {
	case K_TRIANGLES: return triangles(m);
	case K_SHARDS: return shards(m);
	case K_SPLINTERS: return (Tiling){.cells = splinters(m)};
	case K_SQUARES: return squares(m);
	case K_HEXAGONS: return hexagons(m);
	case K_STRIPES: return stripes(m);
	case K_RAYS: return m->p->twist != 0 ? tiling_twisted_rays(m) : rays(m);
	case K_CELLS: return tiling_cells(m);
	case K_CUBES: return tiling_cubes(m);
	case K_BRICKS: return tiling_bricks(m);
	case K_HERRINGBONE: return tiling_herringbone(m);
	case K_CHEVRONS: return tiling_chevrons(m);
	case K_QUILT: return tiling_quilt(m);
	case K_PENROSE: return tiling_penrose(m);
	default: return (Tiling){0};
	}
}

/* Whether the places of a tiling's cells keep neighbours apart with so many colours. */
static bool has_order(const Pattern *p) {
	switch (p->kind) {
	case K_TRIANGLES: return p->color_count == 2;
	case K_HEXAGONS: return p->color_count >= 3;
	case K_BRICKS: return p->variant == V_BASKET;
	case K_SHARDS: case K_SPLINTERS: case K_CELLS: return false;
	default: return true;
	}
}

Tiling mesh_tiling(Arena *arena, const Pattern *pattern, double w, double h) {
	Mesh m = {arena, pattern, w, h};
	Tiling t = tiling_of(&m);
	if (!has_order(pattern)) t.tile = NULL;
	for (int i = 0; t.tile && i < t.cells.n; i++) t.tile[i] = mod(t.tile[i], pattern->color_count);
	return t;
}
