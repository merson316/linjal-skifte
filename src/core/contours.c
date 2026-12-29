#include <stdlib.h>
#include <string.h>

#include "scene_parts.h"
#include "topology.h"

/* Linjal's noise, its smooth lines, and its contour maps. */

#define SIDE 256
#define OCTAVES 4

Noise noise_make(Arena *arena, double seed, double scale, double roughness) {
	Noise noise = {arena_alloc(arena, SIDE * SIDE * sizeof(double)), fmax(scale, 1),
		{0}, 0, {{0, 0}}};
	Rng rng = rng_make(seed * 92821 + 3);
	for (int i = 0; i < SIDE * SIDE; i++) noise.values[i] = rng_next(&rng);
	/* As powers: multiplied on, the last digit differs, and what grows by it goes another way. */
	for (int i = 0; i < OCTAVES; i++) noise.whole += noise.share[i] = pow(0.25 + roughness * 0.35, i);
	return noise;
}

void noise_drift(Noise *noise, double turn, double reach) {
	static const int paces[OCTAVES] = {1, -1, 2, -3};
	for (int i = 0; i < OCTAVES && turn != 0; i++) {
		double start = i * 1.9, angle = TAU * turn * paces[i] + start;
		noise->drift[i] = (Vec){reach * (cos(angle) - cos(start)), reach * (sin(angle) - sin(start))};
	}
}

static double smooth(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }

static double noise_once(const Noise *noise, double x, double y) {
	double fx = floor(x), fy = floor(y), tx = smooth(x - fx), ty = smooth(y - fy);
	int x0 = (int)fx & (SIDE - 1), y0 = (int)fy & (SIDE - 1);
	int x1 = (x0 + 1) & (SIDE - 1), y1 = (y0 + 1) & (SIDE - 1);
	const double *upper = &noise->values[y0 * SIDE], *lower = &noise->values[y1 * SIDE];
	double top = upper[x0] + (upper[x1] - upper[x0]) * tx;
	double bottom = lower[x0] + (lower[x1] - lower[x0]) * tx;
	return top + (bottom - top) * ty;
}

double noise_at(const Noise *noise, double x, double y) {
	double sum = 0, fine = 1 / noise->scale;
	/* Each octave is moved a little so their grids don't line up. */
	for (int i = 0; i < OCTAVES; i++, fine *= 2)
		sum += noise_once(noise, x * fine + i * 31.7 + noise->drift[i].x, y * fine - i * 17.3 + noise->drift[i].y) * noise->share[i];
	return sum / noise->whole;
}

int line_simplify(Arena *arena, Vec *spots, int count, double tolerance) {
	if (count < 3) return count;
	bool *keep = arena_alloc(arena, (size_t)count);
	int(*stack)[2] = arena_alloc(arena, (size_t)count * sizeof *stack), depth = 0;
	keep[0] = keep[count - 1] = true;
	stack[depth][0] = 0;
	stack[depth++][1] = count - 1;
	while (depth > 0) {
		int from = stack[--depth][0], to = stack[depth][1], farthest = -1;
		Vec a = spots[from], b = spots[to];
		double length = hypot(b.x - a.x, b.y - a.y), far = tolerance;
		if (length == 0) length = 1e-9;
		for (int i = from + 1; i < to; i++) {
			double off = fabs((spots[i].x - a.x) * (b.y - a.y) - (spots[i].y - a.y) * (b.x - a.x)) / length;
			if (off > far + 1e-7) { /* of those as far as each other the first, however they were rounded */
				far = off;
				farthest = i;
			}
		}
		if (farthest < 0) continue;
		keep[farthest] = true;
		stack[depth][0] = from;
		stack[depth++][1] = farthest;
		stack[depth][0] = farthest;
		stack[depth++][1] = to;
	}
	int n = 0;
	for (int i = 0; i < count; i++)
		if (keep[i]) spots[n++] = spots[i];
	return n;
}

static Vec along(const Vec *spots, int count, bool closed, int at) {
	int before = at > 0 ? at - 1 : closed ? count - 1 : 0;
	int after = at < count - 1 ? at + 1 : closed ? 0 : count - 1;
	Vec a = spots[before], b = spots[after];
	double length = hypot(b.x - a.x, b.y - a.y);
	if (length == 0) length = 1;
	return (Vec){(b.x - a.x) / length, (b.y - a.y) / length};
}

void line_handles(const Vec *spots, int count, bool closed, int i, Vec *out, Vec *into) {
	int next = (i + 1) % count;
	Vec a = spots[i], b = spots[next], from = along(spots, count, closed, i);
	Vec to = along(spots, count, closed, next);
	double reach = hypot(b.x - a.x, b.y - a.y) / 3;
	*out = (Vec){a.x + from.x * reach, a.y + from.y * reach};
	*into = (Vec){b.x - to.x * reach, b.y - to.y * reach};
}

/* --- Where a grid of samples crosses a level --- */

typedef struct {
	int columns, rows, pad; /* squares; samples are one more each way */
	const double *values;
	double w, h;
	Vec most; /* samples further than this, or before 0, are taken to be there; unless it's 0 */
	bool is_centered; /* 0, 0 is its middle */
} Grid;

typedef struct {
	const Grid *grid;
	double level;
	/* By the side of a square that a crossing is on: first those that run across, then those down. */
	int (*links)[2]; /* counted from 1 */
	int *order, count; /* crossings, in the order they were come to */
} Crossings;

static Vec place_of(const Grid *g, int c, int r) {
	if (g->is_centered) return (Vec){((double)(c - g->pad) / (g->columns - g->pad * 2) - 0.5) * g->w, ((double)(r - g->pad) / (g->rows - g->pad * 2) - 0.5) * g->h};
	Vec at = {(c - g->pad) * g->w / (g->columns - g->pad * 2), (r - g->pad) * g->h / (g->rows - g->pad * 2)};
	return g->most.x > 0 ? (Vec){fmin(fmax(at.x, 0), g->most.x), fmin(fmax(at.y, 0), g->most.y)} : at;
}

static int side_across(const Grid *g, int c, int r) { return r * (g->columns + 1) + c; }
static int side_down(const Grid *g, int c, int r) {
	return (g->rows + 1) * (g->columns + 1) + r * (g->columns + 1) + c;
}

static Vec crossing_at(const Grid *g, double level, int side) {
	int stride = g->columns + 1, samples = (g->rows + 1) * stride;
	bool down = side >= samples;
	int at = down ? side - samples : side, c = at % stride, r = at / stride;
	double v1 = g->values[at], v2 = g->values[down ? at + stride : at + 1];
	double over = v2 - v1 != 0 ? v2 - v1 : 1e-9, t = fmin(fmax((level - v1) / over, 0), 1);
	Vec a = place_of(g, c, r), b = down ? place_of(g, c, r + 1) : place_of(g, c + 1, r);
	return (Vec){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

static void link_to(Crossings *x, int a, int b) {
	if (!x->links[a][0]) x->order[x->count++] = a;
	x->links[a][x->links[a][0] ? 1 : 0] = b + 1;
}

static void link_both(Crossings *x, int a, int b) {
	link_to(x, a, b);
	link_to(x, b, a);
}

static Contour walk(Arena *arena, const Crossings *x, bool *done, int *keys, int start) {
	int n = 0, at = start;
	for (bool more = true; more;) {
		done[at] = true;
		keys[n++] = at;
		more = false;
		for (int k = 0; k < 2 && !more; k++) {
			int next = x->links[at][k] - 1;
			if (next < 0 || done[next]) continue;
			at = next;
			more = true;
		}
	}
	Contour line = {arena_alloc(arena, (size_t)n * sizeof(Vec)), n, false};
	line.closed = n > 2 && (x->links[at][0] == start + 1 || x->links[at][1] == start + 1);
	for (int i = 0; i < n; i++) line.spots[i] = crossing_at(x->grid, x->level, keys[i]);
	return line;
}

/* The lines of a level, joined end to end: closed loops, or lines that run off the grid's sides. */
static Contour *contours_at(Arena *arena, const Grid *g, double level, int *count) {
	size_t sides = (size_t)(g->rows + 1) * (g->columns + 1) * 2;
	Crossings x = {.grid = g, .level = level, .links = arena_alloc(arena, sides * sizeof(int[2])),
		.order = arena_alloc(arena, sides * sizeof(int))};
	for (int r = 0; r < g->rows; r++) {
		for (int c = 0; c < g->columns; c++) {
			const double *upper = &g->values[r * (g->columns + 1) + c], *lower = upper + g->columns + 1;
			double tl = upper[0], tr = upper[1], br = lower[1], bl = lower[0];
			int index = (tl >= level) << 3 | (tr >= level) << 2 | (br >= level) << 1 | (bl >= level);
			if (index == 0 || index == 15) continue;
			int top = side_across(g, c, r), bottom = side_across(g, c, r + 1);
			int left = side_down(g, c, r), right = side_down(g, c + 1, r);
			/* Where four corners disagree two ways, the middle decides. */
			bool high = (tl + tr + br + bl) / 4 >= level;
			if (index == 5 || index == 10) {
				if ((index == 5) == high) {
					link_both(&x, left, top);
					link_both(&x, bottom, right);
				} else {
					link_both(&x, top, right);
					link_both(&x, left, bottom);
				}
				continue;
			}
			switch (index > 7 ? 15 - index : index) {
			case 1: link_both(&x, left, bottom); break;
			case 2: link_both(&x, bottom, right); break;
			case 3: link_both(&x, left, right); break;
			case 4: link_both(&x, top, right); break;
			case 6: link_both(&x, top, bottom); break;
			default: link_both(&x, left, top);
			}
		}
	}
	Contour *lines = arena_alloc(arena, ((size_t)x.count + 1) * sizeof(Contour));
	bool *done = arena_alloc(arena, sides);
	int *keys = arena_alloc(arena, ((size_t)x.count + 1) * sizeof(int));
	*count = 0;
	/* From the ends of open lines first, then round what's left, which is loops. */
	for (int loops = 0; loops < 2; loops++)
		for (int i = 0; i < x.count; i++)
			if (!done[x.order[i]] && (loops || !x.links[x.order[i]][1]))
				lines[(*count)++] = walk(arena, &x, done, keys, x.order[i]);
	return lines;
}

Contour *box_contours(Arena *arena, const double *values, int columns, int rows, double w, double h, double level,
	int *count) {
	Grid grid = {columns, rows, 1, values, w, h, {w, h}, false};
	return contours_at(arena, &grid, level, count);
}

Contour *step_contours(Arena *arena, const double *values, int columns, int rows, double step, Vec most, double level, int *count) {
	Grid grid = {columns, rows, 0, values, columns * step, rows * step, most, false};
	return contours_at(arena, &grid, level, count);
}

Contour *field_contours(Arena *arena, const double *values, int columns, int rows, double wide, double tall, bool has_rim, double level, int *count) {
	Grid grid = {columns, rows, has_rim, values, wide, tall, {0, 0}, true};
	return contours_at(arena, &grid, level, count);
}

bool contour_holds(const Contour *outline, Vec at) {
	bool inside = false;
	for (int i = 0, j = outline->n - 1; i < outline->n; j = i++) {
		Vec a = outline->spots[i], b = outline->spots[j];
		if ((a.y > at.y) != (b.y > at.y) && at.x < (b.x - a.x) * (at.y - a.y) / (b.y - a.y) + a.x)
			inside = !inside;
	}
	return inside;
}

/* --- The map --- */

static bool on_edge(const Maker *m, Vec at) {
	return fabs(at.x) < 0.01 || fabs(at.x - m->w) < 0.01 || fabs(at.y) < 0.01 || fabs(at.y - m->h) < 0.01;
}

/* A side of a contour as a curve, without its last point. Along the box's edge it stays straight,
 * so nothing bulges past it. */
static void path_contour(Maker *m, Path *path, const Contour *line, int i) {
	Vec a = line->spots[i], b = line->spots[(i + 1) % line->n], out, into;
	line_handles(line->spots, line->n, line->closed, i, &out, &into);
	if (on_edge(m, a) && on_edge(m, b)) path_add(m, path, a);
	else path_curve(m, path, a, on_edge(m, a) ? a : out, on_edge(m, b) ? b : into, b);
}

static Grid land(Maker *m, double step, int pad) {
	const Pattern *p = m->p;
	Noise noise = noise_make(m->arena, p->seed, fmax(p->size, 4) * 4, p->stray);
	Grid g = {.columns = (int)fmax(ceil(m->w / step), 1) + pad * 2,
		.rows = (int)fmax(ceil(m->h / step), 1) + pad * 2, .pad = pad, .w = m->w, .h = m->h};
	int stride = g.columns + 1, samples = stride * (g.rows + 1);
	double low = INFINITY, high = -INFINITY, relief = 0.6 + p->height * 1.6, lowland = fmin(p->gap, 0.4);
	double *values = arena_alloc(m->arena, (size_t)samples * sizeof(double));
	g.values = values;
	noise_drift(&noise, p->finish.field_shift, p->finish.field_reach);
	for (int i = 0; i < samples; i++) {
		int c = i % stride, r = i / stride;
		/* A band is closed round the box's edge: what's a step outside it counts as lowest. */
		if (c < pad || r < pad || c > g.columns - pad || r > g.rows - pad) {
			values[i] = NAN;
			continue;
		}
		Vec at = place_of(&g, c, r);
		values[i] = noise_at(&noise, at.x, at.y);
		low = fmin(low, values[i]);
		high = fmax(high, values[i]);
	}
	/* Spread over what the field reaches here, so every level shows. */
	double range = high - low != 0 ? high - low : 1;
	for (int i = 0; i < samples; i++)
		values[i] = isnan(values[i]) ? -1 :
			fmax(pow((values[i] - low) / range, relief) - lowland, 0) / (1 - lowland);
	return g;
}

/* The lines of a level with fewer places, and without loops too small to see. */
static Contour *lines_of(Maker *m, const Grid *grid, double level, double step, int *count) {
	int all, n = 0;
	Contour *lines = contours_at(m->arena, grid, level, &all);
	for (int i = 0; i < all; i++) {
		Contour line = lines[i];
		for (int k = 0; k < line.n; k++)
			line.spots[k] = (Vec){fmin(fmax(line.spots[k].x, 0), m->w), fmin(fmax(line.spots[k].y, 0), m->h)};
		line.n = line_simplify(m->arena, line.spots, line.n, step * 0.12);
		if (line.n < (line.closed ? 3 : 2)) continue;
		if (line.closed && poly_area((Poly){line.spots, line.n}) <= step * step * 4) continue;
		lines[n++] = line;
	}
	*count = n;
	return lines;
}

/* The land above a level. What's inside an odd number of loops is a hollow in it: left out. */
static void add_height(Maker *m, const Contour *lines, int count, Rgba color) {
	Item *item = add_item(m, I_FILL, color);
	for (int i = 0; i < count; i++) {
		int around = 0;
		for (int k = 0; k < count; k++) around += k != i && contour_holds(&lines[k], lines[i].spots[0]);
		Path path = {0};
		for (int k = 0; k < lines[i].n - !lines[i].closed; k++) path_contour(m, &path, &lines[i], k);
		if (!lines[i].closed) path_add(m, &path, lines[i].spots[lines[i].n - 1]);
		bool hollow = around % 2, runs_back = poly_signed_area((Poly){path.p, path.n}) < 0;
		for (int a = 0, b = path.n - 1; hollow != runs_back && a < b; a++, b--) {
			Vec kept = path.p[a];
			path.p[a] = path.p[b];
			path.p[b] = kept;
		}
		add_outline(m, item, &path);
	}
}

/* The lines round a level. Those round a band leave out the box's edge, where it's closed round. */
static Item *add_level(Maker *m, const Contour *lines, int count, Rgba color, bool banded, bool heavy) {
	Polys drawn = {0};
	for (int i = 0; i < count; i++) {
		Path path = {0};
		for (int k = 0; k < lines[i].n - !lines[i].closed; k++) {
			Vec a = lines[i].spots[k], b = lines[i].spots[(k + 1) % lines[i].n];
			bool hidden = banded && on_edge(m, a) && on_edge(m, b);
			if (!hidden) path_contour(m, &path, &lines[i], k);
			if (!hidden && k + 1 < lines[i].n - !lines[i].closed) continue;
			if (!hidden) path_add(m, &path, b);
			else if (path.n) path_add(m, &path, a);
			if (path.n) polys_add(m->arena, &drawn, path.p, path.n);
			path = (Path){0};
		}
	}
	return add_lines(m, drawn, T_OPEN, color, m->p->line_width * (heavy ? 2.2 : 1));
}

/* Contours over hills made of noise: the lines alone, every so many heavier; the land at each height a
 * band of its own colour; or a map, bands with their lines drawn over them. */
void add_contours(Maker *m) {
	const Pattern *p = m->p;
	const int every = p->finish.heavy_every, levels = p->count < 1 ? 1 : p->count < 40 ? p->count : 40;
	bool bands = p->variant != V_CONTOUR_LINES, map = p->variant == V_CONTOUR_MAP;
	/* With outlines as well, as old links have it, the colour chosen and the side are for those. */
	bool plain = !map || !p->has_lines;
	enum Side side = map && plain ? p->finish.side : S_CENTER;
	double step = fmax(fmax(fmin(p->size / 5, 12), sqrt(m->w * m->h / 16000)), 1.5);
	Grid grid = land(m, step, bands ? 1 : 0);
	add_backdrop(m);
	/* A map's lines go over all its bands, so none is covered by the band above; to one side of the
	 * edge, each goes by its own band. */
	for (int part = 0; part < (map && side == S_CENTER ? 2 : 1); part++) {
		for (int level = 0; level < levels; level++) {
			int count;
			Contour *lines = lines_of(m, &grid, (level + 1.0) / (levels + 1), step, &count);
			if (!count) continue;
			bool heavy = every > 0 && (level + 1) % every == 0 && levels >= every;
			if (!bands) {
				add_level(m, lines, count, own_line(p, mark_ramp(p, levels == 1 ? 1 : (double)level / (levels - 1))),
					false, heavy);
				continue;
			}
			Rgba color = color_ramp(p->colors, p->color_count, (level + 1.0) / levels);
			Rgba ink = color_mix(color, (Rgba){0, 0, 0, 255}, heavy ? 0.5 : 0.32);
			if (plain) ink = own_line(p, ink);
			if (part == 1) {
				add_level(m, lines, count, ink, true, heavy);
				continue;
			}
			if (map && side == S_OUTSIDE) add_level(m, lines, count, ink, true, heavy)->width *= 2;
			add_height(m, lines, count, color);
			if (map && side == S_INSIDE) {
				Polys *within = arena_alloc(m->arena, sizeof *within);
				*within = m->scene.items[m->scene.count - 1].shape;
				Item *line = add_level(m, lines, count, ink, true, heavy);
				line->width *= 2;
				line->within = within;
			}
		}
	}
}
