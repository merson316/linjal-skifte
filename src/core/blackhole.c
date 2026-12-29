#include <string.h>

#include "blackhole_parts.h"

/* A picture of black holes: the light of their disks and of the sky, bent on its way past them, as Linjal's blackHole/blackHole.ts and
 * orbits.ts. */

enum { MOST_SPECKS = 90000, SIZES = 9, PLACES_ROUND = 260, TONES = 8, MOST_ORBITS = 90 };

/* --- In specks, drops or dots --- */

/* A grid of places as far apart as that, square but for the hair that rows are apart to fill it. */
static Sight seen_apart(const HoleView *v, double apart) {
	const double width = v->m->w, height = v->m->h, wanted = fmax(fmax(apart, sqrt(width * height / MOST_SPECKS)), 0.5);
	const int columns = (int)fmax(js_round(width / wanted), 1);
	return seen_on(v, columns, (int)fmax(js_round(height / (width / columns)), 1));
}

/* Which mark each place has, from 1, or 0 for none: all of one are drawn together. */
static void add_marks(const HoleView *v, const Sight *seen, const uint8_t *marks, int mark, Rgba color, double size, enum Mark shape, const Vec *asides) {
	int count = 0;
	const int all = seen->columns * seen->rows;
	const double cell = v->m->w / seen->columns, tall = v->m->h / seen->rows;
	for (int i = 0; i < all; i++) count += marks[i] == mark;
	if (!count) return;
	Vec *spots = arena_alloc(v->m->arena, (size_t)count * sizeof *spots);
	Item *item = add_item(v->m, I_DOTS, color);
	item->mark = shape, item->size = fmax(js_round(size * 1000) / 1000, 0.5), item->spots = spots, item->spot_count = count;
	for (int i = 0; i < all; i++) {
		if (marks[i] != mark) continue;
		const Vec by = asides ? asides[i] : (Vec){0, 0};
		*spots++ = (Vec){js_round((i % seen->columns + 0.5 + by.x) * cell * 1000) / 1000, js_round((i / seen->columns + 0.5 + by.y) * tall * 1000) / 1000};
	}
}

/* Specks on a grid, or drops of ink that lie loosely where those would be. */
static void add_specks(const HoleView *v, const Rgba *inks, int ink_count) {
	const BlackHole *own = &v->own;
	const bool is_ink = own->drawn_with == HOLE_INK, is_on_grid = own->drawn_with == HOLE_SPECKS;
	const Sight seen = seen_apart(v, v->size);
	const int all = seen.columns * seen.rows;
	/* Only specks on a grid show how they're laid out: drops of ink lie as they fall. */
	Dithering as = {is_on_grid ? (enum Method)own->method : D_SMOOTH, ink_count, v->m->p->seed, is_on_grid ? own->dithering : 1};
	const bool is_by_light = own->coloring == HOLE_BY_LIGHT || ink_count == 1;
	if (!is_by_light) as.levels = 1;
	uint8_t *marks = dithered(v->arena, &as, seen.columns, seen.rows, seen.tones);
	if (!is_by_light) {
		double *tints = arena_alloc(v->arena, (size_t)all * sizeof *tints);
		for (int i = 0; i < all; i++) tints[i] = seen.tints[i];
		as.method = D_BAYER4, as.levels = ink_count - 1;
		const uint8_t *which = dithered(v->arena, &as, seen.columns, seen.rows, tints);
		for (int i = 0; i < all; i++) marks[i] = marks[i] ? (uint8_t)(which[i] + 1) : 0;
	}
	Vec *asides = is_ink ? arena_alloc(v->arena, (size_t)all * sizeof *asides) : NULL;
	Rng rng = rng_make(v->m->p->seed * 271.0 + 3);
	/* Thrown for every place, so one that goes on or off moves no other. */
	for (int i = 0; is_ink && i < all; i++) {
		asides[i].x = (rng_next(&rng) - 0.5) * 0.85;
		asides[i].y = (rng_next(&rng) - 0.5) * 0.85;
	}
	const double cell = v->m->w / seen.columns, tall = v->m->h / seen.rows;
	/* Specks lap a hair, so nothing shows between them. */
	for (int i = 0; i < ink_count; i++)
		add_marks(v, &seen, marks, i + 1, inks[i], is_ink ? cell * 0.82 : fmax(cell, tall) + fmin(cell * 0.06, 0.4), is_ink ? M_CIRCLE : M_SQUARE, asides);
}

static int ink_at(const HoleView *v, const Sight *seen, int i, int ink_count) {
	return (int)fmin(floor((v->own.coloring == HOLE_BY_LIGHT ? seen->tones[i] : seen->tints[i]) * ink_count), ink_count - 1);
}

/* Round dots on a slanted grid, larger the lighter it is, as in print. */
static void add_printed(const HoleView *v, const Rgba *inks, int ink_count) {
	const Sight seen = seen_apart(v, v->size * 0.8);
	const int all = seen.columns * seen.rows;
	uint8_t *marks = arena_alloc(v->arena, (size_t)all);
	for (int i = 0; i < all; i++) {
		/* Every other place of every other row, which is a grid that lies on its corner. */
		const int size = (i % seen.columns + i / seen.columns) % 2 ? 0 : (int)js_round(sqrt(seen.tones[i]) * SIZES);
		marks[i] = size ? (uint8_t)(ink_at(v, &seen, i, ink_count) * SIZES + size) : 0;
	}
	for (int i = 0; i < ink_count * SIZES; i++) add_marks(v, &seen, marks, i + 1, inks[i / SIZES], v->m->w / seen.columns * 1.62 * ((i % SIZES + 1) / (double)SIZES), M_CIRCLE, NULL);
}

/* --- In lines --- */

/* Level lines across the picture, thicker the lighter it is. */
static void draw_scanned(const HoleView *v, Pen *pen, const Rgba *inks, int ink_count) {
	const double width = v->m->w, height = v->m->h;
	const int rows = (int)fmax(js_round(height / fmax(v->size * 1.35, height / 500)), 1), columns = (int)between(js_round(width / fmax(v->size * 0.5, 0.5)), 1, 900);
	const Sight seen = seen_on(v, columns, rows);
	const double tall = height / rows;
	for (int row = 0; row < rows; row++) {
		const double y = (row + 0.5) * tall;
		int start = 0, last = -1;
		for (int column = 0; column <= columns; column++) {
			const int i = row * columns + column, thick = column < columns ? (int)js_round(seen.tones[i] * SIZES) : -1;
			const int look = thick > 0 ? ink_at(v, &seen, i, ink_count) * 100 + thick : -1;
			if (look == last && column < columns) continue;
			if (last > 0) pen_two(pen, start / (double)columns * width, y, column / (double)columns * width, y, inks[last / 100], tall * 0.94 * (last % 100 / (double)SIZES));
			start = column, last = look;
		}
	}
}

/* A line of one brightness along a ring of a disk, as it's seen: where its places are in the ring's, one after another. */
typedef struct {
	int first, count, tone;
	double side; /* from the side that goes to the one that comes */
} Run;

typedef struct {
	const HoleView *v;
	Pen *pen;
	const Rgba *inks;
	int ink_count, index;
	const DarkHole *hole;
	double unit, flat, up, cos, sin;
} Orbit;

/* How many corners a ring has when it's cut that much, or 0 where it's round. */
static int corners_of(double angularity) { return angularity > 0 ? (int)js_round(part_way(48, 5, sqrt(fmin(angularity, 1)))) : 0; }

/* How far off the middle a ring is seen, the first time a ray meets the disk or the second. */
static double off_of(const Lensing *l, double angle, double far) {
	double low = 0.02, high = far * 1.3 + 6;
	for (int i = 0; i < 22; i++) {
		const double middle = (low + high) / 2, there = far_past(l, middle, angle);
		if (there == 0 ? middle < l->edge : there < far) low = middle;
		else high = middle;
	}
	return (low + high) / 2;
}

static Vec orbit_spot(const Orbit *o, double at, int order, double far, double *angle, double *off) {
	const double across = cos(at), high = sin(at);
	*angle = turned_round(atan2(-o->flat, high * o->up), M_PI) + order * M_PI;
	*off = off_of(&o->v->lensing, *angle, far);
	const double x = across * *off, y = high * *off;
	return (Vec){o->hole->x * o->v->m->w + (x * o->cos + y * o->sin) * o->unit, o->hole->y * o->v->m->h + (x * o->sin - y * o->cos) * o->unit};
}

/* Whether a place is in the dark of another, which only that one's disk goes before. */
static bool is_in_dark(const Orbit *o, Vec at) {
	const HoleView *v = o->v;
	for (int k = 0; k < v->own.hole_count; k++) {
		const DarkHole *hole = &v->own.holes[k];
		if (k != o->index && js_hypot(at.x - hole->x * v->m->w, at.y - hole->y * v->m->h) < v->lensing.edge * hole_unit(v, hole)) return true;
	}
	return false;
}

static void draw_run(const Orbit *o, const Vec *spots, int count, bool is_closed, int tone, double inward, double side) {
	const BlackHole *own = &o->v->own;
	const double lit = tone / (double)TONES, share = own->coloring == HOLE_BY_LIGHT ? lit : own->coloring == HOLE_BY_SIDE ? side : inward;
	pen_line(o->pen, spots, count, o->inks[(int)between(floor(share * o->ink_count), 0, o->ink_count - 1)], o->v->size * part_way(0.1, 0.62, lit), 0, PEN_ROUND | (is_closed ? PEN_CLOSED : 0));
}

/* One ring of a disk as lines, cut where its brightness changes. */
static void draw_orbit(const Orbit *o, const DiskLight *light, double share, double far, int order) {
	const BlackHole *own = &o->v->own;
	const DarkHole *hole = o->hole;
	const int corners = corners_of(own->angularity), way = hole->is_reversed ? -1 : 1;
	Vec cut[49], spots[PLACES_ROUND * 2 + 2];
	double angle, off;
	int tones[PLACES_ROUND + 1];
	double sides[PLACES_ROUND + 1];
	for (int i = 0; corners && i <= corners; i++) cut[i] = orbit_spot(o, i / (double)corners * TAU, order, far, &angle, &off);
	for (int i = 0; i <= PLACES_ROUND; i++) {
		/* Closer together at its two tips, where a ring seen from the side turns sharply. */
		const double even = i / (double)PLACES_ROUND * TAU, at = corners ? even : even - 0.47 * fabs(o->up) * sin(2 * even), across = cos(at), high = sin(at);
		spots[i] = orbit_spot(o, at, order, far, &angle, &off);
		if (corners) {
			const double along = i / (double)PLACES_ROUND * corners;
			const int nth = (int)fmin(floor(along), corners - 1);
			spots[i] = (Vec){part_way(cut[nth].x, cut[nth + 1].x, along - nth), part_way(cut[nth].y, cut[nth + 1].y, along - nth)};
		}
		const double shift = -log(1 + sqrt(0.5 / fmax(far, 1.6)) * way * o->up * across * fmin(off / far, 1.6)), cp = cos(angle), sp = sin(angle);
		const double around = atan2(cp * o->up - sp * high * o->flat, sp * across) * way;
		const double lit = disk_at(light, share, around) * exp(shift * own->lopsided * 3.4) * hole->light * (order ? 0.55 : 1);
		tones[i] = is_in_dark(o, spots[i]) ? 0 : (int)js_round((1 - exp(-lit * own->brightness * 1.5)) * TONES);
		sides[i] = 0.5 + shift * 1.15;
	}
	const double inward = 1 - share;
	/* From one change to the next, each as far as where the next one starts. One of the last place alone is no line. */
	struct { int from, to; } runs[PLACES_ROUND];
	int count = 0;
	for (int from = 0, to; from < PLACES_ROUND; from = to) {
		for (to = from + 1; to < PLACES_ROUND && tones[to] == tones[from]; to++) {}
		if (tones[from] > 0) runs[count].from = from, runs[count++].to = to;
	}
	const bool ends_lit = tones[PLACES_ROUND] > 0;
	int first = 0;
	if (ends_lit && count == 1 && runs[0].from == 0 && runs[0].to == PLACES_ROUND) {
		/* Both ends are at one place: two of them there would show as a line across the rings. */
		draw_run(o, spots, PLACES_ROUND, true, tones[0], inward, sides[tones[PLACES_ROUND] == tones[0] ? PLACES_ROUND : PLACES_ROUND - 1]);
		return;
	}
	if (ends_lit && count > 1 && runs[0].from == 0 && tones[runs[count - 1].from] == tones[0]) {
		/* The first goes on where the last one ends, if they're alike. */
		const int from = runs[--count].from, more = runs[count].to - from + 1;
		Vec joined[PLACES_ROUND * 2 + 2];
		memcpy(joined, &spots[from], (size_t)more * sizeof *joined), memcpy(&joined[more], &spots[1], (size_t)runs[0].to * sizeof *joined);
		draw_run(o, joined, more + runs[0].to, false, tones[0], inward, sides[runs[0].to - 1]);
		first = 1;
	}
	for (int i = first; i < count; i++) {
		const int from = runs[i].from, to = runs[i].to;
		draw_run(o, &spots[from], to - from + 1, false, tones[from], inward, sides[to == PLACES_ROUND && tones[to] == tones[from] ? to : to - 1]);
	}
}

/* The rings of every disk as fine lines. */
static void draw_orbits(const HoleView *v, Pen *pen, const Rgba *inks, int ink_count) {
	const BlackHole *own = &v->own;
	for (int i = 0; i < own->hole_count; i++) {
		const DarkHole *hole = &own->holes[i];
		const double tilt = hole->tilt * M_PI / 180, turn = hole->turn * M_PI / 180, unit = hole_unit(v, hole);
		const Orbit orbit = {.v = v, .pen = pen, .inks = inks, .ink_count = ink_count, .index = i, .hole = hole, .unit = unit, .flat = cos(tilt), .up = sin(tilt), .cos = cos(turn), .sin = sin(turn)};
		const int many = (int)between(js_round((hole->outer - hole->inner) * v->lensing.edge * unit / (v->size * 1.25)), 4, MOST_ORBITS);
		const DiskLight light = disk_light(v, i);
		double from, to;
		disk_edges(v, hole, &from, &to);
		for (int order = own->bend > 0.25; order >= 0; order--)
			for (int ring = 0; ring < many; ring++) {
				const double share = pow((ring + 0.5) / many, 1.35);
				draw_orbit(&orbit, &light, share, part_way(from, to, share), order);
			}
		if (own->ring_strength <= 0) continue;
		const double far = v->lensing.edge * unit * 1.01;
		const int corners = corners_of(own->angularity), sides = corners ? corners : 180;
		Vec spots[180];
		for (int k = 0; k < sides; k++) {
			const double angle = turn - k / (double)sides * M_PI * 2;
			spots[k] = (Vec){hole->x * v->m->w + cos(angle) * far, hole->y * v->m->h + sin(angle) * far};
		}
		pen_line(pen, spots, sides, inks[ink_count - 1], v->size * 0.4 * fmin(own->ring_strength, 2), 0, PEN_CLOSED);
	}
}

void add_black_hole(Maker *m) {
	const Pattern *p = m->p;
	Arena *arena = arena_new();
	HoleView view = {.m = m, .own = p->black_hole, .size = p->size, .short_side = fmin(m->w, m->h), .arena = arena}, *v = &view;
	BlackHole *own = &v->own;
	if (own->deals_holes) own->hole_count = holes_deal(p, own->holes);
	for (int i = 0; i < own->hole_count; i++) own->holes[i].size *= own->hole_scale;
	v->lensing = lensing_make(arena, own->bend);
	const Rgba *marks = mark_colors(p);
	const int ink_count = mark_count(p);
	const Rgba ground = color_mix(p->colors[0], marks[ink_count / 2], own->washed * 0.35);
	Rgba inks[MOST_COLORS];
	for (int i = 0; i < ink_count; i++) inks[i] = color_mix(marks[i], ground, own->washed * 0.3);
	add_backdrop(m);
	m->scene.items[0].color = ground;
	const Room whole = {0, 0, m->w, m->h};
	Pen pen = {.m = m, .window = &whole, .scratch = arena};
	if (own->drawn_with == HOLE_SCAN) {
		draw_scanned(v, &pen, inks, ink_count);
	} else if (own->drawn_with == HOLE_DOTS) {
		add_printed(v, inks, ink_count);
	} else {
		if (own->drawn_with == HOLE_ORBITS) {
			draw_orbits(v, &pen, inks, ink_count);
			/* Only the sky, and what's in the air: the disks are the lines, which lie over it. */
			for (int i = 0; i < own->hole_count; i++) own->holes[i].light = 0;
			v->size *= 0.7, own->ring_strength = 0;
		}
		add_specks(v, inks, ink_count);
	}
	pen_end(&pen, 0, 0);
	arena_free(arena);
}
