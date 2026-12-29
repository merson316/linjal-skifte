#include <math.h>
#include <stddef.h>
#include <string.h>

#include "color.h"
#include "kinds.h"

/* What an Isometric city is thrown with, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define SHARE(name, field) PLAIN(name, field, 0, 1)

/* In the order that Linjal's schema has them in, with what's between them in a link. */
#define HELD City
static const Own LAID[] = {SHARE("fullness", fullness),
	{"blockSize", offsetof(City, block_size), 2, 8, 3, 5.5, 0.5, 1, 1, false},
	{"streetWidth", offsetof(City, street_width), 0.2, 3, 70, 150, 5, 100, 1, false},
	{"tilt", offsetof(City, tilt), 0.3, 0.85, 46, 70, 1, 100, 0.25, false}, SHARE("detail", detail),
	{"greenery", offsetof(City, greenery), 0, 1, 35, 90, 1, 100, 1, false}};
static const Own LIT[] = {PLAIN("hour", hour, 0, 240), SHARE("shadowStrength", shadow_strength)};
static const Own TONES[] = {PLAIN("contrast", contrast, 0, 1.5)};
#undef HELD
#define HELD CityPlace
static const Own PLACE[] = {SHARE("x", x), SHARE("y", y), PLAIN("height", height, -1, 1), PLAIN("reach", reach, 0.02, 2)};
#undef HELD
#define HELD CitySort
static const Own TREES[] = {SHARE("share", amount), PLAIN("size", size, 0.4, 2)};
static const Own CLOUDS[] = {SHARE("amount", amount), PLAIN("size", size, 0.3, 2.5)};
#undef HELD
#define HELD CityColors
static const Own SET[] = {SHARE("share", share)};
#undef HELD

#define GROUP(list) {"city.", list, sizeof list / sizeof *list}
static const OwnGroup OWN_LAID = GROUP(LAID), OWN_LIT = GROUP(LIT), OWN_TONES = GROUP(TONES), OWN_PLACE = GROUP(PLACE), OWN_SET = GROUP(SET);

static const struct {
	const char *name;
	int most;
	const char *kinds[3]; /* none of clouds */
	OwnGroup own;
	double amount;
} SORTS[CITY_LISTS] = {
	{"trees", 8, {"round", "pointed", "tall"}, GROUP(TREES), 0.5},
	{"traffic", 8, {"cars", "buses", "boats"}, {"city.", CLOUDS, 1}, 0.5},
	{"lights", 12, {"windows", "lamps", "beacons"}, {"city.", CLOUDS, 1}, 0.3},
	{"clouds", 6, {NULL}, GROUP(CLOUDS), 0.35},
};
static const char *const PLACE_NAMES[] = {"center", "tower", "park", "lake"}, *const TOP_NAMES[] = {"spire", "crown", "dome", "steps"},
	*const STYLE_NAMES[] = {"city", "metropolis", "blocks", "oldTown"}, *const COVER_NAMES[] = {"all", "walls", "roofs"},
	*const BY_NAMES[] = {"height", "quarter"};

static void place_add(City *c, uint8_t kind, uint8_t top, double x, double y, double height, double reach) {
	CityPlace *place = &c->places[c->place_count++];
	*place = (CityPlace){{'p', (char)('0' + c->place_count)}, kind, top, 0, false, x, y, height, reach};
}

static void sort_add(City *c, enum CityList list, uint8_t kind, double amount) {
	CitySorts *sorts = &c->sorts[list];
	int at = sorts->count++;
	sorts->at[at] = (CitySort){.id = {"tvlc"[list], (char)('1' + at)}, .kind = kind, .amount = amount, .size = 1};
}

City city_default(void) {
	City c = {.fullness = 0.8, .block_size = 4, .street_width = 1, .tilt = 0.577, .detail = 0.7, .greenery = 0.6, .hour = 9,
		.shadow_strength = 0.45, .contrast = 1};
	place_add(&c, PLACE_CENTER, TOP_SPIRE, 0.62, 0.52, 0.9, 0.5);
	place_add(&c, PLACE_PARK, TOP_SPIRE, 0.36, 0.7, 0.8, 0.16);
	place_add(&c, PLACE_LAKE, TOP_SPIRE, 0.19, 0.33, 0.8, 0.26);
	place_add(&c, PLACE_TOWER, TOP_SPIRE, 0.55, 0.6, 0.85, 0.45);
	sort_add(&c, CITY_TREES, TREE_ROUND, 0.65);
	sort_add(&c, CITY_TREES, TREE_POINTED, 0.35);
	sort_add(&c, CITY_TRAFFIC, GOES_CARS, 0.5);
	sort_add(&c, CITY_TRAFFIC, GOES_BUSES, 0.06);
	sort_add(&c, CITY_TRAFFIC, GOES_BOATS, 0.75);
	sort_add(&c, CITY_LIGHTS, LIGHT_WINDOWS, 0.3);
	sort_add(&c, CITY_LIGHTS, LIGHT_LAMPS, 0.7);
	sort_add(&c, CITY_LIGHTS, LIGHT_BEACONS, 0.5);
	return c;
}

/* --- Thrown at random --- */

/* The streets, the low quarters and the parks, and from there up to the tallest towers. */
static const uint32_t CITY_SETS[][5] = {
	{0x1b1546, 0x5a3fc0, 0xe2488c, 0xff9455, 0xffe2a3}, /* Afterwork */
	{0x080b20, 0x14506e, 0x6a35c9, 0xff3f8e, 0xffd45c}, /* Night neon */
	{0xf3ead9, 0xa9b79a, 0xe8b78e, 0xd8694c, 0x2f3a5a}, /* Pale paper */
	{0x1238a6, 0x2a5ad6, 0x6f9bff, 0xffffff, 0},        /* Site plan: only four */
	{0x0f3b52, 0x2b9a8f, 0xf6b48f, 0xfbe6cf, 0xe8593f}, /* Riviera */
	{0xdfe8f0, 0xa9c4d8, 0xf7fafc, 0x7d97b8, 0x1f3352}, /* Snow */
	{0xe9efd9, 0x6fae7a, 0xf4c86a, 0xef7d57, 0x29435c}, /* Garden city */
	{0x3a120d, 0x8e2f1f, 0xd9593a, 0xf79a6b, 0xffe0c4}, /* One brick */
};

typedef struct {
	City *c;
	Rng *rng;
	bool mirrored;
	uint8_t top;
} Throw;

static double share(Rng *rng, double low, double high) { return js_round((low + rng_next(rng) * (high - low)) * 100) / 100; }

/* A place with its middle, how tall it is and how far it reaches between these, in hundredths. What can only be one thing
 * isn't thrown. */
static CityPlace *throw_place(Throw *t, uint8_t kind, const uint8_t low[4], const uint8_t high[4]) {
	double at[4];
	for (int i = 0; i < 4; i++) at[i] = low[i] == high[i] ? low[i] / 100.0 : share(t->rng, low[i] / 100.0, high[i] / 100.0);
	place_add(t->c, kind, t->top, js_round((t->mirrored ? 1 - at[0] : at[0]) * 1000) / 1000, at[1], at[2], at[3]);
	return &t->c->places[t->c->place_count - 1];
}
#define PLACE_AT(t, kind, x1, x2, y1, y2, tall1, tall2, reach1, reach2) \
	throw_place(t, kind, (const uint8_t[]){x1, y1, tall1, reach1}, (const uint8_t[]){x2, y2, tall2, reach2})

/* Its colours, a plan of a few sorts (one center by the water, two, or a city round a park or a lake), and now and then a
 * calm one of a few blocks. */
void city_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint8_t tops[] = {TOP_SPIRE, TOP_STEPS, TOP_DOME, TOP_CROWN};
	static const float light_hours[] = {7, 8, 10, 15, 16.5, 17, 19.5}, dark_hours[] = {7, 9, 10, 16.5, 17, 19.5, 20, 22};
	City *c = &p->city;
	throw_group(thrown, &OWN_LAID, c);
	c->by_quarter = CHOICE(thrown, "city.", "colorsBy", 0, 0, 0, 1);
	/* Too few colours make its houses hard to tell apart. */
	bool is_own = rng_next(rng) < 0.85 || p->color_count < 4;
	int set = is_own ? pick_by(rng_next(rng), 8) : -1;
	if (set >= 0 && !in_set) {
		p->set = SET_ITS_OWN;
		memset(p->colors, 0, sizeof p->colors);
		p->color_count = CITY_SETS[set][4] ? 5 : 4;
		for (int i = 0; i < p->color_count; i++) {
			uint32_t hex = CITY_SETS[set][i];
			p->colors[i] = (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
		}
	}
	bool is_light = color_lightness(p->colors[0]) > 0.62;
	int plan = pick_by(rng_next(rng), 7); /* three by the water, two of two, round a lake, round a park */
	Throw t = {.c = c, .rng = rng};
	t.mirrored = rng_next(rng) < 0.5;
	t.top = tops[pick_by(rng_next(rng), 4)];
	c->place_count = 0;
	if (plan < 3) {
		PLACE_AT(&t, PLACE_CENTER, 56, 70, 48, 62, 75, 95, 40, 60);
		PLACE_AT(&t, PLACE_PARK, 30, 42, 64, 80, 80, 80, 10, 18);
		PLACE_AT(&t, PLACE_LAKE, 10, 26, 24, 42, 80, 80, 14, 24);
		PLACE_AT(&t, PLACE_TOWER, 50, 60, 55, 68, 60, 95, 45, 45);
	} else if (plan < 5) {
		PLACE_AT(&t, PLACE_CENTER, 20, 32, 42, 55, 70, 90, 28, 40);
		PLACE_AT(&t, PLACE_CENTER, 68, 80, 58, 72, 75, 95, 32, 45);
		PLACE_AT(&t, PLACE_LAKE, 44, 54, 48, 62, 80, 80, 8, 15);
		PLACE_AT(&t, PLACE_TOWER, 68, 80, 62, 74, 60, 90, 45, 45);
	} else {
		PLACE_AT(&t, PLACE_CENTER, 50, 50, 50, 50, 60, 85, 75, 100);
		PLACE_AT(&t, plan == 5 ? PLACE_LAKE : PLACE_PARK, 42, 58, 56, 68, 80, 80, 20, 28);
		PLACE_AT(&t, PLACE_TOWER, 20, 32, 48, 62, 60, 90, 45, 45);
	}
	bool is_calm = rng_next(rng) < 0.15;
	/* An old quarter somewhere among the towers, in some of them. */
	if (p->variant != CITY_OLD_TOWN && rng_next(rng) < 0.35) {
		CityPlace *old = PLACE_AT(&t, PLACE_CENTER, 24, 42, 76, 90, 75, 75, 22, 34);
		old->height = -0.75;
		old->style = CITY_OLD_TOWN + 1;
	}
	bool has_clouds = rng_next(rng) < 0.3;
	p->share_count = 0;
	p->height = is_calm ? share(rng, 0.3, 0.55) : share(rng, 0.36, 0.68);
	p->stray = share(rng, 0.35, 0.85);
	p->has_lines = false;
	p->line = L_SOLID;
	p->line_width = 1;
	c->fullness = is_calm ? share(rng, 0.38, 0.55) : share(rng, 0.72, 1);
	c->hour = is_light ? light_hours[pick_by(rng_next(rng), 7)] : dark_hours[pick_by(rng_next(rng), 8)];
	c->sorts[CITY_LIGHTS].at[0].amount = share(rng, 0.12, 0.5);
	if (has_clouds) sort_add(c, CITY_CLOUDS, 0, share(rng, 0.2, 0.45));
}

/* --- In a link --- */

static bool window_color(const Members *m, bool *has, Rgba *color) {
	Reader r;
	char text[16];
	if (!member(m, "color", &r) || read_word(&r, "null")) return true;
	*has = true;
	return read_string(&r, text, sizeof text) && color_of(text, color);
}

static enum LinkRead place_from(const Members *m, CityPlace *place) {
	int kind = 0, top = 0, style = 0;
	const enum LinkRead names[] = {name_of(m, "kind", PLACE_NAMES, 4, &kind), name_of(m, "top", TOP_NAMES, 4, &top),
		name_of(m, "style", STYLE_NAMES, 4, &style)};
	for (int i = 0; i < 3; i++)
		if (names[i] != LINK_READ) return names[i];
	place->kind = (uint8_t)kind, place->top = (uint8_t)top, place->style = (uint8_t)style;
	place->x = place->y = 0.5, place->height = 0.8, place->reach = 0.45;
	return own_of(m, &OWN_PLACE, place) && flag_of(m, "isPlaced", &place->is_placed) ? LINK_READ : LINK_NOT;
}

static enum LinkRead sort_from(const Members *m, CitySort *sort, int list) {
	int kind = 0;
	enum LinkRead read = SORTS[list].kinds[0] ? name_of(m, "kind", SORTS[list].kinds, 3, &kind) : LINK_READ;
	sort->kind = (uint8_t)kind;
	sort->amount = SORTS[list].amount, sort->size = 1;
	return read != LINK_READ ? read : own_of(m, &SORTS[list].own, sort) && window_color(m, &sort->has_color, &sort->color) &&
		flag_of(m, "isPlaced", &sort->is_placed) ? LINK_READ : LINK_NOT;
}

static enum LinkRead set_from(const Members *m, CityColors *set) {
	int covers = COVERS_ROOFS;
	enum LinkRead read = name_of(m, "covers", COVER_NAMES, 3, &covers);
	if (read != LINK_READ) return read;
	Reader r;
	set->covers = (uint8_t)covers, set->share = 1;
	set->color_count = 1, set->colors[0] = (Rgba){0xd8, 0x69, 0x4c, 255};
	if (member(m, "colors", &r)) {
		if (!next_is(&r, '[')) return LINK_NOT;
		set->color_count = 0;
		do {
			char text[16];
			if (set->color_count == MOST_SET_COLORS || !read_string(&r, text, sizeof text) || !color_of(text, &set->colors[set->color_count++]))
				return LINK_NOT;
		} while (next_is(&r, ','));
		if (!next_is(&r, ']')) return LINK_NOT;
	}
	if (member(m, "placeId", &r) && !read_word(&r, "null")) {
		char id[ID_ROOM + 1];
		if (!read_string(&r, id, sizeof id) || !id_is_one(id)) return LINK_NOT;
		strcpy(set->place_id, id);
	}
	return own_of(m, &OWN_SET, set) && flag_of(m, "isPlaced", &set->is_placed) ? LINK_READ : LINK_NOT;
}

/* The lists by number: the places, those of one sort each, and the colour sets. An id is the first thing in each of any. */
enum { PLACES = CITY_LISTS, COLOR_SETS, LISTS };
static const struct {
	const char *name;
	size_t offset, step;
	int most;
} OTHERS[] = {{"places", offsetof(City, places), sizeof(CityPlace), MOST_CITY_PLACES},
	{"colorSets", offsetof(City, sets), sizeof(CityColors), MOST_CITY_SETS}};

static char *one_in(City *c, int list, int at) {
	if (list < PLACES) return (char *)&c->sorts[list].at[at];
	return (char *)c + OTHERS[list - PLACES].offset + (size_t)at * OTHERS[list - PLACES].step;
}
static int *count_in(City *c, int list) { return list < PLACES ? &c->sorts[list].count : list == PLACES ? &c->place_count : &c->set_count; }
static const char *name_in(int list) { return list < PLACES ? SORTS[list].name : OTHERS[list - PLACES].name; }

static enum LinkRead list_from(Reader *from, City *c, int list) {
	size_t step = list < PLACES ? sizeof(CitySort) : OTHERS[list - PLACES].step;
	int most = list < PLACES ? SORTS[list].most : OTHERS[list - PLACES].most;
	Members item;
	char id[ID_ROOM];
	if (!next_is(from, '[')) return LINK_NOT;
	int count = 0;
	bool more, read = next_item(from, true, &item, id, &more);
	for (; read && more; read = next_item(from, false, &item, id, &more)) {
		if (count == most) return LINK_NOT;
		for (int i = 0; i < count; i++)
			if (strcmp(one_in(c, list, i), id) == 0) return LINK_NOT;
		char *one = one_in(c, list, count++);
		memset(one, 0, step);
		strcpy(one, id);
		enum LinkRead known = list == PLACES ? place_from(&item, (CityPlace *)(void *)one) :
			list == COLOR_SETS ? set_from(&item, (CityColors *)(void *)one) : sort_from(&item, (CitySort *)(void *)one, list);
		if (known != LINK_READ) return known;
	}
	*count_in(c, list) = count;
	return read ? LINK_READ : LINK_NOT;
}

enum LinkRead city_from(const Members *top, Pattern *p) {
	City *c = &p->city;
	Reader from;
	Members m;
	if (!member(top, "city", &from)) return LINK_READ;
	if (!read_object(&from, &m) || !own_of(&m, &OWN_LAID, c) || !own_of(&m, &OWN_LIT, c) || !own_of(&m, &OWN_TONES, c)) return LINK_NOT;
	int by = 0;
	enum LinkRead read = name_of(&m, "colorsBy", BY_NAMES, 2, &by);
	c->by_quarter = by;
	for (int list = 0; list < LISTS && read == LINK_READ; list++)
		if (member(&m, name_in(list), &from)) read = list_from(&from, c, list);
	return read;
}

static void put_window_color(Writer *w, Rgba color) { put(w, "\"#%02x%02x%02x\"", color.r, color.g, color.b); }

static void put_list(Writer *w, const Pattern *p, int list) {
	City *c = (City *)&p->city; /* only read */
	put(w, "\"%s\":[", name_in(list));
	for (int i = 0; i < *count_in(c, list); i++) {
		const char *one = one_in(c, list, i);
		bool is_placed;
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", one);
		if (list == PLACES) {
			const CityPlace *place = &c->places[i];
			put(w, ",\"kind\":\"%s\"", PLACE_NAMES[place->kind]);
			put_own(w, &OWN_PLACE, place, ",");
			put(w, ",\"top\":\"%s\",\"style\":\"%s\"", TOP_NAMES[place->top], STYLE_NAMES[place->style]);
			is_placed = place->is_placed;
		} else if (list == COLOR_SETS) {
			const CityColors *set = &c->sets[i];
			for (int k = 0; k < set->color_count; k++) {
				put(w, k ? "," : ",\"colors\":[");
				put_window_color(w, set->colors[k]);
			}
			put(w, "],\"covers\":\"%s\",\"placeId\":", COVER_NAMES[set->covers]);
			put(w, set->place_id[0] ? "\"%s\"" : "null%s", set->place_id);
			put_own(w, &OWN_SET, set, ",");
			is_placed = set->is_placed;
		} else {
			const CitySort *sort = &c->sorts[list].at[i];
			if (SORTS[list].kinds[0]) put(w, ",\"kind\":\"%s\"", SORTS[list].kinds[sort->kind]);
			put_own(w, &SORTS[list].own, sort, ",");
			put(w, ",\"color\":");
			if (sort->has_color) put_window_color(w, sort->color);
			else put(w, "null");
			is_placed = sort->is_placed;
		}
		put(w, ",\"isPlaced\":%s}", is_placed ? "true" : "false");
	}
	put(w, "]");
}

/* In the order that Linjal's schema has them in. */
void city_put(Writer *w, const Pattern *p) {
	const City *c = &p->city;
	put(w, ",\"city\":{");
	put_list(w, p, PLACES);
	put_own(w, &OWN_LAID, c, ",");
	for (int list = CITY_TREES; list <= CITY_LIGHTS; list++) {
		put(w, ",");
		put_list(w, p, list);
	}
	put_own(w, &OWN_LIT, c, ",");
	put(w, ",");
	put_list(w, p, CITY_CLOUDS);
	put_own(w, &OWN_TONES, c, ",");
	put(w, ",\"colorsBy\":\"%s\",", BY_NAMES[c->by_quarter]);
	put_list(w, p, COLOR_SETS);
	put(w, "}");
}
