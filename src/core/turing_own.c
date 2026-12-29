#include <math.h>

#include "kinds.h"
#include "own.h"

/* What Turing is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "turing.";

/* In the order that Linjal's schema has them in, but for its choices, which are in among them. */
#define HELD Turing
static const Own GROWN[] = {
	PLAIN("ink", ink, 0.04, 0.96),
	PLAIN("bleed", bleed, -1, 1),
	PLAIN("inkDrift", ink_drift, -1, 1),
	PLAIN("sizeDrift", size_drift, -1, 1),
	PLAIN("age", age, 0, 1),
};
static const Own LED[] = {
	PLAIN("courseStrength", course_strength, 0, 2),
	PLAIN("wander", wander, 0, 2),
};
static const Own DRAWN[] = {
	WHOLE("layerCount", layer_count, 0, 9),
	PLAIN("hollow", hollow, 0, 1),
	PLAIN("wear", wear, 0, 1),
	PLAIN("swell", swell, 0, 1),
	PLAIN("swellLength", swell_length, 0.05, 5),
	PLAIN("sway", sway, 0, 3),
};
static const Own DOTTED[] = {
	PLAIN("dotGap", dot_gap, 0.2, 2),
};
#undef HELD
#define HELD TuringPlace
static const Own PLACE[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 4),
	PLAIN("strength", strength, 0, 2),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(GROWN), GROUP(LED), GROUP(DRAWN), GROUP(DOTTED)};

static const char *const COURSES[] = {"auto", "none", "straight", "waves", "print", "rings"}, *const TURNS[] = {"auto", "free", "square", "hex", "octagon"},
	*const STARTS[] = {"noise", "middle", "rows", "grid", "star"}, *const DRAWN_AS[] = {"filled", "lines", "dots"},
	*const COLORINGS[] = {"across", "islands", "layers", "patches"}, *const MIRRORS[] = {"none", "sides", "ends", "four"},
	*const PLACE_KINDS[] = {"ink", "bare", "coarse", "fine", "whorl"};
static const TuringPlace USUAL_PLACE = {.x = 0.5, .y = 0.5, .size = 0.5, .strength = 1};
static const OwnList PLACES = {"places", offsetof(Turing, places), offsetof(Turing, place_count), sizeof(TuringPlace), MOST_TURING_PLACES, &USUAL_PLACE,
	GROUP(PLACE), "kind", offsetof(TuringPlace, kind), PLACE_KINDS, 5, 0, NULL};

Turing turing_default(void) {
	return (Turing){.ink = 0.5, .age = 1, .course_strength = 1, .wander = 0.4, .swell = 0.15, .swell_length = 1, .sway = 0.2, .dot_gap = 0.5};
}

static const uint32_t OWN_SETS[12][5] = {
	{0x0b2b26, 0xf6e27a, 0x7ccf7a, 0x2f8fb0}, /* Glow worm */
	{0xf4ead2, 0x2a2118},                     /* Pufferfish */
	{0xe2452f, 0xffe9d6},                     /* Coral trout */
	{0x0c1020, 0x1f7bff, 0x38d6ff},           /* Poison frog */
	{0x13243f, 0xffd23f, 0xf7f3e3},           /* Angelfish */
	{0x2b2f2a, 0xd9dca8, 0xe9a23b, 0x8fae8b}, /* Lichen */
	{0xe8b76a, 0x2c1a12, 0x5a3218},           /* Leopard */
	{0x7c2446, 0xffb199, 0xffe3cf},           /* Brain coral */
	{0xf6f4ee, 0x1d2a63},                     /* Fingerprint ink */
	{0xfafaf7, 0x131313},                     /* Zebra */
	{0xffd9c0, 0xff6b4a, 0xc72c6a, 0x5b2a86}, /* Peach fuzz */
	{0xd5f2e3, 0x1b4d45, 0x0f2d2f},           /* Mint chip */
};

static double rounded(double x) { return js_round(x * 1000) / 1000 + 0.0; }

/* A style as it is most of the time, often with one odd thing more. */
void turing_throw(Pattern *p, Rng *rng, bool in_set) {
	static const int8_t ANGLES[] = {90, 45, 30, -30, -45, 60};
	Turing *t = &p->turing;
	double r[13];
	for (int i = 0; i < 13; i++) r[i] = rng_next(rng);
	const double odd = r[4], much = r[5], turned = r[6], drawn = r[10], how = r[11];
	p->variant = pick_by(r[0], TURING_STYLES);
	if (r[2] < 0.9 && !in_set) wear_own(p, OWN_SETS[pick_by(r[1], 12)]);
	p->size = js_round(14 + pow(r[3], 1.6) * 34);
	p->angle = turned < 0.55 ? 0 : ANGLES[(int)(turned * 997) % 6];
	p->has_lines = false, p->line_width = 3, p->line = L_SOLID;
	t->ink = rounded(0.44 + r[7] * 0.12), t->bleed = rounded((r[12] - 0.5) * 0.3);
	t->swell = rounded(0.1 + r[8] * 0.35), t->sway = rounded(0.15 + r[9] * 0.5);
	t->coloring = p->color_count > 2 && how < 0.45 ? how < 0.27 ? TINTED_ISLANDS : TINTED_PATCHES : TINTED_ACROSS;
	t->drawn_as = drawn < 0.12 ? INK_DOTS : drawn < 0.2 ? INK_LINES : INK_FILLED;
	switch (odd < 0.5 ? pick_by(odd / 0.5, 16) : -1) {
	case 0: t->mirror = much < 0.5 ? MIRROR_SIDES : MIRROR_FOUR; break;
	case 1: t->mirror = MIRROR_FOUR; break;
	case 2: t->starts_from = STARTS_STAR; break;
	case 3: t->starts_from = STARTS_MIDDLE, t->sway = rounded(0.2 + much); break;
	case 4: t->starts_from = STARTS_GRID; break;
	case 5: t->size_drift = rounded(much < 0.5 ? 0.6 + much : 0.1 - much); break;
	case 6: t->ink_drift = rounded(much < 0.5 ? 0.35 + much * 0.5 : -0.1 - much * 0.5); break;
	case 7: t->swell = rounded(0.6 + much * 0.4), t->swell_length = rounded(0.5 + much); break;
	case 8: t->layer_count = 3 + floor(much * 4); break;
	case 9: t->layer_count = 2, t->coloring = TINTED_LAYERS; break;
	case 10: t->wander = rounded(1 + much); break;
	case 11: t->age = rounded(much * 0.3); break;
	case 12: t->hollow = rounded(0.15 + much * 0.3); break;
	case 13: t->turns = much < 0.5 ? TURNS_SQUARE : TURNS_HEX; break;
	case 14: t->course = COURSE_PRINT; break;
	case 15: t->bleed = rounded(much < 0.5 ? -0.45 + much * 0.3 : much * 0.55); break;
	default: break;
	}
}

enum LinkRead turing_from(const Members *top, Pattern *p) {
	Reader at;
	Members m;
	Turing *t = &p->turing;
	if (!member(top, "turing", &at)) return LINK_READ;
	if (!read_object(&at, &m)) return LINK_NOT;
	for (int i = 0; i < 4; i++)
		if (!own_of(&m, &OWN[i], t)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "course", COURSES, 6, &t->course);
	if (read == LINK_READ) read = name_of(&m, "turns", TURNS, 5, &t->turns);
	if (read == LINK_READ) read = name_of(&m, "startsFrom", STARTS, 5, &t->starts_from);
	if (read == LINK_READ) read = name_of(&m, "drawnAs", DRAWN_AS, 3, &t->drawn_as);
	if (read == LINK_READ) read = name_of(&m, "inkColoring", COLORINGS, 4, &t->coloring);
	if (read == LINK_READ) read = name_of(&m, "mirror", MIRRORS, 4, &t->mirror);
	return read == LINK_READ ? lists_from(&m, &PLACES, 1, t) : read;
}

void turing_put(Writer *w, const Pattern *p) {
	const Turing *t = &p->turing;
	put_own(w, &OWN[0], t, ",\"turing\":{");
	put(w, ",\"course\":\"%s\"", COURSES[t->course]);
	put_own(w, &OWN[1], t, ",");
	put(w, ",\"turns\":\"%s\",\"startsFrom\":\"%s\",\"drawnAs\":\"%s\",\"inkColoring\":\"%s\"", TURNS[t->turns], STARTS[t->starts_from], DRAWN_AS[t->drawn_as],
		COLORINGS[t->coloring]);
	put_own(w, &OWN[2], t, ",");
	put(w, ",\"mirror\":\"%s\"", MIRRORS[t->mirror]);
	put_own(w, &OWN[3], t, ",");
	put_lists(w, &PLACES, 1, t, ",");
	put(w, "}");
}
