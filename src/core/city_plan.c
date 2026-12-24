#include <stdlib.h>

#include "city_parts.h"

/* The plan of an Isometric city: where its streets run, how high it stands at each place, and which blocks are parks or
 * water. Every block and plot throws its own numbers by where it is, so a wider picture shows more of the same city, and
 * what someone puts in one place changes nothing in another. */

void *room_for_one(Arena *arena, void *items, int count, size_t size) {
	if (count && (count < 16 || (count & (count - 1)))) return items;
	void *grown = arena_alloc(arena, (count ? (size_t)count * 2 : 16) * size);
	if (count) memcpy(grown, items, (size_t)count * size);
	return grown;
}

void plot_add(Arena *arena, Plots *plots, const Plot *one) { ADD(arena, plots->v, plots->n, *one); }
__attribute__((noinline)) Plot inset(Plot p, double by) { return (Plot){p.i0 + by, p.j0 + by, p.i1 - by, p.j1 - by}; }

static int by_key(const void *one, const void *other) {
	const Ordered *a = one, *b = other;
	return a->key != b->key ? (a->key < b->key ? -1 : 1) : (a->at > b->at) - (a->at < b->at);
}
void order_up(Ordered *some, int count) { qsort(some, (size_t)count, sizeof *some, by_key); }

static int by_number(const void *one, const void *other) {
	double a = *(const double *)one, b = *(const double *)other;
	return (a > b) - (a < b);
}
static int by_j(const void *one, const void *other) { return by_number(&((const Plot *)one)->j0, &((const Plot *)other)->j0); }

Plots plots_united(Arena *arena, const Plot *plots, int count) {
	Plots made = {0};
	if (!count) return made;
	const size_t room = (size_t)count;
	Plot *sorted = arena_alloc(arena, room * sizeof *sorted), *active = arena_alloc(arena, room * sizeof *active);
	double *edges = arena_alloc(arena, 2 * room * sizeof *edges);
	/* Those laid so far that go on, from the left, and the same at the next edge. */
	int *open = arena_alloc(arena, room * sizeof *open), *goes_on = arena_alloc(arena, room * sizeof *open);
	int open_count = 0, active_count = 0, next = 0;
	memcpy(sorted, plots, room * sizeof *sorted);
	qsort(sorted, room, sizeof *sorted, by_j);
	for (int i = 0; i < count; i++) edges[2 * i] = plots[i].j0, edges[2 * i + 1] = plots[i].j1;
	qsort(edges, 2 * room, sizeof *edges, by_number);
	for (int k = 0; k < 2 * count - 1; k++) {
		double j0 = edges[k], j1 = edges[k + 1];
		if (j0 == j1) continue;
		int left = 0, at = 0, laid = 0;
		for (int i = 0; i < active_count; i++)
			if (active[i].j1 > j0) active[left++] = active[i];
		for (active_count = left; next < count && sorted[next].j0 <= j0; next++) {
			if (sorted[next].j1 <= j0) continue;
			int into = active_count++;
			for (; into > 0 && active[into - 1].i0 > sorted[next].i0; into--) active[into] = active[into - 1];
			active[into] = sorted[next];
		}
		for (int i = 0; i < active_count;) {
			/* Those that meet or overlap are one. */
			double from = active[i].i0, to = active[i].i1;
			for (i++; i < active_count && active[i].i0 <= to + 1e-6; i++) to = fmax(to, active[i].i1);
			while (at < open_count && made.v[open[at]].i0 < from) at++;
			if (at < open_count && made.v[open[at]].i0 == from && made.v[open[at]].i1 == to) {
				made.v[open[at]].j1 = j1;
				goes_on[laid++] = open[at];
			} else {
				goes_on[laid++] = made.n;
				plot_add(arena, &made, &(Plot){from, j0, to, j1});
			}
		}
		int *held_before = open;
		open = goes_on, goes_on = held_before, open_count = laid;
	}
	return made;
}

static uint32_t whole(double x) { return (uint32_t)(int64_t)x; }

Rng own_random(double seed, double a, double b, int salt) {
	uint32_t hash = whole(seed + 1) * 0x9e3779b1u ^ whole(a + 0x7f4a) * 0x85ebca6bu;
	hash = (hash ^ hash >> 15) * 0xc2b2ae35u ^ whole(b + 0x3c6e) * 0x27d4eb2fu;
	hash = (hash ^ hash >> 13) * 0x165667b1u ^ (uint32_t)(salt + 17) * 0x9e3779b1u;
	return (Rng){hash ^ hash >> 16};
}

/* --- Blocks and streets --- */

static double plots_of(const Town *t, int index, int way) {
	Rng rng = own_random(t->seed, index, way, 1);
	return fmax(js_round(t->city->block_size * (0.7 + rng_next(&rng) * 0.6)), 2);
}
static bool is_avenue_after(int index, int way) { return (index + way + 300) % 3 == 0; }
static double street_after(const Town *t, int index, int way) { return t->city->street_width * (is_avenue_after(index, way) ? 1.15 : 0.5); }

/* As far as they reach between two places. The middle block starts a little off the middle, so no city has a crossing in its
 * very center. */
static Tracks tracks_of(const Town *t, int way, double from, double to) {
	Tracks tracks = {0};
	Rng rng = own_random(t->seed, 0, way, 2);
	double start = -plots_of(t, 0, way) * (0.25 + rng_next(&rng) * 0.5), at = start, *before = NULL;
	int first = 0, count = 0;
	while (at > from) {
		first--;
		at -= plots_of(t, first, way) + street_after(t, first, way);
		ADD(t->arena, before, count, at);
	}
	for (int index = first; index < 0 || at < to; index++) {
		if (index < 0) at = before[-index - 1];
		else if (index == 0) at = start;
		double end = at + plots_of(t, index, way), next = end + street_after(t, index, way);
		bool is_avenue = is_avenue_after(index, way);
		if (end > from && at < to) ADD(t->arena, tracks.v, tracks.n, (Track){at, end, index, false, false});
		if (next > from && end < to) ADD(t->arena, tracks.v, tracks.n, (Track){end, next, index, true, is_avenue});
		at = next;
	}
	return tracks;
}

/* The block a place is in, or the nearest to it where it's on a street. */
static int block_at(const Tracks *tracks, double at) {
	int best = 0;
	double least = INFINITY;
	for (int i = 0; i < tracks->n; i++) {
		const Track *track = &tracks->v[i];
		double off = fmax(fmax(track->from - at, at - track->to), 0);
		if (!track->is_street && off < least) least = off, best = track->index;
	}
	return best;
}

/* --- How it lies --- */

double tower_height(const Town *t, double height, double y) {
	/* Its top stays in the picture, wherever it stands, but for one at the very back. */
	return fmin((0.6 + fabs(height) * 13) * t->lowered, fmax((y - 0.03) * t->h / t->view.rise, 2.5 * t->lowered));
}

/* The block for each tower put down by hand, the nearest one with room for it. */
static void towers_place(Town *t) {
	for (int k = 0; k < t->city->place_count; k++) {
		const Laid *place = &t->places[k];
		if (place->own->kind != PLACE_TOWER) continue;
		TowerAt best = {0};
		double least = INFINITY;
		for (int a = 0; a < t->along_i.n; a++) {
			for (int b = 0; b < t->along_j.n; b++) {
				const Track *across = &t->along_i.v[a], *down = &t->along_j.v[b];
				if (across->is_street || down->is_street) continue;
				double wide = fmin(2, fmin(across->to - across->from, down->to - down->from)) - 0.28;
				/* Just where it's put, but for the block's edges. */
				double i0 = held(place->i - wide / 2, across->from + 0.14, fmax(across->to - 0.14 - wide, across->from + 0.14));
				double j0 = held(place->j - wide / 2, down->from + 0.14, fmax(down->to - 0.14 - wide, down->from + 0.14));
				Plot plot = {i0, j0, i0 + wide, j0 + wide};
				double off = hypot(i0 + wide / 2 - place->i, j0 + wide / 2 - place->j);
				bool is_free = off < least;
				for (int i = 0; i < t->tower_count && is_free; i++) {
					const Plot *one = &t->towers[i].plot;
					is_free = t->towers[i].a != across->index || t->towers[i].b != down->index || one->i0 >= plot.i1 || plot.i0 >= one->i1 ||
						one->j0 >= plot.j1 || plot.j0 >= one->j1;
				}
				if (is_free) least = off, best = (TowerAt){across->index, down->index, k, 0, plot};
			}
		}
		if (least == INFINITY) continue;
		/* Its top is kept in the picture from where it stands, which its block may have moved. */
		Vec foot = view_at(&t->view, (best.plot.i0 + best.plot.i1) / 2, (best.plot.j0 + best.plot.j1) / 2, 0);
		best.y = (foot.y - 0.75 * t->view.half_h) / t->h;
		t->towers[t->tower_count++] = best;
	}
}

static double plan_i(const View *v, double x, double y) { return ((x - v->middle.x) / v->half_w + (y - v->middle.y) / v->half_h) / 2; }
static double plan_j(const View *v, double x, double y) { return ((y - v->middle.y) / v->half_h - (x - v->middle.x) / v->half_w) / 2; }

void plan_make(Town *t) {
	const City *city = t->city;
	View *v = &t->view;
	/* No more cells than Linjal has, however small they're asked for. */
	double size = fmax(fmax(t->p->size, sqrt(t->w * t->h * 3.3 / 4000)), 2);
	v->half_w = size / 2;
	v->half_h = v->half_w * city->tilt;
	/* As high as a cube is that's a plot wide, seen from as far over it as the plots say. */
	v->rise = v->half_w * sqrt(2 * (1 - city->tilt * city->tilt));
	v->middle = (Vec){t->w / 2, t->h / 2};
	/* Close up it's lower, so its top is still in the picture. */
	double wanted = lerp(1.2, 20, pow(t->p->height, 1.25)), highest = wanted + 2;
	for (int i = 0; i < city->place_count; i++) {
		const CityPlace *own = &city->places[i];
		double x = t->w * own->x, y = t->h * own->y;
		if (own->kind == PLACE_TOWER) highest = fmax(highest, 0.6 + fabs(own->height) * 13 + 1);
		t->places[i] = (Laid){own, plan_i(v, x, y), plan_j(v, x, y), own->reach * fmin(t->w, t->h) / (v->half_w * M_SQRT2)};
	}
	t->lowered = fmin(1, t->h * 0.72 / v->rise / highest);
	t->tallest = fmax(wanted * t->lowered, 1);
	t->highest = highest * t->lowered;
	for (int k = 0; k < 2; k++) {
		Rng rng = rng_make(t->seed * 7919 + (k + 1) * 101 + 3);
		for (int i = 0; i < 5; i++) {
			double angle = rng_next(&rng) * TAU, pace = (0.12 + i * 0.07) * (0.8 + rng_next(&rng) * 0.4);
			t->waves[k][i] = (struct Wave){cos(angle) * pace, sin(angle) * pace, rng_next(&rng) * TAU};
		}
	}
	/* A block more on either side, where cars come from and go to. */
	double beyond = city->block_size * 1.3 + city->street_width * 1.15, below = t->h + t->highest * v->rise;
	t->along_i = tracks_of(t, 0, plan_i(v, 0, 0) - beyond, plan_i(v, t->w, below) + beyond);
	t->along_j = tracks_of(t, 1, plan_j(v, t->w, 0) - beyond, plan_j(v, 0, below) + beyond);
	for (int i = 0; i < city->place_count; i++) {
		t->home_i[i] = block_at(&t->along_i, t->places[i].i);
		t->home_j[i] = block_at(&t->along_j, t->places[i].j);
	}
	t->greens = arena_alloc(t->arena, (size_t)t->along_i.n * (size_t)t->along_j.n);
	towers_place(t);
}

/* Slow waves over the plan: where one quarter ends and the next begins. */
static double wave_at(const struct Wave *waves, double i, double j) {
	double sum = 0;
	for (int k = 0; k < 5; k++) sum += sin(i * waves[k].x + j * waves[k].y + waves[k].start);
	return held(0.5 + sum * 0.19, 0, 1);
}
double quarter_at(const Town *t, double i, double j) { return wave_at(t->waves[1], i, j); }

/* How far the city has grown at a place, from 0, its edge, to about 1, the middle of a center. */
double growth_at(const Town *t, double i, double j) {
	double left = 1 - 0.3 * wave_at(t->waves[0], i, j);
	for (int k = 0; k < t->city->place_count; k++) {
		const Laid *at = &t->places[k];
		if (at->own->kind != PLACE_CENTER) continue;
		double off = hypot(at->i - i, at->j - j) / fmax(at->plots, 0.5), near = exp(-off * off * 2.2), height = at->own->height;
		left = height >= 0 ? left * (1 - height * near) : left + (1 - left) * smoothly(0, 0.8, near) * -height;
	}
	return fmax(1 - left, 0);
}

/* How far a block is from a center, against how far that reaches, where it's near enough to have its style and colours. */
static double off_center(const Laid *place, const Track *across, const Track *down) {
	double off = hypot(fmax(fmax(across->from - place->i, place->i - across->to), 0), fmax(fmax(down->from - place->j, place->j - down->to), 0)) /
		fmax(place->plots, 0.5);
	return place->own->kind == PLACE_CENTER && off < 0.62 ? off : INFINITY;
}

int style_of(const Town *t, const Track *across, const Track *down) {
	int style = t->p->variant;
	double least = INFINITY;
	for (int k = 0; k < t->city->place_count; k++) {
		double off = off_center(&t->places[k], across, down);
		if (t->places[k].own->style && off < least) least = off, style = t->places[k].own->style - 1;
	}
	return style;
}

uint32_t centers_of(const Town *t, const Track *across, const Track *down) {
	uint32_t near = 0;
	for (int k = 0; k < t->city->place_count; k++) near |= (uint32_t)(off_center(&t->places[k], across, down) < 1) << k;
	return near;
}

int green_of(const Town *t, const Track *across, const Track *down) {
	/* A block and the street after it are one to this, as in Linjal: whichever is asked for first says it for both. */
	int8_t *known = &t->greens[(across->index - t->along_i.v[0].index) * t->along_j.n + down->index - t->along_j.v[0].index];
	if (*known) return *known - 2;
	double ci = (across->from + across->to) / 2, cj = (down->from + down->to) / 2, least = INFINITY;
	int best = -1;
	for (int k = 0; k < t->city->place_count; k++) {
		const Laid *place = &t->places[k];
		if (place->own->kind != PLACE_PARK && place->own->kind != PLACE_LAKE) continue;
		/* The block it's put on, and those whose middle it reaches. */
		bool is_home = across->index == t->home_i[k] && down->index == t->home_j[k];
		double off = fmax(fabs(place->i - ci), fabs(place->j - cj)) / place->plots * (is_home ? 0.01 : 1);
		if ((is_home || off < 1) && off < least) least = off, best = k;
	}
	*known = (int8_t)(best + 2);
	return best;
}

/* A street between two blocks of one park is part of it, but for an avenue over a lake. */
int park_over(const Town *t, int a, int b) {
	const Track *across = &t->along_i.v[a], *down = &t->along_j.v[b];
	const Track *beside = across + (across->is_street && a + 1 < t->along_i.n), *below = down + (down->is_street && b + 1 < t->along_j.n);
	int green = green_of(t, across, down);
	if (green < 0 || (t->places[green].own->kind == PLACE_LAKE && (across->is_avenue || down->is_avenue))) return -1;
	return green == green_of(t, beside, below) && green == green_of(t, beside, down) && green == green_of(t, across, below) ? green : -1;
}

/* --- Which of several sorts --- */

double sorts_total(const CitySorts *sorts, unsigned kinds) {
	double sum = 0;
	for (int i = 0; i < sorts->count; i++)
		if (kinds >> sorts->at[i].kind & 1) sum += sorts->at[i].amount;
	return sum;
}

int sort_dealt(const CitySorts *sorts, unsigned kinds, double at) {
	double left = sorts_total(sorts, kinds) * at;
	int last = -1;
	if (sorts_total(sorts, kinds) <= 0) return last;
	for (int i = 0; i < sorts->count; i++) {
		if (!(kinds >> sorts->at[i].kind & 1)) continue;
		left -= sorts->at[i].amount;
		last = i;
		if (left < 0) break;
	}
	return last;
}
