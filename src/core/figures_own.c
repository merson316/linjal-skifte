#include <math.h>

#include "kinds.h"
#include "own.h"

/* What Figures is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "figures.";

/* In the order that Linjal's schema has them in. A throw sets those that it changes itself (figures_throw). */
#define HELD Figures
static const Own SETTINGS[] = {
	PLAIN("mixedFigures", mixed_figures, 0, 1),
	PLAIN("density", density, 0, 1),
	PLAIN("weight", weight, 0.1, 8),
	WHOLE("lobeCount", lobe_count, 0, 24),
	PLAIN("hole", hole, 0, 0.95),
	PLAIN("bend", bend, 0, 1),
	PLAIN("swell", swell, 0, 1),
	PLAIN("lean", lean, 0, 1),
	PLAIN("accentShare", accent_share, 0, 1),
	PLAIN("size", size, 0.1, 4),
	PLAIN("turn", turn, -360, 360),
};
static const Own SET[] = {
	PLAIN("letterSpacing", letter_spacing, 0.5, 3),
};
static const Own SAID[] = {
	PLAIN("captions", captions, 0, 1),
	PLAIN("textSize", text_size, 0.4, 4),
};
static const Own LAID[] = {
	PLAIN("gap", gap, 0, 0.2),
	PLAIN("padding", padding, 0, 0.2),
	PLAIN("mixedGrounds", mixed_grounds, 0, 1),
	WHOLE("copyCount", copy_count, 0, 12),
	PLAIN("copyTurn", copy_turn, -180, 180),
	PLAIN("copyScale", copy_scale, 0.3, 1.6),
	PLAIN("sliced", sliced, 0, 1),
	WHOLE("sliceCount", slice_count, 2, 40),
	PLAIN("wobble", wobble, 0, 1),
	PLAIN("stepped", stepped, 0, 1),
	PLAIN("twist", twist, -2, 2),
	PLAIN("bulge", bulge, -1, 1),
};
static const Own SIZED[] = {
	PLAIN("wordSize", word_size, 0, 3),
};
#undef HELD
#define HELD FigureCard
static const Own CARD[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("width", width, 0.03, 2),
	PLAIN("height", height, 0.03, 2),
	WHOLE("reading", reading, 0, 999),
	WHOLE("colorShift", color_shift, 0, 5),
	PLAIN("turn", turn, -360, 360),
	PLAIN("size", size, 0.1, 4),
	WHOLE("pace", pace, -8, 8),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(SETTINGS), GROUP(SIZED), GROUP(SET), GROUP(SAID), GROUP(LAID)}, OWN_CARD = GROUP(CARD);

const char *const FIGURE_WORD_NAMES[] = {"auto", "none", "CORONA", "BLOOM", "AUREOLE", "WREATH", "TIDE", "ECHO", "DRIFT", "BASALT", "DEPTH", "SHAFT",
	"INWARD", "VAULT", "CITADEL", "QUARRY", "MASS", "TERRACE", "GRAIN", "CHORUS", "SWARM", "TEMPO", "CREASE", "FAN", "PLISSE", "LOUVER", "ECLIPSE", "NOON",
	"GLOBE", "DUSK", "TETHER", "KNOT", "LOOP", "BOND", "VORTEX", "MAELSTROM", "NAUTILUS", "TURBINE", "NOVA", "SIGNAL", "FLARE", "ZENITH", "TOTEM", "COLUMN",
	"SPINDLE", "TOWER", "ORBIT", "CAROUSEL", "GYRE", "HOOP", "BEAT", "TREMOLO", "SHIMMER", "PHASE", "SEAL", "EMBLEM", "MOSAIC", "CREST"};
static const char *const LAYOUTS[] = {"sheet", "strip", "board"}, *const PLACES[] = {"auto", "below", "centered", "beside", "stacked", "behind"},
	*const FONTS_NAMED[] = {"plain", "wide", "tall"};
static const OwnList CARDS = {"cards", offsetof(Figures, cards), offsetof(Figures, card_count), sizeof(FigureCard), MOST_FIGURE_CARDS, &USUAL_FIGURE_CARD,
	GROUP(CARD), "figure", offsetof(FigureCard, figure), KINDS[K_FIGURES].variants, FIGURE_KINDS, 0, NULL};

const FigureCard USUAL_FIGURE_CARD = {.x = 0.5, .y = 0.5, .width = 0.5, .height = 0.5, .size = 1, .pace = 1};

Figures figures_default(void) {
	return (Figures){.deals_cards = true, .shows_rules = true, .frame = FRAMED_NONE, .density = 0.45, .weight = 1, .hole = 0.3, .bend = 0.35, .swell = 0.5,
		.lean = 0.3, .size = 1, .word_size = 1, .letter_spacing = 0.96, .captions = 1, .text_size = 1, .gap = 0.04, .padding = 0.05, .copy_turn = 12,
		.copy_scale = 0.9, .slice_count = 9};
}

/* The ground and the ink: a third is an accent, which few of them need. */
static const uint32_t OWN_SETS[13][4] = {
	{0x101011, 0xf6f4ee},           /* Dark room */
	{0xf3f1ea, 0x141414},           /* White room */
	{0xe8401f, 0xfff3e6},           /* Vermilion wall */
	{0x1d3ddb, 0xf4f0e4},           /* Cobalt wall */
	{0x0f3a2c, 0xefe6cf},           /* Pine board */
	{0xf4d35e, 0x1c1a14},           /* Butter */
	{0xcbb8f0, 0x20123d},           /* Lilac press */
	{0xf2e6d0, 0xa8361a},           /* Rust on cream */
	{0x0d1330, 0xf0c987},           /* Gold on navy */
	{0x3b0a12, 0xf4cfc2},           /* Bordeaux */
	{0xf4f0e6, 0x161616, 0xf0482c}, /* Two inks */
	{0x0e0e10, 0xf4f2ec, 0xff5a2a}, /* Stage door */
	{0x0b62c9, 0xeaf6ff, 0xffd23f}, /* Pool side */
};

static double rounded(double x) { return js_round(x * 10000) / 10000 + 0.0; }

/* One alone most of the time, plain and large, and at most one thing out of the ordinary. */
void figures_throw(Pattern *p, Rng *rng, bool in_set) {
	static const uint8_t COUNTS[] = {2, 3, 4, 6, 8, 9}, FRAMES[] = {FRAMED_NONE, FRAMED_NONE, FRAMED_NONE, FRAMED_LINE, FRAMED_CORNERS, FRAMED_CROSSES, FRAMED_RULER};
	Figures *f = &p->figures;
	double t[14];
	for (int i = 0; i < 14; i++) t[i] = rng_next(rng);
	const double many = t[1], odd = t[5], much = t[6], heavy = t[8], lit = t[9], open = t[10], font = t[12];
	const bool is_alone = many < 0.72;
	p->variant = pick_by(t[0], FIGURE_KINDS);
	p->count = is_alone ? 1 : COUNTS[pick_by(much, 6)];
	if (t[3] < 0.95 && !in_set) wear_own(p, OWN_SETS[pick_by(t[2], 13)]);
	f->layout = many > 0.93 ? 2 : 0;
	f->mixed_figures = is_alone || t[13] < 0.3 ? 0 : 1;
	f->density = rounded(0.25 + t[7] * 0.5), f->weight = rounded(0.75 + heavy * 0.7), f->hole = rounded(0.12 + open * 0.4);
	f->bend = rounded(0.15 + t[11] * 0.55), f->swell = rounded(0.25 + heavy * 0.6), f->lean = rounded(0.1 + open * 0.6);
	f->accent_share = lit < 0.3 ? rounded(0.05 + lit * 0.6) : 0;
	f->frame = FRAMES[pick_by(t[4], sizeof FRAMES)];
	f->word_font = font < 0.62 ? 0 : font < 0.8 ? 1 : 2;
	f->mixed_grounds = !is_alone && lit < 0.5 ? 0.5 : 0;
	f->gap = is_alone ? 0.07 : 0.035;
	switch (odd < 0.42 ? pick_by(odd / 0.42, 9) : -1) {
	case 0: f->copy_count = 2 + floor(much * 5), f->copy_turn = rounded(4 + much * 20), f->copy_scale = 0.86; break;
	case 1: f->sliced = rounded(0.08 + much * 0.35), f->slice_count = 4 + floor(much * 14); break;
	case 2: f->sliced = 0.12, f->slice_count = 7, f->bends_word = true; break;
	case 3: f->wobble = rounded(0.15 + much * 0.4); break;
	case 4: f->stepped = rounded(0.25 + much * 0.5); break;
	case 5: f->twist = rounded((much < 0.5 ? -1 : 1) * (0.25 + much * 0.6)); break;
	case 6: f->size = rounded(1.5 + much * 0.8), f->word = WORD_NONE, f->captions = 0; break;
	case 7: f->word_place = SET_BEHIND, f->word_font = 2; break;
	case 8: f->word_place = SET_BESIDE; break;
	default: break;
	}
}

enum LinkRead figures_from(const Members *top, Pattern *p) {
	Reader at;
	Members m;
	Figures *f = &p->figures;
	if (!member(top, "figures", &at)) return LINK_READ;
	if (!read_object(&at, &m) || !flag_of(&m, "dealsCards", &f->deals_cards) || !flag_of(&m, "bendsWord", &f->bends_word) || !flag_of(&m, "showsRules", &f->shows_rules)) return LINK_NOT;
	for (int i = 0; i < 5; i++)
		if (!own_of(&m, &OWN[i], f)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "layout", LAYOUTS, 3, &f->layout);
	if (read == LINK_READ) read = name_of(&m, "wordPlace", PLACES, 6, &f->word_place);
	if (read == LINK_READ) read = name_of(&m, "word", FIGURE_WORD_NAMES, WORD_FIRST + FIGURE_WORDS, &f->word);
	if (read == LINK_READ) read = name_of(&m, "wordFont", FONTS_NAMED, 3, &f->word_font);
	if (read == LINK_READ) read = name_of(&m, "frame", CARD_FRAMES, 6, &f->frame);
	if (read == LINK_READ) read = lists_from(&m, &CARDS, 1, f);
	if (read == LINK_READ) read = list_choice_from(&m, &CARDS, f, "ground", offsetof(FigureCard, ground), CARD_GROUNDS, 3);
	if (read == LINK_READ) read = list_choice_from(&m, &CARDS, f, "word", offsetof(FigureCard, word), FIGURE_WORD_NAMES, WORD_FIRST + FIGURE_WORDS);
	/* As with Readouts: a heap of cards, each with copies, may cover the picture so many times that it'd take minutes. */
	double covered = 0;
	for (int i = 0; i < f->card_count && !f->deals_cards; i++) covered += fmin(f->cards[i].width, 1) * fmin(f->cards[i].height, 1) * (1 + f->copy_count);
	return read == LINK_READ && covered > MOST_FIGURES_COVERED ? LINK_OTHER : read;
}

static const char *yes(bool is) { return is ? "true" : "false"; }

void figures_put(Writer *w, const Pattern *p) {
	const Figures *f = &p->figures;
	put(w, ",\"figures\":{\"dealsCards\":%s,\"cards\":[", yes(f->deals_cards));
	for (int i = 0; i < f->card_count; i++) {
		const FigureCard *card = &f->cards[i];
		put(w, "%s{\"id\":\"%s\",\"figure\":\"%s\",\"ground\":\"%s\",\"word\":\"%s\"", i ? "," : "", card->id, KINDS[K_FIGURES].variants[card->figure],
			CARD_GROUNDS[card->ground], FIGURE_WORD_NAMES[card->word]);
		put_own(w, &OWN_CARD, card, ",");
		put(w, "}");
	}
	put(w, "],\"layout\":\"%s\"", LAYOUTS[f->layout]);
	put_own(w, &OWN[0], f, ",");
	put(w, ",\"wordPlace\":\"%s\",\"word\":\"%s\"", PLACES[f->word_place], FIGURE_WORD_NAMES[f->word]);
	put_own(w, &OWN[1], f, ",");
	put(w, ",\"wordFont\":\"%s\"", FONTS_NAMED[f->word_font]);
	put_own(w, &OWN[2], f, ",");
	put(w, ",\"bendsWord\":%s", yes(f->bends_word));
	put_own(w, &OWN[3], f, ",");
	put(w, ",\"frame\":\"%s\",\"showsRules\":%s", CARD_FRAMES[f->frame], yes(f->shows_rules));
	put_own(w, &OWN[4], f, ",");
	put(w, "}");
}
