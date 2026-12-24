#include <math.h>
#include <string.h>

#include "color.h"
#include "kinds.h"
#include "own.h"

/* One line's settings, and what a random one looks like: Linjal's patternOneLineLooks.ts. Thrown each by
 * itself they'd fight one another (a pulse needs a dark ground, a shape a fine line), so a throw takes one
 * of a few looks that hold together, and moves about within it. */

#define NUMBER(name, field, least, most, whole) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, whole}
#define GROUP(list) {"", list, sizeof list / sizeof *list}

#define HELD OneLine
static const Own LINE[] = {
	NUMBER("thickness", thickness, 0.02, 0.95, false),
	NUMBER("roundness", roundness, 0, 1, false),
	NUMBER("zigzag", zigzag, 0, 1, false),
	NUMBER("inset", inset, 0, 0.4, false),
	NUMBER("evenWidth", even_width, 0, 1, false),
	NUMBER("nib", nib, 0, 1, false),
	NUMBER("colorRuns", color_runs, 1, 200, true),
	NUMBER("drawnShare", drawn_share, 0.01, 1, false),
	NUMBER("drawShift", draw_shift, -100, 100, false),
};
#undef HELD
#define HELD LinePulse
static const Own PULSE[] = {
	NUMBER("strength", strength, 0, 1, false),
	NUMBER("count", count, 1, 200, true),
	NUMBER("length", length, 0.01, 1, false),
	NUMBER("speed", speed, -8, 8, true),
};
#undef HELD
#define HELD LineSway
static const Own SWAY[] = {NUMBER("strength", strength, 0, 1, false), NUMBER("scale", scale, 0.05, 1, false)};
#undef HELD
#define HELD LineSwell
static const Own SWELL[] = {NUMBER("strength", strength, 0, 1, false), NUMBER("spacing", spacing, 1, 200, false)};
#undef HELD
#define HELD LineGlow
static const Own GLOW[] = {NUMBER("strength", strength, 0, 3, false), NUMBER("reach", reach, 0, 120, false)};
#undef HELD
#define HELD LineEndDot
static const Own END_DOT[] = {NUMBER("size", size, 0, 1, false)};
#undef HELD
#define HELD LineFocus
static const Own FOCUS[] = {
	NUMBER("x", x, 0, 1, false),
	NUMBER("y", y, 0, 1, false),
	NUMBER("size", size, 0.05, 2, false),
	NUMBER("turn", turn, -360, 360, false),
	NUMBER("softness", softness, 0, 1, false),
	NUMBER("detail", detail, 0, 3, true),
	NUMBER("pull", pull, -1, 1, false),
	NUMBER("swell", swell, -1, 1, false),
};
#undef HELD
#define HELD LineCompanion
static const Own COMPANION[] = {NUMBER("width", width, 0.02, 1, false), NUMBER("strength", strength, 0, 1, false)};
#undef HELD
static const OwnGroup OWN_LINE = GROUP(LINE);

static const char *const ALONG_NAMES[ALONGS] = {"length", "bands", "place", "focus", "single"};
static const char *const SHAPE_NAMES[LINE_SHAPES] = {"heart", "star", "ball", "disc", "ring", "moon", "band", "hills"};
static const char *const BESIDE_NAMES[BESIDES] = {"inline", "casing", "shadow", "track"};
static const char *const DOT_NAMES[DOTS_AT] = {"both", "start", "end"};

static const LinePulse USUAL_PULSE = {.id = "p1", .count = 6, .length = 0.35, .speed = 1};
static const LineSway USUAL_SWAY = {.id = "s1", .scale = 0.4};
static const LineSwell USUAL_SWELL = {.id = "s1", .spacing = 12};
static const LineGlow USUAL_GLOW = {.id = "g1", .reach = 16};
static const LineEndDot USUAL_DOT = {.id = "d1", .size = 1};
static const LineFocus USUAL_FOCUS = {.id = "f1", .x = 0.5, .y = 0.5, .size = 0.72, .detail = 2, .swell = 0.8};
static const LineCompanion USUAL_COMPANION = {.id = "c1", .width = 0.25, .strength = 1};

/* A list, whose items each start with their name: then what they choose of, if anything, their numbers, and
 * whether someone put them there, for those that say so. */
typedef struct {
	const char *name;
	size_t items, count, each;
	int most;
	const void *usual;
	OwnGroup numbers;
	const char *choice;
	size_t choice_at;
	const char *const *names;
	int name_count;
	size_t placed_at;
} List;

#define LISTED(name, items, count, type, most, usual, numbers) \
	name, offsetof(OneLine, items), offsetof(OneLine, count), sizeof(type), most, &usual, GROUP(numbers)
static const List LISTS[] = {
	{LISTED("pulses", pulses, pulse_count, LinePulse, MOST_PULSES, USUAL_PULSE, PULSE), NULL, 0, NULL, 0, 0},
	{LISTED("sways", sways, sway_count, LineSway, MOST_OF_LINE, USUAL_SWAY, SWAY), NULL, 0, NULL, 0, 0},
	{LISTED("swells", swells, swell_count, LineSwell, MOST_OF_LINE, USUAL_SWELL, SWELL), NULL, 0, NULL, 0, 0},
	{LISTED("glows", glows, glow_count, LineGlow, MOST_OF_LINE, USUAL_GLOW, GLOW), NULL, 0, NULL, 0, 0},
	{LISTED("endDots", dots, dot_count, LineEndDot, MOST_OF_LINE, USUAL_DOT, END_DOT),
		"at", offsetof(LineEndDot, at), DOT_NAMES, DOTS_AT, 0},
	{LISTED("focuses", focuses, focus_count, LineFocus, MOST_FOCUSES, USUAL_FOCUS, FOCUS),
		"shape", offsetof(LineFocus, shape), SHAPE_NAMES, LINE_SHAPES, offsetof(LineFocus, is_placed)},
	{LISTED("companions", companions, companion_count, LineCompanion, MOST_OF_LINE, USUAL_COMPANION, COMPANION),
		"style", offsetof(LineCompanion, style), BESIDE_NAMES, BESIDES, offsetof(LineCompanion, is_placed)},
};
enum { LIST_COUNT = sizeof LISTS / sizeof *LISTS };

OneLine one_line_default(void) {
	return (OneLine){.thickness = 0.5, .roundness = 0.5, .inset = 0.02, .color_runs = 1, .drawn_share = 1,
		.pulse_count = 1, .sway_count = 1, .swell_count = 1, .glow_count = 1, .dot_count = 1, .pulses = {USUAL_PULSE},
		.sways = {USUAL_SWAY}, .swells = {USUAL_SWELL}, .glows = {USUAL_GLOW}, .dots = {USUAL_DOT}};
}

/* --- Thrown at random --- */

/* The colours made for it, the ground first. */
static const struct {
	int count;
	uint32_t colors[6];
} OWN_SETS[] = {
	{6, {0x101014, 0xff4b5c, 0xffb22e, 0x35d99a, 0x2aa5ff, 0x9a5cff}}, /* Spectrum */
	{2, {0x0b0d12, 0xffb52e}},                                         /* Filament */
	{2, {0xf4efe4, 0x161412}},                                         /* Ink pen */
	{2, {0xf6f1e7, 0xe4322b}},                                         /* Signal red */
	{4, {0x07080d, 0x19e3ff, 0x7a5cff, 0xff3d9a}},                     /* Tube */
	{3, {0x0b1020, 0x34508f, 0xfff3c4}},                               /* Moonlit */
	{2, {0x12357d, 0xe9f2ff}},                                         /* Drafting */
	{4, {0x170b0c, 0x7a1f1c, 0xff5a1f, 0xffd694}},                     /* Coals */
	{3, {0xf3c64e, 0x1f4e9c, 0xe0412b}},                               /* Riso */
	{3, {0xeef3ea, 0x0b4f48, 0x2bb39a}},                               /* Seafoam */
};
enum { OWN_SET_COUNT = sizeof OWN_SETS / sizeof *OWN_SETS };

typedef struct {
	Pattern *p;
	OneLine *line;
	Rng *rng;
	bool in_set;
} Throw;

typedef struct {
	int count;
	Rgba v[MOST_COLORS + 1];
} Colors;

/* What a look asks of its colours. */
enum Suits { SUITS_ANY, SUITS_DARK, SUITS_TWO, SUITS_THREE, SUITS_FOUR };

static Rgba of_hex(uint32_t hex) { return (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255}; }

/* To the hundredth. */
static double between(Throw *t, double low, double high) {
	return js_round((low + rng_next(t->rng) * (high - low)) * 100) / 100;
}

static int pick(Throw *t, int count) { return pick_by(rng_next(t->rng), count); }
#define PICK(t, ...) ((const double[]){__VA_ARGS__})[pick(t, (int)(sizeof((const double[]){__VA_ARGS__}) / sizeof(double)))]

static bool is_dark(Rgba ground) { return color_lightness(ground) < 0.35; }

static bool suits(const Colors *colors, enum Suits asked) {
	switch (asked) {
	case SUITS_DARK: return is_dark(colors->v[0]);
	case SUITS_TWO: return colors->count == 2;
	case SUITS_THREE: return colors->count > 2;
	case SUITS_FOUR: return colors->count > 3;
	default: return true;
	}
}

/* The ground and the colours that stand out from it: a line can't be read in one that doesn't. */
static Colors readable(const Pattern *p, double least) {
	Colors found = {1, {p->colors[0]}};
	double light = color_lightness(p->colors[0]);
	for (int i = 1; i < p->color_count; i++)
		if (fabs(color_lightness(p->colors[i]) - light) > least) found.v[found.count++] = p->colors[i];
	if (found.count == 1) found.v[found.count++] = of_hex(light > 0.6 ? 0x161412 : 0xf4efe4);
	return found;
}

/* One of its own sets that suits, or the colours thrown for any kind when they do. */
static void take_colors(Throw *t, enum Suits asked, double least) {
	bool is_own = rng_next(t->rng) < 0.75;
	Colors colors = readable(t->p, least);
	if (is_own || !suits(&colors, asked)) {
		Colors sets[OWN_SET_COUNT];
		int count = 0;
		for (int i = 0; i < OWN_SET_COUNT; i++) {
			Colors *set = &sets[count];
			*set = (Colors){.count = OWN_SETS[i].count};
			for (int k = 0; k < set->count; k++) set->v[k] = of_hex(OWN_SETS[i].colors[k]);
			count += suits(set, asked);
		}
		int chosen = pick(t, count);
		if (!t->in_set) {
			colors = sets[chosen];
			t->p->set = SET_ITS_OWN;
		} else if (asked == SUITS_TWO && colors.count > 2) {
			/* In the colours it's to have: the one that's read best, of more. */
			double light = color_lightness(colors.v[0]);
			for (int i = 2; i < colors.count; i++)
				if (fabs(color_lightness(colors.v[i]) - light) > fabs(color_lightness(colors.v[1]) - light)) colors.v[1] = colors.v[i];
			colors.count = 2;
		}
	}
	memset(t->p->colors, 0, sizeof t->p->colors);
	memcpy(t->p->colors, colors.v, (size_t)colors.count * sizeof(Rgba));
	t->p->color_count = colors.count;
}

static void take_size(Throw *t, double low, double high) { t->p->size = js_round(between(t, low, high)); }

static LineFocus *take_focus(Throw *t, enum LineShape shape, double detail, double swell) {
	LineFocus *focus = &t->line->focuses[0];
	t->line->focus_count = 1;
	*focus = USUAL_FOCUS;
	focus->shape = shape;
	focus->detail = detail;
	focus->swell = swell;
	return focus;
}

/* Colours from one end to the other, or in bands. */
static void look_run(Throw *t) {
	OneLine *line = t->line;
	take_colors(t, SUITS_FOUR, 0.22);
	bool is_lit = is_dark(t->p->colors[0]) && between(t, 0, 1) < 0.45;
	take_size(t, 24, 64);
	t->p->variant = pick(t, 5);
	line->thickness = between(t, 0.34, 0.78);
	line->roundness = PICK(t, 0, 0.5, 0.5, 0.5, 0.8);
	line->coloring = (enum Along)PICK(t, ALONG_LENGTH, ALONG_LENGTH, ALONG_LENGTH, ALONG_PLACE, ALONG_BANDS);
	line->color_runs = PICK(t, 1, 1, 2, 3);
	line->glows[0].strength = is_lit ? between(t, 0.4, 0.9) : 0;
}

/* A shape drawn by nothing but how fine the line runs. */
static void look_shape(Throw *t) {
	OneLine *line = t->line;
	bool is_ink = between(t, 0, 1) < 0.4;
	enum LineShape form = (enum LineShape)(is_ink ? PICK(t, SHAPE_HEART, SHAPE_STAR, SHAPE_BALL, SHAPE_BALL) :
		PICK(t, SHAPE_HEART, SHAPE_STAR, SHAPE_MOON, SHAPE_BALL, SHAPE_BALL, SHAPE_RING, SHAPE_DISC, SHAPE_HILLS));
	take_size(t, is_ink ? 22 : 26, is_ink ? 30 : 38);
	t->p->variant = (int)PICK(t, V_FOLDED, V_FOLDED, V_WANDER, V_SWITCHBACK);
	t->p->stray = between(t, 0.2, 0.8);
	take_colors(t, is_ink ? SUITS_TWO : SUITS_THREE, is_ink ? 0.22 : 0.12);
	line->thickness = is_ink ? between(t, 0.55, 0.7) : between(t, 0.42, 0.62);
	line->coloring = ALONG_FOCUS;
	line->even_width = is_ink;
	LineFocus *focus = take_focus(t, form, 2, 0);
	focus->size = form == SHAPE_HILLS ? between(t, 0.5, 0.9) : between(t, 0.72, 0.94);
	focus->softness = form == SHAPE_BALL ? 0 : PICK(t, 0, 0, 0.3);
}

/* Even rows that bulge or draw together: the eye sees a form where there's only a line. */
static void look_lens(Throw *t) {
	OneLine *line = t->line;
	take_size(t, 18, 32);
	t->p->variant = (int)PICK(t, V_SWITCHBACK, V_SWITCHBACK, V_KEYS, V_COILED);
	t->p->stray = 0;
	t->p->count = (int)js_round(between(t, 1, 4));
	take_colors(t, SUITS_TWO, 0.22);
	line->thickness = between(t, 0.44, 0.56);
	line->roundness = PICK(t, 0.5, 0.9);
	line->runs_down = between(t, 0, 1) < 0.35;
	LineFocus *focus = take_focus(t, SHAPE_DISC, 0, 0);
	double way = PICK(t, -1, 1);
	focus->pull = way * between(t, 0.4, 0.8);
	focus->size = between(t, 0.8, 1.2);
	focus->x = between(t, 0.3, 0.7);
	focus->y = between(t, 0.35, 0.65);
}

/* Light running along it in the dark. */
static void look_pulses(Throw *t) {
	OneLine *line = t->line;
	take_size(t, 28, 60);
	t->p->variant = pick(t, 5);
	take_colors(t, SUITS_DARK, 0.22);
	line->thickness = between(t, 0.26, 0.5);
	line->pulses[0].strength = between(t, 0.75, 1);
	line->pulses[0].count = js_round(between(t, 3, 9));
	line->pulses[0].length = between(t, 0.3, 0.7);
	line->glows[0].strength = between(t, 0.6, 1.1);
	/* Light can't shine on paper, if that's the colour it's to have. */
	if (!is_dark(t->p->colors[0])) line->glows[0].strength = 0;
}

/* A second line that keeps it company. */
static void look_paired(Throw *t) {
	OneLine *line = t->line;
	enum Beside style = (enum Beside)PICK(t, BESIDE_INLINE, BESIDE_INLINE, BESIDE_CASING, BESIDE_SHADOW);
	take_size(t, 34, 72);
	t->p->variant = pick(t, 5);
	take_colors(t, SUITS_THREE, 0.22);
	line->thickness = style == BESIDE_CASING ? between(t, 0.3, 0.45) : between(t, 0.55, 0.78);
	line->coloring = (enum Along)PICK(t, ALONG_LENGTH, ALONG_BANDS);
	line->color_runs = PICK(t, 1, 2, 4);
	line->companion_count = 1;
	line->companions[0] = USUAL_COMPANION;
	line->companions[0].style = style;
	line->companions[0].width = style == BESIDE_INLINE ? between(t, 0.14, 0.4) : between(t, 0.4, 0.7);
	line->companions[0].strength = style == BESIDE_CASING ? 0.35 : 1;
}

/* A ball as an engraver cuts one, in a line that thickens where it's dark. */
static void look_engraved(Throw *t) {
	OneLine *line = t->line;
	take_size(t, 13, 18);
	t->p->variant = (int)PICK(t, V_COILED, V_SWITCHBACK);
	t->p->stray = 0;
	take_colors(t, SUITS_TWO, 0.22);
	line->thickness = between(t, 0.2, 0.3);
	line->roundness = 1;
	LineFocus *focus = take_focus(t, SHAPE_BALL, 0, between(t, 0.8, 1));
	focus->size = between(t, 0.72, 0.92);
}

/* A line that thins and thickens like one drawn with a brush. */
static void look_brushed(Throw *t) {
	OneLine *line = t->line;
	take_size(t, 26, 56);
	t->p->variant = (int)PICK(t, V_FOLDED, V_WANDER, V_SWITCHBACK, V_COILED);
	take_colors(t, SUITS_ANY, 0.22);
	line->thickness = between(t, 0.62, 0.86);
	line->swells[0].strength = between(t, 0.55, 0.9);
	line->swells[0].spacing = js_round(between(t, 6, 26));
}

/* Drawn with a broad pen, all but level or upright: thick one way, a hairline the other. */
static void look_penned(Throw *t) {
	OneLine *line = t->line;
	t->p->variant = pick(t, 5);
	take_size(t, 24, 46);
	double upright = PICK(t, 0, 90);
	t->p->angle = upright + js_round(between(t, -12, 12));
	take_colors(t, SUITS_ANY, 0.22);
	line->thickness = between(t, 0.5, 0.62);
	line->roundness = t->p->variant == V_COILED ? 1 : PICK(t, 0.5, 0.5, 0.8);
	line->nib = between(t, 0.65, 0.95);
}

/* The whole of it swaying like cloth. */
static void look_cloth(Throw *t) {
	OneLine *line = t->line;
	take_size(t, 22, 44);
	t->p->variant = (int)PICK(t, V_FOLDED, V_SWITCHBACK, V_SWITCHBACK, V_KEYS, V_COILED);
	t->p->stray = PICK(t, 0, 0, 0.3);
	take_colors(t, SUITS_ANY, 0.22);
	line->thickness = between(t, 0.42, 0.66);
	line->roundness = PICK(t, 0.5, 0.8);
	line->sways[0].strength = between(t, 0.25, 0.6);
	line->sways[0].scale = between(t, 0.3, 0.6);
}

void one_line_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	(void)thrown; /* a look says all there is to it */
	/* Each as often as it comes: what's surest to please, oftener. */
	static void (*const LOOKS[])(Throw *) = {look_run, look_run, look_run, look_run, look_run,
		look_shape, look_shape, look_shape, look_shape, look_lens, look_lens, look_pulses, look_pulses,
		look_paired, look_paired, look_brushed, look_brushed, look_penned, look_penned, look_engraved, look_cloth};
	Throw t = {p, &p->one_line, rng, in_set};
	/* To the edge and its ends left plain, seldom dashed: the bare edge and the dots are for the one Linjal starts with. */
	p->line = L_SOLID;
	p->center_x = p->center_y = 0.5;
	t.line->inset = 0;
	t.line->dots[0].size = 0;
	LOOKS[pick(&t, (int)(sizeof LOOKS / sizeof *LOOKS))](&t);
}

/* --- In links --- */

static enum LinkRead list_from(const Members *m, const List *list, OneLine *line) {
	Reader r;
	Members item;
	if (!member(m, list->name, &r)) return LINK_READ;
	if (!next_is(&r, '[')) return LINK_NOT;
	char id[ID_ROOM], *items = (char *)line + list->items;
	int count = 0;
	bool more, read = next_item(&r, true, &item, id, &more);
	for (; read && more; read = next_item(&r, false, &item, id, &more)) {
		if (count == list->most) return LINK_NOT;
		for (int i = 0; i < count; i++)
			if (strcmp(items + (size_t)i * list->each, id) == 0) return LINK_NOT;
		char *held = items + (size_t)count++ * list->each;
		memcpy(held, list->usual, list->each);
		strcpy(held, id);
		if (list->choice) {
			enum LinkRead known = name_of(&item, list->choice, list->names, list->name_count, (int *)(held + list->choice_at));
			if (known != LINK_READ) return known;
		}
		if (!own_of(&item, &list->numbers, held)) return LINK_NOT;
		if (list->placed_at && !flag_of(&item, "isPlaced", (bool *)(held + list->placed_at))) return LINK_NOT;
	}
	*(int *)((char *)line + list->count) = count;
	return read ? LINK_READ : LINK_NOT;
}

enum LinkRead one_line_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	OneLine *line = &p->one_line;
	if (!member(top, "oneLine", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_LINE, line) || !flag_of(&m, "runsDown", &line->runs_down)) return LINK_NOT;
	int coloring = (int)line->coloring;
	enum LinkRead read = name_of(&m, "coloring", ALONG_NAMES, ALONGS, &coloring);
	line->coloring = (enum Along)coloring;
	for (int i = 0; i < LIST_COUNT && read == LINK_READ; i++) read = list_from(&m, &LISTS[i], line);
	return read;
}

/* In the order that Linjal's schema has them in. */
void one_line_put(Writer *w, const Pattern *p) {
	const OneLine *line = &p->one_line;
	put(w, ",\"oneLine\":{");
	for (int i = 0; i < OWN_LINE.count; i++) {
		const char *name = OWN_LINE.own[i].name;
		if (strcmp(name, "zigzag") == 0) put(w, ",\"runsDown\":%s", line->runs_down ? "true" : "false");
		if (strcmp(name, "colorRuns") == 0) put(w, ",\"coloring\":\"%s\"", ALONG_NAMES[line->coloring]);
		put(w, "%s\"%s\":%.10g", i ? "," : "", name, *own_at((void *)line, &OWN_LINE.own[i]) + 0.0);
	}
	for (int k = 0; k < LIST_COUNT; k++) {
		const List *list = &LISTS[k];
		int count = *(const int *)((const char *)line + list->count);
		put(w, ",\"%s\":[", list->name);
		for (int i = 0; i < count; i++) {
			const char *held = (const char *)line + list->items + (size_t)i * list->each;
			put(w, "%s{\"id\":\"%s\"", i ? "," : "", held);
			if (list->choice) put(w, ",\"%s\":\"%s\"", list->choice, list->names[*(const int *)(held + list->choice_at)]);
			put_own(w, &list->numbers, held, ",");
			if (list->placed_at) put(w, ",\"isPlaced\":%s", *(const bool *)(held + list->placed_at) ? "true" : "false");
			put(w, "}");
		}
		put(w, "]");
	}
	put(w, "}");
}
