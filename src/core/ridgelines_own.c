#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "color.h"
#include "kinds.h"
#include "own.h"
#include "ridgelines_parts.h"

/* What Ridgelines are thrown with, and their part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define SHARE(name, field) PLAIN(name, field, 0, 1)

/* In the order that Linjal's schema has them in, apart where a list or a choice comes between. */
#define HELD Ridgelines
static const Own LAND[] = {
	SHARE("waveDrift", wave_drift),
	SHARE("inStepAt", in_step_at),
	SHARE("spread", spread),
	PLAIN("landShift", land_shift, -3, 3),
	SHARE("likeness", likeness),
	{"sharpness", offsetof(Ridgelines, sharpness), 0, 1, 10, 90, 1, 100, 1, false},
	{"tremble", offsetof(Ridgelines, tremble), 0, 1, 5, 45, 1, 100, 1, false},
	SHARE("depth", depth),
	SHARE("winding", winding),
	SHARE("horizonCurve", horizon_curve),
	PLAIN("roomAbove", room_above, 0, 0.9),
	PLAIN("roomBelow", room_below, -0.4, 0.9),
	PLAIN("roomBeside", room_beside, 0, 0.45),
	PLAIN("backWidth", back_width, 0.1, 1),
};
static const Own WIDTHS[] = {
	{"widthGrowth", offsetof(Ridgelines, width_growth), 0, 6, 0, 1.5, 0.1, 1, 1, false},
	{"crossLineCount", offsetof(Ridgelines, cross_line_count), 0, 80, 0, 0, 1, 1, 0, true},
};
static const Own PEAK_LINE[] = {{"peakLine", offsetof(Ridgelines, peak_line), 0.05, 1, 45, 75, 1, 100, 1, false}};
static const Own HAZE[] = {SHARE("haze", haze)};
static const Own LIT[] = {
	SHARE("skyLight", sky_light),
	PLAIN("glowStrength", glow_strength, 0, 3),
	PLAIN("glowReach", glow_reach, 0, 120),
};
#undef HELD
#define HELD Landform
static const Own LANDFORM[] = {SHARE("x", x), SHARE("y", y), PLAIN("height", height, -1, 1), PLAIN("width", width, 0.03, 2),
	SHARE("waveShare", wave_share)};
#undef HELD
#define HELD LineWave
static const Own WAVE[] = {SHARE("height", height), PLAIN("length", length, 0.05, 4),
	{"turns", offsetof(LineWave, turns), -120, 120, 0, 0, 1, 1, 0, true}, SHARE("place", place)};
#undef HELD
#define HELD Rim
static const Own RIM[] = {PLAIN("width", width, 0.1, 12), PLAIN("offset", offset, 0, 0.3), SHARE("drop", drop), SHARE("tone", tone),
	SHARE("opacity", opacity)};
#undef HELD
#define HELD PeakBand
static const Own BAND[] = {PLAIN("from", from, 0.05, 1), SHARE("tone", tone)};
#undef HELD
#define HELD SideLight
static const Own LIGHT[] = {PLAIN("strength", strength, -1, 1), SHARE("tint", tint), SHARE("tone", tone)};
#undef HELD
#define HELD Orb
static const Own ORB[] = {
	PLAIN("angle", angle, -180, 180),
	PLAIN("size", size, 0.02, 1.5),
	SHARE("x", x),
	SHARE("y", y),
	SHARE("tone", tone),
	SHARE("fillOpacity", fill_opacity),
	SHARE("separation", separation),
	SHARE("halo", halo),
	SHARE("shine", shine),
	SHARE("slopeLight", slope_light),
};
#undef HELD

#define GROUP(list) {"ridgelines.", list, sizeof list / sizeof *list}
static const OwnGroup OWN_LAND = GROUP(LAND), OWN_WIDTHS = GROUP(WIDTHS), OWN_PEAK_LINE = GROUP(PEAK_LINE), OWN_HAZE = GROUP(HAZE), OWN_LIT = GROUP(LIT),
	OWN_LANDFORM = GROUP(LANDFORM), OWN_WAVE = GROUP(WAVE), OWN_RIM = GROUP(RIM), OWN_BAND = GROUP(BAND), OWN_LIGHT = GROUP(LIGHT), OWN_ORB = GROUP(ORB);

static const char *const SHAPE_NAMES[] = {"mountain", "crater"};
static const char *const ORB_NAMES[] = {"full", "fading", "ring", "lines"};
static const char *const HIDDEN_NAMES[] = {"cut", "covered", "shown"};
static const char *const COLORS_NAMES[] = {"line", "height", "peaks", "one"};
static const char *const FILL_NAMES[] = {"none", "flat", "mist"};

static const Landform USUAL_FORM = {.id = "p1", .x = 0.5, .y = 0.5, .height = 0.5, .width = 0.545, .wave_share = 1};
static const LineWave USUAL_WAVE = {.id = "w1", .height = 0.6, .length = 1, .turns = 24, .place = 0.5};
static const Rim USUAL_RIM = {.id = "r1", .width = 1.4, .tone = 1, .opacity = 1};
static const PeakBand USUAL_BAND = {.id = "b1", .from = 0.6, .tone = 1};
static const SideLight USUAL_LIGHT = {.id = "l1", .tone = 1};
static const Orb USUAL_ORB = {.id = "o1", .size = 0.36, .x = 0.5, .y = 0.3, .tone = 1, .fill_opacity = 1, .separation = 0.5, .shine = 0.5};

Ridgelines ridgelines_default(void) {
	return (Ridgelines){.wave_drift = 0.8, .in_step_at = 0.3, .spread = 0.45, .likeness = 0.5, .sharpness = 0.35, .tremble = 0.25,
		.depth = 0.35, .room_above = 0.44, .room_below = -0.12, .back_width = 1, .width_growth = 1.2, .peak_line = 0.6, .glow_reach = 16,
		.landform_count = 1, .wave_count = 3, .band_count = 1, .light_count = 1, .orb_count = 1, .landforms = {USUAL_FORM},
		.waves = {USUAL_WAVE, {.id = "w2", .height = 0.25, .length = 0.5, .turns = 48, .place = 0.5},
			{.id = "w3", .height = 0.1, .length = 0.25, .turns = 96, .place = 0.5}},
		.peak_bands = {USUAL_BAND}, .lights = {USUAL_LIGHT}, .orbs = {USUAL_ORB}};
}

/* The one that Massif and Crater are about; every other style is a land of its own. */
static void start_landforms(Ridgelines *r, int variant) {
	r->landform_count = variant == LAND_MASSIF || variant == LAND_CRATER;
	r->landforms[0] = USUAL_FORM;
	if (variant != LAND_CRATER) return;
	r->landforms[0].shape = LANDFORM_CRATER;
	r->landforms[0].width = 0.588;
}

/* --- Thrown at random --- */

/* The looks a land is thrown in: how it's seen and drawn, which only goes well together. */
enum Look { LOOK_PEN, LOOK_NIGHT, LOOK_MIST, LOOK_RELIEF, LOOK_PLANET, LOOK_FLIGHT };

/* The ground, then from the horizon to the front; the last is the peaks' and the sun's. */
static const struct {
	int count;
	uint32_t colors[5];
} LAND_SETS[] = {
	{5, {0x120c1d, 0x7148b8, 0xdc4a78, 0xff9d5c, 0xffe9b8}}, /* Afterglow */
	{4, {0x090d1a, 0x33507f, 0x8fb7e8, 0xf3f7ff}},           /* Night */
	{2, {0xf3ede1, 0x1d1b19}},                               /* Pen */
	{4, {0x071a1c, 0x1e6b6a, 0x7fd0b0, 0xf2f6d8}},           /* Fjord */
	{4, {0x1c1226, 0x6b3a6e, 0xf0715c, 0xffd39a}},           /* Dawn */
	{4, {0xdfe7ea, 0x9db4bf, 0x4f7180, 0x143240}},           /* Mist */
	{4, {0xf6e7cf, 0xd98a4e, 0x8b3a22, 0x2b1410}},           /* Dunes */
	{3, {0xff4b1f, 0x1a0b08, 0xfff1de}},                     /* Flare */
	{3, {0x1f2bff, 0x8f9bff, 0xffffff}},                     /* Ultramarine */
	{4, {0x07060f, 0x5b2bff, 0xff2d9b, 0xffd84a}},           /* Arcade */
};
#define LAND_SET_COUNT ((int)(sizeof LAND_SETS / sizeof *LAND_SETS))

static double hundredths(double x) { return js_round(x * 100) / 100; }
static double thousandths(double x) { return js_round(x * 1000) / 1000; }

static double share(Rng *rng, double low, double high) {
	return hundredths(js_round((low + rng_next(rng) * (high - low)) / 0.01) * 0.01);
}
static double whole(Rng *rng, double low, double high) { return js_round(low + rng_next(rng) * (high - low)); }
static bool often(Rng *rng, double chance) { return rng_next(rng) < chance; }
static double either(Rng *rng, double value) { return often(rng, 0.5) ? -value : value; }

/* One of a list, some of them there more than once to come oftener. */
#define PICK(rng, ...) ((const uint8_t[]){__VA_ARGS__})[pick_by(rng_next(rng), (int)sizeof((const uint8_t[]){__VA_ARGS__}))]
#define PICK_WIDTH(rng, ...) ((const double[]){__VA_ARGS__})[ \
	pick_by(rng_next(rng), (int)(sizeof((const double[]){__VA_ARGS__}) / sizeof(double)))]

static Rgba of_hex(uint32_t hex) { return (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255}; }

static bool same_color(Rgba a, Rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

/* One of the sets made for a land, or the pattern's own on the darkest of them, where each of the
 * rest can be read. */
static void throw_colors(Pattern *p, Rng *rng, bool wants_dark, bool in_set) {
	int fitting[LAND_SET_COUNT], count = 0;
	for (int i = 0; i < LAND_SET_COUNT; i++)
		if (!wants_dark || color_lightness(of_hex(LAND_SETS[i].colors[0])) < 0.45) fitting[count++] = i;
	int dealt = often(rng, 0.85) ? fitting[pick_by(rng_next(rng), count)] : -1;
	p->share_count = 0;
	if (dealt >= 0 && !in_set) {
		p->set = SET_ITS_OWN;
		memset(p->colors, 0, sizeof p->colors);
		p->color_count = LAND_SETS[dealt].count;
		for (int i = 0; i < p->color_count; i++) p->colors[i] = of_hex(LAND_SETS[dealt].colors[i]);
		return;
	}
	Rgba ground = p->colors[0];
	for (int i = 1; i < p->color_count; i++)
		if (color_lightness(p->colors[i]) < color_lightness(ground)) ground = p->colors[i];
	Rgba kept[MOST_COLORS] = {ground};
	int left = 1;
	for (int i = 0; i < p->color_count; i++)
		if (!same_color(p->colors[i], ground)) kept[left++] = p->colors[i];
	memcpy(p->colors, kept, sizeof kept);
	p->color_count = left;
}

/* The colours to draw with that stand out from the ground, the clearest first, as tones: at least one. */
typedef struct {
	double tone, clear;
} Tone;

static double clear_of(const Pattern *p, int color) {
	return fabs(color_lightness(p->colors[color]) - color_lightness(p->colors[0]));
}

static void by_clearness(Tone *tones, int count) {
	for (int i = 1; i < count; i++) {
		Tone one = tones[i];
		int at = i;
		for (; at > 0 && tones[at - 1].clear < one.clear; at--) tones[at] = tones[at - 1];
		tones[at] = one;
	}
}

/* As V8 has it, to the last digit: which of two places as good as each other is taken goes by it. */
static double js_hypot(double x, double y) {
	double most = fmax(fabs(x), fabs(y)), sum = 0, missed = 0;
	if (most == 0) return 0;
	const double parts[2] = {fabs(x) / most, fabs(y) / most};
	for (int i = 0; i < 2; i++) {
		double part = parts[i] * parts[i] - missed, next = sum + part;
		missed = next - sum - part;
		sum = next;
	}
	return sqrt(sum) * most;
}

typedef struct {
	double size, x, y, room;
} Place;

/* The best place in the sky for an orb of a size, and how much room there is round it. */
static Place place_for(const Ridgelines *r, const Orb *largest, double size) {
	enum { ASKED = 24 };
	Place best = {size, 0.5, size, -INFINITY};
	for (int i = 1; i < ASKED; i++) {
		for (int k = 1; k < ASKED; k++) {
			double x = (double)i / ASKED, y = (double)k / ASKED * fmax(r->room_above, 0.2);
			/* The land's peaks stand up into the lower part of the sky. */
			double room = fmin((fmax(r->room_above, 0.16) * 0.8 - y) * 1.2, (y - size / 2) * 1.6);
			room = fmin(room, fmin((x - size / 2) * 1.2, (1 - x - size / 2) * 1.2));
			for (int at = 0; at < r->orb_count; at++)
				room = fmin(room, js_hypot(r->orbs[at].x - x, r->orbs[at].y - y) - (r->orbs[at].size + size) / 2);
			room = fmin(room, 0.09) - js_hypot(largest->x - x, largest->y - y) * 0.02;
			if (room > best.room) best = (Place){size, x, y, room};
		}
	}
	return best;
}

/* How hard two colours are to tell apart: 1 for as good as one, 0 for two. */
double ridge_alikeness(Rgba a, Rgba b) {
	double apart = fmax(abs(a.r - b.r), fmax(abs(a.g - b.g), abs(a.b - b.b)));
	double t = fmin(fmax((apart - 50) / 20, 0), 1);
	return 1 - t * t * (3 - 2 * t);
}

static Rgba tone_color(const Pattern *p, double tone) {
	int first = p->color_count > 1;
	return color_ramp(&p->colors[first], p->color_count - first, tone);
}

/* Another orb where the sky has most room for it, of another size and colour than those there. */
static void add_orb_in_room(Pattern *p) {
	static const double next_sizes[] = {0.13, 0.08, 0.18, 0.05, 0.1}, smaller[] = {1, 0.7, 0.5};
	Ridgelines *r = &p->ridgelines;
	const Orb *largest = &r->orbs[0];
	for (int i = 1; i < r->orb_count; i++)
		if (r->orbs[i].size > largest->size) largest = &r->orbs[i];
	double wanted = largest->size < 0.2 ? 0.34 : next_sizes[(r->orb_count - 1) % 5];
	Place place = {0};
	for (int i = 0; i < 3; i++) {
		place = place_for(r, largest, hundredths(wanted * smaller[i]));
		if (place.room > 0.02) break;
	}
	double last = p->color_count > 3 ? p->color_count - 2 : 1;
	Tone tones[MOST_COLORS];
	int count = 0;
	for (int i = 1; i < p->color_count; i++)
		if (clear_of(p, i) > 0.3) tones[count++] = (Tone){hundredths((i - 1) / last), clear_of(p, i)};
	by_clearness(tones, count);
	/* Easy to tell from those it's put before, if there's a colour that is, and then the least used. */
	double tone = 1, least_lost = 0;
	int least_used = 0;
	for (int i = 0; i < count; i++) {
		double lost = 0;
		int used = 0;
		for (int k = 0; k < r->orb_count; k++) {
			const Orb *orb = &r->orbs[k];
			used += fabs(orb->tone - tones[i].tone) < 0.5 / last;
			if (js_hypot(orb->x - place.x, orb->y - place.y) < (orb->size + place.size) / 2)
				lost += ridge_alikeness(tone_color(p, orb->tone), tone_color(p, tones[i].tone));
		}
		if (i > 0 && (lost > least_lost || (lost == least_lost && used >= least_used))) continue;
		tone = tones[i].tone;
		least_lost = lost;
		least_used = used;
	}
	Orb orb = USUAL_ORB;
	snprintf(orb.id, sizeof orb.id, "o%d", r->orb_count + 1);
	orb.size = place.size;
	orb.tone = tone;
	orb.x = thousandths(place.x);
	orb.y = thousandths(place.y);
	orb.halo = js_round(largest->halo * 70) / 100;
	orb.shine = js_round(largest->shine * 60) / 100;
	orb.slope_light = js_round(largest->slope_light * 50) / 100;
	r->orbs[r->orb_count++] = orb;
}

enum { SKY_PLANET, SKY_PAIR, SKY_ROW };

/* Two or three orbs for a land that has one: its own, and what goes well with it. */
static void throw_several(Pattern *p, Rng *rng, bool is_dark) {
	Ridgelines *r = &p->ridgelines;
	const Orb own = r->orbs[0];
	const double above = r->room_above;
	int marks = p->color_count > 1 ? p->color_count - 1 : 1, clear = 1;
	Tone tones[MOST_COLORS];
	for (int i = 0; i < marks; i++)
		tones[i] = (Tone){i / fmax(marks - 1, 1), clear_of(p, p->color_count > 1 ? i + 1 : 0)};
	by_clearness(tones, marks);
	while (clear < marks && tones[clear].clear > 0.3) clear++;
	double first = hundredths(tones[0].tone), second = hundredths(tones[clear > 1].tone);
	double side = often(rng, 0.5) ? 1 : -1;
	/* Land that ends in the picture has nothing to hide the lower half of a planet beside it. */
	int sky = r->room_beside > 0 ? SKY_ROW : PICK(rng, SKY_PLANET, SKY_PLANET, SKY_PAIR, SKY_PAIR, SKY_ROW);
	if (sky == SKY_ROW) {
		add_orb_in_room(p);
		add_orb_in_room(p);
		return;
	}
	Orb *large = &r->orbs[0], *small = &r->orbs[1];
	*small = own;
	strcpy(small->id, "o2");
	r->orb_count = 2;
	if (sky == SKY_PLANET) {
		/* A large planet rising behind the land, and a small moon in front of its edge or beside it. */
		double size = share(rng, 0.55, 0.85);
		large->style = (enum OrbStyle)PICK(rng, ORB_FULL, ORB_FULL, ORB_FADING, ORB_LINES);
		large->size = size;
		large->x = hundredths(0.5 + side * share(rng, 0.12, 0.26));
		large->y = hundredths(above - size * share(rng, 0.12, 0.26));
		large->tone = second;
		large->halo = is_dark ? share(rng, 0, 0.35) : 0;
		large->shine = own.shine * 0.6;
		small->style = ORB_FULL;
		small->size = share(rng, 0.09, 0.15);
		bool in_front = often(rng, 0.55);
		small->x = in_front ? large->x : hundredths(0.5 + side * -share(rng, 0.14, 0.28));
		double y = in_front ? large->y - size * share(rng, 0.22, 0.3) : above * share(rng, 0.3, 0.55);
		small->y = hundredths(fmax(y, small->size * 0.8));
		small->tone = first;
		return;
	}
	/* Two suns side by side, the lower one the smaller. */
	large->size = share(rng, 0.2, 0.3);
	large->x = hundredths(0.5 + side * share(rng, 0.08, 0.16));
	large->tone = first;
	double size = large->size * share(rng, 0.5, 0.72);
	large->y = hundredths(fmax(above - share(rng, 0.1, 0.2), large->size * 0.6));
	small->size = hundredths(size);
	small->x = hundredths(0.5 + side * -share(rng, 0.16, 0.24));
	small->y = hundredths(fmax(above - share(rng, 0.04, 0.12), size * 0.7));
	small->tone = second;
}

/* A sun or a moon over the horizon or setting behind it, if there's one: all of it is thrown either way. */
static void throw_sun(Ridgelines *r, Rng *rng, double chance, const uint8_t *styles, int count, double shine, bool is_dark) {
	Orb *orb = &r->orbs[0];
	r->orb_count = often(rng, chance);
	orb->style = (enum OrbStyle)styles[pick_by(rng_next(rng), count)];
	orb->size = share(rng, 0.18, 0.42);
	orb->y = hundredths(fmax(r->room_above - share(rng, -0.03, 0.2), orb->size * 0.35));
	orb->x = often(rng, 0.4) ? 0.5 : share(rng, 0.22, 0.78);
	orb->tone = often(rng, 0.75) ? 1 : 0.5;
	/* Light can't shine on paper. */
	orb->halo = is_dark && often(rng, 0.6) ? share(rng, 0.3, 0.9) : 0;
	orb->shine = shine;
}
#define SUN(r, rng, chance, shine, is_dark, ...) \
	throw_sun(r, rng, chance, (const uint8_t[]){__VA_ARGS__}, (int)sizeof((const uint8_t[]){__VA_ARGS__}), shine, is_dark)

static double side_light(Rng *rng, double chance, double low, double high) {
	return often(rng, chance) ? either(rng, share(rng, low, high)) : 0;
}

static int throw_style(Rng *rng, enum Look look) {
	switch (look) {
	case LOOK_PEN: return PICK(rng, LAND_MASSIF, LAND_MASSIF, LAND_RANGE, LAND_ISLANDS, LAND_CRATER, LAND_CRATER, LAND_DUNES, LAND_VALLEY);
	case LOOK_NIGHT: return PICK(rng, LAND_RANGE, LAND_RANGE, LAND_ISLANDS, LAND_ISLANDS, LAND_DUNES, LAND_VALLEY, LAND_MASSIF);
	case LOOK_MIST: return PICK(rng, LAND_RANGE, LAND_RANGE, LAND_RANGE, LAND_DUNES, LAND_MASSIF);
	case LOOK_RELIEF: return PICK(rng, LAND_RANGE, LAND_RANGE, LAND_MASSIF, LAND_DUNES, LAND_DUNES, LAND_ISLANDS, LAND_CRATER);
	case LOOK_PLANET: return PICK(rng, LAND_ISLANDS, LAND_ISLANDS, LAND_RANGE, LAND_CRATER, LAND_DUNES);
	default: return PICK(rng, LAND_VALLEY, LAND_VALLEY, LAND_RANGE, LAND_ISLANDS);
	}
}

/* Fine lines on a page, with room round them. */
static void throw_pen(Pattern *p, Rng *rng, bool is_dark) {
	Ridgelines *r = &p->ridgelines;
	p->count = (int)whole(rng, 26, 64);
	p->size = whole(rng, 110, 240);
	p->height = share(rng, 0.4, 0.7);
	p->line_width = PICK_WIDTH(rng, 1.5, 1.5, 2, 2.5);
	r->room_beside = share(rng, 0.1, 0.2);
	r->room_above = share(rng, 0.32, 0.42);
	r->room_below = share(rng, 0.1, 0.2);
	r->depth = share(rng, 0, 0.4);
	r->lights[0].strength = side_light(rng, 0.25, 0.4, 0.8);
	r->colors_by = (enum LandColors)PICK(rng, LAND_BY_LINE, LAND_BY_LINE, LAND_BY_HEIGHT, LAND_BY_PEAKS);
	SUN(r, rng, 0.15, 0, is_dark, ORB_FULL, ORB_RING, ORB_LINES);
}

/* A few ridges one behind the other, each sinking into the air in front of the last. */
static void throw_mist(Pattern *p, Rng *rng, bool is_dark) {
	Ridgelines *r = &p->ridgelines;
	p->count = (int)whole(rng, 5, 9);
	p->size = whole(rng, 240, 420);
	p->height = share(rng, 0.35, 0.6);
	p->stray = share(rng, 0.5, 0.9);
	p->line_width = 1;
	p->finish.line_opacity = often(rng, 0.5) ? 0 : 0.7;
	r->land_fill = LAND_IN_MIST;
	r->spread = share(rng, 0.8, 1);
	r->likeness = share(rng, 0.05, 0.3);
	r->room_beside = 0;
	r->room_above = share(rng, 0.28, 0.42);
	r->room_below = share(rng, -0.4, -0.28);
	r->depth = share(rng, 0.05, 0.35);
	r->tremble = 0;
	r->sky_light = is_dark ? share(rng, 0.4, 1) : share(rng, 0, 0.4);
	SUN(r, rng, 0.6, 0, is_dark, ORB_FULL, ORB_FULL, ORB_FADING);
}

/* So many strips side by side that the land looks solid, lit from one side. */
static void throw_relief(Pattern *p, Rng *rng, bool is_dark) {
	Ridgelines *r = &p->ridgelines;
	p->count = (int)whole(rng, 64, 100);
	p->size = whole(rng, 200, 340);
	p->height = share(rng, 0.35, 0.6);
	p->stray = share(rng, 0.15, 0.5);
	p->line_width = 0.5;
	p->finish.line_opacity = PICK_WIDTH(rng, 0, 0.4, 0.8);
	r->land_fill = LAND_FLAT;
	r->likeness = share(rng, 0.72, 0.9);
	r->colors_by = (enum LandColors)PICK(rng, LAND_BY_LINE, LAND_BY_HEIGHT, LAND_BY_HEIGHT, LAND_BY_PEAKS);
	r->lights[0].strength = either(rng, share(rng, 0.6, 1));
	r->room_beside = 0;
	r->room_above = share(rng, 0.32, 0.46);
	r->room_below = share(rng, -0.2, -0.08);
	r->depth = share(rng, 0.3, 0.6);
	r->tremble = 0.05;
	r->sky_light = often(rng, 0.4) ? share(rng, 0.3, 0.8) : 0;
	SUN(r, rng, 0.35, 0, is_dark, ORB_FULL, ORB_FADING);
}

/* Bright lines from edge to edge: at night, on a small planet, or flown over. */
static void throw_night(Pattern *p, Rng *rng, enum Look look, bool is_dark) {
	Ridgelines *r = &p->ridgelines;
	bool planet = look == LOOK_PLANET, flight = look == LOOK_FLIGHT;
	p->count = (int)whole(rng, 36, 72);
	p->size = whole(rng, 150, 300);
	p->height = share(rng, 0.32, 0.55);
	p->line_width = PICK_WIDTH(rng, 1.5, 1.5, 2, 2.5);
	r->room_beside = 0;
	r->room_above = share(rng, 0.34, 0.5);
	r->room_below = share(rng, -0.25, -0.1);
	r->depth = flight ? share(rng, 0.6, 0.9) : share(rng, 0.3, 0.65);
	r->horizon_curve = planet ? share(rng, 0.4, 1) : 0;
	r->winding = flight ? share(rng, 0.2, 0.6) : 0;
	r->cross_line_count = flight && often(rng, 0.5) ? whole(rng, 14, 34) : 0;
	r->lights[0].strength = side_light(rng, 0.35, 0.5, 0.9);
	r->colors_by = (enum LandColors)PICK(rng, LAND_BY_LINE, LAND_BY_LINE, LAND_BY_LINE, LAND_BY_HEIGHT, LAND_BY_PEAKS);
	double shine = p->variant == LAND_ISLANDS || p->variant == LAND_VALLEY ? share(rng, 0.4, 0.9) : 0;
	SUN(r, rng, planet ? 0.5 : 0.65, shine, is_dark, ORB_FULL, ORB_FULL, ORB_FADING, ORB_RING, ORB_LINES);
	bool glows = often(rng, flight ? 0.5 : 0.15);
	r->glow_strength = glows && is_dark ? share(rng, 0.5, 1.2) : 0;
	r->glow_reach = whole(rng, 8, 24);
}

void ridgelines_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	Ridgelines *r = &p->ridgelines;
	throw_group(thrown, &OWN_LAND, r);
	throw_group(thrown, &OWN_WIDTHS, r);
	throw_group(thrown, &OWN_PEAK_LINE, r);
	enum Look look = (enum Look)PICK(rng, LOOK_PEN, LOOK_PEN, LOOK_PEN, LOOK_PEN, LOOK_PEN, LOOK_NIGHT, LOOK_NIGHT, LOOK_NIGHT,
		LOOK_NIGHT, LOOK_NIGHT, LOOK_MIST, LOOK_MIST, LOOK_MIST, LOOK_MIST, LOOK_RELIEF, LOOK_RELIEF, LOOK_RELIEF, LOOK_RELIEF,
		LOOK_PLANET, LOOK_PLANET, LOOK_FLIGHT, LOOK_FLIGHT, LOOK_FLIGHT);
	throw_colors(p, rng, look == LOOK_PLANET || look == LOOK_FLIGHT, in_set);
	bool is_dark = color_lightness(p->colors[0]) < 0.45;
	p->variant = throw_style(rng, look);
	r->spread = share(rng, 0.25, 0.65);
	r->likeness = share(rng, 0.35, 0.65);
	p->line = L_SOLID;
	switch (look) {
	case LOOK_PEN: throw_pen(p, rng, is_dark); break;
	case LOOK_MIST: throw_mist(p, rng, is_dark); break;
	case LOOK_RELIEF: throw_relief(p, rng, is_dark); break;
	default: throw_night(p, rng, look, is_dark);
	}
	/* Broken lines need to be wide, or they all but go. */
	if (p->line_width >= 2 && often(rng, 0.2)) p->line = (enum Line)PICK(rng, L_DASHED, L_DOTTED);
	if (r->colors_by == LAND_BY_PEAKS) r->peak_bands[0].from = r->peak_line;
	/* One mountain or crater where the land is a plain, and nothing on a land of its own. */
	start_landforms(r, p->variant);
	if (r->landform_count) {
		Landform *form = &r->landforms[0];
		form->x = share(rng, 0.38, 0.62);
		form->y = share(rng, 0.45, 0.6);
		form->height = p->height;
		form->width = thousandths(form->shape == LANDFORM_CRATER ? 0.25 + r->spread * 0.75 : 0.14 + r->spread * 0.9);
	} else {
		r->land_shift = js_round((share(rng, 0, 1) - 0.5) * 200) / 100;
	}
	/* Now and then there's more than one up, and its light falls on the land from where each of them is. */
	if (r->orb_count && often(rng, 0.2)) {
		throw_several(p, rng, is_dark);
		if (r->land_fill != LAND_IN_MIST && is_dark && often(rng, 0.6)) {
			r->lights[0].strength = 0;
			for (int i = 0; i < r->orb_count; i++) r->orbs[i].slope_light = share(rng, 0.4, 0.8);
		}
	}
	/* And a planet's lines are tilted, or it fades to a side. */
	if (often(rng, 0.3)) {
		double tilt = either(rng, whole(rng, 12, 32)), side = either(rng, whole(rng, 55, 110));
		for (int i = 0; i < r->orb_count; i++) {
			if (r->orbs[i].style == ORB_LINES) r->orbs[i].angle = tilt;
			if (r->orbs[i].style == ORB_FADING) r->orbs[i].angle = side;
		}
	}
}

/* --- In a link --- */

/* A list of things that each start with their name: what they're called, where they and how many there are
 * of them are kept, and what one is made of. */
typedef struct {
	const char *name;
	size_t at, count, size;
	int most;
	const OwnGroup *own;
	const void *usual;
	/* One of some names that it has before the rest, if there are any, and whether someone put it there, if that's kept. */
	const char *choice;
	const char *const *choices;
	int choice_count;
	size_t choice_at, placed_at;
} List;

#define LIST(name, field, number, type, most, own, usual, ...) \
	{name, offsetof(Ridgelines, field), offsetof(Ridgelines, number), sizeof(type), most, &own, &usual, __VA_ARGS__}
enum { FORMS, WAVES, RIMS, BANDS, LIGHTS, ORBS, LISTS };
static const List THINGS[LISTS] = {
	LIST("landforms", landforms, landform_count, Landform, MOST_LANDFORMS, OWN_LANDFORM, USUAL_FORM,
		"shape", SHAPE_NAMES, 2, offsetof(Landform, shape), offsetof(Landform, is_placed)),
	LIST("waves", waves, wave_count, LineWave, MOST_LINE_WAVES, OWN_WAVE, USUAL_WAVE, NULL, NULL, 0, 0, offsetof(LineWave, is_placed)),
	LIST("rims", rims, rim_count, Rim, MOST_RIMS, OWN_RIM, USUAL_RIM, NULL, NULL, 0, 0, offsetof(Rim, is_placed)),
	LIST("peakBands", peak_bands, band_count, PeakBand, MOST_LOTS, OWN_BAND, USUAL_BAND, NULL, NULL, 0, 0, 0),
	LIST("lights", lights, light_count, SideLight, MOST_LOTS, OWN_LIGHT, USUAL_LIGHT, NULL, NULL, 0, 0, 0),
	LIST("orbs", orbs, orb_count, Orb, MOST_ORBS, OWN_ORB, USUAL_ORB,
		"style", ORB_NAMES, 4, offsetof(Orb, style), offsetof(Orb, is_placed)),
};

/* One of a list, whose id was read before. */
static enum LinkRead item_from(const Members *m, const List *list, char *item) {
	if (list->choice) {
		int named = 0;
		enum LinkRead read = name_of(m, list->choice, list->choices, list->choice_count, &named);
		if (read != LINK_READ) return read;
		*(unsigned *)(void *)(item + list->choice_at) = (unsigned)named;
	}
	return own_of(m, list->own, item) && (!list->placed_at || flag_of(m, "isPlaced", (bool *)(item + list->placed_at))) ? LINK_READ : LINK_NOT;
}

static enum LinkRead list_from(Reader *from, Ridgelines *r, const List *list) {
	char *items = (char *)r + list->at, id[ID_ROOM];
	Members item;
	if (!next_is(from, '[')) return LINK_NOT;
	int count = 0;
	bool more, read = next_item(from, true, &item, id, &more);
	for (; read && more; read = next_item(from, false, &item, id, &more)) {
		if (count == list->most) return LINK_NOT;
		for (int i = 0; i < count; i++)
			if (strcmp(items + (size_t)i * list->size, id) == 0) return LINK_NOT;
		char *one = items + (size_t)count++ * list->size;
		memcpy(one, list->usual, list->size);
		strcpy(one, id);
		enum LinkRead known = item_from(&item, list, one);
		if (known != LINK_READ) return known;
	}
	*(int *)(void *)((char *)r + list->count) = count;
	return read ? LINK_READ : LINK_NOT;
}

enum LinkRead ridgelines_from(const Members *top, Pattern *p) {
	static const OwnGroup *const groups[] = {&OWN_LAND, &OWN_WIDTHS, &OWN_PEAK_LINE, &OWN_HAZE, &OWN_LIT};
	Ridgelines *r = &p->ridgelines;
	Reader from;
	Members m;
	/* A land that says nothing of its peaks and valleys has those its style starts with. */
	start_landforms(r, p->variant);
	if (!member(top, "ridgelines", &from) || read_word(&from, "null")) return LINK_READ;
	if (!read_object(&from, &m)) return LINK_NOT;
	for (size_t i = 0; i < sizeof groups / sizeof *groups; i++)
		if (!own_of(&m, groups[i], r)) return LINK_NOT;
	int hidden = (int)r->hidden_lines, colors = (int)r->colors_by, fill = (int)r->land_fill;
	const enum LinkRead names[] = {name_of(&m, "hiddenLines", HIDDEN_NAMES, 3, &hidden),
		name_of(&m, "colorsBy", COLORS_NAMES, 4, &colors), name_of(&m, "landFill", FILL_NAMES, 3, &fill)};
	for (int i = 0; i < 3; i++)
		if (names[i] != LINK_READ) return names[i];
	r->hidden_lines = (enum HiddenLines)hidden;
	r->colors_by = (enum LandColors)colors;
	r->land_fill = (enum LandFill)fill;
	for (int list = 0; list < LISTS; list++) {
		if (!member(&m, THINGS[list].name, &from) || (list == FORMS && read_word(&from, "null"))) continue;
		enum LinkRead read = list_from(&from, r, &THINGS[list]);
		if (read != LINK_READ) return read;
	}
	return LINK_READ;
}

static void put_list(Writer *w, const Ridgelines *r, int which) {
	const List *list = &THINGS[which];
	const char *item = (const char *)r + list->at;
	int count = *(const int *)(const void *)((const char *)r + list->count);
	put(w, "\"%s\":[", list->name);
	for (int i = 0; i < count; i++, item += list->size) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", item);
		if (list->choice) put(w, ",\"%s\":\"%s\"", list->choice, list->choices[*(const unsigned *)(const void *)(item + list->choice_at)]);
		put_own(w, list->own, item, ",");
		if (list->placed_at) put(w, ",\"isPlaced\":%s", *(const bool *)(item + list->placed_at) ? "true" : "false");
		put(w, "}");
	}
	put(w, "]");
}

/* In the order that Linjal's schema has them in. */
void ridgelines_put(Writer *w, const Pattern *p) {
	const Ridgelines *r = &p->ridgelines;
	put(w, ",\"ridgelines\":{");
	put_list(w, r, FORMS);
	put(w, ",");
	put_list(w, r, WAVES);
	put_own(w, &OWN_LAND, r, ",");
	put(w, ",");
	put_list(w, r, RIMS);
	put_own(w, &OWN_WIDTHS, r, ",");
	put(w, ",\"hiddenLines\":\"%s\",\"colorsBy\":\"%s\"", HIDDEN_NAMES[r->hidden_lines], COLORS_NAMES[r->colors_by]);
	put_own(w, &OWN_PEAK_LINE, r, ",");
	put(w, ",");
	put_list(w, r, BANDS);
	put_own(w, &OWN_HAZE, r, ",");
	put(w, ",");
	put_list(w, r, LIGHTS);
	put(w, ",\"landFill\":\"%s\"", FILL_NAMES[r->land_fill]);
	put_own(w, &OWN_LIT, r, ",");
	put(w, ",");
	put_list(w, r, ORBS);
	put(w, "}");
}
