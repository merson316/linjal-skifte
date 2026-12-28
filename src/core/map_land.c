#include <stdlib.h>
#include <string.h>

#include "map_parts.h"

/* The land under a map. It's pushed up where noise says, and rain cuts it down: every place sends its water to its lowest neighbour, and is worn
 * by as much as comes past. So valleys branch and lead somewhere, and rivers, roads, shading and contour lines all agree about them. As Linjal's
 * patternMapLand.ts has it. */

#define PAST 0.14 /* how far past the map's sides it goes on, so what happens at its end is never seen */
enum { MOST_COARSE = 6000, MOST_FINE = 46000, AGES = 14, MOST_PITS = 420 + MOST_MAP_PIECES };
#define DIAGONAL 1.4142135623730951

static double smoothly(double t) { return t * t * (3 - 2 * t); }
static double ramp(double value, double from, double to) { return smoothly(between((value - from) / (to - from), 0, 1)); }

typedef struct {
	const LandWants *wants;
	const Map *own;
	double seed, unit, throws[6], lifted;
	Noise large, small, side, wobbles[2], grain;
	struct {
		double x, y, radius, deep;
	} pits[MOST_PITS];
	int pit_count, steps;
	double high_worn, high_start, share;
	Net coarse;
	const double *worn;
} Making;

/* --- As it's pushed up --- */

static double shaped(const Making *l, double x, double y) {
	const double width = l->wants->width, height = l->wants->height, unit = l->unit;
	const double hills = (noise_at(&l->large, x, y) - 0.5) * 2, bumps = (noise_at(&l->small, x, y) - 0.5) * 2;
	switch (l->wants->land) {
	case GROUND_MOUNTAINS: { /* ridges where the noise crosses its middle */
		const double ridge = 1 - fmin(fabs(hills) * 2.4, 1);
		return 0.16 + ridge * ridge * 1.25 + bumps * 0.3;
	}
	case GROUND_ISLAND: {
		const double u = x / (width * 0.5), v = y / (height * 0.5), far = sqrt(u * u + v * v);
		return 0.92 - far * far * 1.35 + hills * 0.75 + bumps * 0.28;
	}
	case GROUND_ISLANDS: return hills * 1.7 + bumps * 0.45 - 0.12;
	case GROUND_COAST: {
		const Vec way = coral_turn(l->throws[0]);
		return 0.3 + ((x * way.x + y * way.y) / unit) * 1.7 + hills * 0.75 + bumps * 0.22;
	}
	case GROUND_CANYON: {
		const double across = fabs(noise_at(&l->side, x, y) - 0.5) * 9;
		return 0.95 - 0.86 * (1 - ramp(across, 0.12, 0.62)) + bumps * 0.14 + hills * 0.12;
	}
	case GROUND_VOLCANO: {
		const double dx = x - (l->throws[1] - 0.5) * unit * 0.3, dy = y - (l->throws[2] - 0.5) * unit * 0.2;
		const double far = sqrt(dx * dx + dy * dy) / (unit * 0.52);
		return 0.1 + 1.5 / (1 + far * far * 5) + bumps * 0.16 + hills * 0.1;
	}
	case GROUND_PLAINS: return 0.24 + hills * 0.16 + bumps * 0.12;
	case GROUND_CRATERS: return 0.5 + hills * 0.12 + bumps * 0.05;
	default: return 0.36 + hills * 0.95 + bumps * 0.34;
	}
}

static double uplift_at(const Making *l, double x, double y) {
	double up = shaped(l, x, y) + l->lifted;
	for (int i = 0; i < l->own->piece_count; i++) {
		const MapPiece *piece = &l->own->pieces[i];
		if (piece->kind != MAP_HILL && piece->kind != MAP_VOLCANO_PIECE) continue;
		const double dx = x - (piece->x - 0.5) * l->wants->width, dy = y - (piece->y - 0.5) * l->wants->height, reach = piece->size * l->unit / 2;
		const double far = (dx * dx + dy * dy) / (reach * reach), share = 1 - far / 4;
		if (far < 4) up += piece->height * 1.5 * share * share * share;
	}
	return up;
}

static int by_size(const void *a, const void *b) {
	const double x = *(const double *)a, y = *(const double *)b;
	return (x > y) - (x < y);
}

/* Never all sea, and never all land where it's of shores: raised or lowered until it's some of both. */
static double lifted_by(const Making *l) {
	enum { ASKED = 24 * 16 };
	const int land = l->wants->land;
	double asked[ASKED];
	if (land == GROUND_CRATERS) return 0;
	for (int i = 0; i < ASKED; i++) asked[i] = shaped(l, ((i % 24 + 0.5) / 24 - 0.5) * l->wants->width, ((i / 24 + 0.5) / 16 - 0.5) * l->wants->height);
	qsort(asked, ASKED, sizeof *asked, by_size);
	const bool has_shores = land == GROUND_ISLANDS || land == GROUND_ISLAND || land == GROUND_COAST;
	return fmax(0.06 - asked[(int)floor(0.6 * ASKED)], 0) + (has_shores ? fmin(-0.06 - asked[(int)floor(0.3 * ASKED)], 0) : 0);
}

static void add_pit(Making *l, double x, double y, double radius, double deep) {
	l->pits[l->pit_count].x = x, l->pits[l->pit_count].y = y;
	l->pits[l->pit_count].radius = radius, l->pits[l->pit_count++].deep = deep;
}

/* The pits of craters, large and small, each with the rim it threw up. */
static void dig_pits(Making *l) {
	const double width = l->wants->width, height = l->wants->height, unit = l->unit, wide = width * (1 + PAST), tall = height * (1 + PAST);
	for (int k = MAP_CRATER; k >= MAP_VOLCANO_PIECE; k--)
		for (int i = 0; i < l->own->piece_count; i++) {
			const MapPiece *piece = &l->own->pieces[i];
			if (piece->kind != k) continue;
			const double x = (piece->x - 0.5) * width, y = (piece->y - 0.5) * height;
			if (k == MAP_CRATER) add_pit(l, x, y, piece->size * unit / 2, fmax(fabs(piece->height), 0.05) * 0.55);
			else add_pit(l, x, y, piece->size * unit * 0.1, 0.3);
		}
	Rng rng = rng_make(l->seed * 71 + 3);
	if (l->wants->land == GROUND_VOLCANO) add_pit(l, (l->throws[1] - 0.5) * unit * 0.3, (l->throws[2] - 0.5) * unit * 0.2, unit * 0.075, 0.34);
	if (l->wants->land != GROUND_CRATERS) return;
	const int many = (int)between(js_round(wide * tall / 7600), 30, 420);
	for (int i = 0; i < many; i++) {
		const double x = rng_next(&rng), y = rng_next(&rng), large = rng_next(&rng);
		const double radius = i < 4 ? 190 - i * 38 + large * 40 : i < 22 ? 44 + large * 58 : 6 + large * large * large * 34;
		add_pit(l, (x - 0.5) * wide, (y - 0.5) * tall, radius, fmin(0.06 + radius * 0.0021, 0.34));
	}
}

/* --- Water --- */

/* Its way down: each place's lowest neighbour, in order from where it ends, by a filled land. */
typedef struct {
	double *filled, *far, *flows;
	int *to, *order, *heap, done, size;
	uint8_t *is_seen, *is_outlet;
} Drained;

static Drained drained_make(Arena *arena, int count) {
	const size_t many = (size_t)count;
	return (Drained){.filled = arena_alloc(arena, many * sizeof(double)), .far = arena_alloc(arena, many * sizeof(double)),
		.flows = arena_alloc(arena, many * sizeof(double)), .to = arena_alloc(arena, many * sizeof(int)), .order = arena_alloc(arena, many * sizeof(int)),
		.heap = arena_alloc(arena, many * sizeof(int)), .is_seen = arena_alloc(arena, many), .is_outlet = arena_alloc(arena, many)};
}

static void push(Drained *d, int one) {
	int at = d->size++;
	for (; at > 0; at = (at - 1) >> 1) {
		const int over = (at - 1) >> 1;
		if (d->filled[d->heap[over]] <= d->filled[one]) break;
		d->heap[at] = d->heap[over];
	}
	d->heap[at] = one;
}

static int pop(Drained *d) {
	const int top = d->heap[0], last = d->heap[--d->size];
	int at = 0;
	for (int next; (next = 2 * at + 1) < d->size; at = next) {
		if (next + 1 < d->size && d->filled[d->heap[next + 1]] < d->filled[d->heap[next]]) next++;
		if (d->filled[last] <= d->filled[d->heap[next]]) break;
		d->heap[at] = d->heap[next];
	}
	d->heap[at] = last;
	return top;
}

/* The next of the eight round a place that's on the net, from `*k` on: -1 for no more. */
static int beside(const Net *net, int i, int *k, bool *is_across) {
	while (*k < 9) {
		const int dx = *k % 3 - 1, dy = *k / 3 - 1, x = i % net->columns + dx, y = i / net->columns + dy;
		++*k;
		*is_across = dx && dy;
		if ((dx || dy) && x >= 0 && y >= 0 && x < net->columns && y < net->rows) return y * net->columns + x;
	}
	return -1;
}

static void drain(const Net *net, const double *heights, Drained *d) {
	const int count = net->columns * net->rows;
	memcpy(d->filled, heights, (size_t)count * sizeof *heights);
	memset(d->is_seen, 0, (size_t)count);
	d->size = d->done = 0;
	for (int i = 0; i < count; i++) {
		d->flows[i] = 1, d->to[i] = -1, d->far[i] = 0;
		if (d->is_outlet[i]) d->is_seen[i] = 1, d->to[i] = i, push(d, i);
	}
	bool is_across;
	while (d->size > 0) {
		const int i = pop(d);
		d->order[d->done++] = i;
		for (int k = 0, j; (j = beside(net, i, &k, &is_across)) >= 0;) {
			if (d->is_seen[j]) continue;
			d->is_seen[j] = 1;
			/* Over flat ground it finds a way that isn't straight. */
			const double lean = 1e-7 * (1 + (double)((int64_t)j * 7919 % 97) / 40);
			d->filled[j] = fmax(d->filled[j], d->filled[i] + lean);
			d->to[j] = i, d->far[j] = is_across ? DIAGONAL : 1;
			push(d, j);
		}
	}
	for (int n = 0; n < d->done; n++) {
		const int j = d->order[n];
		if (d->to[j] == j) continue;
		double steepest = 0;
		for (int k = 0, i; (i = beside(net, j, &k, &is_across)) >= 0;) {
			const double length = is_across ? DIAGONAL : 1, fall = (d->filled[j] - d->filled[i]) / length;
			if (fall > steepest) steepest = fall, d->to[j] = i, d->far[j] = length;
		}
	}
	for (int n = d->done - 1; n >= 0; n--) {
		const int j = d->order[n];
		if (d->to[j] != j) d->flows[d->to[j]] += d->flows[j];
	}
}

static void find_outlets(const Net *net, const double *heights, Drained *d) {
	for (int i = 0; i < net->columns * net->rows; i++) {
		const int x = i % net->columns, y = i / net->columns;
		d->is_outlet[i] = x == 0 || y == 0 || x == net->columns - 1 || y == net->rows - 1 || heights[i] <= 0;
	}
}

static Net net_of(double width, double height, double most, double least) {
	const double wide = width * (1 + PAST * 2), tall = height * (1 + PAST * 2);
	Net net = {.step = fmax(sqrt(wide * tall / most), least)};
	net.columns = (int)fmax(ceil(wide / net.step) + 1, 8), net.rows = (int)fmax(ceil(tall / net.step) + 1, 8);
	net.left = -(net.columns - 1) * net.step / 2, net.top = -(net.rows - 1) * net.step / 2;
	return net;
}

/* Wears a land down for a number of ages, by the water that comes past and by creep. */
static double *wear(Arena *arena, const Net *net, double *now, const double *uplift, double rain) {
	const int columns = net->columns, count = columns * net->rows;
	Drained d = drained_make(arena, count);
	double *next = arena_alloc(arena, (size_t)count * sizeof *next);
	find_outlets(net, uplift, &d);
	/* A finer net has more places sending water past, and shorter falls. */
	const double power = 0.35 * rain * sqrt(net->step / 14) * net->step / 14;
	for (int age = 0; age < AGES; age++) {
		drain(net, now, &d);
		memcpy(next, now, (size_t)count * sizeof *next);
		for (int k = 0; k < d.done; k++) {
			const int j = d.order[k];
			if (d.to[j] == j) continue;
			const double worn = power * sqrt(d.flows[j]) / d.far[j];
			next[j] = (d.filled[j] + uplift[j] * 0.06 + worn * next[d.to[j]]) / (1 + worn);
		}
		for (int i = 0; i < count; i++)
			now[i] = d.is_outlet[i] ? next[i] : next[i] + 0.13 * (next[i - 1] + next[i + 1] + next[i - columns] + next[i + columns] - 4 * next[i]);
	}
	return now;
}

/* A net's values at any place, on a smooth sheet through them. */
static void weights_of(double t, double out[4]) {
	const double u = 1 - t, t2 = t * t;
	out[0] = u * u * u / 6, out[1] = (3 * t2 * t - 6 * t2 + 4) / 6, out[2] = (-3 * t2 * t + 3 * t2 + 3 * t + 1) / 6, out[3] = t2 * t / 6;
}
static int held(int at, int count) { return at < 0 ? 0 : at < count ? at : count - 1; }
static double read_net(const Net *net, const double *values, double x, double y) {
	const double gx = between((x - net->left) / net->step, 0, net->columns - 1.001), gy = between((y - net->top) / net->step, 0, net->rows - 1.001);
	const int ix = (int)gx, iy = (int)gy;
	double wx[4], wy[4], sum = 0;
	weights_of(gx - ix, wx), weights_of(gy - iy, wy);
	for (int r = 0; r < 4; r++) {
		const double *row = &values[held(iy + r - 1, net->rows) * net->columns];
		for (int c = 0; c < 4; c++) sum += row[held(ix + c - 1, net->columns)] * wx[c] * wy[r];
	}
	return sum;
}

/* --- As it's drawn --- */

/* The land may be stirred round its middle; everything on it goes along. */
static Vec stirred(const Making *l, double x, double y) {
	if (l->own->mirror & MIRROR_SIDES) x = fabs(x);
	if (l->own->mirror & MIRROR_ENDS) y = fabs(y);
	if (l->own->swirl == 0) return (Vec){x, y};
	const double far = sqrt(x * x + y * y) / l->unit;
	const Vec way = coral_turn(l->own->swirl * fmax(0, 1 - far) * fmax(0, 1 - far) * 0.9);
	return (Vec){x * way.x - y * way.y, x * way.y + y * way.x};
}

static double rough(const Making *l, Vec at) {
	const Vec s = stirred(l, at.x, at.y);
	const double wx = s.x + (noise_at(&l->wobbles[0], s.x, s.y) - 0.5) * 38, wy = s.y + (noise_at(&l->wobbles[1], s.x, s.y) - 0.5) * 38;
	const double up = uplift_at(l, wx, wy), above = fmax(up, 0) * 0.5 / l->high_start;
	double value = part_way(above, read_net(&l->coarse, l->worn, wx, wy) / l->high_worn, l->share) * 0.94;
	value += (noise_at(&l->grain, s.x, s.y) - 0.5) * 0.05 * (0.3 + l->own->roughness) * fmin(value * 6, 1);
	/* The sea's bed goes on down from the shore. */
	if (up < 0.12) value += fmin(up - 0.12, 0) * 0.55 * ramp(-up, -0.12, 0.1) + fmin(up, 0) * 0.25;
	for (int i = 0; i < l->pit_count; i++) {
		const double dx = s.x - l->pits[i].x, dy = s.y - l->pits[i].y, radius = l->pits[i].radius, deep = l->pits[i].deep;
		const double far2 = (dx * dx + dy * dy) / (radius * radius);
		if (far2 >= 4.5) continue;
		const double far = sqrt(far2), out = 1 - (far - 1) / 1.13;
		if (far >= 1) {
			value += deep * 0.5 * out * out * out;
			continue;
		}
		value += deep * (-0.75 + far2 * far * 1.25);
		if (radius > 110 && far < 0.2) value += deep * 0.5 * (1 - far * 5);
	}
	if (l->steps > 0) {
		/* Shelves: flat, then a steep step up to the next. */
		const double on = value * (4 + l->steps), under = floor(on), by = between((on - under - 0.7) / 0.3, 0, 1);
		value = part_way(value, (under + smoothly(by)) / (4 + l->steps), fmin(l->own->terraces * 1.6, 1));
	}
	return value;
}

double land_height(const Land *land, double x, double y) {
	const Field *g = &land->grid;
	const double gx = between((x / g->wide + 0.5) * g->columns, 0, g->columns - 0.001), gy = between((y / g->tall + 0.5) * g->rows, 0, g->rows - 0.001);
	const int c = (int)gx, r = (int)gy;
	const double *upper = &g->values[r * (g->columns + 1) + c], *lower = upper + g->columns + 1, tx = gx - c, ty = gy - r;
	const double over = upper[0] + (upper[1] - upper[0]) * tx, under = lower[0] + (lower[1] - lower[0]) * tx;
	return over + (under - over) * ty;
}

/* --- What's on it --- */

static void find_rivers(Arena *arena, Arena *scratch, const Making *l, Land *land, const Drained *d) {
	const Net *net = &land->net;
	const int count = net->columns * net->rows;
	const double least = 1.2; /* the least water worth following, in squares of a hundred units */
	/* Upstream, a river goes on along its largest feeder. */
	int *feeder = arena_alloc(scratch, (size_t)count * sizeof *feeder), *way = arena_alloc(scratch, (size_t)(count + 1) * sizeof *way);
	uint8_t *is_done = arena_alloc(scratch, (size_t)count);
	for (int i = 0; i < count; i++) feeder[i] = -1;
	int mouths = 0;
	for (int k = 0; k < d->done; k++) {
		const int j = d->order[k], to = d->to[j];
		if (to == j || !(land->flows[j] > least)) continue;
		mouths++;
		if (feeder[to] < 0 || land->flows[feeder[to]] < land->flows[j]) feeder[to] = j;
	}
	land->rivers = arena_alloc(arena, (size_t)(mouths / 4 + 1) * sizeof *land->rivers);
	const Noise bend_x = noise_make(scratch, l->seed + 31, 26, 0.4), bend_y = noise_make(scratch, l->seed + 32, 26, 0.4);
	for (int k = 0; k < d->done; k++) {
		const int mouth = d->order[k];
		if (d->to[mouth] == mouth || !(land->flows[mouth] > least) || is_done[mouth]) continue;
		int n = 0;
		way[n++] = d->to[mouth];
		for (int at = mouth; at >= 0; at = feeder[at]) is_done[at] = 1, way[n++] = at;
		if (n < 5) continue;
		River *river = &land->rivers[land->river_count++];
		*river = (River){{arena_alloc(arena, (size_t)n * sizeof(Vec)), n}, arena_alloc(arena, (size_t)n * sizeof(double))};
		Vec *spots = river->spots.p;
		/* Turned round at once: smoothing is the same both ways, to the last bit but one. */
		for (int i = 0; i < n; i++) {
			const Vec at = net_place(net, way[i]);
			spots[n - 1 - i] = (Vec){at.x + (noise_at(&bend_x, at.x, at.y) - 0.5) * 17, at.y + (noise_at(&bend_y, at.x, at.y) - 0.5) * 17};
			river->flows[n - 1 - i] = land->flows[way[i]];
		}
		for (int pass = 0; pass < 3; pass++) {
			Vec last = spots[n - 1];
			for (int i = n - 2; i > 0; i--) {
				const Vec here = spots[i];
				spots[i] = (Vec){(last.x + 2 * here.x + spots[i - 1].x) / 4, (last.y + 2 * here.y + spots[i - 1].y) / 4};
				last = here;
			}
		}
	}
}

static int highest_first(const void *a, const void *b) {
	const Top *one = a, *other = b;
	if (one->height != other->height) return one->height > other->height ? -1 : 1;
	if (one->at.x != other->at.x) return one->at.x < other->at.x ? -1 : 1;
	return one->place - other->place;
}

static void find_tops(Arena *arena, Land *land, double step) {
	const Field *g = &land->grid;
	const int near = (int)fmax(js_round(26 / step), 2), wide = g->columns + 1;
	int room = 0;
	for (int pass = 0; pass < 2; pass++) {
		if (pass) land->tops = arena_alloc(arena, (size_t)(room + 1) * sizeof *land->tops);
		for (int r = near; r <= g->rows - near; r++)
			for (int c = near; c <= g->columns - near; c++) {
				const double *here = &g->values[r * wide + c];
				bool is_top = *here > 0.04;
				for (int dr = -near; dr <= near && is_top; dr++)
					for (int dc = -near; dc <= near && is_top; dc++) is_top = !(here[dr * wide + dc] > *here);
				if (!is_top) continue;
				if (pass) land->tops[land->top_count] = (Top){field_place(g, c, r), *here, land->top_count}, land->top_count++;
				else room++;
			}
	}
	qsort(land->tops, (size_t)land->top_count, sizeof *land->tops, highest_first);
}

Land map_land_make(Arena *arena, const LandWants *wants) {
	const Map *own = &wants->p->map;
	const double width = wants->width, height = wants->height, seed = wants->p->seed;
	Arena *scratch = arena_new();
	Making *l = arena_alloc(scratch, sizeof *l);
	*l = (Making){.wants = wants, .own = own, .seed = seed, .unit = fmin(width, height), .steps = (int)js_round(own->terraces * 12)};
	l->large = noise_make(scratch, seed + 11, 420, own->roughness * 0.6), l->small = noise_make(scratch, seed + 12, 130, own->roughness);
	l->side = noise_make(scratch, seed + 13, 700, 0.1);
	for (int i = 0; i < 2; i++) l->wobbles[i] = noise_make(scratch, seed + 21 + i, 90, 0.5);
	l->grain = noise_make(scratch, seed + 23, 60, 0.6);
	Rng rng = rng_make(seed * 53 + 9);
	for (int i = 0; i < 6; i++) l->throws[i] = rng_next(&rng);
	l->lifted = lifted_by(l);

	const bool is_worn = own->rain > 0 && wants->land != GROUND_CRATERS;
	l->coarse = net_of(width, height, MOST_COARSE, 13);
	const int count = l->coarse.columns * l->coarse.rows;
	double *uplift = arena_alloc(scratch, (size_t)count * sizeof *uplift), *worn = arena_alloc(scratch, (size_t)count * sizeof *worn);
	l->high_worn = l->high_start = 1e-6;
	for (int i = 0; i < count; i++) {
		const Vec at = net_place(&l->coarse, i);
		uplift[i] = uplift_at(l, at.x, at.y), worn[i] = fmax(uplift[i], 0) * 0.5;
		l->high_start = fmax(l->high_start, worn[i]);
	}
	if (is_worn) wear(scratch, &l->coarse, worn, uplift, 0.25 + own->rain * 1.5);
	for (int i = 0; i < count; i++) l->high_worn = fmax(l->high_worn, worn[i]);
	l->worn = worn;
	/* How much of the land is what the rain left, and how much as it was pushed up. */
	l->share = is_worn ? between(0.35 + own->rain * 0.65, 0, 1) : 0;
	dig_pits(l);

	/* What's drawn: a finer net of its own, only as far as it shows. */
	Land land = {.grid = {.wide = width * 1.02, .tall = height * 1.02 + wants->past * 2}, .net = net_of(width, height, MOST_COARSE * 2.2, 9)};
	Field *g = &land.grid;
	const double step = fmax(sqrt(g->wide * g->tall / MOST_FINE), 4);
	g->columns = (int)fmax(ceil(g->wide / step), 4), g->rows = (int)fmax(ceil(g->tall / step), 4);
	const int all = (g->columns + 1) * (g->rows + 1);
	g->values = arena_alloc(arena, (size_t)all * sizeof(double));
	double highest = 1e-6;
	for (int i = 0; i < all; i++) highest = fmax(highest, g->values[i] = rough(l, field_place(g, i % (g->columns + 1), i / (g->columns + 1))));
	for (int i = 0; i < all; i++) g->values[i] /= highest;

	/* Rivers and roads go by the land as it's drawn, so they lie in its valleys. */
	const int places = land.net.columns * land.net.rows;
	land.heights = arena_alloc(arena, (size_t)places * sizeof(double)), land.flows = arena_alloc(arena, (size_t)places * sizeof(double));
	for (int i = 0; i < places; i++) {
		const Vec at = net_place(&land.net, i);
		land.heights[i] = fabs(at.x) < g->wide / 2 && fabs(at.y) < g->tall / 2 ? land_height(&land, at.x, at.y) : rough(l, at) / highest;
	}
	Drained water = drained_make(scratch, places);
	find_outlets(&land.net, land.heights, &water);
	drain(&land.net, land.heights, &water);
	/* How much water there is, whatever the net's fineness: in squares of a hundred units. */
	for (int i = 0; i < places; i++) land.flows[i] = water.flows[i] * land.net.step * land.net.step / 10000;
	find_rivers(arena, scratch, l, &land, &water);
	find_tops(arena, &land, step);
	arena_free(scratch);
	return land;
}
