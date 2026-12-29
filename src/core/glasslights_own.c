#include "kinds.h"
#include "own.h"

/* What Glass lights is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "glassLights.";

/* In the order that Linjal's schema has them in, up to how they mix and after it. */
#define HELD GlassLights
static const Own LIGHT[] = {
	PLAIN("turn", turn, -180, 180),
	THROWN("scale", scale, 0.1, 4, 85, 120),
	THROWN("brightness", brightness, 0, 4, 90, 135),
	THROWN("rimWidth", rim_width, 0.04, 1, 25, 75),
	PLAIN("litShare", lit_share, 0.05, 1),
	PLAIN("split", split, 0, 1),
	{"filmBands", offsetof(GlassLights, film_bands), 0, 8, 0.8, 3, 0.1, 1, 1, false},
	THROWN("film", film, 0, 1, 0, 25),
	{"echoCount", offsetof(GlassLights, echo_count), 0, MOST_GLASS_ECHOES, 1, 4, 1, 1, 1, true},
	THROWN("echoStrength", echo_strength, 0, 1, 40, 80),
	THROWN("lopsided", lopsided, -1, 1, 15, 80),
	THROWN("glow", glow, 0, 1, 15, 60),
	THROWN("sparkAmount", spark_amount, 0, 1, 0, 45),
	THROWN("hazeStrength", haze_strength, 0, 1, 0, 35),
};
static const Own REST[] = {
	PLAIN("squash", squash, -0.8, 0.8),
	WHOLE("cornerCount", corner_count, 3, 9),
	PLAIN("angularity", angularity, 0, 1),
	WHOLE("wobbleCount", wobble_count, 2, 16),
	PLAIN("wobbleDepth", wobble_depth, 0, 0.5),
	PLAIN("swirl", swirl, -720, 720),
	WHOLE("trailCount", trail_count, 0, 8),
	PLAIN("trailStep", trail_step, 0, 2),
	PLAIN("drift", drift, 0, 1),
	THROWN("grainStrength", grain_strength, 0, 1, 10, 30),
	PLAIN("grainSize", grain_size, 0.5, 8),
};
#undef HELD
#define HELD GlassPiece
static const Own PIECE[] = {
	PLAIN("x", x, -3, 4),
	PLAIN("y", y, -3, 4),
	PLAIN("size", size, 0.01, 8),
	PLAIN("strength", strength, 0, 3),
	PLAIN("rim", rim, 0.1, 4),
	PLAIN("film", film, 0, 1),
	PLAIN("turn", turn, -360, 360),
	PLAIN("angle", angle, -360, 360),
	PLAIN("colorShift", color_shift, -2, 2),
	WHOLE("pace", pace, -8, 8),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(LIGHT), GROUP(REST)};

static const char *const SHAPE_NAMES[] = {"auto", "bubble", "triangle", "square", "star", "flower", "heart", "drop", "blob", "mixed"};
static const char *const MIXING_NAMES[] = {"auto", "light", "ink"};
static const OwnList PIECE_LIST = {"pieces", offsetof(GlassLights, pieces), offsetof(GlassLights, piece_count), sizeof(GlassPiece), MOST_GLASS_PIECES,
	&USUAL_GLASS_PIECE, GROUP(PIECE), "shape", offsetof(GlassPiece, shape), SHAPE_NAMES, 1 + GLASS_SHAPES, 0, NULL};

const GlassPiece USUAL_GLASS_PIECE = {.x = 0.5, .y = 0.5, .size = 0.5, .strength = 1, .rim = 1, .pace = 1};

GlassLights glass_lights_default(void) {
	return (GlassLights){.deals_pieces = true, .scale = 1, .brightness = 1, .rim_width = 0.45, .lit_share = 0.45, .split = 0.35, .film_bands = 1.5,
		.film = 0.12, .echo_count = 2, .echo_strength = 0.55, .lopsided = 0.45, .glow = 0.35, .spark_amount = 0.25, .haze_strength = 0.2,
		.corner_count = 3, .wobble_count = 5, .trail_step = 0.3, .drift = 0.25, .grain_strength = 0.2, .grain_size = 1.1};
}

/* The ground, then the lights from the inside of a rim to its outside. */
static const uint32_t OWN_SETS[8][6] = {
	{0x050508, 0xff3322, 0x2fe07a, 0x3a46ff},           /* White light */
	{0x070406, 0xff5a1f, 0xffb03a, 0xd02bd8, 0x1fc8c0}, /* Oil and gold */
	{0x02060c, 0x0f6bff, 0x18e0d0, 0x8a4dff, 0xf4ffd8}, /* Midnight zone */
	{0x08040c, 0xff2f9a, 0x7a3cff, 0x38c6ff},           /* Magenta glass */
	{0x080302, 0xff2a10, 0xff8a1e, 0xffe6a8},           /* Blown glass */
	{0x04050a, 0xff4a2a, 0x26b8ff},                     /* Two lamps */
	{0x05060a, 0x5f7cff, 0xc8d8ff},                     /* Moon glass */
	{0xf4f1ea, 0xff5f7e, 0xffb52e, 0x3aa7e8, 0x7a58d8}, /* Soap on paper */
};

/* As often bubbles as anything else, and at most one thing bent out of shape. */
void glass_lights_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint8_t LAYOUTS[] = {GLASS_LOOSE, GLASS_LOOSE, GLASS_HORIZON, GLASS_HORIZON, GLASS_PLANET, GLASS_NESTED, GLASS_FROTH, GLASS_STRING};
	/* The fewest pieces of each layout, and how many more there can be. */
	static const uint8_t COUNTS[][2] = {{3, 5}, {3, 3}, {3, 4}, {3, 4}, {7, 9}, {5, 6}};
	GlassLights *g = &p->glass_lights;
	for (int i = 0; i < 2; i++) throw_group(thrown, &OWN[i], g);
	double t[10];
	for (int i = 0; i < 10; i++) t[i] = rng_next(rng);
	const double warp = t[4], much = t[5], split = t[7], which = t[9];
	p->variant = LAYOUTS[pick_by(t[0], sizeof LAYOUTS)];
	p->count = COUNTS[p->variant][0] + pick_by(t[3], COUNTS[p->variant][1] + 1);
	p->angle = js_round(t[8] * 72) * 5;
	if (t[1] < 0.97 && !in_set) wear_own(p, OWN_SETS[pick_by(t[2], 8)]);
	g->lit_share = js_round((0.25 + t[6] * 0.45) * 1000) / 1000;
	g->split = js_round((0.2 + split * 0.4) * 1000) / 1000;
	g->shape = which < 0.45 ? GLASS_BUBBLE : GLASS_TRIANGLE + pick_by((which - 0.45) / 0.55, GLASS_SHAPES);
	/* A shape is enough by itself: bent as well, it can't be told what it is. */
	switch (g->shape == GLASS_BUBBLE && warp < 0.36 ? pick_by(warp / 0.36, 6) : -1) {
	case 0: g->squash = (much - 0.5) * 0.9; break;
	case 1: g->angularity = 1; break;
	case 2: g->angularity = 0.45 + much * 0.55, g->corner_count = 3 + pick_by(split, 4); break;
	case 3: g->wobble_depth = 0.03 + much * 0.12, g->wobble_count = 3 + pick_by(split, 7); break;
	case 4: g->swirl = 90 + much * 270; break;
	case 5: g->trail_count = 3 + pick_by(much, 4), g->trail_step = 0.12 + split * 0.3; break;
	default: break;
	}
}

enum LinkRead glass_lights_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	GlassLights *g = &p->glass_lights;
	if (!member(top, "glassLights", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !flag_of(&m, "dealsPieces", &g->deals_pieces) || !own_of(&m, &OWN[0], g) || !own_of(&m, &OWN[1], g)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "shape", &SHAPE_NAMES[1], 1 + GLASS_SHAPES, &g->shape);
	if (read == LINK_READ) read = name_of(&m, "mixing", MIXING_NAMES, 3, &g->mixing);
	return read == LINK_READ ? lists_from(&m, &PIECE_LIST, 1, g) : read;
}

void glass_lights_put(Writer *w, const Pattern *p) {
	const GlassLights *g = &p->glass_lights;
	put(w, ",\"glassLights\":{\"dealsPieces\":%s", g->deals_pieces ? "true" : "false");
	put_lists(w, &PIECE_LIST, 1, g, ",");
	put(w, ",\"shape\":\"%s\"", SHAPE_NAMES[1 + g->shape]);
	put_own(w, &OWN[0], g, ",");
	put(w, ",\"mixing\":\"%s\"", MIXING_NAMES[g->mixing]);
	put_own(w, &OWN[1], g, ",");
	put(w, "}");
}
