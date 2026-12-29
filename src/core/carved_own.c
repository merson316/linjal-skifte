#include <string.h>

#include "kinds.h"
#include "throws.h"

/* What Carved is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "carved.";

/* In the order that Linjal's schema has them in, up to its colours and after them. */
#define HELD Carved
static const Own LAND[] = {
	THROWN("scale", scale, 0.2, 5, 75, 135, 1),
	THROWN("winding", winding, 0, 2, 15, 90, 1),
	THROWN("bunching", bunching, 0, 1, 10, 95, 1),
	{"bunchCount", offsetof(Carved, bunch_count), 1, 8, 1, 4, 1, 1, 1, true},
	THROWN("depth", depth, 0, 1, 6, 24, 1),
	THROWN("depthGrowth", depth_growth, -1, 2, -40, 80, 0.3),
	PLAIN("fallAngle", fall_angle, -360, 360),
	PLAIN("spread", spread, -2, 2),
	PLAIN("spreadX", spread_x, -1, 2),
	PLAIN("spreadY", spread_y, -1, 2),
	WHOLE("bandCount", band_count, 0, 16),
	THROWN("darkness", darkness, 0, 1, 50, 100, 1),
	{"lightAngle", offsetof(Carved, light_angle), -360, 360, -170, -10, 1, 1, 1, false},
	THROWN("contrast", contrast, 0, 1, 35, 95, 1),
	THROWN("rimStrength", rim_strength, 0, 1, 0, 90, 1),
	THROWN("rimWidth", rim_width, 0.2, 8, 60, 180, 1),
	THROWN("shadowStrength", shadow_strength, 0, 1, 25, 90, 1),
	THROWN("shadowLength", shadow_length, 0, 1, 4, 16, 1),
	THROWN("topShade", top_shade, 0, 1, 15, 70, 1),
};
static const Own WORN[] = {
	THROWN("roughness", roughness, 0, 1, 0, 30, 1),
	THROWN("angularity", angularity, 0, 1, 10, 40, 0.12),
	THROWN("wear", wear, 0, 1, 0, 30, 1),
	THROWN("wearSize", wear_size, 0.1, 6, 60, 200, 1),
	THROWN("fade", fade, 0, 1, 0, 25, 1),
	PLAIN("sheetMargin", sheet_margin, 0, 0.45),
	THROWN("tornEdge", torn_edge, 0, 1, 10, 90, 1),
};
static const Own PAPER[] = {
	THROWN("paperStrength", paper_strength, 0, 1, 15, 50, 1),
	PLAIN("paperSize", paper_size, 0.25, 16),
};
#undef HELD
#define HELD CarvedPillar
static const Own PILLAR[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 3),
	PLAIN("turn", turn, -360, 360),
	PLAIN("height", height, 0, 8),
	WHOLE("colorNumber", color_number, 1, 64),
	WHOLE("ringCount", ring_count, 0, 8),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(LAND), GROUP(WORN), GROUP(PAPER)};
static const char *const KIND_NAMES[] = {"round", "square", "triangle", "star", "heart", "ring", "cross", "drop"},
	*const COLORINGS[] = {"turns", "height", "walls"};
static const CarvedPillar USUAL_PILLAR = {.x = 0.5, .y = 0.5, .size = 0.2, .height = 1, .color_number = 3};
static const OwnList PILLARS = {"pillars", offsetof(Carved, pillars), offsetof(Carved, pillar_count), sizeof(CarvedPillar), MOST_PILLARS, &USUAL_PILLAR,
	GROUP(PILLAR), "kind", offsetof(CarvedPillar, kind), KIND_NAMES, PILLAR_KINDS, offsetof(CarvedPillar, is_in_front), "isInFront"};

Carved carved_default(void) {
	return (Carved){.deals_pillars = true, .scale = 1, .winding = 0.4, .bunching = 0.5, .bunch_count = 2, .depth = 0.12, .fall_angle = 90, .spread_x = 0.5,
		.spread_y = 0.5, .darkness = 0.75, .light_angle = -120, .contrast = 0.6, .rim_strength = 0.5, .rim_width = 1, .shadow_strength = 0.5,
		.shadow_length = 0.08, .top_shade = 0.35, .roughness = 0.12, .wear = 0.25, .wear_size = 1, .fade = 0.15, .torn_edge = 0.3, .paper_strength = 0.35,
		.paper_size = 1.6};
}

static const uint32_t OWN_SETS[12][5] = {
	{0x25252b, 0xddd5c0, 0xd32b38},           /* Plaster */
	{0x12304c, 0xebe4d1, 0xf2a33a},           /* Night harbor */
	{0xefe7d6, 0xc9492f, 0x1f3a4d},           /* Terracotta */
	{0x17443a, 0xd3e2bd, 0xff6b4a},           /* Moss garden */
	{0x321d47, 0xeabfce, 0xffd24a},           /* Plum cake */
	{0xe8a917, 0x3a2115, 0xf6ead0, 0x2f7d86}, /* Mustard */
	{0x0f6f78, 0xf3ecd8, 0x0b2b3a, 0xff7f50}, /* Swimming hole */
	{0xefeae0, 0xd9d2c4, 0x2b5fd9},           /* Paper model */
	{0x18181b, 0xece6d8, 0xf4c430},           /* Taxi rank */
	{0xf7c9a8, 0xe4663f, 0x7c2433, 0x2c3f6b}, /* Peach pit */
	{0xbfe3d0, 0x1d3f3a, 0xf6f1e2, 0xe2574c}, /* Mint tin */
	{0x2947a9, 0xdfe6f5, 0xf7b32b},           /* Blue clay */
};

/* Ways of seeing a land that go together, so no two throws need look alike. */
enum { CLOSE_BY = 2, FROM_ABOVE, DEEP_WELL, LEANING_OUT, LEANING_IN, LAYERS_OF_ROCK, FALLING_ASIDE, COLORED_DARK, FLAT_ON_TOP, ALL_THE_WAY_UP, VIEWS, A_PRINT };
#define LOOK(look, how, field, low, high) {offsetof(Carved, field), look, how, low, high}
static const LookThrow LOOKS[] = {
	LOOK(CLOSE_BY, LOOK_BETWEEN, scale, 1600, 2400), LOOK(CLOSE_BY, LOOK_BETWEEN, depth, 200, 420),
	LOOK(FROM_ABOVE, LOOK_BETWEEN, depth, 0, 30), LOOK(FROM_ABOVE, LOOK_BETWEEN, shadow_length, 30, 80),
	LOOK(DEEP_WELL, LOOK_BETWEEN, depth, 350, 700), LOOK(DEEP_WELL, LOOK_BETWEEN, depth_growth, -500, 600), LOOK(DEEP_WELL, LOOK_SET, darkness, 1000, 0),
	LOOK(LEANING_OUT, LOOK_BETWEEN, spread, 600, 1700), LOOK(LEANING_OUT, LOOK_BETWEEN, spread_x, 200, 800),
	LOOK(LEANING_OUT, LOOK_BETWEEN, spread_y, 0, 600), LOOK(LEANING_OUT, LOOK_BETWEEN, depth, 120, 260),
	LOOK(LEANING_IN, LOOK_BETWEEN, spread, -1400, -600), LOOK(LEANING_IN, LOOK_BETWEEN, depth, 100, 200),
	LOOK(LAYERS_OF_ROCK, LOOK_WHOLE, band_count, 3, 9), LOOK(LAYERS_OF_ROCK, LOOK_BETWEEN, depth, 200, 420),
	LOOK(LAYERS_OF_ROCK, LOOK_BETWEEN, darkness, 300, 700),
	LOOK(FALLING_ASIDE, LOOK_BETWEEN, depth, 120, 300),
	LOOK(COLORED_DARK, LOOK_BETWEEN, depth, 140, 320), LOOK(COLORED_DARK, LOOK_BETWEEN, darkness, 750, 1000),
	LOOK(FLAT_ON_TOP, LOOK_BETWEEN, depth, 120, 300),
	LOOK(ALL_THE_WAY_UP, LOOK_BETWEEN, depth, 40, 160),
	LOOK(A_PRINT, LOOK_BETWEEN, sheet_margin, 40, 90), LOOK(A_PRINT, LOOK_BETWEEN, wear, 200, 420), LOOK(A_PRINT, LOOK_BETWEEN, fade, 150, 400),
	LOOK(A_PRINT, LOOK_BETWEEN, roughness, 150, 500),
};

void carved_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint32_t SHADES[] = {0x3b0f5c, 0x7a0f2e, 0x0d3b66, 0x0a4b3a, 0x8a1c6b, 0xb3261e};
	static const uint8_t FALLS[] = {45, 135, 60, 120, 0, 180};
	Carved *c = &p->carved;
	for (int i = 0; i < 3; i++) throw_group(thrown, &OWN[i], c);
	Rng by = rng_make(floor(rng_next(rng) * 1e9));
	const int set = pick_by(rng_next(&by), 12);
	const bool is_print = throw_chance(&by, 0.22);
	const int view = pick_by(rng_next(&by), VIEWS);
	if (view == FALLING_ASIDE) c->fall_angle = FALLS[pick_by(rng_next(&by), 6)];
	if (view == COLORED_DARK) {
		const uint32_t shade = SHADES[pick_by(rng_next(&by), 6)];
		c->shade_color = (Rgba){(uint8_t)(shade >> 16), (uint8_t)(shade >> 8), (uint8_t)shade, 255};
	}
	c->coloring = view == FLAT_ON_TOP ? CARVED_BY_WALLS : view == ALL_THE_WAY_UP ? CARVED_BY_HEIGHT : CARVED_BY_TURNS;
	throw_look(&by, LOOKS, sizeof LOOKS / sizeof *LOOKS, view, c);
	if (throw_chance(&by, 0.8) && !in_set) wear_own(p, OWN_SETS[set]);
	if (is_print) throw_look(&by, LOOKS, sizeof LOOKS / sizeof *LOOKS, A_PRINT, c);
}

enum LinkRead carved_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	Carved *c = &p->carved;
	if (!member(top, "carved", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !flag_of(&m, "dealsPillars", &c->deals_pillars) || !color_or_none(&m, "shadeColor", &c->shade_color) ||
		!color_or_none(&m, "sheetColor", &c->sheet_color)) return LINK_NOT;
	for (int i = 0; i < 3; i++)
		if (!own_of(&m, &OWN[i], c)) return LINK_NOT;
	const enum LinkRead read = name_of(&m, "coloring", COLORINGS, 3, &c->coloring);
	return read == LINK_READ ? lists_from(&m, &PILLARS, 1, c) : read;
}

void carved_put(Writer *w, const Pattern *p) {
	const Carved *c = &p->carved;
	put_own(w, &OWN[0], c, ",\"carved\":{");
	put(w, ",\"coloring\":\"%s\"", COLORINGS[c->coloring]);
	put_color(w, "shadeColor", c->shade_color);
	put_own(w, &OWN[1], c, ",");
	put_color(w, "sheetColor", c->sheet_color);
	put_own(w, &OWN[2], c, ",");
	put_lists(w, &PILLARS, 1, c, ",");
	put(w, ",\"dealsPillars\":%s}", c->deals_pillars ? "true" : "false");
}
