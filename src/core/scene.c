#include "scene.h"

#include <math.h>
#include <stdio.h>

#include "color.h"
#include "mesh.h"
#include "num.h"

#define TAU 6.283185307179586

typedef struct {
	Arena *arena;
	const Pattern *p;
	double w, h;
	Scene scene;
	int room;
} Maker;

static Item *add_item(Maker *m, enum ItemType type, Rgba color) {
	if (m->scene.count == m->room) {
		int room = m->room ? m->room * 2 : 64;
		Item *grown = arena_alloc(m->arena, (size_t)room * sizeof(Item));
		for (int i = 0; i < m->scene.count; i++) grown[i] = m->scene.items[i];
		m->scene.items = grown;
		m->room = room;
	}
	Item *item = &m->scene.items[m->scene.count++];
	*item = (Item){.type = type, .color = color, .opacity = 1};
	return item;
}

static Vec middle_of(Poly poly) {
	Vec at = {0, 0};
	for (int i = 0; i < poly.n; i++) {
		at.x += poly.p[i].x / poly.n;
		at.y += poly.p[i].y / poly.n;
	}
	return at;
}

static double wrap(double x) { return x - floor(x); }

/* How far along the gradient a place is, 0 to 1. */
static double share_at(const Maker *m, Vec at) {
	const Pattern *p = m->p;
	double dx = at.x - m->w / 2, dy = at.y - m->h / 2, corner = hypot(m->w, m->h) / 2;
	if (p->shape == G_RADIAL) return fmin(hypot(dx, dy) / corner, 1);
	if (p->shape == G_LINEAR) {
		/* Stripes run along the angle, so their colours run across it. */
		double angle = (p->angle + (p->kind == K_STRIPES ? 90 : 0)) * TAU / 360;
		double c = cos(angle), s = sin(angle), reach = (fabs(c) * m->w + fabs(s) * m->h) / 2;
		return fmin(fmax((dx * c + dy * s + reach) / (2 * reach), 0), 1);
	}
	double turn = (atan2(dy, dx) - p->angle * TAU / 360) / TAU;
	return wrap(turn + (p->shape == G_SPIRAL ? 2 * hypot(dx, dy) / corner : 0));
}

/* Between the colours at even stops, as a canvas gradient mixes them. */
static Rgba gradient_at(const Pattern *p, double share) {
	Rgba stops[7];
	int n = p->color_count;
	for (int i = 0; i < n; i++) stops[i] = p->colors[i];
	if (p->shape == G_SPIRAL) {
		/* There and back through the colours, so the coil has no seam. */
		for (int i = n - 2; i >= 0; i--) stops[n + (n - 2 - i)] = p->colors[i];
		n = 2 * n - 1;
		share = wrap(share);
	}
	if (n == 1) return stops[0];
	double at = fmin(fmax(share, 0), 1) * (n - 1);
	int from = (int)fmin(floor(at), n - 2);
	double t = at - from;
	Rgba a = stops[from], b = stops[from + 1];
	return (Rgba){(uint8_t)js_round(a.r + (b.r - a.r) * t), (uint8_t)js_round(a.g + (b.g - a.g) * t),
		(uint8_t)js_round(a.b + (b.b - a.b) * t), 255};
}

/* Lighter or darker by which way the cell lies from the middle: the light is up and right. */
static Rgba facet_at(const Maker *m, Vec at, double stray) {
	const double angle = -60 * TAU / 360, contrast = 0.5, variation = 0.45;
	double reach = fmax(m->w, m->h) / 2;
	double facing = ((at.x - m->w / 2) * cos(angle) + (at.y - m->h / 2) * sin(angle)) / reach;
	double lit = (fmin(fmax(facing, -1), 1) + 1) / 2;
	return color_shade(m->p->colors[0], (lit - 0.5 + stray * variation) * contrast);
}

static void add_mesh(Maker *m) {
	const double cell_variation = 0.16;
	const Pattern *p = m->p;
	Topology topology = topology_find(m->arena, mesh_cells(m->arena, p, m->w, m->h));
	Rng deal = rng_make((double)p->seed * 7919 + 13);
	/* Linjal's cells stray by their random names; these get names from the seed. */
	Rng names = rng_make((double)p->seed * 6007 + 29);
	for (int i = 0; i < topology.cells.n; i++) {
		char key[32];
		snprintf(key, sizeof key, "%.0f", rng_next(&names) * 4294967296.0);
		double stray = hash_unit(key) - 0.5;
		Vec at = middle_of(topology.cells.v[i]);
		Rgba color = p->coloring == C_PALETTE ? p->colors[(int)(rng_next(&deal) * p->color_count)]
			: p->coloring == C_FACETS ? facet_at(m, at, stray)
			: gradient_at(p, share_at(m, at) + stray * cell_variation);
		Item *item = add_item(m, I_MESH_CELL, color);
		item->shape = (Polys){&topology.cells.v[i], 1, 1};
	}
	if (!p->has_lines) return;
	Item *line = add_item(m, I_LINE, color_mix(p->colors[0], (Rgba){0, 0, 0, 255}, 0.55));
	line->chains = topology.chains;
	line->chain_count = topology.chain_count;
	line->width = p->line_width;
	line->round_cap = p->line != L_DASHED;
	if (p->line == L_DASHED) {
		line->dash = p->line_width * 4;
		line->gap = p->line_width * 3;
	} else if (p->line == L_DOTTED) {
		/* A dash too short to see, with round ends: a row of dots. */
		line->dash = 0.01;
		line->gap = p->line_width * 2.5;
	}
}

/* An outline as it's being made. */
typedef struct {
	Vec *p;
	int n, room;
} Path;

static void path_add(Maker *m, Path *path, Vec at) {
	if (path->n == path->room) {
		int room = path->room ? path->room * 2 : 64;
		Vec *grown = arena_alloc(m->arena, (size_t)room * sizeof(Vec));
		for (int i = 0; i < path->n; i++) grown[i] = path->p[i];
		path->p = grown;
		path->room = room;
	}
	path->p[path->n++] = at;
}

/* A curve from `a` to `d`, without `d`, in steps that lie within 0.05 of it. */
static void path_curve(Maker *m, Path *path, Vec a, Vec b, Vec c, Vec d) {
	double bend = fmax(hypot(a.x - 2 * b.x + c.x, a.y - 2 * b.y + c.y),
		hypot(b.x - 2 * c.x + d.x, b.y - 2 * c.y + d.y));
	int n = (int)fmax(ceil(sqrt(bend * 0.75 / 0.05)), 1);
	for (int i = 0; i < n; i++) {
		double t = (double)i / n, u = 1 - t;
		double wa = u * u * u, wb = 3 * u * u * t, wc = 3 * u * t * t, wd = t * t * t;
		path_add(m, path, (Vec){wa * a.x + wb * b.x + wc * c.x + wd * d.x,
			wa * a.y + wb * b.y + wc * c.y + wd * d.y});
	}
}

static void add_outline(Maker *m, Item *item, const Path *path) {
	polys_add(m->arena, &item->shape, path->p, path->n);
}

static void add_circle(Maker *m, Item *item, Vec at, double radius) {
	const double k = radius * 0.5522847498; /* a quarter of a circle as one curve */
	double x = at.x, y = at.y, r = radius;
	Path path = {0};
	path_curve(m, &path, (Vec){x + r, y}, (Vec){x + r, y + k}, (Vec){x + k, y + r}, (Vec){x, y + r});
	path_curve(m, &path, (Vec){x, y + r}, (Vec){x - k, y + r}, (Vec){x - r, y + k}, (Vec){x - r, y});
	path_curve(m, &path, (Vec){x - r, y}, (Vec){x - r, y - k}, (Vec){x - k, y - r}, (Vec){x, y - r});
	path_curve(m, &path, (Vec){x, y - r}, (Vec){x + k, y - r}, (Vec){x + r, y - k}, (Vec){x + r, y});
	add_outline(m, item, &path);
}

static void add_backdrop(Maker *m, Rgba color) {
	Item *item = add_item(m, I_FILL, color);
	polys_add(m->arena, &item->shape, (Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4);
}

/* How a smooth line leans at a point: a third of the way along between its neighbours. */
static Vec lean(Vec before, Vec after) {
	return (Vec){(after.x - before.x) / 6, (after.y - before.y) / 6};
}

static void path_smooth(Maker *m, Path *path, Vec from, Vec out, Vec to, Vec into) {
	path_curve(m, path, from, (Vec){from.x + out.x, from.y + out.y},
		(Vec){to.x - into.x, to.y - into.y}, to);
}

/* Waves, peaks and steps: bands from their own line down to the bottom, the nearest last. */
static void add_layers(Maker *m) {
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	int layers = p->count < 24 ? p->count : 24;
	int bends = (int)fmin(fmax(js_round(m->w / fmax(p->size, 4)), 1), 200);
	add_backdrop(m, p->colors[0]);
	for (int layer = 0; layer < layers; layer++) {
		double level = m->h * (layer + 0.9) / (layers + 0.9);
		double swing = m->h / (layers + 1) * p->height * 0.95;
		Vec line[201];
		for (int i = 0; i <= bends; i++) line[i].y = level + (rng_next(&rng) - 0.5) * 2 * swing;
		for (int i = 0; i <= bends; i++) {
			/* Peaks don't stand at even distances. */
			bool drifts = p->kind == K_PEAKS && i > 0 && i < bends;
			line[i].x = (i + (drifts ? (rng_next(&rng) - 0.5) * 0.7 : 0)) * m->w / bends;
		}
		Path path = {0};
		for (int i = 0; i < bends; i++) {
			Vec a = line[i], b = line[i + 1];
			if (p->kind == K_WAVES) {
				path_smooth(m, &path, a, lean(line[i > 0 ? i - 1 : 0], b), b,
					lean(a, line[i + 2 <= bends ? i + 2 : bends]));
			} else {
				path_add(m, &path, a);
				if (p->kind == K_STEPS) path_add(m, &path, (Vec){b.x, a.y});
			}
		}
		if (p->kind != K_STEPS) path_add(m, &path, line[bends]);
		path_add(m, &path, (Vec){m->w, m->h});
		path_add(m, &path, (Vec){0, m->h});
		Rgba color = color_ramp(p->colors, p->color_count, (layer + 1.0) / layers);
		add_outline(m, add_item(m, I_FILL, color), &path);
	}
}

/* Circles strewn over the box without touching. */
static void add_bubbles(Maker *m) {
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	struct Bubble {
		Vec at;
		double radius;
		int color;
	} *placed = arena_alloc(m->arena, (size_t)p->count * sizeof *placed);
	int n = 0;
	for (int tries = 0; n < p->count && tries < p->count * 40; tries++) {
		double first = rng_next(&rng), radius = fmax(p->size * (0.25 + first * rng_next(&rng) * 1.5), 1);
		Vec at;
		at.x = radius + rng_next(&rng) * fmax(m->w - radius * 2, 0);
		at.y = radius + rng_next(&rng) * fmax(m->h - radius * 2, 0);
		bool clear = true;
		for (int i = 0; clear && i < n; i++)
			clear = hypot(at.x - placed[i].at.x, at.y - placed[i].at.y) >
				radius + placed[i].radius + p->size * 0.12;
		if (clear) {
			placed[n] = (struct Bubble){at, radius, (int)(rng_next(&rng) * p->color_count)};
			n++;
		}
	}
	for (int color = 0; color < p->color_count; color++) {
		Item *item = NULL;
		for (int i = 0; i < n; i++) {
			if (placed[i].color != color) continue;
			if (!item) item = add_item(m, I_FILL, p->colors[color]);
			add_circle(m, item, placed[i].at, placed[i].radius);
		}
	}
}

/* Rings round the middle, the widest first, cut off at the box's edges. */
static void add_rings(Maker *m) {
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	int rings = p->count < 60 ? p->count : 60;
	double far = hypot(m->w / 2, m->h / 2), radius = far, whole = 0;
	/* Each ring's own width, some wider than others; together they reach the corners. */
	double *widths = arena_alloc(m->arena, (size_t)rings * sizeof(double));
	for (int i = 0; i < rings; i++) {
		widths[i] = 1 + (rng_next(&rng) - 0.5) * 1.6 * p->stray;
		whole += widths[i];
	}
	for (int ring = 0; ring < rings; ring++) {
		Vec circle[96];
		for (int i = 0; i < 96; i++) {
			double angle = TAU * i / 96;
			circle[i] = (Vec){m->w / 2 + cos(angle) * radius, m->h / 2 + sin(angle) * radius};
		}
		radius -= far * widths[ring] / whole;
		Poly kept = poly_in_box(m->arena, (Poly){circle, 96}, m->w, m->h);
		if (kept.n < 3) continue;
		double share = rings == 1 ? 1 : (double)ring / (rings - 1);
		Item *item = add_item(m, I_FILL, color_ramp(p->colors, p->color_count, share));
		polys_add(m->arena, &item->shape, kept.p, kept.n);
	}
}

/* Dots in rows, growing and changing colour along the angle as in a halftone. */
static void add_dots(Maker *m) {
	const double most_dots = 1600;
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	double step = fmax(fmax(p->size, sqrt(m->w * m->h / most_dots)), 3);
	double turn = p->angle * TAU / 360, c = cos(turn), s = sin(turn);
	double low = fmin(c, 0) * m->w + fmin(s, 0) * m->h, high = fmax(c, 0) * m->w + fmax(s, 0) * m->h;
	int bands = p->color_count * 2 - 1;
	int rows = (int)fmax(floor(m->h / (step * 0.866)), 1);
	int columns = (int)fmax(floor(m->w / step), 1);
	for (int band = 0; band < bands; band++) {
		/* Every band goes over the same dots, and keeps its own. */
		Rng again = rng;
		Item *item = NULL;
		for (int row = 0; row < rows; row++) {
			for (int column = 0; column < columns - row % 2; column++) {
				Vec at = {(column + 0.5 + row % 2 / 2.0) * (m->w / columns), (row + 0.5) * (m->h / rows)};
				double share = (at.x * c + at.y * s - low) / fmax(high - low, 1e-6);
				double radius = step * (0.12 + share * 0.3) * (1 + (rng_next(&again) - 0.5) * p->stray);
				if ((int)fmin(floor(share * bands), bands - 1) != band) continue;
				if (!item)
					item = add_item(m, I_FILL,
						color_ramp(p->colors, p->color_count, (double)band / (bands - 1)));
				add_circle(m, item, at, fmax(fmin(radius, step * 0.48), 0.5));
			}
		}
	}
}

/* Soft round shapes on a backdrop, each a smooth line through points round its middle. */
static void add_blobs(Maker *m) {
	enum { BENDS = 7 };
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	add_backdrop(m, p->colors[0]);
	for (int blob = 0; blob < p->count && blob < 60; blob++) {
		/* No larger than fits the box, and wholly inside it. */
		double reach = fmin(p->size * (0.7 + rng_next(&rng) * 1.1), fmin(m->w, m->h) / 2);
		Vec middle, spots[BENDS];
		middle.x = reach + rng_next(&rng) * (m->w - reach * 2);
		middle.y = reach + rng_next(&rng) * (m->h - reach * 2);
		for (int i = 0; i < BENDS; i++) {
			double angle = TAU * (i + (rng_next(&rng) - 0.5) * 0.5 * p->stray) / BENDS;
			double far = reach * (1 - rng_next(&rng) * 0.55 * p->stray);
			spots[i] = (Vec){middle.x + cos(angle) * far, middle.y + sin(angle) * far};
		}
		Path path = {0};
		for (int i = 0; i < BENDS; i++) {
			Vec before = spots[(i + BENDS - 1) % BENDS], a = spots[i], b = spots[(i + 1) % BENDS];
			path_smooth(m, &path, a, lean(before, b), b, lean(a, spots[(i + 2) % BENDS]));
		}
		Rgba color = p->colors[1 + (int)(rng_next(&rng) * (p->color_count - 1))];
		Item *item = add_item(m, I_FILL, color);
		item->opacity = 0.85;
		add_outline(m, item, &path);
	}
}

/* Soft patches of colour that run into one another. */
static void add_wash(Maker *m) {
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	add_backdrop(m, p->colors[0]);
	for (int patch = 0; patch < p->count && patch < 24; patch++) {
		Item *item = add_item(m, I_RADIAL, p->colors[1 + patch % (p->color_count - 1)]);
		double longer = fmax(m->w, m->h);
		double reach = p->size * 4 * (0.7 + rng_next(&rng) * 0.6) / longer;
		item->radius = fmin(fmax(reach, 0.05), 1.5) * longer;
		item->center.x = rng_next(&rng) * m->w;
		item->center.y = rng_next(&rng) * m->h;
	}
}

Scene scene_make(Arena *arena, const Pattern *pattern, double w, double h) {
	Maker m = {arena, pattern, w, h, {w, h, {0x07, 0x08, 0x0b, 255}, NULL, 0}, 0};
	switch (pattern->kind) {
	case K_WAVES:
	case K_PEAKS:
	case K_STEPS: add_layers(&m); break;
	case K_BUBBLES: add_bubbles(&m); break;
	case K_RINGS: add_rings(&m); break;
	case K_DOTS: add_dots(&m); break;
	case K_BLOBS: add_blobs(&m); break;
	case K_WASH: add_wash(&m); break;
	default: add_mesh(&m);
	}
	return m.scene;
}
