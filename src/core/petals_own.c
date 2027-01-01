#include <string.h>

#include "geom.h"
#include "kinds.h"
#include "own.h"

/* What Petals is given: its settings, what a random throw makes, and its part of a link. */

#define HELD Petals
#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}
#define GROUP(list) {"petals.", list, sizeof list / sizeof *list}

/* In the order that Linjal's schema has them in, with its choice between them. */
static const Own GROWING[] = {
	{"turnBetween", offsetof(Petals, turn_between), 0, 180, 137.4, 137.6, 0.01, 1, 1, false},
	THROWN("growth", growth, 0, 1, 5, 50),
	THROWN("length", length, 0.2, 4, 80, 135),
	THROWN("width", width, 0.2, 3, 80, 120),
	THROWN("curl", curl, -1, 1, -35, 35),
	THROWN("bud", bud, 0, 1, 10, 80),
	PLAIN("openMiddle", open_middle, 0, 1),
	PLAIN("tide", tide, 0, 1),
	PLAIN("tideCount", tide_count, 1, 20),
	THROWN("depth", depth, 0, 1, 35, 80),
	THROWN("crease", crease, 0, 1, 0, 60),
	THROWN("light", light, 0, 1, 15, 65),
	{"lightAngle", offsetof(Petals, light_angle), -360, 360, -140, -30, 1, 1, 1, false},
}, COLORED[] = {
	{"armCount", offsetof(Petals, arm_count), 1, 144, 0, 0, 1, 1, 0, true},
	PLAIN("colorRounds", color_rounds, 0.1, 12),
};
#undef HELD
#define HELD PetalBloom
static const Own BLOOM[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.05, 8),
	PLAIN("colorShift", color_shift, -1, 1),
};
static const OwnGroup OWN = GROUP(GROWING), OWN_COLORED = GROUP(COLORED);
static const char *const COLORINGS[] = {"outward", "spirals", "around"};
static const PetalBloom USUAL_BLOOM = {.x = 0.5, .y = 0.5, .size = 0.7};
static const OwnList BLOOM_LIST = {"blooms", offsetof(Petals, blooms), offsetof(Petals, bloom_count), sizeof(PetalBloom), MOST_BLOOMS, &USUAL_BLOOM, GROUP(BLOOM), .placed_at = 0};

Petals petals_default(void) {
	return (Petals){.bloom_count = 1, .blooms = {{"b1", 0.5, 0.5, 5, 0}}, .turn_between = 137.508, .growth = 0.2, .length = 1, .width = 1, .bud = 0.4, .tide_count = 4,
		.depth = 0.55, .crease = 0.35, .light = 0.35, .light_angle = -60, .arm_count = 21, .color_rounds = 1};
}

static const uint32_t OWN_SETS[10][6] = {
	{0x2a0f1c, 0xfbe3cf, 0xf2a48f, 0xc8455d, 0x6b1536}, /* Café dahlia */
	{0x1c130c, 0x3b2412, 0xa4601b, 0xf0a92b, 0xffe08a}, /* Seed gold */
	{0x0c2420, 0xdff0c9, 0x7cc0a0, 0x2f7f78, 0x123f4a}, /* Agave */
	{0x17110e, 0xe9c79a, 0xa96f43, 0x6a3f28, 0x35201a}, /* Pine */
	{0x0b1030, 0xfff6dc, 0xb9c4f5, 0x5a62c8, 0x1f2470}, /* Moonflower */
	{0xfbeee6, 0xffd23f, 0xff8fa3, 0xe8406f, 0x8c1d5a}, /* Peony */
	{0x06202b, 0xff9b54, 0xffe0b0, 0x2fb3b8, 0x0b5a7a}, /* Kingfisher */
	{0xf4f1ea, 0x24418f, 0x6f93d6, 0xcfdcf2, 0xfdfcf8}, /* Porcelain */
	{0x261a22, 0xf7d9c4, 0xe07a5f, 0x81565f, 0x3d5a4c}, /* Protea */
	{0xefeae0, 0x17171b, 0x5b5a60, 0xa9a59d, 0xe2dccf}, /* Ink wash */
};

void petals_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const Vec PLACES[7] = {{0.5, 0.5}, {0.5, 0.5}, {0.32, 0.5}, {0.68, 0.42}, {0.22, 0.78}, {0.8, 0.85}, {0.5, 1.02}};
	Petals *o = &p->petals;
	throw_group(thrown, &OWN, o);
	o->colors_by = CHOICE(thrown, "petals.", "colorsBy", PETALS_OUTWARD, PETALS_OUTWARD, PETALS_OUTWARD, PETALS_SPIRALS);
	double r[6]; /* whether it wears its own, which, the bloom's place, arms, rounds, and whether there are a few */
	for (int i = 0; i < 6; i++) r[i] = rng_next(rng);
	if (r[0] < 0.8 && !in_set) wear_own(p, OWN_SETS[pick_by(r[1], 10)]);
	if (r[3] <= 0.8) o->turn_between = 137.508;
	o->arm_count = (const uint8_t[]){13, 21, 34}[pick_by(r[3], 3)];
	if (o->colors_by != PETALS_SPIRALS) o->color_rounds = (const double[]){1, 1, 1.5, 2.5}[pick_by(r[4], 4)];
	o->blooms[0].x = PLACES[pick_by(r[2], 7)].x;
	o->blooms[0].y = PLACES[pick_by(r[2], 7)].y;
	if (r[5] <= 0.86) return;
	o->bloom_count = 3;
	o->blooms[0] = (PetalBloom){"b1", 0.2, 0.3 + r[2] * 0.2, 0.95, 0};
	o->blooms[1] = (PetalBloom){"b2", 0.78, 0.7 - r[2] * 0.2, 1.15, 0.25};
	o->blooms[2] = (PetalBloom){"b3", 0.47, 0.88 - r[2] * 0.1, 0.6, 0.5};
}

enum LinkRead petals_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	Petals *o = &p->petals;
	if (!member(top, "petals", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN, o) || !own_of(&m, &OWN_COLORED, o)) return LINK_NOT;
	/* To Linjal too any other is the usual one. */
	if (name_of(&m, "colorsBy", COLORINGS, PETAL_COLORINGS, &o->colors_by) != LINK_READ) o->colors_by = PETALS_OUTWARD;
	return lists_from(&m, &BLOOM_LIST, 1, o);
}

void petals_put(Writer *w, const Pattern *p) {
	const Petals *o = &p->petals;
	put(w, ",\"petals\":{");
	put_lists(w, &BLOOM_LIST, 1, o, "");
	put_own(w, &OWN, o, ",");
	put(w, ",\"colorsBy\":\"%s\"", COLORINGS[o->colors_by]);
	put_own(w, &OWN_COLORED, o, ",");
	put(w, "}");
}
