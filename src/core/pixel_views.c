#include <string.h>

#include "pixel_parts.h"

/* The things a seed deals to a Pixel land, until somebody takes hold of one of them. */

typedef struct {
	PixelThing *things;
	int count;
	uint32_t seed; /* what each question's own luck is by */
	double horizon, hour, height;
	bool is_night;
	/* Of a view by a lake alone: which side what's near stands on, how high the hills are, about 1, and what stays green in autumn. */
	bool is_turned;
	double high;
	Rgba evergreen;
} Deal;

static double luck_of(const Deal *d, int n, int k) { return chance(d->seed, n, k); }
static double between(const Deal *d, int n, double low, double high) { return lerp(low, high, luck_of(d, n, 0)); }
static double down_at(const Deal *d, double share) { return thousandths(d->horizon + (1 - d->horizon) * share); }

/* The next of the things: a letter and which it is of those. Places and sizes are to a thousandth. */
static PixelThing *add(Deal *d, char letter, int number, enum PixelSort sort, enum PixelLook look, double x, double y, double size) {
	char id[ID_ROOM] = {letter}, digits[ID_ROOM];
	int length = 0;
	for (; number; number /= 10) digits[length++] = (char)('0' + number % 10);
	for (int i = 1; length; i++) id[i] = digits[--length];
	PixelThing *thing = &d->things[d->count++];
	*thing = pixel_thing(id, sort);
	thing->look = (uint8_t)look;
	thing->x = thousandths(x);
	thing->y = thousandths(y);
	thing->size = thousandths(size);
	return thing;
}

/* --- The views a seed composes by a lake in the mountains --- */

/* Each is put together as a painter would: something near that stands to one side and leads in, a middle ground that comes in from
 * the other, the mountains far off with the light between them, and room left open for the eye. Places are shares of the picture in
 * hundredths, told from the side what's near stands on, and sizes are in thousandths. */

enum { DOWN = 1, TREES = 2, OTHER_WAY = 4, FLIPPED = 8, UNLESS = 16 };
typedef struct {
	char letter, number;
	uint8_t sort, look;
	uint8_t luck, x, to, y; /* between two places by a luck of its own; how far down, or how far down over the water */
	uint16_t size;
	uint8_t count, how, if_luck, often; /* only there as often as this, or as seldom */
} Placed;

/* Where the mountains are far off: how often it's a steep one, where that is and how large, or else how large a long ridge is and how
 * often there's cloud on it. Then the hills before them, by where and how large, and what's nearer. */
static const struct {
	uint8_t steep, x, to, size, ridge, cloudy, hills[3][2], hill_count, count;
	Placed near[12];
} VIEWS[] = {
	/* A wooded shore on one side, an island, and a pine on the point across from it. */
	{0, 0, 0, 0, 37, 70, {{30, 13}, {75, 11}, {60, 6}}, 3, 10,
		{{'w', 1, THING_SHORE, 0, 10, 22, 32, 8, 320, 1, DOWN, 0, 0}, {'h', 1, THING_HOUSE, LOOKS_CABIN, 0, 0, 0, 0, 85, 1, 0, 25, 80},
			{'i', 1, THING_ISLAND, LOOKS_WOODED, 12, 58, 68, 7, 130, 1, DOWN, 11, 75}, {'w', 2, THING_SHORE, 0, 0, 83, 83, 20, 100, 1, DOWN, 0, 0},
			{'t', 1, THING_TREE, LOOKS_TALL, 13, 89, 93, 17, 520, 1, DOWN | TREES, 0, 0}, {'e', 1, THING_REEDS, 0, 0, 75, 75, 24, 35, 3, DOWN, 0, 0},
			{'g', 1, THING_BANK, 0, 14, 50, 66, 78, 420, 1, DOWN, 0, 0}, {'k', 1, THING_ROCK, LOOKS_SHARP, 0, 68, 68, 97, 0, 1, OTHER_WAY, 18, 50},
			{'k', 1, THING_ROCK, LOOKS_ROCKY, 0, 66, 66, 95, 120, 3, UNLESS, 18, 50}, {'b', 1, THING_BOAT, LOOKS_CANOE, 0, 22, 22, 52, 80, 1, DOWN, 20, 60}}},
	/* Wide water under a long ridge, seen from beneath a pine that stands at the picture's edge. */
	{0, 0, 0, 0, 42, 85, {{75, 10}, {35, 7}, {95, 7}}, 3, 7,
		{{'w', 1, THING_SHORE, LOOKS_HEADLAND, 10, 60, 72, 6, 260, 1, DOWN, 0, 0}, {'g', 1, THING_BANK, LOOKS_STONY, 0, 6, 6, 80, 550, 1, DOWN, 0, 0},
			{'t', 1, THING_TREE, LOOKS_TALL, 12, 9, 13, 93, 920, 1, TREES, 0, 0}, {'y', 1, THING_TREE, LOOKS_YOUNG, 0, 25, 25, 95, 200, 1, TREES, 0, 0},
			{'k', 1, THING_ROCK, LOOKS_ROCKY, 0, 34, 34, 95, 70, 3, 0, 0, 0}, {'e', 1, THING_REEDS, 0, 0, 44, 44, 86, 50, 4, DOWN, 0, 0},
			{'b', 1, THING_BOAT, LOOKS_CANOE, 21, 50, 62, 34, 55, 1, DOWN, 20, 50}}},
	/* One great mountain and its picture in the water, and young spruces on the stones close by. */
	{100, 58, 68, 62, 0, 0, {{12, 13}, {100, 11}, {40, 5}}, 3, 7,
		{{'w', 1, THING_SHORE, LOOKS_HEADLAND, 11, 20, 30, 5, 240, 1, DOWN, 0, 0}, {'g', 1, THING_BANK, LOOKS_STONY, 0, 10, 10, 74, 500, 1, DOWN, 0, 0},
			{'p', 1, THING_TREE, LOOKS_SPRUCE, 0, 7, 7, 93, 620, 1, TREES, 0, 0}, {'y', 1, THING_TREE, LOOKS_YOUNG, 0, 22, 22, 92, 240, 2, TREES, 0, 0},
			{'k', 1, THING_ROCK, LOOKS_ROUND, 0, 36, 36, 93, 60, 3, 0, 0, 0}, {'k', 2, THING_ROCK, LOOKS_ROCKY, 0, 88, 88, 97, 100, 2, 0, 0, 0},
			{'b', 1, THING_BOAT, LOOKS_CANOE, 21, 55, 70, 40, 55, 1, DOWN, 20, 45}}},
	/* Two wooded slopes that come in from either side, and the light on the water between them. */
	{50, 52, 52, 50, 32, 70, {{62, 7}, {40, 5}}, 2, 7,
		{{'w', 1, THING_SHORE, LOOKS_HEADLAND, 10, 62, 68, 4, 300, 1, DOWN, 0, 0}, {'w', 2, THING_SHORE, LOOKS_HEADLAND, 11, 34, 42, 16, 480, 1, DOWN, 0, 0},
			{'b', 1, THING_BOAT, LOOKS_CANOE, 12, 52, 60, 40, 60, 1, DOWN, 20, 60}, {'g', 1, THING_BANK, LOOKS_STONY, 0, 92, 92, 84, 420, 1, DOWN, 0, 0},
			{'y', 1, THING_TREE, LOOKS_YOUNG, 0, 92, 92, 95, 320, 3, TREES, 0, 0}, {'k', 1, THING_ROCK, LOOKS_ROCKY, 0, 72, 72, 96, 80, 3, 0, 0, 0},
			{'e', 1, THING_REEDS, 0, 0, 60, 60, 92, 50, 3, DOWN, 0, 0}}},
	/* An island with its pines, alone in the middle of the water. */
	{35, 70, 70, 55, 36, 70, {{20, 10}, {85, 9}, {50, 5}}, 3, 8,
		{{'i', 1, THING_ISLAND, LOOKS_WOODED, 10, 56, 64, 20, 270, 1, DOWN, 0, 0}, {'k', 3, THING_ROCK, LOOKS_ROCKY, 0, 30, 30, 30, 35, 3, DOWN, 0, 0},
			{'g', 1, THING_BANK, 0, 0, 12, 12, 76, 500, 1, DOWN, 0, 0}, {'k', 1, THING_ROCK, LOOKS_SHARP, 0, 20, 20, 96, 220, 1, 0, 18, 50},
			{'k', 1, THING_ROCK, LOOKS_ROCKY, 0, 20, 20, 96, 220, 1, UNLESS, 18, 50}, {'p', 1, THING_TREE, LOOKS_FIR, 0, 5, 5, 93, 700, 1, TREES, 0, 0},
			{'e', 1, THING_REEDS, 0, 0, 42, 42, 84, 50, 4, DOWN, 0, 0}, {'b', 1, THING_BOAT, LOOKS_CANOE, 0, 36, 36, 46, 60, 1, DOWN, 20, 60}}},
	/* From in under the trees: a spruce to one side, a beech and a mossy trunk to the other. */
	{60, 85, 85, 50, 38, 70, {{48, 6}, {92, 10}}, 2, 12,
		{{'w', 1, THING_SHORE, LOOKS_HEADLAND, 10, 38, 46, 8, 440, 1, DOWN, 0, 0}, {'g', 1, THING_BANK, LOOKS_STONY, 0, 20, 20, 36, 620, 1, DOWN, 0, 0},
			{'u', 1, THING_UNDERGROWTH, 0, 0, 95, 95, 79, 130, 1, 0, 0, 0}, {'t', 2, THING_TREE, LOOKS_BROAD, 11, 60, 66, 84, 940, 1, TREES, 0, 0},
			{'p', 1, THING_TREE, LOOKS_SPRUCE, 12, 6, 10, 90, 800, 1, TREES, 0, 0}, {'y', 1, THING_TREE, LOOKS_YOUNG, 0, 52, 52, 89, 380, 1, TREES, 0, 0},
			{'y', 2, THING_TREE, LOOKS_YOUNG, 0, 80, 80, 84, 360, 3, TREES, 0, 0}, {'y', 3, THING_TREE, LOOKS_YOUNG, 0, 30, 30, 91, 280, 2, TREES, 0, 0},
			{'y', 4, THING_TREE, LOOKS_YOUNG, 0, 42, 42, 93, 170, 1, TREES, 0, 0}, {'k', 1, THING_TRUNK, 0, 0, 94, 94, 97, 85, 1, TREES, 0, 0},
			{'d', 1, THING_BRANCH, 0, 0, 83, 83, 9, 420, 1, TREES, 0, 0}, {'u', 2, THING_UNDERGROWTH, 0, 0, 80, 80, 90, 150, 1, 0, 0, 0}}},
	/* Between two trunks, with leaves overhead: the lake is a bright window. */
	{0, 0, 0, 0, 36, 70, {{62, 9}, {30, 7}}, 2, 10,
		{{'w', 1, THING_SHORE, LOOKS_HEADLAND, 10, 62, 70, 7, 320, 1, DOWN, 0, 0}, {'u', 1, THING_UNDERGROWTH, 0, 0, 10, 10, 85, 120, 1, 0, 0, 0},
			{'k', 1, THING_TRUNK, 0, 11, 9, 14, 97, 120, 1, TREES, 0, 0}, {'k', 2, THING_TRUNK, 0, 12, 82, 88, 92, 60, 1, TREES | OTHER_WAY, 0, 0},
			{'d', 1, THING_BRANCH, 0, 0, 20, 20, 5, 500, 1, TREES, 0, 0}, {'d', 2, THING_BRANCH, 0, 0, 84, 84, 2, 360, 1, TREES | FLIPPED, 0, 0},
			{'y', 1, THING_TREE, LOOKS_YOUNG, 0, 70, 70, 93, 260, 2, TREES, 0, 0}, {'y', 2, THING_TREE, LOOKS_YOUNG, 0, 27, 27, 95, 200, 2, TREES, 0, 0},
			{'u', 2, THING_UNDERGROWTH, 0, 0, 90, 90, 93, 140, 1, 0, 0, 0}, {'b', 1, THING_BOAT, LOOKS_CANOE, 21, 42, 54, 36, 55, 1, DOWN, 20, 50}}},
	/* An old spruce by itself where the wood ends, and the whole lake beyond it. */
	{50, 68, 68, 55, 40, 70, {{85, 11}, {40, 7}}, 2, 8,
		{{'w', 1, THING_SHORE, LOOKS_HEADLAND, 10, 76, 84, 7, 300, 1, DOWN, 0, 0}, {'u', 1, THING_UNDERGROWTH, 0, 0, 10, 10, 84, 120, 1, 0, 0, 0},
			{'p', 1, THING_TREE, LOOKS_SPRUCE, 11, 20, 28, 92, 900, 1, TREES, 0, 0}, {'p', 2, THING_TREE, LOOKS_SPRUCE, 0, 5, 5, 88, 600, 1, TREES, 0, 0},
			{'y', 1, THING_TREE, LOOKS_YOUNG, 0, 42, 42, 94, 280, 2, TREES, 0, 0}, {'y', 2, THING_TREE, LOOKS_YOUNG, 0, 90, 90, 97, 200, 3, TREES, 0, 0},
			{'u', 2, THING_UNDERGROWTH, 0, 0, 30, 30, 94, 120, 1, 0, 0, 0}, {'b', 1, THING_BOAT, LOOKS_CANOE, 21, 55, 65, 34, 50, 1, DOWN, 20, 40}}},
	/* A stony beach under a broad tree's leaves. */
	{0, 0, 0, 0, 40, 70, {{30, 12}, {70, 7}}, 2, 10,
		{{'w', 1, THING_SHORE, 0, 0, 80, 80, 7, 260, 1, DOWN, 0, 0}, {'h', 1, THING_HOUSE, LOOKS_CABIN, 0, 0, 0, 0, 75, 1, 0, 25, 50},
			{'g', 1, THING_BANK, LOOKS_STONY, 0, 30, 30, 52, 750, 1, DOWN, 0, 0}, {'t', 2, THING_TREE, LOOKS_BROAD, 11, 13, 20, 86, 950, 1, TREES, 0, 0},
			{'y', 1, THING_TREE, LOOKS_YOUNG, 0, 5, 5, 90, 340, 2, TREES, 0, 0}, {'k', 1, THING_ROCK, LOOKS_ROCKY, 0, 52, 52, 90, 90, 3, 0, 0, 0},
			{'k', 2, THING_ROCK, LOOKS_ROUND, 0, 36, 36, 94, 50, 2, 0, 0, 0}, {'e', 1, THING_REEDS, 0, 0, 68, 68, 80, 60, 5, DOWN, 0, 0},
			{'u', 1, THING_UNDERGROWTH, 0, 0, 0, 0, 92, 130, 1, 0, 0, 0}, {'b', 1, THING_BOAT, LOOKS_CANOE, 21, 60, 74, 40, 70, 1, DOWN, 20, 70}}},
};

static double across(const Deal *d, double share) { return thousandths(d->is_turned ? 1 - share : share); }
static double up_at(const Deal *d, double share) { return thousandths(d->horizon - share); }
/* How high a mountain of a size is, with sky left over it. */
static double risen(const Deal *d, double size) { return thousandths(least(size * d->high, d->horizon * 0.84)); }

static const uint32_t CANOES[] = {0xcf3527, 0xcf3527, 0xd9792b, 0xe0b43a}, TIMBER[] = {0xa5673f, 0xb04a35};
static Rgba color_from(uint32_t hex) { return (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255}; }

static void add_view(Deal *d, int which, int hills, bool has_trees) {
	bool is_steep = luck_of(d, 9, 0) * 100 < VIEWS[which].steep, has_cloud = !d->is_night;
	double ridge = VIEWS[which].ridge / 100.0, x = between(d, 2, 0.3, 0.7);
	double tall = is_steep ? risen(d, VIEWS[which].size / 100.0 * 1.12) : risen(d, ridge * between(d, 7, 0.78, 1.06));
	if (is_steep) {
		/* One steep mountain, as often as not with a lower ridge behind it, or cloud over its shoulder. */
		bool is_flipped = luck_of(d, 8, 0) < 0.5;
		x = between(d, 10, VIEWS[which].x / 100.0, VIEWS[which].to / 100.0);
		if (luck_of(d, 66, 0) < 0.6) add(d, 'r', 2, THING_RANGE, LOOKS_EVEN, across(d, 0.5), up_at(d, 0.02), tall * between(d, 67, 0.36, 0.52));
		add(d, 'r', 1, THING_RANGE, LOOKS_SUMMIT, across(d, x), up_at(d, 0.012), tall)->is_flipped = is_flipped;
		if (has_cloud && luck_of(d, 3, 0) < 0.4)
			add(d, 'c', 1, THING_CLOUD, LOOKS_CREST, across(d, x) + (is_flipped ? -0.2 : 0.2), up_at(d, tall * between(d, 5, 0.34, 0.46)), between(d, 6, 0.6, 0.9));
	} else {
		/* A long ridge, as often as not with cloud on its tops. */
		add(d, 'r', 1, THING_RANGE, LOOKS_EVEN, across(d, x), up_at(d, 0.015), tall);
		if (has_cloud && luck_of(d, 3, 0) < VIEWS[which].cloudy / 100.0)
			add(d, 'c', 1, THING_CLOUD, LOOKS_CREST, across(d, between(d, 4, 0.3, 0.75)), up_at(d, tall * between(d, 5, 0.56, 0.72)), between(d, 6, 0.8, 1.5));
	}
	/* Hills before the mountains, one to each layer, nearer and lower as they come. */
	for (int i = 0; i < hills; i++) {
		const uint8_t *hill = VIEWS[which].hills[i % VIEWS[which].hill_count];
		double near = (i + 1.0) / hills;
		add(d, 'n', i + 1, THING_HILLS, LOOKS_AUTO, across(d, hill[0] / 100.0 + (luck_of(d, 40 + i, 0) - 0.5) * 0.12), up_at(d, 0.028 * (1 - near)),
			hill[1] / 100.0 * (0.85 + luck_of(d, 50 + i, 0) * 0.3) * d->high * lerp(1.25, 0.8, near));
	}
	PixelThing shore = {0};
	for (int i = 0; i < VIEWS[which].count; i++) {
		const Placed *at = &VIEWS[which].near[i];
		bool is_there = !at->if_luck || (luck_of(d, at->if_luck, 0) < at->often / 100.0) != !!(at->how & UNLESS);
		if (!is_there || (at->how & TREES && !has_trees)) continue;
		double size = at->size ? at->size / 1000.0 : between(d, 19, 0.2, 0.28);
		PixelThing *thing = add(d, at->letter, at->number, at->sort, at->look, across(d, between(d, at->luck, at->x / 100.0, at->to / 100.0)),
			at->how & DOWN ? down_at(d, at->y / 100.0) : at->y / 100.0, size);
		thing->count = at->count;
		thing->is_flipped = at->how & OTHER_WAY ? !d->is_turned : at->how & FLIPPED;
		if (at->sort == THING_TREE && at->look != LOOKS_BROAD) thing->own[PAINT_TREE] = d->evergreen;
		if (at->sort == THING_SHORE && at->number == 1) shore = *thing;
		if (at->sort == THING_HOUSE) {
			/* A cabin down by the water, at the end of the wood on a shore, with somebody home. */
			thing->x = thousandths(shore.x + (shore.x < 0.5 ? -0.55 : 0.55) * size);
			thing->y = thousandths(shore.y + 0.012);
			thing->own[PAINT_GROUND] = color_from(TIMBER[floored(luck_of(d, 26, 0) * 2)]);
		} else if (at->sort == THING_BOAT) {
			thing->people = 1 + floor(luck_of(d, 15, 0) * 3);
			thing->is_flipped = luck_of(d, 16, 0) < 0.5;
			thing->color = color_from(CANOES[floored(luck_of(d, 17, 0) * 4)]);
		}
	}
}

/* How far what's high in a view is from a place across it. */
static double clear_of(const Deal *d, double x) {
	double clear = 1;
	for (int i = 1; i < d->count; i++)
		if (d->things[i].look == LOOKS_SUMMIT || d->things[i].size > 0.45) clear = least(clear, fabs(d->things[i].x - x));
	return clear;
}

/* A moon at night, where nothing's in its way, and some birds by day: what's first of a view's things. */
static void add_view_sky(Deal *d) {
	int count = d->count;
	d->count = 0;
	if (d->is_night) {
		static const uint8_t places[] = {40, 50, 60, 70, 32};
		d->count = count;
		double x = across(d, 0.4);
		for (int i = 1; i < 5; i++) {
			double one = across(d, places[i] / 100.0);
			if (clear_of(d, one) > clear_of(d, x) + 0.02) x = one;
		}
		d->count = 0;
		add(d, 's', 1, THING_MOON, LOOKS_AUTO, x, most((d->horizon - risen(d, 0.4)) * 0.6, 0.11), between(d, 61, 0.08, 0.13));
	} else if (luck_of(d, 62, 0) < 0.3) {
		add(d, 'f', 1, THING_BIRDS, LOOKS_AUTO, across(d, between(d, 63, 0.4, 0.7)), d->horizon * between(d, 64, 0.16, 0.4), 0.12)->count =
			3 + floor(luck_of(d, 65, 0) * 4);
	} else {
		memmove(d->things, d->things + 1, (size_t)(count - 1) * sizeof *d->things);
		count--;
	}
	d->count = count;
}

/* --- The other lands --- */

/* The side of the picture the seed puts the light on: -1 the left, 1 the right. */
int side_of_light(uint32_t seed) { return chance(seed + 101, 1, 0) < 0.5 ? -1 : 1; }

static void add_land(Deal *d, enum PixelStyle style, double growth, int side) {
	double horizon = d->horizon;
#define AT(n) luck_of(d, n, 0)
	bool is_low = !d->is_night && (d->hour < 8 || d->hour > 17);
	/* The light off the middle, to one side or the other. */
	add(d, 's', 1, d->is_night ? THING_MOON : THING_SUN, LOOKS_AUTO, 0.5 + side * (0.08 + AT(2) * 0.2),
		horizon * (is_low ? 0.62 + AT(3) * 0.2 : 0.22 + AT(3) * 0.22), is_low ? 0.2 + AT(4) * 0.12 : 0.1 + AT(4) * 0.07);
	int clouds = 2 + floored(AT(5) * 4);
	for (int i = 0; i < clouds; i++) {
		/* Each has a stretch of the sky to itself, the large ones higher up. */
		double y = 0.18 + luck_of(d, i, 11) * 0.5;
		add(d, 'c', i + 1, THING_CLOUD, LOOKS_AUTO, (i + 0.15 + luck_of(d, i, 10) * 0.7) / clouds, horizon * y,
			(0.38 - y * 0.3) * (0.6 + luck_of(d, i, 12) * 0.8));
	}
	if (style == PIXEL_LAKE) {
		/* One mountain that it's about, across from the light, and a lower one beside it. */
		double x = 0.5 - side * (0.1 + AT(20) * 0.16), high = horizon * (0.42 + d->height * 0.42), beside = x - side * (0.24 + AT(21) * 0.12);
		add(d, 'm', 1, THING_PEAK, LOOKS_AUTO, x, horizon - 0.03, high);
		add(d, 'm', 2, THING_PEAK, LOOKS_AUTO, beside < 0.02 ? 0.05 : beside, horizon - 0.035, high * (0.55 + AT(22) * 0.2));
	}
	if (style == PIXEL_ISLANDS) {
		for (int i = 0, many = 2 + floored(AT(30) * 2); i < many; i++)
			add(d, 'i', i + 1, THING_ISLAND, LOOKS_AUTO,
				i ? 0.5 + side * (0.14 + i * 0.16 + luck_of(d, i, 34) * 0.1) : 0.5 - side * (0.18 + AT(33) * 0.1),
				horizon + (i ? 0.02 + luck_of(d, i, 32) * 0.06 : 0.13 + AT(31) * 0.06), i ? 0.1 + luck_of(d, i, 36) * 0.08 : 0.3 + AT(35) * 0.12);
	}
	if (style == PIXEL_DESERT) {
		for (int i = 0, many = 2 + floored(AT(40) * 2); i < many; i++)
			add(d, 'm', i + 1, THING_PEAK, LOOKS_MESA, 0.5 - side * (i ? -0.12 - i * 0.14 * (0.6 + luck_of(d, i, 42)) : 0.22 + AT(41) * 0.1),
				horizon - 0.005, (i ? 0.12 + luck_of(d, i, 43) * 0.1 : 0.3) * (0.55 + d->height * 0.7));
		/* Boulders that came down long ago: some lie far out, and a few large ones by the way. */
		add(d, 'k', 1, THING_ROCK, LOOKS_ROUND, 0.5 + side * (0.1 + AT(46) * 0.3), down_at(d, 0.34), 0.035)->count = 3;
		add(d, 'k', 2, THING_ROCK, LOOKS_ROCKY, 0.5 + side * (0.3 + AT(47) * 0.14), down_at(d, 0.86), 0.1 + AT(48) * 0.05)->count = 2 + floor(AT(49) * 2);
		/* One great cactus close by, and the rest smaller the farther out they stand. */
		for (int i = 0; i < raised(growth * 6); i++) {
			double y = i ? 0.12 + pow(luck_of(d, i, 44), 1.4) * 0.5 : 0.8 + AT(52) * 0.1;
			add(d, 't', i + 1, THING_TREE, LOOKS_AUTO, i ? 0.06 + luck_of(d, i, 45) * 0.88 : 0.5 - side * (0.26 + AT(53) * 0.16), down_at(d, y),
				i ? 0.05 + y * 0.26 : 0.36 + AT(54) * 0.14);
		}
		for (int i = 0; i < whole(growth * 4); i++) {
			double y = 0.3 + i / 4.0 * 0.62;
			add(d, 'e', i + 1, THING_REEDS, LOOKS_AUTO, 0.08 + luck_of(d, i, 55) * 0.84, down_at(d, y), 0.025 + y * 0.035)->count =
				2 + floor(luck_of(d, i, 56) * 4);
		}
	}
	if (style == PIXEL_FOREST && AT(50) < 0.75)
		add(d, 'h', 1, THING_HOUSE, LOOKS_AUTO, 0.5 - side * (0.12 + AT(51) * 0.14), horizon + (1 - horizon) * 0.42, 0.085);
	if (style != PIXEL_FOREST && style != PIXEL_DESERT && AT(62) < 0.7) {
		double y = horizon + (1 - horizon) * (0.18 + AT(63) * 0.35);
		add(d, 'b', 1, THING_BOAT, LOOKS_AUTO, 0.5 - side * (AT(64) * 0.24 - 0.02), y, 0.085 + (y - horizon) * 0.36)->is_flipped = AT(65) < 0.5;
	}
	if (AT(70) < 0.45 && !d->is_night)
		add(d, 'f', 1, THING_BIRDS, LOOKS_AUTO, 0.5 - side * AT(71) * 0.3, horizon * (0.3 + AT(72) * 0.35), 0.16)->count = 3 + floor(AT(73) * 5);
}

PixelThing *pixel_things(Arena *arena, const Pattern *p, int *count) {
	const PixelLand *l = &p->pixel_land;
	Deal d = {.things = arena_alloc(arena, (size_t)(p->count + MOST_PIXEL_THINGS + 1) * sizeof *d.things), .seed = p->seed + 101,
		.horizon = l->horizon, .hour = l->hour, .height = p->height, .is_night = pixel_moon_up(l->hour)};
	*count = l->thing_count;
	if (!l->deals_things) {
		memcpy(d.things, l->things, (size_t)l->thing_count * sizeof *d.things);
		return d.things;
	}
	if (p->variant == PIXEL_ALPINE || p->variant == PIXEL_SHORE) {
		d.seed = p->seed + 131;
		d.is_turned = luck_of(&d, 1, 0) > 0.5;
		/* Lower at night, so there's a sky for the moon. */
		d.high = (0.62 + d.height * 0.76) * (d.is_night ? 0.72 : 1);
		if (l->own[PAINT_TREE].a && color_lab(l->own[PAINT_TREE]).a > 0.02) d.evergreen = color_from(0x4f7044);
		double luck = luck_of(&d, 0, 0);
		d.count = 1; /* what's in the sky goes first, once the rest is known */
		add_view(&d, p->variant == PIXEL_ALPINE ? floored(luck * 5) : 5 + floored(luck * 4), p->count, l->growth > 0);
		add_view_sky(&d);
	} else {
		add_land(&d, p->variant, l->growth, side_of_light(p->seed));
	}
	*count = d.count;
	return d.things;
}
