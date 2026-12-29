#include <math.h>

#include "kinds.h"
#include "own.h"

/* What Coral is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
/* What's thrown is in hundredths. */
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "coral.";

/* In the order that Linjal's schema has them in, but for its choices, which are in among them. */
#define HELD Coral
static const Own LIVED[] = {
	PLAIN("grown", grown, 0, 1),
	THROWN("reach", reach, 0.02, 1.5, 35, 75),
};
static const Own STARTED[] = {
	THROWN("startSize", start_size, 0.05, 4, 70, 130),
};
static const Own FOLDED[] = {
	THROWN("crowding", crowding, 0, 1, 15, 95),
	PLAIN("growthBias", growth_bias, 0, 1),
	THROWN("stiffness", stiffness, 0, 1, 20, 60),
	PLAIN("boxiness", boxiness, 0, 1),
	PLAIN("twist", twist, -1, 1),
	PLAIN("current", current, 0, 1),
	PLAIN("currentSize", current_size, 0.05, 4),
	WHOLE("symmetry", symmetry, 1, 16),
	PLAIN("inset", inset, -0.5, 0.45),
};
static const Own SHOWN[] = {
	THROWN("fatness", fatness, -1, 1, -20, 20),
	WHOLE("layerCount", layer_count, 0, 9),
	THROWN("layerGap", layer_gap, 0.02, 0.6, 10, 18),
	PLAIN("bristleLength", bristle_length, 0, 3),
	PLAIN("bristleSpacing", bristle_spacing, 1, 12),
	THROWN("bristleWidth", bristle_width, 0.02, 1, 10, 16),
	PLAIN("relief", relief, 0, 1),
	THROWN("ripple", ripple, 0, 1, 25, 50),
	THROWN("rippleLength", ripple_length, 0.05, 4, 50, 100),
	THROWN("sway", sway, 0, 3, 20, 60),
};
#undef HELD
#define HELD CoralPiece
static const Own PIECE[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 3),
	PLAIN("turn", turn, -360, 360),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(LIVED), GROUP(STARTED), GROUP(FOLDED), GROUP(SHOWN)};

/* What it starts from, and what's put in by hand: the same but for the first and the last. */
static const char *const STARTS[] = {"auto", "circle", "ring", "square", "triangle", "star", "heart", "bar", "stone"},
	*const GROWS[] = {"auto", "everywhere", "tips", "outside", "patches", "along"}, *const DRAWN_AS[] = {"filled", "lines", "dots"},
	*const COLORINGS[] = {"auto", "across", "outward", "each", "one"}, *const MIRRORS[] = {"none", "sides", "ends", "four"};
static const CoralPiece USUAL_PIECE = {.x = 0.5, .y = 0.5, .size = 0.16};
static const OwnList PIECES = {"pieces", offsetof(Coral, pieces), offsetof(Coral, piece_count), sizeof(CoralPiece), MOST_CORAL_PIECES, &USUAL_PIECE,
	GROUP(PIECE), "kind", offsetof(CoralPiece, kind), STARTS + 1, 8, 0, NULL};

Coral coral_default(void) {
	return (Coral){.grown = 1, .reach = 0.55, .start_size = 1, .crowding = 0.5, .growth_bias = 0.8, .stiffness = 0.4, .current_size = 1, .symmetry = 1,
		.inset = 0.05, .layer_gap = 0.14, .bristle_spacing = 2, .bristle_width = 0.12, .ripple = 0.35, .ripple_length = 0.7, .sway = 0.35};
}

static const uint32_t OWN_SETS[12][5] = {
	{0xffe9dc, 0xff7a59, 0xc2335b},           /* Living coral */
	{0x04182b, 0xff5d8f, 0xffb86b, 0x7ce0d3}, /* Deep reef */
	{0x1b0f3b, 0x8b5cf6, 0xf472b6, 0xfde68a}, /* Sea fan */
	{0x1a1a1c, 0xefe9dc},                     /* Bone */
	{0xeef7d8, 0x3f8f3a, 0xa6d64b},           /* Lettuce */
	{0x0b3b5a, 0xff7a1a, 0xffffff, 0xffc34d}, /* Clownfish */
	{0xf5f0e6, 0x1b1d22},                     /* Pen and paper */
	{0xffd6ec, 0xff4fa3, 0x6a35ff},           /* Candy reef */
	{0x0c2420, 0x2f9e78, 0xc9f299, 0xffd166}, /* Kelp */
	{0x2a0f2e, 0xe8435a, 0xff9a5a, 0xffe08a}, /* Sunset flats */
	{0xe8f3fb, 0x2b6cb0, 0x7fd0f5},           /* Ice bloom */
	{0xf7d9d4, 0x7a1236, 0xd13a5e},           /* Beetroot */
};

static double rounded(double x) { return js_round(x * 100) / 100 + 0.0; }

/* A style as it is most of the time, often with one odd thing more. */
void coral_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const int16_t ANGLES[] = {45, 90, -45, 30, 180};
	Coral *c = &p->coral;
	for (int i = 0; i < 4; i++) throw_group(thrown, &OWN[i], c);
	double r[11];
	for (int i = 0; i < 11; i++) r[i] = rng_next(rng);
	const double odd = r[4], much = r[5], turned = r[6];
	p->variant = pick_by(r[0], CORAL_STYLES);
	if (r[2] < 0.9 && !in_set) wear_own(p, OWN_SETS[pick_by(r[1], 12)]);
	p->size = js_round(9 + pow(r[3], 1.6) * 24);
	p->count = p->variant == CORAL_REEF ? 4 + floor(r[7] * 6) : 3 + floor(r[7] * 7);
	p->angle = turned < 0.4 ? 0 : ANGLES[(int)(turned * 997) % 5];
	p->has_lines = false;
	c->reach = rounded(p->variant == CORAL_BRAIN ? 0.55 : 0.4 + r[8] * 0.35);
	c->fatness = rounded(-0.2 + r[9] * 0.4), c->ripple = rounded(0.25 + r[10] * 0.35);
	switch (odd < 0.55 ? pick_by(odd / 0.55, 14) : -1) {
	case 0: c->boxiness = rounded(0.6 + much * 0.4); break;
	case 1: case 2: c->twist = rounded((much < 0.5 ? -1 : 1) * (0.6 + fmod(much, 0.5) * 0.8)); break;
	case 3: c->relief = rounded(0.4 + much * 0.5); break;
	case 4: c->mirror = much < 0.4 ? MIRROR_SIDES : MIRROR_FOUR; break;
	case 5: c->symmetry = 3 + floor(much * 6); break;
	case 6: c->layer_count = 4 + floor(much * 5), c->layer_gap = 0.1; break;
	case 7: c->fatness = rounded(0.6 + much * 0.35); break;
	case 8: c->fatness = rounded(-0.6 - much * 0.3); break;
	case 9: c->current = rounded(0.3 + much * 0.5); break;
	case 10: c->grows_at = GROWS_IN_PATCHES; break;
	case 11: c->grows_at = GROWS_AT_TIPS, c->growth_bias = 1; break;
	case 12: c->grown = rounded(0.35 + much * 0.35); break;
	case 13: c->bristle_length = rounded(0.5 + much), c->bristle_spacing = 1; break;
	default: break;
	}
}

enum LinkRead coral_from(const Members *top, Pattern *p) {
	Reader at;
	Members m;
	Coral *c = &p->coral;
	if (!member(top, "coral", &at)) return LINK_READ;
	if (!read_object(&at, &m)) return LINK_NOT;
	for (int i = 0; i < 4; i++)
		if (!own_of(&m, &OWN[i], c)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "startsFrom", STARTS, 8, &c->starts_from);
	if (read == LINK_READ) read = name_of(&m, "growsAt", GROWS, 6, &c->grows_at);
	if (read == LINK_READ) read = name_of(&m, "drawnAs", DRAWN_AS, 3, &c->drawn_as);
	if (read == LINK_READ) read = name_of(&m, "coloring", COLORINGS, 5, &c->coloring);
	if (read == LINK_READ) read = name_of(&m, "mirror", MIRRORS, 4, &c->mirror);
	return read == LINK_READ ? lists_from(&m, &PIECES, 1, c) : read;
}

void coral_put(Writer *w, const Pattern *p) {
	const Coral *c = &p->coral;
	put_own(w, &OWN[0], c, ",\"coral\":{");
	put(w, ",\"startsFrom\":\"%s\"", STARTS[c->starts_from]);
	put_own(w, &OWN[1], c, ",");
	put(w, ",\"growsAt\":\"%s\"", GROWS[c->grows_at]);
	put_own(w, &OWN[2], c, ",");
	put(w, ",\"drawnAs\":\"%s\",\"coloring\":\"%s\"", DRAWN_AS[c->drawn_as], COLORINGS[c->coloring]);
	put_own(w, &OWN[3], c, ",");
	put(w, ",\"mirror\":\"%s\"", MIRRORS[c->mirror]);
	put_lists(w, &PIECES, 1, c, ",");
	put(w, "}");
}
