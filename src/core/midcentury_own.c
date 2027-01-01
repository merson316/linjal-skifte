#include "kinds.h"
#include "throws.h"

/* What Mid-century is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}
#define GROUP(list) {"midCentury.", list, sizeof list / sizeof *list}

/* In the order that Linjal's schema has them in, with its choices between them. */
#define HELD MidCentury
static const Own LAID[] = {
	THROWN("scale", scale, 0.1, 4, 90, 115, 1),
	THROWN("spread", spread, 0, 3, 85, 115, 1),
	WHOLE("bandCount", band_count, 0, 12),
	THROWN("heart", heart, 0.02, 0.98, 35, 60, 1),
	PLAIN("lean", lean, -1, 1),
	PLAIN("bandTurn", band_turn, -180, 180),
}, SEEN[] = {
	PLAIN("mixShare", mix_share, 0, 1),
}, WARPED[] = {
	THROWN("wobble", wobble, 0, 1, 0, 55, 0.06),
	THROWN("ripple", ripple, 0, 1, 0, 50, 0.06),
	{"rippleCount", offsetof(MidCentury, ripple_count), 0.5, 12, 1.5, 5, 0.5, 1, 1, false},
	PLAIN("swirl", swirl, -360, 360),
	{"stripCount", offsetof(MidCentury, strip_count), 2, 24, 3, 9, 1, 1, 1, true},
	PLAIN("stripSlide", strip_slide, -1, 1),
	PLAIN("stripAngle", strip_angle, -180, 180),
	PLAIN("drift", drift, 0, 1),
	PLAIN("sway", sway, 0, 1),
};
#undef HELD
#define HELD MidPiece
static const Own PIECE[] = {
	PLAIN("x", x, -3, 4),
	PLAIN("y", y, -3, 4),
	PLAIN("size", size, 0.01, 8),
	PLAIN("proportion", proportion, 0.05, 12),
	PLAIN("turn", turn, -360, 360),
	PLAIN("bend", bend, -1, 1),
	WHOLE("bandCount", band_count, 0, 12),
	WHOLE("colorNumber", color_number, 0, 64),
	WHOLE("partNumber", part_number, 0, MOST_MID_CUTS + 1),
};
#undef HELD
#define HELD MidCut
static const Own CUT[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("turn", turn, -360, 360),
	PLAIN("slide", slide, -2, 2),
	WHOLE("colorNumber", color_number, 0, 64),
};
static const OwnGroup OWN = GROUP(LAID), OWN_SEEN = GROUP(SEEN), OWN_WARPED = GROUP(WARPED);
static const char *const SHAPES[] = {"arch", "disc", "half", "quarter", "leaf", "pebble", "boomerang", "star", "hill", "ribbon"},
	*const CROSSINGS[] = {"auto", "mixes", "hides"};
const MidPiece USUAL_MID_PIECE = {.shape = PIECE_DISC, .x = 0.5, .y = 0.5, .size = 0.5, .proportion = 1, .bend = 0.4};
const MidCut USUAL_MID_CUT = {.x = 0.5, .y = 0.5};
static const OwnList PIECES = {"pieces", offsetof(MidCentury, pieces), offsetof(MidCentury, piece_count), sizeof(MidPiece), MOST_MID_PIECES, &USUAL_MID_PIECE, GROUP(PIECE),
		"shape", offsetof(MidPiece, shape), SHAPES, PIECE_SHAPES, .placed_at = 0},
	CUTS = {"cuts", offsetof(MidCentury, cuts), offsetof(MidCentury, cut_count), sizeof(MidCut), MOST_MID_CUTS, &USUAL_MID_CUT, GROUP(CUT), .placed_at = 0};

MidCentury mid_century_default(void) {
	return (MidCentury){.deals_pieces = true, .deals_cuts = true, .scale = 1, .spread = 1, .heart = 0.45, .mix_share = 1, .ripple_count = 3, .strip_count = 6,
		.drift = 0.4, .sway = 0.4};
}

static const uint32_t OWN_SETS[13][8] = {
	{0xefece6, 0xe0a51c, 0xe8ca74, 0xd8432c, 0x14191d, 0xa06c69, 0x672124}, /* Sunny kitchen */
	{0xe9dcc3, 0x1f3b4d, 0xd9714a, 0x8fb0a5, 0xf2b84b, 0x7a2e2b},           /* Lounge */
	{0xf3ede1, 0x5d6b4f, 0xb5533c, 0xc9b79c, 0x24261f, 0xdfa28a},           /* Sage and clay */
	{0x11151f, 0x2b3f7a, 0xe5e1d8, 0xe4572e, 0x8d9fd0, 0xf0c5b8},           /* Harbor night */
	{0xf6efe6, 0xf2b6a0, 0xd94f3d, 0x6a4c93, 0x1d1a2b, 0xf7cf6b},           /* Sorbet */
	{0xdfe5dc, 0x2f5d50, 0x9bb39f, 0xf1c9a5, 0xc8553d, 0x122620},           /* Pine cabin */
	{0xf1e4cc, 0x0f5c63, 0xc4622d, 0xe3a857, 0x3a2a22, 0x8fc1b5},           /* Teak and teal */
	{0xece5cf, 0x7c7a2c, 0xd08a1d, 0x3f3a24, 0xb9402a, 0xc9c28a},           /* Olive green */
	{0xfdf6ea, 0x1899a8, 0xf28a6a, 0xf7c948, 0x17465a, 0xbfe0d8},           /* Pool party */
	{0x2a1626, 0x7d2f55, 0xe6a4a0, 0xd9663f, 0xf0dcc4, 0x4d4a7c},           /* Plum velvet */
	{0xf4d9bd, 0xc65a3a, 0x7d2e2a, 0xe9a15b, 0x2d5a63, 0xfbf1e3},           /* Desert motel */
	{0xf3efe6, 0x16181c, 0xc9c2b4, 0xd8402a},                               /* Ink and paper */
	{0xf2e9d8, 0x1c2a3a},                                                   /* Two papers */
};

static double near(Rng *by, double from, double to) { return js_round(throw_between(by, from, to) * 100) / 100; }
static double either_way(Rng *by, double from, double to) {
	const double side = THROW_OF(by, -1, 1);
	return js_round(side * throw_between(by, from, to) * 100) / 100;
}

/* Things that change how all of it looks, one of them to a throw at the most. */
static void throw_twist(Rng *by, MidCentury *c) {
	switch (pick_by(rng_next(by), 8)) {
	case 0: c->band_count = throw_whole(by, 2, 5), c->heart = near(by, 0.15, 0.5); return;
	case 1: c->band_count = throw_whole(by, 3, 6), c->heart = near(by, 0.1, 0.25), c->lean = either_way(by, 0.4, 0.9); return;
	case 2: c->band_count = throw_whole(by, 2, 4), c->band_turn = either_way(by, 8, 24); return;
	case 3: c->blends = true; return;
	case 4: c->mix_share = near(by, 0, 0.5); return;
	case 5: c->swaps_colors = true; return;
	case 6: c->swirl = either_way(by, 50, 170); return;
	default:
		c->strip_slide = either_way(by, 0.15, 0.5), c->strip_count = throw_whole(by, 3, 8);
		c->strip_angle = THROW_OF(by, 0, 0, 90, 45, -45);
	}
}

void mid_century_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	/* The fewest and the most shapes, where that isn't the kind's own. */
	static const uint8_t COUNTS[MID_STYLES][2] = {[MID_HILLS] = {3, 6}, [MID_CIRCLES] = {3, 6}, [MID_TOTEM] = {3, 9}, [MID_ATOMIC] = {4, 7}};
	throw_group(thrown, &OWN, &p->mid_century);
	throw_group(thrown, &OWN_WARPED, &p->mid_century);
	Rng by = rng_make(floor(rng_next(rng) * 1e9));
	const int set = pick_by(rng_next(&by), 13);
	if (throw_chance(&by, 0.4)) throw_twist(&by, &p->mid_century);
	if (throw_chance(&by, 0.9) && !in_set) wear_own(p, OWN_SETS[set]);
	if (COUNTS[p->variant][0]) p->count = (int)throw_whole(&by, COUNTS[p->variant][0], COUNTS[p->variant][1]);
	/* What stands on the ground would be lifted off it by a turn. */
	const bool stands = p->variant <= MID_HILLS || p->variant == MID_TOTEM;
	p->angle = !stands && throw_chance(&by, 0.2) ? js_round(throw_between(&by, -20, 20)) : 0;
}

enum LinkRead mid_century_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	MidCentury *c = &p->mid_century;
	if (!member(top, "midCentury", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN, c) || !own_of(&m, &OWN_SEEN, c) || !own_of(&m, &OWN_WARPED, c) || !flag_of(&m, "dealsPieces", &c->deals_pieces) ||
		!flag_of(&m, "dealsCuts", &c->deals_cuts) || !flag_of(&m, "swapsColors", &c->swaps_colors)) return LINK_NOT;
	int blends = c->blends;
	enum LinkRead read = name_of(&m, "crossings", (const char *const[]){"recolor", "blend"}, 2, &blends);
	c->blends = blends;
	if (read == LINK_READ) read = lists_from(&m, &PIECES, 1, c);
	if (read == LINK_READ) read = list_choice_from(&m, &PIECES, c, "crossing", offsetof(MidPiece, crossing), CROSSINGS, PIECE_CROSSINGS);
	return read == LINK_READ ? lists_from(&m, &CUTS, 1, c) : read;
}

void mid_century_put(Writer *w, const Pattern *p) {
	const MidCentury *c = &p->mid_century;
	put(w, ",\"midCentury\":{\"pieces\":[");
	for (int i = 0; i < c->piece_count; i++) {
		const MidPiece *one = &c->pieces[i];
		put(w, "%s{\"id\":\"%s\",\"shape\":\"%s\",\"crossing\":\"%s\"", i ? "," : "", one->id, SHAPES[one->shape], CROSSINGS[one->crossing]);
		put_own(w, &PIECES.numbers, one, ",");
		put(w, "}");
	}
	put(w, "],\"dealsPieces\":%s", c->deals_pieces ? "true" : "false");
	put_lists(w, &CUTS, 1, c, ",");
	put(w, ",\"dealsCuts\":%s", c->deals_cuts ? "true" : "false");
	put_own(w, &OWN, c, ",");
	put(w, ",\"crossings\":\"%s\"", c->blends ? "blend" : "recolor");
	put_own(w, &OWN_SEEN, c, ",");
	put(w, ",\"swapsColors\":%s", c->swaps_colors ? "true" : "false");
	put_own(w, &OWN_WARPED, c, ",");
	put(w, "}");
}
