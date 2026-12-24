#include <string.h>

#include "sashiko_parts.h"

/* The motifs Sashiko is stitched in, Linjal's patternMotifs.ts: the lines of one repeat, on a grid of
 * squares or triangles, and the two steps that carry it across the cloth. */

#define SQRT3 1.7320508075688772
enum { PIECES_PER_QUARTER = 12 }; /* of a curve */

typedef struct {
	Arena *arena;
	Motif made;
	int room;
} Recipe;

static Vec *add_spots(Recipe *r, int n, int part) {
	Motif *made = &r->made;
	if (made->count == r->room) {
		r->room = r->room ? r->room * 2 : 16;
		MotifLine *grown = arena_alloc(r->arena, (size_t)r->room * sizeof *grown);
		if (made->count) memcpy(grown, made->lines, (size_t)made->count * sizeof *grown);
		made->lines = grown;
	}
	Vec *spots = arena_alloc(r->arena, (size_t)n * sizeof *spots);
	made->lines[made->count++] = (MotifLine){spots, n, part};
	return spots;
}

static void line(Recipe *r, double x0, double y0, double x1, double y1, int part) {
	Vec *spots = add_spots(r, 2, part);
	spots[0] = (Vec){x0, y0};
	spots[1] = (Vec){x1, y1};
}

/* An arc round 0,0 from one angle to another. */
static void arc(Recipe *r, double radius, double from, double to, int part) {
	int pieces = (int)fmax(ceil(fabs(to - from) / (TAU / 4) * PIECES_PER_QUARTER), PIECES_PER_QUARTER / 2);
	Vec *spots = add_spots(r, pieces + 1, part);
	for (int i = 0; i <= pieces; i++) {
		double angle = from + (to - from) * i / pieces;
		spots[i] = (Vec){cos(angle) * radius, sin(angle) * radius};
	}
}

static void repeat(Recipe *r, double ux, double uy, double vx, double vy) {
	r->made.u = (Vec){ux, uy};
	r->made.v = (Vec){vx, vy};
}

/* Triangles with a line from each one's middle to its corners: stars of six leaves, side by side. */
static void hemp(Recipe *r) {
	const double x = SQRT3 / 2, upper = SQRT3 / 6, lower = SQRT3 / 3;
	repeat(r, 0, 1, x, 0.5);
	line(r, 0, 0, 0, 1, 0);
	line(r, 0, 0, x, 0.5, 0);
	line(r, 0, 0, x, -0.5, 0);
	line(r, 0, 0, upper, 0.5, 1);
	line(r, 0, 1, upper, 0.5, 1);
	line(r, x, 0.5, upper, 0.5, 1);
	line(r, 0, 0, lower, 0, 1);
	line(r, x, 0.5, lower, 0, 1);
	line(r, x, -0.5, lower, 0, 1);
}

/* Circles that each lie half over the next. */
static void circles(Recipe *r) {
	repeat(r, 0.5, 0.5, 0.5, -0.5);
	for (int quarter = 0; quarter < 4; quarter++) arc(r, 0.5, quarter * TAU / 4, (quarter + 1) * TAU / 4, 0);
}

/* How far a ring of a wave shows on each side of its top, before the waves in front hide it. */
static double shown_half(double radius, double reach) {
	const Vec in_front[3] = {{-reach, reach / 2}, {reach, reach / 2}, {0, reach}};
	double low = 0, high = M_PI;
	for (int step = 0; step < 40; step++) {
		double middle = (low + high) / 2;
		Vec at = {sin(middle) * radius, -cos(middle) * radius};
		bool hidden = false;
		for (int i = 0; i < 3; i++) hidden |= apart(at, in_front[i]) < reach;
		if (hidden) high = middle;
		else low = middle;
	}
	return low;
}

/* Rows of rings, each row over the one behind it and half a wave along. */
static void waves(Recipe *r) {
	const double reach = 0.56, shares[4] = {1, 0.76, 0.52, 0.28};
	repeat(r, reach * 2, 0, reach, reach / 2);
	for (int ring = 0; ring < 4; ring++) {
		double half = shown_half(reach * shares[ring], reach);
		arc(r, reach * shares[ring], -TAU / 4 - half, -TAU / 4 + half, ring);
	}
}

/* A corner of a hexagon standing on its point, `side` from its middle. */
static Vec hexagon_corner(int i, double side) {
	double angle = TAU / 12 + i % 6 * TAU / 6;
	return (Vec){cos(angle) * side, sin(angle) * side};
}

static void hexagon_side(Recipe *r, int i, double side, int part) {
	Vec a = hexagon_corner(i, side), b = hexagon_corner(i + 1, side);
	line(r, a.x, a.y, b.x, b.y, part);
}

/* Hexagons side by side, with smaller ones inside each at the shares of its size given. */
static void hexagons(Recipe *r, double width, const double *inside, int count) {
	repeat(r, width, 0, width / 2, width * SQRT3 / 2);
	/* Three sides of each: the other three are its neighbours'. */
	for (int i = 5; i < 8; i++) hexagon_side(r, i, width / SQRT3, 0);
	for (int ring = 0; ring < count; ring++)
		for (int i = 0; i < 6; i++) hexagon_side(r, i, width / SQRT3 * inside[ring], ring + 1);
}

/* Feathers side by side, each a shaft with slanted barbs, close in one half and open in the next. */
static void feathers(Recipe *r) {
	const double half = 0.26, rise = 0.24, tall = 0.52, near = 0.12, far = 0.88;
	enum { BARBS = 3 };
	repeat(r, half * 2, tall, 0, tall * 2);
	line(r, 0, 0, 0, tall, 0);
	line(r, 0, tall, 0, tall * 2, 0);
	line(r, half, rise, half, rise + tall, 0);
	line(r, half, rise + tall, half, rise + tall * 2, 0);
	for (int side = -1; side <= 1; side += 2) {
		for (int k = 0; k < 2; k++) line(r, side * half, k * tall + rise, 0, k * tall, 0);
		/* Barbs stop short of the shaft and the edge: nothing meets there. */
		for (int barb = 1; barb < BARBS; barb++) {
			double at = tall * barb / BARBS;
			line(r, side * half * far, at + rise * far, side * half * near, at + rise * near, 1);
		}
	}
}

/* Rows of running stitch across and down, a stitch to a step, each row starting on a stitch or on a gap:
 * where they meet, the stitches make stepped outlines. */
static void one_stitch(Recipe *r, const int *starts, int count, double step) {
	repeat(r, count * step, 0, 0, count * step);
	r->made.one_stitch = true;
	for (int row = 0; row < count; row++)
		for (int at = 0; at < count; at++) {
			if ((at + starts[row]) % 2) continue;
			line(r, at * step, row * step, (at + 1) * step, row * step, 0);
			line(r, row * step, at * step, row * step, (at + 1) * step, 1);
		}
}

/* Rows that start as the seed deals them, the same there and back and the same across as down. */
static void steps(Recipe *r, uint32_t seed) {
	Rng rng = rng_make((double)seed * 6151 + 41);
	int starts[16], half = 5 + (int)(rng_next(&rng) * 4);
	for (int i = 0; i < half; i++) {
		starts[i] = (int)(rng_next(&rng) * 2);
		/* Three alike in a row are only stripes of steps: the third is turned. */
		if (i > 1 && starts[i - 1] == starts[i] && starts[i - 2] == starts[i]) starts[i] = 1 - starts[i];
	}
	for (int i = 0; i < half; i++) starts[half + i] = starts[half - 1 - i];
	one_stitch(r, starts, half * 2, 0.13);
}

/* Peaks and valleys side by side, three lines to a range. */
static void mountains(Recipe *r) {
	const double wide = 0.8, tall = 0.34, gap = 0.13;
	enum { RANGES = 3 };
	/* The valleys of the last range stand on the peaks of the next. */
	repeat(r, wide, 0, wide / 2, tall + gap * (RANGES - 1));
	for (int i = 0; i < RANGES; i++) {
		line(r, 0, tall + i * gap, wide / 2, i * gap, i);
		line(r, wide / 2, i * gap, wide, tall + i * gap, i);
	}
}

/* Rows of ripples, the tops of each just under the hollows of the one above: a net's meshes. */
static void net(Recipe *r) {
	const double wide = 0.96, tall = 0.36, gap = 0.05;
	enum { PIECES = PIECES_PER_QUARTER * 2 };
	repeat(r, wide, 0, wide / 2, tall + gap);
	/* From one halfway place to the next, so stitches run on over the top. */
	for (double from = -0.5; from < 1; from++) {
		Vec *spots = add_spots(r, PIECES + 1, 0);
		for (int i = 0; i <= PIECES; i++) {
			double at = from + (double)i / PIECES;
			/* Fuller at the top and the bottom than a plain wave is. */
			double x = at + sin(at * TAU) * 0.1;
			spots[i] = (Vec){x * wide / 2, -cos(at * M_PI) * tall / 2};
		}
	}
}

/* Squares whose corners lie over the next ones', and a small one inside each. */
static void squares(Recipe *r) {
	const double step = 0.56, half = 0.35, inner = 0.18, cut = step - half;
	const double stops[4] = {-half, -cut, cut, half};
	const Vec corners[4] = {{-inner, -inner}, {inner, -inner}, {inner, inner}, {-inner, inner}};
	repeat(r, step, step, step, -step);
	for (int i = 0; i < 3; i++) {
		line(r, stops[i], -half, stops[i + 1], -half, 0);
		line(r, half, stops[i], half, stops[i + 1], 0);
		line(r, stops[i + 1], half, stops[i], half, 0);
		line(r, -half, stops[i + 1], -half, stops[i], 0);
	}
	for (int i = 0; i < 4; i++) line(r, corners[i].x, corners[i].y, corners[(i + 1) % 4].x, corners[(i + 1) % 4].y, 1);
}

/* Outlined crosses, corner to corner, with a small square between them. */
static void crosses(Recipe *r) {
	const double cell = 0.27, near = cell / 2, far = cell * 1.5;
	repeat(r, cell * 2, cell * 2, cell * 2, cell * -2);
	for (int side = -1; side <= 1; side += 2) {
		line(r, side * far, -near, side * far, near, 0);
		line(r, -near, side * far, near, side * far, 0);
		line(r, near, side * near, far, side * near, 0);
		line(r, -far, side * near, -near, side * near, 0);
		line(r, side * near, near, side * near, far, 0);
		line(r, side * near, -far, side * near, -near, 0);
	}
}

/* A place among the strips of a fence: laid square, then turned an eighth and pressed flat, so they rise by 30
 * degrees. */
static Vec strip_place(double x, double y) {
	const double wide = 0.27;
	return (Vec){(x - y) / M_SQRT2 * wide, (x + y) / M_SQRT2 * wide / SQRT3};
}

/* Strips woven aslant, each ending on the side of one that goes the other way. */
static void fence(Recipe *r) {
	/* One line each way for two strips, four strips' widths long, two others ending on it. */
	const double stops[4] = {0, 1, 3, 4};
	r->made.u = strip_place(1, 1);
	r->made.v = strip_place(3, -3);
	for (int i = 0; i < 3; i++) {
		Vec a = strip_place(stops[i], 1), b = strip_place(stops[i + 1], 1);
		Vec c = strip_place(0, stops[i]), d = strip_place(0, stops[i + 1]);
		line(r, a.x, a.y, b.x, b.y, 0);
		line(r, c.x, c.y, d.x, d.y, 0);
	}
}

/* A star of eight single stitches round every point of a grid. */
static void rice(Recipe *r) {
	const double step = 0.34;
	repeat(r, step, 0, 0, step);
	r->made.one_stitch = true;
	for (int i = 0; i < 8; i++) {
		double angle = i * TAU / 8, reach = i % 2 ? step * 0.6 : step / 2;
		line(r, 0, 0, cos(angle) * reach, sin(angle) * reach, i % 2);
	}
}

Motif motif_of(Arena *arena, int which, uint32_t seed) {
	Recipe r = {.arena = arena};
	switch (which) {
	case 0: hemp(&r); break;
	case 1: circles(&r); break;
	case 2: waves(&r); break;
	case 3: hexagons(&r, 0.62, NULL, 0); break;
	case 4: hexagons(&r, 0.9, (const double[]){0.68, 0.36}, 2); break;
	case 5: feathers(&r); break;
	case 6: one_stitch(&r, (const int[]){0, 1, 0, 1, 1, 0, 1, 0}, 8, 0.13); break;
	case 7: steps(&r, seed); break;
	case 8: mountains(&r); break;
	case 9: net(&r); break;
	case 10: squares(&r); break;
	case 11: crosses(&r); break;
	case 12: fence(&r); break;
	default: rice(&r);
	}
	return r.made;
}
