#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flux_parts.h"

/* Lines of light that burn where they cross, seen on an old screen, as Linjal's flux/flux.ts and light.ts. They lie in sheets, and where
 * sheets cross their light adds up and burns towards white. */

enum {
	MOST_LINES = 4000, /* more in all, and every part gets fewer */
	MOST_WIND = 420, MOST_DENSITY = 3, /* of the wind: as Linjal's own setting goes to */
	MOST_DUST = 1600, MOST_SHEETS = 18, LEVELS = 8,
	MOST_PLACES = 6000000, /* that a line is worn at, in all: only a link that means harm comes to so many */
};
#define WIDTH_STEP 1.3 /* widths go up by this much, so lines alike are one shape */

/* All the lines of a sheet that are as bright, as wide and of one colour. */
typedef struct {
	Gathered lines;
	double wide;
	int step, order;
	char name[20]; /* what Linjal calls it, which it's put in order by */
} Lit;
typedef struct {
	Lit *v;
	int n, room;
} Sheet;

typedef struct {
	Pen pen;
	Maker *m;
	const Flux *look;
	double thin, short_side, slips[60];
	Rgba nothing; /* what light is made of: black on a dark ground, white on a light one, where it's ink instead */
	Noise worn, slow;
	Vec ghost_by;
	Sheet sheets[MOST_SHEETS];
	int sheet_count, count, places;
	Path fine, even, run, moved;
	Arena *scratch;
	bool is_warped;
} Screen;

static Lit *lit_of(Screen *s, Sheet *sheet, int step, Rgba color, double width) {
	const Rgba shade = color_mix(s->nothing, color, (double)step / LEVELS);
	for (int i = sheet->n - 1; i >= 0; i--) {
		Lit *one = &sheet->v[i];
		if (one->step == step && one->wide == width && !memcmp(&one->lines.color, &shade, sizeof shade)) return one;
	}
	if (sheet->n == sheet->room) {
		Lit *grown = arena_alloc(s->m->arena, (size_t)(sheet->room = sheet->room ? sheet->room * 2 : 32) * sizeof *grown);
		if (sheet->n) memcpy(grown, sheet->v, (size_t)sheet->n * sizeof *grown);
		sheet->v = grown;
	}
	Lit *lit = &sheet->v[sheet->n];
	*lit = (Lit){.lines = {.what = GATHERED_LINES, .color = shade, .size = js_round(fmin(width, 200) * 1000) / 1000}, .wide = width, .step = step, .order = sheet->n++};
	snprintf(lit->name, sizeof lit->name, "%02x%02x%02x %.1f", shade.r, shade.g, shade.b, width);
	return lit;
}

/* A line on one of the sheets, in one brightness. Its places are changed. */
static void put_light(Screen *s, int sheet, Path *spots, const Ray *ray, double level, double width) {
	const int step = (int)js_round(between(level, 0, 1) * LEVELS);
	if (!step || spots->n < 2) return;
	const double wide = pow(WIDTH_STEP, js_round(log(width) / log(WIDTH_STEP)));
	Lit *lit = lit_of(s, &s->sheets[sheet % s->sheet_count], step, ray->color, wide);
	/* A wide line hides more of a corner than a fine one, but up close its bends still show. */
	const double off = between(wide * 0.05, s->short_side * 0.0003, s->short_side * 0.0008);
	Vec *p = spots->p;
	int count = spots->n;
	if (count < 4 || hypot(p[count - 1].x - p[0].x, p[count - 1].y - p[0].y) > off) count = line_simplify(s->scratch, p, count, off);
	else {
		/* Where its ends meet there's no straight way from one to the other to go by: so each half by itself. */
		const int half = count >> 1;
		const Vec middle = p[half];
		const int first = line_simplify(s->scratch, p, half + 1, off);
		p[half] = middle;
		const int rest = line_simplify(s->scratch, &p[half], count - half, off);
		memmove(&p[first], &p[half + 1], (size_t)(rest - 1) * sizeof *p);
		count = first + rest - 1;
	}
	s->pen.window = ray->window;
	pen_line_into(&s->pen, &lit->lines, p, count, false);
}

static void copy_spots(Screen *s, Path *to, const Path *from, Vec by) {
	to->n = 0;
	for (int i = 0; i < from->n; i++) path_add(s->m, to, (Vec){from->p[i].x + by.x, from->p[i].y + by.y});
}

/* A line in even steps, the first of them cut short by `phase`. */
static void resample(Screen *s, const Path *spots, double step, double phase) {
	Path *even = &s->even;
	even->n = 0;
	path_add(s->m, even, spots->p[0]);
	double left = step * phase;
	for (int i = 1; i < spots->n; i++) {
		const Vec a = spots->p[i - 1], b = spots->p[i];
		const double far = sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
		for (; left < far; left += step) path_add(s->m, even, (Vec){part_way(a.x, b.x, left / far), part_way(a.y, b.y, left / far)});
		left -= far;
		/* A corner stays where it is; along a straight nothing is lost without it. */
		if (far < step * 4) path_add(s->m, even, b);
	}
	path_add(s->m, even, spots->p[spots->n - 1]);
}

static void ray_of(Screen *s, Path *spots, const Ray *ray) {
	const Flux *look = s->look;
	const double beside = s->short_side;
	const int sheet = s->count++;
	Rng rng = rng_make(s->m->p->seed * 911.0 + s->count * 37.0);
	const double worn = look->wear * ray->wear, strength = ray->level * part_way(1, 0.55 + rng_next(&rng) * 0.9, worn), wide = s->thin * ray->width * look->thickness;
	if (spots->n < 2 || strength <= 0) return;
	if (!(s->count % 64)) arena_free(s->scratch), s->scratch = arena_new();
	if (look->bloom > 0) {
		copy_spots(s, &s->moved, spots, (Vec){0, 0});
		put_light(s, sheet + 5, &s->moved, ray, strength * look->bloom * 0.16, wide * 5);
	}
	for (int i = 1; i <= look->ghost_count && look->ghost_strength > 0; i++) {
		copy_spots(s, &s->moved, spots, (Vec){s->ghost_by.x * i, s->ghost_by.y * i});
		put_light(s, sheet + 3 + i, &s->moved, ray, strength * look->ghost_strength * ((1 - (i - 1) / look->ghost_count) * 0.4), wide * 1.6);
	}
	if ((worn <= 0 && ray->fade == 1 && !ray->is_soft) || s->places > MOST_PLACES) {
		put_light(s, sheet, spots, ray, strength, wide);
		return;
	}
	/* It comes and goes along the way, in runs that are each one brightness. */
	Path *run = &s->run;
	run->n = 0;
	double last = -1;
	const double off = rng_next(&rng) * beside, near = beside * 0.03 + wide * 5, step = beside * part_way(0.008, 0.022, rng_next(&rng));
	resample(s, spots, step, rng_next(&rng));
	const Room *w = ray->window;
	s->places += s->even.n;
	for (int i = 0; i < s->even.n; i++) {
		const Vec at = s->even.p[i];
		double to = 0;
		/* What's outside isn't worn: most of a part seen through a gap is. */
		const bool is_seen = at.x > w->x - near && at.x < w->x + w->width + near && at.y > w->y - near && at.y < w->y + w->height + near;
		if (is_seen) {
			/* Half of it is the line's own. Otherwise lines side by side would break off together, as blocks. */
			const double here = noise_at(&s->worn, at.x * 0.6 + off, at.y + off) * 0.55 + noise_at(&s->worn, at.x, at.y) * 0.15 + noise_at(&s->slow, at.x, at.y) * 0.3;
			const double left = between((here - 0.5) * 3.4 + 0.52, 0, 1), share = (double)i / s->even.n;
			const double seen = part_way(1, ray->fade, share) * (ray->is_soft ? fmin(sin(M_PI * share) * 1.6, 1) : 1);
			to = js_round(between(strength * part_way(1, left * 1.35, worn) * seen, 0, 1) * LEVELS) / LEVELS;
		}
		if (run->n && (is_seen ? to != last : last > 0)) {
			path_add(s->m, run, at);
			put_light(s, sheet, run, ray, last, wide * part_way(0.8, 1.25, last));
			run->n = 0;
		}
		if (!is_seen) run->n = 0;
		path_add(s->m, run, at);
		last = to;
	}
	put_light(s, sheet, run, ray, last, wide * part_way(0.8, 1.25, last));
}

/* Moves places as worn tape does: bands of the picture slip sideways, and all of it winds round. */
static Vec warped(const Screen *s, Vec at) {
	const double w = s->m->w, h = s->m->h, dx = at.x - w / 2, dy = at.y - h / 2, far = sqrt(dx * dx + dy * dy) / s->short_side * 1.6;
	const double turn = s->look->twist * exp(-(far * far)), c = cos(turn), sn = sin(turn);
	const int band = (int)(between(at.y / h, 0, 0.9999) * s->look->slip_count);
	return (Vec){w / 2 + dx * c - dy * sn + s->slips[band] * s->look->slip * s->short_side * 0.5, h / 2 + dx * sn + dy * c};
}

static void shine(void *to, Path *spots, const Ray *ray) {
	Screen *s = to;
	if (!s->is_warped || !spots->n) {
		ray_of(s, spots, ray);
		return;
	}
	Path *fine = &s->fine;
	fine->n = 0;
	for (int i = 0; i < spots->n - 1; i++) {
		const Vec a = spots->p[i], b = spots->p[i + 1];
		const double pieces = ceil(hypot(b.x - a.x, b.y - a.y) / (s->short_side * 0.02));
		for (int k = 0; k < pieces; k++) path_add(s->m, fine, warped(s, (Vec){part_way(a.x, b.x, k / pieces), part_way(a.y, b.y, k / pieces)}));
	}
	path_add(s->m, fine, warped(s, spots->p[spots->n - 1]));
	ray_of(s, fine, ray);
}

static int by_light(const void *a, const void *b) {
	const Lit *one = a, *other = b;
	const int named = strcmp(one->name, other->name);
	return one->step != other->step ? one->step - other->step : named ? named : one->order - other->order;
}

/* The dim under the bright, and always in one order. */
static void draw_sheet(Maker *m, Sheet *sheet, enum Blend blend) {
	qsort(sheet->v, (size_t)sheet->n, sizeof *sheet->v, by_light);
	for (int i = 0; i < sheet->n; i++) {
		Gathered *into = &sheet->v[i].lines;
		if (into->areas) continue;
		/* The same colour as in another brightness is one with it. */
		int count = 0;
		for (int pass = 0; pass < 2; pass++) {
			Chain *all = pass ? arena_alloc(m->arena, ((size_t)count + 1) * sizeof *all) : NULL;
			count = 0;
			for (int k = i; k < sheet->n; k++) {
				Gathered *one = &sheet->v[k].lines;
				if (one->size != into->size || memcmp(&one->color, &into->color, sizeof(Rgba))) continue;
				if (pass && one->chain_count) memcpy(&all[count], one->chains, (size_t)one->chain_count * sizeof *all);
				count += one->chain_count;
				if (pass) one->areas = 1; /* it's drawn */
			}
			if (!pass || !count) continue;
			Item *item = add_item(m, I_LINE, into->color);
			item->chains = all, item->chain_count = count, item->width = into->size, item->blend = blend;
		}
	}
}

static void blow_wind(Screen *s, Rgba ink, double density, const Room *whole) {
	const double w = s->m->w, h = s->m->h, beside = s->short_side;
	const Pattern *p = s->m->p;
	const double time = in_loop(p);
	Rng rng = rng_make(p->seed * 7919.0);
	Noise wobble = noise_make(s->m->arena, p->seed + 3.0, beside * 0.12, 0.8);
	noise_drift(&wobble, time, 0.25);
	Path spots = {0};
	for (int i = (int)js_round(MOST_WIND * fmin(density, MOST_DENSITY)); i > 0; i--) {
		double r[5];
		for (int k = 0; k < 5; k++) r[k] = rng_next(&rng);
		const double length = 0.06 + r[2] * r[2] * 0.5, start = fmod(r[1] + time, 1) * (1.1 + length) - length - 0.05, y = r[0] * h, pieces = ceil(length * 50) + 1;
		spots.n = 0;
		for (int k = 0; k <= pieces; k++) {
			const double x = (start + k / pieces * length) * w;
			path_add(s->m, &spots, (Vec){x, y + (noise_at(&wobble, x * 0.5, y) - 0.5) * s->look->wind_roughness * beside * 0.12});
		}
		shine(s, &spots, &(Ray){.color = ink, .level = (0.2 + r[3] * 0.7) * s->look->wind_strength * s->look->power, .width = 0.8 + r[4] * 0.9, .wear = 1,
			.fade = 1, .window = whole});
	}
}

void add_flux(Maker *m) {
	const Pattern *p = m->p;
	const Flux *look = &p->flux;
	const double beside = fmin(m->w, m->h), time = in_loop(p), way = look->ghost_angle / 360 * TAU;
	const bool is_paper = color_lightness(p->colors[0]) > 0.62;
	const Rgba ink = p->colors[1 % p->color_count];
	Screen *s = arena_alloc(m->arena, sizeof *s);
	*s = (Screen){.pen = {.m = m}, .m = m, .look = look, .thin = fmax(beside * 0.0013, 0.35), .short_side = beside,
		.nothing = is_paper ? (Rgba){255, 255, 255, 255} : (Rgba){0, 0, 0, 255}, .worn = noise_make(m->arena, p->seed + 41.0, beside * 0.045 * look->wear_length, 0.9),
		.slow = noise_make(m->arena, p->seed + 43.0, beside * 0.3 * look->wear_length, 0.7),
		.ghost_by = {cos(way) * look->ghost_shift * beside, sin(way) * look->ghost_shift * beside},
		.sheet_count = 1 + (int)js_round(look->burn * (MOST_SHEETS - 1)), .scratch = arena_new(), .is_warped = look->slip != 0 || look->twist != 0};
	noise_drift(&s->worn, time, 0.25);
	Rng slips = rng_make(p->seed * 61.0 + 5);
	for (int i = 0; i < look->slip_count; i++) {
		const double by = rng_next(&slips) - 0.5;
		s->slips[i] = by * (rng_next(&slips) < 0.5 ? 1 : 0.25);
	}
	FluxPart dealt[MOST_FLUX_PARTS];
	const FluxPart *parts = look->deals_parts ? dealt : look->parts;
	const int part_count = look->deals_parts ? flux_deal(p->seed, p->variant, dealt) : look->part_count;
	double wanted = 0;
	for (int i = 0; i < part_count; i++) wanted += parts[i].lines;
	const double lines = p->count / 5.0, density = lines * fmin(MOST_LINES / fmax(wanted * p->count / 5, 1), 1);
	const Room whole = {0, 0, m->w, m->h};
	if (look->wind_strength > 0) blow_wind(s, ink, density, &whole);
	const FluxRoom room = {.m = m, .short_side = beside, .time = time, .density = density, .thin = s->thin, .to = s, .shine = shine};
	for (int i = 0; i < part_count; i++) {
		const Room window = {parts[i].seen_from * m->w, 0, fmax(parts[i].seen_to - parts[i].seen_from, 0) * m->w, m->h};
		flux_part_rays(&room, &parts[i], i, &window);
	}
	Rng dust = rng_make(p->seed * 5.0 + 1);
	Path speck = {0};
	for (int i = 0; i < look->dust * MOST_DUST; i++) {
		double r[6];
		for (int k = 0; k < 6; k++) r[k] = rng_next(&dust);
		const double x = r[0] * m->w, y = r[1] * m->h, twinkle = 0.6 + 0.4 * cos((time * (1 + floor(r[5] * 3)) + r[4]) * TAU);
		speck.n = 0;
		path_add(m, &speck, (Vec){x, y});
		path_add(m, &speck, (Vec){x + (1 + r[2] * r[2] * r[2] * 9) * s->thin, y});
		ray_of(s, &speck, &(Ray){.color = p->color_count > 1 ? p->colors[1 + (int)(r[4] * (p->color_count - 1))] : ink, .level = r[3] * r[3] * twinkle, .width = 1,
			.fade = 1, .window = &whole});
	}
	arena_free(s->scratch);
	add_backdrop(m);
	m->scene.items[0].color = color_mix(p->colors[0], ink, look->washed * (is_paper ? 0.1 : 0.16));
	for (int i = 0; i < s->sheet_count; i++) draw_sheet(m, &s->sheets[i], is_paper ? BLEND_MULTIPLY : BLEND_ADD);
}
