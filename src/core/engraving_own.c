#include <math.h>
#include <string.h>

#include "color.h"
#include "kinds.h"

/* What an Engraving is given: what stands in each style and how it's lit, what a random throw makes, and its part of
 * a link. Linjal's patternEngravingLook.ts. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define SHARE(name, field) PLAIN(name, field, 0, 1)
/* Thrown between, in hundredths. */
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}

/* All in the order that Linjal's schema has them in. */
#define HELD Engraving
static const Own CUT[] = {
	PLAIN("bend", bend, 0, 1.5),
	THROWN("lineStrength", line_strength, 0.3, 1.8, 90, 115),
	THROWN("contrast", contrast, 0.3, 2.5, 100, 125),
	THROWN("brightness", brightness, -1, 1, -10, 12),
	SHARE("shadowStrength", shadow_strength),
	PLAIN("outlineStrength", outline_strength, 0, 3),
	THROWN("flicks", flicks, 0, 1, 45, 75),
	THROWN("handStrength", hand_strength, 0, 1, 10, 60),
	SHARE("horizon", horizon),
};
#undef HELD
#define HELD EngravedForm
static const Own FORM[] = {
	SHARE("x", x),
	SHARE("y", y),
	PLAIN("size", size, 0.04, 2),
	PLAIN("turn", turn, -180, 180),
	PLAIN("tilt", tilt, -80, 80),
	{"links", offsetof(HELD, links), 1, 9, 0, 0, 1, 1, 0, true},
	SHARE("flatness", flatness),
	PLAIN("darkness", darkness, -1, 1),
	SHARE("tone", tone),
};
#undef HELD
#define HELD EngravedLight
static const Own LIGHT[] = {
	PLAIN("x", x, -0.5, 1.5),
	PLAIN("y", y, -0.5, 1.5),
	PLAIN("height", height, 0.05, 3),
	PLAIN("strength", strength, 0, 2),
	SHARE("rayStrength", ray_strength),
};
#undef HELD
#define HELD EngravedHatch
static const Own HATCH[] = {
	PLAIN("angle", angle, -90, 90),
	PLAIN("spacing", spacing, 0.4, 4),
	PLAIN("weight", weight, 0, 0.9),
	SHARE("startsAt", starts_at),
	SHARE("tone", tone),
	PLAIN("shiftX", shift_x, -4, 4),
	PLAIN("shiftY", shift_y, -4, 4),
};
#undef HELD
#define HELD EngravedFold
static const Own FOLD[] = {
	PLAIN("angle", angle, -90, 90),
	PLAIN("size", size, 0.03, 2),
	PLAIN("depth", depth, 0, 2),
	SHARE("wander", wander),
};
#undef HELD

#define GROUP(list) {"engraving.", list, sizeof list / sizeof *list}
static const OwnGroup OWN_CUT = GROUP(CUT);
static const char *const THING_NAMES[ENGRAVED_THINGS] = {"ball", "ring", "shell", "knot", "cloud"};

static const EngravedForm USUAL_FORM = {.id = "o1", .x = 0.5, .y = 0.5, .size = 0.5, .tilt = 20, .links = 1};
static const EngravedLight USUAL_LIGHT = {.id = "l1", .x = 0.2, .y = 0.05, .height = 0.8, .strength = 1, .ray_strength = 0.6};
static const EngravedHatch USUAL_HATCH = {.id = "h1", .spacing = 1, .weight = 0.56, .starts_at = 0.08};
static const EngravedFold USUAL_FOLD = {.id = "f1", .angle = 12, .size = 0.26, .depth = 1, .wander = 0.6};

#define LISTED(name, items, count, type, most, usual, numbers) \
	name, offsetof(Engraving, items), offsetof(Engraving, count), sizeof(type), most, &usual, GROUP(numbers)
static const OwnList LISTS[] = {
	{LISTED("forms", forms, form_count, EngravedForm, MOST_ENGRAVED, USUAL_FORM, FORM),
		"kind", offsetof(EngravedForm, kind), THING_NAMES, ENGRAVED_THINGS, offsetof(EngravedForm, is_placed), NULL},
	{LISTED("lights", lights, light_count, EngravedLight, MOST_LOTS, USUAL_LIGHT, LIGHT),
		NULL, 0, NULL, 0, offsetof(EngravedLight, is_placed), NULL},
	{LISTED("hatches", hatches, hatch_count, EngravedHatch, MOST_LOTS, USUAL_HATCH, HATCH),
		NULL, 0, NULL, 0, offsetof(EngravedHatch, is_placed), NULL},
	{LISTED("folds", folds, fold_count, EngravedFold, MOST_LOTS, USUAL_FOLD, FOLD),
		NULL, 0, NULL, 0, offsetof(EngravedFold, is_placed), NULL},
};
enum { LIST_COUNT = sizeof LISTS / sizeof *LISTS };

/* --- What stands in each style --- */

/* Things and where they stand, for a picture wider than it's tall: places and sizes in hundredths. A chain says how
 * it's turned as well. */
typedef struct {
	uint8_t kind, x, y, size, links, flatness;
	int8_t turn, tilt;
} Placed;
#define BALL(x, y, size) {ENGRAVED_BALL, x, y, size, 1, 0, 0, 0}
#define SHELL(x, y, size) {ENGRAVED_SHELL, x, y, size, 1, 0, 0, 0}
#define KNOT(x, y, size) {ENGRAVED_KNOT, x, y, size, 1, 0, 0, 0}
#define RING(x, y, size) {ENGRAVED_RING, x, y, size, 1, 0, 0, 0}
#define CHAIN(x, y, size, links, turn, tilt) {ENGRAVED_RING, x, y, size, links, 0, turn, tilt}
#define CLOUD(x, y, size) {ENGRAVED_CLOUD, x, y, size, 1, 0, 0, 0}
#define BANK(x, y, size, flatness) {ENGRAVED_CLOUD, x, y, size, 1, flatness, 0, 0}
static const Placed PLACED[] = {
	/* Spheres */
	BALL(36, 50, 62), BALL(70, 62, 36), BALL(82, 26, 20), BALL(13, 78, 16),
	BALL(60, 54, 70), BALL(24, 60, 34), BALL(30, 20, 15),
	BALL(50, 50, 52), BALL(22, 34, 26), BALL(79, 70, 32), BALL(80, 24, 14), BALL(24, 80, 18),
	BALL(33, 48, 50), BALL(68, 50, 50),
	/* Shells, the last of them a still life */
	SHELL(50, 50, 84),
	SHELL(36, 48, 72), SHELL(77, 66, 36),
	SHELL(62, 52, 76), SHELL(22, 32, 30), SHELL(24, 76, 22),
	SHELL(60, 53, 74), BALL(24, 42, 42), KNOT(30, 80, 30), BALL(88, 80, 16),
	/* Knots */
	KNOT(50, 50, 86),
	KNOT(40, 50, 78), BALL(80, 66, 22),
	KNOT(62, 48, 80), SHELL(22, 66, 42), BALL(30, 24, 20),
	/* Rings */
	CHAIN(50, 50, 150, 3, -16, 8),
	CHAIN(46, 50, 114, 2, 24, 14), BALL(87, 30, 20),
	CHAIN(50, 46, 200, 6, -14, 0),
	RING(38, 50, 74), BALL(38, 50, 28), BALL(77, 64, 30),
	CHAIN(42, 66, 130, 5, 6, 6), BALL(74, 30, 38), SHELL(26, 24, 32),
	/* Clouds */
	CLOUD(19, 62, 58), CLOUD(80, 55, 52), CLOUD(42, 88, 76), CLOUD(95, 88, 70), CLOUD(74, 15, 24),
	CLOUD(70, 68, 86), CLOUD(16, 86, 66), CLOUD(20, 30, 34),
	CLOUD(10, 40, 46), CLOUD(30, 80, 80), CLOUD(88, 74, 70), CLOUD(90, 22, 28),
	/* The sea, over which there may be none */
	BANK(80, 25, 62, 80), BANK(60, 35, 30, 90),
	BANK(16, 24, 70, 75), BANK(88, 33, 40, 90),
};
/* How many each arrangement of a style has, and how many arrangements there are. */
static const uint8_t ARRANGED[ENGRAVING_STYLES][6] = {
	{4, 4, 3, 5, 2}, {1, 0}, {4, 1, 2, 3, 4}, {3, 1, 2, 3}, {5, 1, 2, 1, 3, 3}, {3, 5, 3, 4}, {3, 2, 2, 0}};
/* Where the light in the sky is, in hundredths, by the arrangement it's with. */
static const uint8_t SKY_LIGHTS[2][3][2] = {{{50, 38}, {40, 34}, {58, 36}}, {{38, 26}, {58, 28}, {50, 30}}};

static double hundredths(double x) { return js_round(x * 100) / 100; }
static double thousandths(double x) { return js_round(x * 1000) / 1000; }

/* As far as this one way or the other, or not at all where nothing's thrown. */
static double by(Rng *rng, double most) { return rng ? (rng_next(rng) * 2 - 1) * most : 0; }

static double across(bool is_mirrored, double x) { return thousandths(is_mirrored ? 1 - x : x); }

/* What a style has in it, how it's lit and what it lies on, moved and sized a little by a throw if there is one. */
static void compose(Engraving *e, int style, int place, Rng *rng) {
	/* How each kind of thing lies when it's put somewhere, and how far a throw turns it. */
	static const int16_t LIES[ENGRAVED_THINGS][3] = {{-18, 20, -20}, {-24, 30, 38}, {-160, 16, 20}, {12, 50, 18}, {0, 0, 0}};
	const Placed *placed = PLACED;
	const int at = place % ARRANGED[style][0];
	for (int i = 0; i < style; i++)
		for (int k = 1; k <= ARRANGED[i][0]; k++) placed += ARRANGED[i][k];
	for (int k = 1; k <= at; k++) placed += ARRANGED[style][k];
	const bool is_mirrored = rng && rng_next(rng) < 0.5;
	e->form_count = ARRANGED[style][at + 1];
	for (int i = 0; i < e->form_count; i++, placed++) {
		EngravedForm *form = &e->forms[i];
		*form = USUAL_FORM;
		form->id[1] = (char)('1' + i);
		form->kind = (enum EngravedThing)placed->kind;
		form->x = fmin(fmax(across(is_mirrored, placed->x / 100.0 + by(rng, 0.02)), 0), 1);
		form->y = fmin(fmax(thousandths(placed->y / 100.0 + by(rng, 0.03)), 0), 1);
		form->size = fmin(hundredths(placed->size / 100.0 * (1 + by(rng, 0.08))), 2);
		/* A turn is thrown for every kind but clouds, whichever this one is. */
		for (int kind = 0; kind < ENGRAVED_CLOUD; kind++) {
			double turn = LIES[kind][0] + by(rng, LIES[kind][1]);
			if (kind == placed->kind) form->turn = js_round(turn);
		}
		form->tilt = LIES[placed->kind][2];
		form->links = placed->links;
		form->flatness = placed->flatness / 100.0;
		if (placed->links > 1) {
			form->turn = js_round(placed->turn + by(rng, 8));
			form->tilt = placed->tilt;
		}
	}
	const bool is_sea = style == ENGRAVING_SEA;
	EngravedLight *light = &e->lights[0];
	e->light_count = 1;
	*light = USUAL_LIGHT;
	if (style >= ENGRAVING_CLOUDS) {
		const uint8_t *sky = SKY_LIGHTS[is_sea][at];
		light->x = across(is_mirrored, sky[0] / 100.0);
		light->y = sky[1] / 100.0;
		light->height = is_sea ? 0.25 : 0.12;
	} else {
		light->x = thousandths(0.2 + by(rng, 0.1));
		light->y = thousandths(0.05 + by(rng, 0.05));
	}
	/* Folds and swells are thrown for the cloth and the sea both, whichever it is: a long swell, one that runs across
	 * it, and a little chop over both. */
	const double swell = 0.92 + by(rng, 0.16), lean = is_mirrored ? -1 : 1;
	const double angle = 12 + by(rng, 26), size = 0.26 + by(rng, 0.06);
	const double first = 8 + by(rng, 8), second = -26 + by(rng, 8), third = 44 + by(rng, 12);
	for (int i = 0; i < 3; i++) {
		e->folds[i] = USUAL_FOLD;
		e->folds[i].id[1] = (char)('1' + i);
	}
	e->fold_count = is_sea ? 3 : 1;
	EngravedFold *fold = e->folds;
	if (is_sea) {
		fold[0].angle = lean * first, fold[0].size = swell, fold[0].wander = 0.35;
		fold[1].angle = lean * second, fold[1].size = swell * 0.52, fold[1].depth = 0.38, fold[1].wander = 0.5;
		fold[2].angle = lean * third, fold[2].size = swell * 0.24, fold[2].depth = 0.24;
	} else if (style == ENGRAVING_DRAPERY) {
		fold->angle = angle, fold->size = size;
	} else {
		fold->angle = 12 + by(rng, 30), fold->size = 0.5, fold->depth = 0.25;
	}
	for (int i = 0; i < e->fold_count; i++) fold[i].angle = js_round(fold[i].angle), fold[i].size = hundredths(fold[i].size);
	e->horizon = is_sea ? hundredths(0.42 + by(rng, 0.05)) : 0.42;
}

Engraving engraving_default(void) {
	Engraving e = {.hatch_count = 3, .hatches = {USUAL_HATCH, {.id = "h2", .angle = 58, .spacing = 1.1, .weight = 0.36, .starts_at = 0.42},
		{.id = "h3", .angle = -52, .spacing = 1.2, .weight = 0.34, .starts_at = 0.68}}, .bend = 0.55, .line_strength = 1, .contrast = 1.1,
		.shadow_strength = 0.85, .outline_strength = 1, .flicks = 0.4, .hand_strength = 0.15};
	compose(&e, ENGRAVING_SPHERES, 0, NULL);
	return e;
}

/* --- Thrown at random --- */

/* The paper, the ink, then a second one for the shadows. */
static const struct {
	int count;
	uint32_t colors[3];
} INKS[] = {
	{2, {0xf6f1e4, 0x1b1a1d}},           /* Ink on paper */
	{3, {0xf3efe2, 0x14285a, 0xc2402b}}, /* Blue plate */
	{2, {0x10151f, 0xe9e2cf}},           /* Pale ink */
	{2, {0xeff0e0, 0x123d2e}},           /* Bottle green */
	{3, {0xf1e6d0, 0x3b2418, 0xa5502a}}, /* Umber */
	{2, {0xf4ead9, 0x5c1220}},           /* Oxblood */
	{2, {0x1a1210, 0xf0b48a}},           /* Copper */
	{3, {0xe3e7ea, 0x1c2836, 0x2f7f93}}, /* Gunmetal */
	{3, {0x0d1b33, 0xf0e6c8, 0x7fb0d8}}, /* Night blue */
};

/* In the colours it's to have: all is drawn in the second of them, so that's the one that's read best on the first. */
static void take_clearest_ink(Pattern *p) {
	const double light = color_lightness(p->colors[0]);
	for (int i = 2; i < p->color_count; i++) {
		if (fabs(color_lightness(p->colors[i]) - light) <= fabs(color_lightness(p->colors[1]) - light)) continue;
		const Rgba ink = p->colors[i];
		p->colors[i] = p->colors[1];
		p->colors[1] = ink;
	}
}

void engraving_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	/* The styles as often as each is thrown. */
	static const uint8_t STYLES[] = {ENGRAVING_DRAPERY, ENGRAVING_DRAPERY, ENGRAVING_SPHERES, ENGRAVING_SPHERES, ENGRAVING_SPHERES,
		ENGRAVING_SHELLS, ENGRAVING_SHELLS, ENGRAVING_KNOTS, ENGRAVING_RINGS, ENGRAVING_RINGS, ENGRAVING_CLOUDS, ENGRAVING_CLOUDS,
		ENGRAVING_CLOUDS, ENGRAVING_SEA, ENGRAVING_SEA};
	throw_group(thrown, &OWN_CUT, &p->engraving);
	int inks = rng_next(rng) < 0.92 ? pick_by(rng_next(rng), sizeof INKS / sizeof *INKS) : -1;
	if (in_set) {
		take_clearest_ink(p);
	} else if (inks >= 0) {
		p->set = SET_ITS_OWN;
		memset(p->colors, 0, sizeof p->colors);
		p->color_count = INKS[inks].count;
		for (int i = 0; i < p->color_count; i++) {
			uint32_t hex = INKS[inks].colors[i];
			p->colors[i] = (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
		}
	}
	p->variant = STYLES[pick_by(rng_next(rng), sizeof STYLES)];
	/* Where its seed puts all of it. */
	Rng dealt = rng_make(p->seed * 7919.0 + 29);
	int place = pick_by(rng_next(&dealt), 60);
	compose(&p->engraving, p->variant, place, &dealt);
}

/* --- In a link --- */

enum LinkRead engraving_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	Engraving *e = &p->engraving;
	/* One that says nothing of what's in it has what its style starts with. */
	compose(e, p->variant, 0, NULL);
	if (!member(top, "engraving", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_CUT, e)) return LINK_NOT;
	return lists_from(&m, LISTS, LIST_COUNT, e);
}

void engraving_put(Writer *w, const Pattern *p) {
	put_lists(w, LISTS, LIST_COUNT, &p->engraving, ",\"engraving\":{");
	put_own(w, &OWN_CUT, &p->engraving, ",");
	put(w, "}");
}
