#include <stdio.h>
#include <string.h>

#include "blackhole_parts.h"

/* The light there is round black holes, bent on its way past them, as Linjal's blackHole/lensing.ts, trace.ts, diskLight.ts, sky.ts, scene.ts,
 * screen.ts and holes.ts. What Linjal keeps in single numbers is kept so here too. */

enum { ANGLES = 420, INSIDE = 90, OUTSIDE = 330, RAYS = INSIDE + OUTSIDE, ORDERS = 3, PLACES = 128, STARS_ACROSS = 36 };
/* Far enough round to see the disk, its underside, and the disk once more. */
#define FURTHEST_ANGLE (M_PI * 3.05)
#define ANGLE_STEP (FURTHEST_ANGLE / (ANGLES - 1))
/* Rays are followed closer together the nearer they are to the last one that gets away. */
#define NEAREST 0.004
#define FARTHEST 70
#define OUTSIDE_STEP (log(1 + FARTHEST / NEAREST) / (OUTSIDE - 1))

/* --- How light goes past --- */

static double pull(double bend, double u) { return 1.5 * bend * u * u - u; }

Lensing lensing_make(Arena *arena, double bend) {
	Lensing l = {.bend = bend, .edge = bend > 2 / 3.0 ? bend * 1.5 * sqrt(3) : 1 / sqrt(1 - bend)};
	/* The first is all but at the middle, however large the dark is. */
	l.inside_step = log(1 + (l.edge - 0.02) / NEAREST) / (INSIDE - 1);
	l.near = arena_alloc(arena, RAYS * ANGLES * sizeof *l.near), l.turns = arena_alloc(arena, RAYS * sizeof *l.turns);
	memset(l.near, 0, RAYS * ANGLES * sizeof *l.near);
	const double h = ANGLE_STEP;
	for (int ray = 0; ray < RAYS; ray++) {
		const double off = ray < INSIDE ? l.edge - (exp((INSIDE - 1 - ray) * l.inside_step) - 1) * NEAREST - 1e-5 : l.edge + (exp((ray - INSIDE) * OUTSIDE_STEP) - 1) * NEAREST + 1e-5;
		double u = 0, v = 1 / off;
		l.turns[ray] = FURTHEST_ANGLE - M_PI;
		for (int i = 1; i < ANGLES; i++) {
			const double k1 = pull(bend, u), k2 = pull(bend, u + h / 2 * v), k3 = pull(bend, u + h / 2 * v + h * h / 4 * k1), k4 = pull(bend, u + h * v + h * h / 2 * k2);
			const double before = u;
			u += h * v + h * h / 6 * (k1 + k2 + k3);
			v += h / 6 * (k1 + 2 * k2 + 2 * k3 + k4);
			if (u <= 0) l.turns[ray] = (i - 1 + before / (before - u)) * h - M_PI;
			if (u <= 0 || u >= 1) break;
			l.near[ray * ANGLES + i] = (float)u;
		}
	}
	return l;
}

/* Which rays one lies between, and how far on it is from the first to the second. */
static double ray_of(const Lensing *l, double off) {
	const double steps = log(1 + fabs(off - l->edge) / NEAREST);
	return off < l->edge ? between(INSIDE - 1 - steps / l->inside_step, 0, INSIDE - 1) : between(INSIDE + steps / OUTSIDE_STEP, INSIDE, RAYS - 1);
}

double far_past(const Lensing *l, double off, double angle) {
	const double ray = ray_of(l, off), j = angle / ANGLE_STEP;
	const int i = (int)ray, k = (int)floor(j);
	if (k < 0 || k >= ANGLES - 1) return 0;
	const int last = off < l->edge ? INSIDE - 1 : RAYS - 1, other = i + 1 < last ? i + 1 : last;
	const float *a = &l->near[i * ANGLES + k], *b = &l->near[other * ANGLES + k];
	if (a[0] <= 0 || a[1] <= 0 || b[0] <= 0 || b[1] <= 0) return 0;
	return 1 / part_way(part_way(a[0], a[1], j - k), part_way(b[0], b[1], j - k), ray - i);
}

double turn_past(const Lensing *l, double off) {
	if (off > FARTHEST) return 2 * l->bend / off;
	const double ray = ray_of(l, off);
	const int i = (int)ray;
	return part_way(l->turns[i], l->turns[i + 1 < RAYS ? i + 1 : RAYS - 1], ray - i);
}

double hole_unit(const HoleView *v, const DarkHole *hole) { return hole->size * v->short_side / 2 / v->lensing.edge; }
void disk_edges(const HoleView *v, const DarkHole *hole, double *from, double *to) {
	*from = fmax(hole->inner * v->lensing.edge, 1.02), *to = fmax(hole->outer * v->lensing.edge, *from * 1.02);
}

/* --- Disks and jets --- */

static double along_all(const double *values, int count, double share) {
	const double along = share * count;
	const int i = (int)along;
	return part_way(values[i % count], values[(i + 1) % count], smooth_share(along - i));
}

DiskLight disk_light(const HoleView *v, int index) {
	const BlackHole *own = &v->own;
	Rng rng = rng_make(v->m->p->seed * 577.0 + index * 7919 + 5);
	DiskLight d = {.own = own, .flow = v->m->p->finish.flow_shift, .rings = (int)own->ring_count + 1};
	const size_t rings = (size_t)d.rings;
	d.levels = arena_alloc(v->arena, rings * sizeof(float)), d.pushes = arena_alloc(v->arena, rings * sizeof(float)), d.streaks = arena_alloc(v->arena, rings * PLACES * sizeof(float));
	const int coarse = (int)js_round(part_way(34, 4, own->streak_length));
	for (int ring = 0; ring < d.rings; ring++) {
		double thrown[34 * 4];
		const double light = rng_next(&rng), start = rng_next(&rng);
		for (int i = 0; i < coarse * 4; i++) thrown[i] = rng_next(&rng);
		d.levels[ring] = (float)(1 - own->ring_contrast * pow(light, 1.3));
		/* The inner third goes round three times, the middle twice and the rest once. */
		d.pushes[ring] = (float)(start + d.flow * fmax(3 - floor(ring / (double)d.rings * 3), 1));
		for (int i = 0; i < PLACES; i++) {
			const double share = i / (double)PLACES;
			d.streaks[ring * PLACES + i] = (float)(along_all(thrown, coarse, share) * 0.65 + along_all(&thrown[coarse], coarse * 3, share) * 0.35 - 0.5);
		}
	}
	return d;
}

static double streak_at(const DiskLight *d, int ring, double round) {
	const double along = turned_round(round - d->pushes[ring], 1) * PLACES;
	const int i = (int)along;
	const float *of = &d->streaks[ring * PLACES];
	return part_way(of[i % PLACES], of[(i + 1) % PLACES], along - i);
}

double disk_at(const DiskLight *d, double share, double around) {
	const BlackHole *own = d->own;
	/* Rings are closer together further in, where there's more to see. */
	const double along = sqrt(share) * own->ring_count, round = around / TAU;
	const int ring = (int)fmin(floor(along), d->rings - 1), next = ring + 1 < d->rings ? ring + 1 : d->rings - 1;
	const double part = smooth_share(along - ring);
	double light = fmin(share / 0.05 + 0.12, 1) * pow(1 - share, 0.35 + own->disk_fade * 3) + (1 - own->disk_fade) * 0.12 * fmin((1 - share) * 8, 1);
	light *= part_way(d->levels[ring], d->levels[next], part);
	if (own->streaks > 0) light *= between(1 + part_way(streak_at(d, ring, round), streak_at(d, next, round), part) * own->streaks * 3.4, 0.06, 2.6);
	if (own->arm_count > 0 && own->arm_strength > 0) {
		const double turn = round * own->arm_count - share * own->arm_winding * 2 - d->flow;
		light *= part_way(1, pow(0.5 + 0.5 * cos(TAU * turn), 1.7) * 1.7, own->arm_strength);
	}
	if (own->wave_count > 0 && own->wave_strength > 0)
		light *= part_way(1, pow(0.5 + 0.5 * cos(TAU * (share * own->wave_count - d->flow)), 1.5) * 1.7, own->wave_strength);
	return fmax(light, 0);
}

/* How bright a jet is at a place beside the hole, `up` along its axis. */
static double jet_at(double flow, double length, double edge, double across, double up) {
	const double far = fabs(up);
	if (far > length * edge) return 0;
	const double wide = edge * (0.1 + 0.055 * pow(far / edge, 0.8)), knots = 0.62 + 0.38 * cos(TAU * (far / edge * 0.55 - flow));
	return exp(-(across / wide * (across / wide))) * pow(1 - far / (length * edge), 1.2) * knots * between(far / edge - 0.4, 0, 1);
}

/* --- The sky --- */

typedef struct {
	const BlackHole *own;
	double flow, seed, cos, sin, least; /* a star is never smaller than what's between two specks, or it'd be lost there */
	Noise cloud;
} Sky;

static double star_hash(int x, int y, uint32_t seed) {
	uint32_t value = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 974634777u;
	value = (value ^ value >> 13) * 1274126177u;
	value = (value ^ value >> 16) * 2246822519u;
	return (value ^ value >> 15) / 4294967296.0;
}

/* A line that's bright in its middle, `wide` of the way it's apart from the next. */
static double line_at(double along, double wide) { return between((wide - fabs(turned_round(along + 0.5, 1) - 0.5) * 2) * 9 + 0.5, 0, 1); }

static double stars_at(const Sky *s, double x, double y) {
	const double side = 0.032;
	/* They go by, and after so many places come the same ones again. */
	x -= s->flow * STARS_ACROSS * side;
	const int column = (int)floor(x / side), row = (int)floor(y / side);
	const uint32_t seed = (uint32_t)s->seed;
	double light = 0;
	for (int i = column - 1; i <= column + 1; i++)
		for (int j = row - 1; j <= row + 1; j++) {
			const int place = (i % STARS_ACROSS + STARS_ACROSS) % STARS_ACROSS;
			if (star_hash(place, j, seed + 1) > 0.34) continue;
			const double reach = fmax(s->least, 0.0004 + pow(star_hash(place, j, seed + 2), 9) * 0.005 / s->own->sky_scale);
			const double dx = x - (i + star_hash(place, j, seed + 3)) * side, dy = y - (j + star_hash(place, j, seed + 4)) * side;
			if (dx * dx + dy * dy >= reach * reach) continue;
			const double bright = star_hash(place, j, seed + 5);
			light = fmax(light, 0.18 + 0.82 * (bright * bright));
		}
	return light;
}

static double sky_at(const Sky *s, double px, double py) {
	const double large = s->own->sky_scale, x = (px * s->cos + py * s->sin) / large, y = (py * s->cos - px * s->sin) / large;
	switch ((enum HoleSky)s->own->sky) {
	case HOLE_STRIPES: return line_at(y * 11 - s->flow, 0.42) * 0.8;
	case HOLE_GRID: return fmax(line_at(x * 9 - s->flow, 0.13), line_at(y * 9, 0.13)) * 0.7;
	case HOLE_ROUNDS: return line_at(sqrt(x * x + y * y) * 10 - s->flow, 0.4) * 0.75;
	case HOLE_CHECKS: return turned_round(floor(x * 7 - s->flow * 2) + floor(y * 7), 2) == 0 ? 0.75 : 0;
	case HOLE_CLOUD: {
		const double push = noise_at(&s->cloud, x * 160 + 900, y * 160 + 300) - 0.5;
		return pow(fmax((noise_at(&s->cloud, x * 230 + push * 260 + 4000, y * 150 + push * 200 + 2000) - 0.44) * 2.1, 0), 1.4) * 1.4;
	}
	default: return stars_at(s, x, y);
	}
}

/* --- All of it --- */

/* Where rays land on the disk of one hole, one after another; and how far off its middle every place is, and which way. */
typedef struct {
	int count, *cells;
	uint8_t *orders;
	float *shares, *arounds, *shifts, *offs, *xs, *ys;
} Trace;

static Trace trace_hole(const HoleView *v, const DarkHole *hole, int columns, int rows) {
	const double unit = hole_unit(v, hole), tilt = hole->tilt * M_PI / 180, flat = cos(tilt), up = sin(tilt), turn = hole->turn * M_PI / 180;
	const double across_by = cos(turn), down_by = sin(turn);
	const int way = hole->is_reversed ? -1 : 1;
	const size_t all = (size_t)columns * (size_t)rows;
	Arena *arena = v->arena;
	Trace t = {.offs = arena_alloc(arena, all * sizeof(float)), .xs = arena_alloc(arena, all * sizeof(float)), .ys = arena_alloc(arena, all * sizeof(float))};
	double from, to;
	disk_edges(v, hole, &from, &to);
	/* Past the disk and what it's bent to, there's nothing of it to see. */
	size_t room = 0;
#define IS_NEAR(off) (hole->light > 0 && (off) <= to * 1.25 + 4)
	for (int pass = 0; pass < 2; pass++) {
		if (pass) {
			room = room * ORDERS + 1;
			t.cells = arena_alloc(arena, room * sizeof(int)), t.orders = arena_alloc(arena, room), t.shares = arena_alloc(arena, room * sizeof(float));
			t.arounds = arena_alloc(arena, room * sizeof(float)), t.shifts = arena_alloc(arena, room * sizeof(float));
		}
		for (int cell = 0; cell < columns * rows; cell++) {
			const double px = ((cell % columns + 0.5) / columns - hole->x) * v->m->w / unit, py = ((cell / columns + 0.5) / rows - hole->y) * v->m->h / unit;
			const double x = px * across_by + py * down_by, y = px * down_by - py * across_by, off = sqrt(x * x + y * y);
			if (!pass) {
				t.offs[cell] = (float)off, t.xs[cell] = (float)x, t.ys[cell] = (float)y, room += IS_NEAR(off);
				continue;
			}
			if (!IS_NEAR(off)) continue;
			const double across = x / (off ? off : 1), high = y / (off ? off : 1), first = turned_round(atan2(-flat, high * up), M_PI);
			for (int order = 0; order < ORDERS; order++) {
				const double angle = first + order * M_PI, far = far_past(&v->lensing, off, angle);
				if (far < from || far > to) continue;
				/* How fast it goes round there, as a share of light's own speed. */
				const double speed = sqrt(0.5 / fmax(far, 1.6)), towards = 1 + speed * way * up * across * fmin(off / far, 1.6), cp = cos(angle), sp = sin(angle);
				t.cells[t.count] = cell, t.orders[t.count] = (uint8_t)order, t.shares[t.count] = (float)((far - from) / (to - from));
				t.arounds[t.count] = (float)(atan2(cp * up - sp * high * flat, sp * across) * way);
				t.shifts[t.count++] = (float)-log(between(towards, 0.25, 4));
			}
		}
	}
	return t;
}

/* The sky behind them all, each place seen where the holes bend it from. */
static void light_sky(const HoleView *v, const DarkHole *holes, const Trace *traces, Sight *seen) {
	const Finish *f = &v->m->p->finish;
	const BlackHole *own = &v->own;
	const int columns = seen->columns, rows = seen->rows;
	const double width = v->m->w, height = v->m->h, beside = v->short_side, cell = width / columns, angle = own->sky_angle * M_PI / 180;
	Sky sky = {.own = own, .flow = f->flow_shift, .seed = v->m->p->seed, .cos = cos(angle), .sin = sin(angle), .least = cell / beside / own->sky_scale * 0.72};
	if (own->sky == HOLE_CLOUD) {
		sky.cloud = noise_make(v->arena, sky.seed + 31, 100, 0.8);
		noise_drift(&sky.cloud, f->flow_shift - js_round(f->flow_shift), 0.3);
	}
	/* It goes about a little as the view leans, and is back where it was at 1. */
	const double drift = (f->field_shift - js_round(f->field_shift)) * M_PI * 2, aside = sin(drift) * f->field_reach * 0.25, down = (cos(drift) - 1) * f->field_reach * 0.12;
	for (int i = 0; i < columns * rows; i++) {
		double x = (i % columns + 0.5) * cell / beside - width / beside / 2 + aside, y = ((i / columns + 0.5) / rows - 0.5) * (height / beside) + down;
		bool is_caught = false;
		for (int k = 0; k < own->hole_count && !is_caught; k++) {
			const double off = traces[k].offs[i];
			if ((is_caught = off < v->lensing.edge)) break;
			const double push = fmin(turn_past(&v->lensing, off), 6) * 11 / off;
			x -= ((i % columns + 0.5) / columns - holes[k].x) * (width / beside) * push;
			y -= ((i / columns + 0.5) / rows - holes[k].y) * (height / beside) * push;
		}
		seen->tones[i] = is_caught ? 0 : sky_at(&sky, x, y) * own->sky_strength;
		seen->tints[i] = 0.5f;
	}
}

static void light_hole(const HoleView *v, const DarkHole *hole, int index, const Trace *t, const uint8_t *darks, Sight *seen) {
	const BlackHole *own = &v->own;
	const DiskLight disk = disk_light(v, index);
	const int all = seen->columns * seen->rows;
	const double edge = v->lensing.edge, cell = v->m->w / seen->columns, unit = hole_unit(v, hole), upright = fabs(sin(hole->tilt * M_PI / 180));
	/* Never thinner than a speck, or it would come and go along its way. */
	const double thin = fmax(edge * 0.018, cell / unit * 0.62);
	float *passed = arena_alloc(v->arena, (size_t)all * sizeof *passed), *lit = arena_alloc(v->arena, (size_t)all * sizeof *lit);
	bool *in_front = arena_alloc(v->arena, (size_t)all);
	for (int i = 0; i < all; i++) passed[i] = 1, lit[i] = 0, in_front[i] = false;
	for (int i = 0; i < t->count; i++) {
		const int at = t->cells[i];
		if (darks[at] && darks[at] != index + 1) continue;
		const double shift = t->shifts[i], share = t->shares[i];
		const double here = disk_at(&disk, share, t->arounds[i]) * exp(shift * own->lopsided * 3.4) * hole->light, given = here * passed[at] * (t->orders[i] ? 0.8 : 1);
		const double tint = own->coloring == HOLE_BY_SIDE ? between(0.5 + shift * 1.15, 0, 1) : between(1 - share * 1.05, 0, 1), sum = lit[at] + given;
		if (sum > 0) seen->tints[at] = (float)part_way(seen->tints[at], tint, lit[at] > 0 ? given / sum : 1);
		lit[at] = (float)sum;
		passed[at] = (float)(passed[at] * exp(-(here * 1.6 + 0.35) * own->thickness));
		/* The near half of the disk lies before the dark, and before the ring round it. */
		in_front[at] |= !t->orders[i] && t->offs[at] < edge * 1.1;
	}
	for (int i = 0; i < all; i++) {
		if (darks[i] && darks[i] != index + 1) continue;
		const double off = t->offs[i];
		const bool is_caught = off < edge;
		double more = 0;
		if (own->ring_strength > 0) {
			const double by = (off - edge * 1.012) / thin;
			if (by < 3 && by > -3) more += exp(-by * by) * own->ring_strength * (in_front[i] ? 0.25 : 1);
		}
		if (own->haze > 0 && !is_caught) more += own->haze * fmax(pow(edge / off, 1.7) - 0.06, 0);
		if (hole->jet_strength > 0 && !is_caught)
			more += jet_at(disk.flow, hole->jet_length * 2, edge, t->xs[i], t->ys[i] / fmax(upright, 0.12)) * hole->jet_strength * 1.5;
		if (more > 0 && lit[i] == 0) seen->tints[i] = own->coloring == HOLE_BY_SIDE ? 0.75f : 0.95f;
		seen->tones[i] = (is_caught ? 0 : seen->tones[i] * passed[i]) + lit[i] + more * passed[i];
	}
}

/* What a bad signal does to a picture: rows out of step, rows that are lost, and a ghost beside it. Rows go together in stretches, as many
 * of them on a fine grid as on a coarse one. */
static Sight through_screen(const HoleView *v, Sight seen) {
	const BlackHole *own = &v->own;
	const bool has_ghost = own->ghost_strength > 0 && own->ghost_shift != 0;
	if (own->slip == 0 && own->lost_rows == 0 && !has_ghost) return seen;
	Rng rng = rng_make(v->m->p->seed * 727.0 + 13);
	const int columns = seen.columns, rows = seen.rows, ghost = (int)js_round(own->ghost_shift * columns);
	const size_t all = (size_t)columns * (size_t)rows;
	Sight made = {columns, rows, arena_alloc(v->arena, all * sizeof(double)), arena_alloc(v->arena, all * sizeof(float))};
	memset(made.tones, 0, all * sizeof(double)), memset(made.tints, 0, all * sizeof(float));
	double left = 0, dim = 1;
	int push = 0;
	for (int row = 0; row < rows; row++) {
		if (row >= left) {
			double thrown[5];
			for (int i = 0; i < 5; i++) thrown[i] = rng_next(&rng);
			left = row + fmax(rows * (0.004 + thrown[0] * thrown[0] * 0.07), 1);
			push = thrown[1] < 0.5 ? (int)js_round(pow(thrown[2] - 0.5, 3) * 4 * own->slip * columns * 0.5) : 0;
			dim = thrown[3] < own->lost_rows * 0.75 ? thrown[4] * 0.5 : 1;
		}
		for (int column = 0; column < columns; column++) {
			const int from = column - push, at = row * columns + column, start = row * columns + from, other = from - ghost;
			if (from < 0 || from >= columns) continue;
			const double echo = has_ghost && other >= 0 && other < columns ? seen.tones[start - ghost] : 0;
			made.tones[at] = between(fmax(seen.tones[start], echo * own->ghost_strength * 0.7) * dim, 0, 1);
			made.tints[at] = seen.tints[start];
		}
	}
	return made;
}

Sight seen_on(const HoleView *v, int columns, int rows) {
	const BlackHole *own = &v->own;
	const Finish *f = &v->m->p->finish;
	const size_t all = (size_t)columns * (size_t)rows;
	Sight seen = {columns, rows, arena_alloc(v->arena, all * sizeof(double)), arena_alloc(v->arena, all * sizeof(float))};
	uint8_t *darks = arena_alloc(v->arena, all); /* whose dark each place is in, counted from 1: only its own disk goes before it */
	memset(seen.tones, 0, all * sizeof(double)), memset(seen.tints, 0, all * sizeof(float)), memset(darks, 0, all);
	DarkHole holes[MOST_HOLES];
	Trace traces[MOST_HOLES];
	const double drift = f->field_shift - js_round(f->field_shift);
	for (int k = 0; k < own->hole_count; k++) {
		/* The view leans about, and is where it was at 0. */
		const double angle = M_PI * 2 * drift * (k % 2 ? -1 : 1);
		holes[k] = own->holes[k];
		if (drift != 0) holes[k].tilt += sin(angle) * f->field_reach * 60, holes[k].turn += (cos(angle) - 1) * f->field_reach * 24;
		traces[k] = trace_hole(v, &holes[k], columns, rows);
		for (size_t i = 0; i < all; i++)
			if (traces[k].offs[i] < v->lensing.edge) darks[i] = (uint8_t)(k + 1);
	}
	if (own->sky != HOLE_NO_SKY && own->sky_strength > 0) light_sky(v, holes, traces, &seen);
	for (int k = 0; k < own->hole_count; k++) light_hole(v, &holes[k], k, &traces[k], darks, &seen);
	Rng rng = rng_make(v->m->p->seed * 4391.0 + 11);
	for (size_t i = 0; i < all; i++) {
		const double tone = 1 - exp(-seen.tones[i] * own->brightness), strewn = own->noise > 0 ? (rng_next(&rng) - 0.5) * own->noise * fmin(tone * 5, 1) : 0;
		seen.tones[i] = between((tone - 0.5) * own->contrast + 0.5 * fmin(own->contrast, 1) + strewn, 0, 1);
	}
	return through_screen(v, seen);
}

/* --- What the style and the seed put in --- */

/* What goes for most: where it is, how it lies, how far its disk reaches, and which way it goes round. */
typedef struct {
	double y[2], size[2], tilt[2], turn, outer[2];
} Usual;
static void deal_usual(Rng *by, const Usual *of, DarkHole *out) {
	out->y = throw_between(by, of->y[0], of->y[1]);
	out->size = throw_between(by, of->size[0], of->size[1]);
	out->tilt = throw_between(by, of->tilt[0], of->tilt[1]);
	out->turn = throw_between(by, -of->turn, of->turn);
	out->outer = throw_between(by, of->outer[0], of->outer[1]);
}

/* In its middle, or now and then somewhere else. */
static double middle_or(Rng *by, double from, double to) {
	const double other = throw_between(by, from, to);
	return THROW_OF(by, 0.5, other);
}

static int swarm(Rng *by, DarkHole *out) {
	const int many = (int)throw_whole(by, 4, 7);
	int count = 0;
	for (int tries = 0; count < many && tries < 80; tries++) {
		DarkHole one = USUAL_HOLE;
		one.x = throw_between(by, 0.08, 0.92);
		one.y = throw_between(by, 0.1, 0.9);
		one.size = throw_between(by, 0.05, count ? 0.12 : 0.22);
		bool is_clear = true;
		for (int i = 0; i < count && is_clear; i++) is_clear = js_hypot((out[i].x - one.x) * 1.7, out[i].y - one.y) > (out[i].size + one.size) * 1.9 + 0.05;
		if (is_clear) out[count++] = one;
	}
	for (int i = 0; i < count; i++) {
		out[i].tilt = throw_between(by, 35, 86);
		out[i].turn = throw_between(by, -70, 70);
		out[i].outer = throw_between(by, 2.6, 4.6);
		out[i].is_reversed = throw_chance(by, 0.5);
	}
	return count;
}

int holes_deal(const Pattern *p, DarkHole *out) {
	Rng rng = rng_make(p->seed * 6247.0 + 17), *by = &rng;
	int count = 1;
	DarkHole *one = &out[0];
	for (int i = 0; i < 3; i++) out[i] = USUAL_HOLE;
	switch ((enum HoleScene)p->variant) {
	case HOLE_HALO: {
		one->x = middle_or(by, 0.25, 0.75);
		one->y = middle_or(by, 0.35, 0.7);
		one->size = throw_between(by, 0.16, 0.3);
		one->tilt = throw_between(by, 12, 48);
		one->turn = throw_between(by, -60, 60);
		one->inner = throw_between(by, 1.1, 1.5);
		one->outer = throw_between(by, 3.4, 6);
		break;
	}
	case HOLE_CLOSE_UP: {
		const double side = THROW_OF(by, -1, 1);
		one->x = 0.5 + side * throw_between(by, 0.12, 0.4);
		deal_usual(by, &(Usual){{0.25, 0.75}, {0.55, 1.05}, {66, 84}, 40, {4, 6}}, one);
		break;
	}
	case HOLE_PAIR: {
		const double turn = throw_between(by, -30, 30);
		const bool is_reversed = throw_chance(by, 0.5);
		for (int i = 0; i < 2; i++) {
			out[i].x = i ? throw_between(by, 0.28, 0.42) : throw_between(by, 0.62, 0.8);
			out[i].y = i ? throw_between(by, 0.52, 0.7) : throw_between(by, 0.2, 0.4);
			out[i].size = i ? throw_between(by, 0.2, 0.3) : throw_between(by, 0.07, 0.14);
			out[i].tilt = i ? throw_between(by, 68, 84) : throw_between(by, 60, 84);
			out[i].turn = i ? turn : turn + throw_between(by, -40, 40);
			out[i].outer = i ? throw_between(by, 3.6, 5) : throw_between(by, 3, 5);
			out[i].is_reversed = i ? is_reversed : !is_reversed;
		}
		count = 2;
		break;
	}
	case HOLE_SWARM: count = swarm(by, out); break;
	case HOLE_STORM:
		one->x = middle_or(by, 0.2, 0.8);
		deal_usual(by, &(Usual){{0.35, 0.65}, {0.12, 0.26}, {28, 68}, 50, {6, 10}}, one);
		break;
	case HOLE_JETS:
		one->x = middle_or(by, 0.35, 0.65);
		deal_usual(by, &(Usual){{0.45, 0.6}, {0.12, 0.2}, {64, 82}, 38, {3.6, 6}}, one);
		one->jet_strength = throw_between(by, 0.8, 1.6);
		one->jet_length = throw_between(by, 6, 16);
		break;
	case HOLE_TORN:
		one->x = throw_between(by, 0.35, 0.65);
		deal_usual(by, &(Usual){{0.4, 0.6}, {0.12, 0.2}, {40, 72}, 40, {7, 11}}, one);
		break;
	case HOLE_LENS: {
		/* Of each, all three are thrown and one is taken. */
		static const unsigned char WHERE[3][3][2] = {{{35, 65}, {12, 30}, {72, 90}}, {{38, 62}, {15, 85}, {15, 85}}, {{20, 36}, {6, 12}, {5, 10}}};
		count = (int)throw_whole(by, 1, 3);
		for (int i = 0; i < count; i++) {
			double found[3] = {0};
			for (int k = 0; k < 9; k++) {
				const double thrown = throw_between(by, WHERE[k / 3][k % 3][0] / 100.0, WHERE[k / 3][k % 3][1] / 100.0);
				if (k % 3 == i) found[k / 3] = thrown;
			}
			out[i].x = found[0], out[i].y = found[1], out[i].size = found[2], out[i].light = 0;
		}
		break;
	}
	case HOLE_RINGS:
		one->x = throw_between(by, 0.4, 0.6);
		one->y = throw_between(by, 0.42, 0.58);
		one->size = throw_between(by, 0.24, 0.42);
		one->tilt = throw_between(by, 62, 80);
		one->turn = throw_between(by, -34, 34);
		one->inner = throw_between(by, 1.2, 1.5);
		one->outer = throw_between(by, 2.2, 3.4);
		break;
	default: {
		const double other = throw_between(by, 0.3, 0.7);
		one->x = THROW_OF(by, 0.5, 0.5, other);
		deal_usual(by, &(Usual){{0.42, 0.56}, {0.22, 0.38}, {74, 84}, 24, {4.2, 7}}, one);
		one->is_reversed = throw_chance(by, 0.4);
	}
	}
	if (count == 1 && p->variant != HOLE_HORIZON && p->variant != HOLE_LENS && p->variant != HOLE_SWARM) one->is_reversed = throw_chance(by, 0.5);
	for (int i = 0; i < count; i++) snprintf(out[i].id, sizeof out[i].id, "h%d", i + 1);
	return count;
}
