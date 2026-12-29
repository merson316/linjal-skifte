#include "kinds.h"
#include "own.h"

/* What Light bars are given: their settings, what a random throw makes, and their part of a link. Linjal's patternLightLook.ts. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "lightBars.";

/* In the order that Linjal's schema has them in, as far as its choices, which are in among them. */
#define HELD LightBars
static const Own ROWS[] = {WHOLE("rowCount", row_count, 1, 4)};
static const Own LIGHT[] = {
	THROWN("length", length, 0.1, 3, 80, 125, 1),
	THROWN("width", width, 0.05, 6, 60, 190, 1),
	THROWN("spread", spread, 0, 3, 80, 120, 0.6),
	THROWN("brightness", brightness, 0, 3, 85, 125, 1),
	PLAIN("colorSpan", color_span, 0.15, 4),
	PLAIN("slide", slide, -4, 4),
	THROWN("darkShare", dark_share, 0, 0.9, 25, 55, 1),
	THROWN("sideFade", side_fade, 0, 1, 50, 100, 1),
	THROWN("endFade", end_fade, 0, 1, 0, 60, 1),
};
static const Own REST[] = {
	THROWN("edgeStrength", edge_strength, 0, 1, 25, 90, 1),
	THROWN("grainStrength", grain_strength, 0, 1, 0, 10, 1),
	PLAIN("grainSize", grain_size, 0.5, 8),
	PLAIN("twist", twist, -720, 720),
	PLAIN("climb", climb, -2, 2),
	PLAIN("waveDepth", wave_depth, 0, 1),
	PLAIN("waveCount", wave_count, 0.5, 12),
	PLAIN("stagger", stagger, -1, 1),
	PLAIN("cutShare", cut_share, 0, 0.9),
	WHOLE("cutCount", cut_count, 1, 16),
	PLAIN("cutStep", cut_step, -4, 4),
	PLAIN("taper", taper, -1, 1),
};
#undef HELD
#define HELD LightRow
static const Own ROW[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("length", length, 0.02, 4),
	PLAIN("width", width, 0.01, 4),
	PLAIN("spread", spread, 0, 8),
	PLAIN("inset", inset, 0, 2),
	PLAIN("angle", angle, -360, 360),
	PLAIN("countScale", count_scale, 0.1, 4),
	PLAIN("strength", strength, 0, 2),
	PLAIN("colorShift", color_shift, -4, 4),
	WHOLE("pace", pace, -8, 8),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(ROWS), GROUP(LIGHT), GROUP(REST)}, OWN_ROW = GROUP(ROW);

static const char *const LAYOUT_NAMES[] = {"side", "fan", "bloom", "nested", "wave", "spiral"};
static const char *const SHAPE_NAMES[] = {"any", "bar", "petal", "circle", "hoop", "arch", "block", "diamond", "triangle", "drop", "wave"};
static const char *const MIXING_NAMES[] = {"auto", "light", "ink"};
static const OwnList ROW_LIST = {"rows", offsetof(LightBars, rows), offsetof(LightBars, own_count), sizeof(LightRow), MOST_LIGHT_ROWS, &USUAL_LIGHT_ROW,
	GROUP(ROW), "layout", offsetof(LightRow, layout), LAYOUT_NAMES, LIGHT_LAYOUTS, 0, NULL};

const LightRow USUAL_LIGHT_ROW = {.shape = BARS_BAR, .x = 0.5, .y = 0.5, .length = 0.8, .width = 0.16, .spread = 1, .inset = 0.1, .count_scale = 1,
	.strength = 1, .pace = 1};

LightBars light_bars_default(void) {
	return (LightBars){.deals_rows = true, .row_count = 1, .length = 1, .width = 1, .spread = 1, .brightness = 1, .color_span = 1, .slide = 0.55,
		.dark_share = 0.4, .side_fade = 0.8, .end_fade = 0.25, .edge_strength = 0.6, .grain_strength = 0.05, .grain_size = 1.4, .wave_count = 2,
		.cut_count = 5, .cut_step = 1};
}

/* The ground, then the lights in the order they lie along each bar. */
static const uint32_t OWN_SETS[8][7] = {
	{0x14121c, 0x5a2ba8, 0xff3d3d, 0xffd02e, 0x3ddc6b, 0x2f7dff}, /* Full spectrum */
	{0x07060d, 0x3a12a8, 0xc2169a, 0xff4a26, 0xffb23e, 0x1f9c96}, /* Blacklight */
	{0x050b14, 0x123f9c, 0x18b7c9, 0x7df5b4, 0x8a5cff},           /* Polar */
	{0x120a12, 0x7a1f5c, 0xff3f5e, 0xff9d3c, 0xffe08a},           /* Last light */
	{0x06070c, 0x1c2fff, 0x6d8bff, 0xe6f0ff},                     /* Cold tube */
	{0x0a0812, 0x5b21ff, 0xff4fd0, 0xc6ff3a},                     /* Lime and violet */
	{0xf5f1e6, 0x00a0d8, 0x7b4fd6, 0xff4f7d, 0xffc21a},           /* Wet ink */
	{0xfbf6ee, 0xff8a5c, 0xff5fa2, 0x5b8cff},                     /* Gelatin */
};

/* Seldom more than two rows, and one warp at most, so it stays calm. */
void light_bars_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint8_t LAYOUTS[] = {BARS_SIDE, BARS_SIDE, BARS_FAN, BARS_FAN, BARS_BLOOM, BARS_BLOOM, BARS_NESTED, BARS_WAVE, BARS_SPIRAL};
	LightBars *l = &p->light_bars;
	for (int i = 0; i < 3; i++) throw_group(thrown, &OWN[i], l);
	double t[9];
	for (int i = 0; i < 9; i++) t[i] = rng_next(rng);
	const double many = t[3], slid = t[4], much = t[7], leans = t[8];
	p->variant = LAYOUTS[pick_by(t[0], sizeof LAYOUTS)];
	p->angle = leans < 0.45 ? 0 : js_round((leans - 0.725) * (p->variant == BARS_FAN ? 90 : 160)) + 0.0;
	if (t[1] < 0.92 && !in_set) wear_own(p, OWN_SETS[pick_by(t[2], 8)]);
	/* Long rows that lie across each other get muddled when there are three. */
	l->row_count = many < 0.66 ? 1 : many < 0.93 || p->variant == BARS_SIDE || p->variant == BARS_WAVE ? 2 : 3;
	l->slide = js_round((slid < 0.75 ? 0.25 + slid * 0.8 : -(slid - 0.4)) * 100) / 100;
	l->color_span = js_round((0.75 + t[5] * 0.7) * 100) / 100;
	switch (t[6] < 0.42 ? pick_by(t[6] / 0.42, 6) : -1) {
	case 0: l->twist = (much - 0.5) * 260; break;
	case 1: l->wave_depth = 0.25 + much * 0.5, l->wave_count = 1 + js_round(much * 3); break;
	case 2: l->climb = (much - 0.5) * 0.9; break;
	case 3: l->stagger = 0.08 + much * 0.2; break;
	case 4: l->taper = 0.3 + much * 0.5; break;
	case 5: l->cut_share = 0.25 + much * 0.3, l->cut_count = 3 + js_round(much * 5), l->cut_step = 1 + many; break;
	default: break;
	}
}

enum LinkRead light_bars_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	LightBars *l = &p->light_bars;
	if (!member(top, "lightBars", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !flag_of(&m, "dealsRows", &l->deals_rows)) return LINK_NOT;
	for (int i = 0; i < 3; i++)
		if (!own_of(&m, &OWN[i], l)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "shape", SHAPE_NAMES, LIGHT_SHAPES, &l->shape);
	if (read == LINK_READ) read = name_of(&m, "mixing", MIXING_NAMES, 3, &l->mixing);
	if (read == LINK_READ) read = lists_from(&m, &ROW_LIST, 1, l);
	/* A row has a shape of its own: any but the first. */
	for (int i = 0; i < l->own_count; i++) l->rows[i].shape -= BARS_BAR;
	if (read == LINK_READ) read = list_choice_from(&m, &ROW_LIST, l, "shape", offsetof(LightRow, shape), &SHAPE_NAMES[BARS_BAR], LIGHT_SHAPES - BARS_BAR);
	for (int i = 0; i < l->own_count; i++) l->rows[i].shape += BARS_BAR;
	return read;
}

void light_bars_put(Writer *w, const Pattern *p) {
	const LightBars *l = &p->light_bars;
	put(w, ",\"lightBars\":{\"dealsRows\":%s,\"shape\":\"%s\"", l->deals_rows ? "true" : "false", SHAPE_NAMES[l->shape]);
	put_own(w, &OWN[0], l, ",");
	put(w, ",\"rows\":[");
	for (int i = 0; i < l->own_count; i++) {
		const LightRow *row = &l->rows[i];
		put(w, "%s{\"id\":\"%s\",\"layout\":\"%s\",\"shape\":\"%s\"", i ? "," : "", row->id, LAYOUT_NAMES[row->layout], SHAPE_NAMES[row->shape]);
		put_own(w, &OWN_ROW, row, ",");
		put(w, "}");
	}
	put_own(w, &OWN[1], l, "],");
	put(w, ",\"mixing\":\"%s\"", MIXING_NAMES[l->mixing]);
	put_own(w, &OWN[2], l, ",");
	put(w, "}");
}
