#include <stdlib.h>
#include <string.h>

#include "own.h"
#include "scene_parts.h"

/* Linjal's Heat map: many paths between a few hotspots, each part of them coloured by how much else
 * passes near it, over the same heat as ground, with specks strewn round them. The random numbers are
 * drawn in Linjal's order: each one moves the next along. */

#define PATH_STEPS 16 /* of heat that the paths and the specks are coloured in */
#define SPECK_STEPS 8
#define MOST_STRETCHES 13000 /* that all the paths together are drawn in */
#define MOST_DASHES 14000
#define MOST_CONNECTED 500 /* paths of all the connections together */

typedef struct {
	Vec *spots; /* close along it */
	int n;
	double phase; /* how far along the first pulse is, so paths don't pulse as one */
	double pulse, pulse_count, pulse_speed;
} Trail;

typedef struct {
	Trail *v;
	int n;
} Trails;

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double wrap(double x) { return fmod(fmod(x, 1) + 1, 1); }
static double square(double x) { return x * x; }

/* A number from about -1 to 1, most often near 0. */
static double near(Rng *rng) {
	double sum = rng_next(rng);
	sum += rng_next(rng);
	sum += rng_next(rng);
	return sum / 1.5 - 1;
}

/* --- Hotspots --- */

typedef struct {
	Vec at;
	double weight;
} Thrown;

static int throw_hotspots(const Maker *m, Thrown spots[MOST_HOTSPOTS]) {
	const Pattern *p = m->p;
	Rng rng = rng_make((double)p->seed * 6151 + 5);
	/* The placed ones are the first of the count. One is thrown even so: where a path would go that no
	 * placed hotspot draws. */
	int wanted = (int)clamp(p->count - p->heat.point_count, 1, MOST_HOTSPOTS);
	for (int i = 0; i < wanted; i++) {
		/* The place farthest from the hotspots so far, of a few thrown. */
		double farthest = -1;
		for (int tries = 0; tries < 8; tries++) {
			Vec at;
			at.x = rng_next(&rng) - 0.5;
			at.y = rng_next(&rng) - 0.5;
			double far = 1;
			for (int k = 0; k < i; k++) far = fmin(far, hypot(at.x - spots[k].at.x, at.y - spots[k].at.y));
			if (far <= farthest) continue;
			farthest = far;
			spots[i].at = at;
		}
		spots[i].weight = 0.35 + pow(rng_next(&rng), 1.5);
	}
	Vec middle = center_at(m);
	for (int i = 0; i < wanted; i++)
		spots[i].at = (Vec){middle.x + spots[i].at.x * m->w * p->height * 1.1,
			middle.y + spots[i].at.y * m->h * p->height * 1.1};
	return wanted;
}

/* What the hotspots that someone placed do to the paths: which end at them, and how those passing by
 * bend towards them. */
typedef struct {
	int n;
	Vec at[MOST_HOTSPOTS];
	double pull[MOST_HOTSPOTS], edges[MOST_HOTSPOTS], reach;
	bool leaves_none;
} Placed;

static Placed place_hotspots(const Maker *m, double thrown_weight) {
	const double pull_weight = 3;
	const Heat *heat = &m->p->heat;
	Placed placed = {.n = heat->point_count, .reach = fmax(m->w, m->h) * 0.24};
	placed.leaves_none = placed.n >= m->p->count;
	double whole = placed.leaves_none ? 0 : thrown_weight, sum = 0;
	for (int i = 0; i < placed.n; i++) {
		placed.at[i] = (Vec){heat->points[i].x * m->w, heat->points[i].y * m->h};
		placed.pull[i] = heat->points[i].pull;
		whole += placed.pull[i] * pull_weight + (placed.leaves_none ? 1e-6 : 0);
	}
	for (int i = 0; i < placed.n; i++) {
		sum += placed.pull[i] * pull_weight + (placed.leaves_none ? 1e-6 : 0);
		placed.edges[i] = sum / whole;
	}
	return placed;
}

static double is_past(double edge, double share) {
	const double changing_over = 0.03;
	if (edge <= 0) return 0;
	double t = clamp((edge - share) / changing_over + 0.5, 0, 1);
	return t * t * (3 - 2 * t);
}

/* How much a path that drew `share` ends at each of them, from 0 to 1; what's left, elsewhere. */
static void drawn_to(const Placed *placed, double share, double *much) {
	for (int i = 0; i < placed->n; i++) {
		bool last = placed->leaves_none && i == placed->n - 1;
		much[i] = (last ? 1 : is_past(placed->edges[i], share)) - (i > 0 ? is_past(placed->edges[i - 1], share) : 0);
	}
}

static Vec end_of(const Placed *placed, Vec own, const double *much) {
	Vec at = own;
	for (int i = 0; i < placed->n; i++) {
		at.x += (placed->at[i].x - own.x) * much[i];
		at.y += (placed->at[i].y - own.y) * much[i];
	}
	return at;
}

static double nearness(double dx, double dy, double within) { return exp(-(dx * dx + dy * dy) / (within * within)); }

/* A place on a path, drawn towards the hotspots near it. What's at one is left to it, so two close
 * together each keep their heat where they are. */
static Vec bent(const Placed *placed, Vec at) {
	double holds[MOST_HOTSPOTS], x = 0, y = 0, whole = 0;
	for (int i = 0; i < placed->n; i++)
		holds[i] = clamp(placed->pull[i] / 0.15, 0, 1) *
			nearness(placed->at[i].x - at.x, placed->at[i].y - at.y, placed->reach * 0.45);
	for (int i = 0; i < placed->n; i++) {
		double dx = placed->at[i].x - at.x, dy = placed->at[i].y - at.y;
		double much = placed->pull[i] * 0.6 * nearness(dx, dy, placed->reach);
		for (int k = 0; k < placed->n; k++)
			if (k != i) much *= 1 - holds[k];
		x += dx * much;
		y += dy * much;
		whole += much;
	}
	/* Several on one side never draw it past them. */
	double fits = fmax(whole / 0.75, 1);
	return (Vec){at.x + x / fits, at.y + y / fits};
}

/* --- The paths --- */

typedef struct {
	Maker *m;
	Noise land;
	double longest, longer; /* the box's longer side; and the path from end to end */
	int steps;
	Rng rng;
	double r1, r2, r3, phase;
	Vec start, a, b, own;
} Way;

/* Two readings of the same land far apart are a push across and one down. */
static Vec push_at(const Way *w, double x, double y) {
	return (Vec){noise_at(&w->land, x, y) - 0.5, noise_at(&w->land, x + w->longest * 7.3, y + w->longest * 3.1) - 0.5};
}

/* Round and round one hotspot, a little further out each time. */
static int orbit(Way *w, Vec *spots) {
	const Pattern *p = w->m->p;
	double turns = 1 + floor(w->r1 * 3), inner = p->size * (0.4 + w->r2 * 2.6);
	double flat = 0.45 + rng_next(&w->rng) * 0.55, lean = rng_next(&w->rng) * TAU, outer = inner * (1 + w->r3 * 0.9);
	for (int i = 0; i <= w->steps; i++) {
		double t = (double)i / w->steps, turn = t * turns * TAU + w->phase * TAU, far = lerp(inner, outer, t);
		double x = cos(turn) * far, y = sin(turn) * far * flat;
		Vec at = {w->start.x + x * cos(lean) - y * sin(lean), w->start.y + x * sin(lean) + y * cos(lean)};
		Vec push = push_at(w, at.x + w->own.x, at.y + w->own.y);
		spots[i] = (Vec){at.x + push.x * p->stray * far * 1.8, at.y + push.y * p->stray * far * 1.8};
	}
	return w->steps + 1;
}

/* One clean curve, leaning to a side: all alike when bundled, any way when not. */
static int arc(Way *w, Vec *spots) {
	const Pattern *p = w->m->p;
	Vec a = w->a, b = w->b, push = push_at(w, (a.x + b.x) / 2, (a.y + b.y) / 2);
	double lean = lerp(near(&w->rng) * 0.9, 0.35, p->heat.bundling) * (0.3 + p->stray * 1.4);
	Vec bend = {(a.x + b.x) / 2 - (b.y - a.y) * lean + push.x * w->longer * p->stray,
		(a.y + b.y) / 2 + (b.x - a.x) * lean + push.y * w->longer * p->stray};
	for (int i = 0; i <= 40; i++) {
		double t = i / 40.0, f = (1 - t) * (1 - t), g = 2 * t * (1 - t), h = t * t;
		spots[i] = (Vec){a.x * f + bend.x * g + b.x * h, a.y * f + bend.y * g + b.y * h};
	}
	return 41;
}

static double sign(double x) { return (x > 0) - (x < 0); }

static Vec on_street(Vec at, double pitch) {
	return (Vec){js_round(at.x / pitch) * pitch, js_round(at.y / pitch) * pitch};
}

/* On a grid of streets, turning only at crossings, now and then cutting a corner. */
static Path street(Way *w) {
	const Pattern *p = w->m->p;
	double pitch = fmax(p->size * lerp(0.35, 0.8, p->heat.bundling), w->longest / 160);
	int stops = 1 + (int)js_round(p->stray * 4);
	Path path = {0};
	Vec at = on_street(w->a, pitch);
	for (int stop = 1; stop <= stops; stop++) {
		double t = (double)stop / stops, off = stop < stops ? p->stray * w->longer * 0.35 : 0;
		Vec to;
		to.x = lerp(w->a.x, w->b.x, t) + near(&w->rng) * off;
		to.y = lerp(w->a.y, w->b.y, t) + near(&w->rng) * off;
		to = on_street(to, pitch);
		bool across_first = rng_next(&w->rng) < 0.5;
		double dx = to.x - at.x, dy = to.y - at.y;
		double cut = fmin(fmin(fabs(dx), fabs(dy)), pitch * (rng_next(&w->rng) < 0.4 ? 3 : 1));
		const Vec next[3] = {
			across_first ? (Vec){to.x - sign(dx) * cut, at.y} : (Vec){at.x, to.y - sign(dy) * cut},
			across_first ? (Vec){to.x, at.y + sign(dy) * cut} : (Vec){at.x + sign(dx) * cut, to.y}, to};
		for (int k = 0; k < 3; k++) {
			double far = hypot(next[k].x - at.x, next[k].y - at.y), parts = fmax(ceil(far / pitch), 1);
			for (int i = 0; i < parts && far > 0.01; i++)
				path_add(w->m, &path, (Vec){lerp(at.x, next[k].x, i / parts), lerp(at.y, next[k].y, i / parts)});
			at = next[k];
		}
	}
	path_add(w->m, &path, at);
	return path;
}

/* Milling about a hotspot in smooth loops, and then away through the land to the next. */
static int wander(Way *w, Vec *spots) {
	const Pattern *p = w->m->p;
	int milling = p->heat.linger > 0 ? (int)js_round(w->steps * 0.42) : 0, going = w->steps - milling, n = 0;
	double f1 = 0.5 + rng_next(&w->rng) * 1.1, f2 = 0.5 + rng_next(&w->rng) * 1.1;
	double p1 = rng_next(&w->rng), p2 = rng_next(&w->rng);
	double wide = p->size * p->heat.linger * (0.9 + rng_next(&w->rng) * 3.4);
	for (int i = 0; i < milling; i++) {
		double t = (double)i / milling, far = wide * pow(sin(M_PI * (1 - t) / 2), 0.8);
		Vec push = push_at(w, w->a.x + w->own.x + t * p->size * 3, w->a.y + w->own.y);
		spots[n++] = (Vec){w->a.x + (sin(TAU * (f1 * t + p1)) + push.x * p->stray * 2) * far,
			w->a.y + (sin(TAU * (f2 * t + p2)) + push.y * p->stray * 2) * far};
	}
	for (int i = 0; i <= going; i++) {
		double t = (double)i / going, x = lerp(w->a.x, w->b.x, t), y = lerp(w->a.y, w->b.y, t);
		Vec push = push_at(w, x + w->own.x, y + w->own.y);
		/* At the very end the sine is a hair off nothing, or below it. */
		double arch = sin(M_PI * t), off = arch > 0 ? pow(arch, 0.75) * p->stray * (w->longer * 0.9 + p->size * 2) * 1.5 : 0;
		spots[n++] = (Vec){x + push.x * off, y + push.y * off};
	}
	return n;
}

static int pick(const Thrown *spots, int count, double whole, double share) {
	double left = share * whole;
	for (int i = 0; i < count; i++)
		if ((left -= spots[i].weight) <= 0) return i;
	return 0;
}

static void add_paths(Maker *m, Trails *trails) {
	const Pattern *p = m->p;
	const Heat *heat = &p->heat;
	Thrown hotspots[MOST_HOTSPOTS];
	int spot_count = throw_hotspots(m, hotspots), paths = (int)js_round(heat->path_count);
	double whole = 0;
	for (int i = 0; i < spot_count; i++) whole += hotspots[i].weight;
	Placed placed = place_hotspots(m, whole);
	Way w = {.m = m, .longest = fmax(m->w, m->h)};
	w.land = noise_make(m->arena, p->seed + 31.0, w.longest / 4, 0.12);
	noise_drift(&w.land, p->finish.field_shift - js_round(p->finish.field_shift), p->finish.field_reach);
	w.steps = (int)clamp(floor((double)MOST_STRETCHES / (paths > 1 ? paths : 1)), 32, 130);
	for (int path = 0; path < paths; path++) {
		w.rng = rng_make((double)p->seed * 7717 + path * 131 + 1);
		int from = pick(hotspots, spot_count, whole, rng_next(&w.rng));
		w.r1 = rng_next(&w.rng);
		w.r2 = rng_next(&w.rng);
		w.r3 = rng_next(&w.rng);
		bool strays = rng_next(&w.rng) < heat->stray_share;
		int other = spot_count > 1 ? (from + 1 + (int)floor(w.r1 * (spot_count - 1))) % spot_count : from;
		Vec open = {w.r2 * m->w, w.r3 * m->h}, end = strays || other == from ? open : hotspots[other].at;
		w.start = hotspots[from].at;
		if (placed.n) {
			/* Their own numbers, so the paths no placed hotspot draws stay as they were. */
			Rng draws = rng_make((double)p->seed * 3571 + path * 197 + 3);
			double first[MOST_HOTSPOTS], last[MOST_HOTSPOTS], back = 0;
			drawn_to(&placed, rng_next(&draws), first);
			drawn_to(&placed, rng_next(&draws), last);
			/* From a hotspot and back to the same one, it sets out for open ground instead. */
			for (int i = 0; i < placed.n; i++) back += first[i] * last[i];
			w.start = end_of(&placed, w.start, first);
			Vec to = strays ? open : end_of(&placed, end, last);
			end = (Vec){lerp(to.x, open.x, back), lerp(to.y, open.y, back)};
		}
		double jitter[4];
		for (int i = 0; i < 4; i++) jitter[i] = near(&w.rng) * p->size * 0.8;
		w.a = (Vec){w.start.x + jitter[0], w.start.y + jitter[1]};
		w.b = (Vec){end.x + jitter[2], end.y + jitter[3]};
		w.phase = rng_next(&w.rng);
		w.own.x = rng_next(&w.rng) * w.longest * 1.4 * square(1 - heat->bundling);
		w.own.y = rng_next(&w.rng) * w.longest * 1.4 * square(1 - heat->bundling);
		w.longer = hypot(w.b.x - w.a.x, w.b.y - w.a.y);
		Trail trail = {.phase = w.phase, .pulse = heat->pulse_strength, .pulse_count = heat->pulse_count, .pulse_speed = 1};
		if (p->variant == V_STREETS) {
			Path path_made = street(&w);
			trail.spots = path_made.p;
			trail.n = path_made.n;
		} else {
			trail.spots = arena_alloc(m->arena, ((size_t)w.steps + 42) * sizeof(Vec));
			trail.n = p->variant == V_ORBITS ? orbit(&w, trail.spots) : p->variant == V_ARCS_OVER ? arc(&w, trail.spots) :
				wander(&w, trail.spots);
			/* Streets keep to their grid, so only where they lead is drawn. */
			for (int i = 0; placed.n && i < trail.n; i++) trail.spots[i] = bent(&placed, trail.spots[i]);
		}
		trails->v[trails->n++] = trail;
	}
}

/* --- The lines drawn from one placed hotspot on to the next, each a bundle of paths --- */

typedef struct {
	Vec a, b, across;
	double length;
	int leg;
} Leg;

static double off_at(const HeatConnection *one, const Noise *field, double longest, double place, double side,
	double swing, double t, double length, double x, double y) {
	double arch = fmax(sin(M_PI * t), 0), off = 0;
	if (one->route == ROUTE_CURVED) off = one->bend * length * 2 * t * (1 - t);
	if (one->route == ROUTE_WAVY) off = one->bend * length * 0.3 * sin(one->wave_count * TAU * t) * pow(arch, 0.35);
	if (one->route == ROUTE_WANDERING) {
		/* Three readings side by side level out its finest bumps, which would show as corners. */
		double apart = longest * 0.022;
		x += longest * (place * 3.7 + side * one->fan * 0.2);
		double land = (noise_at(field, x - apart, y - apart) + noise_at(field, x, y) + noise_at(field, x + apart, y + apart)) / 3;
		off = (land - 0.5) * one->bend * length * 2.2 * pow(arch, 1.3);
	}
	return off + swing * length * arch + side * one->fan * length * 0.3 * pow(arch, 0.8);
}

static void add_connections(Maker *m, Trails *trails, double kept, double wanted) {
	const Pattern *p = m->p;
	const Heat *heat = &p->heat;
	const Finish *f = &p->finish;
	double longest = fmax(m->w, m->h);
	Noise field = noise_make(m->arena, p->seed + 67.0, longest / 2.5, 0);
	noise_drift(&field, f->field_shift - js_round(f->field_shift), f->field_reach);
	double steps = clamp(floor(MOST_STRETCHES / fmax(wanted * kept, 1)), 28, 72);
	for (int c = 0; c < heat->connection_count; c++) {
		const HeatConnection *one = &heat->connections[c];
		int place = own_place(one->id), leg_count = 0;
		Leg legs[MOST_HOTSPOTS];
		for (int i = 0; i + 1 < one->stop_count; i++) {
			const Hotspot *from = &heat->points[one->stops[i]], *to = &heat->points[one->stops[i + 1]];
			Leg leg = {{from->x * m->w, from->y * m->h}, {to->x * m->w, to->y * m->h}, {0, 0}, 0, i};
			leg.length = hypot(leg.b.x - leg.a.x, leg.b.y - leg.a.y);
			if (leg.length < 1) continue; /* in the same place */
			leg.across = (Vec){-(leg.b.y - leg.a.y) / leg.length, (leg.b.x - leg.a.x) / leg.length};
			legs[leg_count++] = leg;
		}
		if (!leg_count) continue;
		/* Each swings in its own time, all where they are at rest at a whole turn. */
		double rest = place * 0.37, swing = one->sway * 0.22 * (sin(TAU * (f->flow_shift + rest)) - sin(TAU * rest));
		int pieces = (int)fmax(js_round(steps / leg_count), 12), paths = (int)fmax(js_round(one->path_count * kept), 1);
		for (int path = 0; path < paths; path++) {
			Rng rng = rng_make((double)p->seed * 5227 + place * 911.0 + path * 53 + 7);
			double phase = rng_next(&rng), side = near(&rng), loose = p->size * 0.7 * fmin(one->fan * 4, 1);
			Vec ends[MOST_HOTSPOTS];
			for (int i = 0; i < one->stop_count; i++) {
				ends[i].x = near(&rng) * loose;
				ends[i].y = near(&rng) * loose;
			}
			Trail trail = {.spots = arena_alloc(m->arena, (size_t)(leg_count * pieces + 1) * sizeof(Vec)),
				.phase = one->in_step ? 0 : phase, .pulse = one->pulse_strength, .pulse_count = one->pulse_count,
				.pulse_speed = one->pulse_speed};
			for (int k = 0; k < leg_count; k++) {
				const Leg *leg = &legs[k];
				for (int i = k ? 1 : 0; i <= pieces; i++) {
					double t = (double)i / pieces, x = lerp(leg->a.x, leg->b.x, t), y = lerp(leg->a.y, leg->b.y, t);
					double off = off_at(one, &field, longest, place, side, swing, t, leg->length, x, y);
					Vec from = ends[leg->leg], to = ends[leg->leg + 1];
					trail.spots[trail.n++] = (Vec){x + leg->across.x * off + lerp(from.x, to.x, t),
						y + leg->across.y * off + lerp(from.y, to.y, t)};
				}
			}
			trails->v[trails->n++] = trail;
		}
	}
}

/* --- How much passes near every place --- */

typedef struct {
	const Maker *m;
	double *values, step, hottest;
	int columns, rows;
} Field;
enum { FIELD_PAD = 12 };

/* Every value shared out over those within `reach` of it, along lines of the grid. */
static double *spread_along(Arena *arena, const double *from, int size, double reach, int lines, int count, int next,
	int line) {
	int whole = (int)floor(reach);
	double part = reach - whole, share = 1 / (whole * 2 + 1 + part * 2), *to = arena_alloc(arena, (size_t)size * sizeof(double));
	for (int l = 0; l < lines; l++) {
		const double *start = &from[l * line];
#define AT(i) ((i) < 0 || (i) >= count ? 0 : start[(i) * next])
		double sum = 0;
		for (int i = -whole; i <= whole; i++) sum += AT(i);
		for (int i = 0; i < count; i++) {
			to[l * line + i * next] = (sum + part * (AT(i - whole - 1) + AT(i + whole + 1))) * share;
			sum += AT(i + whole + 1) - AT(i - whole);
		}
#undef AT
	}
	return to;
}

static double read_heat(const Field *f, Vec at) {
	double gx = at.x / f->step + FIELD_PAD - 0.5, gy = at.y / f->step + FIELD_PAD - 0.5;
	int c = (int)clamp(floor(gx), 0, f->columns - 2), r = (int)clamp(floor(gy), 0, f->rows - 2);
	double u = clamp(gx - c, 0, 1), v = clamp(gy - r, 0, 1);
	const double *here = &f->values[r * f->columns + c], *below = here + f->columns;
	return lerp(lerp(here[0], here[1], u), lerp(below[0], below[1], u), v);
}

/* How hot a place is, from 0 to 1. */
static double heat_at(const Field *f, Vec at) {
	const Heat *heat = &f->m->p->heat;
	return clamp(pow(fmax(read_heat(f, at), 0) / f->hottest, heat->contrast) * heat->exposure, 0, 1);
}

static int by_size(const void *a, const void *b) {
	double one = *(const double *)a, other = *(const double *)b;
	return (one > other) - (one < other);
}

/* The paths' lengths laid on a grid, spread out and levelled. */
static Field lay_heat(Maker *m, const Trails *trails) {
	Field f = {.m = m, .step = fmax(m->w, m->h) / 220};
	f.columns = (int)ceil(m->w / f.step) + FIELD_PAD * 2;
	f.rows = (int)ceil(m->h / f.step) + FIELD_PAD * 2;
	int size = f.columns * f.rows, count = 0;
	f.values = arena_alloc(m->arena, (size_t)size * sizeof(double));
	for (int k = 0; k < trails->n; k++) {
		const Trail *trail = &trails->v[k];
		count += (trail->n + 2) / 3;
		for (int i = 1; i < trail->n; i++) {
			Vec a = trail->spots[i - 1], b = trail->spots[i];
			double length = hypot(b.x - a.x, b.y - a.y), parts = fmax(ceil(length / f.step), 1);
			for (int part = 0; part < parts; part++) {
				double t = (part + 0.5) / parts, gx = lerp(a.x, b.x, t) / f.step + FIELD_PAD - 0.5;
				double gy = lerp(a.y, b.y, t) / f.step + FIELD_PAD - 0.5, c = floor(gx), r = floor(gy);
				if (!(c >= 0 && r >= 0 && c < f.columns - 1 && r < f.rows - 1)) continue;
				/* Shared among the four places round it, so it moves smoothly as the path does. */
				double u = gx - c, v = gy - r, much = length / parts / f.step;
				double *here = &f.values[(int)r * f.columns + (int)c], *below = here + f.columns;
				here[0] += much * (1 - u) * (1 - v);
				here[1] += much * u * (1 - v);
				below[0] += much * (1 - u) * v;
				below[1] += much * u * v;
			}
		}
	}
	double reach = m->p->heat.reach * fmin(m->w, m->h) / f.step;
	for (int pass = 0; pass < 3; pass++) {
		double *across = spread_along(m->arena, f.values, size, reach, f.rows, f.columns, 1, f.columns);
		f.values = spread_along(m->arena, across, size, reach, f.columns, f.rows, f.columns, 1);
	}
	/* The hottest is what nearly all of the paths' own places are cooler than. */
	double *along = arena_alloc(m->arena, ((size_t)count + 1) * sizeof(double));
	count = 0;
	for (int k = 0; k < trails->n; k++)
		for (int i = 0; i < trails->v[k].n; i += 3) along[count++] = read_heat(&f, trails->v[k].spots[i]);
	qsort(along, (size_t)count, sizeof *along, by_size);
	f.hottest = fmax(count ? along[(int)floor(count * 0.97)] : 0, 1e-9);
	return f;
}

/* --- What lies under the paths --- */

typedef struct {
	Rgba colors[MOST_COLORS + 1]; /* the coolest halfway to the backdrop, so paths come out of the dark */
	int count;
} Ramp;

static Rgba ramp_at(const Ramp *ramp, double share) { return color_ramp(ramp->colors, ramp->count, share); }

static void add_bands(Maker *m, const Field *f, int steps, const Rgba *colors) {
	double step = fmax(m->w, m->h) / 110;
	int columns = (int)ceil(m->w / step) + 2, rows = (int)ceil(m->h / step) + 2;
	double *values = arena_alloc(m->arena, (size_t)(columns + 1) * (rows + 1) * sizeof(double));
	for (int r = 0; r <= rows; r++)
		for (int c = 0; c <= columns; c++) {
			/* Nothing past the box, so every band is a closed area. */
			bool past = r == 0 || c == 0 || r == rows || c == columns;
			Vec at = {clamp((c - 1) * m->w / (columns - 2), 0, m->w), clamp((r - 1) * m->h / (rows - 2), 0, m->h)};
			values[r * (columns + 1) + c] = past ? -1 : heat_at(f, at);
		}
	for (int level = 1; level <= steps; level++) {
		int count, closed = 0;
		Contour *lines = box_contours(m->arena, values, columns, rows, m->w, m->h, (level - 0.7) / steps, &count);
		for (int i = 0; i < count; i++)
			if (lines[i].closed) lines[closed++] = lines[i];
		if (!closed) continue;
		Item *item = add_item(m, I_FILL, colors[level]);
		for (int i = 0; i < closed; i++) {
			/* Inside an odd number of rings it's cooler again: a hollow, which runs the other way. */
			int around = 0;
			for (int k = 0; k < closed; k++) around += k != i && contour_holds(&lines[k], lines[i].spots[0]);
			Poly ring = {lines[i].spots, lines[i].n};
			bool runs_back = poly_signed_area(ring) < 0;
			for (int a = 0, b = ring.n - 1; (around % 2 == 1) != runs_back && a < b; a++, b--) {
				Vec kept = ring.p[a];
				ring.p[a] = ring.p[b];
				ring.p[b] = kept;
			}
			polys_add(m->arena, &item->shape, ring.p, ring.n);
		}
	}
}

static void add_cell(Maker *m, const Field *f, Polys *by_step, int steps, const Vec *outline, int count, Vec at) {
	int step = (int)fmin(ceil(heat_at(f, at) * steps - 0.3), steps);
	if (step > 0) polys_add(m->arena, &by_step[step], outline, count);
}

static void add_cells(Maker *m, const Field *f, const HeatGround *ground, int steps, const Rgba *colors) {
	Polys by_step[32] = {{0}};
	double across = fmax(fmax(ground->cell_size, sqrt(m->w * m->h / 3000)), 4), room = across * (1 - ground->cell_gap);
	if (ground->style == GROUND_SQUARES) {
		int columns = (int)fmax(js_round(m->w / across), 1), rows = (int)fmax(js_round(m->h / across), 1);
		double w = m->w / columns, h = m->h / rows, gx = w * (1 - room / across) / 2, gy = h * (1 - room / across) / 2;
		for (int row = 0; row < rows; row++)
			for (int column = 0; column < columns; column++) {
				double x = column * w, y = row * h;
				const Vec outline[4] = {{x + gx, y + gy}, {x + w - gx, y + gy}, {x + w - gx, y + h - gy}, {x + gx, y + h - gy}};
				add_cell(m, f, by_step, steps, outline, 4, (Vec){x + w / 2, y + h / 2});
			}
	} else {
		double radius = across / sqrt(3);
		for (int row = 0; row * radius * 1.5 - radius < m->h; row++)
			for (int column = 0; column * across - across / 2 < m->w; column++) {
				Vec at = {column * across + (row % 2 ? across / 2 : 0), row * radius * 1.5}, outline[6];
				outline_round(outline, at, radius * room / across, 6, M_PI / 6);
				Poly kept = poly_in_box(m->arena, (Poly){outline, 6}, m->w, m->h);
				if (kept.n >= 3)
					add_cell(m, f, by_step, steps, kept.p, kept.n, (Vec){clamp(at.x, 0, m->w), clamp(at.y, 0, m->h)});
			}
	}
	for (int step = 1; step <= steps; step++)
		if (by_step[step].n) add_item(m, I_FILL, colors[step])->shape = by_step[step];
}

static void add_ground(Maker *m, const Field *f, const HeatGround *ground, const Ramp *ramp) {
	if (ground->style == GROUND_NONE || ground->strength == 0) return;
	int steps = (int)clamp(js_round(ground->steps), 1, 24);
	Rgba colors[25];
	for (int step = 1; step <= steps; step++)
		colors[step] = color_mix(m->p->colors[0], ramp_at(ramp, (step - 0.5) / steps),
			ground->strength * fmin(pow((double)step / steps, 0.95) * 1.25, 1));
	if (ground->style == GROUND_BANDS) add_bands(m, f, steps, colors);
	else add_cells(m, f, ground, steps, colors);
}

/* --- The specks --- */

static bool in_box(const Maker *m, Vec at) { return at.x >= 0 && at.x <= m->w && at.y >= 0 && at.y <= m->h; }

static void add_specks(Maker *m, const Field *f, const HeatSpecks *lot, const Trails *trails, const Ramp *ramp) {
	const Pattern *p = m->p;
	int place = own_place(lot->id), count = (int)js_round(lot->count), places = 0, kept[SPECK_STEPS] = {0};
	for (int i = 0; i < trails->n; i++) places += trails->v[i].n;
	if (!places || !count) return;
	Vec *spots = arena_alloc(m->arena, (size_t)places * sizeof(Vec));
	places = 0;
	for (int i = 0; i < trails->n; i++) {
		memcpy(&spots[places], trails->v[i].spots, (size_t)trails->v[i].n * sizeof(Vec));
		places += trails->v[i].n;
	}
	Speck *by_step[SPECK_STEPS];
	for (int i = 0; i < SPECK_STEPS; i++) by_step[i] = arena_alloc(m->arena, (size_t)count * sizeof(Speck));
	double spread = lot->spread * fmin(m->w, m->h) * 0.45;
	bool streak = p->mark == M_STRIP;
	for (int speck = 0; speck < count; speck++) {
		Rng rng = rng_make((double)p->seed * 9973 + place * 7349.0 + speck * 17 + 3);
		Vec from = spots[(int)floor(rng_next(&rng) * places)];
		/* Most lie close by, a few far off. */
		double turn = rng_next(&rng) * TAU, far = pow(rng_next(&rng), 2.2) * spread;
		Vec at = {from.x + cos(turn) * far, from.y + sin(turn) * far};
		double varies = 1 + near(&rng) * lot->variation, pace = 1 + floor(rng_next(&rng) * 3);
		double flicker = 0.5 + 0.5 * cos(TAU * (p->finish.flow_shift * pace + rng_next(&rng)));
		if (!in_box(m, at)) continue;
		double share = clamp(heat_at(f, at) * 0.9 + near(&rng) * 0.12, 0, 1);
		double shown = lot->size * varies * (1 - lot->twinkle * flicker) * (0.7 + share * 0.6);
		/* A streak is as much thinner as it's longer, so it weighs what a dot does. */
		double width = js_round(shown * (streak ? 0.5 : 1) * 4) / 4;
		if (width <= 0) continue;
		int step = (int)js_round(share * (SPECK_STEPS - 1));
		/* It lies along the way out from its path; a dot is a line too short to see. */
		double length = streak ? shown * 2.5 : 0.01;
		by_step[step][kept[step]++] = (Speck){at, {at.x + cos(turn) * length, at.y + sin(turn) * length}, width};
	}
	for (int step = 0; step < SPECK_STEPS; step++) {
		if (!kept[step]) continue;
		Item *item = add_item(m, I_SPECKS, ramp_at(ramp, step / (SPECK_STEPS - 1.0)));
		item->cap = p->mark == M_SQUARE ? CAP_SQUARE : CAP_ROUND;
		item->specks = by_step[step];
		item->spot_count = kept[step];
	}
}

/* --- The paths, drawn --- */

/* The part of a line inside the box, in place. False if none is. */
static bool within_sides(const Maker *m, Vec *a, Vec *b) {
	double dx = b->x - a->x, dy = b->y - a->y, from = 0, to = 1;
	const double by[4] = {-dx, dx, -dy, dy}, room[4] = {a->x, m->w - a->x, a->y, m->h - a->y};
	for (int i = 0; i < 4; i++) {
		if (by[i] == 0 ? room[i] < 0 : by[i] < 0 && room[i] / by[i] > to) return false;
		if (by[i] < 0) from = fmax(from, room[i] / by[i]);
		else if (by[i] > 0) to = fmin(to, room[i] / by[i]);
	}
	if (!(from < to)) return false;
	Vec start = *a;
	*a = (Vec){start.x + dx * from, start.y + dy * from};
	*b = (Vec){start.x + dx * to, start.y + dy * to};
	return true;
}

/* Chains of a step of heat, each grown at its end while the path goes on in the same step. */
typedef struct {
	Maker *m;
	struct Growing {
		Chain *v;
		int n, room;
	} by_step[PATH_STEPS];
	Path now;
	int step; /* of the chain being made */
} Drawn;

static void finish_chain(Drawn *d) {
	if (d->now.n > 1) {
		struct Growing *g = &d->by_step[d->step];
		if (g->n == g->room) {
			int room = g->room ? g->room * 2 : 64;
			Chain *grown = arena_alloc(d->m->arena, (size_t)room * sizeof(Chain));
			if (g->n) memcpy(grown, g->v, (size_t)g->n * sizeof(Chain));
			g->v = grown;
			g->room = room;
		}
		Vec *spots = arena_alloc(d->m->arena, (size_t)d->now.n * sizeof(Vec));
		memcpy(spots, d->now.p, (size_t)d->now.n * sizeof(Vec));
		g->v[g->n++] = (Chain){spots, d->now.n, false};
	}
	d->now.n = 0;
}

static void draw_side(Drawn *d, Vec from, Vec to, int step, bool goes_on) {
	if (!goes_on || step != d->step) finish_chain(d);
	d->step = step;
	if (!d->now.n) path_add(d->m, &d->now, from);
	path_add(d->m, &d->now, to);
}

/* How hot a trail is at each of its places, with its pulses. */
static double *heats_of(Maker *m, const Field *f, const Trail *trail) {
	double *heats = arena_alloc(m->arena, (size_t)trail->n * sizeof(double));
	for (int i = 0; i < trail->n; i++) {
		double base = heat_at(f, trail->spots[i]), share = (double)i / (trail->n > 1 ? trail->n - 1 : 1);
		heats[i] = base;
		if (trail->pulse == 0) continue;
		double along = (trail->pulse_speed < 0 ? 1 - share : share) * js_round(trail->pulse_count);
		/* A comet: brightest at its head, its tail trailing off behind. */
		double behind = wrap(trail->phase - along + m->p->finish.flow_shift * fabs(trail->pulse_speed));
		double beat = exp(-behind * 7) * fmin((1 - behind) * 12, 1);
		heats[i] = clamp(base * (1 - trail->pulse * 0.75) + beat * trail->pulse, 0, 1);
	}
	return heats;
}

/* All the paths together are miles long: dashes too fine to count are drawn further apart. */
static void dashes_of(const Pattern *p, const Trails *trails, double scale, double *dash, double *gap) {
	const Finish *f = &p->finish;
	*dash = p->line == L_SOLID ? 0 : p->line == L_DASHED ? scale * 5 * f->dash_scale : 0.01;
	*gap = p->line == L_SOLID ? 0 : scale * (p->line == L_DASHED ? 4 : 3) * f->gap_scale;
	double length = 0;
	for (int k = 0; k < trails->n; k++)
		for (int i = 1; i < trails->v[k].n; i++)
			length += hypot(trails->v[k].spots[i].x - trails->v[k].spots[i - 1].x,
				trails->v[k].spots[i].y - trails->v[k].spots[i - 1].y);
	double wider = fmax(length / fmax(*dash + *gap, 0.01) / MOST_DASHES, 1);
	if (p->line == L_DASHED) *dash *= wider;
	*gap *= wider;
}

static void draw_trail(Drawn *d, const Field *f, const Trail *trail, double dash, double gap) {
	const Maker *m = d->m;
	double *heats = heats_of(d->m, f, trail), whole = dash + gap;
	double travelled = wrap(trail->phase - m->p->finish.dash_offset) * whole;
	bool goes_on = false;
	for (int i = 1; i < trail->n; i++) {
		Vec a = trail->spots[i - 1], b = trail->spots[i];
		int step = (int)js_round((heats[i - 1] + heats[i]) / 2 * (PATH_STEPS - 1));
		if (dash == 0) {
			if (!within_sides(m, &a, &b)) {
				goes_on = false;
				continue;
			}
			draw_side(d, a, b, step, goes_on);
			goes_on = in_box(m, trail->spots[i]);
			continue;
		}
		/* Dashes are laid along the whole path, so they run on where its colour changes. */
		double length = hypot(b.x - a.x, b.y - a.y), by = length != 0 ? length : 1;
		for (double start = -travelled; start < length; start += whole) {
			double from = fmax(start, 0), to = fmin(start + dash, length);
			Vec c = {lerp(a.x, b.x, from / by), lerp(a.y, b.y, from / by)}, e = {lerp(a.x, b.x, to / by), lerp(a.y, b.y, to / by)};
			if (to > from && within_sides(m, &c, &e)) draw_side(d, c, e, step, false);
		}
		travelled = fmod(travelled + length, whole);
	}
	finish_chain(d);
}

void add_heatmap(Maker *m) {
	const Pattern *p = m->p;
	const Heat *heat = &p->heat;
	double wanted = 0;
	for (int i = 0; i < heat->connection_count; i++) wanted += heat->connections[i].path_count;
	double kept = fmin(1, MOST_CONNECTED / fmax(wanted, 1));
	int most = (int)js_round(heat->path_count);
	for (int i = 0; i < heat->connection_count; i++)
		most += (int)fmax(js_round(heat->connections[i].path_count * kept), 1);
	Trails trails = {arena_alloc(m->arena, ((size_t)most + 1) * sizeof(Trail)), 0};
	add_paths(m, &trails);
	if (heat->connection_count) add_connections(m, &trails, kept, wanted);
	Field field = lay_heat(m, &trails);
	Ramp ramp = {.count = mark_count(p) + 1};
	ramp.colors[0] = color_mix(p->colors[0], mark_colors(p)[0], 0.45);
	for (int i = 0; i < mark_count(p); i++) ramp.colors[i + 1] = mark_colors(p)[i];
	add_backdrop(m);
	for (int i = 0; i < heat->ground_count; i++) add_ground(m, &field, &heat->grounds[i], &ramp);
	for (int i = 0; i < heat->specks_count; i++) add_specks(m, &field, &heat->specks[i], &trails, &ramp);
	double scale = fmax(p->line_width, 0.1), dash, gap;
	dashes_of(p, &trails, scale, &dash, &gap);
	Drawn drawn = {.m = m};
	for (int i = 0; i < trails.n; i++) draw_trail(&drawn, &field, &trails.v[i], dash, gap);
	Layer *layer = add_layer(m);
	layer->opacity = p->finish.line_opacity;
	layer->glow_radius = heat->glow_strength > 0 ? heat->glow_reach : 0;
	layer->glow_strength = heat->glow_strength;
	/* The coolest first, so the hottest is drawn over the rest. */
	for (int step = 0; step < PATH_STEPS; step++) {
		if (!drawn.by_step[step].n) continue;
		double share = step / (PATH_STEPS - 1.0);
		Item *item = add_item(m, I_LINE, own_line(p, ramp_at(&ramp, share)));
		item->width = scale * (1 + heat->swell * pow(share, 1.5));
		item->cap = p->line == L_DOTTED || p->finish.ends == E_AUTO || p->finish.ends == E_ROUND ? CAP_ROUND :
			p->finish.ends == E_FLAT ? CAP_BUTT : CAP_SQUARE;
		item->chains = drawn.by_step[step].v;
		item->chain_count = drawn.by_step[step].n;
	}
}
