#include "marbled.h"
#include "marbling_parts.h"
#include "oneline_parts.h"
#include "own.h"

#include <string.h>

/* Marbling as it's done, a port of Linjal's marbling.ts, marblingDrops.ts, marblingSteps.ts and marblingStyles.ts: ink is
 * dropped on water, each drop pushing the others out of its way, and then combs, a stylus and swirls are drawn through it. A
 * style is only which steps those are. Everything is in units: the picture's shorter side, counted from its middle. */

const uint8_t MARBLING_LAYOUTS[MARBLING_STYLES][2] = {[NONPAREIL] = {DROPS_SCATTERED, 1}, [BOUQUET] = {DROPS_SCATTERED, 1}, [COMBED] = {DROPS_SCATTERED, 1},
	[FEATHERS] = {DROPS_ROWS, 1}, [MARBLED_CHEVRONS] = {DROPS_ROWS, 1}, [CURLS] = {DROPS_SCATTERED, 1}, [STONES] = {DROPS_SCATTERED, 1},
	[RINGS_ON_WATER] = {DROPS_RINGS, 22}, [AGATE] = {DROPS_RING, 26}, [FLAMES] = {DROPS_ROWS, 2}, [MARBLED_WAVES] = {DROPS_ROWS, 1}, [WHIRL] = {DROPS_ROWS, 1},
	[HEARTS] = {DROPS_GRID, 4}, [BLOOMS] = {DROPS_GRID, 5}, [STORM] = {DROPS_BANDS, 1}, [STIRRED] = {DROPS_SCATTERED, 2}, [VEINED] = {DROPS_BANDS, 1},
	[STRATA] = {DROPS_BANDS, 1}};

#define PAST 0.22 /* how far past the picture's edges drops fall, so ink comes in from outside */
#define QUARTER_TURN (TAU / 4)
enum { MOST_DROPS = 700, MOST_BANDS = 160, MOST_PUSHES = 90, PASSED_TOGETHER = 6, DROPS_FALLING = 14, LONG = 1500 }; /* no seed has as many steps as that last one: the most of 20,000 is 1,405 */

enum { DO_DROP, DO_BAND, DO_COMB, DO_SWIRL, DO_STROKE, DO_RIPPLE };
typedef struct {
	int kind, ink, place_count;
	bool hollow;
	Vec at;
	double turn;
	double size;  /* a drop's radius, a band's width, how far a swirl or a stylus reaches, from tooth to tooth, or how long a wave is */
	double shift; /* where a band, a tooth or a wave is */
	double pull;  /* and how far a comb is drawn, or how high a wave is */
	double grip, sway, sway_length;
	const Vec *places; /* that a stylus is drawn through */
} Step;

typedef struct {
	Vec at;
	double reach; /* with all its rings */
} Place;

typedef struct {
	Maker *m;
	const Pattern *p;
	const Marbling *own;
	Vec half;
	double unit, angle, time;
	Rng rng;
	Step *steps;
	int count, room, inks;
	Place *places;
	int place_count;
} Bath;

static Vec heading(double angle) { return (Vec){cos(angle), sin(angle)}; }

static double next(Bath *b) { return rng_next(&b->rng); }

static Step *done(Bath *b, int kind) {
	if (b->count == b->room) {
		b->room = b->room * 2 + 256;
		Step *more = arena_alloc(b->m->arena, (size_t)b->room * sizeof *more);
		if (b->count) memcpy(more, b->steps, (size_t)b->count * sizeof *more);
		b->steps = more;
	}
	Step *step = &b->steps[b->count++];
	*step = (Step){.kind = kind};
	return step;
}

/* --- Where drops fall --- */

static void add_place(Bath *b, Vec at) { b->places[b->place_count++].at = at; }

static void places_in(Bath *b, int layout, int count) {
	const double width = b->half.x * 2, height = b->half.y * 2, past = layout == DROPS_RINGS ? -0.08 : PAST, wide = width + past * 2, high = height + past * 2;
	if (layout == DROPS_GRID) {
		const double step = sqrt(width * height / count / 0.88);
		const int columns = (int)fmin(fmax(js_round(width / step), 1), 2 * MOST_DROPS), rows = (int)fmin(fmax(js_round(height / (step * 0.88)), 1), 2 * MOST_DROPS);
		b->places = arena_alloc(b->m->arena, (size_t)rows * (columns + 1) * sizeof(Place));
		for (int row = 0; row < rows; row++)
			for (int i = 0; i < columns + row % 2; i++)
				add_place(b, (Vec){-b->half.x + (i + (row % 2 ? 0 : 0.5)) / columns * width, -b->half.y + (row + 0.5) / rows * height});
		return;
	}
	b->places = arena_alloc(b->m->arena, (size_t)count * sizeof(Place));
	const int rows = (int)fmax(js_round(sqrt(count) * 0.8), 2);
	const double longest = js_hypot(wide, high);
	const Vec along = heading(b->angle), across = heading(b->angle + QUARTER_TURN);
	for (int i = 0; i < count; i++) {
		if (layout == DROPS_RING) {
			/* One place, a little off the middle, and others that crowd round it. */
			const double far = i ? 0.4 + next(b) * 0.25 : 0.1;
			const Vec way = heading(next(b) * TAU);
			add_place(b, (Vec){way.x * far * width * 0.9, way.y * far * height * 0.9});
			continue;
		}
		if (layout == DROPS_ROWS) {
			/* Rows across the way it's combed, each row's drops side by side. */
			const int row = i % rows;
			const double a = ((i / rows + next(b)) / ceil((double)count / rows) - 0.5) * longest;
			const double d = ((row + 0.5 + (next(b) - 0.5) * 0.3) / rows - 0.5) * longest;
			add_place(b, (Vec){along.x * a + across.x * d, along.y * a + across.y * d});
			continue;
		}
		/* Each where there's most room, of a few places tried. */
		Vec best = {0, 0};
		double room = -1;
		for (int k = 0; k < (layout == DROPS_RINGS ? 12 : 4); k++) {
			const double x = -b->half.x - past + next(b) * wide, y = -b->half.y - past + next(b) * high;
			double near = 1e6;
			for (int j = layout == DROPS_RINGS || i < 24 ? 0 : i - 24; j < i; j++) near = fmin(near, js_hypot(b->places[j].at.x - x, b->places[j].at.y - y));
			if (near > room) best = (Vec){x, y}, room = near;
		}
		add_place(b, best);
	}
}

/* The ink of the next drop: the water's own as often as asked, and never the same twice running. */
static int next_ink(Bath *b, int *last, double chance) {
	const int inks = b->inks;
	if (inks == 1) return 0;
	/* With one ink, half of them, or there would be nothing but ink. */
	if (*last && chance < (inks == 2 ? 0.35 + b->own->bare_share : b->own->bare_share)) return *last = 0;
	const int other = 1 + (int)floor(next(b) * 997) % (inks - 1);
	return *last = other == *last && inks > 2 ? 1 + other % (inks - 1) : other;
}

/* Strips of ink side by side, from past one side of the picture to past the other: most are thin and a few broad. */
static void lay_bands(Bath *b, double wide, int *last) {
	const double reach = js_hypot(b->half.x, b->half.y) + PAST, usual = fmax(wide, reach * 2 / MOST_BANDS);
	double at = -reach;
	for (int i = 0; at < reach && i < MOST_BANDS; i++) {
		const double width = usual * lerp(1, 0.12 + 2.6 * pow(next(b), 2.4), b->own->variation);
		const int ink = next_ink(b, last, next(b));
		Step *band = done(b, DO_BAND);
		band->turn = b->angle, band->shift = at + width / 2, band->size = width, band->ink = ink;
		at += width;
	}
}

/* Each falls where the ones after it will push it from, so they end up where they should. */
static void fall_into(Place *places, int count) {
	for (int i = count - 2; i >= 0; i--) {
		Vec to = places[i].at;
		for (int k = count - 1; k > i; k--) {
			const double dx = to.x - places[k].at.x, dy = to.y - places[k].at.y, far = dx * dx + dy * dy;
			/* On the very place of another it stays there. */
			const double left = far > 0 ? sqrt(fmax(1 - places[k].reach * places[k].reach / far, 0.05)) : 0;
			to = (Vec){places[k].at.x + dx * left, places[k].at.y + dy * left};
		}
		places[i].at = to;
	}
}

typedef struct {
	const Place *places;
	const int *starts;
	int rings, last;
	bool is_grid; /* of its style, whatever way drops fall */
} Falling;

static void drop_ring(Bath *b, Falling *f, int place, int ring) {
	const Marbling *own = b->own;
	const Vec at = f->places[place].at;
	const double reach = f->places[place].reach, chance = next(b);
	const int inks = b->inks, turn = f->starts[place] + ring / 2, rings = f->rings;
	/* Rings take turns, water and ink; single drops are dealt. */
	const bool ringed = rings > 3;
	const int ink = !ringed ? next_ink(b, &f->last, chance) : inks == 1 ? 0 : ring % 2 == f->is_grid ? 1 + turn % (inks - 1) :
		inks > 2 && chance > own->bare_share * 5 ? 1 + (turn + 1) % (inks - 1) : 0;
	const double share = lerp(1, 0.35 + next(b) * 1.3, own->variation * (rings > 1)), x = next(b) - 0.5, y = next(b) - 0.5;
	Step *drop = done(b, DO_DROP);
	drop->at = (Vec){at.x + (ringed ? x * reach * 0.05 : 0), at.y + (ringed ? y * reach * 0.05 : 0)};
	drop->size = fmax(reach / sqrt(rings) * sqrt(share), 0.0005), drop->ink = ink;
}

static void lay_drops(Bath *b) {
	const Marbling *own = b->own;
	const int layout = own->layout ? own->layout : MARBLING_LAYOUTS[b->p->variant][0];
	const int rings = own->ring_count ? (int)own->ring_count : MARBLING_LAYOUTS[b->p->variant][1];
	/* Drops on bands are few, and lie on them as stones do. */
	const double count = clamp(js_round(b->p->count / (layout == DROPS_BANDS ? 40.0 : 1)), 1, MOST_DROPS);
	places_in(b, layout, (int)fmax(js_round(count / rings), 1));
	const int spots = b->place_count;
	const double apart = sqrt(b->half.x * b->half.y * 4 / spots), size = b->p->size / b->unit;
	for (int i = 0; i < spots; i++) {
		const double varied = lerp(1, 0.45 + next(b) * 1.5, own->variation);
		/* Drops that lie apart go by the room there is, the others by their size. */
		b->places[i].reach = layout == DROPS_GRID ? apart * 0.4 * (b->p->size / 90) * lerp(1, 0.75 + next(b) * 0.4, own->variation) :
			size * sqrt(rings) * (layout == DROPS_RING ? (i ? 0.8 * varied : 2.3) : varied);
	}
	Place *falls = arena_alloc(b->m->arena, (size_t)spots * sizeof *falls);
	memcpy(falls, b->places, (size_t)spots * sizeof *falls);
	if (layout == DROPS_GRID) fall_into(falls, spots);
	int *starts = arena_alloc(b->m->arena, (size_t)spots * sizeof *starts);
	for (int i = 0; i < spots; i++) starts[i] = (int)floor(next(b) * 97);
	Falling f = {.places = falls, .starts = starts, .rings = rings, .is_grid = MARBLING_LAYOUTS[b->p->variant][0] == DROPS_GRID};
	if (layout == DROPS_BANDS) lay_bands(b, size, &f.last);
	const int first = b->count;
	if (rings > 1 && layout != DROPS_GRID) {
		/* Each place gets its next ring in turn, so none has only pushed the others away. */
		for (int ring = 0; ring < rings; ring++)
			for (int i = 0; i < spots; i++) drop_ring(b, &f, i, ring);
	} else {
		for (int i = 0; i < spots; i++)
			for (int ring = 0; ring < rings; ring++) drop_ring(b, &f, i, ring);
	}
	if (rings > 3) return;
	/* The first drops end up as hairs between later ones, once those cover the sheet a few times over: they're left out. */
	const double room = (b->half.x * 2 + PAST * 2) * (b->half.y * 2 + PAST * 2);
	double covered = 0;
	int kept = b->count;
	while (kept > first && covered < room * 4) kept--, covered += M_PI * b->steps[kept].size * b->steps[kept].size;
	memmove(&b->steps[first], &b->steps[kept], (size_t)(b->count - kept) * sizeof(Step));
	b->count -= kept - first;
}

/* --- What's drawn through them --- */

typedef struct {
	double pace;
	bool half;
	double sway, sway_length;
} Combing;

static void comb(Bath *b, double turn, double gap, double pull, double grip, Combing how) {
	const Marbling *own = b->own;
	const double spacing = fmax(gap * own->comb_gap, 0.004);
	Step *s = done(b, DO_COMB);
	s->turn = b->angle + turn, s->size = spacing, s->shift = (b->time * how.pace + how.half * 0.5) * spacing, s->pull = pull * own->pull, s->grip = grip * own->grip;
	s->sway = how.sway * own->comb_sway, s->sway_length = fmax((how.sway_length ? how.sway_length : 0.4) * own->comb_gap, 0.01);
}

/* A comb there and back: teeth halfway between the others are drawn the other way. */
static void comb_twice(Bath *b, double turn, double gap, double pull, double grip, double pace) {
	comb(b, turn, gap, pull, grip, (Combing){.pace = pace});
	comb(b, turn, gap, -pull, grip, (Combing){.pace = pace, .half = true});
}

static void swirl(Bath *b, Vec at, double reach, double turn) {
	Step *s = done(b, DO_SWIRL);
	s->at = at, s->size = reach, s->turn = turn;
}

static void ripple(Bath *b, double turn, double height, double length, double shift) {
	Step *s = done(b, DO_RIPPLE);
	s->turn = turn, s->pull = height, s->size = length, s->shift = shift;
}

static Vec *stroke(Bath *b, int count, double reach) {
	Vec *places = arena_alloc(b->m->arena, (size_t)count * sizeof *places);
	Step *s = done(b, DO_STROKE);
	s->places = places, s->place_count = count, s->size = reach;
	return places;
}

/* Rows of swirls, every other row turned the other way and moved half a step. */
static void swirl_rows(Bath *b, double gap, double turn) {
	const Marbling *own = b->own;
	const double step = fmax(gap * sqrt(own->swirl_size), 0.06), reach = gap * own->swirl_size * 0.72;
	const Vec along = heading(b->angle), across = heading(b->angle + QUARTER_TURN);
	const int rows = (int)ceil(js_hypot(b->half.x, b->half.y) / step) + 1;
	for (int row = -rows; row <= rows; row++)
		for (int i = -rows; i <= rows; i++) {
			const double a = (i + (row & 1) / 2.0) * step, d = row * step * 0.9;
			const Vec at = {along.x * a + across.x * d, along.y * a + across.y * d};
			if (fabs(at.x) > b->half.x + reach || fabs(at.y) > b->half.y + reach) continue;
			swirl(b, at, reach, turn * own->swirl_turn * TAU * (1 + 0.16 * sin(TAU * (b->time + (i + row) * 0.13))) * (row & 1 ? -1 : 1));
		}
}

/* Eddies between bands that go past each other: large ones, and smaller in between. */
static void eddies(Bath *b) {
	static const struct { int count; double large, turn; } SORTS[] = {{7, 0.4, 0.75}, {18, 0.2, 0.95}, {34, 0.1, 1.1}};
	const Vec along = heading(b->angle), across = heading(b->angle + QUARTER_TURN);
	const double reach = js_hypot(b->half.x, b->half.y);
	for (int k = 0; k < 3; k++)
		for (int i = 0; i < SORTS[k].count; i++) {
			const double far = (next(b) - 0.5) * 2 * reach, off = (next(b) - 0.5) * 2 * reach, size = next(b), way = next(b);
			swirl(b, (Vec){along.x * far + across.x * off, along.y * far + across.y * off}, SORTS[k].large * lerp(0.6, 1.3, size) * b->own->swirl_size,
				SORTS[k].turn * TAU * b->own->swirl_turn * (1 + 0.18 * sin(TAU * (b->time + way))) * (way < 0.5 ? 1 : -1));
		}
}

/* A stylus drawn in from round a drop to its middle, once for each petal, or out from it. */
static void petals(Bath *b, Vec at, double reach, int count, double turn, double strength) {
	const double from = strength > 0 ? 1.25 : 0.1, far = lerp(from, strength > 0 ? 0.12 : 1.2, fmin(fabs(strength), 1.4));
	for (int i = 0; i < count; i++) {
		const Vec way = heading(turn + (double)i / count * TAU);
		Vec *places = stroke(b, 2, fmax(reach * 0.34 / sqrt(count / 5.0), 0.0005));
		places[0] = (Vec){at.x + way.x * reach * from, at.y + way.y * reach * from};
		places[1] = (Vec){at.x + way.x * reach * far, at.y + way.y * reach * far};
	}
}

/* Waves through all of it, each shorter and lower than the one before, at angles of their own. */
static void waves(Bath *b, int count, double height, double length, double fall, double turn) {
	for (int i = 0; i < count; i++) {
		const double way = b->angle + (turn == 0 ? next(b) * TAU : i * turn + next(b));
		ripple(b, way, height * b->own->pull / pow(i + 1, 0.8), length / (1 + i * fall) * b->own->stir_length, next(b) + b->time * (i % 2 ? -1 : 1));
	}
}

static void hearts(Bath *b) {
	const Vec way = heading(b->angle + QUARTER_TURN);
	for (int i = 0; i < b->place_count; i++) {
		const Vec at = b->places[i].at;
		const double reach = b->places[i].reach, far = 0.95 * b->own->pull * (1 + 0.1 * sin(TAU * (b->time + i * 0.17)));
		Vec *places = stroke(b, 2, fmax(reach * 0.36 * b->own->stroke_width, 0.0005));
		places[0] = (Vec){at.x - way.x * reach * 1.35, at.y - way.y * reach * 1.35};
		places[1] = (Vec){at.x + way.x * reach * far, at.y + way.y * reach * far};
	}
}

static void blooms(Bath *b) {
	for (int i = 0; i < b->place_count; i++) {
		const Place *place = &b->places[i];
		const int count = 5 + (int)floor(next(b) * 4);
		const double from = next(b);
		petals(b, place->at, place->reach, count, b->angle + from * TAU, b->own->pull);
		swirl(b, place->at, place->reach * 1.3 * b->own->swirl_size, 0.5 * b->own->swirl_turn * sin(TAU * (b->time + from)));
	}
}

/* A stick taken round and round in the ink, each time somewhere else. */
static void stir_round(Bath *b) {
	const double pull = b->own->pull, turns = 1.15 * fmin(fabs(pull), 2.5) * ((pull > 0) - (pull < 0));
	for (int i = 0; i < 5; i++) {
		const double x = next(b), y = next(b), from = next(b), wide = next(b), drift = 0.03 * sin(TAU * (b->time + from));
		Vec *places = stroke(b, 40, fmax(0.055 * b->own->stroke_width, 0.004));
		for (int k = 0; k < 40; k++) {
			const double share = k / 39.0, far = lerp(0.16, 0.34, wide) * (1.15 - 0.6 * share) + drift;
			const Vec way = heading(b->angle + (from + share * turns * (i % 2 ? -1 : 1)) * TAU);
			places[k] = (Vec){(x - 0.5) * 1.6 * b->half.x + way.x * far * 1.25, (y - 0.5) * 1.4 * b->half.y + way.y * far};
		}
	}
}

static void work_style(Bath *b) {
	const Marbling *own = b->own;
	const double Q = QUARTER_TURN, time = b->time;
	switch (b->p->variant) {
	case NONPAREIL:
		comb_twice(b, Q, 0.2, 0.2, 2.4, 0);
		comb(b, 0, 0.052, 0.07, 1.6, (Combing){.pace = 2});
		break;
	case BOUQUET:
		comb_twice(b, Q, 0.24, 0.22, 2.2, 0);
		comb(b, 0, 0.05, 0.07, 1.5, (Combing){0});
		comb(b, 0, 0.26, -0.17, 3.2, (Combing){.pace = 1, .sway = 0.055, .sway_length = 0.34});
		comb(b, 0, 0.26, -0.17, 3.2, (Combing){.pace = 1, .half = true, .sway = -0.055, .sway_length = 0.34});
		break;
	case COMBED: comb_twice(b, Q, 0.19, 0.3, 2.6, 1); break;
	case FEATHERS: comb_twice(b, Q, 0.24, 0.2, 4.5, 1); break;
	case MARBLED_CHEVRONS:
		comb(b, 0, 0.055, 0.05, 1.4, (Combing){0});
		comb_twice(b, Q, 0.34, 0.19, 0.4, 1);
		break;
	case CURLS:
		comb_twice(b, Q, 0.22, 0.2, 2.2, 0);
		comb(b, 0, 0.05, 0.06, 1.5, (Combing){0});
		swirl_rows(b, 0.3, 0.95);
		break;
	case RINGS_ON_WATER: waves(b, 4, 0.075, 1.1, 1, 0); break;
	case AGATE: waves(b, 6, 0.06, 0.95, 0.7, 1.1); break;
	case FLAMES:
		comb(b, -Q, 0.17, 0.62, 5.5, (Combing){.pace = 1, .sway = 0.035, .sway_length = 0.8});
		comb(b, -Q, 0.17, 0.16, 2, (Combing){.pace = 1, .half = true, .sway = -0.03, .sway_length = 0.5});
		break;
	case MARBLED_WAVES:
		comb(b, Q, 0.3, 0.1, 1.2, (Combing){0});
		ripple(b, b->angle + Q, 0.075 * own->pull, 0.55 * own->comb_gap, time);
		ripple(b, b->angle + Q + 0.5, 0.035 * own->pull, 0.31 * own->comb_gap, 0.3 - time);
		break;
	case WHIRL:
		comb_twice(b, Q, 0.3, 0.1, 1.5, 0);
		swirl(b, (Vec){0, 0}, fmin(js_hypot(b->half.x, b->half.y) * 1.24, 1.2) * own->swirl_size, TAU * 2.1 * own->swirl_turn * (1 + 0.12 * sin(TAU * time)));
		break;
	case HEARTS: hearts(b); break;
	case BLOOMS: blooms(b); break;
	case STORM:
		comb(b, Q, 0.4, 0.05, 1, (Combing){0});
		eddies(b);
		break;
	case STIRRED: stir_round(b); break;
	case VEINED: waves(b, 7, 0.15, 1.9, 0.7, 1.9); break;
	case STRATA:
		for (int i = 0; i < 3; i++)
			ripple(b, b->angle + Q, 0.09 * own->pull / pow(i + 1, 1.5), (const double[]){0.9, 0.37, 0.16}[i] * own->stir_length, i * 0.31 + time * (i == 1 ? -1 : 1));
		break;
	default: break;
	}
}

/* A stylus drawn right across, each time somewhere else. */
static void strokes_across(Bath *b) {
	const uint32_t seed = b->p->seed + 71;
	for (int i = 0; i < b->own->stroke_count; i++) {
		const Vec way = heading(throw_at(i, 0, seed) * TAU);
		const double from = throw_at(i, 1, seed), to = throw_at(i, 2, seed), bent = throw_at(i, 3, seed), reach = js_hypot(b->half.x, b->half.y) * 1.24;
		const double off = (from - 0.5) * 1.1, sway = (bent - 0.5) * 0.4 * (1 + 0.5 * sin(TAU * (b->time + to)));
		Vec *places = stroke(b, 13, 0.028 * b->own->stroke_width);
		for (int k = 0; k < 13; k++) {
			const double along = (k / 12.0 - 0.5) * 2 * reach, aside = off + sin(k / 12.0 * M_PI) * sway;
			places[k] = (Vec){way.x * along - way.y * aside, way.y * along + way.x * aside};
		}
	}
}

/* Swirls strewn over it, how the water moves it all about, and small drops let fall last. */
static void strew(Bath *b) {
	const Marbling *own = b->own;
	uint32_t seed = b->p->seed + 37;
	for (int i = 0; i < own->swirl_count; i++) {
		const double large = throw_at(i, 2, seed), way = throw_at(i, 3, seed);
		swirl(b, (Vec){(throw_at(i, 0, seed) * 2 - 1) * b->half.x, (throw_at(i, 1, seed) * 2 - 1) * b->half.y}, lerp(0.1, 0.3, large) * own->swirl_size,
			TAU * own->swirl_turn * lerp(0.6, 1.3, large) * (way < 0.5 ? -1 : 1) * (1 + 0.14 * sin(TAU * (b->time + way))));
	}
	seed = b->p->seed + 11;
	for (int i = 0; i < 3 && own->stir != 0; i++)
		ripple(b, throw_at(i, 1, seed) * TAU, 0.055 * own->stir / pow(i + 1, 0.7), 0.9 * own->stir_length / (1 + i * 0.65),
			throw_at(i, 2, seed) + b->time * (i % 2 ? -1 : 1));
	seed = b->p->seed + 53;
	for (int i = 0; i < own->speck_count; i++) {
		const double large = throw_at(i, 2, seed);
		Step *drop = done(b, DO_DROP);
		drop->at = (Vec){(throw_at(i, 0, seed) * 2 - 1) * own->speck_spread * b->half.x, (throw_at(i, 1, seed) * 2 - 1) * own->speck_spread * b->half.y};
		drop->size = 0.007 * own->speck_size * (0.4 + large * large * 2), drop->ink = (int)floor(throw_at(i, 3, seed) * b->inks);
	}
}

/* What a hand does at one place. */
static void touch(Bath *b, const InkTouch *t) {
	const Vec at = {(t->x * 2 - 1) * b->half.x, (t->y * 2 - 1) * b->half.y};
	const double breath = 1 + t->unrest * sin(TAU * (b->time + own_place(t->id))), turn = t->angle / 360 * TAU, size = t->size;
	const Vec way = heading(turn);
	if (t->kind == TOUCH_SWIRL) {
		swirl(b, at, size, t->strength * TAU * breath);
	} else if (t->kind == TOUCH_STROKE) {
		Vec *places = stroke(b, 2, size * 0.2);
		places[0] = at, places[1] = (Vec){at.x + way.x * t->strength * breath, at.y + way.y * t->strength * breath};
	} else if (t->kind == TOUCH_COMB) {
		/* One of its teeth goes right where it's put. */
		Step *s = done(b, DO_COMB);
		s->turn = turn, s->size = size, s->shift = way.x * at.y - way.y * at.x, s->pull = t->strength * 0.6 * breath, s->grip = 3, s->sway_length = 1;
	} else if (t->kind == TOUCH_RIPPLE) {
		ripple(b, turn, size * 0.25 * t->strength, size, b->time - (way.x * at.y - way.y * at.x) / size);
	} else {
		const int rings = t->kind == TOUCH_BLOOM ? 4 : (int)t->parts;
		for (int ring = 0; ring < rings; ring++) {
			Step *drop = done(b, DO_DROP);
			drop->at = at, drop->size = size * 0.5 / sqrt(rings), drop->ink = ((int)t->color_shift + ring) % b->inks;
		}
		if (t->kind == TOUCH_BLOOM) petals(b, at, size * 0.5, (int)t->parts, turn, t->strength * 1.6);
	}
}

/* --- A sheet only so far done --- */

/* How much there is to a step, which is how long it takes beside the others. */
static double work_of(const Step *s) {
	return s->kind == DO_DROP || s->kind == DO_BAND ? s->size : s->kind == DO_SWIRL ? 0.05 + fabs(s->turn) * s->size : s->kind == DO_STROKE ? 0.4 : 1;
}

static Step part_of_step(Arena *arena, Step s, double share) {
	if (s.kind == DO_DROP) s.size *= sqrt(share);
	else if (s.kind == DO_BAND) s.size *= share;
	else if (s.kind == DO_SWIRL) s.turn *= share;
	else if (s.kind != DO_STROKE) s.pull *= share;
	else {
		const double up_to = share * (s.place_count - 1);
		const int whole = (int)fmin(floor(up_to), s.place_count - 2);
		Vec *places = arena_alloc(arena, (size_t)(whole + 2) * sizeof *places);
		memcpy(places, s.places, (size_t)(whole + 1) * sizeof *places);
		places[whole + 1] = lerp_vec(s.places[whole], s.places[whole + 1], up_to - whole);
		s.places = places, s.place_count = whole + 2;
	}
	return s;
}

/* Each begun as those before it come to an end, so many at once. */
static int done_so_far(Arena *arena, const Step *from, int count, double share, double together, Step *to) {
	double sum = 0, begins = 0;
	for (int i = 0; i < count; i++) sum += work_of(&from[i]);
	const double usual = sum / (count > 1 ? count : 1), lasts = usual * together, reached = share * (usual * count + lasts);
	int made = 0;
	for (int i = 0; i < count; i++) {
		/* It has as long as the others beside it, and longer the more there is to it. */
		const double work = work_of(&from[i]), takes = fmax(lasts, work), own = takes > 0 ? clamp((reached - begins) / takes, 0, 1) : 0;
		begins += takes > 0 ? work * fmin(lasts / takes, 1) : 0;
		if (share >= 1 || own >= 1) to[made++] = from[i];
		else if (own > 0) to[made++] = part_of_step(arena, from[i], own * own * (3 - 2 * own));
	}
	return made;
}

/* First the drops, and in the other half of the time what's drawn through them, if anything is. */
static void leave_unfinished(Bath *b, int drops, double progress) {
	const int after = b->count - drops;
	const double takes = after ? 0.5 : 1;
	Step *all = arena_alloc(b->m->arena, (size_t)(b->count + 1) * sizeof *all);
	int made = done_so_far(b->m->arena, b->steps, drops, clamp(progress / takes, 0, 1), DROPS_FALLING, all);
	if (progress > takes) made += done_so_far(b->m->arena, b->steps + drops, after, (progress - takes) / (1 - takes), fmax(after / 6.0, 1.5), all + made);
	b->steps = all, b->count = made;
}

/* --- As it's taken back --- */

typedef struct {
	Arena *arena;
	InkStep *v;
	int n, room;
} Packed;

static void pack(Packed *to, int kind, double a, double b, double c, double d, double e, double f, double g) {
	if (to->n == to->room) {
		to->room = to->room * 2 + 512;
		InkStep *more = arena_alloc(to->arena, (size_t)to->room * sizeof *more);
		if (to->n) memcpy(more, to->v, (size_t)to->n * sizeof *more);
		to->v = more;
	}
	to->v[to->n++] = (InkStep){.n = {(float)kind, (float)a, (float)b, (float)c, (float)d, (float)e, (float)f, (float)g}};
}

static void pack_ripple(Packed *to, double turn, double height, double length, double shift) {
	if (height != 0) pack(to, INK_RIPPLE, cos(turn), sin(turn), height, length, shift - floor(shift), 0, 0);
}

/* A stylus as pushes along its way, so ink flows round it rather than jumping. Before every few of them is what most places,
 * which feel none of those, pass over them by. */
static void pack_stroke(Packed *to, const Step *s) {
	enum { X, Y, WAY_X, WAY_Y, MOVED, PUSH_NUMBERS };
	double (*pushes)[PUSH_NUMBERS] = arena_alloc(to->arena, (size_t)s->place_count * MOST_PUSHES * sizeof *pushes);
	int count = 0;
	for (int i = s->place_count - 1; i > 0; i--) {
		const Vec a = s->places[i - 1], b = s->places[i];
		const double length = js_hypot(b.x - a.x, b.y - a.y);
		if (length < 1e-9) continue;
		const int many = (int)fmin(ceil(length / (s->size * 0.35)), MOST_PUSHES);
		for (int k = many - 1; k >= 0; k--) {
			const Vec at = lerp_vec(a, b, (k + 0.5) / many);
			double *push = pushes[count++];
			push[X] = at.x, push[Y] = at.y, push[WAY_X] = (b.x - a.x) / length, push[WAY_Y] = (b.y - a.y) / length, push[MOVED] = -length / many;
		}
	}
	for (int i = 0; i < count; i += PASSED_TOGETHER) {
		const int some = count - i < PASSED_TOGETHER ? count - i : PASSED_TOGETHER;
		double x = 0, y = 0, moved = 0, far = 0;
		for (int k = i; k < i + some; k++) x += pushes[k][X], y += pushes[k][Y], moved += fabs(pushes[k][MOVED]);
		x /= some, y /= some;
		for (int k = i; k < i + some; k++) far = fmax(far, js_hypot(pushes[k][X] - x, pushes[k][Y] - y));
		pack(to, INK_PASS_OVER, x, y, far + moved + s->size * PUSH_FELT, some, 0, 0, 0);
		for (int k = i; k < i + some; k++)
			pack(to, INK_PUSH, pushes[k][X], pushes[k][Y], s->size, pushes[k][WAY_X], pushes[k][WAY_Y], pushes[k][MOVED], 0);
	}
}

static void pack_step(Packed *to, const Step *s, const Pattern *p) {
	const Rgba ink = p->colors[s->ink % p->color_count];
	const double r = ink.r / 255.0, g = ink.g / 255.0, b = ink.b / 255.0, across = s->turn - QUARTER_TURN;
	switch (s->kind) {
	case DO_DROP: pack(to, INK_DROP, s->at.x, s->at.y, s->hollow ? -s->size : s->size, r, g, b, 1); break;
	case DO_BAND:
		pack(to, INK_BAND, s->turn, s->shift, s->size / 2, r, g, b, 1);
		to->v[to->n - 1].ready[0] = (float)-sin(s->turn), to->v[to->n - 1].ready[1] = (float)cos(s->turn);
		break;
	case DO_SWIRL: pack(to, INK_SWIRL, s->at.x, s->at.y, s->size, -s->turn, 0, 0, 0); break;
	case DO_RIPPLE: pack_ripple(to, s->turn, -s->pull, s->size, s->shift); break;
	case DO_STROKE: pack_stroke(to, s); break;
	default:
		/* One that sways is a straight one, drawn while everything else sways the other way. */
		pack_ripple(to, across, s->sway, s->sway_length, 0);
		pack(to, INK_COMB, cos(s->turn), sin(s->turn), s->size, s->shift, -s->pull, s->grip, 0);
		to->v[to->n - 1].ready[0] = (float)(1 / fmax(cosh(s->grip) - 1, 1e-9));
		pack_ripple(to, across, -s->sway, s->sway_length, 0);
	}
}

/* --- The sheet --- */

static const Marbled *marbled_of(Maker *m) {
	const Pattern *p = m->p;
	const Marbling *own = &p->marbling;
	const double unit = fmin(m->w, m->h), light = own->light_angle / 180 * M_PI, time = p->finish.flow_shift;
	Bath b = {.m = m, .p = p, .own = own, .half = {m->w / unit / 2, m->h / unit / 2}, .unit = unit, .angle = p->angle / 360 * TAU, .time = time - floor(time),
		.rng = rng_make(p->seed), .inks = p->color_count};
	lay_drops(&b);
	const int drops = b.count;
	work_style(&b);
	if (own->cross_pull != 0) {
		Marbling cross = *own;
		cross.pull = own->cross_pull, b.own = &cross;
		comb(&b, 0, 0.13, 0.1, 2.2, (Combing){.pace = 1});
		b.own = own;
	}
	strokes_across(&b);
	strew(&b);
	for (int i = 0; i < own->touch_count; i++) touch(&b, &own->touches[i]);
	if (own->progress < 1) leave_unfinished(&b, drops, own->progress);
	Packed packed = {.arena = m->arena};
	for (int i = b.count - 1; i >= 0; i--) {
		Step *s = &b.steps[i];
		s->hollow = own->hollow_share > 0 && s->kind == DO_DROP && throw_at(s->ink, 5, p->seed + 19) < own->hollow_share;
		pack_step(&packed, s, p);
	}
	Marbled *ink = arena_alloc(m->arena, sizeof *ink);
	*ink = (Marbled){.steps = packed.v, .count = packed.n, .unit = unit, .half = {(float)b.half.x, (float)b.half.y},
		.water = {p->colors[0].r / 255.0f, p->colors[0].g / 255.0f, p->colors[0].b / 255.0f}, .folds = {own->mirror & MIRROR_SIDES, (own->mirror & MIRROR_ENDS) != 0},
		.slid = (float)(own->sliced * b.half.x * 0.5), .slices = own->sliced == 0 ? 0 : (int)own->slice_count, .bleed = (float)(pow(own->bleed, 1.5) * 0.09),
		.rim = {(float)own->rim_strength, (float)(0.0015 + pow(own->rim_width, 1.6) * 0.09)},
		.relief = {(float)own->relief, (float)(0.0015 + pow(own->relief_width, 1.6) * 0.12)}, .light = {(float)cos(light), (float)sin(light)},
		.thinning = (float)own->thinning, .uneven = {(float)own->unevenness, (float)own->patch_size}, .seed = (int)(p->seed % 65536)};
	int work = 0;
	for (int i = 0; i < packed.n; i++) work += packed.v[i].n[0] != INK_PUSH;
	ink->is_long = work > LONG, ink->coarse = work > LONG * 5 ? 4 : work > LONG * 1.5 ? 2 : 1;
	return ink;
}

/* The sheet laid down in little jerks: a soft dark fold where it stopped each time. */
static void add_folds(Maker *m) {
	const Marbling *own = &m->p->marbling;
	const int count = (int)own->fold_count;
	const double turn = (m->p->angle + 90) / 180 * M_PI, wide = 1.0 / count;
	const Vec way = heading(turn);
	const double reach = (fabs(way.x) * m->w + fabs(way.y) * m->h) / 2;
	Stop *stops = arena_alloc(m->arena, (size_t)count * 3 * sizeof *stops);
	for (int i = 0; i < count; i++) {
		const double strong = own->fold_strength * (0.3 + 0.35 * throw_at(i, 9, m->p->seed));
		const double shares[3] = {strong, 0, strong * 0.12}, from[3] = {0, 0.55, 0.98};
		for (int k = 0; k < 3; k++) stops[i * 3 + k] = (Stop){i * wide + wide * from[k], {0x1a, 0x10, 0x20, (uint8_t)js_round(clamp(shares[k], 0, 1) * 255)}};
	}
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*paint = (Paint){.from = {m->w / 2 - way.x * reach, m->h / 2 - way.y * reach}, .to = {m->w / 2 + way.x * reach, m->h / 2 + way.y * reach}, .stops = stops,
		.count = count * 3};
	Item *all = add_item(m, I_FILL, (Rgba){0});
	polys_add(m->arena, &all->shape, (Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4);
	all->paint = paint;
}

void add_marbling(Maker *m) {
	const Marbling *own = &m->p->marbling;
	const bool is_dark = color_lightness(m->p->colors[0]) < 0.5;
	add_backdrop(m);
	Item *sheet = add_item(m, I_INK, m->p->colors[0]);
	sheet->ink = marbled_of(m);
	sheet->center = (Vec){m->w / 2, m->h / 2}, sheet->turned = (Vec){1, 0};
	if (own->fold_strength > 0) add_folds(m);
	if (own->grain_strength > 0) add_grain(m, is_dark ? (Rgba){255, 255, 255, 255} : (Rgba){0x2a, 0x1d, 0x14, 255}, own->grain_strength * 0.4, fmax(fmin(m->w, m->h) / 700, 1), 1,
		is_dark ? BLEND_ADD : BLEND_MULTIPLY);
}
