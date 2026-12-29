#include "folded_parts.h"

/* How a Folded's screens are dealt and folded, as Linjal's folded/foldedDeals.ts and plan.ts. */

typedef Rng *From;

static double pick_of_three(From by, double a, double b, double c) { return (const double[]){a, b, c}[pick_by(rng_next(by), 3)]; }

int folded_deal(const Pattern *p, double wide, FoldedScreen *out) {
	Rng rng = rng_make(p->seed * 5171.0 + 29);
	From by = &rng;
	FoldedScreen s = USUAL_SCREEN;
	int many = 1;
	switch ((enum FoldedStyle)p->variant) {
	case FOLDED_SCREEN:
		s.width = fmax(wide * throw_between(by, 0.7, 0.86), 0.8);
		s.height = throw_between(by, 0.5, 0.72);
		s.panel_count = throw_whole(by, 2, 5) * 2 + 1;
		s.depth = throw_between(by, 0.3, 0.75);
		s.overlap = throw_between(by, 0.55, 1);
		s.unevenness = throw_between(by, 0.3, 0.8);
		break;
	case FOLDED_ACCORDION: {
		s.width = fmax(wide * throw_between(by, 0.82, 1.2), 0.9);
		s.height = throw_between(by, 0.55, 0.9);
		s.panel_count = throw_whole(by, 14, 40);
		s.depth = throw_between(by, 0.6, 1);
		const double some = throw_between(by, 0.4, 1), more = throw_between(by, 0.6, 1);
		s.overlap = pick_of_three(by, 0, some, more);
		s.unevenness = throw_between(by, 0, 0.45);
		s.turn = throw_between(by, -24, 24);
		break;
	}
	case FOLDED_ROWS:
		many = (int)throw_whole(by, 3, 6);
		s.width = wide * 1.12;
		s.height = throw_between(by, 0.62, 0.95) / many;
		s.panel_count = fmin(js_round(throw_whole(by, 5, 11) * fmax(wide, 0.6)), MOST_PANELS); /* a screen can be very wide */
		s.depth = throw_between(by, 0.3, 0.9);
		s.overlap = throw_between(by, 0, 0.7);
		break;
	case FOLDED_CAROUSEL:
		s.fold = FOLD_RING;
		s.y = throw_between(by, 0.48, 0.54);
		s.width = throw_between(by, 0.95, 1.35);
		s.height = throw_between(by, 0.28, 0.5);
		s.panel_count = throw_whole(by, 5, 18) * 2;
		s.depth = throw_between(by, 0.1, 0.8);
		s.unevenness = throw_between(by, 0, 0.3);
		s.turn = throw_between(by, 0, 60);
		break;
	case FOLDED_SCROLL:
		s.fold = FOLD_SPIRAL;
		s.width = throw_between(by, 1, 1.5);
		s.height = throw_between(by, 0.26, 0.5);
		s.panel_count = throw_whole(by, 18, 60);
		s.depth = throw_between(by, 0, 0.35);
		s.overlap = throw_between(by, 0.1, 0.8);
		s.unevenness = throw_between(by, 0, 0.3);
		s.turn = throw_between(by, 0, 360);
		break;
	case FOLDED_BOOK:
		s.fold = FOLD_FAN;
		s.width = throw_between(by, 1, 1.5);
		s.height = throw_between(by, 0.4, 0.66);
		s.panel_count = throw_whole(by, 7, 22);
		s.depth = throw_between(by, 0.35, 1);
		s.unevenness = throw_between(by, 0, 0.6);
		s.turn = throw_between(by, 0, 360);
		break;
	case FOLDED_RIBBON:
		s.fold = FOLD_WAVE;
		s.width = fmax(wide * throw_between(by, 0.72, 1.2), 0.9);
		s.height = throw_between(by, 0.3, 0.62);
		s.panel_count = throw_whole(by, 50, 110);
		s.depth = throw_between(by, 0.55, 1);
		s.overlap = throw_between(by, 0, 0.8);
		s.turn = throw_between(by, -20, 20);
		break;
	case FOLDED_STAIRS:
		s.width = fmax(wide * throw_between(by, 0.75, 1), 0.8);
		s.height = throw_between(by, 0.26, 0.42);
		s.panel_count = throw_whole(by, 9, 22);
		s.depth = throw_between(by, 0.5, 1);
		s.overlap = throw_between(by, 0, 0.9);
		s.unevenness = throw_between(by, 0.1, 0.5);
		s.climb = rng_next(by) < 0.5 ? -1 : 1;
		s.climb *= throw_between(by, 0.08, 0.16);
		break;
	case FOLDED_TOWER:
		many = (int)throw_whole(by, 3, 6);
		s.fold = FOLD_RING, s.unevenness = 0;
		s.panel_count = throw_whole(by, 2, 5) * 2;
		s.height = 0.72 / many * 0.94;
		break;
	case FOLDED_VILLAGE:
		many = (int)throw_whole(by, 12, 34);
		s.fold = FOLD_RING, s.depth = 0;
		break;
	case FOLDED_CROSSING:
		many = (int)throw_whole(by, 2, 4);
		break;
	case FOLDED_MAZE:
		many = (int)throw_whole(by, 3, 6);
		s.fold = FOLD_RING;
		s.panel_count = throw_whole(by, 3, 9) * 2;
		s.depth = throw_between(by, 0, 0.6);
		s.height = throw_between(by, 0.14, 0.34);
		break;
	}
	const double step = p->variant == FOLDED_TOWER ? throw_between(by, 6, 24) : p->variant == FOLDED_MAZE ? throw_between(by, 0, 40) : 0;
	const double narrows = p->variant == FOLDED_TOWER ? throw_between(by, 0, 0.6) : 0;
	for (int i = 0; i < many; i++) {
		FoldedScreen *one = &out[i];
		*one = s;
		switch (p->variant) {
		case FOLDED_ROWS:
			one->y = (i + 0.5) / many;
			one->unevenness = throw_between(by, 0.1, 0.5);
			break;
		case FOLDED_TOWER:
			one->y = 0.5 + (0.5 - (i + 0.5) / many) * 0.78;
			one->width = 0.82 * (1 - (double)i / many * narrows);
			one->depth = throw_between(by, 0, 0.3);
			one->turn = i * step;
			break;
		case FOLDED_VILLAGE:
			one->x = throw_between(by, 0.02, 0.98);
			one->y = 0.1 + (i + throw_between(by, 0, 1)) / many * 0.86; /* from the back to the front */
			one->width = throw_between(by, 0.1, 0.3);
			one->height = throw_between(by, 0.06, 0.42);
			one->panel_count = throw_whole(by, 3, 8);
			one->unevenness = throw_between(by, 0, 0.3);
			one->turn = throw_between(by, 0, 90);
			break;
		case FOLDED_CROSSING:
			one->x = throw_between(by, 0.42, 0.58);
			one->y = throw_between(by, 0.42, 0.58);
			one->width = fmax(wide, 0.8) * throw_between(by, 0.7, 1.1);
			one->height = throw_between(by, 0.3, 0.62);
			one->panel_count = throw_whole(by, 3, 9);
			one->depth = throw_between(by, 0.2, 0.7);
			one->overlap = throw_between(by, 0, 0.5);
			one->unevenness = throw_between(by, 0.2, 0.7);
			one->turn = (double)i / many * 150 + throw_between(by, -20, 20);
			break;
		case FOLDED_MAZE:
			one->width = 1.5 * ((double)(i + 1) / many);
			one->height = s.height * (1 + throw_between(by, -0.3, 0.6));
			one->unevenness = throw_between(by, 0, 0.2);
			one->turn = i * step;
			break;
		}
	}
	return many;
}

int fillings_deal(const Pattern *p, Filling *out) {
	Rng rng = rng_make(p->seed * 733.0 + 5);
	From by = &rng;
	const int many = (int)throw_whole(by, 2, 4), shift = p->color_count > 2, colors = p->color_count > 1 ? p->color_count - 1 : 1;
	const int first = (int)THROW_OF(by, FILLING_UPRIGHTS, FILLING_UPRIGHTS, FILLING_LEVELS, FILLING_LEVELS, FILLING_DIAGONALS);
	for (int i = 0; i < many; i++) {
		Filling *one = &out[i];
		*one = USUAL_FILLING;
		one->kind = i == 0 || throw_chance(by, 0.35) ? first : throw_chance(by, 0.3) ? FILLING_NONE : FILLING_UPRIGHTS + pick_by(rng_next(by), 7);
		/* Too many empty ones, and there's hardly a picture. */
		one->share = one->kind == FILLING_NONE ? throw_between(by, 0.1, 0.45) : throw_between(by, 0.4, 1);
		one->color_number = 2 + (i + shift) % colors;
		const double fewer = throw_between(by, 0.5, 1), more = throw_between(by, 1, 2.2);
		one->closeness = (const double[]){1, 1, fewer, more}[pick_by(rng_next(by), 4)];
		one->thickness = pick_of_three(by, 1, 1, throw_between(by, 0.6, 1.8));
	}
	return many;
}

/* How far it's folded next to how it was laid out, where in its loop it is, and how far it opens and closes. */
typedef struct {
	double seed, folded, time, open_reach;
} How;

#define UPRIGHT (M_PI * 0.5) /* a panel that points straight at you, seen from its end */

/* Which way every panel of a wave heads: they're all as long. */
static void waved(const FoldedScreen *s, const How *how, Vec *heads) {
	for (int i = 0; i < s->panel_count; i++) {
		const double along = i / s->panel_count * (1.2 + s->overlap * 3) + how->time;
		heads[i] = (Vec){sin(along * TAU + how->seed) * s->depth * how->folded * UPRIGHT * 1.35, 1};
	}
}

/* Which way every panel of a zigzag heads (x) and how long it is (y): one forward, the next one back. */
static void zigzag(const FoldedScreen *s, const How *how, Vec *heads) {
	Rng rng = rng_make(how->seed);
	double last_rise = 0;
	for (int i = 0; i < s->panel_count; i++) {
		const double wide = rng_next(&rng) - 0.5, sharp = rng_next(&rng) - 0.5, phase = rng_next(&rng);
		const double opens = 1 + how->open_reach * (sin((how->time + phase) * TAU) - sin(phase * TAU));
		const double slope = (0.12 + s->depth * 0.72) * (1 + sharp * s->unevenness * 0.9), ahead = fmin(slope, UPRIGHT);
		/* The more it overlaps, the further past upright it turns back. */
		const double past = UPRIGHT * (1.1 + sharp * s->unevenness * 0.35) + s->overlap * 0.6, back = fmin(part_way(slope, past, s->overlap), M_PI * 0.92);
		const double by = fmax(how->folded * opens, 0), length = 1 + wide * s->unevenness * 1.5;
		if (i % 2 == 0) {
			heads[i] = (Vec){ahead * fmin(by, 1), length};
			last_rise = sin(ahead) * length;
			continue;
		}
		/* It goes as far back as the one before came forward, so the strip stays level; and folded further than it stands, it shuts against that. */
		const double level = last_rise / fmax(sin(back), 0.3);
		heads[i] = (Vec){-(by > 1 ? part_way(back, M_PI - ahead, fmin(by - 1, 1)) : back * by), part_way(length, between(level, 0.12, 1.6), s->overlap)};
	}
}

/* A strip that closes on itself or winds inward, its sides now out and now in. */
static int wound(const FoldedScreen *s, const How *how, Vec *spots) {
	Rng rng = rng_make(how->seed);
	const int many = (int)fmax(s->panel_count, 3);
	const bool is_spiral = s->fold == FOLD_SPIRAL;
	const double turns = is_spiral ? 1.4 + s->overlap * 3.2 : 1;
	for (int i = 0; i <= many; i++) {
		const double aside = rng_next(&rng) - 0.5, out = rng_next(&rng) - 0.5;
		const bool is_first = i == 0 || i == many;
		const double share = (i + (is_first ? 0 : aside * s->unevenness * 0.8)) / many, angle = (share * turns + how->time) * TAU;
		const double inward = i % 2 ? s->depth * 0.62 * how->folded : 0;
		const double far = (is_spiral ? part_way(1, 0.14, share) : 1) * (1 - fmin(inward, 0.92)) * (1 + (is_first ? 0 : out * s->unevenness * 0.4));
		spots[i] = (Vec){cos(angle) * far, sin(angle) * far};
	}
	return many;
}

static int laid_out(const FoldedScreen *s, const How *how, PlanPanel *out) {
	const int many = (int)s->panel_count;
	if (s->fold == FOLD_FAN) {
		Rng rng = rng_make(how->seed);
		const double reach = 0.12 + fmin(s->depth * how->folded, 1) * 0.88;
		for (int i = 0; i < many; i++) {
			const double aside = rng_next(&rng) - 0.5, wide = rng_next(&rng) - 0.5;
			const double angle = ((i + aside * s->unevenness) / many * reach + how->time) * TAU, far = 1 + wide * s->unevenness * 0.7;
			out[i] = (PlanPanel){{0, 0}, {cos(angle) * far, sin(angle) * far}, i * s->climb, far};
		}
		return many;
	}
	Vec spots[MOST_PANELS + 1], rest[MOST_PANELS + 1];
	if (s->fold == FOLD_RING || s->fold == FOLD_SPIRAL) {
		const int count = wound(s, how, spots);
		wound(s, &(How){how->seed, 1, 0, 0}, rest);
		for (int i = 0; i < count; i++)
			out[i] = (PlanPanel){spots[i], spots[i + 1], i * s->climb, js_hypot(rest[i + 1].x - rest[i].x, rest[i + 1].y - rest[i].y)};
		return count;
	}
	(s->fold == FOLD_WAVE ? waved : zigzag)(s, how, spots);
	Vec at = {0, 0};
	for (int i = 0; i < many; i++) {
		const Vec from = at;
		at = (Vec){at.x + cos(spots[i].x) * spots[i].y, at.y + sin(spots[i].x) * spots[i].y};
		out[i] = (PlanPanel){from, at, i * s->climb, spots[i].y};
	}
	return many;
}

static void spread_of(const PlanPanel *all, int count, Vec *least, Vec *most) {
	*least = (Vec){INFINITY, INFINITY}, *most = (Vec){-INFINITY, -INFINITY};
	for (int i = 0; i < count; i++) {
		least->x = fmin(least->x, fmin(all[i].from.x, all[i].to.x)), most->x = fmax(most->x, fmax(all[i].from.x, all[i].to.x));
		least->y = fmin(least->y, fmin(all[i].from.y, all[i].to.y)), most->y = fmax(most->y, fmax(all[i].from.y, all[i].to.y));
	}
}

int plan_of(const FoldedScreen *s, double seed, double folded, double time, double open_reach, PlanPanel out[MOST_PANELS]) {
	Vec least, most, middle = {0, 0};
	/* Panels are as long however far it's folded, so it's as wide as it's said to be only at rest. */
	double by = s->width / 2;
	const bool is_round = s->fold != FOLD_ZIGZAG && s->fold != FOLD_WAVE;
	if (!is_round) {
		const int count = laid_out(s, &(How){seed, 1, 0, open_reach}, out);
		spread_of(out, count, &least, &most);
		by = s->width / fmax(most.x - least.x, 0.05);
	}
	const int count = laid_out(s, &(How){seed, folded, time, open_reach}, out);
	if (!is_round) {
		spread_of(out, count, &least, &most);
		middle = (Vec){(least.x + most.x) / 2, (least.y + most.y) / 2};
	}
	const double turn = s->turn * M_PI / 180, c = cos(turn), sn = sin(turn), highest = (count - 1) * s->climb / 2;
	for (int i = 0; i < count; i++) {
		PlanPanel *one = &out[i];
		for (int k = 0; k < 2; k++) {
			Vec *at = k ? &one->to : &one->from;
			const double dx = (at->x - middle.x) * by, dz = (at->y - middle.y) * by;
			*at = (Vec){dx * c - dz * sn, dx * sn + dz * c};
		}
		one->lift = (one->lift - highest) * s->height, one->length *= by;
	}
	return count;
}
