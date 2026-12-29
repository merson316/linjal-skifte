#include <math.h>
#include <string.h>

#include "color.h"
#include "kinds.h"
#include "scanlines_parts.h"

/* What Scanlines is given: how each style's screen is, what a random throw makes, and its part of a link. Linjal's
 * patternScanlinesLook.ts. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define SHARE(name, field) PLAIN(name, field, 0, 1)
#define COUNTED(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
/* Thrown between, in hundredths. */
#define THROWN(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}

/* All in the order that Linjal's schema has them in. */
#define HELD Scanlines
static const Own LIGHT[] = {
	PLAIN("cellWidth", cell_width, 0.12, 1.5),
	SHARE("stagger", stagger),
	PLAIN("fringeDrop", fringe_drop, 0, 0.6),
	THROWN("strokeWidth", stroke_width, 0.3, 2, 100, 118, 1),
	THROWN("strokeLength", stroke_length, 0.3, 1.6, 92, 106, 1),
	SHARE("swell", swell),
	SHARE("tipFade", tip_fade),
	THROWN("heat", heat, 0, 1, 20, 50, 1),
	THROWN("halo", halo, 0, 1, 30, 50, 1),
	SHARE("screenGlow", screen_glow),
	THROWN("brightness", brightness, -1, 1, 0, 18, 1),
	THROWN("contrast", contrast, 0, 1, 45, 60, 1),
	PLAIN("pixelWidth", pixel_width, 0, 12),
	SHARE("ditherStrength", dither_strength),
	{"softness", offsetof(HELD, softness), 0, 6, 0.8, 1.6, 0.1, 1, 1, false},
	COUNTED("lightSteps", light_steps, 2, 16),
	THROWN("bulge", bulge, 0, 1, 30, 80, 0.12),
	THROWN("edgeFade", edge_fade, 0, 1, 0, 40, 0.4),
	SHARE("noiseStrength", noise_strength),
	SHARE("flickerStrength", flicker_strength),
}, SHIFTS[] = {
	PLAIN("rollShift", roll_shift, -100, 100),
	PLAIN("faultShift", fault_shift, -100, 100),
	PLAIN("flickerShift", flicker_shift, -100, 100),
};
#undef HELD
#define HELD ScreenPicture
static const Own PICTURE[] = {
	SHARE("x", x),
	SHARE("y", y),
	PLAIN("size", size, 0.02, 4),
	PLAIN("stretch", stretch, 0.1, 10),
	PLAIN("angle", angle, -360, 360),
	COUNTED("count", count, 1, 40),
	SHARE("thickness", thickness),
	PLAIN("strength", strength, -1, 1.5),
	PLAIN("fade", fade, -1, 1),
	COUNTED("hour", hour, 0, 23),
	COUNTED("minute", minute, 0, 59),
	COUNTED("pace", pace, -8, 8),
};
#undef HELD
#define HELD ScreenStroke
static const Own STROKE[] = {SHARE("x", x), PLAIN("width", width, 0.05, 2), PLAIN("drop", drop, -1, 1), PLAIN("strength", strength, 0, 1.5)};
#undef HELD
#define HELD ScreenBand
static const Own BAND[] = {SHARE("y", y), PLAIN("height", height, 0.02, 1), PLAIN("strength", strength, -1, 1), COUNTED("pace", pace, -8, 8)};
#undef HELD
#define HELD ScreenFault
static const Own FAULT[] = {SHARE("y", y), PLAIN("height", height, 0.005, 1), PLAIN("slide", slide, -1, 1), SHARE("tear", tear),
	COUNTED("lostStroke", lost_stroke, 0, 8), COUNTED("pace", pace, -8, 8)};
#undef HELD
#define HELD ScreenGhost
static const Own GHOST[] = {PLAIN("x", x, -1, 1), PLAIN("y", y, -1, 1), SHARE("lag", lag), SHARE("strength", strength)};
#undef HELD

#define GROUP(list) {"scanlines.", list, sizeof list / sizeof *list}
static const OwnGroup OWN_LIGHT = GROUP(LIGHT), OWN_SHIFTS = GROUP(SHIFTS), OWN_PICTURE = GROUP(PICTURE), OWN_STROKE = GROUP(STROKE);
static const char *const SHOWN_NAMES[SHOWN_COUNT] = {"sun", "moon", "ball", "ring", "globe", "cross", "polygon", "star", "heart",
	"letter", "spiral", "tunnel", "boxes", "floor", "hills", "trace", "waves", "ramp", "bars", "slashes", "stars", "clock", "grid"};
static const char *const LAYOUT_NAMES[2] = {"beside", "over"};

static const ScreenPicture USUAL_PICTURE = {.id = "p1", .letter = 'A', .kind = SHOWN_SUN, .x = 0.5, .y = 0.5, .size = 0.6, .stretch = 1,
	.count = 6, .thickness = 0.5, .strength = 1, .hour = 12, .pace = 1};
static const ScreenStroke USUAL_STROKE = {.id = "s1", .x = 0.5, .width = 0.5, .strength = 1};
static const ScreenBand USUAL_BAND = {.id = "b1", .y = 0.5, .height = 0.3, .strength = 0.5, .pace = 1};
static const ScreenFault USUAL_FAULT = {.id = "f1", .y = 0.5, .height = 0.12, .slide = 0.08, .tear = 0.5, .pace = 1};
static const ScreenGhost USUAL_GHOST = {.id = "g1", .x = 0.03, .lag = 0.03, .strength = 0.35};

#define LISTED(name, items, count, type, most, usual, numbers) \
	name, offsetof(Scanlines, items), offsetof(Scanlines, count), sizeof(type), most, &usual, GROUP(numbers)
static const OwnList LISTS[] = {
	{LISTED("pictures", pictures, picture_count, ScreenPicture, MOST_SHOWN, USUAL_PICTURE, PICTURE),
		"picture", offsetof(ScreenPicture, kind), SHOWN_NAMES, SHOWN_COUNT, 0, NULL},
	{LISTED("strokes", strokes, stroke_count, ScreenStroke, MOST_OF_SCREEN, USUAL_STROKE, STROKE), NULL, 0, NULL, 0, 0, NULL},
	{LISTED("bands", bands, band_count, ScreenBand, MOST_OF_SCREEN, USUAL_BAND, BAND), NULL, 0, NULL, 0, offsetof(ScreenBand, is_placed), NULL},
	{LISTED("faults", faults, fault_count, ScreenFault, MOST_OF_SCREEN, USUAL_FAULT, FAULT), NULL, 0, NULL, 0, offsetof(ScreenFault, is_placed), NULL},
	{LISTED("ghosts", ghosts, ghost_count, ScreenGhost, MOST_OF_SCREEN, USUAL_GHOST, GHOST), NULL, 0, NULL, 0, offsetof(ScreenGhost, is_placed), NULL},
};
enum { LIST_COUNT = sizeof LISTS / sizeof *LISTS, SPOILING = 2 }; /* the first of the lists that say all in numbers */

ScreenPicture scanlines_picture(void) { return USUAL_PICTURE; }

Scanlines scanlines_default(void) {
	return (Scanlines){.deals_pictures = true, .cell_width = 0.3, .fringe_drop = 0.2, .stroke_width = 1, .stroke_length = 1, .swell = 0.55,
		.tip_fade = 0.7, .heat = 0.5, .halo = 0.3, .screen_glow = 0.08, .contrast = 0.5, .softness = 1.2, .light_steps = 8, .edge_fade = 0.15};
}

/* What a style's screen is like, where that's not as it is by itself. */
static void take_screen(Scanlines *s, int style) {
	switch (style) {
	case SCANLINES_DOTS:
	case SCANLINES_WIREFRAME:
		s->is_over = true;
		s->cell_width = 0.333, s->fringe_drop = 0.3, s->screen_glow = 0, s->softness = 1.2, s->edge_fade = 0;
		if (style == SCANLINES_DOTS) s->pixel_width = 3, s->dither_strength = 1, s->softness = 1;
		break;
	case SCANLINES_SLOT:
		s->stagger = 1, s->stroke_width = 1.1, s->cell_width = 0.4, s->fringe_drop = 0.08, s->screen_glow = 0.03, s->softness = 1;
		break;
	case SCANLINES_ROLLING:
		s->screen_glow = 0.05;
		s->band_count = 1;
		s->bands[0] = (ScreenBand){.id = "b1", .y = 0.62, .height = 0.42, .strength = 0.6, .pace = 1};
		s->ghost_count = 2;
		s->ghosts[0] = (ScreenGhost){.id = "g1", .x = 0.035, .lag = 0.02, .strength = 0.4};
		s->ghosts[1] = (ScreenGhost){.id = "g2", .x = 0.07, .lag = 0.04, .strength = 0.18};
		break;
	case SCANLINES_TORN:
		s->screen_glow = 0.03, s->noise_strength = 0.12;
		s->fault_count = 2;
		s->faults[0] = (ScreenFault){.id = "f1", .y = 0.3, .height = 0.16, .slide = 0.1, .tear = 0.35, .pace = 1};
		s->faults[1] = (ScreenFault){.id = "f2", .y = 0.64, .height = 0.08, .slide = -0.16, .tear = 0.9, .lost_stroke = 2, .pace = 2};
	}
}

/* --- Thrown at random --- */

/* The dark of the glass, then a colour for each stroke of a cell. */
static const uint32_t TUBES[][4] = {
	{0x040406, 0xff2a1c, 0x34f56e, 0x2430ff}, /* Color tube */
	{0x050508, 0xdfe7ff, 0x1a20e0, 0xff4130}, /* White tube */
	{0x0a0502, 0xffb02e, 0xc2400c},           /* Amber tube */
	{0x020a06, 0x63ffa0, 0x0a8a58},           /* Green tube */
	{0x0b0412, 0xff4d6a, 0xffb03a, 0x5a35ff}, /* Late show */
	{0x03080f, 0x7fe9ff, 0x2a62ff, 0xc45bff}, /* Cold signal */
	{0xf0eadd, 0xd6402b, 0x2f9d78, 0x2a3fb0}, /* Printed */
};
enum { TUBE_COUNT = sizeof TUBES / sizeof *TUBES };

static double luma(Rgba c) { return c.r * 0.3 + c.g * 0.59 + c.b * 0.11; }

void scanlines_take_colors(Pattern *p) {
	Rgba *c = p->colors;
	const double ground = luma(c[0]);
	int most = 1, least = 1;
	for (int i = 2; i < p->color_count; i++) {
		if (fabs(luma(c[i]) - ground) > fabs(luma(c[most]) - ground)) most = i;
		if (fabs(luma(c[i]) - ground) <= fabs(luma(c[least]) - ground)) least = i;
	}
	/* Each goes to its place, and those before it move up. */
	for (int place = 1; place < p->color_count && place < 3; place++) {
		int from = place == 1 ? most : least < most ? least + 1 : least;
		Rgba color = c[from];
		for (; from > place; from--) c[from] = c[from - 1];
		c[place] = color;
	}
}

static double thrown_between(Rng *rng, double low, double high) { return js_round((low + rng_next(rng) * (high - low)) * 1000) / 1000; }

/* The screen, its colours and what spoils it are all picked to go together. */
void scanlines_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	/* The styles as often as each is thrown. */
	static const uint8_t STYLES[] = {SCANLINES_CLOSEUP, SCANLINES_CLOSEUP, SCANLINES_CLOSEUP, SCANLINES_CLOSEUP, SCANLINES_DOTS,
		SCANLINES_DOTS, SCANLINES_DOTS, SCANLINES_WIREFRAME, SCANLINES_WIREFRAME, SCANLINES_WIREFRAME, SCANLINES_SLOT, SCANLINES_SLOT,
		SCANLINES_ROLLING, SCANLINES_ROLLING, SCANLINES_TORN};
	/* And the sizes, of which a cell of a small one is a whole number of units wide. */
	static const uint8_t SIZES[][7] = {{70, 80, 90, 100, 100, 120, 140}, {12, 12, 12, 15, 15, 18}, {12, 12, 12, 15}, {30, 40, 40, 50, 60},
		{24, 30, 30, 40}, {20, 24, 24, 30}};
	static const uint8_t SIZE_COUNTS[] = {7, 6, 4, 5, 4, 4};
	Scanlines *s = &p->scanlines;
	throw_group(thrown, &OWN_LIGHT, s);
	Rng dealt = rng_make(floor(rng_next(rng) * 1e9));
	p->variant = STYLES[pick_by(rng_next(&dealt), sizeof STYLES)];
	take_screen(s, p->variant);
	int tube = s->is_over; /* the white one is for strokes that hang under one: red with green under it is brown */
	if (rng_next(&dealt) >= 0.42) tube = s->is_over + pick_by(rng_next(&dealt), TUBE_COUNT - s->is_over);
	if (in_set) {
		scanlines_take_colors(p);
	} else {
		p->set = SET_ITS_OWN;
		memset(p->colors, 0, sizeof p->colors);
		for (p->color_count = 0; p->color_count < 4 && TUBES[tube][p->color_count]; p->color_count++) {
			uint32_t hex = TUBES[tube][p->color_count];
			p->colors[p->color_count] = (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
		}
	}
	p->size = SIZES[p->variant][pick_by(rng_next(&dealt), SIZE_COUNTS[p->variant])];
	for (int i = 0; i < s->band_count; i++) {
		s->bands[i].y = thrown_between(&dealt, 0.3, 1);
		s->bands[i].height = thrown_between(&dealt, 0.25, 0.6);
		s->bands[i].strength = thrown_between(&dealt, 0.35, 0.75);
	}
	for (int i = 0; i < s->fault_count; i++) {
		ScreenFault *fault = &s->faults[i];
		fault->y = held(fault->y + thrown_between(&dealt, -0.16, 0.16), 0, 1);
		fault->height = thrown_between(&dealt, 0.05, 0.22);
		fault->slide = thrown_between(&dealt, 0.05, 0.2);
		if (rng_next(&dealt) >= 0.5) fault->slide = -fault->slide;
		fault->tear = thrown_between(&dealt, 0.2, 1);
	}
}

/* --- In a link --- */

/* A colour of its own, or none if it's null. */
static bool color_from(const Members *m, bool *has, Rgba *color) {
	Reader r;
	char text[16];
	if (!member(m, "color", &r) || read_word(&r, "null")) return true;
	return *has = read_string(&r, text, sizeof text) && color_of(text, color);
}

/* What a picture has besides its numbers. */
static bool picture_from(const Members *m, ScreenPicture *picture) {
	Reader r;
	char letter[3];
	if (!color_from(m, &picture->has_color, &picture->color) || !flag_of(m, "addsLight", &picture->adds_light)) return false;
	if (member(m, "letter", &r)) {
		if (!read_string(&r, letter, sizeof letter) || strlen(letter) != 1) return false;
		picture->letter = letter[0];
		if (!((letter[0] >= 'A' && letter[0] <= 'Z') || (letter[0] >= '0' && letter[0] <= '9'))) return false;
	}
	if (!member(m, "inks", &r)) return true;
	if (!next_is(&r, '[')) return false;
	for (bool first = true; !next_is(&r, ']'); first = false) {
		double ink;
		if ((!first && !next_is(&r, ',')) || !read_number(&r, &ink)) return false;
		if (picture->ink_count == MOST_OF_SCREEN || ink < 1 || ink > 8 || ink != floor(ink)) return false;
		picture->inks[picture->ink_count++] = (uint8_t)ink;
	}
	return true;
}

enum LinkRead scanlines_from(const Members *top, Pattern *p) {
	Scanlines *s = &p->scanlines;
	Reader r;
	Members m, item;
	/* One that doesn't say what its screen is like has the one its style brings along. */
	take_screen(s, p->variant);
	if (!member(top, "scanlines", &r) || read_word(&r, "null") || next_is(&r, '[')) return LINK_READ; /* a list says nothing to Linjal */
	if (!read_object(&r, &m) || !own_of(&m, &OWN_LIGHT, s) || !own_of(&m, &OWN_SHIFTS, s) ||
		!flag_of(&m, "dealsPictures", &s->deals_pictures)) return LINK_NOT;
	int layout = s->is_over;
	enum LinkRead read = name_of(&m, "strokeLayout", LAYOUT_NAMES, 2, &layout);
	s->is_over = layout;
	if (read == LINK_READ) read = lists_from(&m, LISTS, LIST_COUNT, s);
	for (int list = 0; list < SPOILING && read == LINK_READ; list++) {
		if (!member(&m, LISTS[list].name, &r)) continue;
		char id[ID_ROOM];
		bool more = next_is(&r, '[');
		for (int i = 0; next_item(&r, i == 0, &item, id, &more) && more; i++)
			if (!(list ? color_from(&item, &s->strokes[i].has_color, &s->strokes[i].color) : picture_from(&item, &s->pictures[i]))) return LINK_NOT;
	}
	return read;
}

static void put_own_color(Writer *w, bool has, Rgba c) {
	if (has) put(w, ",\"color\":\"#%02x%02x%02x\"", c.r, c.g, c.b);
}

void scanlines_put(Writer *w, const Pattern *p) {
	const Scanlines *s = &p->scanlines;
	put(w, ",\"scanlines\":{\"dealsPictures\":%s,\"pictures\":[", s->deals_pictures ? "true" : "false");
	for (int i = 0; i < s->picture_count; i++) {
		const ScreenPicture *picture = &s->pictures[i];
		put(w, "%s{\"id\":\"%s\",\"picture\":\"%s\",\"letter\":\"%c\",\"addsLight\":%s", i ? "," : "", picture->id,
			SHOWN_NAMES[picture->kind], picture->letter, picture->adds_light ? "true" : "false");
		put_own_color(w, picture->has_color, picture->color);
		put_own(w, &OWN_PICTURE, picture, ",");
		for (int k = 0; k < picture->ink_count; k++) put(w, "%s%d", k ? "," : ",\"inks\":[", picture->inks[k]);
		put(w, picture->ink_count ? "]}" : "}");
	}
	put(w, "],\"strokeLayout\":\"%s\",\"strokes\":[", LAYOUT_NAMES[s->is_over]);
	for (int i = 0; i < s->stroke_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", s->strokes[i].id);
		put_own_color(w, s->strokes[i].has_color, s->strokes[i].color);
		put_own(w, &OWN_STROKE, &s->strokes[i], ",");
		put(w, "}");
	}
	put_own(w, &OWN_LIGHT, s, "],");
	put_lists(w, &LISTS[SPOILING], LIST_COUNT - SPOILING, s, ",");
	put_own(w, &OWN_SHIFTS, s, ",");
	put(w, "}");
}
