#include "kinds.h"
#include "throws.h"

/* What Folded is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, step, often) {name, offsetof(HELD, field), least, most, low, high, step, 100, often, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "folded.";

#define HELD Folded
static const Own LOOK_OF[] = {
	THROWN("above", above, 0, 1, 20, 60, 1, 1),
	PLAIN("perspective", perspective, 0, 1),
	PLAIN("folded", folded, 0, 2),
	PLAIN("openReach", open_reach, 0, 1),
	PLAIN("solidity", solidity, 0, 1),
	PLAIN("tint", tint, 0, 1),
	THROWN("edgeWidth", edge_width, 0, 6, 60, 150, 5, 1),
	THROWN("fillWidth", fill_width, 0.05, 6, 70, 150, 5, 1),
	PLAIN("middleStrength", middle_strength, 0, 1),
	WHOLE("middleCount", middle_count, 1, 12),
	PLAIN("taper", taper, 0, 1),
	THROWN("wear", wear, 0, 1, 0, 35, 1, 1),
	THROWN("shake", shake, 0, 1, 0, 30, 1, 1),
	THROWN("overrun", overrun, 0, 1, 10, 60, 1, 0.2),
	WHOLE("echoCount", echo_count, 0, 12),
	PLAIN("echoStrength", echo_strength, 0, 1),
	PLAIN("echoFold", echo_fold, -1, 1),
	PLAIN("echoShift", echo_shift, 0, 1),
	PLAIN("echoAngle", echo_angle, -360, 360),
	PLAIN("misprint", misprint, 0, 1),
	THROWN("washed", washed, 0, 1, 0, 40, 1, 1),
};
#undef HELD
#define HELD FoldedScreen
static const Own SCREEN[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("width", width, 0.02, 5),
	PLAIN("height", height, 0.01, 4),
	WHOLE("panelCount", panel_count, 1, 120),
	PLAIN("depth", depth, 0, 1),
	PLAIN("overlap", overlap, 0, 1),
	PLAIN("unevenness", unevenness, 0, 1),
	PLAIN("turn", turn, -360, 360),
	PLAIN("climb", climb, -1, 1),
};
#undef HELD
#define HELD Filling
static const Own FILLING[] = {
	PLAIN("share", share, 0, 1),
	WHOLE("colorNumber", color_number, 1, 64),
	PLAIN("closeness", closeness, 0.1, 8),
	PLAIN("thickness", thickness, 0.1, 8),
};
#undef HELD
static const OwnGroup OWN = GROUP(LOOK_OF);
static const char *const FOLD_NAMES[] = {"zigzag", "ring", "spiral", "fan", "wave"},
	*const FILLING_NAMES[] = {"none", "uprights", "levels", "grid", "diagonals", "fan", "arches", "dots"};
const FoldedScreen USUAL_SCREEN = {.x = 0.5, .y = 0.5, .width = 1.1, .height = 0.5, .panel_count = 6, .depth = 0.5, .overlap = 0.5, .unevenness = 0.4};
const Filling USUAL_FILLING = {.kind = FILLING_UPRIGHTS, .share = 0.5, .color_number = 2, .closeness = 1, .thickness = 1};
static const OwnList LISTS[] = {
	{"screens", offsetof(Folded, screens), offsetof(Folded, screen_count), sizeof(FoldedScreen), MOST_SCREENS, &USUAL_SCREEN, GROUP(SCREEN), "fold",
		offsetof(FoldedScreen, fold), FOLD_NAMES, FOLD_KINDS, .placed_at = 0},
	{"fillings", offsetof(Folded, fillings), offsetof(Folded, filling_count), sizeof(Filling), MOST_FILLINGS, &USUAL_FILLING, GROUP(FILLING), "kind",
		offsetof(Filling, kind), FILLING_NAMES, FILLING_KINDS, .placed_at = 0},
};

Folded folded_default(void) {
	return (Folded){.deals_screens = true, .deals_fillings = true, .above = 0.42, .folded = 1, .open_reach = 0.45, .edge_width = 1, .fill_width = 1,
		.middle_count = 1, .wear = 0.12, .shake = 0.1, .echo_strength = 0.5, .echo_fold = 0.2, .echo_shift = 0.03, .echo_angle = -90, .washed = 0.15};
}

static const uint32_t OWN_SETS[14][6] = {
	{0xeed6b0, 0x231f20, 0x1f6aa5, 0xc8503c, 0x3f8f7f}, /* Folding rule */
	{0xf3e7d0, 0x2a2320, 0xa8482f, 0x7d8f5a},           /* Tea room */
	{0x123a7a, 0xe8f0fa, 0x8fc4ff, 0xffcf6b},           /* Drafting blue */
	{0x0f1526, 0xf2e3c2, 0xff7a4d, 0x5fa8d8},           /* Night train */
	{0xf6f1e6, 0x1d3fbb, 0xff4f64, 0xffb52e},           /* Riso shop */
	{0xe6ede6, 0x1f3a38, 0x2f8f83, 0xe0663f},           /* Graph paper */
	{0xc9482e, 0xfbe8cf, 0x1d1a1e, 0xf3b23c},           /* Brick lane */
	{0xd9d2a8, 0x2f3320, 0x6d7a2f, 0xb1502c},           /* Olive press */
	{0xf5c9c4, 0x3a1730, 0xc22f55, 0x2f4fa8},           /* Pink slip */
	{0x20302b, 0xf1efe2, 0xf2c14e, 0xe88b7d},           /* Chalk board */
	{0xf2ecdf, 0x1a1a1e},                               /* One pen */
	{0x111114, 0xf5f2ea},                               /* White line */
	{0xece6f0, 0x3b2a78, 0x8d5bd1, 0xe2557b},           /* Violet carbon */
	{0x0e3b43, 0xf4ead2, 0xf06b3f, 0x7fd0c0},           /* Harbor */
};

/* Things that change how all of it looks, one or two of them to a throw, and then what a poor print leaves of it. */
enum { FOLDING_UP, SLIDING_AWAY, STAINED, STAINED_DEEPLY, OF_PAPER, RUNNING_OUT, NO_EDGES, WITH_A_MIDDLE, CLOSE_BY, BROAD_EDGES, TWISTS };
#define LOOK(look, how, field, low, high) {offsetof(Folded, field), look, how, low, high}
#define SET(look, field, value) LOOK(look, LOOK_SET, field, value, 0)
static const LookThrow LOOKS[] = {
	LOOK(FOLDING_UP, LOOK_WHOLE, echo_count, 3, 9), LOOK(FOLDING_UP, LOOK_BETWEEN, echo_strength, 350, 700), LOOK(FOLDING_UP, LOOK_SIGNED, echo_fold, 150, 500),
	LOOK(FOLDING_UP, LOOK_BETWEEN, echo_shift, 0, 40),
	LOOK(SLIDING_AWAY, LOOK_WHOLE, echo_count, 4, 12), LOOK(SLIDING_AWAY, LOOK_BETWEEN, echo_strength, 300, 600), SET(SLIDING_AWAY, echo_fold, 0),
	LOOK(SLIDING_AWAY, LOOK_BETWEEN, echo_shift, 40, 120), LOOK(SLIDING_AWAY, LOOK_WIDE, echo_angle, -180, 180),
	LOOK(STAINED, LOOK_BETWEEN, tint, 180, 600),
	LOOK(STAINED_DEEPLY, LOOK_BETWEEN, tint, 600, 1000), LOOK(STAINED_DEEPLY, LOOK_BETWEEN, edge_width, 0, 800),
	LOOK(OF_PAPER, LOOK_BETWEEN, solidity, 750, 1000),
	LOOK(RUNNING_OUT, LOOK_BETWEEN, taper, 500, 1000), LOOK(RUNNING_OUT, LOOK_BETWEEN, fill_width, 1200, 2400),
	SET(NO_EDGES, edge_width, 0), LOOK(NO_EDGES, LOOK_BETWEEN, fill_width, 1000, 1800),
	LOOK(WITH_A_MIDDLE, LOOK_BETWEEN, middle_strength, 700, 1000), LOOK(WITH_A_MIDDLE, LOOK_WHOLE, middle_count, 1, 5),
	LOOK(CLOSE_BY, LOOK_BETWEEN, perspective, 300, 800),
	LOOK(BROAD_EDGES, LOOK_BETWEEN, edge_width, 2000, 4500),
	LOOK(TWISTS, LOOK_BETWEEN, misprint, 150, 600),
	LOOK(TWISTS + 1, LOOK_BETWEEN, washed, 400, 1000), LOOK(TWISTS + 1, LOOK_BETWEEN, wear, 300, 700),
	LOOK(TWISTS + 2, LOOK_BETWEEN, shake, 300, 1000), LOOK(TWISTS + 2, LOOK_BETWEEN, wear, 200, 600),
	LOOK(TWISTS + 3, LOOK_BETWEEN, misprint, 100, 300), LOOK(TWISTS + 3, LOOK_BETWEEN, wear, 400, 800),
};

void folded_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	/* How far from above each style is seen, and how solid it is, in hundredths. */
	static const uint8_t STYLES[12][2] = {{42, 0}, {30, 0}, {24, 0}, {40, 0}, {42, 0}, {40, 0}, {40, 0}, {40, 0}, {30, 85}, {36, 100}, {45, 0}, {50, 70}};
	Folded *f = &p->folded;
	throw_group(thrown, &OWN, f);
	Rng by = rng_make(floor(rng_next(rng) * 1e9));
	const int set = pick_by(rng_next(&by), 14);
	f->solidity = STYLES[p->variant][1] / 100.0;
	f->above = js_round(fmax(STYLES[p->variant][0] / 100.0 + throw_between(&by, -0.22, 0.24), 0.08) * 100) / 100;
	if (throw_chance(&by, 0.4)) f->folded = js_round(throw_between(&by, 0.6, 1.4) * 100) / 100;
	for (int i = 0; i < 3; i++) {
		if (!throw_chance(&by, i == 0 ? 0.75 : i == 1 ? 0.3 : 0.5)) continue;
		const int look = i < 2 ? pick_by(rng_next(&by), TWISTS) : TWISTS + pick_by(rng_next(&by), 4);
		throw_look(&by, LOOKS, sizeof LOOKS / sizeof *LOOKS, look, f);
		if (look == FOLDING_UP) f->echo_angle = THROW_OF(&by, -90, 90, 0, -45, 180);
	}
	if (throw_chance(&by, 0.88) && !in_set) wear_own(p, OWN_SETS[set]);
	/* In one ink, copies on copies soon come to a black block. */
	if (p->color_count == 2) f->echo_count = fmin(f->echo_count, 4), f->echo_strength = 0.3;
}

enum LinkRead folded_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	Folded *f = &p->folded;
	if (!member(top, "folded", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN, f) || !flag_of(&m, "dealsScreens", &f->deals_screens) ||
		!flag_of(&m, "dealsFillings", &f->deals_fillings)) return LINK_NOT;
	return lists_from(&m, LISTS, 2, f);
}

void folded_put(Writer *w, const Pattern *p) {
	const Folded *f = &p->folded;
	put_own(w, &OWN, f, ",\"folded\":{");
	put_lists(w, &LISTS[0], 1, f, ",");
	put(w, ",\"dealsScreens\":%s", f->deals_screens ? "true" : "false");
	put_lists(w, &LISTS[1], 1, f, ",");
	put(w, ",\"dealsFillings\":%s}", f->deals_fillings ? "true" : "false");
}
