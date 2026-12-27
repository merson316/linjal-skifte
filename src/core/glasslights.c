#include <string.h>

#include "own.h"
#include "scene_parts.h"

/* Linjal's Glass lights: dark pieces of glass lit along their rims, where the colours part as they do in soap film and glass. A rim is
 * so many fine rings of light, one inside the other, each in the colour and as strong as light is that far in, so nothing has to be
 * blurred. Along a ring the light falls off from the side it comes from, and shows again on the far side. */

typedef struct {
	double r, g, b;
} Light;

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double to_thousandth(double x) { return js_round(x * 1000) / 1000; }
static double square(double x) { return x * x; }
/* The remainder that's never below 0, to the last digit as Linjal has it. */
static double mod(double x, double by) { return fmod(fmod(x, by) + by, by); }

/* What there is on the way round, at each of so many places and between them. */
static double looked_up(const double *kept, int places, double way) {
	const double at = mod(way / TAU, 1) * places;
	const int before = (int)at;
	return kept[before] + (kept[before + 1] - kept[before]) * (at - before);
}

/* --- The outlines: how far out a rim is, by the way from the middle, and 1 for a round one --- */

enum { OUTLINE_PLACES = 720, TRACED = 2 * OUTLINE_PLACES };

/* Straight sides between corners that far out in turn, the first of them pointing up. */
static double straight(double way, int sides, double odd) {
	const double slice = TAU / sides, at = mod(way + TAU / 4, TAU);
	const int side = (int)(at / slice);
	const double from = at - side * slice, a = side % 2 ? odd : 1, b = side % 2 ? 1 : odd;
	return a * b * sin(slice) / (a * sin(from) + b * sin(slice - from));
}

/* A heart or a drop is drawn as a line round the middle, met on the way out from it. */
static void trace(Arena *arena, enum GlassShape shape, double *out) {
	Vec *met = arena_alloc(arena, TRACED * sizeof *met); /* which way, and how far */
	for (int i = 0; i < TRACED; i++) {
		const double t = (double)i / TRACED * TAU, s = sin(t);
		const Vec at = shape == GLASS_HEART ? (Vec){16 * s * s * s, -(13 * cos(t) - 5 * cos(2 * t) - 2 * cos(3 * t) - cos(4 * t)) - 1} :
			(Vec){s * pow(sin(t / 2), 1.5) * 1.05, -cos(t) * 1.25 - 0.3};
		const Vec one = {mod(atan2(at.y, at.x), TAU), hypot(at.x, at.y)};
		int place = i;
		for (; place > 0 && met[place - 1].x > one.x; place--) met[place] = met[place - 1];
		met[place] = one;
	}
	for (int i = 0, next = 0; i < OUTLINE_PLACES; i++) {
		const double at = (double)i / OUTLINE_PLACES * TAU;
		while (next < TRACED && met[next].x <= at) next++;
		const Vec b = met[next % TRACED], a = met[(next + TRACED - 1) % TRACED];
		const double between = mod(b.x - a.x, TAU);
		out[i] = between == 0 ? b.y : a.y + (b.y - a.y) * mod(at - a.x, TAU) / between;
	}
}

/* An outline at every place, its corners rounded, and as large to look at as a round one. */
static double *outline_of(Arena *arena, enum GlassShape shape) {
	static const uint8_t ROUND[GLASS_SHAPES] = {0, 11, 9, 7, 4, 11, 3, 0}; /* in degrees of the way round */
	double sharp[OUTLINE_PLACES], *soft = arena_alloc(arena, (OUTLINE_PLACES + 1) * sizeof *soft);
	if (shape == GLASS_HEART || shape == GLASS_DROP) trace(arena, shape, sharp);
	else
		for (int i = 0; i < OUTLINE_PLACES; i++) {
			const double way = (double)i / OUTLINE_PLACES * TAU;
			sharp[i] = shape == GLASS_TRIANGLE ? straight(way, 3, 1) : shape == GLASS_SQUARE ? straight(way + TAU / 8, 4, 1) :
				shape == GLASS_STAR ? straight(way, 10, 0.52) : shape == GLASS_FLOWER ? 0.62 + 0.38 * sqrt(fabs(cos((way + TAU / 4) * 3))) :
				shape == GLASS_BLOB ? 1 + 0.13 * cos(way * 2 + 0.8) + 0.1 * cos(way * 3 + 2.1) + 0.05 * cos(way * 5 + 4) : 1;
		}
	const int reach = ROUND[shape] * OUTLINE_PLACES / 360;
	double area = 0;
	for (int i = 0; i < OUTLINE_PLACES; i++) {
		double sum = 0, all = 0;
		for (int k = -reach; k <= reach; k++) {
			const double weight = 1 + cos((double)k / (reach + 1) * M_PI);
			sum += weight * sharp[(i + k + OUTLINE_PLACES) % OUTLINE_PLACES];
			all += weight;
		}
		soft[i] = sum / all;
		area += soft[i] * soft[i];
	}
	for (int i = 0; i < OUTLINE_PLACES; i++) soft[i] /= sqrt(area / OUTLINE_PLACES);
	soft[OUTLINE_PLACES] = soft[0];
	return soft;
}

/* Where on the way round an outline needs its points: as many for how far it goes as for how much it bends, so that a tip has plenty and
 * a straight side few. */
static void point_ways(const double *outline, double *ways, int count) {
	Vec steps[OUTLINE_PLACES + 1];
	double gone[OUTLINE_PLACES], bends[OUTLINE_PLACES], all_gone = 0, all_bends = 0, sum = 0;
	for (int i = 0; i <= OUTLINE_PLACES; i++) {
		const double a = (double)i / OUTLINE_PLACES * TAU, b = (double)(i + 1) / OUTLINE_PLACES * TAU;
		const double from = outline[i % OUTLINE_PLACES], to = outline[(i + 1) % OUTLINE_PLACES];
		steps[i] = (Vec){cos(b) * to - cos(a) * from, sin(b) * to - sin(a) * from};
	}
	for (int i = 0; i < OUTLINE_PLACES; i++) {
		const Vec a = steps[i], b = steps[i + 1];
		all_gone += gone[i] = hypot(a.x, a.y);
		all_bends += bends[i] = fabs(atan2(a.x * b.y - a.y * b.x, a.x * b.x + a.y * b.y));
	}
	int made = 0;
	for (int i = 0; i < OUTLINE_PLACES; i++) {
		const double more = (gone[i] / all_gone + bends[i] / all_bends) / 2;
		for (; made < count && (double)made / count < sum + more; made++) ways[made] = (i + ((double)made / count - sum) / more) / OUTLINE_PLACES * TAU;
		sum += more;
	}
	/* The last digits can leave the last one out. */
	for (; made < count; made++) ways[made] = TAU;
}

/* --- The pieces that the seed lays out for each style --- */

enum { ROLLS = 24 };

/* The page, in its shorter sides from its middle, and what's been thrown for each piece: numbers of its own, so that one more moves none
 * of the others. */
typedef struct {
	double shorter, wide, tall;
	Vec half;
	int most;
	double thrown[MOST_GLASS_PIECES][ROLLS];
} Table;

static GlassPiece placed(const Table *t, double x, double y, double size) {
	GlassPiece one = USUAL_GLASS_PIECE;
	one.x = to_thousandth(0.5 + x * t->shorter / t->wide);
	one.y = to_thousandth(0.5 + y * t->shorter / t->tall);
	one.size = to_thousandth(size);
	return one;
}

/* The rest strewn where they touch none before them, each smaller than the last. */
static void strew(const Table *t, enum GlassLayout layout, GlassPiece *all) {
	for (int i = 1; i < t->most; i++) {
		const double *rolls = t->thrown[i], less = pow(0.94, i);
		const double size = layout == GLASS_PLANET ? 0.05 + 0.16 * square(rolls[0]) * less :
			layout == GLASS_LOOSE && i == 1 ? 0.24 + rolls[0] * 0.14 : 0.05 + 0.24 * pow(rolls[0], 1.6) * less;
		Vec best = {0, 0};
		double room = -INFINITY;
		for (int k = 0; k < 10; k++) {
			const Vec at = {(rolls[2 * k + 1] * 2 - 1) * t->half.x * 0.94, (rolls[2 * k + 2] * 2 - 1) * t->half.y * 0.94};
			double free = 0.12;
			for (int n = 0; n < i; n++) {
				const double x = (all[n].x - 0.5) * t->wide / t->shorter, y = (all[n].y - 0.5) * t->tall / t->shorter;
				free = fmin(free, hypot(at.x - x, at.y - y) - (all[n].size + size) / 2);
			}
			if (free > room) best = at, room = free;
		}
		all[i] = placed(t, best.x, best.y, size);
	}
}

/* Pressed together, each against the ones before it: where it fits the nearest to the middle. */
static void froth(const Table *t, GlassPiece *all) {
	Vec at[MOST_GLASS_PIECES];
	double sizes[MOST_GLASS_PIECES];
	for (int i = 0; i < t->most; i++) {
		const double *rolls = t->thrown[i];
		sizes[i] = i ? 0.12 + 0.26 * pow(rolls[0], 1.3) : 0.42;
		at[i] = i ? (Vec){0, 0} : (Vec){(rolls[1] - 0.5) * 0.3, (rolls[2] - 0.5) * 0.2};
		double closest = INFINITY;
		for (int k = 0; k < i * 24; k++) {
			const int by = k / 24;
			const double way = (k % 24 + rolls[3]) / 24 * TAU, away = (sizes[by] + sizes[i]) * 0.485;
			const Vec here = {at[by].x + cos(way) * away, at[by].y + sin(way) * away};
			bool fits = true;
			for (int n = 0; n < i && fits; n++) fits = hypot(here.x - at[n].x, here.y - at[n].y) > (sizes[n] + sizes[i]) * 0.48;
			const double far = hypot(here.x / fmax(t->half.x, 0.5), here.y / t->half.y);
			if (fits && far < closest) at[i] = here, closest = far;
		}
		all[i] = placed(t, at[i].x, at[i].y, sizes[i]);
	}
}

static int deal_pieces(const Maker *m, GlassPiece *all) {
	const Pattern *p = m->p;
	const double shorter = fmin(m->w, m->h);
	Table t = {.shorter = shorter, .wide = m->w, .tall = m->h, .half = {m->w / shorter / 2, m->h / shorter / 2},
		.most = p->count < MOST_GLASS_PIECES ? p->count : MOST_GLASS_PIECES};
	for (int i = 0; i < MOST_GLASS_PIECES; i++) {
		Rng rng = rng_make((double)p->seed * 7919 + i * 131 + 5);
		for (int k = 0; k < ROLLS; k++) t.thrown[i][k] = rng_next(&rng);
	}
	const double *first = t.thrown[0], side = first[0] < 0.5 ? -1 : 1;
	const enum GlassLayout layout = p->variant;
	switch (layout) {
	case GLASS_NESTED: {
		/* Each inside the last, their rims together at one side. */
		double size = 0.92, x = 0, y = 0;
		for (int i = 0; i < t.most; i++) {
			all[i] = placed(&t, x, y, size);
			all[i].rim = 0.8;
			const double next = size * (0.66 + t.thrown[i][1] * 0.18), way = first[2] * TAU + i * 0.35, step = (size - next) / 2 * 0.86;
			x += cos(way) * step, y += sin(way) * step, size = next;
		}
		break;
	}
	case GLASS_FROTH: froth(&t, all); break;
	case GLASS_STRING: {
		/* One after another along a bow, growing on the way. */
		const double spread = t.half.x * 0.86, rise = (0.12 + first[1] * 0.2) * side;
		for (int i = 0; i < t.most; i++) {
			const double along = t.most == 1 ? 0.5 : (double)i / (t.most - 1);
			all[i] = placed(&t, spread * (2 * pow(along, 0.8) - 1) * 0.92, rise * cos(along * M_PI * 1.15) * 1.3,
				(0.18 + 0.82 * along) * fmin(0.62, 2.6 * spread / t.most));
		}
		break;
	}
	case GLASS_HORIZON: {
		/* One far larger than the picture, of which only the side shows, and small ones by it. */
		const double size = 2.1 + first[1] * 0.7;
		all[0] = placed(&t, side * (t.half.x + size * 0.24), (first[2] - 0.5) * 0.7, size);
		all[0].rim = 1.5, all[0].angle = side > 0 ? 180 : 0, all[0].strength = 0.9;
		strew(&t, layout, all);
		break;
	}
	case GLASS_PLANET:
		/* One that glows through and through, and its moons. */
		all[0] = placed(&t, side * t.half.x * 0.28, (first[1] - 0.5) * 0.16, 0.74);
		all[0].film = 0.62, all[0].rim = 0.8;
		strew(&t, layout, all);
		break;
	default:
		all[0] = placed(&t, side * t.half.x * 0.3, (first[1] - 0.5) * 0.24, 0.62 + first[2] * 0.18);
		strew(&t, layout, all);
	}
	for (int i = 0; i < t.most; i++) {
		const double *rolls = t.thrown[i], lean = js_round((rolls[22] - 0.5) * 80);
		if (i) all[i].color_shift = to_thousandth(rolls[21]), all[i].angle = lean;
		if (i && layout != GLASS_NESTED) all[i].turn = lean;
		if (i && rolls[23] < 0.25) all[i].pace = -1;
		if (layout == GLASS_NESTED) all[i].angle = i * 24;
		if (layout == GLASS_STRING) all[i].angle = i * 14;
	}
	return t.most;
}

/* --- Light on its way round a piece --- */

enum { PLACES = 360, UNEVEN = 16, MOST_WAVES = 14, MOST_GLEAMS = 3 + MOST_GLASS_ECHOES + 3, RING_STOPS = 72, MOST_RINGS = 512 };

/* A line of light round a piece: how far in from the rim, in radii, and how much further on one side than on the other; how wide, how far
 * its light runs inward past that, in widths, and how far off it can still be seen. Then how bright it is on its way round, and which of
 * the colours there are the most of, as shares of the way round them. */
typedef struct {
	double deep, leans, towards, wide, soft, reach;
	double much[PLACES + 1], tint[PLACES + 1];
} Gleam;

/* Light that comes and goes on the way round, from waves whose places and heights are thrown: about 0 to 1. */
typedef struct {
	int count;
	double at[MOST_WAVES], much[MOST_WAVES], all;
} Waves;

typedef struct {
	const GlassPiece *own;
	const double *outline;
	double turn, from, film;
	bool is_round;
	int gleam_count;
	Gleam gleams[MOST_GLEAMS];
	double lit[PLACES + 1], clouds[2][PLACES + 1], cloud_tint[PLACES + 1];
} Piece;

typedef struct {
	Maker *m;
	const GlassLights *own;
	bool is_light;
	enum Blend blend;
	double strength;
	int count;
	Light lights[MOST_COLORS];
	double shares[PLACES + 1]; /* how much there is of a colour, by how far round the colours it is from where they start */
	const double *outlines[GLASS_SHAPES];
} Glass;

static Waves waves_of(Rng *rng, int count) {
	Waves w = {.count = count};
	for (int i = 0; i < count; i++) {
		w.at[i] = rng_next(rng) * TAU;
		w.much[i] = (0.4 + rng_next(rng)) / pow(i + 1.5, 0.45);
		w.all += square(w.much[i]) / 2;
	}
	w.all = sqrt(w.all);
	return w;
}

static double wave_at(const Waves *w, double way) {
	double sum = 0;
	for (int i = 0; i < w->count; i++) sum += w->much[i] * cos(way * (i + 1) + w->at[i]);
	return 0.5 + sum / (w->all * 4.4);
}

static void look_up_waves(Rng *rng, int count, double *kept) {
	const Waves w = waves_of(rng, count);
	for (int i = 0; i <= PLACES; i++) kept[i] = wave_at(&w, (double)i / PLACES * TAU);
}

/* Light comes from one side, and is seen again on the far one, where glass gathers it. */
static double lit_at(const GlassLights *g, double way, double from) {
	const double narrow = 0.6 + (1 - g->lit_share) * 9;
	return pow((1 + cos(way - from)) / 2, narrow) + 0.6 * pow((1 - cos(way - from - 0.35)) / 2, narrow * 1.6) + pow(g->lit_share, 3) * 0.6;
}

/* Everything that goes round a piece, worked out once: every ring asks for it. */
static void light_piece(const Glass *glass, const GlassPiece *own, Piece *piece, const double *rolls, Rng *rng, double flow) {
	const GlassLights *g = glass->own;
	const double rim = clamp(g->rim_width * own->rim, 0.02, 1), from = piece->from;
	/* Finer on a large one, whose own light is large enough. */
	const double fine = pow(fmin(1, 0.4 / (own->size * g->scale)), 0.7);
	const int echoes = (int)g->echo_count, sparks = g->spark_amount > 0 ? 3 : 0;
	Waves uneven[UNEVEN];
	for (int i = 0; i < UNEVEN; i++) uneven[i] = waves_of(rng, i % 4 == 3 ? 14 : 9);
	piece->gleam_count = 3 + echoes + sparks;
	for (int i = 0; i < piece->gleam_count; i++) {
		Gleam *one = &piece->gleams[i];
		const int e = i - 3, k = i - 3 - echoes, throw = k < 0 ? i : 11 + k; /* an echo, or a sliver of light that got past the rim */
		double sharp = 2.2;
		if (i == 0) {
			sharp = 2.4;
			*one = (Gleam){.deep = 0.004, .towards = from, .wide = 0.0065, .soft = 3};
		} else if (i == 1) {
			sharp = 3;
			*one = (Gleam){.deep = 0.05 * (0.4 + rim * 1.4), .leans = g->lopsided * 0.8, .towards = from, .wide = 0.016 + rim * 0.03, .soft = 1.6};
		} else if (i == 2) {
			sharp = 2;
			*one = (Gleam){.towards = from, .wide = 0.012, .soft = 6 + rim * 26};
		} else if (k < 0) {
			*one = (Gleam){.deep = (0.12 + fmod(e * 0.618 + rolls[3] * 0.5, 1) * 0.42) * (0.4 + rim * 1.1),
				.leans = g->lopsided * (0.7 + rolls[12 + e] * 0.25), .towards = from + (rolls[4 + e] - 0.5) * 2.2 + e % 2 * M_PI,
				.wide = (0.008 + square(rolls[20 + e]) * 0.045) * (0.6 + rim), .soft = 1.4};
		} else {
			sharp = 13 - g->spark_amount * 8;
			*one = (Gleam){.deep = -(0.045 + k * 0.09 + rolls[28 + k] * 0.06) * fine, .leans = 0.5 * (rolls[32 + k] - 0.5),
				.towards = rolls[24 + k] * TAU, .wide = (0.006 + rolls[36 + k] * 0.014) * fine, .soft = 1.2};
		}
		one->reach = one->wide * (one->soft * 5 + 3) + g->split * 0.1;
		/* What glints runs round as it flows, some of it each way. */
		const int hue = throw + 5;
		const double glints = flow * (throw % 3 == 1 ? 1 : -2 + throw % 2 * 3), turns = flow * (hue % 3 == 1 ? 1 : -2 + hue % 2 * 3);
		for (int at = 0; at <= PLACES; at++) {
			const double way = (double)at / PLACES * TAU;
			const double shine = pow(clamp(wave_at(&uneven[throw % UNEVEN], way - glints) * 1.35, 0, 1.4), sharp);
			one->much[at] = i == 0 ? 0.07 + lit_at(g, way, from) * (0.3 + 2 * shine) : i == 1 ? lit_at(g, way + 0.7, from) * 1.05 * shine + 0.02 :
				i == 2 ? 0.03 + lit_at(g, way, from) * 0.42 * shine :
				k < 0 ? g->echo_strength * (0.05 + 1.2 * shine * (0.15 + square((1 + cos(way - one->towards - M_PI)) / 2))) :
				shine * g->spark_amount * (1.7 - k * 0.4);
			one->tint[at] = own->color_shift + rolls[throw] + g->film_bands * (wave_at(&uneven[hue % UNEVEN], way - turns) - 0.5);
		}
	}
	look_up_waves(rng, 4, piece->clouds[0]);
	look_up_waves(rng, 5, piece->clouds[1]);
	look_up_waves(rng, 3, piece->cloud_tint);
	for (int i = 0; i <= PLACES; i++) piece->lit[i] = lit_at(g, (double)i / PLACES * TAU, from);
}

/* --- Its rings --- */

static void add_light(const Glass *glass, Light *sum, double tint, double much, int k) {
	const double own = looked_up(glass->shares, PLACES, tint * TAU + (double)k / glass->count * TAU) * much;
	const Light light = glass->lights[k];
	sum->r += light.r * own, sum->g += light.g * own, sum->b += light.b * own;
}

/* The light that far out from the middle, 1 being the rim, and that way round. */
static Light light_at(const Glass *glass, const Piece *piece, double out, double asked) {
	const GlassLights *g = glass->own;
	const double way = asked + g->swirl / 360 * TAU * (1 - out), shift = piece->own->color_shift;
	const int n = glass->count;
	Light sum = {0};
	for (int i = 0; i < piece->gleam_count; i++) {
		const Gleam *gleam = &piece->gleams[i];
		const double there = looked_up(gleam->much, PLACES, way);
		if (there < 0.004) continue;
		const double at = 1 - gleam->deep * (1 + gleam->leans * cos(way - gleam->towards));
		if (fabs(out - at) > gleam->reach) continue;
		const double tint = looked_up(gleam->tint, PLACES, way);
		for (int k = 0; k < n; k++) {
			/* Each colour bends by another amount, so a line of light opens into its colours. */
			const double aside = n < 2 ? 0 : ((double)k / (n - 1) - 0.5) * g->split * (0.035 + gleam->wide * 1.6);
			const double far = (out - at + aside) / gleam->wide, bump = exp(-square(far));
			add_light(glass, &sum, tint, there * (far > 0 ? bump : 0.6 * bump + 0.4 * exp(far / gleam->soft)), k);
		}
	}
	if (g->glow > 0) {
		const double spread = exp(-fabs(out - 1) / 0.11) * g->glow * 0.34 * (looked_up(piece->lit, PLACES, way) + 0.08);
		for (int k = 0; k < n; k++) add_light(glass, &sum, shift + 0.2, spread, k);
	}
	if (piece->film > 0 && out < 1) {
		/* A film seen edge on is thicker, so it glows most at the rim. */
		const double edge = 0.32 + 0.68 * pow(out, 5);
		const double cloud = looked_up(piece->clouds[0], PLACES, way + out * 1.4) * 0.6 + looked_up(piece->clouds[1], PLACES, way) * 0.4;
		const double patchy = 0.25 + 1.5 * pow(clamp(lerp(0.55, cloud, pow(out, 1.5)), 0, 1), 1.7);
		const double towards = 0.35 + 0.65 * pow((1 + out * cos(way - piece->from)) / 2, 1.4);
		const double tint = shift + lerp(0.5, looked_up(piece->cloud_tint, PLACES, way + out), out) * (0.6 + g->film_bands * 0.5) + out * 0.5;
		for (int k = 0; k < n; k++) add_light(glass, &sum, tint, piece->film * edge * patchy * towards * 0.62, k);
	}
	return sum;
}

/* Light as a colour and how strong it is: more than there's room for burns towards white. */
static Rgba color_of(Light light, bool is_light) {
	const double most = fmax(light.r, fmax(light.g, light.b)), over = fmax(most - 1, 0) * (is_light ? 0.3 : 0.12);
	if (most <= 0.002) return (Rgba){0, 0, 0, 0};
	return (Rgba){(uint8_t)js_round(clamp(light.r / most + over, 0, 1) * 255), (uint8_t)js_round(clamp(light.g / most + over, 0, 1) * 255),
		(uint8_t)js_round(clamp(light.b / most + over, 0, 1) * 255), (uint8_t)js_round(fmin(most, 1) * 255)};
}

/* Whether light can come that far out at any time. */
static bool is_reached(const Glass *glass, const Piece *piece, double out) {
	if (glass->own->glow > 0 || (piece->film > 0 && out < 1)) return true;
	for (int i = 0; i < piece->gleam_count; i++) {
		const Gleam *one = &piece->gleams[i];
		if (fabs(out - 1 + one->deep) < one->reach + fabs(one->deep * one->leans)) return true;
	}
	return false;
}

/* A piece as it's drawn once: where, how large, how faint, and how its outline goes from the middle, as far as `size` says. */
typedef struct {
	Vec at;
	double size, faded, step;
	Vec *rim;
	int points;
} Drawing;

static Vec fixed_at(const Drawing *d, Vec by, double far) { return (Vec){to_thousandth(d->at.x + by.x * far), to_thousandth(d->at.y + by.y * far)}; }

/* Its rim, bent as the pattern bends it: four curves of a round one, and a line through places of any other. */
static void find_rim(const Glass *glass, const Piece *piece, Drawing *d) {
	enum { MOST_POINTS = 128 };
	const GlassLights *g = glass->own;
	const double across = exp(g->squash * 0.55), down = exp(-g->squash * 0.55), s = sin(piece->turn), c = cos(piece->turn), slice = TAU / g->corner_count;
	const int corners = (int)g->corner_count;
	double ways[MOST_POINTS];
	int count = (int)js_round(clamp(4 * sqrt(d->size), 36, 120));
	/* Cut to straight sides, the corners are its own and fall on points spread evenly. */
	if (g->angularity > 0) count = (count + corners - 1) / corners * corners;
	else if (!piece->is_round) point_ways(piece->outline, ways, count);
	d->points = piece->is_round ? 12 : count;
	d->rim = arena_alloc(glass->m->arena, (size_t)d->points * sizeof(Vec));
	for (int i = 0; i < d->points; i++) {
		double x, y;
		if (piece->is_round) {
			/* Where each curve starts, and then its two handles, from its two ends. */
			const double way = i / 3 / 4.0 * TAU, next = way + TAU / 4;
			x = i % 3 == 0 ? cos(way) : i % 3 == 1 ? -sin(way) * QUARTER : sin(next) * QUARTER;
			y = i % 3 == 0 ? sin(way) : i % 3 == 1 ? cos(way) * QUARTER : -cos(next) * QUARTER;
		} else {
			const double way = g->angularity > 0 ? (double)i / count * TAU : ways[i], from = mod(way, slice) - slice / 2;
			const double flat = cos(slice / 2) / cos(from) * (1 + 0.32 / (g->corner_count - 1.4));
			const double out = lerp(looked_up(piece->outline, OUTLINE_PLACES, way), flat, g->angularity) * (1 + g->wobble_depth * sin(way * g->wobble_count + 0.6));
			x = cos(way) * out, y = sin(way) * out;
		}
		d->rim[i] = (Vec){x * across * c - y * down * s, x * across * s + y * down * c};
	}
}

static void add_ring(const Glass *glass, const Piece *piece, const Drawing *d, double out, double before, double after) {
	Maker *m = glass->m;
	Stop *stops = arena_alloc(m->arena, (RING_STOPS + 1) * sizeof *stops);
	const double much = 0.5 * d->faded * glass->strength;
	for (int i = 0; i < RING_STOPS; i++) {
		const Light light = light_at(glass, piece, out, (double)i / RING_STOPS * TAU);
		stops[i] = (Stop){js_round((double)i / RING_STOPS * 1e5) / 1e5, color_of((Light){light.r * much, light.g * much, light.b * much}, glass->is_light)};
	}
	stops[RING_STOPS] = (Stop){1, stops[0].color};
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*paint = (Paint){.from = d->at, .to = {d->at.x + 1, d->at.y}, .radius = -1, .stops = stops, .count = RING_STOPS + 1};
	const double thick = to_thousandth(clamp((after - before) * d->size, 0.4, 200)), along = d->size * (before + after) / 2;
	if (piece->is_round) {
		Path path = {0};
		for (int i = 0; i < 12; i += 3) {
			const Vec a = fixed_at(d, d->rim[i], along), b = fixed_at(d, d->rim[(i + 3) % 12], along), *by = &d->rim[i];
			path_curve(m, &path, a, (Vec){a.x + by[1].x * along, a.y + by[1].y * along}, (Vec){b.x + by[2].x * along, b.y + by[2].y * along}, b);
		}
		Item *line = add_item(m, I_LINE, (Rgba){0});
		Chain *chain = arena_alloc(m->arena, sizeof *chain);
		*chain = (Chain){path.p, path.n, true};
		line->chains = chain, line->chain_count = 1;
		line->width = thick, line->cap = CAP_ROUND, line->blend = glass->blend, line->paint = paint;
		return;
	}
	/* The area between two sizes of it, out round the one and back round the other: a line of one width would leave a comb at a star's tips,
	 * where the rings lie further apart than along its sides. */
	const double inner = before > 0 ? along - thick / 2 : 0, outer = along + thick / 2;
	const int loop = d->points + 1, count = inner > 0 ? loop * 2 : d->points;
	Vec *p = arena_alloc(m->arena, (size_t)count * sizeof *p);
	for (int i = 0; i < count; i++) p[i] = i < loop ? fixed_at(d, d->rim[i % d->points], outer) : fixed_at(d, d->rim[(count - 1 - i) % d->points], inner);
	Item *ring = arena_alloc(m->arena, sizeof *ring);
	*ring = (Item){.type = I_FILL, .opacity = 1, .paint = paint};
	ring->shape.v = arena_alloc(m->arena, sizeof(Poly));
	ring->shape.v[0] = (Poly){p, count};
	ring->shape.n = 1;
	add_blended(m, ring, glass->blend);
}

/* How far it is to the next ring, that far from the rim: closest there, where the light changes fastest, and never so wide that the rings
 * can be told apart. */
static double next_ring(const Drawing *d, double away) {
	return fmin(fmax(0.004 * d->step + away * 0.085 * d->step, 1.3 * d->step / d->size), fmax(0.004, 8 * d->step / d->size));
}

static void draw_piece(const Glass *glass, const Piece *piece, Drawing d) {
	const GlassLights *g = glass->own;
	const bool is_filled = piece->film > 0;
	const double inmost = is_filled ? 0.02 : 0.25, outmost = g->glow > 0 ? 1.5 : g->spark_amount > 0 ? 1.32 : 1.03;
	double places[MOST_RINGS + 2];
	int first = MOST_RINGS / 2 + 1, last = first;
	places[first] = 1;
	for (double out = 1 - next_ring(&d, 0); out > inmost && first > 1; out -= next_ring(&d, 1 - out)) places[--first] = out;
	for (double out = 1 + next_ring(&d, 0); out < outmost && last < MOST_RINGS; out += next_ring(&d, out - 1)) places[++last] = out;
	find_rim(glass, piece, &d);
	/* Each reaches from the one before it to the one after, so that they run together: every place is under two of them, the very middle
	 * too. */
	if (is_filled) add_ring(glass, piece, &d, places[first], 0, places[first]);
	places[first - 1] = is_filled ? 0 : places[first] - next_ring(&d, 1 - places[first]);
	places[last + 1] = places[last] + next_ring(&d, places[last] - 1);
	for (int i = first; i <= last; i++)
		if (is_reached(glass, piece, places[i])) add_ring(glass, piece, &d, places[i], places[i - 1], places[i + 1]);
}

static void add_piece(Glass *glass, const GlassPiece *own, int place, Piece *piece) {
	const Maker *m = glass->m;
	const Pattern *p = m->p;
	const GlassLights *g = glass->own;
	Rng rng = rng_make(floor(place * 1e9) + (double)p->seed * 977);
	double rolls[40];
	for (int i = 0; i < 40; i++) rolls[i] = rng_next(&rng);
	const double radius = own->size * g->scale * fmin(m->w, m->h) / 2, flow = p->finish.flow_shift * own->pace * TAU;
	const double bob = g->drift * radius * 0.3, phase = rolls[0] * TAU;
	const Vec middle = {own->x * m->w + (cos(flow + phase) - cos(phase)) * bob, own->y * m->h + (sin(flow + phase) - sin(phase)) * bob};
	int shape = own->shape ? own->shape - 1 : g->shape;
	if (shape == GLASS_MIXED) {
		Rng dealt = rng_make(place * 7919.0 + (double)p->seed * 131 + 29);
		shape = pick_by(rng_next(&dealt), GLASS_SHAPES);
	}
	if (!glass->outlines[shape]) glass->outlines[shape] = outline_of(m->arena, shape);
	piece->own = own;
	piece->outline = glass->outlines[shape];
	piece->turn = (g->turn + own->turn) / 360 * TAU;
	/* Light from up and to the left where nothing says otherwise. */
	piece->from = (p->angle + own->angle - 125) / 360 * TAU + flow;
	piece->film = clamp(g->film + own->film, 0, 1);
	piece->is_round = shape == GLASS_BUBBLE && g->angularity == 0 && g->wobble_depth == 0;
	light_piece(glass, own, piece, rolls, &rng, flow);
	/* Fainter copies trail off behind it. */
	for (int k = (int)g->trail_count; k >= 0; k--) {
		const double step = g->trail_step * radius * k, back = piece->from + M_PI;
		draw_piece(glass, piece, (Drawing){.at = {middle.x + cos(back) * step, middle.y + sin(back) * step}, .size = radius * pow(0.93, k),
			.faded = own->strength * pow(0.6, k), .step = k ? 2.4 : 1});
	}
}

/* Faint clouds of colour behind. */
static void add_haze(const Glass *glass) {
	enum { STOPS = 8 };
	Maker *m = glass->m;
	const GlassLights *g = glass->own;
	Rng rng = rng_make((double)m->p->seed * 311 + 7);
	for (int k = 0; k < 3; k++) {
		const double x = rng_next(&rng), y = rng_next(&rng), size = rng_next(&rng), tint = rng_next(&rng);
		const Light light = glass->lights[pick_by(tint, glass->count)];
		const double way = m->p->finish.flow_shift * TAU * (k % 2 ? -1 : 1) + tint * TAU;
		Stop *stops = arena_alloc(m->arena, (STOPS + 1) * sizeof *stops);
		for (int i = 0; i <= STOPS; i++) {
			const double t = (double)i / STOPS, much = g->haze_strength * 0.42 * pow(1 - t, 2.2);
			stops[i] = (Stop){t, color_of((Light){light.r * much, light.g * much, light.b * much}, glass->is_light)};
		}
		Paint *paint = arena_alloc(m->arena, sizeof *paint);
		*paint = (Paint){.radial = true, .radius = fmax(m->w, m->h) * to_thousandth(0.3 + size * 0.45), .stops = stops, .count = STOPS + 1,
			.from = {m->w * to_thousandth(x + cos(way) * 0.06 * g->drift), m->h * to_thousandth(y + sin(way) * 0.06 * g->drift)}};
		Item *cloud = arena_alloc(m->arena, sizeof *cloud);
		*cloud = (Item){.type = I_FILL, .opacity = 1, .paint = paint};
		polys_add(m->arena, &cloud->shape, (Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4);
		add_blended(m, cloud, glass->blend);
	}
}

void add_glass_lights(Maker *m) {
	const Pattern *p = m->p;
	const GlassLights *g = &p->glass_lights;
	Glass glass = {.m = m, .own = g, .is_light = adds_light(p, g->mixing), .count = mark_count(p)};
	glass.blend = glass.is_light ? BLEND_ADD : BLEND_MULTIPLY;
	glass.strength = g->brightness * (glass.is_light ? 1 : 1.7);
	for (int i = 0; i < glass.count; i++) {
		const Rgba c = mark_colors(p)[i];
		glass.lights[i] = (Light){c.r / 255.0, c.g / 255.0, c.b / 255.0};
	}
	for (int i = 0; i <= PLACES; i++) glass.shares[i] = 0.3 + 1.1 * pow(0.5 + 0.5 * cos((double)i / PLACES * TAU), 1.6);
	GlassPiece dealt[MOST_GLASS_PIECES];
	const GlassPiece *pieces = g->deals_pieces ? dealt : g->pieces;
	const int count = g->deals_pieces ? deal_pieces(m, dealt) : g->piece_count;
	add_backdrop(m);
	if (g->haze_strength > 0) add_haze(&glass);
	Piece *piece = arena_alloc(m->arena, sizeof *piece);
	for (int i = 0; i < count; i++) add_piece(&glass, &pieces[i], g->deals_pieces ? i : own_place(pieces[i].id), piece);
	if (g->grain_strength <= 0) return;
	if (!glass.is_light) {
		add_grain(m, p->colors[0], g->grain_strength * 0.8, g->grain_size, 1, BLEND_OVER);
		add_grain(m, (Rgba){0x1d, 0x16, 0x26, 255}, g->grain_strength * 0.16, g->grain_size, 2, BLEND_MULTIPLY);
		return;
	}
	/* Dark specks break up the light, and a few of each colour lie over all of it. */
	add_grain(m, p->colors[0], g->grain_strength * 0.95, g->grain_size, 1, BLEND_OVER);
	for (int k = 0; k < glass.count && k < 3; k++) add_grain(m, mark_colors(p)[k], g->grain_strength * 0.22, g->grain_size, k + 2, BLEND_ADD);
}
