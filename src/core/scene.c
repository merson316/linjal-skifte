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
	for (int i = 0; i < topology.cells.n; i++) {
		char key[32];
		snprintf(key, sizeof key, "%u:%d", p->seed, i);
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

Scene scene_make(Arena *arena, const Pattern *pattern, double w, double h) {
	Maker m = {arena, pattern, w, h, {w, h, {0x07, 0x08, 0x0b, 255}, NULL, 0}, 0};
	if (pattern->kind <= K_RAYS) add_mesh(&m);
	return m.scene;
}
