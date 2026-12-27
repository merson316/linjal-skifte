#include <stdlib.h>
#include <string.h>

#include "crop.h"
#include "scene_parts.h"
#include "topology.h"

/* Linjal's plaid, scales, arches, confetti and Truchet tiles. */

static void add_rectangle(Maker *m, Item *item, double x0, double y0, double x1, double y1) {
	polys_add(m->arena, &item->shape, (Vec[]){{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, 4);
}

/* Stripes across and down in see-through colours, so where they cross is a third colour. */
void add_plaid(Maker *m) {
	const Pattern *p = m->p;
	const int marks = mark_count(p);
	Rng rng = rng_make(p->seed);
	double unit = fmax(p->size, 3), repeat = 0;
	/* The repeat: each stripe a width and a colour, the same down as across. */
	struct {
		double width;
		int color;
	} sett[20] = {{unit, 0}, {unit, -1}};
	int stripes = 2;
	if (p->variant == V_TARTAN) {
		int half = 3 + (int)(rng_next(&rng) * 3);
		stripes = half * 4;
		for (int i = 0; i < half; i++) {
			sett[i * 2].width = unit * (0.2 + rng_next(&rng) * (0.6 + p->stray * 1.6));
			sett[i * 2].color = i % marks;
		}
		for (int i = 0; i < half; i++) {
			sett[i * 2 + 1].width = unit * (0.3 + rng_next(&rng) * 0.9);
			sett[i * 2 + 1].color = -1;
		}
		/* And back again. */
		for (int i = 0; i < half * 2; i++) sett[half * 2 + i] = sett[half * 2 - 1 - i];
	}
	for (int i = 0; i < stripes; i++) repeat += sett[i].width;
	add_backdrop(m);
	for (int down = 0; down < 2; down++) {
		double to = down ? m->w : m->h;
		for (int color = 0; color < marks; color++) {
			Item *item = NULL;
			for (double start = 0; start < to; start += repeat) {
				double at = start;
				for (int i = 0; i < stripes && at < to; i++) {
					double end = fmin(at + sett[i].width, to);
					if (sett[i].color == color && end - at > 0.2) {
						if (!item) item = add_item(m, I_FILL, mark_colors(p)[color]);
						if (down) add_rectangle(m, item, at, 0, end, m->h);
						else add_rectangle(m, item, 0, at, m->w, end);
					}
					at += sett[i].width;
				}
			}
			if (item) item->opacity = p->variant == V_TARTAN ? 0.6 : 0.5;
		}
	}
}

/* Fish scales, each a fan of rings, in rows that each overlap the one above. */
void add_scales(Maker *m) {
	const Pattern *p = m->p;
	const int colors = p->color_count;
	bool flat = p->variant == V_FLAT;
	double radius = fmax(fmax(p->size, sqrt(m->w * m->h / 700)), 3);
	int rings = flat ? 1 : p->count < 8 ? p->count : 8;
	add_backdrop(m);
	for (int row = 0; (row - 1) * (radius / 2) < m->h; row++) {
		double y = row * (radius / 2), shift = row % 2 ? radius : 0;
		for (int ring = 0; ring < rings; ring++) {
			double reach = radius * (1 - (double)ring / rings) * (rings == 1 ? 0.96 : 1);
			Item *item = NULL;
			Rgba color = flat ? p->colors[row % (colors > 2 ? colors - 1 : 1) + (colors > 1)] :
				p->colors[(ring + 1) % colors];
			for (double x = -radius * 2 + shift; x < m->w + radius; x += radius * 2) {
				bool whole = x - reach >= 0 && x + reach <= m->w && y - reach >= 0 && y + reach <= m->h;
				Vec cut[80];
				int n = 0;
				if (!whole) {
					/* Cut by the box: drawn of short straight sides instead of curves. */
					n = corners_in_box(cut, outline_round(cut, (Vec){x, y}, reach, 40, 0), m->w, m->h);
					if (n < 3 || poly_area((Poly){cut, n}) <= 0.5) continue;
				}
				if (!item) item = add_item(m, I_FILL, color);
				if (whole) add_ellipse(m, item, (Vec){x, y}, reach, reach);
				else polys_add(m->arena, &item->shape, cut, n);
			}
		}
	}
}

/* Marks strewn about without touching, turned every way. */
void add_confetti(Maker *m) {
	const Pattern *p = m->p;
	const int marks = mark_count(p), wanted = p->count < 800 ? p->count : 800;
	Rng rng = rng_make(p->seed);
	struct Piece {
		Vec at;
		double radius, turn, pick;
		int color;
	} *placed = arena_alloc(m->arena, (size_t)wanted * sizeof *placed);
	int n = 0;
	for (int tries = 0; n < wanted && tries < wanted * 30; tries++) {
		struct Piece one;
		one.radius = fmax(p->size / 2 * (1 + (rng_next(&rng) - 0.5) * 1.2 * p->stray), 1);
		one.at.x = one.radius * 1.3 + rng_next(&rng) * fmax(m->w - one.radius * 2.6, 0);
		one.at.y = one.radius * 1.3 + rng_next(&rng) * fmax(m->h - one.radius * 2.6, 0);
		one.turn = rng_next(&rng) * TAU;
		one.pick = rng_next(&rng);
		one.color = (int)(rng_next(&rng) * marks);
		bool clear = true;
		for (int i = 0; clear && i < n; i++)
			clear = hypot(one.at.x - placed[i].at.x, one.at.y - placed[i].at.y) >
				(one.radius + placed[i].radius) * 1.3;
		if (clear) placed[n++] = one;
	}
	add_backdrop(m);
	for (int color = 0; color < marks; color++) {
		Item *item = NULL;
		for (int i = 0; i < n; i++) {
			if (placed[i].color != color) continue;
			if (!item) item = add_item(m, I_FILL, mark_colors(p)[color]);
			add_mark(m, item, p->mark, placed[i].at, placed[i].radius, placed[i].turn, placed[i].pick);
		}
	}
}

/* A quarter of an ellipse round a place, from an angle to the next a quarter turn on, with its last
 * point only if `ends`. */
static void path_quarter(Maker *m, Path *path, Vec at, double rx, double ry, int quarter, bool ends) {
	static const double cosines[5] = {1, 0, -1, 0, 1}, sines[5] = {0, 1, 0, -1, 0};
	double c0 = cosines[quarter], s0 = sines[quarter], c1 = cosines[quarter + 1], s1 = sines[quarter + 1];
	Vec from = {at.x + c0 * rx, at.y + s0 * ry}, to = {at.x + c1 * rx, at.y + s1 * ry};
	path_curve(m, path, from, (Vec){from.x - s0 * rx * QUARTER, from.y + c0 * ry * QUARTER},
		(Vec){to.x + s1 * rx * QUARTER, to.y - c1 * ry * QUARTER}, to);
	if (ends) path_add(m, path, to);
}

/* A grid of arches: in each cell, bands of colour round a corner, rainbows standing on the cell's
 * floor, or rings round its middle. */
void add_arches(Maker *m) {
	const Pattern *p = m->p;
	const int marks = mark_count(p), bands = p->count < 1 ? 1 : p->count < 10 ? p->count : 10;
	Rng rng = rng_make(p->seed);
	double side = fmax(fmax(p->size, sqrt(m->w * m->h / 900)), 4);
	int columns = (int)fmax(js_round(m->w / side), 1);
	/* How tall they are for their width: round at a half, and twice as tall at one. */
	double stretch = pow(2, (p->height - 0.5) * 2);
	/* A rainbow is a half-circle, so its rows are half as tall. */
	double row_height = (p->variant == V_RAINBOWS ? m->w / columns / 2 : side) * stretch;
	int rows = (int)fmax(js_round(m->h / row_height), 1);
	double across = m->w / columns, down = m->h / rows;
	/* All but a hair of the way to the neighbours'. */
	double reach = fmin(1 - p->gap, 0.998);
	int *turns = arena_alloc(m->arena, (size_t)rows * columns * sizeof(int));
	int *firsts = arena_alloc(m->arena, (size_t)rows * columns * sizeof(int));
	int order[MOST_COLORS], order_count = 0;
	for (int i = 0; i < rows * columns; i++) {
		turns[i] = rng_next(&rng) < p->stray ? (int)(rng_next(&rng) * 4) : (i / columns + i % columns) % 4;
		firsts[i] = (int)(rng_next(&rng) * marks);
		bool known = false;
		for (int k = 0; k < order_count; k++) known |= order[k] == firsts[i];
		if (!known) order[order_count++] = firsts[i];
	}
	add_backdrop(m);
	for (int band = 0; band < bands; band++) {
		double share = reach * (1 - (double)band / bands);
		for (int k = 0; k < order_count; k++) {
			Item *item = add_item(m, I_FILL, mark_colors(p)[(order[k] + band) % marks]);
			for (int i = 0; i < rows * columns; i++) {
				if (firsts[i] != order[k]) continue;
				double x0 = i % columns * across, y0 = i / columns * down;
				Path path = {0};
				if (p->variant == V_ROUND) {
					add_ellipse(m, item, (Vec){x0 + across / 2, y0 + down / 2}, across / 2 * share,
						down / 2 * share);
					continue;
				}
				if (p->variant == V_RAINBOWS) {
					Vec middle = {x0 + across / 2, y0 + down};
					double radius = fmin(across / 2, down / stretch) * share;
					path_quarter(m, &path, middle, radius, radius * stretch, 2, false);
					path_quarter(m, &path, middle, radius, radius * stretch, 3, true);
				} else {
					int turn = turns[i];
					Vec corner = {turn == 1 || turn == 2 ? x0 + across : x0, turn >= 2 ? y0 + down : y0};
					path_add(m, &path, corner);
					path_quarter(m, &path, corner, across * share, down * share, turn, true);
				}
				add_outline(m, item, &path);
			}
		}
	}
}

/* Truchet's arcs as filled shapes, whose width follows a land of its own: broad in some places and fine in others. */
static void add_swollen(Maker *m, const uint8_t *flipped, int columns, int rows) {
	const Pattern *p = m->p;
	const Finish *f = &p->finish;
	const double quarter = 4 / 3.0 * tan(M_PI / 8);
	const double wide = m->w / columns, tall = m->h / rows, side = fmin(wide, tall);
	Noise land = noise_make(m->arena, p->seed + 53.0, fmin(m->w, m->h) / 2.4 * p->swell_scale, 0.15);
	noise_drift(&land, f->field_shift - js_round(f->field_shift), f->field_reach);
	/* Arcs that lap each other are kept apart; see-through ones don't lap, or it would show. */
	const double lap = f->line_opacity < 1 ? 0 : 0.5 / side;
	Item *lots[4] = {0};
	for (int lot = 0; lot < 4; lot++) {
		Polys arcs = {0};
		for (int i = lot / 2 % 2; i < columns * rows; i++) {
			const int row = i / columns, column = i % columns, which = lot % 2;
			if ((row + column) % 2 != lot / 2) continue;
			const int right = flipped[i] ? 1 - which : which;
			const double dx = right ? -wide : wide, dy = which ? -tall : tall;
			const Vec corner = {(column + right) * wide, (row + which) * tall};
			double half[2]; /* its width where it crosses a tile's side, as a share of the tile */
			for (int k = 0; k < 2; k++) {
				double high = noise_at(&land, corner.x + (k ? 0 : dx / 2), corner.y + (k ? dy / 2 : 0));
				double share = fmin(fmax((high - 0.5) * 2.4 + 0.5, 0), 1), even = fmin(p->line_width / side, 0.98);
				double swollen = 0.6 / side + (0.66 - 0.6 / side) * share;
				half[k] = (even + (swollen - even) * p->swell) / 2;
			}
#define AT(over, under) ((Vec){corner.x + (over) * dx, corner.y + (under) * dy})
			const double out = 0.5 + half[0], down = 0.5 + half[1], in = 0.5 - half[0], up = 0.5 - half[1];
			Path path = {0};
			path_curve(m, &path, AT(out, -lap), AT(out, -lap + out * quarter), AT(-lap + down * quarter, down), AT(-lap, down));
			path_add(m, &path, AT(-lap, down));
			path_curve(m, &path, AT(-lap, up), AT(-lap + up * quarter, up), AT(in, -lap + in * quarter), AT(in, -lap));
			path_add(m, &path, AT(in, -lap));
#undef AT
			polys_add(m->arena, &arcs, path.p, path.n);
		}
		if (!arcs.n) continue;
		lots[lot] = add_item(m, I_FILL, own_line(p, mark_colors(p)[0]));
		lots[lot]->shape = arcs;
		lots[lot]->opacity = f->line_opacity;
		if (!f->has_line_color && mark_count(p) > 1) {
			lots[lot]->ramp_count = mark_count(p);
			memcpy(lots[lot]->ramp, mark_colors(p), (size_t)mark_count(p) * sizeof(Rgba));
			lots[lot]->ramp_angle = p->angle;
			Paint *paint = arena_alloc(m->arena, sizeof *paint);
			/* Across the box and what laps its edges. */
			Vec least = {0, 0}, most = {m->w, m->h};
			for (int i = 0; i < arcs.n; i++)
				for (int k = 0; k < arcs.v[i].n; k++) {
					const Vec at = arcs.v[i].p[k];
					least = (Vec){fmin(least.x, at.x), fmin(least.y, at.y)}, most = (Vec){fmax(most.x, at.x), fmax(most.y, at.y)};
				}
			*paint = paint_of_ramp(m->arena, lots[lot], most.x - least.x, most.y - least.y);
			paint->from.x += least.x, paint->from.y += least.y, paint->to.x += least.x, paint->to.y += least.y;
			lots[lot]->paint = paint;
			lots[lot]->ramp_count = 0;
		}
	}
}

/* Squares each holding two quarter arcs, a diagonal or a half filled at one of two turns, which join
 * from tile to tile into winding lines: in rings when orderly, wandering when irregular. */
void add_truchet(Maker *m) {
	const Pattern *p = m->p;
	const int marks = mark_count(p);
	Rng rng = rng_make(p->seed);
	double side = fmax(fmax(p->size, sqrt(m->w * m->h / 2500)), 3);
	int columns = (int)fmax(js_round(m->w / side), 1), rows = (int)fmax(js_round(m->h / side), 1);
	double across = m->w / columns, down = m->h / rows;
	Polys lines = {0}, halves[MOST_COLORS] = {{0}};
	const bool swells = p->variant == V_ARCS && p->line == L_SOLID && p->swell > 0;
	uint8_t *turned = arena_alloc(m->arena, (size_t)columns * rows);
	for (int row = 0; row < rows; row++) {
		for (int c = 0; c < columns; c++) {
			double x0 = c * across, y0 = row * down, x1 = x0 + across, y1 = y0 + down;
			const Vec corners[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
			int turn = rng_next(&rng) < p->stray ? (int)(rng_next(&rng) * 4) : (row + c) % 2;
			bool flipped = turn % 2;
			turned[row * columns + c] = flipped;
			if (p->variant == V_HALVES) {
				Vec half[3] = {corners[turn], corners[(turn + 1) % 4], corners[(turn + 2) % 4]};
				polys_add(m->arena, &halves[(int)(rng_next(&rng) * marks)], half, 3);
			} else if (p->variant == V_DIAGONALS) {
				polys_add(m->arena, &lines, (Vec[]){corners[flipped], corners[flipped ? 3 : 2]}, 2);
			} else {
				for (int k = 0; k < 2; k++) {
					int corner = (flipped ? 1 : 0) + k * 2;
					Path path = {0};
					path_quarter(m, &path, corners[corner], across / 2, down / 2, corner, true);
					polys_add(m->arena, &lines, path.p, path.n);
				}
			}
		}
	}
	add_backdrop(m);
	if (p->variant == V_HALVES) {
		for (int i = 0; i < marks; i++)
			if (halves[i].n) add_item(m, I_FILL, mark_colors(p)[i])->shape = halves[i];
		return;
	}
	if (swells) {
		add_swollen(m, turned, columns, rows);
		return;
	}
	Item *item = add_lines(m, lines, T_OPEN, mark_colors(p)[0], p->line_width);
	if (marks < 2) return;
	for (int i = 0; i < marks; i++) item->ramp[i] = mark_colors(p)[i];
	item->color = own_line(p, item->color);
	item->ramp_count = p->finish.has_line_color ? 0 : marks;
	item->ramp_angle = p->angle;
}
