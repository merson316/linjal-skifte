#include "color.h"
#include "kinds.h"
#include "throws.h"

/* What Wireframe is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, step) {name, offsetof(HELD, field), least, most, low, high, step, 100, 1, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "wireframe.";

/* In the order that Linjal's schema has them in, up to what they're coloured by and after it. */
#define HELD Wireframe
static const Own LINES[] = {
	PLAIN("zoom", zoom, 0.1, 6),
	PLAIN("tilt", tilt, -360, 360),
	PLAIN("turn", turn, -360, 360),
	PLAIN("perspective", perspective, 0, 1),
	THROWN("lineWidth", line_width, 0.05, 12, 80, 160, 5),
	PLAIN("outlineWidth", outline_width, 0, 8),
	PLAIN("behind", behind, 0, 1),
	THROWN("fade", fade, 0, 1, 30, 80, 1),
	THROWN("thinning", thinning, 0, 1, 10, 60, 1),
	PLAIN("shade", shade, 0, 1),
	PLAIN("lightAngle", light_angle, -360, 360),
	PLAIN("pointSize", point_size, 0, 20),
};
static const Own REST[] = {
	PLAIN("roundness", roundness, 0, 1),
	PLAIN("burst", burst, 0, 2),
	PLAIN("melt", melt, 0, 1),
	PLAIN("loss", loss, 0, 1),
	WHOLE("echoCount", echo_count, 0, 12),
	PLAIN("echoStrength", echo_strength, 0, 1),
	PLAIN("echoTurn", echo_turn, -180, 180),
	PLAIN("echoShift", echo_shift, 0, 1),
	PLAIN("echoAngle", echo_angle, -360, 360),
	WHOLE("starCount", star_count, 0, 600),
	THROWN("wear", wear, 0, 1, 0, 25, 1),
	PLAIN("shake", shake, 0, 1),
	PLAIN("misprint", misprint, 0, 1),
	THROWN("washed", washed, 0, 1, 0, 30, 1),
};
#undef HELD
#define HELD WireThing
static const Own THING[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 5),
	PLAIN("nearness", nearness, -8, 1),
	PLAIN("tilt", tilt, -360, 360),
	PLAIN("turn", turn, -360, 360),
	PLAIN("roll", roll, -360, 360),
	WHOLE("lineCount", line_count, 1, 120),
	PLAIN("form", form, 0, 1),
	PLAIN("tallness", tallness, 0.05, 6),
	PLAIN("twist", twist, -2, 2),
	WHOLE("colorNumber", color_number, 1, 64),
	WHOLE("spin", spin, -8, 8),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(LINES), GROUP(REST)};
static const char *const SHAPE_NAMES[] = {"cube", "pyramid", "octahedron", "dodecahedron", "icosahedron", "crystal", "globe", "ring", "knot", "band", "vase",
	"shell", "disc", "spiral", "funnel", "tunnel", "land", "ripples", "city", "hypercube", "sun"}, *const COLORED_BY[] = {"thing", "depth", "height"};
const WireThing USUAL_WIRE_THING = {.shape = WIRE_ICOSAHEDRON, .x = 0.5, .y = 0.5, .size = 0.7, .tilt = 20, .turn = 30, .line_count = 1, .form = 0.5, .tallness = 1,
	.color_number = 2, .spin = 1};
static const OwnList THINGS = {"things", offsetof(Wireframe, things), offsetof(Wireframe, thing_count), sizeof(WireThing), MOST_WIRE_THINGS, &USUAL_WIRE_THING,
	GROUP(THING), "shape", offsetof(WireThing, shape), SHAPE_NAMES, WIRE_SHAPES, .placed_at = 0};

Wireframe wireframe_default(void) {
	return (Wireframe){.deals_things = true, .zoom = 1, .perspective = 0.45, .line_width = 1, .outline_width = 1, .fade = 0.5, .thinning = 0.3,
		.light_angle = -45, .echo_strength = 0.5, .echo_turn = 8, .echo_angle = -90, .wear = 0.1};
}

static const uint32_t OWN_SETS[12][5] = {
	{0x06110c, 0x5dffb0, 0xd6ffe9},           /* Radar green */
	{0x140c05, 0xffb13d, 0xffe6b0},           /* Warm phosphor */
	{0x07060f, 0x4be1ff, 0xff4fa3, 0xffe45c}, /* Vector arcade */
	{0x16407f, 0xeef4ff, 0xa9ccff, 0xffd37a}, /* Drawing office */
	{0xf3ede0, 0x2a2a2e, 0xa33b2a},           /* Pencil and paper */
	{0x0e0e10, 0xefeadf},                     /* Bone white */
	{0x170a2c, 0xff5fb8, 0xff9a4d, 0x6fd6ff}, /* Dusk drive */
	{0xf6f0e4, 0xc3271f, 0x20304f},           /* Red ledger */
	{0x062227, 0x7fe3d3, 0xf4c56a, 0xef6f57}, /* Deep teal */
	{0xe7e2f2, 0x3c2f86, 0xd2467c, 0x1f8a83}, /* Lilac slide */
	{0x0b1530, 0x9db8ff, 0xf6f1da, 0xff8a5c}, /* Night atlas */
	{0xe0562f, 0x1c0f0c, 0xfff0dc},           /* Oxide */
};

/* Things that change how all of it looks, one or two of them to a throw, then what a poor print or an old screen leaves of it, and after
 * those what a style asks for besides its things. */
enum { SEEN_THROUGH, ALL_SEEN_THROUGH, WITH_POINTS, LIT, IN_OUTLINE, COMING_APART, GONE_SOFT, ROUNDED, TURNING, SLIDING, LOSING_LINES, COLORED, COLORED_TOO,
	HEAVY, STARRY, TWISTS, PRINTS = TWISTS, STYLES = PRINTS + 4 };
#define LOOK(look, how, field, low, high) {offsetof(Wireframe, field), look, how, low, high}
#define SET(look, field, value) LOOK(look, LOOK_SET, field, value, 0)
static const LookThrow LOOKS[] = {
	LOOK(SEEN_THROUGH, LOOK_BETWEEN, behind, 200, 700),
	SET(ALL_SEEN_THROUGH, behind, 1000), LOOK(ALL_SEEN_THROUGH, LOOK_BETWEEN, fade, 500, 900),
	LOOK(WITH_POINTS, LOOK_BETWEEN, point_size, 3000, 7000), LOOK(WITH_POINTS, LOOK_BETWEEN, line_width, 500, 900),
	LOOK(LIT, LOOK_BETWEEN, shade, 700, 1000), LOOK(LIT, LOOK_BETWEEN, line_width, 1800, 3200), LOOK(LIT, LOOK_WIDE, light_angle, -160, -20),
	LOOK(IN_OUTLINE, LOOK_BETWEEN, outline_width, 3000, 6000), LOOK(IN_OUTLINE, LOOK_BETWEEN, line_width, 600, 1000),
	LOOK(COMING_APART, LOOK_BETWEEN, burst, 200, 800),
	LOOK(GONE_SOFT, LOOK_BETWEEN, melt, 300, 800),
	LOOK(ROUNDED, LOOK_BETWEEN, roundness, 400, 1000),
	LOOK(TURNING, LOOK_WHOLE, echo_count, 3, 8), LOOK(TURNING, LOOK_BETWEEN, echo_strength, 300, 700), LOOK(TURNING, LOOK_SIGNED, echo_turn, 3000, 14000),
	LOOK(SLIDING, LOOK_WHOLE, echo_count, 3, 9), LOOK(SLIDING, LOOK_BETWEEN, echo_strength, 300, 700), SET(SLIDING, echo_turn, 0),
	LOOK(SLIDING, LOOK_BETWEEN, echo_shift, 120, 400), LOOK(SLIDING, LOOK_WIDE, echo_angle, -180, 180),
	LOOK(LOSING_LINES, LOOK_BETWEEN, loss, 100, 280),
	LOOK(HEAVY, LOOK_BETWEEN, line_width, 2000, 3400),
	LOOK(STARRY, LOOK_WHOLE, star_count, 60, 260),
	LOOK(PRINTS, LOOK_BETWEEN, misprint, 200, 700),
	LOOK(PRINTS + 1, LOOK_BETWEEN, wear, 400, 900),
	LOOK(PRINTS + 2, LOOK_BETWEEN, shake, 250, 800), LOOK(PRINTS + 2, LOOK_BETWEEN, wear, 200, 600),
	LOOK(PRINTS + 3, LOOK_BETWEEN, washed, 400, 1000), LOOK(PRINTS + 3, LOOK_BETWEEN, wear, 200, 600),
	SET(STYLES + WIRE_NESTED, behind, 1000), SET(STYLES + WIRE_NESTED, fade, 650),
	LOOK(STYLES + WIRE_PLANET, LOOK_WHOLE, star_count, 90, 89),
	SET(STYLES + WIRE_LANDS, fade, 750),
	SET(STYLES + WIRE_TUNNELS, fade, 700), SET(STYLES + WIRE_TUNNELS, thinning, 700),
	SET(STYLES + WIRE_HYPERCUBES, point_size, 5000), SET(STYLES + WIRE_HYPERCUBES, line_width, 1400),
	SET(STYLES + WIRE_GYROSCOPE, fade, 600),
};

void wireframe_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	Wireframe *f = &p->wireframe;
	for (int i = 0; i < 2; i++) throw_group(thrown, &OWN[i], f);
	Rng by = rng_make(floor(rng_next(rng) * 1e9)), still = by;
	const int style = p->variant, set = pick_by(rng_next(&by), 12);
	/* What fills the picture as it is gains nothing from being bent, burst or left behind. */
	const bool fills = style == WIRE_LANDS || style == WIRE_TUNNELS || style == WIRE_CITIES;
	const bool is_solid = style <= WIRE_SWARM || style == WIRE_ROWS || style == WIRE_HYPERCUBES;
	if (fills) f->fade = 0.5;
	throw_look(&still, LOOKS, sizeof LOOKS / sizeof *LOOKS, STYLES + style, f);
	if (style == WIRE_LANDS) f->perspective = 0.6;
	else if (style == WIRE_TUNNELS) f->perspective = 0.75;
	else if (style == WIRE_CITIES) f->perspective = 0.35;
	else if (style == WIRE_ROWS) f->perspective = 0;
	else {
		const double some = throw_between(&by, 0.2, 0.5), more = throw_between(&by, 0.4, 0.8);
		f->perspective = js_round(THROW_OF(&by, 0, some, more) * 100) / 100;
	}
	if (style != WIRE_HYPERCUBES) f->line_width = js_round(throw_between(&by, 0.9, 2) * 100) / 100;
	for (int i = 0; i < 3; i++) {
		if (!throw_chance(&by, i == 0 ? 0.8 : i == 1 ? 0.4 : 0.45)) continue;
		const int look = i < 2 ? pick_by(rng_next(&by), TWISTS) : PRINTS + pick_by(rng_next(&by), 4);
		throw_look(&by, LOOKS, sizeof LOOKS / sizeof *LOOKS, look, f);
		if (look == COLORED || look == COLORED_TOO) f->colored_by = WIRE_BY_DEPTH + pick_by(rng_next(&by), 2);
		if (look == PRINTS) f->colored_by = WIRE_BY_DEPTH;
	}
	if (fills) {
		f->echo_count = f->burst = f->melt = 0;
		/* With no outline to go by, more gone than this only looks broken. */
		f->behind = fmin(f->behind, 0.3), f->loss = fmin(f->loss, 0.16), f->fade = fmin(f->fade, style == WIRE_TUNNELS ? 0.6 : 0.75);
	}
	/* A few long lines on the dark are lost when they're thin. */
	if (style == WIRE_TUNNELS) f->line_width = fmax(f->line_width, 2), f->thinning = 0.45;
	/* A sheet pushed onto a ball is only a crumpled sheet. */
	if (!is_solid) f->roundness = 0;
	/* Thin lines need colours that stand out from what they lie on. */
	if ((throw_chance(&by, 0.88) || fabs(color_lightness(p->colors[0]) - color_lightness(p->colors[1 % p->color_count])) < 0.3) && !in_set)
		wear_own(p, OWN_SETS[set]);
}

enum LinkRead wireframe_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	Wireframe *f = &p->wireframe;
	if (!member(top, "wireframe", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN[0], f) || !own_of(&m, &OWN[1], f) || !flag_of(&m, "dealsThings", &f->deals_things)) return LINK_NOT;
	const enum LinkRead read = name_of(&m, "coloredBy", COLORED_BY, 3, &f->colored_by);
	return read == LINK_READ ? lists_from(&m, &THINGS, 1, f) : read;
}

void wireframe_put(Writer *w, const Pattern *p) {
	const Wireframe *f = &p->wireframe;
	put_own(w, &OWN[0], f, ",\"wireframe\":{");
	put(w, ",\"coloredBy\":\"%s\"", COLORED_BY[f->colored_by]);
	put_own(w, &OWN[1], f, ",");
	put_lists(w, &THINGS, 1, f, ",");
	put(w, ",\"dealsThings\":%s}", f->deals_things ? "true" : "false");
}
