#include <stdlib.h>
#include <string.h>

#include "carved_parts.h"

/* A land cut into steps, each with a flat top and a wall that falls straight from its edge, as Linjal's carved/carved.ts, carvedCut.ts and
 * carvedPaper.ts. */

enum {
	SAMPLES = 26000, /* that the land is worked out from */
	SHADOW_STEPS = 9,
	MOST_FLECKS = 7000,
	MOST_LENGTH = 1000, /* of all the edges, in how tall the picture is, where styles come to 320: with more, only some of the steps are cut */
	MOST_STEPS = 40, /* as many as Linjal's own setting goes to: only a link asks for more */
	MOST_EDGE_POINTS = 10000,
};

/* Outlines together: a step's, or a pillar's. */
typedef struct {
	Poly *v;
	int n;
} Loops;

typedef struct {
	Noise first, second;
	double far;
} Rough;

typedef struct {
	Maker *m;
	Pen pen;
	const Carved *own;
	double short_side, lean, apart, far, deepest;
	Vec middle, spread, fall, light;
	Rgba sheet, deep, inks[MOST_COLORS];
	Rough rough;
	/* The land in samples from 0 (its lowest) to 1, with nothing at the rim so steps close there, and where they lie. */
	double *values, low, high;
	int columns, rows;
	Vec least, most;
	Arena *arena; /* for the step that's being cut */
} Knife;

typedef struct {
	Loops outlines;
	double depth, level;
	Rgba top, wall;
	bool is_pillar;
} Step;

/* A piece of wall that's nearly straight. */
typedef struct {
	Vec *spots, normal; /* straight out from it */
	int count, order;
	double near;
} Wall;

static double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }

/* --- Edges --- */

/* An outline (or a line, when it's open) with points no further apart than that. */
static Poly finely(Arena *arena, Poly of, double apart, bool is_open) {
	const int sides = of.n - is_open;
	int count = is_open;
#define PIECES(i) (int)fmax(ceil(js_hypot(of.p[((i) + 1) % of.n].x - of.p[i].x, of.p[((i) + 1) % of.n].y - of.p[i].y) / apart), 1)
	for (int i = 0; i < sides; i++) count += PIECES(i);
	Poly fine = {arena_alloc(arena, ((size_t)count + 1) * sizeof(Vec)), 0};
	for (int i = 0; i < sides; i++) {
		const Vec a = of.p[i], b = of.p[(i + 1) % of.n];
		const int pieces = PIECES(i);
		for (int k = 0; k < pieces; k++) fine.p[fine.n++] = (Vec){part_way(a.x, b.x, k / (double)pieces), part_way(a.y, b.y, k / (double)pieces)};
	}
	if (is_open) fine.p[fine.n++] = of.p[of.n - 1];
	return fine;
}

/* A closed outline as a curve through its points, in steps of about so long. With a roundness of 0 it's as it came. */
static Poly curved_through(Arena *arena, Poly spots, double step, double roundness) {
	Vec *all = arena_alloc(arena, ((size_t)spots.n + 1) * sizeof *all), *ways = arena_alloc(arena, ((size_t)spots.n + 1) * sizeof *ways);
	double *length = arena_alloc(arena, ((size_t)spots.n + 1) * sizeof *length);
	int count = 0, pieces = 0;
#define APART(a, b) js_hypot((b).x - (a).x, (b).y - (a).y)
	/* Two all but on one spot have no way of their own from one to the other. */
	for (int i = 0; i < spots.n; i++)
		if (APART(spots.p[i], spots.p[(i + 1) % spots.n]) > step * 0.5) all[count++] = spots.p[i];
	if (roundness <= 0 || count < 4) return spots;
	for (int i = 0; i < count; i++) length[i] = APART(all[i], all[(i + 1) % count]), pieces += (int)ceil(length[i] / step);
	for (int i = 0; i < count; i++) {
		const Vec at = all[i], before = all[(i + count - 1) % count], after = all[(i + 1) % count];
		const double near = length[(i + count - 1) % count], far = length[i], share = near / (near + far);
		ways[i] = (Vec){part_way((at.x - before.x) / near, (after.x - at.x) / far, share), part_way((at.y - before.y) / near, (after.y - at.y) / far, share)};
	}
	Poly made = {arena_alloc(arena, ((size_t)pieces + 1) * sizeof(Vec)), 0};
	for (int i = 0; i < count; i++) {
		const Vec from = all[i], to = all[(i + 1) % count], out = ways[i], back = ways[(i + 1) % count];
		const int many = (int)ceil(length[i] / step);
		for (int k = 0; k < many; k++) {
			const double t = k / (double)many, a = t * ((1 - t) * (1 - t)) * length[i], b = t * t * (1 - t) * length[i], at = t * t * (3 - 2 * t);
#define ON(v) part_way(part_way(from.v, to.v, t), part_way(from.v, to.v, at) + out.v * a - back.v * b, roundness)
			made.p[made.n++] = (Vec){ON(x), ON(y)};
		}
	}
	return made;
}

/* Moves a place a little, always the same way there, so what shares an edge still does. */
static Rough rough_make(Arena *arena, double seed, double wide, double far) {
	Rough rough = {.far = fmax(far, 0)};
	if (far > 0) rough.first = noise_make(arena, seed + 301, wide, 0.7), rough.second = noise_make(arena, seed + 302, wide, 0.7);
	return rough;
}
static void roughen(const Rough *rough, Poly *of) {
	for (int i = 0; rough->far > 0 && i < of->n; i++) {
		const Vec at = of->p[i];
		of->p[i] = (Vec){at.x + (noise_at(&rough->first, at.x, at.y) - 0.5) * rough->far, at.y + (noise_at(&rough->second, at.x, at.y) - 0.5) * rough->far};
	}
}

/* --- Colours --- */

static Rgba dark(const Knife *k, Rgba color, double by) { return color_mix(color, k->deep, by); }
static Rgba lit(Rgba color, double by) { return color_mix(color, (Rgba){255, 255, 255, 255}, by); }
static bool is_same(Rgba a, Rgba b) { return memcmp(&a, &b, sizeof a) == 0; }

static void ink(Knife *k) {
	const Pattern *p = k->m->p;
	Rgba least = p->colors[0], most = p->colors[0];
	for (int i = 1; i < p->color_count; i++) {
		if (color_lightness(p->colors[i]) < color_lightness(least)) least = p->colors[i];
		if (color_lightness(p->colors[i]) >= color_lightness(most)) most = p->colors[i];
	}
	k->sheet = k->own->sheet_color.a ? k->own->sheet_color : color_mix(most, (Rgba){0xf7, 0xef, 0xdf, 255}, 0.72);
	/* Faded ink lets the paper through. */
	k->deep = color_mix(k->own->shade_color.a ? k->own->shade_color : color_mix(least, (Rgba){0, 0, 0, 255}, 0.7), k->sheet, k->own->fade * 0.6);
	for (int i = 0; i < p->color_count; i++) k->inks[i] = color_mix(p->colors[i], k->sheet, k->own->fade * 0.6);
}
static Rgba top_of(const Knife *k, int step) {
	const Pattern *p = k->m->p;
	/* The last colour is kept for what stands in it, where there are enough. */
	const int shared = p->color_count > 2 ? p->color_count - 1 : p->color_count;
	if (k->own->coloring == CARVED_BY_HEIGHT) return color_ramp(k->inks, shared, step / fmax(p->count, 1));
	return k->inks[k->own->coloring == CARVED_BY_WALLS ? 0 : step % shared];
}
static Rgba wall_of(const Knife *k, int step) {
	const int count = k->m->p->color_count, shared = count > 2 ? count - 1 : count;
	return k->own->coloring == CARVED_BY_WALLS && shared > 1 ? k->inks[1 + step % (shared - 1)] : top_of(k, step);
}

/* --- Paints, as shares of what they're on in Linjal: so they go by where that lies once it's been rounded --- */

typedef struct {
	Vec least, most;
} Bounds;
static Bounds bounds_of(const Poly *all, int count, bool rounds) {
	Bounds b = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
	for (int i = 0; i < count; i++)
		for (int k = 0; k < all[i].n; k++) b.least.x = fmin(b.least.x, all[i].p[k].x), b.least.y = fmin(b.least.y, all[i].p[k].y), b.most.x = fmax(b.most.x, all[i].p[k].x), b.most.y = fmax(b.most.y, all[i].p[k].y);
#define NEAR(v) (js_round((v) * 1000) / 1000)
	return rounds ? (Bounds){{NEAR(b.least.x), NEAR(b.least.y)}, {NEAR(b.most.x), NEAR(b.most.y)}} : b;
}
static Vec placed_in(Vec at, Bounds from, Bounds to) {
	const double wide = from.most.x - from.least.x, tall = from.most.y - from.least.y;
	return (Vec){to.least.x + (at.x - from.least.x) / (wide ? wide : 1) * (to.most.x - to.least.x), to.least.y + (at.y - from.least.y) / (tall ? tall : 1) * (to.most.y - to.least.y)};
}
static const Paint *paint_between(const Knife *k, Vec from, Vec to, const Stop *stops, int count) {
	Paint *paint = arena_alloc(k->m->arena, sizeof *paint);
	Stop *kept = arena_alloc(k->m->arena, (size_t)count * sizeof *kept);
	memcpy(kept, stops, (size_t)count * sizeof *kept);
	*paint = (Paint){.from = from, .to = to, .stops = kept, .count = count};
	return paint;
}
/* A flat top, lighter on the side the light comes from. */
static const Paint *flat(const Knife *k, Rgba color, Bounds of, Bounds on) {
	const double reach = (fabs(k->light.x) * k->m->w + fabs(k->light.y) * k->m->h) / 2;
	const Vec by = {k->light.x * reach, k->light.y * reach};
	return paint_between(k, placed_in((Vec){k->middle.x + by.x, k->middle.y + by.y}, of, on), placed_in((Vec){k->middle.x - by.x, k->middle.y - by.y}, of, on),
		(Stop[]){{0, lit(color, k->own->top_shade * 0.14)}, {1, dark(k, color, k->own->top_shade * 0.65)}}, 2);
}
static void put_area(Knife *k, const Poly *all, const bool *is_hole, int count, Rgba color, const Paint *paint) {
	pen_area(&k->pen, color);
	k->pen.drawn.v[k->pen.drawn.n - 1].paint = paint;
	for (int i = 0; i < count; i++) (is_hole && is_hole[i] ? pen_hole : pen_outline)(&k->pen, all[i].p, all[i].n);
}

/* --- Steps, one over the other from the lowest up --- */

static Vec fall_at(const Knife *k, Vec at) { return (Vec){k->fall.x + (at.x - k->spread.x) * k->lean, k->fall.y + (at.y - k->spread.y) * k->lean}; }
static Vec moved(const Knife *k, Vec at, double by) {
	const Vec fall = fall_at(k, at);
	return (Vec){at.x + fall.x * by, at.y + fall.y * by};
}
/* The further along the fall, the nearer to whoever looks. */
static double near_of(const Knife *k, Vec at) {
	const double dx = at.x - k->spread.x, dy = at.y - k->spread.y;
	return dot((Vec){at.x - k->middle.x, at.y - k->middle.y}, k->fall) + k->lean * (dx * dx + dy * dy) / 2;
}
static bool is_in_view(const Knife *k, Bounds b, double by) { return b.most.x + by > 0 && b.least.x - by < k->m->w && b.most.y + by > 0 && b.least.y - by < k->m->h; }

/* How high the land is as its samples have it, which is what the edges were laid by. */
static double share_at(const Knife *k, Vec at) {
	const double c = between((at.x - k->least.x) / (k->most.x - k->least.x) * (k->columns - 2) + 1, 0, k->columns - 0.001);
	const double r = between((at.y - k->least.y) / (k->most.y - k->least.y) * (k->rows - 2) + 1, 0, k->rows - 0.001);
	const int left = (int)c, top = (int)r;
	const double *v = &k->values[top * (k->columns + 1) + left], *below = v + k->columns + 1;
	return part_way(part_way(v[0], v[1], c - left), part_way(below[0], below[1], c - left), r - top);
}
/* Whether a place is on the high side of a step's edge. */
static bool is_up(const Knife *k, const Step *step, Vec at) {
	if (!step->is_pillar) return share_at(k, at) > step->level;
	bool inside = false;
	for (int i = 0; i < step->outlines.n; i++) inside ^= contour_holds(&(Contour){.spots = step->outlines.v[i].p, .n = step->outlines.v[i].n}, at);
	return inside;
}

/* Which way each side of an outline faces, away from what it's round. */
static Vec *facing_of(const Knife *k, const Step *step, Poly outline) {
	const int all = outline.n;
	const double near = k->short_side * 0.003;
	Vec *normals = arena_alloc(k->arena, (size_t)all * sizeof *normals);
	int votes = 0;
	for (int i = 0; i < all; i++) {
		const Vec from = outline.p[i], to = outline.p[(i + 1) % all];
		const double by = js_hypot(to.x - from.x, to.y - from.y), length = by ? by : 1;
		normals[i] = (Vec){(to.y - from.y) / length, (from.x - to.x) / length};
	}
	for (int i = 0; i < all; i += all / 9 > 1 ? all / 9 : 1) {
		const Vec from = outline.p[i], to = outline.p[(i + 1) % all];
		votes += is_up(k, step, (Vec){(from.x + to.x) / 2 + normals[i].x * near, (from.y + to.y) / 2 + normals[i].y * near}) ? -1 : 1;
	}
	for (int i = 0; votes < 0 && i < all; i++) normals[i] = (Vec){-normals[i].x, -normals[i].y};
	return normals;
}

typedef struct {
	Wall *v;
	int n, room;
	Vec *run, last, sum; /* the piece that's being made */
	int count, run_room;
	double length;
} Walls;

static void run_add(const Knife *k, Walls *walls, Vec at) {
	if (walls->count == walls->run_room) {
		Vec *grown = arena_alloc(k->arena, (size_t)(walls->run_room = walls->run_room ? walls->run_room * 2 : 32) * sizeof *grown);
		if (walls->count) memcpy(grown, walls->run, (size_t)walls->count * sizeof *grown);
		walls->run = grown;
	}
	walls->run[walls->count++] = at;
}
static void end_wall(const Knife *k, Walls *walls) {
	if (walls->count > 1) {
		/* Straight from end to end, so both its ends are as far along its shades. */
		const Vec first = walls->run[0], across = {walls->last.y - first.y, first.x - walls->last.x};
		const double by = js_hypot(across.x, across.y), size = (by ? by : 1) * (dot(across, walls->sum) < 0 ? -1 : 1);
		if (walls->n == walls->room) {
			Wall *grown = arena_alloc(k->arena, (size_t)(walls->room = walls->room ? walls->room * 2 : 32) * sizeof *grown);
			if (walls->n) memcpy(grown, walls->v, (size_t)walls->n * sizeof *grown);
			walls->v = grown;
		}
		Wall *wall = &walls->v[walls->n];
		*wall = (Wall){.spots = arena_alloc(k->arena, (size_t)walls->count * sizeof(Vec)), .count = walls->count, .order = walls->n++, .normal = {across.x / size, across.y / size}, .near = -INFINITY};
		memcpy(wall->spots, walls->run, (size_t)walls->count * sizeof(Vec));
		for (int i = 0; i < wall->count; i++) wall->near = fmax(wall->near, near_of(k, wall->spots[i]));
		wall->near = js_round(wall->near / k->short_side * 1e5);
	}
	walls->count = 0, walls->length = 0, walls->sum = (Vec){0, 0};
}

/* The pieces of wall that can be seen under an outline. */
static void walls_under(const Knife *k, const Step *step, Poly outline, Walls *walls) {
	const int all = outline.n;
	const double short_side = k->short_side, depth = fmax(step->depth, short_side * 0.01);
	/* How much of its own depth a piece may bend before it's cut in two; and how far it turns before the next has a shade of its own:
	 * the more the light tells, the finer. */
	const double bend = k->own->band_count > 0 ? 0.14 : 0.24, turn_step = 0.1 / (1 + k->own->contrast * 1.8);
	const Vec *facing = facing_of(k, step, outline);
	int start = -1;
	double turn = 0;
#define IS_SEEN(i) (dot(facing[i], fall_at(k, outline.p[i])) > 0.002)
	for (int i = 0; i < all && start < 0; i++)
		if (IS_SEEN(i) && !IS_SEEN((i + all - 1) % all)) start = i;
	for (int nth = 0; nth < all; nth++) {
		const int i = ((start > 0 ? start : 0) + nth) % all;
		const Vec here = outline.p[i], next = outline.p[(i + 1) % all];
		if (!IS_SEEN(i)) {
			end_wall(k, walls);
			continue;
		}
		const double angle = atan2(facing[i].y, facing[i].x), length = js_hypot(next.x - here.x, next.y - here.y);
		if (walls->count > 0) {
			const double turned = fabs(fmod(fmod(angle - turn + M_PI, TAU) + TAU, TAU) - M_PI);
			if ((turned > turn_step && walls->length > short_side * 0.003) || (turned > 0.008 && turned * (walls->length + length) > depth * bend)) {
				/* Each laps a little over the next, so no line shows between them. */
				const double lap = fmin(short_side * 0.006 / (length ? length : 1), 1);
				run_add(k, walls, (Vec){part_way(walls->last.x, next.x, lap), part_way(walls->last.y, next.y, lap)});
				end_wall(k, walls);
			}
		}
		if (!walls->count) run_add(k, walls, here), turn = angle;
		run_add(k, walls, next);
		walls->last = next, walls->length += length;
		walls->sum = (Vec){walls->sum.x + facing[i].x * length, walls->sum.y + facing[i].y * length};
	}
	end_wall(k, walls);
}

static int by_nearness(const void *a, const void *b) {
	const Wall *one = a, *other = b;
	return one->near != other->near ? (one->near < other->near ? -1 : 1) : one->order - other->order;
}

static Rgba shaded(const Knife *k, Rgba color, double facing, double down) {
	const Carved *own = k->own;
	return dark(k, dark(k, facing > 0 ? lit(color, own->contrast * facing * 0.14) : color, between(own->contrast * (0.1 - facing * (facing > 0 ? 0.1 : 0.6)), 0, 1)),
		own->darkness * (down < 0.5 ? down * 1.1 : 0.1 + down * 0.9));
}

/* The colours that go down a wall in bands under its own: another first, then its own, then the rest. */
static int bands_under(const Knife *k, Rgba color, Rgba *out) {
	int n = 0;
	for (int i = 0; i < k->m->p->color_count; i++) {
		if (is_same(k->inks[i], color)) continue;
		out[n++] = k->inks[i];
		if (n == 1) out[n++] = color;
	}
	if (!n) out[n++] = color;
	return n;
}

static const Paint *wall_paint(const Knife *k, const Wall *wall, const Step *step, Bounds of, Bounds on) {
	const double facing = dot(wall->normal, k->light), length = step->depth * dot(wall->normal, fall_at(k, wall->spots[0]));
	const Vec from = wall->spots[0], to = {from.x + wall->normal.x * length, from.y + wall->normal.y * length};
	Stop stops[2 * 17];
	Rgba bands[MOST_COLORS + 1];
	const int cuts = (int)k->own->band_count + 1, count = bands_under(k, step->wall, bands);
	for (int i = 0; i < (cuts > 1 ? cuts : 0); i++) {
		const Rgba color = i ? bands[(i - 1) % count] : step->wall;
		for (int end = 0; end < 2; end++) stops[i * 2 + end] = (Stop){(i + end) / (double)cuts, shaded(k, color, facing, (i + end) / (double)cuts)};
	}
	for (int i = 0; cuts == 1 && i < 3; i++) stops[i] = (Stop){i / 2.0, shaded(k, step->wall, facing, i / 2.0)};
	return paint_between(k, placed_in(from, of, on), placed_in(to, of, on), stops, cuts > 1 ? cuts * 2 : 3);
}

static void cut(Knife *k, const Step *step) {
	const Carved *own = k->own;
	const Loops all = step->outlines;
	const double short_side = k->short_side, depth = step->depth;
	bool *is_hole = arena_alloc(k->arena, (size_t)all.n * sizeof *is_hole);
	for (int i = 0; i < all.n; i++) {
		is_hole[i] = false;
		for (int j = 0; j < all.n; j++) is_hole[i] ^= j != i && contour_holds(&(Contour){.spots = all.v[j].p, .n = all.v[j].n}, all.v[i].p[0]);
	}
	Poly *made = arena_alloc(k->arena, (size_t)all.n * sizeof *made);
	if (own->shadow_strength > 0 && own->shadow_length > 0 && depth > 0) {
		Poly *soft = arena_alloc(k->arena, (size_t)all.n * sizeof *soft);
		for (int i = 0; i < all.n; i++) {
			soft[i] = (Poly){arena_alloc(k->arena, (size_t)all.v[i].n * sizeof(Vec)), all.v[i].n}, made[i].p = arena_alloc(k->arena, (size_t)all.v[i].n * sizeof(Vec));
			memcpy(soft[i].p, all.v[i].p, (size_t)all.v[i].n * sizeof(Vec));
			/* A pillar's points are kept: on a round one, which of them go would be a toss-up. */
			if (!step->is_pillar) soft[i].n = line_simplify(k->arena, soft[i].p, soft[i].n, short_side * 0.0025);
			made[i].n = soft[i].n;
		}
		Rgba color = dark(k, (Rgba){0, 0, 0, 255}, 1);
		color.a = (uint8_t)js_round(between(own->shadow_strength * 0.95 / SHADOW_STEPS, 0, 1) * 255);
		for (int nth = SHADOW_STEPS; nth > 0; nth--) {
			const double by = depth + own->shadow_length * short_side * pow(nth / (double)SHADOW_STEPS, 1.4);
			for (int i = 0; i < all.n; i++)
				for (int at = 0; at < soft[i].n; at++) made[i].p[at] = moved(k, soft[i].p[at], by);
			put_area(k, made, is_hole, all.n, color, NULL);
		}
	}
	Walls walls = {0};
	for (int i = 0; i < all.n; i++) walls_under(k, step, all.v[i], &walls);
	/* What's nearer covers what's behind it. */
	if (walls.n > 1) qsort(walls.v, (size_t)walls.n, sizeof *walls.v, by_nearness);
	for (int i = 0; depth > 0 && i < walls.n; i++) {
		const Wall *wall = &walls.v[i];
		/* It starts a little under the top, or what's below would show as a line between them. */
		const double lap = fmax(k->far / 2, short_side * 0.002);
		Poly outline = {arena_alloc(k->arena, (size_t)wall->count * 2 * sizeof(Vec)), wall->count * 2};
		for (int at = 0; at < wall->count; at++) {
			outline.p[at] = (Vec){wall->spots[at].x - wall->normal.x * lap, wall->spots[at].y - wall->normal.y * lap};
			outline.p[wall->count * 2 - 1 - at] = moved(k, wall->spots[at], depth);
		}
		const Bounds bounds = bounds_of(&outline, 1, false);
		if (is_in_view(k, bounds, 0)) put_area(k, &outline, NULL, 1, step->wall, wall_paint(k, wall, step, bounds, bounds_of(&outline, 1, true)));
	}
	for (int i = 0; i < all.n; i++) {
		made[i] = all.v[i];
		if (k->far > 0) made[i] = finely(k->arena, all.v[i], k->apart, false), roughen(&k->rough, &made[i]);
	}
	put_area(k, made, is_hole, all.n, step->top, flat(k, step->top, bounds_of(made, all.n, false), bounds_of(made, all.n, true)));
	if (own->rim_strength > 0) {
		const Rgba color = lit(step->top, own->rim_strength * (color_lightness(step->top) > 0.5 ? 0.85 : 0.35));
		const double width = short_side * 0.0016 * own->rim_width;
		for (int i = 0; i < walls.n; i++) {
			Poly line = {walls.v[i].spots, walls.v[i].count};
			if (k->far > 0) line = finely(k->arena, line, k->apart, true), roughen(&k->rough, &line);
			bool is_shown = false;
			for (int at = 1; at < line.n && !is_shown; at++) is_shown = is_in_view(k, bounds_of(&(Poly){&line.p[at - 1], 2}, 1, false), width / 2);
			if (is_shown) pen_line(&k->pen, line.p, line.n, color, width, 0, PEN_ROUND);
		}
	}
	k->pen.areas++;
}

/* --- What stands in it --- */

static Loops pillar_outlines(const Knife *k, const Pillar *one, double share) {
	Loops all = {arena_alloc(k->arena, (size_t)one->count * sizeof(Poly)), one->count};
	for (int i = 0; i < one->count; i++) {
		all.v[i] = (Poly){arena_alloc(k->arena, (size_t)one->counts[i] * sizeof(Vec)), one->counts[i]};
		for (int at = 0; at < one->counts[i]; at++)
			all.v[i].p[at] = (Vec){one->of->x * k->m->w + one->spots[i][at].x * k->short_side * share, one->of->y * k->m->h + one->spots[i][at].y * k->short_side * share};
	}
	return all;
}

static void stand_pillar(Knife *k, const Pillar *one) {
	const CarvedPillar *of = one->of;
	const int count = k->m->p->color_count, nth = (int)of->color_number - 1;
	const Rgba color = k->inks[nth % count], next = k->inks[(nth + 1) % count];
	const Bounds box = {{0, 0}, {k->m->w, k->m->h}};
	cut(k, &(Step){.outlines = pillar_outlines(k, one, 1), .depth = of->height * fmax(k->own->depth, 0.02) * k->short_side, .top = color, .wall = color, .is_pillar = true});
	for (int ring = 1; ring <= of->ring_count; ring++) {
		Poly line = finely(k->arena, pillar_outlines(k, one, 1 - ring / (of->ring_count + 1)).v[0], k->apart, false);
		roughen(&k->rough, &line);
		const Rgba shown = ring % 2 ? next : color;
		put_area(k, &line, NULL, 1, shown, flat(k, shown, box, bounds_of(&line, 1, true)));
	}
	k->pen.areas++;
}

/* --- Paper --- */

/* Ink that's come off in flecks, more of it in some places than in others. There's a place for every one, so none ever crosses another,
 * and by chance how many of them are there. */
static void add_worn(Knife *k) {
	const Maker *m = k->m;
	const Carved *own = k->own;
	const double share = pow(own->wear, 1.6) * 0.7, side = fmax(k->short_side * 0.0075 * own->wear_size, sqrt(m->w * m->h * share / MOST_FLECKS));
	const Noise where = noise_make(k->arena, m->p->seed + 502.0, k->short_side * 0.22, 0.6);
	Rng rng = rng_make(m->p->seed * 31.0 + 17);
	Polys flecks = {0};
	for (int row = 0; row * side < m->h; row++) {
		const double y = (row + 0.5) * side;
		/* Every other row is half a place along, or they'd line up into a grid. */
		for (double x = row % 2 * side * 0.5; x < m->w; x += side) {
			double thrown[12];
			for (int i = 0; i < 12; i++) thrown[i] = rng_next(&rng);
			if (thrown[0] > share * between((noise_at(&where, x, y) - 0.5) * 3.4 + 0.75, 0.12, 1.6)) continue;
			/* Few are large. A long one is thin, as a scratch is. */
			const double radius = side * (0.12 + 0.34 * pow(thrown[1], 2.5) + 0.03 * own->wear), thin = part_way(0.35, 1, thrown[3]), room = side - radius * 2;
			const Vec at = {x + (thrown[4] - 0.5) * room, y + (thrown[5] - 0.5) * room};
			const double across = cos(thrown[2] * TAU), up = sin(thrown[2] * TAU);
			Vec spots[6];
			for (int i = 0; i < 6; i++) {
				const double angle = (i + thrown[6 + i] * 0.6) / 6 * TAU, reach = radius * (0.62 + thrown[6 + i] * 0.38), px = cos(angle) * reach, py = sin(angle) * reach * thin;
				spots[i] = (Vec){at.x + px * across - py * up, at.y + px * up + py * across};
			}
			polys_add(m->arena, &flecks, spots, 6);
		}
	}
	if (!flecks.n) return;
	Item *item = add_item(k->m, I_FILL, k->sheet);
	item->shape = flecks, item->opacity = 0.5 + own->wear * 0.35;
}

/* What the print is cut by, with its margin and torn edge. */
static const Polys *sheet_edge(Knife *k) {
	const Maker *m = k->m;
	const double short_side = k->short_side, by = k->own->sheet_margin * short_side;
	Vec corners[] = {{by, by}, {m->w - by, by}, {m->w - by, m->h - by}, {by, m->h - by}};
	const Rough torn = rough_make(k->arena, m->p->seed + 40.0, short_side * 0.05, fmin(k->own->torn_edge * short_side * 0.035, by * 1.6));
	Poly edge = finely(k->arena, (Poly){corners, 4}, short_side * 0.006, false);
	roughen(&torn, &edge);
	Polys *all = arena_alloc(m->arena, sizeof *all);
	polys_add(m->arena, all, edge.p, edge.n);
	return all;
}

/* --- The land --- */

static void sample_land(Knife *k, const Land *land) {
	const double wide = k->most.x - k->least.x, tall = k->most.y - k->least.y;
	/* Read at fewer places, an edge runs straight from one to the next. */
	const double side = sqrt(wide * tall / (SAMPLES * pow(0.015, sqrt(k->own->angularity))));
	const int columns = k->columns = (int)ceil(wide / side) + 2, rows = k->rows = (int)ceil(tall / side) + 2, count = (columns + 1) * (rows + 1);
	k->values = arena_alloc(k->pen.scratch, (size_t)count * sizeof *k->values), k->low = INFINITY, k->high = -INFINITY;
	for (int i = 0; i < count; i++) {
		const double x = k->least.x + (i % (columns + 1) - 1) * wide / (columns - 2), y = k->least.y + (i / (columns + 1) - 1) * tall / (rows - 2);
		k->values[i] = carved_height(land, (x - k->middle.x) / k->short_side, (y - k->middle.y) / k->short_side);
		k->low = fmin(k->low, k->values[i]), k->high = fmax(k->high, k->values[i]);
	}
	for (int i = 0; i < count; i++) {
		const int c = i % (columns + 1), r = i / (columns + 1);
		k->values[i] = !r || !c || r == rows || c == columns ? -1 : (k->values[i] - k->low) / (k->high - k->low ? k->high - k->low : 1);
	}
}

/* Where a step is, from 0 to 1, in bunches with calm land between them. */
static double level_of(const Carved *own, int step, int count) {
	const double at = (step + 0.5) / count * own->bunch_count, within = at - floor(at);
	return 0.04 + 0.92 * ((floor(at) + part_way(within, 0.5 + (within - 0.5) * 0.25, own->bunching)) / own->bunch_count);
}

static Loops cut_at(Knife *k, double level) {
	int count = 0;
	Arena *arena = k->pen.scratch;
	Contour *lines = field_contours(arena, k->values, k->columns, k->rows, k->most.x - k->least.x, k->most.y - k->least.y, true, level, &count);
	Loops all = {arena_alloc(arena, ((size_t)count + 1) * sizeof(Poly)), 0};
	for (int i = 0; i < count; i++) {
		for (int at = 0; at < lines[i].n; at++) lines[i].spots[at].x += (k->least.x + k->most.x) / 2, lines[i].spots[at].y += (k->least.y + k->most.y) / 2;
		Poly line = curved_through(arena, (Poly){lines[i].spots, lines[i].n}, k->short_side * 0.003, 1 - fmin(k->own->angularity * 5, 1));
		line.n = line_simplify(arena, line.p, line.n, k->short_side * 0.0001);
		if (line.n > 3) all.v[all.n++] = line;
	}
	return all;
}

static double depth_of(const Knife *k, int step, int steps) {
	return fmax(k->own->depth * k->short_side * (1 + k->own->depth_growth * step / fmax(steps - 1, 1)), 0);
}

void add_carved(Maker *m) {
	const Pattern *p = m->p;
	const Carved *own = &p->carved;
	const double beside = fmin(m->w, m->h), fall = own->fall_angle * M_PI / 180, light = own->light_angle * M_PI / 180, seed = p->seed;
	Arena *arena = arena_new();
	Knife knife = {.m = m, .own = own, .short_side = beside, .lean = own->spread * 2 / beside, .far = own->roughness * beside * 0.018, .middle = {m->w / 2, m->h / 2},
		.spread = {own->spread_x * m->w, own->spread_y * m->h}, .fall = {cos(fall), sin(fall)}, .light = {cos(light), sin(light)}, .arena = arena,
		.pen = {.m = m, .scratch = arena}}, *k = &knife;
	ink(k);
	const int steps = (int)between(p->count, 1, MOST_STEPS);
	k->deepest = fmax(depth_of(k, 0, steps), depth_of(k, steps - 1, steps));
	/* What stands just outside still lets its wall down into the picture. */
	double reach[4] = {0};
	for (int i = 0; i < 4; i++) {
		const Vec by = fall_at(k, (Vec){i % 2 * m->w, i / 2 * m->h});
		reach[0] = fmax(reach[0], by.x), reach[1] = fmax(reach[1], -by.x), reach[2] = fmax(reach[2], by.y), reach[3] = fmax(reach[3], -by.y);
	}
	for (int i = 0; i < 4; i++) reach[i] = beside * 0.03 + fmin(reach[i] * k->deepest, beside * 1.5);
	k->least = (Vec){-reach[0], -reach[2]}, k->most = (Vec){m->w + reach[1], m->h + reach[3]};
	const Vec half = {m->w / beside / 2, m->h / beside / 2};
	const double time = p->finish.flow_shift - floor(p->finish.flow_shift);
	const Land land = carved_land(p->variant, seed, time, half, own->winding, own->scale), at_rest = carved_land(p->variant, seed, 0, half, own->winding, own->scale);
	sample_land(k, &land);
	Loops *cuts = arena_alloc(arena, (size_t)steps * sizeof *cuts);
	double length = 0;
	for (int i = 0; i < steps; i++) {
		cuts[i] = cut_at(k, level_of(own, i, steps));
		for (int j = 0; j < cuts[i].n; j++)
			for (int at = 0; at < cuts[i].v[j].n; at++) length += APART(cuts[i].v[j].p[at], cuts[i].v[j].p[(at + 1) % cuts[i].v[j].n]);
	}
	const int every = (int)fmax(ceil(length / beside / MOST_LENGTH), 1);
	k->apart = fmax(beside * 0.0035, length / MOST_EDGE_POINTS);
	/* Waves shorter than a few points would come out as corners. */
	k->rough = rough_make(arena, seed, fmax(beside * 0.02, k->apart * 5), k->far);

	CarvedPillar dealt[MOST_PILLARS];
	const CarvedPillar *pillars = own->deals_pillars ? dealt : own->pillars;
	const int pillar_count = own->deals_pillars ? carved_deal(seed, dealt) : own->pillar_count;
	/* How many steps are behind each: those under its foot. It goes by the land at rest, or it would jump from one side of a step to the
	 * other as they move. */
	int under[MOST_PILLARS];
	for (int i = 0; i < pillar_count; i++) {
		const CarvedPillar *one = &pillars[i];
		const Vec foot = moved(k, (Vec){one->x * m->w, one->y * m->h}, one->size * beside * 0.5 + one->height * own->depth * beside);
		const double high = (carved_height(&at_rest, (foot.x - k->middle.x) / beside, (foot.y - k->middle.y) / beside) - k->low) / (k->high - k->low ? k->high - k->low : 1);
		under[i] = one->is_in_front ? steps : 0;
		for (int step = 0; step < steps && !one->is_in_front; step++) under[i] += level_of(own, step, steps) <= high;
	}
	add_backdrop(m);
	if (own->sheet_margin > 0) {
		m->scene.items[0].color = k->sheet;
		add_layer(m)->clip = sheet_edge(k);
		add_item(m, I_FILL, k->sheet)->shape = m->scene.items[0].shape;
	}
	const Bounds box = {{0, 0}, {m->w, m->h}};
	Item *ground = &m->scene.items[m->scene.count - 1];
	ground->color = top_of(k, 0), ground->paint = flat(k, ground->color, box, box);
	for (int i = 0; i <= steps; i++) {
		k->arena = arena_new();
		if (i && i % every == 0 && cuts[i - 1].n)
			cut(k, &(Step){.outlines = cuts[i - 1], .depth = depth_of(k, i - 1, steps), .level = level_of(own, i - 1, steps), .top = top_of(k, i), .wall = wall_of(k, i)});
		for (int nth = 0; nth < pillar_count; nth++) {
			if (under[nth] != i) continue;
			const Pillar one = carved_pillar(&pillars[nth], own->angularity);
			stand_pillar(k, &one);
		}
		arena_free(k->arena);
	}
	k->arena = arena;
	pen_end(&k->pen, 0, 0);
	if (own->wear > 0) add_worn(k);
	if (own->sheet_margin > 0) end_layer(m);
	/* Specks of light and dark over everything, as paper has. */
	for (int i = 0; own->paper_strength > 0 && i < 2; i++)
		add_grain(m, i ? (Rgba){0, 0, 0, 255} : (Rgba){255, 255, 255, 255}, own->paper_strength * 0.22, own->paper_size, i + 1, i ? BLEND_MULTIPLY : BLEND_ADD);
	arena_free(arena);
}
