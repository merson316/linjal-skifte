#include "scene.h"

#include <math.h>
#include <stdio.h>

#include "color.h"
#include "crop.h"
#include "mesh.h"
#include "num.h"
#include "scene_parts.h"

Item *add_item(Maker *m, enum ItemType type, Rgba color) {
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

Layer *add_layer(Maker *m) {
	end_layer(m);
	if (m->scene.layer_count == m->layer_room) {
		int room = m->layer_room ? m->layer_room * 2 : 32;
		Layer *grown = arena_alloc(m->arena, (size_t)room * sizeof(Layer));
		for (int i = 0; i < m->scene.layer_count; i++) grown[i] = m->scene.layers[i];
		m->scene.layers = grown;
		m->layer_room = room;
	}
	Layer *layer = &m->scene.layers[m->scene.layer_count++];
	*layer = (Layer){.first = m->scene.count, .count = -1, .opacity = 1};
	return layer;
}

void end_layer(Maker *m) {
	if (!m->scene.layer_count) return;
	Layer *last = &m->scene.layers[m->scene.layer_count - 1];
	if (last->count >= 0) return;
	last->count = m->scene.count - last->first;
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
	/* Round shapes are round the pattern's own middle, and a slope is across the whole box. */
	Vec middle = p->shape == G_LINEAR ? (Vec){m->w / 2, m->h / 2} : center_at(m);
	double dx = at.x - middle.x, dy = at.y - middle.y, corner = farthest_corner(m);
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

/* With uneven shares each colour is in the middle of its own: how far along that is if all the
 * colours were as far apart. */
static double evened(const Pattern *p, double share) {
	double first = pattern_share(p, 0) / 2, whole = 1 - first - pattern_share(p, p->color_count - 1) / 2;
	double at = 0;
	share = fmin(fmax(share, 0), 1);
	for (int i = 0; i < p->color_count - 1; i++) {
		double wide = (pattern_share(p, i) + pattern_share(p, i + 1)) / 2 / whole;
		if (share <= at + wide) return (i + (wide > 0 ? (share - at) / wide : 0)) / (p->color_count - 1);
		at += wide;
	}
	return 1;
}

/* A colour dealt to a cell, each as often as its share says. */
static Rgba dealt(const Pattern *p, double left) {
	if (!p->share_count) return p->colors[(int)(left * p->color_count)];
	int i = 0;
	while (i < p->color_count - 1 && (left -= pattern_share(p, i)) >= 0) i++;
	return p->colors[i];
}

static Rgba gradient_at(const Pattern *p, double share) {
	Rgba stops[2 * MOST_COLORS - 1];
	int n = p->color_count;
	for (int i = 0; i < n; i++) stops[i] = p->colors[i];
	if (p->shape == G_SPIRAL) {
		/* There and back through the colours, so the coil has no seam. */
		for (int i = n - 2; i >= 0; i--) stops[n + (n - 2 - i)] = p->colors[i];
		n = 2 * n - 1;
		share = wrap(share);
	}
	if (n == 1) return stops[0];
	if (p->share_count && p->shape != G_SPIRAL) share = evened(p, share);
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

/* A colour for each cell with no two that share a side alike, where that can be helped: each takes
 * one at random from those its neighbours so far haven't. */
static int *neighbourly(Maker *m, const Topology *topology, int cells) {
	const int colors = m->p->color_count;
	Rng rng = rng_make((double)m->p->seed * 7919 + 29);
	/* The cells on each side: two, or rarely more. */
	int *first = arena_alloc(m->arena, ((size_t)topology->side_count + 2) * sizeof(int)), total = 0;
	for (int i = 0; i < cells; i++) {
		for (int k = 0; k < topology->sides[i].n; k++) first[topology->sides[i].v[k] + 2]++;
		total += topology->sides[i].n;
	}
	for (int i = 2; i < topology->side_count + 2; i++) first[i] += first[i - 1];
	int *on = arena_alloc(m->arena, ((size_t)total + 1) * sizeof(int));
	for (int i = 0; i < cells; i++)
		for (int k = 0; k < topology->sides[i].n; k++) on[first[topology->sides[i].v[k] + 1]++] = i;
	int *tile = arena_alloc(m->arena, ((size_t)cells + 1) * sizeof(int));
	for (int i = 0; i < cells; i++) tile[i] = -1;
	for (int i = 0; i < cells; i++) {
		bool near[MOST_COLORS] = {false};
		for (int k = 0; k < topology->sides[i].n; k++) {
			int side = topology->sides[i].v[k];
			for (int at = first[side]; at < first[side + 1]; at++)
				if (on[at] != i && tile[on[at]] >= 0) near[tile[on[at]]] = true;
		}
		int free[MOST_COLORS], count = 0;
		for (int k = 0; k < colors; k++)
			if (!near[k]) free[count++] = k;
		tile[i] = count ? free[(int)(rng_next(&rng) * count)] : (int)(rng_next(&rng) * colors);
	}
	return tile;
}

void set_stroke(Item *line, const Pattern *p, double width) {
	const Finish *f = &p->finish;
	line->width = width;
	line->cap = p->line == L_DASHED ? CAP_BUTT : CAP_ROUND;
	if (p->line == L_DASHED) {
		line->dash = width * 4 * f->dash_scale;
		line->gap = width * 3 * f->gap_scale;
	} else if (p->line == L_DOTTED) {
		/* A dash too short to see, with round ends: a row of dots. */
		line->dash = 0.01;
		line->gap = width * 2.5 * f->gap_scale;
	}
	if (f->ends != E_AUTO && p->line != L_DOTTED)
		line->cap = f->ends == E_FLAT ? CAP_BUTT : f->ends == E_SQUARE ? CAP_SQUARE : CAP_ROUND;
	line->dash_from = -f->dash_offset * (line->dash + line->gap);
	line->opacity = f->line_opacity;
	/* Dashes less than a pixel apart are too fine to see one by one, and there may be a million: a
	 * fainter line instead. What seeds give is never so fine, so only a link's lines come to this. */
	double whole = line->dash + line->gap;
	if (whole > 0 && whole < 1) {
		line->opacity *= fmin((p->line == L_DOTTED ? width : line->dash) / whole, 1);
		line->dash = line->gap = 0;
	}
}

/* The colour of the lines between cells and round shapes: a darker shade of the first. */
Rgba outline_color(const Pattern *p) {
	return own_line(p, color_mix(p->colors[0], (Rgba){0, 0, 0, 255}, 0.55));
}

static void add_mesh(Maker *m) {
	const double cell_variation = 0.16;
	const Pattern *p = m->p;
	Tiling tiling = mesh_tiling(m->arena, p, m->w, m->h);
	Topology topology = topology_find(m->arena, tiling.cells, p->old ? T_OLD : 0);
	const int *tile = tiling.tile;
	if (p->coloring == C_TILED && !tile) tile = neighbourly(m, &topology, tiling.cells.n);
	Rng deal = rng_make((double)p->seed * 7919 + 13);
	/* Linjal's cells stray by their random names; these get names from the seed. */
	Rng names = rng_make((double)p->seed * 6007 + 29);
	for (int i = 0; i < topology.cells.n; i++) {
		char key[32];
		snprintf(key, sizeof key, "%u", (unsigned)(rng_next(&names) * 4294967296.0));
		double stray = hash_unit(key) - 0.5, shade = tiling.shade ? tiling.shade[i] : 0;
		bool shaded = shade != 0;
		shade *= p->finish.shade_strength;
		Vec at = middle_of(topology.cells.v[i]);
		Rgba color;
		switch (p->coloring) {
		case C_PALETTE: color = dealt(p, rng_next(&deal)); break;
		case C_TILED: color = p->colors[tile[i]]; break;
		case C_FACETS: color = facet_at(m, at, stray); break;
		default: color = gradient_at(p, share_at(m, at) + (shaded ? 0 : stray * cell_variation));
		}
		if (shade != 0 && (p->coloring == C_PALETTE || p->coloring == C_GRADIENT))
			color = color_shade(color, shade);
		Item *item = add_item(m, I_MESH_CELL, color);
		item->shape = (Polys){&topology.cells.v[i], 1, 1};
	}
	if (!p->has_lines) return;
	Item *line = add_item(m, I_LINE, outline_color(p));
	line->chains = topology.chains;
	line->chain_count = topology.chain_count;
	set_stroke(line, p, p->line_width);
}

Item *add_lines(Maker *m, Polys lines, int how, Rgba color, double width) {
	Topology topology = topology_find(m->arena, lines, how);
	Item *line = add_item(m, I_LINE, color);
	line->chains = topology.chains;
	line->chain_count = topology.chain_count;
	set_stroke(line, m->p, width);
	return line;
}

/* To one side of its edge a line is twice as wide, and half of it doesn't show: outside it lies under the shape, and
 * inside only over it. */
void add_outlined(Maker *m, const Item *filled) {
	enum Side side = m->p->finish.side;
	if (side != S_OUTSIDE) *add_item(m, I_FILL, (Rgba){0}) = *filled;
	/* Arches that touch are one shape, with no line between them; what's seen of a city's houses is in pieces. */
	int how = m->p->kind == K_ARCHES ? T_DROP_SHARED : m->p->kind == K_CITY || m->p->kind == K_GLASS_LIGHTS || m->p->kind == K_READOUTS || m->p->kind == K_FIGURES ? T_APART : 0;
	Item *line = add_lines(m, filled->shape, how, outline_color(m->p), m->p->line_width);
	line->opacity *= filled->paint || filled->grain ? 1 : filled->opacity;
	if (side != S_CENTER) line->width *= 2;
	if (side == S_INSIDE) line->within = &filled->shape;
	if (side == S_OUTSIDE) *add_item(m, I_FILL, (Rgba){0}) = *filled;
}

/* Filled shapes outlined: each but what they lie on, under those over it. */
static void add_outlines(Maker *m) {
	Scene filled = m->scene;
	m->scene.items = NULL;
	m->scene.count = m->room = 0;
	for (int i = 0; i < filled.count; i++) {
		if (filled.items[i].type == I_FILL && !(i == 0 && m->has_backdrop)) add_outlined(m, &filled.items[i]);
		else *add_item(m, I_FILL, (Rgba){0}) = filled.items[i];
	}
}

void path_add(Maker *m, Path *path, Vec at) {
	if (path->n == path->room) {
		int room = path->room ? path->room * 2 : 64;
		Vec *grown = arena_alloc(m->arena, (size_t)room * sizeof(Vec));
		for (int i = 0; i < path->n; i++) grown[i] = path->p[i];
		path->p = grown;
		path->room = room;
	}
	path->p[path->n++] = at;
}

void path_curve(Maker *m, Path *path, Vec a, Vec b, Vec c, Vec d) {
	double bend = fmax(hypot(a.x - 2 * b.x + c.x, a.y - 2 * b.y + c.y),
		hypot(b.x - 2 * c.x + d.x, b.y - 2 * c.y + d.y));
	int n = (int)fmax(ceil(sqrt(bend * 0.75 / 0.05 * m->zoom)), 1);
	for (int i = 0; i < n; i++) {
		double t = (double)i / n, u = 1 - t;
		double wa = u * u * u, wb = 3 * u * u * t, wc = 3 * u * t * t, wd = t * t * t;
		path_add(m, path, (Vec){wa * a.x + wb * b.x + wc * c.x + wd * d.x,
			wa * a.y + wb * b.y + wc * c.y + wd * d.y});
	}
}

Polys one_line(Maker *m, const Path *path) {
	Polys line = {0};
	polys_add(m->arena, &line, path->p, path->n);
	return line;
}

void add_outline(Maker *m, Item *item, const Path *path) {
	polys_add(m->arena, &item->shape, path->p, path->n);
}

void add_ellipse(Maker *m, Item *item, Vec at, double rx, double ry) {
	const double kx = rx * QUARTER, ky = ry * QUARTER;
	double x = at.x, y = at.y;
	Path path = {0};
	path_curve(m, &path, (Vec){x + rx, y}, (Vec){x + rx, y + ky}, (Vec){x + kx, y + ry}, (Vec){x, y + ry});
	path_curve(m, &path, (Vec){x, y + ry}, (Vec){x - kx, y + ry}, (Vec){x - rx, y + ky}, (Vec){x - rx, y});
	path_curve(m, &path, (Vec){x - rx, y}, (Vec){x - rx, y - ky}, (Vec){x - kx, y - ry}, (Vec){x, y - ry});
	path_curve(m, &path, (Vec){x, y - ry}, (Vec){x + kx, y - ry}, (Vec){x + rx, y - ky}, (Vec){x + rx, y});
	add_outline(m, item, &path);
}

/* Corners round a place, evenly round it, the first at `turn`; every other one of a star's is
 * `inner` of the way out. */
static int corners_round(Vec *out, Vec at, double radius, int count, double inner, double turn) {
	for (int i = 0; i < count; i++) {
		double angle = turn + TAU * i / count, reach = i % 2 ? radius * inner : radius;
		out[i] = (Vec){at.x + cos(angle) * reach, at.y + sin(angle) * reach};
	}
	return count;
}

int outline_round(Vec *out, Vec at, double radius, int sides, double turn) {
	return corners_round(out, at, radius, sides, 1, turn);
}

void add_mark(Maker *m, Item *item, enum Mark mark, Vec at, double radius, double turn, double pick) {
	static const enum Mark mixed[6] = {M_STRIP, M_CIRCLE, M_TRIANGLE, M_SQUARE, M_STRIP, M_STAR};
	Vec p[12];
	int n = 0;
	if (mark == M_MIXED) mark = mixed[(int)(pick * 6) % 6];
	switch (mark) {
	case M_SQUARE: n = corners_round(p, at, radius * 0.92, 4, 1, turn + M_PI / 4); break;
	case M_DIAMOND: n = corners_round(p, at, radius, 4, 1, turn); break;
	case M_TRIANGLE: n = corners_round(p, at, radius * 1.1, 3, 1, turn - M_PI / 2); break;
	case M_HEXAGON: n = corners_round(p, at, radius, 6, 1, turn); break;
	case M_STAR: n = corners_round(p, at, radius * 1.15, 10, 0.45, turn - M_PI / 2); break;
	case M_CROSS:
	case M_STRIP: {
		double w = radius * (mark == M_CROSS ? 0.34 : 0.28), l = radius * (mark == M_CROSS ? 1 : 1.1);
		const Vec cross[12] = {{w, -w}, {l, -w}, {l, w}, {w, w}, {w, l}, {-w, l}, {-w, w}, {-l, w},
			{-l, -w}, {-w, -w}, {-w, -l}, {w, -l}};
		const Vec strip[4] = {{-l, -w}, {l, -w}, {l, w}, {-l, w}};
		double c = cos(turn), s = sin(turn);
		n = mark == M_CROSS ? 12 : 4;
		for (int i = 0; i < n; i++) {
			Vec d = mark == M_CROSS ? cross[i] : strip[i];
			p[i] = (Vec){at.x + d.x * c - d.y * s, at.y + d.x * s + d.y * c};
		}
		break;
	}
	default: add_ellipse(m, item, at, radius, radius); return;
	}
	polys_add(m->arena, &item->shape, p, n);
}

void add_backdrop(Maker *m) {
	Rgba color = m->p->colors[0];
	m->has_backdrop = true;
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
	bool lines = p->variant == V_LINES;
	int layers = p->count < (lines ? 60 : 24) ? p->count : lines ? 60 : 24;
	int bends = (int)fmin(fmax(js_round(m->w / fmax(p->size, 4)), 1), 200);
	add_backdrop(m);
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
		if (lines) {
			/* The top of each band alone. */
			double share = layers == 1 ? 1 : (double)layer / (layers - 1);
			add_lines(m, one_line(m, &path), T_OPEN, own_line(p, mark_ramp(p, share)), p->line_width);
			continue;
		}
		path_add(m, &path, (Vec){m->w, m->h});
		path_add(m, &path, (Vec){0, m->h});
		Rgba color = color_ramp(p->colors, p->color_count, (layer + 1.0) / layers);
		add_outline(m, add_item(m, I_FILL, color), &path);
	}
}

/* Marks strewn over the box without touching. */
static void add_bubbles(Maker *m) {
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	struct Bubble {
		Vec at;
		double radius;
		int color;
	} *placed = arena_alloc(m->arena, (size_t)p->count * sizeof *placed);
	int n = 0, wanted = p->count < 600 ? p->count : 600;
	for (int tries = 0; n < wanted && tries < wanted * 40; tries++) {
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
			add_mark(m, item, p->mark, placed[i].at, placed[i].radius, 0, 0);
		}
	}
}

/* The outline of a ring, sized so that the widest covers the box. */
static int ring_outline(Vec *out, enum Mark mark, Vec at, double reach) {
	switch (mark) {
	case M_SQUARE: return corners_round(out, at, reach / cos(M_PI / 4), 4, 1, M_PI / 4);
	case M_DIAMOND: return corners_round(out, at, reach / cos(M_PI / 4), 4, 1, -M_PI / 2);
	case M_HEXAGON: return corners_round(out, at, reach / cos(M_PI / 6), 6, 1, 0);
	case M_STAR: return corners_round(out, at, reach / 0.5, 10, 0.5, -M_PI / 2);
	default: return corners_round(out, at, reach, 96, 1, 0);
	}
}

/* Rings round a middle, the widest first, cut off at the box's edges. */
static void add_rings(Maker *m) {
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	int rings = p->count < 60 ? p->count : 60;
	double far = farthest_corner(m), radius = far, whole = 0;
	/* Each ring's own width, some wider than others; together they reach the corners. */
	double *widths = arena_alloc(m->arena, (size_t)rings * sizeof(double));
	for (int i = 0; i < rings; i++) {
		widths[i] = 1 + (rng_next(&rng) - 0.5) * 1.6 * p->stray;
		whole += widths[i];
	}
	for (int ring = 0; ring < rings; ring++) {
		Vec outline[96];
		int corners = ring_outline(outline, p->mark, center_at(m), radius);
		radius -= far * widths[ring] / whole;
		Poly kept = poly_in_box(m->arena, (Poly){outline, corners}, m->w, m->h);
		if (kept.n < 3 || poly_area(kept) <= 0.5) continue;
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
	double smallest = fmax(0.27 - p->height * 0.3, 0.02);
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
				double radius = step * (smallest + share * p->height * 0.6) * (1 + (rng_next(&again) - 0.5) * p->stray);
				if ((int)fmin(floor(share * bands), bands - 1) != band) continue;
				if (!item)
					item = add_item(m, I_FILL,
						color_ramp(p->colors, p->color_count, bands > 1 ? (double)band / (bands - 1) : 0));
				add_mark(m, item, p->mark, at, fmax(fmin(radius, step * 0.48), 0.5), 0, 0);
			}
		}
	}
}

/* Soft round shapes on a backdrop, each a smooth line through points round its middle. */
static void add_blobs(Maker *m) {
	enum { BENDS = 7 };
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	add_backdrop(m);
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
		Rgba color = mark_colors(p)[(int)(rng_next(&rng) * mark_count(p))];
		Item *item = add_item(m, I_FILL, color);
		item->opacity = 0.85;
		add_outline(m, item, &path);
	}
}

/* Soft patches of colour that run into one another. */
static void add_wash(Maker *m) {
	const Pattern *p = m->p;
	Rng rng = rng_make(p->seed);
	add_backdrop(m);
	for (int patch = 0; patch < p->count && patch < 24; patch++) {
		Item *item = add_item(m, I_RADIAL, mark_colors(p)[patch % mark_count(p)]);
		double longer = fmax(m->w, m->h);
		double reach = p->size * 4 * (0.7 + rng_next(&rng) * 0.6) / longer;
		item->radius = fmin(fmax(reach, 0.05), 1.5) * longer;
		item->center.x = rng_next(&rng) * m->w;
		item->center.y = rng_next(&rng) * m->h;
	}
}

/* The colours turned by the finish's offset, each part of the way to the next one's: a whole turn
 * through them is 1. All of a tiling's turn, and elsewhere all but the first, the ground. */
static void turn_colors(Pattern *p) {
	int first = KINDS[p->kind].family == F_MESH ? 0 : 1, count = p->color_count - first;
	if (p->finish.color_offset == 0 || count < 2) return;
	Rgba were[MOST_COLORS];
	double steps = wrap(p->finish.color_offset) * count, whole = floor(steps);
	for (int i = 0; i < count; i++) were[i] = p->colors[first + i];
	for (int i = 0; i < count; i++)
		p->colors[first + i] = color_mix(were[(i + (int)whole) % count], were[(i + (int)whole + 1) % count], steps - whole);
}

/* With a variant and marks that its kind has: its usual ones if it was given others. */
static void as_its_own(Pattern *p) {
	const KindInfo *kind = &KINDS[p->kind];
	bool has_mark = false;
	for (int i = 0; i < kind->mark_count; i++) has_mark |= kind->marks[i] == p->mark;
	if (!has_mark) p->mark = kind->marks[0];
	if (p->variant < 0 || p->variant >= kind->variant_count) p->variant = 0;
	/* These turn their colours themselves. */
	if (p->kind != K_INDUSTRIAL && p->kind != K_SASHIKO && p->kind != K_WEAVE && p->kind != K_ONE_LINE && p->kind != K_GUILLOCHE) turn_colors(p);
}

Scene scene_make(Arena *arena, const Pattern *pattern, double w, double h) {
	Pattern own = *pattern;
	as_its_own(&own);
	const Cropping cropping = cropping_of(&own.crop, w, h);
	Maker m = {.arena = arena, .p = &own, .w = w, .h = h, .zoom = cropping.zoom,
		.scene = {.w = w, .h = h, .background = {0x07, 0x08, 0x0b, 255}}};
	switch (own.kind) {
	case K_WAVES:
	case K_PEAKS:
	case K_STEPS: add_layers(&m); break;
	case K_BUBBLES: add_bubbles(&m); break;
	case K_RINGS: add_rings(&m); break;
	case K_DOTS: add_dots(&m); break;
	case K_BLOBS: add_blobs(&m); break;
	case K_WASH: add_wash(&m); break;
	case K_PLAID: add_plaid(&m); break;
	case K_SCALES: add_scales(&m); break;
	case K_ARCHES: add_arches(&m); break;
	case K_CONFETTI: add_confetti(&m); break;
	case K_CONTOURS: add_contours(&m); break;
	case K_TRUCHET: add_truchet(&m); break;
	case K_FLOW: add_flow(&m); break;
	case K_HEATMAP: add_heatmap(&m); break;
	case K_DITHER: add_dither(&m); break;
	case K_INDUSTRIAL: add_industrial(&m); break;
	case K_SASHIKO: add_sashiko(&m); break;
	case K_RIDGELINES: add_ridgelines(&m); break;
	case K_WEAVE: add_weave(&m); break;
	case K_ONE_LINE: add_one_line(&m); break;
	case K_OP_ART: add_op_art(&m); break;
	case K_CITY: add_city(&m); break;
	case K_PIXEL_LAND: add_pixel_land(&m); break;
	case K_GUILLOCHE: add_guilloche(&m); break;
	case K_ENGRAVING: add_engraving(&m); break;
	case K_BOTANICAL: add_botanical(&m); break;
	case K_SPECTROGRAM: add_spectrogram(&m); break;
	case K_SCANLINES: add_scanlines(&m); break;
	case K_GROWTH: add_growth(&m); break;
	case K_SPLIT_COLOR: add_split_color(&m); break;
	case K_LIGHT_BARS: add_light_bars(&m); break;
	case K_GLASS_LIGHTS: add_glass_lights(&m); break;
	case K_ASCII: add_ascii(&m); break;
	case K_READOUTS: add_readouts(&m); break;
	case K_FIGURES: add_figures(&m); break;
	case K_TURING: add_turing(&m); break;
	case K_CIRCUIT: add_circuit_board(&m); break;
	case K_CORAL: add_coral(&m); break;
	case K_MAP: add_map(&m); break;
	case K_FLUX: add_flux(&m); break;
	case K_CARVED: add_carved(&m); break;
	case K_BLACK_HOLE: add_black_hole(&m); break;
	case K_FOLDED: add_folded(&m); break;
	case K_WIREFRAME: add_wireframe(&m); break;
	case K_MARBLING: add_marbling(&m); break;
	case K_PETALS: add_petals(&m); break;
	case K_METRO: add_metro(&m); break;
	case K_MID_CENTURY: add_mid_century(&m); break;
	default: add_mesh(&m);
	}
	if (own.has_lines && pattern_takes_outlines(&own) && own.kind != K_BOTANICAL && own.kind != K_LIGHT_BARS && own.kind != K_GLASS_LIGHTS && own.kind != K_ASCII && own.kind != K_READOUTS && own.kind != K_FIGURES && own.kind != K_TURING && own.kind != K_CIRCUIT && own.kind != K_CORAL && own.kind != K_MAP && own.kind != K_MID_CENTURY) add_outlines(&m);
	end_layer(&m);
	/* Older ones keep the pictures they've had. */
	for (int i = 0; own.kind >= V16_KIND_COUNT && i < m.scene.count; i++) m.scene.items[i].cuts_dashes = true;
	if (cropping.crops) crop_scene(arena, &cropping, &m.scene);
	return m.scene;
}
