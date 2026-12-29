#include <math.h>

#include "kinds.h"
#include "own.h"

/* What ASCII is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "ascii.";

/* In the order that Linjal's schema has them in, between its choices and switches. */
#define HELD Ascii
static const Own TYPING[] = {
	THROWN("characterScale", character_scale, 0.3, 3, 95, 110),
	THROWN("letterSpacing", letter_spacing, 0.5, 3, 95, 115),
	THROWN("lineSpacing", line_spacing, 0.4, 3, 92, 110),
	THROWN("brightness", brightness, -1, 1, -4, 8),
	THROWN("contrast", contrast, 0.2, 4, 90, 130),
};
static const Own COLORING[] = {
	THROWN("fade", fade, 0, 1, 25, 60),
	THROWN("backlight", backlight, 0, 1, 5, 40),
};
static const Own REST[] = {
	THROWN("glowStrength", glow_strength, 0, 2, 15, 80),
	{"glowReach", offsetof(Ascii, glow_reach), 0, 200, 10, 26, 1, 1, 1, false},
	PLAIN("swell", swell, 0, 2),
	PLAIN("edgeStrength", edge_strength, 0, 1),
	THROWN("unrest", unrest, 0, 1, 10, 45),
	THROWN("dust", dust, 0, 1, 0, 8),
	PLAIN("loss", loss, 0, 1),
	WHOLE("chunk", chunk, 1, 24),
	PLAIN("glitch", glitch, 0, 1),
	PLAIN("wave", wave, 0, 1),
	PLAIN("twist", twist, -2, 2),
	WHOLE("mirrorCount", mirror_count, 0, 12),
	PLAIN("bulge", bulge, -1, 1),
	WHOLE("beatCount", beat_count, 0, 240),
};
#undef HELD
#define HELD AsciiPart
static const Own PART[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.05, 8),
	PLAIN("strength", strength, 0, 3),
	PLAIN("angle", angle, -360, 360),
	WHOLE("pace", pace, -8, 8),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(TYPING), GROUP(COLORING), GROUP(REST)};

static const char *const SET_NAMES[] = {"classic", "code", "dots", "blocks", "binary", "numbers", "letters", "slashes", "brackets", "arrows",
	"cards", "stars"};
static const char *const PICKED_NAMES[] = {"brightness", "chance"};
static const char *const TYPED_NAMES[] = {"auto", "light", "shadow"};
static const char *const COLORED_NAMES[] = {"brightness", "down", "across", "round", "chance"};
static const OwnList PART_LIST = {"scenes", offsetof(Ascii, scenes), offsetof(Ascii, scene_count), sizeof(AsciiPart), MOST_ASCII_SCENES,
	&USUAL_ASCII_PART, GROUP(PART), "scene", offsetof(AsciiPart, scene), KINDS[K_ASCII].variants, ASCII_SCENES, 0, NULL};

const AsciiPart USUAL_ASCII_PART = {.x = 0.5, .y = 0.5, .size = 1, .strength = 1, .pace = 1};

Ascii ascii_default(void) {
	return (Ascii){.deals_scenes = true, .is_bold = true, .has_accent = true, .character_scale = 1, .letter_spacing = 1, .line_spacing = 1,
		.contrast = 1, .fade = 0.45, .backlight = 0.22, .glow_strength = 0.45, .glow_reach = 16, .unrest = 0.25, .dust = 0.04, .chunk = 1,
		.beat_count = 48};
}

/* The ground, then what the dimmest is typed in up to the brightest, and what's apart from them last. */
static const uint32_t OWN_SETS[11][6] = {
	{0x07070d, 0x6b3fd4, 0xf0683c, 0xffd9a0, 0x59d6e6}, /* Ringed */
	{0x080403, 0x7a1408, 0xe8420c, 0xffa31a, 0xfff3c4}, /* Hearth */
	{0x020a05, 0x0c7a3c, 0x2ee36f, 0xdcffe4},           /* Green phosphor */
	{0x0b0602, 0xa34e06, 0xffab2e, 0xffeec2},           /* Amber screen */
	{0xf3efe4, 0x8d8577, 0x1b1a18, 0xc8321f},           /* Typewritten */
	{0xefe9dc, 0x2b3a67, 0x0f1326, 0xe8472b},           /* Ink and vermilion */
	{0x060606, 0x5b5852, 0xcfc9bb, 0xffffff},           /* Bone on black */
	{0x060a18, 0x23459c, 0x5fa4f2, 0xe9f3ff, 0xffc46b}, /* Blue hour */
	{0x0a0414, 0x5a1fb8, 0xff2f9a, 0xffd0ea, 0x3df0ff}, /* Neon type */
	{0x1236c4, 0x5f7df0, 0xdfe7ff, 0xffffff},           /* Blueprint type */
	{0xe2361f, 0x8a1409, 0xffd9c2, 0xfff8ee},           /* Tomato soup */
};

static double rounded(double x) { return js_round(x * 1000) / 1000 + 0.0; }

/* A scene, a set of characters it's good in, and at most one thing out of the ordinary. */
void ascii_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint8_t SETS_OF[] = {TYPED_CLASSIC, TYPED_CLASSIC, TYPED_CLASSIC, TYPED_CODE, TYPED_CODE, TYPED_DOTS, TYPED_BLOCKS, TYPED_BINARY,
		TYPED_NUMBERS, TYPED_LETTERS, TYPED_SLASHES, TYPED_BRACKETS, TYPED_ARROWS, TYPED_CARDS, TYPED_STARS};
	/* Those that fill the picture: one thing in the middle has nothing round it to be seen again. */
	enum { WHOLE_ONES = 1 << ASCII_FIRE | 1 << ASCII_SEA | 1 << ASCII_CLOUDS | 1 << ASCII_RIPPLES | 1 << ASCII_GALAXY | 1 << ASCII_MOUNTAINS };
	Ascii *a = &p->ascii;
	for (int i = 0; i < 3; i++) throw_group(thrown, &OWN[i], a);
	a->picked_by = CHOICE(thrown, PATH, "pickedBy", PICKED_BRIGHTNESS, PICKED_BRIGHTNESS, PICKED_BRIGHTNESS, PICKED_BRIGHTNESS, PICKED_CHANCE);
	double t[8];
	for (int i = 0; i < 8; i++) t[i] = rng_next(rng);
	const double much = t[5], other = t[6];
	p->variant = pick_by(t[0], ASCII_SCENES);
	p->angle = 0;
	a->characters = SETS_OF[pick_by(t[1], sizeof SETS_OF)];
	a->is_bold = t[7] < 0.7;
	/* Blocks are only blocks where they touch. */
	if (a->characters == TYPED_BLOCKS) a->letter_spacing = a->line_spacing = a->character_scale = 1;
	/* A fire is a fire's colours, and rain a screen's, most of the time. */
	int set = pick_by(t[3], 11);
	if (other < 0.7 && p->variant == ASCII_FIRE) set = t[3] < 0.5 ? 1 : 3;
	if (other < 0.7 && p->variant == ASCII_RAIN) set = t[3] < 0.5 ? 2 : 7;
	if (t[2] < 0.95 && !in_set) wear_own(p, OWN_SETS[set]);
	switch (t[4] < 0.4 ? pick_by(t[4] / 0.4, 10) : -1) {
	case 0: a->glitch = rounded(0.12 + much * 0.4); break;
	case 1: a->wave = rounded(0.2 + much * 0.6); break;
	case 2: a->edge_strength = rounded(0.4 + much * 0.5); break;
	case 4: a->bulge = rounded(0.4 + much * 0.6); break;
	case 5: a->chunk = 2 + floor(much * 2.5); break;
	case 6: a->twist = rounded((much - 0.5) * 2.4); break;
	case 7:
		if (WHOLE_ONES >> p->variant & 1) {
			a->mirror_count = 3 + floor(much * 6);
			break;
		}
		/* fall through */
	case 3: a->swell = rounded(0.4 + much * 0.8); break;
	case 8: a->loss = rounded(0.15 + much * 0.35); break;
	case 9: a->color_by = other < 0.4 ? COLORED_DOWN : other < 0.7 ? COLORED_ACROSS : COLORED_ROUND; break;
	default: break;
	}
}

enum LinkRead ascii_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	Ascii *a = &p->ascii;
	if (!member(top, "ascii", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !flag_of(&m, "dealsScenes", &a->deals_scenes) || !flag_of(&m, "isBold", &a->is_bold) ||
		!flag_of(&m, "hasAccent", &a->has_accent)) return LINK_NOT;
	for (int i = 0; i < 3; i++)
		if (!own_of(&m, &OWN[i], a)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "characters", SET_NAMES, ASCII_SETS, &a->characters);
	if (read == LINK_READ) read = name_of(&m, "pickedBy", PICKED_NAMES, 2, &a->picked_by);
	if (read == LINK_READ) read = name_of(&m, "typed", TYPED_NAMES, 3, &a->typed);
	if (read == LINK_READ) read = name_of(&m, "colorBy", COLORED_NAMES, 5, &a->color_by);
	return read == LINK_READ ? lists_from(&m, &PART_LIST, 1, a) : read;
}

static const char *said(bool is) { return is ? "true" : "false"; }

void ascii_put(Writer *w, const Pattern *p) {
	const Ascii *a = &p->ascii;
	put(w, ",\"ascii\":{\"dealsScenes\":%s", said(a->deals_scenes));
	put_lists(w, &PART_LIST, 1, a, ",");
	put(w, ",\"characters\":\"%s\",\"isBold\":%s,\"pickedBy\":\"%s\"", SET_NAMES[a->characters], said(a->is_bold), PICKED_NAMES[a->picked_by]);
	put_own(w, &OWN[0], a, ",");
	put(w, ",\"typed\":\"%s\",\"colorBy\":\"%s\"", TYPED_NAMES[a->typed], COLORED_NAMES[a->color_by]);
	put_own(w, &OWN[1], a, ",");
	put(w, ",\"hasAccent\":%s", said(a->has_accent));
	put_own(w, &OWN[2], a, ",");
	put(w, "}");
}
