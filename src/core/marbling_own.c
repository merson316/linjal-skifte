#include "kinds.h"
#include "marbling_parts.h"
#include "throws.h"

/* What Marbling is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define GROUP(list) {"", list, sizeof list / sizeof *list}

#define HELD Marbling
/* In Linjal's order, with its choices between them. */
static const Own DONE[] = {PLAIN("progress", progress, 0, 1)};
static const Own WORKED[] = {
	PLAIN("dropVariation", variation, 0, 1),
	WHOLE("ringCount", ring_count, 0, 40),
	PLAIN("bareShare", bare_share, 0, 0.9),
	PLAIN("hollowShare", hollow_share, 0, 1),
	PLAIN("pull", pull, -4, 4),
	PLAIN("combGap", comb_gap, 0.15, 6),
	PLAIN("grip", grip, 0, 4),
	PLAIN("combSway", comb_sway, 0, 4),
	PLAIN("crossPull", cross_pull, -4, 4),
	WHOLE("swirlCount", swirl_count, 0, 80),
	PLAIN("swirlSize", swirl_size, 0.1, 6),
	PLAIN("swirlTurn", swirl_turn, -6, 6),
	WHOLE("strokeCount", stroke_count, 0, 40),
	PLAIN("strokeWidth", stroke_width, 0.05, 6),
	PLAIN("stir", stir, 0, 3),
	PLAIN("stirLength", stir_length, 0.1, 4),
	WHOLE("speckCount", speck_count, 0, 600),
	PLAIN("speckSize", speck_size, 0.1, 8),
	PLAIN("speckSpread", speck_spread, 0.02, 2),
	PLAIN("bleed", bleed, 0, 1),
	PLAIN("rimStrength", rim_strength, 0, 1),
	PLAIN("rimWidth", rim_width, 0, 1),
	PLAIN("relief", relief, 0, 1),
	PLAIN("reliefWidth", relief_width, 0.01, 1),
	PLAIN("lightAngle", light_angle, -180, 180),
	PLAIN("thinning", thinning, 0, 1),
	PLAIN("unevenness", unevenness, 0, 1),
	PLAIN("patchSize", patch_size, 0.01, 2),
	PLAIN("foldStrength", fold_strength, 0, 1),
	WHOLE("foldCount", fold_count, 1, 60),
};
static const Own CUT[] = {
	PLAIN("sliced", sliced, 0, 1),
	WHOLE("sliceCount", slice_count, 2, 60),
	PLAIN("grainStrength", grain_strength, 0, 1),
};
#undef HELD
#define HELD InkTouch
static const Own TOUCH[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 4),
	PLAIN("strength", strength, -4, 4),
	PLAIN("angle", angle, -360, 360),
	WHOLE("parts", parts, 1, 24),
	WHOLE("colorShift", color_shift, 0, 24),
	PLAIN("unrest", unrest, 0, 1),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(DONE), GROUP(WORKED), GROUP(CUT)};
static const char *const LAYOUTS[] = {"auto", "scattered", "grid", "rows", "bands", "rings", "ring"}, *const MIRRORS[] = {"none", "sides", "ends", "four"},
	*const TOUCHES[] = {"swirl", "stroke", "comb", "drop", "bloom", "ripple"};
const InkTouch USUAL_TOUCH = {.x = 0.5, .y = 0.5, .size = 0.3, .strength = 0.6, .parts = 5, .unrest = 0.25};
static const OwnList TOUCH_LIST = {"touches", offsetof(Marbling, touches), offsetof(Marbling, touch_count), sizeof(InkTouch), MOST_TOUCHES, &USUAL_TOUCH,
	GROUP(TOUCH), "kind", offsetof(InkTouch, kind), TOUCHES, TOUCH_KINDS, 0, NULL};

Marbling marbling_default(void) {
	return (Marbling){.progress = 1, .variation = 0.5, .bare_share = 0.2, .pull = 1, .comb_gap = 1, .grip = 1, .comb_sway = 1, .swirl_size = 1, .swirl_turn = 1,
		.stroke_width = 1, .stir = 0.25, .stir_length = 1, .speck_size = 1, .speck_spread = 1, .rim_width = 0.25, .relief_width = 0.3, .light_angle = -126,
		.patch_size = 0.2, .fold_count = 12, .slice_count = 12};
}

static const uint32_t OWN_SETS[17][6] = {
	{0xf3e6cc, 0x1c3a5e, 0xb8352a, 0xd99a35, 0x2f6b5e}, /* Bookbinder */
	{0xf4efe4, 0x17181c},                               /* Black on paper */
	{0xeef0ea, 0x16243f, 0x4a6fa5, 0xb9c7d6},           /* Ink and indigo */
	{0x052e2b, 0x0c6b58, 0x2fae87, 0xa9e5c4, 0xf1fbe9}, /* Malachite */
	{0xfbeee6, 0xd8476b, 0x8b1e3f, 0xf4b4a6, 0x2b2440}, /* Rose endpaper */
	{0x0b0b14, 0x5b2bd6, 0x12b5c9, 0xf0459a, 0xf7d154}, /* Oil slick */
	{0xfff6e9, 0xff7a59, 0xffc145, 0x5ec8c0, 0xff9ecb}, /* Sherbet */
	{0x0e1426, 0xd8a94a, 0xf4e3b2, 0x2c4a7c, 0x7a2f3b}, /* Gilded night */
	{0xe9e4da, 0x8a8f8c, 0x3f4a4d, 0xc2a98a, 0x1f2628}, /* River stone */
	{0xc8321f, 0xf7e7d0, 0x1a1414, 0xeda53a},           /* Red cinnabar */
	{0xf7f7f2, 0x1746d1, 0x0a1f66, 0x8fb4ff},           /* Cobalt glaze */
	{0x111111, 0xd8ff3e, 0xff4fd8, 0x3ee6ff, 0xffffff}, /* Acid house */
	{0xf2e2c6, 0xc9824a, 0x8c3f2a, 0xe8c08a, 0x5f7f8f}, /* Gas giant */
	{0xf3f2ef, 0xc9c9c8, 0x7d8287, 0xe4e1da},           /* White marble */
	{0x121214, 0x2a2a2f, 0xd8b15a, 0x0a0a0b},           /* Black and gold */
	{0xf8f3ea, 0xff4b2e, 0x1f49c8, 0xffc928, 0x101014}, /* House paint */
	{0xe9dcc0, 0x3e6f6a, 0xd2743f, 0x98a86a, 0x3b3a3f}, /* Faded poster */
};

/* How the ink came to lie, and after those something odd done to the sheet, now and then. */
enum { WASHED_OUT = 1, DRIED, THICK, SMOKE, HOLLOW, ODD };
#define SOME(look, field, low, high) {offsetof(Marbling, field), look, LOOK_BETWEEN, low, high}
#define MANY(look, field, low, high) {offsetof(Marbling, field), look, LOOK_WHOLE, low, high}
static const LookThrow LOOKS[] = {
	SOME(WASHED_OUT, bleed, 80, 250), SOME(WASHED_OUT, thinning, 350, 900), SOME(WASHED_OUT, unevenness, 450, 950), SOME(WASHED_OUT, patch_size, 50, 350),
	SOME(WASHED_OUT, rim_strength, 0, 300), SOME(WASHED_OUT, grain_strength, 0, 300),
	SOME(DRIED, rim_strength, 400, 1000), SOME(DRIED, rim_width, 120, 420), SOME(DRIED, bleed, 0, 120), SOME(DRIED, thinning, 0, 400),
	SOME(THICK, relief, 400, 1000), SOME(THICK, relief_width, 150, 600), {offsetof(Marbling, light_angle), THICK, LOOK_WIDE, -170, -10},
	SOME(SMOKE, bleed, 400, 900), SOME(SMOKE, thinning, 200, 700), SOME(SMOKE, unevenness, 0, 300),
	SOME(HOLLOW, hollow_share, 350, 1000),
	MANY(ODD + 1, swirl_count, 2, 6),
	SOME(ODD + 2, fold_strength, 200, 550), MANY(ODD + 2, fold_count, 5, 22),
	SOME(ODD + 3, sliced, 80, 500), MANY(ODD + 3, slice_count, 4, 30),
	MANY(ODD + 4, speck_count, 40, 220), SOME(ODD + 4, speck_size, 600, 1800),
	MANY(ODD + 5, swirl_count, 2, 8), SOME(ODD + 5, swirl_size, 800, 2400),
	MANY(ODD + 6, stroke_count, 2, 8), SOME(ODD + 6, stroke_width, 600, 2000),
	SOME(ODD + 7, cross_pull, 600, 1700),
	SOME(ODD + 11, stir, 900, 2000), SOME(ODD + 11, stir_length, 500, 1600),
	SOME(ODD + 12, comb_gap, 2000, 3600), SOME(ODD + 13, comb_gap, 300, 550),
};

static void look(Rng *by, int which, Marbling *m) {
	for (int i = 0; i < (int)(sizeof LOOKS / sizeof *LOOKS); i++) {
		const LookThrow *one = &LOOKS[i];
		if (one->look != which) continue;
		*(double *)((char *)m + one->at) = one->how == LOOK_WHOLE ? throw_whole(by, one->low, one->high) :
			one->how == LOOK_WIDE ? js_round(throw_between(by, one->low, one->high)) : throw_between(by, one->low / 1000.0, one->high / 1000.0);
	}
	if (which == ODD) m->mirror = (int)THROW_OF(by, MIRROR_SIDES, MIRROR_FOUR, MIRROR_ENDS);
	if (which == ODD + 1) m->mirror = MIRROR_FOUR;
	if (which == ODD + 8) {
		const double way = THROW_OF(by, -1, 1);
		m->pull = way * throw_between(by, 1.6, 2.6);
	}
	if (which == ODD + 9) {
		const double low = throw_between(by, 0, 0.4), high = throw_between(by, 1.8, 3);
		m->grip = rng_next(by) < 0.5 ? low : high;
	}
	if (which == ODD + 10) m->layout = (int)THROW_OF(by, DROPS_SCATTERED, DROPS_ROWS, DROPS_BANDS, DROPS_RINGS);
}

void marbling_throw(Pattern *p, Rng *rng, bool in_set) {
	static const double OFTEN[] = {0.26, 0.2, 0.18, 0.18, 0.1, 0.08};
	Marbling *m = &p->marbling;
	Rng by = rng_make(floor(rng_next(rng) * 1e9));
	p->variant = pick_by(rng_next(&by), MARBLING_STYLES);
	const int layout = MARBLING_LAYOUTS[p->variant][0], rings = MARBLING_LAYOUTS[p->variant][1];
	const bool few = layout == DROPS_RING || layout == DROPS_RINGS;
	double left = throw_between(&by, 0, 1);
	int lies = 0;
	for (int i = 0; i < 6; i++) {
		left -= OFTEN[i];
		if (left <= 0) {
			lies = i;
			break;
		}
	}
	p->count = few ? (int)js_round(rings * (layout == DROPS_RING ? throw_between(&by, 1, 4) : throw_between(&by, 4, 11))) :
		layout == DROPS_GRID ? (int)js_round(rings * throw_between(&by, 6, 36)) : (int)throw_whole(&by, 90, 280);
	p->size = few ? throw_whole(&by, 34, 60) : throw_whole(&by, 60, 125);
	p->angle = throw_chance(&by, 0.55) ? 0 : THROW_OF(&by, 90, 45, 30, -30, -45, 15, -70);
	if (throw_chance(&by, 0.9)) {
		const int set = pick_by(rng_next(&by), 17);
		if (!in_set) wear_own(p, OWN_SETS[set]);
	}
	m->bare_share = throw_between(&by, 0.06, 0.45);
	m->pull = throw_between(&by, 0.75, 1.35);
	m->comb_gap = throw_between(&by, 0.65, 1.7);
	m->variation = throw_between(&by, 0.2, 0.9);
	m->stir = throw_between(&by, 0, 0.6);
	look(&by, lies, m);
	if (throw_chance(&by, 0.45)) look(&by, ODD + pick_by(rng_next(&by), 14), m);
	if (throw_chance(&by, 0.15)) look(&by, ODD + pick_by(rng_next(&by), 14), m);
}

enum LinkRead marbling_from(const Members *top, Pattern *p) {
	Reader at;
	Members in;
	Marbling *m = &p->marbling;
	if (!member(top, "marbling", &at)) return LINK_READ;
	if (!read_object(&at, &in)) return LINK_NOT;
	for (int i = 0; i < 3; i++)
		if (!own_of(&in, &OWN[i], m)) return LINK_NOT;
	enum LinkRead read = name_of(&in, "dropLayout", LAYOUTS, DROP_LAYOUTS, &m->layout);
	if (read == LINK_READ) read = name_of(&in, "mirror", MIRRORS, 4, &m->mirror);
	return read == LINK_READ ? lists_from(&in, &TOUCH_LIST, 1, m) : read;
}

void marbling_put(Writer *w, const Pattern *p) {
	const Marbling *m = &p->marbling;
	put_own(w, &OWN[0], m, ",\"marbling\":{");
	put(w, ",\"dropLayout\":\"%s\"", LAYOUTS[m->layout]);
	put_own(w, &OWN[1], m, ",");
	put(w, ",\"mirror\":\"%s\"", MIRRORS[m->mirror]);
	put_own(w, &OWN[2], m, ",");
	put_lists(w, &TOUCH_LIST, 1, m, ",");
	put(w, "}");
}
