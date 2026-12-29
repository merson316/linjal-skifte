#include <math.h>

#include "kinds.h"
#include "own.h"

/* What a Split colour is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}
#define NUMBER(name, field, least, most, low, high, step, often, whole) {name, offsetof(HELD, field), least, most, low, high, step, 1, often, whole}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "split.";

/* In the order that Linjal's schema has them in, as far as its choices, which are in among them. */
#define HELD SplitColor
static const Own DEALT[] = {
	WHOLE("figureCount", figure_count, 1, 9),
	PLAIN("finerBy", finer_by, 0, 1),
	PLAIN("smallerBy", smaller_by, 0, 0.6),
};
static const Own PARTING[] = {
	{"distance", offsetof(HELD, distance), 0, 0.3, 1.6, 4, 0.1, 100, 1, false},
	NUMBER("angle", angle, -360, 360, -60, 60, 1, 0.3, false),
	NUMBER("twist", twist, -45, 45, -7, 7, 0.5, 0.15, false),
	THROWN("fan", fan, 0, 1, 50, 100, 0.18),
};
static const Own LINES[] = {
	NUMBER("lineAngle", line_angle, -180, 180, -62, 40, 1, 1, false),
	THROWN("lineBend", line_bend, -1, 1, -70, 70, 0.4),
	THROWN("angularity", angularity, 0, 1, 100, 100, 0.12),
	NUMBER("cornerCount", corner_count, 3, 12, 4, 9, 1, 1, true),
	THROWN("wring", wring, -2, 2, -90, 90, 0.14),
	THROWN("rippleDepth", ripple_depth, 0, 1, 15, 60, 0.12),
	NUMBER("rippleCount", ripple_count, 0.5, 12, 1, 6, 0.5, 1, false),
	THROWN("slipDistance", slip_distance, 0, 1, 12, 45, 0.12),
	NUMBER("slipCount", slip_count, 2, 40, 4, 20, 1, 1, true),
	NUMBER("turnLag", turn_lag, -60, 60, -16, 16, 1, 0.18, false),
	THROWN("crowding", crowding, -1, 1, -70, 70, 0.35),
	THROWN("raggedness", raggedness, 0, 1, 0, 80, 1),
	THROWN("looseShare", loose_share, 0, 1, 22, 60, 0.38),
	NUMBER("looseAngle", loose_angle, -360, 360, -75, 30, 1, 1, false),
	THROWN("looseReach", loose_reach, 0, 2, 35, 120, 1),
	THROWN("looseGather", loose_gather, -1, 1, -40, 90, 0.5),
	NUMBER("pieceLength", piece_length, 0.3, 8, 0.8, 3.5, 0.1, 1, false),
	THROWN("pieceSpin", piece_spin, 0, 1, 15, 90, 1),
	THROWN("pieceLoss", piece_loss, 0, 1, 30, 80, 1),
};
#undef HELD
#define HELD SplitFigure
static const Own FIGURE[] = {
	PLAIN("x", x, 0, 1),
	PLAIN("y", y, 0, 1),
	PLAIN("size", size, 0.02, 4),
	PLAIN("turn", turn, -360, 360),
	PLAIN("tilt", tilt, -180, 180),
	PLAIN("angle", angle, -360, 360),
	PLAIN("lineScale", line_scale, 0.2, 12),
	WHOLE("pace", pace, -8, 8),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(DEALT), GROUP(PARTING), GROUP(LINES)}, OWN_FIGURE = GROUP(FIGURE);

static const char *const SUBJECT_KINDS[] = {"any", "ring", "knot", "ball", "shell", "spring", "vase", "goblet", "pawn", "cloth", "cube", "gem", "crystal",
	"column", "pyramid", "disc", "donut", "crescent", "heart", "star", "flower", "drop", "arch", "person", "letter"};
static const char *const MIXING_NAMES[] = {"auto", "light", "ink"};
static const char *const LETTERS[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X",
	"Y", "Z", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
static const OwnList FIGURES = {"figures", offsetof(SplitColor, figures), offsetof(SplitColor, own_count), sizeof(SplitFigure), MOST_SPLIT_FIGURES,
	&USUAL_SPLIT_FIGURE, GROUP(FIGURE), "letter", offsetof(SplitFigure, letter), LETTERS, 36, 0, NULL};

const SplitFigure USUAL_SPLIT_FIGURE = {.figure = SPLIT_RING, .x = 0.5, .y = 0.5, .size = 0.9, .line_scale = 1, .pace = 1};

SplitColor split_color_default(void) {
	return (SplitColor){.deals_figures = true, .figure_count = 1, .distance = 0.028, .line_angle = -28, .corner_count = 6, .ripple_count = 3,
		.slip_count = 9, .raggedness = 0.25, .loose_angle = -40, .loose_reach = 0.7, .piece_length = 1.4, .piece_spin = 0.5, .piece_loss = 0.5};
}

/* The ground, then each colour its lines are drawn in. */
static const uint32_t OWN_SETS[7][5] = {
	{0x050507, 0xff2a2a, 0x1fff4e, 0x2a48ff}, /* Three lights */
	{0xf6f2e8, 0x00a9e0, 0xff3f9f, 0xffd90f}, /* Three inks */
	{0x06060a, 0xff3b30, 0x00e0ff},           /* Two lights */
	{0x0b0714, 0xff2fa0, 0xff9a1f, 0x3d5bff}, /* Late neon */
	{0x04100f, 0x18ffb0, 0x7a5cff, 0xff5c8a}, /* Aurora */
	{0x08080c, 0xff6a1a, 0x2b8cff},           /* Ember and ice */
	{0xf3ede0, 0xff5a47, 0x1f6fd6},           /* Two plates */
};

void split_color_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint8_t STYLES[] = {SPLIT_SCRIBBLE, SPLIT_SCRIBBLE, SPLIT_SCRIBBLE, SPLIT_HATCHING, SPLIT_HATCHING, SPLIT_MESH, SPLIT_MESH, SPLIT_ZIGZAG,
		SPLIT_LOOPS};
	SplitColor *s = &p->split;
	for (int i = 1; i < 3; i++) throw_group(thrown, &OWN[i], s);
	s->shows_far_side = own_share(thrown, PATH, "showsFarSide") < 0.12;
	double t[7];
	for (int i = 0; i < 7; i++) t[i] = rng_next(rng);
	p->variant = STYLES[pick_by(t[0], sizeof STYLES)];
	if (t[1] < 0.9 && !in_set) wear_own(p, OWN_SETS[pick_by(t[2], 7)]);
	p->line_width = fmax(js_round(p->size * (0.14 + t[3] * 0.12) * 2) / 2, 1.5);
	p->line = L_SOLID;
	const bool row = t[4] < 0.24;
	s->figure_count = row ? 2 + pick_by(t[6], 3) : 1;
	s->finer_by = row && t[5] < 0.7 ? 0.8 : 0;
	s->smaller_by = row && t[5] < 0.35 ? 0.16 : 0;
}

enum LinkRead split_color_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	SplitColor *s = &p->split;
	if (!member(top, "split", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !flag_of(&m, "dealsFigures", &s->deals_figures) || !flag_of(&m, "showsFarSide", &s->shows_far_side)) return LINK_NOT;
	for (int i = 0; i < 3; i++)
		if (!own_of(&m, &OWN[i], s)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "subject", SUBJECT_KINDS, SPLIT_KINDS, &s->subject);
	if (read == LINK_READ) read = name_of(&m, "mixing", MIXING_NAMES, 3, &s->mixing);
	if (read == LINK_READ) read = lists_from(&m, &FIGURES, 1, s);
	/* A figure is any but the first. */
	for (int i = 0; i < s->own_count; i++) s->figures[i].figure -= SPLIT_RING;
	if (read == LINK_READ) read = list_choice_from(&m, &FIGURES, s, "figure", offsetof(SplitFigure, figure), &SUBJECT_KINDS[SPLIT_RING], SPLIT_KINDS - SPLIT_RING);
	for (int i = 0; i < s->own_count; i++) s->figures[i].figure += SPLIT_RING;
	return read;
}

void split_color_put(Writer *w, const Pattern *p) {
	const SplitColor *s = &p->split;
	put(w, ",\"split\":{\"dealsFigures\":%s,\"subject\":\"%s\"", s->deals_figures ? "true" : "false", SUBJECT_KINDS[s->subject]);
	put_own(w, &OWN[0], s, ",");
	put(w, ",\"figures\":[");
	for (int i = 0; i < s->own_count; i++) {
		const SplitFigure *one = &s->figures[i];
		put(w, "%s{\"id\":\"%s\",\"figure\":\"%s\",\"letter\":\"%s\"", i ? "," : "", one->id, SUBJECT_KINDS[one->figure], LETTERS[one->letter]);
		put_own(w, &OWN_FIGURE, one, ",");
		put(w, "}");
	}
	put(w, "],\"showsFarSide\":%s", s->shows_far_side ? "true" : "false");
	put_own(w, &OWN[1], s, ",");
	put(w, ",\"mixing\":\"%s\"", MIXING_NAMES[s->mixing]);
	put_own(w, &OWN[2], s, ",");
	put(w, "}");
}
