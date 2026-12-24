#include <math.h>
#include <stddef.h>
#include <string.h>

#include "kinds.h"
#include "pixel_parts.h"

/* What a Pixel land is thrown with, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define SHARE(name, field) PLAIN(name, field, 0, 1)
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}

/* In the order that Linjal's schema has them in, apart where a list, a colour or a choice comes between. */
#define HELD PixelLand
static const Own LAND[] = {PLAIN("hour", hour, 0, 24), PLAIN("dayShift", day_shift, -100, 100), PLAIN("horizon", horizon, 0.1, 0.95),
	SHARE("mist", mist), SHARE("snowCover", snow_cover)};
static const Own GROWS[] = {SHARE("starAmount", star_amount), SHARE("growth", growth), SHARE("waterStir", water_stir),
	SHARE("clearness", clearness)};
#undef HELD
#define HELD PixelDeck
static const Own DECK[] = {SHARE("cover", cover), SHARE("layering", layering)};
#undef HELD
#define HELD PixelFall
static const Own FALL[] = {SHARE("amount", amount)};
#undef HELD
#define HELD PixelFlower
static const Own FLOWER[] = {SHARE("amount", amount)};
#undef HELD
#define HELD PixelThing
static const Own PLACE[] = {SHARE("x", x), SHARE("y", y), PLAIN("size", size, 0.01, 1.5)};
static const Own HEADS[] = {WHOLE("count", count, 1, 24), WHOLE("people", people, 0, 4)};
static const Own MOSS[] = {SHARE("moss", moss)};
static const Own LANDS[] = {SHARE("growth", growth), SHARE("snowCover", snow_cover), SHARE("roughness", roughness)};
#undef HELD

#define GROUP(list) {"pixelLand.", list, sizeof list / sizeof *list}
static const OwnGroup OWN_LAND = GROUP(LAND), OWN_GROWS = GROUP(GROWS), OWN_DECK = GROUP(DECK), OWN_FALL = GROUP(FALL),
	OWN_FLOWER = GROUP(FLOWER), OWN_PLACE = GROUP(PLACE), OWN_HEADS = GROUP(HEADS), OWN_MOSS = GROUP(MOSS);

static const char *const SORT_NAMES[THING_SORTS] = {"sun", "moon", "cloud", "birds", "peak", "island", "tree", "house", "boat", "range",
	"hills", "shore", "rock", "bank", "reeds", "trunk", "branch", "undergrowth"};
static const char *const LOOK_NAMES[LOOKS_COUNT] = {"auto", "full", "crescent", "striped", "puffy", "flat", "rocky", "round", "mesa",
	"pine", "leafy", "palm", "cactus", "bare", "cabin", "lighthouse", "sail", "rowing", "canoe", "low", "fir", "tall", "wooded",
	"sharp", "spruce", "young", "broad", "headland", "massif", "slope", "stony", "even", "crest", "summit"};
static const char *const FALL_NAMES[] = {"none", "rain", "snow"};
static const char *const GRID_NAMES[] = {"none", "checks", "fine", "smooth", "lines"};
static const char *const MOOD_NAMES[] = {"lively", "calm"};
static const char *const COLOR_NAMES[PIXEL_PAINTS] = {"rockColor", "treeColor", "waterColor", "groundColor"};

PixelThing pixel_thing(const char *id, enum PixelSort sort) {
	PixelThing thing = {.sort = (uint8_t)sort, .x = 0.5, .y = 0.5, .size = 0.12, .count = 1, .people = 2, .moss = 0.5, .growth = -1,
		.snow_cover = -1, .roughness = -1, .flower_count = 1, .flowers = {{.id = "f1", .amount = 0.4}}};
	strcpy(thing.id, id);
	return thing;
}

PixelLand pixel_land_default(void) {
	return (PixelLand){.hour = 19, .horizon = 0.62, .mist = 0.3, .snow_cover = 0.35, .star_amount = 0.5, .growth = 0.5, .water_stir = 0.4,
		.clearness = 0.5, .grid = GRID_FINE, .deals_things = true, .fall_count = 1, .deck_count = 1,
		.falls = {{.id = "f1", .amount = 0.4}}, .decks = {{.id = "d1"}}};
}

/* --- Thrown at random --- */

/* The sky's five and then the land's own, or a few that are both's; the hours it looks best at, in tenths; how much snow and mist
 * go with it, in hundredths, if that's its own; and what the land is made of, where that isn't all one row of colours. */
static const struct {
	uint32_t colors[9], land[PIXEL_PAINTS];
	uint8_t count, hours[3], hour_count, snow, mist;
} PIXEL_SETS[] = {
	/* Last Light */
	{{0x23164f, 0x5c2a80, 0xcf4a6c, 0xf8976a, 0xfff0c4, 0x150c2c, 0x33195a, 0x5a2c74, 0x8e4179}, {0}, 9, {185, 190, 195}, 3, 0, 0},
	/* Moon Water */
	{{0x0a1030, 0x1a2a5e, 0x2f5490, 0x7fb0d8, 0xf4f8ff, 0x050817, 0x101c3d, 0x1f3460, 0x3b5c8c}, {0}, 9, {0, 10, 200}, 3, 0, 0},
	/* Clear Day */
	{{0x2f6fc0, 0x4f9ade, 0x8cc8ee, 0xcfeaf2, 0xfffdf0, 0x17344a, 0x2a5c5a, 0x4d8f5e, 0x9cc46a}, {0}, 9, {100, 120, 140}, 3, 0, 0},
	/* First Light */
	{{0x3a3f78, 0x8a6aa8, 0xe79aa8, 0xfbcfa8, 0xfff6e0, 0x23264e, 0x454a7e, 0x7470a4, 0xb093b4}, {0}, 9, {60, 65, 70}, 3, 0, 0},
	/* Canyon */
	{{0x3b1f4a, 0x8c3b5e, 0xe0705a, 0xf9b26b, 0xfff0cf, 0x2a1230, 0x5e2338, 0xa8432f, 0xd9773f}, {0}, 9, {70, 175, 185}, 3, 0, 0},
	/* Winter */
	{{0x3c5a8c, 0x7fa6cf, 0xb9d3e8, 0xe6f0f7, 0xffffff, 0x1d2f4f, 0x35537d, 0x6583aa, 0x9db6d1}, {0}, 9, {75, 100, 165}, 3, 85, 0},
	/* Bubblegum */
	{{0x6a4bd8, 0xb46cf0, 0xff8fd0, 0xffc7d9, 0xfffbe6, 0x3a1f7a, 0x5a33b0, 0x8a55dc, 0xc08af5}, {0}, 9, {70, 170, 180}, 3, 0, 0},
	/* Coral Bay */
	{{0x08304a, 0x0f6d86, 0x3fb8b0, 0xf6e7a1, 0xfffbe0, 0x06202f, 0x0c4350, 0x137060, 0x46a36b}, {0}, 9, {65, 175, 190}, 3, 0, 0},
	/* Harvest */
	{{0x4a4e8f, 0x9b7fb0, 0xf0a58f, 0xfbd59a, 0xfff5dc, 0x3a1d2c, 0x7a2f2e, 0xc25a2b, 0xeca03c}, {0}, 9, {70, 165, 180}, 3, 0, 0},
	/* Mountain Lake */
	{{0x67748f, 0x94a0b6, 0xbdc6d6, 0xdfe4ec, 0xfbfcfe, 0x1c2a24, 0x3a5032, 0x6a8040, 0xb5a988},
		{0x868d9f, 0x5f7536, 0x1f8871, 0xb9a88c}, 9, {110, 130, 150}, 3, 0, 0},
	/* Alpine Summer */
	{{0x2b69b8, 0x4c96da, 0x8ac6ec, 0xcde8f0, 0xfffdf0, 0x1c3a2e, 0x35603a, 0x5b8f48, 0xa9b878},
		{0x9a8f8c, 0x4f7f3a, 0x2a86a8, 0xcdb487}, 9, {100, 120, 140}, 3, 0, 0},
	/* Alpenglow */
	{{0x3b3f74, 0x7a6aa6, 0xd98aa0, 0xf6b99a, 0xfff0d6, 0x1c2036, 0x35385c, 0x5c5a80, 0x9a86a0},
		{0xc98f8a, 0x48685c, 0x6c7db0, 0xc2a49a}, 9, {175, 180}, 2, 0, 0},
	/* Larch Gold */
	{{0x2a5fa6, 0x5a97d0, 0x9fcbe8, 0xdcebee, 0xfffaf0, 0x33261c, 0x6e4a22, 0xb07a2a, 0xe0b04a},
		{0x8f909e, 0xc4882c, 0x20708f, 0xc3a880}, 9, {110, 140, 155}, 3, 0, 0},
	/* Morning Mist */
	{{0x7d90a3, 0xa3b4c1, 0xc6d2d8, 0xe3e9e8, 0xfbfbf4, 0x26353a, 0x456059, 0x6f8d7c, 0xa9b9a4},
		{0x8c9ba8, 0x4c6b5c, 0x6f98a0, 0xb3aa98}, 9, {85, 100}, 2, 0, 80},
	/* Blue Hour */
	{{0x101b3f, 0x22396e, 0x46689f, 0x8aa8cf, 0xf0f5ff, 0x0a1226, 0x182a49, 0x2c466e, 0x50709a},
		{0xb3bfe6, 0x6ba2a6, 0x6a9ad8, 0xc3cbe6}, 9, {208, 220, 0}, 3, 0, 0},
	/* Storm Light */
	{{0x2e3644, 0x4c5868, 0x7b8894, 0xc2c9c4, 0xf6efd6, 0x1b2420, 0x36452f, 0x5c6c3e, 0xa39a72},
		{0x66717e, 0x5a7038, 0x437078, 0xa69c7c}, 9, {130, 150}, 2, 0, 0},
	/* Rose Dawn */
	{{0x5f6a9c, 0xa68cb4, 0xeeb0b0, 0xfbd6c0, 0xfffaf0, 0x2a2c48, 0x4c4f74, 0x7d7698, 0xb9a2b4},
		{0xa497b6, 0x587868, 0x96a4cc, 0xcdb8b0}, 9, {65, 70}, 2, 0, 0},
	/* Midsummer */
	{{0x456a90, 0x86a4ae, 0xe2c48e, 0xfbe5ac, 0xfffbe6, 0x1d2a26, 0x3c4f2c, 0x71813a, 0xc0b06a},
		{0x9a8f94, 0x688a38, 0x3f8690, 0xcdb080}, 9, {170, 175}, 2, 0, 0},
	/* Snowmelt */
	{{0x3c5a8c, 0x7fa6cf, 0xb9d3e8, 0xe6f0f7, 0xffffff, 0x1d2f4f, 0x35537d, 0x6583aa, 0x9db6d1},
		{0x7c8aa2, 0x46685f, 0x36708f, 0xc9d3dc}, 9, {100, 120, 150}, 3, 80, 0},
	/* Pea Green */
	{{0x12301f, 0x2f6b3a, 0x8bb84a, 0xe2f0a0}, {0}, 4, {70, 185}, 2, 0, 0},
};

static Rgba rgb_of(uint32_t hex) { return (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255}; }

static double share(Rng *rng, double low, double high) { return js_round((low + rng_next(rng) * (high - low)) * 100) / 100; }

/* One of a list, some of them there more than once to come oftener. */
static int pick_of(Rng *rng, const uint8_t *list, int count) { return list[pick_by(rng_next(rng), count)]; }
#define PICK(rng, ...) pick_of(rng, (const uint8_t[]){__VA_ARGS__}, (int)sizeof((const uint8_t[]){__VA_ARGS__}))

/* Mountains far off over a wide water, as often as not under cloud, and mirrored in it when it's still. */
static void throw_alpine(Pattern *p, Rng *rng, double snow, double mist) {
	PixelLand *l = &p->pixel_land;
	p->size = PICK(rng, 3, 4, 4, 4, 5);
	p->count = PICK(rng, 2, 2, 3);
	l->horizon = p->variant == PIXEL_SHORE ? share(rng, 0.46, 0.56) : share(rng, 0.42, 0.52);
	l->mist = mist > 0 ? mist : share(rng, 0.3, 0.6);
	l->snow_cover = snow > 0 ? snow : share(rng, 0.15, 0.5);
	l->falls[0].sort = FALL_NONE;
	l->falls[0].amount = 0.25;
	double cover = rng_next(rng);
	l->decks[0].cover = pixel_moon_up(l->hour) ? 0 : (const uint8_t[]){0, 40, 55, 100, 100}[pick_by(cover, 5)] / 100.0;
	l->decks[0].layering = rng_next(rng) < 0.6 ? share(rng, 0.4, 0.9) : 0;
	l->clearness = share(rng, 0.25, 0.65);
	l->growth = share(rng, 0.65, 0.95);
	l->water_stir = PICK(rng, 5, 8, 10, 12, 40) / 100.0;
	l->grid = GRID_FINE;
}

/* A land, colours made for it, and an hour that suits those. */
void pixel_land_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	(void)thrown;
	PixelLand *l = &p->pixel_land;
	/* With only a few colours there's nothing to tell far from near by. */
	bool own = rng_next(rng) < 0.85 || p->color_count < 5;
	int set = pick_by(rng_next(rng), (int)(sizeof PIXEL_SETS / sizeof *PIXEL_SETS));
	if (in_set) own = false;
	double hour = rng_next(rng);
	l->hour = own ? PIXEL_SETS[set].hours[pick_by(hour, PIXEL_SETS[set].hour_count)] / 10.0 :
		(const uint8_t[]){0, 65, 120, 185, 190, 190}[pick_by(hour, 6)] / 10.0;
	double snow = own ? PIXEL_SETS[set].snow / 100.0 : 0;
	bool wet = rng_next(rng) < 0.06, colored = own && PIXEL_SETS[set].land[0], snowy = rng_next(rng) < (snow > 0 ? 0.4 : 0.06);
	if (own) {
		p->set = SET_ITS_OWN;
		memset(p->colors, 0, sizeof p->colors);
		p->color_count = PIXEL_SETS[set].count;
		for (int i = 0; i < p->color_count; i++) p->colors[i] = rgb_of(PIXEL_SETS[set].colors[i]);
	}
	for (int i = 0; colored && i < PIXEL_PAINTS; i++) l->own[i] = rgb_of(PIXEL_SETS[set].land[i]);
	/* Snow lies in the mountains, not on a beach or in a desert. */
	p->variant = colored ? PICK(rng, PIXEL_ALPINE, PIXEL_ALPINE, PIXEL_ALPINE, PIXEL_SHORE, PIXEL_SHORE) :
		snow > 0 || snowy ? PICK(rng, PIXEL_LAKE, PIXEL_LAKE, PIXEL_FOREST, PIXEL_CITY) :
		PICK(rng, PIXEL_LAKE, PIXEL_LAKE, PIXEL_LAKE, PIXEL_ISLANDS, PIXEL_ISLANDS, PIXEL_DESERT, PIXEL_FOREST, PIXEL_FOREST, PIXEL_CITY);
	/* In large pixels what falls hides what it falls on. */
	p->size = snowy || wet ? PICK(rng, 3, 4, 4, 5) : PICK(rng, 3, 4, 4, 5, 5, 6, 8, 10);
	p->count = PICK(rng, 2, 3, 3, 4);
	p->height = share(rng, 0.3, 0.75);
	p->stray = share(rng, 0.3, 0.75);
	l->horizon = share(rng, 0.55, 0.68);
	l->mist = share(rng, 0.15, 0.55);
	l->snow_cover = snow > 0 ? snow : snowy ? 0.85 : share(rng, 0.15, 0.4);
	l->falls[0].sort = snowy ? FALL_SNOW : wet ? FALL_RAIN : FALL_NONE;
	l->falls[0].amount = share(rng, 0.15, 0.35);
	l->star_amount = share(rng, 0.35, 0.75);
	l->growth = share(rng, 0.35, 0.8);
	l->water_stir = share(rng, 0.2, 0.6);
	l->grid = PICK(rng, GRID_FINE, GRID_FINE, GRID_FINE, GRID_FINE, GRID_SMOOTH, GRID_CHECKS, GRID_LINES);
	if (p->variant == PIXEL_ALPINE || p->variant == PIXEL_SHORE) throw_alpine(p, rng, snow, own ? PIXEL_SETS[set].mist / 100.0 : 0);
}

/* --- In a link --- */

/* A colour, or none. */
static bool color_or_none(const Members *m, const char *name, Rgba *color) {
	Reader from;
	char text[16];
	if (!member(m, name, &from)) return true;
	*color = (Rgba){0};
	return read_word(&from, "null") || (read_string(&from, text, sizeof text) && color_of(text, color));
}

/* The next of a list as it's when nothing is said, and then as it's said to be. */
typedef enum LinkRead ReadItem(const Members *m, void *item, const char *id);

static enum LinkRead list_from(const Members *m, const char *name, void *items, size_t size, int most, int *count, ReadItem *read_item) {
	Reader from;
	Members item;
	char id[ID_ROOM];
	if (!member(m, name, &from)) return LINK_READ;
	if (!next_is(&from, '[')) return LINK_NOT;
	bool more, read = next_item(&from, true, &item, id, &more);
	for (*count = 0; read && more; read = next_item(&from, false, &item, id, &more)) {
		if (*count == most) return LINK_NOT;
		for (int i = 0; i < *count; i++)
			if (strcmp((const char *)items + (size_t)i * size, id) == 0) return LINK_NOT;
		enum LinkRead known = read_item(&item, (char *)items + (size_t)(*count)++ * size, id);
		if (known != LINK_READ) return known;
	}
	return read ? LINK_READ : LINK_NOT;
}

static enum LinkRead fall_from(const Members *m, void *item, const char *id) {
	PixelFall *fall = item;
	*fall = (PixelFall){.amount = 0.4};
	strcpy(fall->id, id);
	enum LinkRead read = name_of(m, "sort", FALL_NAMES, 3, &fall->sort);
	return read != LINK_READ || own_of(m, &OWN_FALL, fall) ? read : LINK_NOT;
}

static enum LinkRead deck_from(const Members *m, void *item, const char *id) {
	PixelDeck *deck = item;
	*deck = (PixelDeck){0};
	strcpy(deck->id, id);
	return own_of(m, &OWN_DECK, deck) ? LINK_READ : LINK_NOT;
}

static enum LinkRead flower_from(const Members *m, void *item, const char *id) {
	PixelFlower *flower = item;
	*flower = (PixelFlower){.amount = 0.4};
	strcpy(flower->id, id);
	return own_of(m, &OWN_FLOWER, flower) && color_or_none(m, "color", &flower->color) ? LINK_READ : LINK_NOT;
}

static enum LinkRead thing_from(const Members *m, void *item, const char *id) {
	PixelThing *thing = item;
	*thing = pixel_thing(id, THING_TREE);
	int sort = thing->sort, look = 0, mood = 0, flowers = 1;
	const enum LinkRead names[] = {name_of(m, "sort", SORT_NAMES, THING_SORTS, &sort), name_of(m, "look", LOOK_NAMES, LOOKS_COUNT, &look),
		name_of(m, "crewMood", MOOD_NAMES, 2, &mood)};
	for (int i = 0; i < 3; i++)
		if (names[i] != LINK_READ) return names[i];
	thing->sort = (uint8_t)sort;
	thing->look = (uint8_t)look;
	thing->is_calm = mood;
	if (!own_of(m, &OWN_PLACE, thing) || !own_of(m, &OWN_HEADS, thing) || !own_of(m, &OWN_MOSS, thing) ||
		!flag_of(m, "isFlipped", &thing->is_flipped) || !color_or_none(m, "color", &thing->color))
		return LINK_NOT;
	for (int i = 0; i < PIXEL_PAINTS; i++)
		if (i != PAINT_WATER && !color_or_none(m, COLOR_NAMES[i], &thing->own[i])) return LINK_NOT;
	for (int i = 0; i < 3; i++) {
		Reader from;
		if (member(m, LANDS[i].name, &from) && read_word(&from, "null")) continue;
		if (!number_of(m, LANDS[i].name, 0, 1, own_at(thing, &LANDS[i]))) return LINK_NOT;
	}
	enum LinkRead read = list_from(m, "flowers", thing->flowers, sizeof *thing->flowers, MOST_LOTS, &flowers, flower_from);
	thing->flower_count = (uint8_t)flowers;
	return read;
}

enum LinkRead pixel_land_from(const Members *top, Pattern *p) {
	PixelLand *l = &p->pixel_land;
	Reader from;
	Members m;
	if (!member(top, "pixelLand", &from)) return LINK_READ;
	if (!read_object(&from, &m) || !own_of(&m, &OWN_LAND, l) || !own_of(&m, &OWN_GROWS, l) ||
		!flag_of(&m, "dealsThings", &l->deals_things) || !color_or_none(&m, "hazeColor", &l->haze))
		return LINK_NOT;
	for (int i = 0; i < PIXEL_PAINTS; i++)
		if (!color_or_none(&m, COLOR_NAMES[i], &l->own[i])) return LINK_NOT;
	enum LinkRead read = name_of(&m, "ditherGrid", GRID_NAMES, 5, &l->grid);
	if (read == LINK_READ) read = list_from(&m, "falls", l->falls, sizeof *l->falls, MOST_PIXEL_DECKS, &l->fall_count, fall_from);
	if (read == LINK_READ) read = list_from(&m, "cloudDecks", l->decks, sizeof *l->decks, MOST_PIXEL_DECKS, &l->deck_count, deck_from);
	if (read == LINK_READ) read = list_from(&m, "things", l->things, sizeof *l->things, MOST_PIXEL_THINGS, &l->thing_count, thing_from);
	return read;
}

static void put_color(Writer *w, const char *name, Rgba color) {
	if (color.a) put(w, ",\"%s\":\"#%02x%02x%02x\"", name, color.r, color.g, color.b);
	else put(w, ",\"%s\":null", name);
}

static void put_thing(Writer *w, const PixelThing *thing) {
	put(w, "\"id\":\"%s\",\"sort\":\"%s\"", thing->id, SORT_NAMES[thing->sort]);
	put_own(w, &OWN_PLACE, thing, ",");
	put(w, ",\"look\":\"%s\"", LOOK_NAMES[thing->look]);
	put_own(w, &OWN_HEADS, thing, ",");
	put(w, ",\"crewMood\":\"%s\"", MOOD_NAMES[thing->is_calm]);
	put_own(w, &OWN_MOSS, thing, ",");
	put(w, ",\"flowers\":[");
	for (int i = 0; i < thing->flower_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", thing->flowers[i].id);
		put_own(w, &OWN_FLOWER, &thing->flowers[i], ",");
		put_color(w, "color", thing->flowers[i].color);
		put(w, "}");
	}
	put(w, "]");
	put_color(w, "color", thing->color);
	for (int i = 0; i < PIXEL_PAINTS; i++)
		if (i != PAINT_WATER) put_color(w, COLOR_NAMES[i], thing->own[i]);
	for (int i = 0; i < 3; i++) {
		const double value = *own_at((void *)thing, &LANDS[i]);
		if (value < 0) put(w, ",\"%s\":null", LANDS[i].name);
		else put(w, ",\"%s\":%.10g", LANDS[i].name, value);
	}
	put(w, ",\"isFlipped\":%s", thing->is_flipped ? "true" : "false");
}

/* In the order that Linjal's schema has them in. */
void pixel_land_put(Writer *w, const Pattern *p) {
	const PixelLand *l = &p->pixel_land;
	put(w, ",\"pixelLand\":{");
	put_own(w, &OWN_LAND, l, "");
	put_color(w, "hazeColor", l->haze);
	put(w, ",\"falls\":[");
	for (int i = 0; i < l->fall_count; i++) {
		put(w, "%s{\"id\":\"%s\",\"sort\":\"%s\"", i ? "," : "", l->falls[i].id, FALL_NAMES[l->falls[i].sort]);
		put_own(w, &OWN_FALL, &l->falls[i], ",");
		put(w, "}");
	}
	put(w, "]");
	put_own(w, &OWN_GROWS, l, ",");
	put(w, ",\"cloudDecks\":[");
	for (int i = 0; i < l->deck_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", l->decks[i].id);
		put_own(w, &OWN_DECK, &l->decks[i], ",");
		put(w, "}");
	}
	put(w, "]");
	for (int i = 0; i < PIXEL_PAINTS; i++) put_color(w, COLOR_NAMES[i], l->own[i]);
	put(w, ",\"ditherGrid\":\"%s\",\"dealsThings\":%s,\"things\":[", GRID_NAMES[l->grid], l->deals_things ? "true" : "false");
	for (int i = 0; i < l->thing_count; i++) {
		put(w, i ? ",{" : "{");
		put_thing(w, &l->things[i]);
		put(w, "}");
	}
	put(w, "]}");
}
