#include <math.h>

#include "kinds.h"
#include "own.h"

/* What Circuit board is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
/* What's thrown is in hundredths, or in ones. */
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}
#define TIMES(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 1, 1, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "circuitBoard.";

/* In the order that Linjal's schema has them in, but for its choices, which are in among them. */
#define HELD Circuit
static const Own LAID[] = {
	THROWN("fullness", fullness, 0, 1, 45, 80),
	TIMES("traceLength", trace_length, 2, 300, 18, 40),
	THROWN("straightness", straightness, 0, 1, 40, 80),
	THROWN("togetherness", togetherness, 0, 1, 45, 80),
	PLAIN("windings", windings, 0, 1),
};
static const Own TRACED[] = {
	PLAIN("cornerRounding", corner_rounding, 0, 1),
	THROWN("traceWidth", trace_width, 0.04, 1, 18, 34),
	THROWN("widthVariation", width_variation, 0, 1, 0, 40),
};
static const Own ACCENTED[] = {
	THROWN("accentShare", accent_share, 0, 1, 6, 22),
};
static const Own ADDED[] = {
	THROWN("padSize", pad_size, 0, 2, 60, 85),
	THROWN("chipSize", chip_size, 0.1, 4, 80, 125),
	THROWN("chipDetail", chip_detail, 0, 1, 30, 100),
	THROWN("partShare", part_share, 0, 1, 0, 22),
	PLAIN("viaShare", via_share, 0, 1),
	PLAIN("drawn", drawn, 0, 1),
	THROWN("lightShare", light_share, 0, 1, 15, 50),
	TIMES("lightLength", light_length, 0.2, 60, 3, 9),
	WHOLE("lightRounds", light_rounds, 1, 8),
	THROWN("glow", glow, 0, 3, 50, 110),
	PLAIN("relief", relief, 0, 1),
	PLAIN("melt", melt, 0, 1),
	PLAIN("bulge", bulge, -1, 1),
};
#undef HELD
#define HELD CircuitPart
static const Own PART[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 3),
	PLAIN("stretch", stretch, 0.1, 10),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(LAID), GROUP(TRACED), GROUP(ACCENTED), GROUP(ADDED)};

static const char *const WAYS[] = {"auto", "eighths", "square", "hex"}, *const DRAWN_AS[] = {"solid", "hollow", "dashed", "dotted"},
	*const COLORINGS[] = {"one", "bundles", "across", "lengths"}, *const PADS[] = {"rings", "dots", "squares"},
	*const MIRRORS[] = {"none", "sides", "ends", "four"}, *const PART_KINDS[] = {"chip", "round", "strip", "hole", "bare"};
static const CircuitPart USUAL_PART = {.x = 0.5, .y = 0.5, .size = 0.3, .stretch = 1.3};
static const OwnList PARTS = {"parts", offsetof(Circuit, parts), offsetof(Circuit, part_count), sizeof(CircuitPart), MOST_CIRCUIT_PARTS, &USUAL_PART,
	GROUP(PART), "kind", offsetof(CircuitPart, kind), PART_KINDS, 5, 0, NULL};

Circuit circuit_default(void) {
	return (Circuit){.fullness = 0.6, .trace_length = 26, .straightness = 0.6, .togetherness = 0.6, .trace_width = 0.26, .width_variation = 0.15,
		.accent_share = 0.12, .pad_size = 0.72, .chip_size = 1, .chip_detail = 0.6, .part_share = 0.12, .drawn = 1, .light_share = 0.3, .light_length = 5,
		.light_rounds = 1, .glow = 0.8};
}

#define BLACK 0x1000000 /* a 0 would end the list */
static const uint32_t OWN_SETS[12][6] = {
	{0x07261f, 0x1f8f6b, 0xf2c45a, 0x0c0d10},           /* Green board */
	{0x0a0f24, 0x2f5bd8, 0x8fd3ff, 0x05070f, 0xffffff}, /* Midnight */
	{0x1a0f0c, 0xb5562f, 0xf7b183, 0x090505},           /* Bare copper */
	{0xf3f4f1, 0xc3cbc9, 0x1d2a30, 0x1d2a30, 0xff5a36}, /* White board */
	{0xa81b1b, 0xe0543f, 0xffe1b8, 0x240606},           /* Red solder */
	{0x1d0b36, 0x6b35c9, 0xf0b429, 0x0c0417, 0xff7ad9}, /* Purple lab */
	{0x1546a0, 0x8fb8f5, 0xffffff, 0x0d3079},           /* Blue mask */
	{0xf6f1e7, 0x17181c},                               /* Single ink */
	{0x050a07, 0x0f7a3d, 0x58ff9b, BLACK},              /* Terminal */
	{0xffd9e6, 0xff6f9c, 0x3b2a8c, 0x3b2a8c, 0xffffff}, /* Candy board */
	{0x120d06, 0x7a4a0e, 0xffb52e, 0x050301, 0xfff0c4}, /* Amber */
	{0xdff1ec, 0x4fb3a5, 0x0f3d4c, 0x0f3d4c, 0xff7a59}, /* Sea glass */
};

static double rounded(double x) { return js_round(x * 1000) / 1000 + 0.0; }

/* A style as it is most of the time, often with one odd thing more. */
void circuit_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const int16_t ANGLES[] = {45, 90, -45, 30, 180};
	Circuit *c = &p->circuit;
	for (int i = 0; i < 4; i++) throw_group(thrown, &OWN[i], c);
	double r[12];
	for (int i = 0; i < 12; i++) r[i] = rng_next(rng);
	const double odd = r[4], much = r[5], turned = r[6], round = r[10];
	p->variant = pick_by(r[0], BOARD_STYLES);
	if (r[2] < 0.9 && !in_set) wear_own(p, OWN_SETS[pick_by(r[1], 12)]);
	p->size = js_round(15 + pow(r[3], 1.7) * 27);
	p->count = 1 + (int)(r[7] * (p->variant == BOARD_MODULES ? 14 : p->variant == BOARD_SCATTERED ? 6 : 4));
	p->angle = turned < 0.7 ? 0 : ANGLES[(int)(turned * 997) % 5];
	p->has_lines = false;
	c->trace_width = rounded(0.2 + r[8] * 0.2);
	c->corner_rounding = round < 0.3 ? rounded(round / 0.3) : 0;
	c->light_share = rounded(r[9] * 0.5), c->glow = rounded(0.5 + r[11] * 0.7);
	const int one = odd < 0.55 ? pick_by(odd / 0.55, 14) : -1;
	if (one == 7 || one == 8) c->pad_size = c->part_share = c->light_share = 0;
	switch (one) {
	case 0: c->mirror = much < 0.5 ? MIRROR_SIDES : MIRROR_FOUR; break;
	case 1: c->mirror = MIRROR_FOUR; break;
	case 2: c->bulge = rounded(much < 0.5 ? 0.3 + much : -0.1 - much * 0.5); break;
	case 3: c->melt = rounded(0.15 + much * 0.5), c->corner_rounding = 0.6; break;
	case 4: c->relief = rounded(0.4 + much * 0.5); break;
	case 5: c->drawn_as = TRACED_HOLLOW, c->trace_width = 0.6; break;
	case 6: c->coloring = TRACED_BY_BUNDLE, c->corner_rounding = 1, c->trace_width = 0.55; break;
	case 7: c->coloring = TRACED_ACROSS, c->corner_rounding = 1, c->trace_width = 0.8; break;
	case 8: c->coloring = TRACED_BY_LENGTH, c->corner_rounding = 1, c->trace_width = 0.7; break;
	case 9: c->via_share = 1, c->fullness = 0.25, c->togetherness = 1; break;
	case 10: c->corners = WAYS_SQUARE; break;
	case 11: c->corners = WAYS_HEX; break;
	case 12: c->windings = rounded(0.2 + much * 0.4); break;
	case 13: c->chip_detail = 1; break;
	default: break;
	}
}

enum LinkRead circuit_from(const Members *top, Pattern *p) {
	Reader at;
	Members m;
	Circuit *c = &p->circuit;
	if (!member(top, "circuitBoard", &at)) return LINK_READ;
	if (!read_object(&at, &m)) return LINK_NOT;
	for (int i = 0; i < 4; i++)
		if (!own_of(&m, &OWN[i], c)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "corners", WAYS, 4, &c->corners);
	if (read == LINK_READ) read = name_of(&m, "traceStyle", DRAWN_AS, 4, &c->drawn_as);
	if (read == LINK_READ) read = name_of(&m, "traceColoring", COLORINGS, 4, &c->coloring);
	if (read == LINK_READ) read = name_of(&m, "pads", PADS, 3, &c->pads);
	if (read == LINK_READ) read = name_of(&m, "mirror", MIRRORS, 4, &c->mirror);
	return read == LINK_READ ? lists_from(&m, &PARTS, 1, c) : read;
}

void circuit_put(Writer *w, const Pattern *p) {
	const Circuit *c = &p->circuit;
	put_own(w, &OWN[0], c, ",\"circuitBoard\":{");
	put(w, ",\"corners\":\"%s\"", WAYS[c->corners]);
	put_own(w, &OWN[1], c, ",");
	put(w, ",\"traceStyle\":\"%s\",\"traceColoring\":\"%s\"", DRAWN_AS[c->drawn_as], COLORINGS[c->coloring]);
	put_own(w, &OWN[2], c, ",");
	put(w, ",\"pads\":\"%s\"", PADS[c->pads]);
	put_own(w, &OWN[3], c, ",");
	put(w, ",\"mirror\":\"%s\"", MIRRORS[c->mirror]);
	put_lists(w, &PARTS, 1, c, ",");
	put(w, "}");
}
