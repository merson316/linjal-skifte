#include <string.h>

#include "coral_parts.h"

/* How Coral grows: closed lines of points that keep away from each other, stay beside their neighbours, and get new points between
 * them. A line that gets longer than there's room for has to fold. All of it is sums, products and square roots, in Linjal's order:
 * what's a hair off after one step is somewhere else after three hundred. */

static const double PUSH = 0.075, GROWTH = 0.026; /* how hard points push, and how likely one is to get another after it */
enum { SETTLING = 50 };                           /* steps after the last point has come */
/* Pairs of points asked about in all. A link can lay so many on top of each other that they'd take minutes: they grow no further, then. */
static const double MOST_PAIRS = 6e8;

static double between(double x, double low, double high) { return fmin(fmax(x, low), high); }

Vec coral_turn(double share) {
	const double angle = share * 2 * 3.141592653589793;
	return (Vec){js_round(cos(angle) * 1e9) / 1e9, js_round(sin(angle) * 1e9) / 1e9};
}

/* What a step works with: in the order the points are in on the page, by the square of a grid each is in. */
typedef struct {
	int *from, *next, *cell_of, *place_of;
	double *sx, *sy, *px, *py, *crowds, *nx, *ny, *bends;
	uint8_t *splits;
	double pairs;
} Work;

/* How likely new points are at a place, next to anywhere else: by where it is, how far it sticks out of its line, and how far out
 * in its coral it is, from 0 to 1. */
static double growth_at(const CoralBed *b, Vec at, double bend, double out) {
	double weight = 1;
	switch (b->grows) {
	case GROWS_AT_TIPS: weight = between(0.2 + bend * 5, 0.05, 3); break;
	case GROWS_OUTSIDE: weight = between(out * out * 3 - 0.6, 0.02, 3); break;
	case GROWS_IN_PATCHES: weight = noise_at(&b->patches, at.x, at.y) > 0.52 ? 2.4 : 0.03; break;
	case GROWS_ALONG:
		weight = between((b->is_floor ? fmax(noise_at(&b->soil, at.x, 0) * 2.6 - 0.7, 0.08) : 1) *
			(0.5 + (((at.x - b->heart.x) * b->up.x + (at.y - b->heart.y) * b->up.y) / b->unit + 0.5) * 2.2), 0.03, 4);
		break;
	default: break;
	}
	return 1 + (weight - 1) * b->own->growth_bias;
}

/* Each pair of points once: what one feels, the other feels the other way. */
static void feel(const CoralBed *b, Work *w, int i, int low, int high) {
	const double apart = b->apart, reach = apart * apart, x = w->sx[i], y = w->sy[i];
	const double boxiness = b->own->boxiness * 0.9, twist = b->own->twist * 0.8;
	double fx = 0, fy = 0;
	for (int j = low; j < high; j++) {
		const double dx = x - w->sx[j], dy = y - w->sy[j], square = dx * dx + dy * dy;
		if (square >= reach) continue;
		const double root = sqrt(square), far = root != 0 ? root : 0.01, force = (1 / far - 1 / apart) * PUSH * apart;
		w->crowds[i] += 1 - far / apart, w->crowds[j] += 1 - far / apart;
		double gx = dx * force, gy = dy * force;
		if (boxiness != 0 || twist != 0) {
			/* Straight along the side it's most along already, then turned a little. */
			const bool is_across = dx * dx > dy * dy;
			gx += ((is_across ? (dx > 0 ? far : -far) : 0) * force - gx) * boxiness;
			gy += ((is_across ? 0 : dy > 0 ? far : -far) * force - gy) * boxiness;
			const double turned = gx - gy * twist;
			gy += gx * twist, gx = turned;
		}
		fx += gx, fy += gy;
		w->px[j] -= gx, w->py[j] -= gy;
	}
	w->px[i] += fx, w->py[i] += fy;
}

static bool feel_all(const CoralBed *b, Work *w, const CoralStage *at, int count) {
	const double apart = b->apart;
	const int columns = (int)fmax(floor((b->past.x - b->least.x) / apart) + 1, 1), rows = (int)fmax(floor((b->past.y - b->least.y) / apart) + 1, 1);
	const int cells = columns * rows;
	int *from = w->from;
	memset(from, 0, (size_t)(cells + 1) * sizeof *from);
	for (int i = 0; i < count; i++) {
		const int c = (int)between(floor((at->xs[i] - b->least.x) / apart), 0, columns - 1), r = (int)between(floor((at->ys[i] - b->least.y) / apart), 0, rows - 1);
		w->cell_of[i] = r * columns + c;
		from[w->cell_of[i] + 1]++;
	}
	for (int i = 0; i < cells; i++) from[i + 1] += from[i];
	memcpy(w->next, from, (size_t)cells * sizeof *from);
	for (int i = 0; i < count; i++) {
		const int place = w->next[w->cell_of[i]]++;
		w->place_of[i] = place;
		w->sx[place] = at->xs[i], w->sy[place] = at->ys[i];
	}
	const size_t bytes = (size_t)count * sizeof(double);
	memset(w->px, 0, bytes), memset(w->py, 0, bytes), memset(w->crowds, 0, bytes);
	for (int pass = 0; pass < 2; pass++) {
		for (int cell = 0; cell < cells; cell++) {
			const int c = cell % columns, under = cell + columns, right = from[cell + (c < columns - 1 ? 2 : 1)];
			const bool is_last = under >= cells;
			const int low = is_last ? 0 : from[under - (c > 0)], high = is_last ? 0 : from[under + (c < columns - 1 ? 2 : 1)];
			if (!pass) {
				w->pairs += (double)(from[cell + 1] - from[cell]) * (right - from[cell] + high - low);
				continue;
			}
			for (int i = from[cell]; i < from[cell + 1]; i++) feel(b, w, i, i + 1, right), feel(b, w, i, low, high);
		}
		if (w->pairs > MOST_PAIRS) return false;
	}
	return true;
}

/* One step on, or a share of one: then nothing new comes. */
static bool step_on(const CoralBed *b, Work *w, const CoralStage *at, int step, double share, CoralStage *to) {
	const Coral *own = b->own;
	const double apart = b->apart, soft = apart * 0.6, give = 0.3, straightens = 0.28 + own->stiffness * 0.34;
	const int loops = b->loop_count, count = at->starts[loops];
	double *nx = w->nx, *ny = w->ny;
	if (!feel_all(b, w, at, count)) return false;
	bool is_same = b->symmetry > 1;
	for (int loop = 0; loop < loops; loop++) {
		const int first = at->starts[loop], past = at->starts[loop + 1];
		is_same &= past % b->symmetry == 0;
		for (int i = first; i < past; i++) {
			const double x = at->xs[i], y = at->ys[i];
			double fx = w->px[w->place_of[i]], fy = w->py[w->place_of[i]];
			const int before = i == first ? past - 1 : i - 1, after = i == past - 1 ? first : i + 1;
			const double ax = at->xs[before], ay = at->ys[before], bx = at->xs[after], by = at->ys[after];
			fx += ((ax + bx) / 2 - x) * straightens, fy += ((ay + by) / 2 - y) * straightens;
			/* How far it sticks out of the line, next to how far its neighbours are from each other. */
			const double lx = bx - ax, ly = by - ay, long2 = lx * lx + ly * ly;
			w->bends[i] = ((x - ax) * ly - (y - ay) * lx) / (long2 != 0 ? long2 : 1);
			for (int s = 0; s < b->stone_count; s++) {
				const double dx = x - b->stones[s].at.x, dy = y - b->stones[s].at.y, root = sqrt(dx * dx + dy * dy), far = root != 0 ? root : 0.01;
				const double deep = b->stones[s].radius + apart * 0.4 - far;
				if (deep > 0) fx += dx / far * fmin(deep, apart * 0.5), fy += dy / far * fmin(deep, apart * 0.5);
			}
			/* An edge gives a little, or a line pressed flat against it would be laid double. */
			fx += fmax(b->least.x + soft - x, 0) * give - fmax(x + soft - b->past.x, 0) * give;
			fy += fmax(b->least.y + soft - y, 0) * give - fmax(y + soft - b->past.y, 0) * give;
			if (own->current > 0) {
				fx += (noise_at(&b->flows[0], x, y) - 0.5) * own->current * 0.22 * apart;
				fy += (noise_at(&b->flows[1], x, y) - 0.5) * own->current * 0.22 * apart;
			}
			/* However hard it's pushed, a point never jumps over the line beside it. */
			const double push = sqrt(fx * fx + fy * fy), kept = push > apart * 0.22 ? apart * 0.22 / push : 1;
			nx[i] = between(x + fx * kept * share, b->least.x, b->past.x), ny[i] = between(y + fy * kept * share, b->least.y, b->past.y);
		}
	}
	/* The first part of the way round is every part of it. */
	for (int loop = 0; is_same && loop < loops; loop++) {
		const int first = at->starts[loop], each = (at->starts[loop + 1] - first) / b->symmetry;
		for (int part = 1; part < b->symmetry; part++) {
			const Vec turn = coral_turn((double)part / b->symmetry);
			for (int k = 0; k < each; k++) {
				const double dx = nx[first + k] - b->middle.x, dy = ny[first + k] - b->middle.y;
				nx[first + part * each + k] = b->middle.x + dx * turn.x - dy * turn.y;
				ny[first + part * each + k] = b->middle.y + dx * turn.y + dy * turn.x;
			}
		}
	}
	if (share < 1) {
		memcpy(to->xs, nx, (size_t)count * sizeof(double)), memcpy(to->ys, ny, (size_t)count * sizeof(double));
		memcpy(to->starts, at->starts, (size_t)(loops + 1) * sizeof(int));
		return true;
	}
	/* New points, halfway between two that have come too far apart, or just because. How crowded a place can be and still get one: lines
	 * pressed closer than they can push apart would end up lying over each other. */
	Rng rng = rng_make((double)b->seed * 7919 + step * 31.0 + 7);
	const double longest = apart * 0.5, full = 2.5 + (9.5 - 2.5) * own->crowding;
	const int room = b->most - count;
	int added = 0, n = 0;
	for (int loop = 0; loop < loops; loop++) {
		const int first = at->starts[loop], past = at->starts[loop + 1], each = is_same ? (past - first) / b->symmetry : past - first;
		const Vec from = b->middles[b->loops[loop].owner];
		double farthest = 1;
		for (int i = first; i < past; i++) farthest = fmax(farthest, (nx[i] - from.x) * (nx[i] - from.x) + (ny[i] - from.y) * (ny[i] - from.y));
		for (int k = 0; k < each; k++) {
			const int i = first + k, after = i == past - 1 ? first : i + 1;
			const double dx = nx[after] - nx[i], dy = ny[after] - ny[i], luck = rng_next(&rng), far = dx * dx + dy * dy;
			const bool comes = added < room && (far > longest * longest || (far > longest * longest * 0.09 && w->crowds[w->place_of[i]] < full && luck < GROWTH *
				growth_at(b, (Vec){nx[i], ny[i]}, w->bends[i], ((nx[i] - from.x) * (nx[i] - from.x) + (ny[i] - from.y) * (ny[i] - from.y)) / farthest)));
			w->splits[k] = comes;
			if (comes) added += is_same ? b->symmetry : 1;
		}
		to->starts[loop] = n;
		for (int i = first; i < past; i++) {
			to->xs[n] = nx[i], to->ys[n++] = ny[i];
			if (!w->splits[(i - first) % each]) continue;
			const int after = i == past - 1 ? first : i + 1;
			to->xs[n] = (nx[i] + nx[after]) / 2, to->ys[n++] = (ny[i] + ny[after]) / 2;
		}
	}
	to->starts[loops] = n;
	return true;
}

static CoralStage stage_make(Arena *arena, int room, int loops) {
	const size_t bytes = (size_t)room * sizeof(double);
	return (CoralStage){arena_alloc(arena, bytes), arena_alloc(arena, bytes), arena_alloc(arena, (size_t)(loops + 1) * sizeof(int))};
}

CoralStage *coral_ages(Arena *arena, const CoralBed *b, const double *ages, int count) {
	int all = 0;
	for (int i = 0; i < b->loop_count; i++) all += b->loops[i].n;
	const int room = (all > b->most ? all : b->most) + 32;
	const size_t bytes = (size_t)room * sizeof(double);
	const size_t cells = (size_t)((floor((b->past.x - b->least.x) / b->apart) + 2) * (floor((b->past.y - b->least.y) / b->apart) + 2)) + 1;
	Work w = {.from = arena_alloc(arena, cells * sizeof(int)), .next = arena_alloc(arena, cells * sizeof(int)), .cell_of = arena_alloc(arena, bytes),
		.place_of = arena_alloc(arena, bytes), .splits = arena_alloc(arena, (size_t)room)};
	double **const lists[] = {&w.sx, &w.sy, &w.px, &w.py, &w.crowds, &w.nx, &w.ny, &w.bends};
	for (int i = 0; i < 8; i++) *lists[i] = arena_alloc(arena, bytes);
	CoralStage now = stage_make(arena, room, b->loop_count), next = stage_make(arena, room, b->loop_count), *kept = arena_alloc(arena, (size_t)count * sizeof *kept);
	for (int i = 0, n = 0; i < b->loop_count; i++) {
		now.starts[i] = n;
		for (int k = 0; k < b->loops[i].n; k++, n++) now.xs[n] = js_round(b->loops[i].spots[k].x * 1000) / 1000, now.ys[n] = js_round(b->loops[i].spots[k].y * 1000) / 1000;
		now.starts[i + 1] = n;
	}
	/* How long it takes to have them all, at the pace new ones come. */
	const double steps = js_round(log2(fmax((double)b->most / fmax(all, 1), 1)) * 0.8 / GROWTH) + SETTLING;
	int step = 0;
	bool goes_on = true;
	for (int i = 0; i < count; i++) {
		const double wanted = between(ages[i], 0, 1) * steps;
		for (; goes_on && step < (int)wanted; step++) {
			goes_on = step_on(b, &w, &now, step, 1, &next);
			if (!goes_on) break;
			const CoralStage last = now;
			now = next, next = last;
		}
		kept[i] = stage_make(arena, room, b->loop_count);
		if (goes_on && wanted > step && step_on(b, &w, &now, step, wanted - step, &kept[i])) continue;
		memcpy(kept[i].xs, now.xs, bytes), memcpy(kept[i].ys, now.ys, bytes);
		memcpy(kept[i].starts, now.starts, (size_t)(b->loop_count + 1) * sizeof(int));
	}
	return kept;
}
