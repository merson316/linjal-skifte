#include <math.h>

#include "kinds.h"
#include "own.h"

/* What Map is given: its settings, what each style draws with, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
/* What's thrown is in hundredths. */
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}
#define SHARE(name, part) THROWN(name, shares[part], 0, 2, 70, 130)
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "map.";

/* In the order that Linjal's schema has them in, but for its choices, which are in among them. */
#define HELD Map
static const Own LAID[] = {
	THROWN("rain", rain, 0, 1, 40, 80),
	THROWN("roughness", roughness, 0, 1, 35, 65),
	PLAIN("seaLevel", sea_level, -0.4, 1),
	PLAIN("terraces", terraces, 0, 1),
	PLAIN("swirl", swirl, -1, 1),
	PLAIN("lift", lift, 0, 1),
	SHARE("shading", MAP_SHADING),
	SHARE("heightColors", MAP_HEIGHT_COLORS),
	SHARE("woods", MAP_WOODS),
	SHARE("rivers", MAP_RIVERS),
	SHARE("towns", MAP_TOWNS),
	SHARE("roads", MAP_ROADS),
	PLAIN("railways", shares[MAP_RAILWAYS], 0, 2),
	SHARE("symbols", MAP_SYMBOLS),
	SHARE("overprint", MAP_OVERPRINT),
	PLAIN("names", shares[MAP_NAMES], 0, 2),
	THROWN("letterSize", letter_size, 0.4, 4, 90, 120),
};
static const Own GRID[] = {
	SHARE("grid", MAP_GRID),
	PLAIN("gridSpacing", grid_spacing, 0.25, 4),
};
static const Own OVER[] = {
	WHOLE("climb", climb, 0, 4),
	SHARE("travelers", MAP_TRAVELERS),
	PLAIN("clouds", clouds, 0, 1),
	PLAIN("folds", folds, 0, 1),
	PLAIN("misprint", misprint, 0, 1),
};
#undef HELD
#define HELD MapPiece
static const Own PIECE[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 3),
	PLAIN("height", height, -1, 2),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(LAID), GROUP(GRID), GROUP(OVER)};

static const char *const LANDS[] = {"auto", "hills", "mountains", "plains", "canyon", "coast", "islands", "island", "volcano", "craters"},
	*const LETTERINGS[] = {"auto", "plain", "serif", "italic", "typewriter"}, *const MIRRORS[] = {"none", "sides", "ends", "four"},
	*const PIECE_KINDS[] = {"hill", "volcano", "crater", "town", "airfield", "flag", "cross", "target", "zone", "compass"};
static const MapPiece USUAL_PIECE = {.x = 0.5, .y = 0.5, .size = 0.4, .height = 0.6};
static const OwnList PIECES = {"pieces", offsetof(Map, pieces), offsetof(Map, piece_count), sizeof(MapPiece), MOST_MAP_PIECES, &USUAL_PIECE,
	GROUP(PIECE), "kind", offsetof(MapPiece, kind), PIECE_KINDS, 10, 0, NULL};

Map map_default(void) {
	Map map = {.rain = 0.6, .roughness = 0.5, .letter_size = 1, .grid_spacing = 1};
	for (int i = 0; i < MAP_SHARES; i++) map.shares[i] = 1;
	return map;
}

/* Shading, tints of height, woods, rivers, towns, roads, railways, symbols, overprint, names, grid and travelers. */
const MapLook MAP_LOOKS[MAP_STYLES] = {
	{GROUND_HILLS, LETTERING_SERIF, {60, 70, 55, 60, 60, 70, 0, 70, 50, 100, 40, 50}, 22, 8, 5, 0, false},
	{GROUND_HILLS, LETTERING_PLAIN, {55, 0, 55, 60, 60, 70, 50, 60, 60, 100, 75, 50}, 22, 8, 5, 0, false},
	{GROUND_HILLS, LETTERING_PLAIN, {50, 100, 0, 55, 65, 60, 50, 80, 85, 100, 65, 50}, 18, 7, 5, 0, false},
	{GROUND_ISLANDS, LETTERING_ITALIC, {50, 80, 0, 40, 30, 0, 0, 80, 70, 100, 50, 60}, 14, 7, 5, 0, false},
	{GROUND_HILLS, LETTERING_PLAIN, {0, 0, 55, 60, 20, 35, 0, 60, 70, 80, 40, 50}, 26, 9, 5, 0, false},
	{GROUND_HILLS, LETTERING_PLAIN, {50, 60, 55, 55, 85, 95, 50, 70, 0, 100, 0, 60}, 10, 6, 5, 0, true},
	{GROUND_MOUNTAINS, LETTERING_SERIF, {60, 100, 0, 50, 0, 0, 0, 70, 50, 100, 0, 0}, 18, 6, 5, 1, false},
	{GROUND_MOUNTAINS, LETTERING_PLAIN, {75, 100, 60, 35, 35, 20, 0, 50, 65, 100, 0, 60}, 20, 7, 5, 0, false},
	{GROUND_ISLANDS, LETTERING_ITALIC, {80, 60, 30, 50, 45, 0, 0, 80, 60, 100, 0, 50}, 10, 7, 5, 0, true},
	{GROUND_COAST, LETTERING_PLAIN, {35, 80, 0, 20, 0, 0, 0, 60, 70, 70, 35, 60}, 18, 11, 4, 0, false},
	{GROUND_MOUNTAINS, LETTERING_PLAIN, {0, 0, 0, 0, 0, 0, 0, 60, 0, 60, 35, 0}, 34, 10, 5, 1, false},
	{GROUND_ISLANDS, LETTERING_SERIF, {100, 100, 0, 45, 0, 0, 0, 0, 0, 0, 0, 0}, 16, 6, 5, 1, true},
	{GROUND_ISLANDS, LETTERING_SERIF, {85, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 11, 8, 0, 1, false},
	{GROUND_CANYON, LETTERING_TYPED, {100, 100, 0, 45, 0, 0, 0, 30, 30, 80, 0, 0}, 12, 7, 4, 0, true},
	{GROUND_COAST, LETTERING_TYPED, {60, 100, 0, 50, 0, 0, 0, 60, 80, 100, 60, 80}, 26, 8, 5, 0, false},
	{GROUND_CRATERS, LETTERING_SERIF, {90, 100, 0, 0, 0, 0, 0, 40, 40, 80, 25, 50}, 14, 8, 5, 0, false},
};

/* A style's own colours: the ground, relief, water, green, accent, ink and a second colour of the land. */
static const uint32_t OWN_SETS[][8] = {
	{0xf7efd9, 0xb8693a, 0x3f8cc0, 0xa5cc86, 0xd8343a, 0x2f2a24},
	{0x15212a, 0xb98a5a, 0x4d9cc8, 0x24493c, 0xff7a4a, 0xefe6d2},
	{0xdad4b0, 0x8a5a38, 0x2f6ea6, 0x98a262, 0xc6281e, 0x1c1b18},
	{0xcfe2b8, 0xa5683a, 0x1b4a9c, 0x8cba78, 0xa8246b, 0x1c1c1c, 0xfff04a},
	{0x1a2230, 0x6d5a48, 0x7ab4ff, 0x24463c, 0xff8ac6, 0xe8edf2, 0xffd84a},
	{0xf2e2b2, 0xa88c4e, 0x94cadd, 0xc9d99a, 0xb0308c, 0x26282c},
	{0x3a3220, 0x8a7848, 0x0e2a3c, 0x4a5530, 0xff6a8a, 0xcfe4ea},
	{0xfffefa, 0xc8763a, 0x22a6e0, 0x2fa05a, 0xc2188f, 0x1c1c1c, 0xfdc24a},
	{0xfbf8ec, 0xb59f86, 0x7cbde0, 0xb7d896, 0xea5a30, 0x26262a, 0xf7d35a},
	{0x1b1f2b, 0x3a3f52, 0x264a6b, 0x24382f, 0xff8a4a, 0xe9ecf4, 0xc9a24a},
	{0xf6e58d, 0xf0a37a, 0xe2705c, 0xf2a7c3, 0xa58ad6, 0x5a9fd8, 0x7cc79a, 0x241c22},
	{0xf3e6c8, 0xe0b184, 0xc97f55, 0xa3553f, 0xd8c49a, 0x8fa08a, 0x5f7a78, 0x2a1d18},
	{0xf4f9fd, 0x7ca5cc, 0x1f74c4, 0x5e9a83, 0xd62f2f, 0x16324a},
	{0xfbe6df, 0x9a86b8, 0x3f6fc4, 0x5a6f8a, 0xe2443f, 0x2a2348},
	{0xefdcae, 0x8a5a2c, 0xcfb27a, 0xa98a4c, 0xa83a24, 0x2e180a},
	{0xe8ead9, 0x5f7a80, 0x9fbcc0, 0x8fa88a, 0xc4502e, 0x12303c},
	{0xeef1dd, 0x7d8894, 0xb9d9ea, 0xc4d9a6, 0xd6342f, 0x22303a, 0x1f66c0},
	{0x26323c, 0x93a4b4, 0x0f1a26, 0x33493f, 0xff5a4a, 0xe6eef4, 0x4aa8ff},
	{0xf4efe4, 0x24506b, 0x8fb7c9, 0xdfe3cf, 0xe2552f, 0x1d2a33},
	{0x0d1826, 0x6fc4d8, 0x2c5f7a, 0x16302f, 0xffb35a, 0xdcecf0},
	{0xc9583a, 0xfbe4d0, 0xf0a987, 0xb84a30, 0x2a1418, 0xfff6ea},
	{0x123f55, 0x2f7a5c, 0xa9c46c, 0xf0d98a, 0xd98a4c, 0xf7efe2},
	{0x1e2a4a, 0x4a4a7e, 0xa05c8a, 0xec8a72, 0xf8c98a, 0xfff4dc},
	{0x0a2438, 0x1f5674, 0x5c9cb4, 0xa9d0d8, 0xe2f0ee, 0xffffff},
	{0x0f2d44, 0x1c5872, 0x4f9a94, 0xe8c46a, 0xe2733f, 0xb23a2e},
	{0x3a1a30, 0x7a2f48, 0xc4545a, 0xf0946c, 0xfbd3a0, 0xfff2dc},
	{0x13281f, 0x24493a, 0x4c7a55, 0x93ad6c, 0xdcd49a, 0xf6f0dc},
	{0x07041a, 0x2a1560, 0x7b2482, 0xd94a5e, 0xfca65a, 0xfdf0a0},
	{0x03101a, 0x0b3a50, 0x12707e, 0x2fb59a, 0xa4e8a0, 0xf6ffd8},
	{0x04100f, 0x1f6f66, 0x2a8aa0, 0x0d2b28, 0xffb547, 0x5cf2d6},
	{0x120506, 0x7a2626, 0xa04a2a, 0x2b1010, 0xffd24a, 0xff6a5a},
	{0xa39e97, 0xf6f0e4, 0x5c5752, 0xd8d2c6, 0xff6a3a, 0x1e1b1a},
	{0xc4683f, 0xffe2c0, 0x7a3626, 0xeaa878, 0x2fd0c4, 0x2a100c},
};
static const uint8_t SET_COUNTS[MAP_STYLES] = {2, 1, 2, 2, 1, 2, 2, 2, 2, 2, 3, 3, 3, 2, 2, 2};

static double rounded(double x) { return js_round(x * 100) / 100 + 0.0; }

/* A style as it is most of the time, often on another land, and often with one odd thing more. */
void map_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const int8_t ANGLES[] = {0, 0, 0, 45, 90, -45};
	static const uint8_t OTHERS[] = {GROUND_HILLS, GROUND_MOUNTAINS, GROUND_ISLANDS, GROUND_COAST, GROUND_CANYON, GROUND_VOLCANO};
	Map *map = &p->map;
	for (int i = 0; i < 3; i++) throw_group(thrown, &OWN[i], map);
	double r[10];
	for (int i = 0; i < 10; i++) r[i] = rng_next(rng);
	const double much = r[6];
	p->variant = pick_by(r[0], MAP_STYLES);
	const MapLook *look = &MAP_LOOKS[p->variant];
	int set = pick_by(r[1], SET_COUNTS[p->variant]);
	for (int i = 0; i < p->variant; i++) set += SET_COUNTS[i];
	if (!in_set) wear_own(p, (uint32_t[9]){OWN_SETS[set][0], OWN_SETS[set][1], OWN_SETS[set][2], OWN_SETS[set][3], OWN_SETS[set][4], OWN_SETS[set][5],
		OWN_SETS[set][6], OWN_SETS[set][7]});
	p->size = js_round(78 + r[3] * 56);
	p->angle = ANGLES[pick_by(r[8], 6)];
	p->count = look->count, p->has_lines = !look->has_no_lines, p->line = L_SOLID, p->finish.has_line_color = false;
	p->line_width = look->line_tenths / 10.0, p->finish.heavy_every = look->heavy_every;
	map->climb = look->climb;
	map->land = r[7] < 0.6 || p->variant == MAP_MOON ? GROUND_AUTO : OTHERS[pick_by((r[7] - 0.6) / 0.4, 6)];
	map->rain = rounded(0.4 + much * 0.4);
	map->has_frame = r[9] < 0.22;
	switch (r[4] < 0.45 ? pick_by(r[5], 10) : -1) {
	case 0: map->terraces = rounded(0.4 + much * 0.6); break;
	case 1: map->swirl = rounded((much < 0.5 ? -1 : 1) * (0.3 + fmod(much, 0.5))); break;
	case 2: map->mirror = much < 0.4 ? MIRROR_SIDES : MIRROR_FOUR; break;
	case 3: map->lift = rounded(0.3 + much * 0.5); break;
	case 4: map->sea_level = rounded(0.1 + much * 0.25); break;
	case 5: map->rain = much < 0.5 ? 0 : 1; break;
	case 6: map->misprint = rounded(0.25 + much * 0.6); break;
	case 7: map->folds = rounded(0.4 + much * 0.5); break;
	case 8: map->clouds = rounded(0.25 + much * 0.35); break;
	case 9: map->climb = 1 + floor(much * 2); break;
	default: break;
	}
}

enum LinkRead map_from(const Members *top, Pattern *p) {
	Reader at;
	Members m;
	Map *map = &p->map;
	if (!member(top, "map", &at)) return LINK_READ;
	if (!read_object(&at, &m) || !flag_of(&m, "hasFrame", &map->has_frame)) return LINK_NOT;
	for (int i = 0; i < 3; i++)
		if (!own_of(&m, &OWN[i], map)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "land", LANDS, 10, &map->land);
	if (read == LINK_READ) read = name_of(&m, "lettering", LETTERINGS, 5, &map->lettering);
	if (read == LINK_READ) read = name_of(&m, "mirror", MIRRORS, 4, &map->mirror);
	return read == LINK_READ ? lists_from(&m, &PIECES, 1, map) : read;
}

void map_put(Writer *w, const Pattern *p) {
	const Map *map = &p->map;
	put(w, ",\"map\":{\"land\":\"%s\"", LANDS[map->land]);
	put_own(w, &OWN[0], map, ",");
	put(w, ",\"lettering\":\"%s\"", LETTERINGS[map->lettering]);
	put_own(w, &OWN[1], map, ",");
	put(w, ",\"hasFrame\":%s", map->has_frame ? "true" : "false");
	put_own(w, &OWN[2], map, ",");
	put(w, ",\"mirror\":\"%s\"", MIRRORS[map->mirror]);
	put_lists(w, &PIECES, 1, map, ",");
	put(w, "}");
}
