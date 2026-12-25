#include <string.h>

#include "botanical_parts.h"

/* How Botanical's plants stand at a moment, Linjal's patternPlantsMoved.ts: a breeze that bends what grew, and growing itself.
 * Neither changes what grows where, and a link can be of any moment of either. */

/* --- A breeze --- */

/* Which way it blows: across the picture and a little down. */
#define WIND (PI / 12)
/* How far a breeze at its strongest turns the end of a stem, a leaf and a flower, and how far it moves what has no root, as a
 * share of a leaf. */
#define STEM_TURN 0.42
#define LEAF_TURN 0.5
#define FLOWER_TURN 0.42
#define ENDLESS_REACH 0.3

/* The wave that crosses a picture that goes round and runs nearest to the wind, of the straight and the diagonal ones. */
static Vec wave_of(double w, double h) {
	Vec best = {0, 0};
	double least = INFINITY;
	for (int m = -1; m <= 1; m++) {
		for (int n = -1; n <= 1; n++) {
			const Vec way = {m / w, n / h};
			if ((!m && !n) || way.x * cos(WIND) + way.y * sin(WIND) < -1e-12) continue;
			const double off = fabs(mod(atan2(way.y, way.x) * 180 / PI - 15 + 90, 180) - 90);
			if (off < least - 1e-9) least = off, best = way;
		}
	}
	return best;
}

/* A gust as it passes a place: soon there, longer to go, and next to nothing until the next. */
static double gust_at(double turns) {
	const double at = TAU * turns;
	return exp(1.5 * (cos(at - 0.5 * (1 - cos(at))) - 1));
}

/* How hard it is at a place, `late` turns behind what it does to a stem's root there, now and at the start of a turn. At the
 * start it does nothing anywhere: the still picture is the one that grew, and it's bent from there. */
static void gusts(const Blown *b, Vec at, double late, double *now, double *before) {
	const double since = -(at.x * b->wave.x + at.y * b->wave.y) - late;
	*now = b->breeze * gust_at(b->shift + since);
	*before = b->breeze * gust_at(since);
}

static double push(const Blown *b, Vec at, double late) {
	double now, before;
	gusts(b, at, late, &now, &before);
	return now - before;
}

Blown garden_blown(Arena *arena, const Garden *garden, const Pattern *p, double w, double h, double size) {
	Blown b = {.garden = garden, .breeze = p->botanical.own[GARDEN_BREEZE], .shift = p->finish.flow_shift, .wave = wave_of(w, h)};
	b.is_still = b.breeze == 0 || fmod(b.shift, 1) == 0;
	b.wind = atan2(b.wave.y, b.wave.x);
	b.posed = arena_alloc(arena, (size_t)garden->stem_count * sizeof(Posed) + 1);
	for (int k = 0; k < garden->stem_count; k++) {
		const Stem *stem = garden->stems[k];
		const Places spots = stem->spots;
		double *turns = arena_alloc(arena, (size_t)spots.n * sizeof(double));
		b.posed[k] = (Posed){spots.v, turns};
		if (b.is_still) continue;
		const Places moved = {arena_alloc(arena, (size_t)spots.n * sizeof(Vec)), spots.n};
		b.posed[k].spots = moved.v;
		if (stem->is_endless) {
			/* It has no root to bend from: all of it gives, a little later further on. */
			for (int i = 0; i < spots.n; i++) {
				const double by = push(&b, spots.v[i], 0) * size * ENDLESS_REACH;
				moved.v[i] = (Vec){spots.v[i].x + by * cos(b.wind + 0.9), spots.v[i].y + by * sin(b.wind + 0.9)};
			}
			for (int i = 0; i < spots.n; i++) turns[i] = way_along(moved, i) - way_along(spots, i);
			continue;
		}
		const Posed *under = stem->parent ? &b.posed[stem->parent->number] : NULL;
		const double carried = under ? under->turns[stem->parent_spot] : 0;
		moved.v[0] = under ? under->spots[stem->parent_spot] : spots.v[0];
		/* A long one gives as far as a short one, so it turns less. */
		const double most = fmin(STEM_TURN, 1.7 * size / fmax(length_of_spots(spots), 1));
		for (int i = 0; i < spots.n; i++) {
			const double t = (double)i / (spots.n - 1);
			/* Across the wind it catches it whole, along it hardly at all; and its tip comes last. */
			turns[i] = carried + push(&b, spots.v[0], t * 0.1) * most * sin(b.wind - way_along(spots, i)) * pow(t, 1.2);
			if (!i) continue;
			const double dx = spots.v[i].x - spots.v[i - 1].x, dy = spots.v[i].y - spots.v[i - 1].y, c = cos(turns[i]), s = sin(turns[i]);
			moved.v[i] = (Vec){moved.v[i - 1].x + dx * c - dy * s, moved.v[i - 1].y + dx * s + dy * c};
		}
	}
	return b;
}

/* How far a thing has turned: with its stem, and on it by itself, a little out of step. A flower is heavy: it comes after its
 * stem, and nods. */
double blown_turn(const Blown *b, const Thing *thing) {
	const double carried = b->posed[thing->stem->number].turns[thing->spot];
	if (b->is_still) return carried;
	const bool is_leaf = thing->sort == ON_LEAVES;
	const double *throws = thing->throws, late = is_leaf ? 0.03 + throws[3] * 0.06 : 0.08 + throws[3] * 0.05, beat = throws[is_leaf ? 1 : 2];
	double now, before;
	gusts(b, thing->stem->spots.v[thing->spot], late, &now, &before);
	const double flutters = now * sin(TAU * ((is_leaf ? 3 : 2) * b->shift + beat)) - before * sin(TAU * beat);
	return carried + (now - before) * (is_leaf ? LEAF_TURN : FLOWER_TURN) * sin(b->wind - thing->heading) + flutters * (is_leaf ? 0.13 : 0.1);
}

/* --- Growing --- */

/* How long, in the plants' own time, a leaf takes to unfold, how much later than a leaf a bud comes, and how long it takes to
 * open once it does; and how large a flower is as the bud it opens from. */
#define UNFOLDING 0.4
#define BUDS_LATER 0.1
#define BLOOMING 0.5
#define BUD_SIZE 0.42

double garden_whole(const Garden *garden) {
	double most = 0;
	for (int i = 0; i < garden->stem_count; i++) most = fmax(most, garden->stems[i]->to);
	return most + UNFOLDING + BLOOMING;
}

int stem_grown(const Stem *stem, double growth, double whole, double stretches[2][2]) {
	/* Ever slower towards its end. */
	const double share = growth >= 1 ? 1 : sin(PI / 2 * clamp((growth * whole - stem->from) / (stem->to - stem->from), 0, 1));
	if (share <= 0) return 0;
	const double start = share < 1 ? (double)stem->entry / (stem->spots.n - 1) : 0;
	stretches[0][0] = start;
	stretches[0][1] = fmin(start + share, 1);
	if (start + share <= 1) return 1;
	/* One that goes round runs on from its other end, where its copy goes on. */
	stretches[1][0] = 0;
	stretches[1][1] = start + share - 1;
	return 2;
}

/* From 0 to 1 while `now` goes on so long from a time, slowly at both ends. */
static double eased_since(double now, double from, double takes) { return smooth_step(clamp((now - from) / takes, 0, 1)); }

double thing_grown(Thing *thing, double growth, double whole, double leaf[LEAF_OWN]) {
	if (growth >= 1) return 1;
	const Stem *stem = thing->stem;
	const double now = growth * whole;
	/* When the stem gets there, the other way round from how far it has got when. */
	const double born = lerp(stem->from, stem->to, asin(share_of_spot(stem, thing->spot)) / (PI / 2));
	if (thing->sort == ON_LEAVES) {
		const double size = eased_since(now, born, UNFOLDING), open = eased_since(size, 0.1, 0.9);
		const double off = thing->heading - way_along(stem->spots, thing->spot);
		thing->heading -= atan2(sin(off), cos(off)) * 0.7 * (1 - open);
		memcpy(leaf, thing->own, LEAF_OWN * sizeof(double));
		leaf[LEAF_WIDTH] *= lerp(0.4, 1, open);
		thing->own = leaf;
		return size;
	}
	const double bud = eased_since(now, born + BUDS_LATER, UNFOLDING);
	if (thing->sort != ON_FLOWERS) return bud;
	/* One after another, the last of them at the very end. */
	const double late = thing->throws[2], opens = fmax(whole - BLOOMING * (1 + late * 0.8), born + BUDS_LATER * 2);
	const double open = eased_since(now, opens, whole - late * BLOOMING * 0.3 - opens);
	thing->look = flower_opening(thing->look, open);
	return bud * lerp(BUD_SIZE, 1, open);
}

Places up_to(Arena *arena, Places spots, double share, double from) {
	const int last = spots.n - 1, first = (int)js_round(from * last);
	if (share >= 1) return (Places){spots.v + first, spots.n - first};
	const int whole = (int)fmin(floor(share * last), last - 1); /* a hair less than all of it can round to that */
	/* Where a stretch ends before the spot nearest to its start there's only its end. */
	const int count = whole >= first ? whole - first + 1 : 0;
	Places part = {arena_alloc(arena, (size_t)(count + 1) * sizeof(Vec)), count + 1};
	for (int i = 0; i < count; i++) part.v[i] = spots.v[first + i];
	part.v[count] = lerp_vec(spots.v[whole], spots.v[whole + 1], share * last - whole);
	return part;
}

Loop drawn_in(Arena *arena, Loop loop, Vec to, double by) {
	Loop near = {arena_alloc(arena, (size_t)loop.n * sizeof(Knot)), loop.n};
	for (int i = 0; i < loop.n; i++) {
		const Knot *k = &loop.v[i];
		near.v[i] = (Knot){{to.x + (k->at.x - to.x) * by, to.y + (k->at.y - to.y) * by}, {k->into.x * by, k->into.y * by}, {k->out.x * by, k->out.y * by},
			k->has_into, k->has_out};
	}
	return near;
}
