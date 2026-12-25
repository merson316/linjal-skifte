#include <math.h>
#include <string.h>

#include "color.h"
#include "kinds.h"
#include "own.h"

/* A Botanical's settings, the plants there are by name, and what a throw makes of them: Linjal's patternPlantsNamed.ts and
 * patternBotanicalLooks.ts. */

/* What a setting is: any number, a whole one, yes or no, another's id, a list, or one of some names. */
enum { IS_NUMBER, IS_WHOLE, IS_FLAG, IS_ID, IS_LIST, IS_NAMED };
enum { NAMED_LEAF = IS_NAMED, NAMED_PETAL, NAMED_FLOWER, NAMED_BERRY, NAMED_ORDER, NAMED_DRAWING, NAMED_PLANT };

static const char *const NAMES[][15] = {
	{"blade", "lobed", "palm", "frond"},
	{"round", "pointed", "notched", "frilled", "narrow"},
	{"open", "cup", "spike", "umbel"},
	{"berry", "bud", "seed"},
	{"alternate", "opposite", "whorled"},
	{"flat", "shaded", "line"},
	{"laurel", "willow", "olive", "oak", "acanthus", "fern", "ivy", "peony", "daisy", "poppy", "rose", "clematis", "tulip", "parsley", "lavender"},
};

enum { SORT_LEAF, SORT_PETALS, SORT_FLOWER, SORT_BERRIES, SORT_TENDRILS, SORT_SPECIES, SORT_PLANT, SORT_SHADOW, SORT_GARDEN };

typedef struct {
	char name[17];
	uint8_t is;
	int16_t least, most, usual; /* in hundredths; of a list, which sort of thing it's of, the most and how many there are when it isn't said */
} Setting;

static const Setting SETTINGS[] = {
	{"share", IS_NUMBER, 0, 100, 100}, /* of a leaf */
	{"form", NAMED_LEAF, 0, 300, 0},
	{"sizeScale", IS_NUMBER, 10, 400, 100},
	{"width", IS_NUMBER, 4, 120, 42},
	{"belly", IS_NUMBER, 12, 88, 40},
	{"tip", IS_NUMBER, 0, 100, 60},
	{"partCount", IS_WHOLE, 200, 2400, 500},
	{"cutDepth", IS_NUMBER, 0, 100, 50},
	{"sharpness", IS_NUMBER, 0, 100, 40},
	{"teeth", IS_NUMBER, 0, 100, 0},
	{"arch", IS_NUMBER, -100, 100, 30},
	{"fold", IS_NUMBER, 0, 100, 40},
	{"colorNumber", IS_WHOLE, 100, 6400, 200},
	{"shadeColorNumber", IS_WHOLE, 0, 6400, 0},
	{"backColorNumber", IS_WHOLE, 0, 6400, 0},
	{"form", NAMED_PETAL, 0, 400, 0}, /* of a ring of petals */
	{"petalCount", IS_WHOLE, 300, 4000, 500},
	{"reach", IS_NUMBER, 10, 150, 100},
	{"width", IS_NUMBER, 20, 170, 92},
	{"turn", IS_NUMBER, 0, 100, 0},
	{"colorNumber", IS_WHOLE, 100, 6400, 400},
	{"footColorNumber", IS_WHOLE, 0, 6400, 0},
	{"footReach", IS_NUMBER, 0, 100, 50},
	{"share", IS_NUMBER, 0, 100, 50}, /* of a flower */
	{"form", NAMED_FLOWER, 0, 300, 0},
	{"sizeScale", IS_NUMBER, 10, 400, 100},
	{"tilt", IS_NUMBER, 0, 100, 50},
	{"cup", IS_NUMBER, 0, 100, 25},
	{"closedShare", IS_NUMBER, 0, 100, 25},
	{"petals", IS_LIST, SORT_PETALS, MOST_PETALS, 1},
	{"heartSize", IS_NUMBER, 0, 80, 20},
	{"heartColorNumber", IS_WHOLE, 100, 6400, 500},
	{"stamenCount", IS_WHOLE, 0, 4000, 1200},
	{"share", IS_NUMBER, 0, 100, 30}, /* of berries */
	{"form", NAMED_BERRY, 0, 200, 0},
	{"sizeScale", IS_NUMBER, 10, 400, 100},
	{"berryCount", IS_WHOLE, 100, 2400, 500},
	{"colorNumber", IS_WHOLE, 100, 6400, 500},
	{"share", IS_NUMBER, 0, 100, 20}, /* of tendrils */
	{"sizeScale", IS_NUMBER, 10, 400, 100},
	{"turns", IS_NUMBER, 25, 400, 140},
	{"colorNumber", IS_WHOLE, 0, 6400, 0},
	{"plantName", NAMED_PLANT, 0, 1400, -100}, /* of a species: below 0 it's none of those with a name */
	{"share", IS_NUMBER, 0, 300, 100},
	{"leafOrder", NAMED_ORDER, 0, 200, 0},
	{"leafSpacing", IS_NUMBER, 8, 300, 42},
	{"leafAngle", IS_NUMBER, 500, 12000, 5200},
	{"arch", IS_NUMBER, 0, 100, 50},
	{"stemThickness", IS_NUMBER, 10, 400, 100},
	{"stemColorNumber", IS_WHOLE, 100, 6400, 200},
	{"leaves", IS_LIST, SORT_LEAF, MOST_ON_STEM, 1},
	{"flowers", IS_LIST, SORT_FLOWER, MOST_ON_STEM, 0},
	{"berries", IS_LIST, SORT_BERRIES, MOST_ON_STEM, 0},
	{"tendrils", IS_LIST, SORT_TENDRILS, MOST_ON_STEM, 0},
	{"speciesId", IS_ID, 0, 0, 0}, /* of a plant */
	{"x", IS_NUMBER, 0, 100, 50},
	{"y", IS_NUMBER, 0, 100, 90},
	{"tipX", IS_NUMBER, 0, 100, 50},
	{"tipY", IS_NUMBER, 0, 100, 40},
	{"arch", IS_NUMBER, -100, 100, 40},
	{"sizeScale", IS_NUMBER, 20, 400, 100},
	{"isPlaced", IS_FLAG, 0, 100, 0},
	{"strength", IS_NUMBER, 0, 100, 14}, /* of a shadow */
	{"sizeScale", IS_NUMBER, 30, 400, 150},
	{"fullness", IS_NUMBER, 0, 100, 50},
	{"species", IS_LIST, SORT_SPECIES, MOST_SPECIES, 2}, /* of all of it */
	{"plants", IS_LIST, SORT_PLANT, MOST_PLANTS, 0},
	{"shadows", IS_LIST, SORT_SHADOW, MOST_SHADOWS, 1},
	{"fullness", IS_NUMBER, 0, 100, 80},
	{"overlap", IS_NUMBER, 0, 100, 35},
	{"drawing", NAMED_DRAWING, 0, 200, 100},
	{"detail", IS_NUMBER, 0, 100, 50},
	{"breeze", IS_NUMBER, 0, 100, 40},
	{"growth", IS_NUMBER, 0, 100, 100},
};

/* Where things of a sort have their settings, and where a list of them is in what has one. */
static const struct {
	char letter; /* what the ids that Linjal gives them start with */
	uint8_t first, count;
	uint16_t own, each, at, count_at;
} SORTS[] = {
#define SORT(letter, first, count, type, holder, items, count_at) \
	{letter, first, count, offsetof(type, own), sizeof(type), offsetof(holder, items), offsetof(holder, count_at)}
	SORT('l', 0, LEAF_OWN, PlantLeaf, PlantSpecies, leaves, counts[ON_LEAVES]),
	SORT('p', LEAF_OWN, PETAL_OWN, PetalRing, PlantFlower, petals, petal_count),
	SORT('f', LEAF_OWN + PETAL_OWN, FLOWER_OWN, PlantFlower, PlantSpecies, flowers, counts[ON_FLOWERS]),
	SORT('b', LEAF_OWN + PETAL_OWN + FLOWER_OWN, BERRY_OWN, PlantBerries, PlantSpecies, berries, counts[ON_BERRIES]),
	SORT('t', LEAF_OWN + PETAL_OWN + FLOWER_OWN + BERRY_OWN, TENDRIL_OWN, PlantTendrils, PlantSpecies, tendrils, counts[ON_TENDRILS]),
#define BEFORE_SPECIES (LEAF_OWN + PETAL_OWN + FLOWER_OWN + BERRY_OWN + TENDRIL_OWN)
	SORT('s', BEFORE_SPECIES, SPECIES_OWN, PlantSpecies, Botanical, species, species_count),
	SORT('g', BEFORE_SPECIES + SPECIES_OWN, PLANT_OWN, PlacedPlant, Botanical, plants, plant_count),
	SORT('d', BEFORE_SPECIES + SPECIES_OWN + PLANT_OWN, SHADOW_OWN, PlantShadow, Botanical, shadows, shadow_count),
	{0, BEFORE_SPECIES + SPECIES_OWN + PLANT_OWN + SHADOW_OWN, GARDEN_OWN, offsetof(Botanical, own), 0, 0, 0},
};
_Static_assert(sizeof SETTINGS / sizeof *SETTINGS == BEFORE_SPECIES + SPECIES_OWN + PLANT_OWN + SHADOW_OWN + GARDEN_OWN, "every setting is there");

static double *own_in(void *thing, int sort) { return (double *)((char *)thing + SORTS[sort].own); }
static uint8_t *count_in(void *holder, int sort) { return (uint8_t *)holder + SORTS[sort].count_at; }
static void *item_in(void *holder, int sort, int i) { return (char *)holder + SORTS[sort].at + (size_t)i * SORTS[sort].each; }

/* --- The plants there are by name --- */

/* One more of a list, all as usual but for its own lists, which are empty; with the id that it has by its number. */
static void *add_usual(void *holder, int sort) {
	int number = (*count_in(holder, sort))++;
	char *thing = item_in(holder, sort, number);
	memset(thing, 0, SORTS[sort].each);
	thing[0] = SORTS[sort].letter;
	thing[1] = (char)('1' + number);
	for (int i = 0; i < SORTS[sort].count; i++) own_in(thing, sort)[i] = SETTINGS[SORTS[sort].first + i].usual / 100.0;
	return thing;
}

/* What each of them has that isn't as usual: a thing and then its settings, the whole ones as they are and the others in
 * hundredths. What comes before the first thing is of all the plant. */
enum { NEW = 0xf0, END = 0xff };
#define A_LEAF NEW + SORT_LEAF
#define A_FLOWER NEW + SORT_FLOWER
#define PETALS NEW + SORT_PETALS
#define BERRIES NEW + SORT_BERRIES
#define TENDRILS NEW + SORT_TENDRILS
static const uint8_t PLANTS[] = {
	/* laurel */
	SPECIES_SPACING, 36, A_LEAF, LEAF_BELLY, 42, LEAF_ARCH, 35, LEAF_FOLD, 45, BERRIES, BERRY_SHARE, 50, END,
	/* willow */
	SPECIES_SPACING, 20, SPECIES_ANGLE, 40, SPECIES_ARCH, 80,
	A_LEAF, LEAF_WIDTH, 17, LEAF_BELLY, 36, LEAF_TIP, 90, LEAF_ARCH, 55, LEAF_FOLD, 20, LEAF_SCALE, 105, END,
	/* olive */
	SPECIES_ORDER, LEAVES_OPPOSITE, SPECIES_ANGLE, 44,
	A_LEAF, LEAF_WIDTH, 24, LEAF_BELLY, 50, LEAF_TIP, 50, LEAF_ARCH, 15, LEAF_FOLD, 15, LEAF_SCALE, 72,
	BERRIES, BERRY_SHARE, 60, BERRY_COUNT, 2, BERRY_SCALE, 70, END,
	/* oak */
	SPECIES_SPACING, 40,
	A_LEAF, LEAF_FORM, LEAF_LOBED, LEAF_WIDTH, 62, LEAF_BELLY, 58, LEAF_TIP, 20, LEAF_PARTS, 4, LEAF_DEPTH, 45, LEAF_SHARPNESS, 0,
	BERRIES, BERRY_SHARE, 60, BERRY_COUNT, 2, END,
	/* acanthus */
	SPECIES_SPACING, 36, SPECIES_ARCH, 90,
	A_LEAF, LEAF_FORM, LEAF_LOBED, LEAF_WIDTH, 60, LEAF_BELLY, 42, LEAF_TIP, 50, LEAF_PARTS, 6, LEAF_DEPTH, 55, LEAF_SHARPNESS, 70,
	LEAF_ARCH, 80, LEAF_SCALE, 125, END,
	/* fern */
	SPECIES_SPACING, 36, SPECIES_ANGLE, 46,
	A_LEAF, LEAF_FORM, LEAF_FROND, LEAF_WIDTH, 52, LEAF_BELLY, 30, LEAF_PARTS, 11, LEAF_DEPTH, 20, LEAF_SHARPNESS, 50, LEAF_ARCH, 50,
	LEAF_SCALE, 150, END,
	/* ivy */
	SPECIES_SPACING, 55,
	A_LEAF, LEAF_FORM, LEAF_PALM, LEAF_WIDTH, 80, LEAF_DEPTH, 40, LEAF_SHARPNESS, 60, LEAF_SCALE, 85, LEAF_ARCH, 0,
	TENDRILS, TENDRIL_SHARE, 35, END,
	/* peony */
	SPECIES_SPACING, 45,
	A_LEAF, LEAF_FORM, LEAF_LOBED, LEAF_WIDTH, 62, LEAF_BELLY, 50, LEAF_PARTS, 3, LEAF_DEPTH, 60, LEAF_SHARPNESS, 80,
	A_FLOWER, FLOWER_SHARE, 90, FLOWER_SCALE, 160, FLOWER_CUP, 36, FLOWER_TILT, 60, FLOWER_HEART, 13, FLOWER_HEART_COLOR, 6, FLOWER_STAMENS, 14,
	PETALS, PETAL_FORM, PETAL_NOTCHED, PETAL_COUNT, 8, PETAL_WIDTH, 135,
	PETALS, PETAL_FORM, PETAL_FRILLED, PETAL_COUNT, 7, PETAL_WIDTH, 125, PETAL_REACH, 82,
	PETALS, PETAL_FORM, PETAL_FRILLED, PETAL_COUNT, 6, PETAL_WIDTH, 120, PETAL_REACH, 64,
	PETALS, PETAL_WIDTH, 98, PETAL_REACH, 42, PETAL_COLOR, 5,
	TENDRILS, END,
	/* daisy */
	A_LEAF, LEAF_WIDTH, 30, LEAF_BELLY, 60, LEAF_TIP, 40, LEAF_TEETH, 50, LEAF_SCALE, 70,
	A_FLOWER, FLOWER_SHARE, 90, FLOWER_SCALE, 95, FLOWER_CUP, 10, FLOWER_HEART, 27, FLOWER_STAMENS, 0,
	PETALS, PETAL_FORM, PETAL_NARROW, PETAL_COUNT, 17, PETAL_COLOR, 6, PETAL_FOOT_REACH, 35, END,
	/* poppy */
	A_LEAF, LEAF_FORM, LEAF_LOBED, LEAF_WIDTH, 50, LEAF_BELLY, 45, LEAF_DEPTH, 75, LEAF_SHARPNESS, 90, LEAF_SCALE, 95,
	A_FLOWER, FLOWER_SHARE, 85, FLOWER_SCALE, 120, FLOWER_CUP, 45, FLOWER_TILT, 65, FLOWER_HEART, 17, FLOWER_HEART_COLOR, 6, FLOWER_STAMENS, 26,
	PETALS, PETAL_FORM, PETAL_FRILLED, PETAL_WIDTH, 140, PETAL_COLOR, 5, PETAL_FOOT_REACH, 45,
	BERRIES, BERRY_SHARE, 60, BERRY_FORM, BERRY_SEED, BERRY_COUNT, 1, BERRY_SCALE, 90, BERRY_COLOR, 3, END,
	/* rose */
	A_LEAF, LEAF_FORM, LEAF_FROND, LEAF_WIDTH, 62, LEAF_BELLY, 50, LEAF_PARTS, 3, LEAF_SHARPNESS, 45, LEAF_DEPTH, 10, LEAF_SCALE, 105,
	A_FLOWER, FLOWER_SHARE, 80, FLOWER_HEART, 15, FLOWER_HEART_COLOR, 6, FLOWER_STAMENS, 20,
	PETALS, PETAL_FORM, PETAL_NOTCHED, PETAL_WIDTH, 96, BERRIES, BERRY_SHARE, 60, BERRY_COUNT, 3, BERRY_SCALE, 80, END,
	/* clematis */
	A_LEAF, LEAF_WIDTH, 46, LEAF_BELLY, 32, LEAF_TIP, 80, LEAF_SCALE, 85,
	A_FLOWER, FLOWER_SHARE, 80, FLOWER_SCALE, 115, FLOWER_HEART, 12, FLOWER_HEART_COLOR, 6, FLOWER_STAMENS, 18,
	PETALS, PETAL_FORM, PETAL_POINTED, PETAL_COUNT, 7, PETAL_FOOT_REACH, 75, TENDRILS, TENDRIL_SHARE, 35, END,
	/* tulip */
	SPECIES_SPACING, 60, SPECIES_ANGLE, 30, A_LEAF, LEAF_WIDTH, 24, LEAF_TIP, 80, LEAF_ARCH, 60, LEAF_SCALE, 150,
	A_FLOWER, FLOWER_SHARE, 100, FLOWER_FORM, FLOWER_CUPPED, FLOWER_SCALE, 120, FLOWER_HEART, 0,
	PETALS, PETAL_FORM, PETAL_POINTED, PETAL_COUNT, 3, PETAL_WIDTH, 74, PETAL_COLOR, 5, PETAL_FOOT_REACH, 0,
	PETALS, PETAL_FORM, PETAL_POINTED, PETAL_COUNT, 3, PETAL_WIDTH, 74, PETAL_REACH, 97, PETAL_COLOR, 5, PETAL_FOOT_REACH, 0, END,
	/* parsley */
	SPECIES_SPACING, 70, A_LEAF, LEAF_FORM, LEAF_FROND, LEAF_WIDTH, 60, LEAF_BELLY, 30, LEAF_PARTS, 7, LEAF_SHARPNESS, 70, LEAF_DEPTH, 30,
	A_FLOWER, FLOWER_SHARE, 100, FLOWER_FORM, FLOWER_UMBEL, FLOWER_SCALE, 120, FLOWER_HEART_COLOR, 3, PETALS, PETAL_COLOR, 6, END,
	/* lavender */
	SPECIES_ORDER, LEAVES_OPPOSITE, SPECIES_ANGLE, 32, SPECIES_SPACING, 50,
	A_LEAF, LEAF_WIDTH, 12, LEAF_BELLY, 50, LEAF_TIP, 50, LEAF_FOLD, 0, LEAF_SCALE, 80,
	A_FLOWER, FLOWER_SHARE, 100, FLOWER_FORM, FLOWER_SPIKE, FLOWER_SCALE, 90, PETALS, END,
};

/* One more species, a plant by its name. Its leaves are of one colour, with some of another among them, so a plant by itself
 * has light and dark in it; every second species has the two the other way round. */
static void add_plant(Botanical *b, int plant) {
	const int most = b->species_count % 2 ? 3 : 2;
	PlantSpecies *species = add_usual(b, SORT_SPECIES);
	const uint8_t *at = PLANTS;
	for (int i = 0; i < plant; i++) at = (const uint8_t *)memchr(at, END, sizeof PLANTS) + 1;
	int sort = SORT_SPECIES;
	void *thing = species;
	for (; *at != END; at++) {
		if (*at >= NEW) {
			sort = *at - NEW;
			thing = add_usual(sort == SORT_PETALS ? (void *)&species->flowers[species->counts[ON_FLOWERS] - 1] : species, sort);
			continue;
		}
		const int setting = *at++, is = SETTINGS[SORTS[sort].first + setting].is;
		/* An angle is in whole degrees. */
		const bool whole = is == IS_WHOLE || is >= IS_NAMED || (sort == SORT_SPECIES && setting == SPECIES_ANGLE);
		own_in(thing, sort)[setting] = whole ? *at : *at / 100.0;
	}
	species->own[SPECIES_PLANT] = plant;
	species->own[SPECIES_COLOR] = species->leaves[0].own[LEAF_COLOR] = most;
	PlantLeaf *other = add_usual(species, SORT_LEAF);
	memcpy(other->own, species->leaves[0].own, sizeof other->own);
	other->own[LEAF_SHARE] = 0.3;
	other->own[LEAF_COLOR] = 5 - most;
}

enum { LAUREL, WILLOW, OLIVE, OAK, ACANTHUS, FERN, IVY, PEONY, DAISY, POPPY, ROSE, CLEMATIS, TULIP, PARSLEY, LAVENDER };

Botanical botanical_default(void) {
	Botanical b = {0};
	for (int i = 0; i < GARDEN_OWN; i++) b.own[i] = SETTINGS[SORTS[SORT_GARDEN].first + i].usual / 100.0;
	add_plant(&b, PEONY);
	add_plant(&b, WILLOW);
	add_usual(&b, SORT_SHADOW);
	return b;
}

/* --- Colours --- */

/* The ground, the leaves, the leaves that catch the light, then the flowers and what's in them. */
enum { SET_MOST = 6 };
static const uint32_t OWN_SETS[8][SET_MOST] = {
	{0x0e2023, 0x447c67, 0x93b087, 0xe9b9a0, 0xc4513b, 0xf4e6c6}, /* Midnight garden */
	{0xefe3cc, 0x5d6b4a, 0x8c9a72, 0xb5452f, 0xdd8a63, 0x3b2a22}, /* Dyer's garden */
	{0xf6efe0, 0x2f5d50, 0x7fa07a, 0xef9a3d, 0xc9472f, 0xf7d58b}, /* Orangery */
	{0x1a162e, 0x6470a6, 0xa0a5d3, 0xd58fb4, 0xf3d9c0, 0xe5b65a}, /* Night violet */
	{0xe8eedd, 0x5f8f5a, 0xa9c47f, 0xf2a0ae, 0xe2707f, 0xf0c253}, /* Spring */
	{0x0d2f30, 0x3f907f, 0x93cdb0, 0xf3e3b8, 0xe2a24a, 0xf8f2df}, /* Verdigris */
	{0xf1e8d6, 0x6a4a34, 0xa58561, 0x8a5b3d, 0xc9a67c, 0x3a271b}, /* Herbarium */
	{0xf5f1e8, 0x23303d},                                         /* Oak gall */
};

/* How near a colour comes to the green to blue of foliage: 1 at its middle, less than 0 for a warm one. */
static double greenness_of(Rgba color) {
	const Lab lab = color_lab(color);
	return cos(atan2(lab.b, lab.a) - 190.0 / 180 * M_PI) * fmin(hypot(lab.a, lab.b) / 0.08, 1);
}

/* A colour as foliage: calmer than a flower's, and clear of the ground. */
static Rgba as_leaf(Rgba color, double ground) {
	const Lab lab = color_lab(color);
	const double by = fmin(0.115 / fmax(hypot(lab.a, lab.b), 1e-4), 1);
	return color_shown((Lab){ground < 0.55 ? fmax(lab.l, ground + 0.26) : fmin(lab.l, ground - 0.26), lab.a * by, lab.b * by});
}

/* The colours of a set that any kind takes, as plants wear them: its greenest or coolest for the leaves, its warmest for the
 * flowers and its palest for what's in them, with tones between them where it has too few. One of six already says which is
 * which, and one of two has no more to give. */
void botanical_wear(Pattern *p) {
	enum { MOST = 4 };
	const int count = p->color_count - 1;
	if (count < 2 || count > MOST) return;
	const Rgba ground = p->colors[0];
	const double own = color_lightness(ground);
	const bool is_dark = own < 0.55;
	Rgba near[MOST], palest = p->colors[1], leaves[2], flowers[MOST];
	double apart[MOST], showy[MOST];
	int greens = 0, leaf_count = 0, flower_count = 0;
	/* The nearest to the ground first. */
	for (int i = 0; i < count; i++) {
		const Rgba color = p->colors[i + 1];
		const double light = color_lightness(color), off = fabs(light - own);
		int at = i;
		for (; at > 0 && apart[at - 1] > off; at--) near[at] = near[at - 1], apart[at] = apart[at - 1];
		near[at] = color, apart[at] = off;
		if (light > color_lightness(palest)) palest = color;
		greens += greenness_of(color) > 0.1;
	}
	/* One's always left for the flowers: the one that stands out most, where they're all green. */
	const int most = greens == count ? count - 1 : greens;
	for (int i = 0, seen = 0; i < count && leaf_count < 2; i++)
		if (greenness_of(near[i]) > 0.1 && seen++ < most) leaves[leaf_count++] = near[i];
	if (!leaf_count) {
		int first = 0;
		while (first < count && apart[first] <= 0.12) first++;
		leaves[leaf_count++] = near[first < count ? first : 0];
	}
	for (int i = 0; i < count; i++) {
		const Rgba color = p->colors[i + 1];
		bool is_leaf = false;
		for (int k = 0; k < leaf_count; k++) is_leaf |= memcmp(&leaves[k], &color, sizeof color) == 0;
		if (is_leaf) continue;
		const Lab lab = color_lab(color);
		const double shows = hypot(lab.a, lab.b) * (1.4 - greenness_of(color)) + fabs(lab.l - own) * 0.1;
		int at = flower_count++;
		for (; at > 0 && showy[at - 1] < shows; at--) flowers[at] = flowers[at - 1], showy[at] = showy[at - 1];
		flowers[at] = color, showy[at] = shows;
	}
	const Rgba leaf = as_leaf(leaves[0], own), flower = flower_count ? flowers[0] : near[count - 1];
	p->colors[1] = leaf;
	p->colors[2] = leaf_count > 1 ? as_leaf(leaves[1], own) : color_mix(leaf, is_dark ? palest : ground, 0.38);
	p->colors[3] = flower;
	p->colors[4] = flower_count > 1 ? flowers[1] : color_mix(flower, is_dark ? ground : (Rgba){0x1c, 0x14, 0x10, 255}, 0.28);
	p->colors[5] = color_mix(is_dark ? palest : flower, (Rgba){0xff, 0xfa, 0xf0, 255}, is_dark ? 0.45 : 0.7);
	p->color_count = SET_MOST;
	/* How much of a mesh each takes says nothing here, and there are others now. */
	p->share_count = 0;
}

/* --- Thrown at random --- */

/* Pictures that go well together: a style, how large, and what grows in it. */
static const struct {
	uint8_t variant, low, high, count, plants[4];
} LOOKS[] = {
	{BOTANICAL_WREATH, 150, 190, 2, {OLIVE, ROSE}},
	{BOTANICAL_WREATH, 150, 190, 2, {LAUREL, PEONY}},
	{BOTANICAL_BORDER, 140, 180, 2, {WILLOW, PEONY}},
	{BOTANICAL_BORDER, 140, 180, 2, {OLIVE, CLEMATIS}},
	{BOTANICAL_PRESSED, 160, 200, 1, {POPPY}},
	{BOTANICAL_PRESSED, 150, 180, 3, {PEONY, CLEMATIS, POPPY}},
	{BOTANICAL_PRESSED, 150, 180, 3, {FERN, PEONY, TULIP}},
	{BOTANICAL_TRAILING, 130, 200, 2, {PEONY, WILLOW}},
	{BOTANICAL_TRAILING, 130, 210, 2, {ACANTHUS, CLEMATIS}},
	{BOTANICAL_TRAILING, 130, 180, 2, {ROSE, LAUREL}},
	{BOTANICAL_TRAILING, 140, 200, 2, {PEONY, FERN}},
	{BOTANICAL_TRAILING, 130, 180, 2, {CLEMATIS, OLIVE}},
	{BOTANICAL_TRAILING, 130, 190, 2, {POPPY, WILLOW}},
	{BOTANICAL_TRAILING, 130, 170, 2, {IVY, ROSE}},
	{BOTANICAL_FOLIAGE, 130, 200, 1, {LAUREL}},
	{BOTANICAL_FOLIAGE, 130, 190, 2, {LAUREL, OLIVE}},
	{BOTANICAL_FOLIAGE, 140, 200, 2, {WILLOW, LAUREL}},
	{BOTANICAL_FOLIAGE, 140, 200, 2, {ACANTHUS, OLIVE}},
	{BOTANICAL_CLIMBING, 130, 180, 2, {PEONY, CLEMATIS}},
	{BOTANICAL_CLIMBING, 130, 180, 1, {CLEMATIS}},
	{BOTANICAL_CLIMBING, 130, 180, 2, {POPPY, PEONY}},
	{BOTANICAL_SCATTERED, 120, 170, 2, {ROSE, LAVENDER}},
	{BOTANICAL_SCATTERED, 120, 180, 3, {POPPY, OLIVE, DAISY}},
	{BOTANICAL_SCATTERED, 120, 180, 2, {CLEMATIS, WILLOW}},
	{BOTANICAL_MEADOW, 120, 180, 4, {PARSLEY, POPPY, DAISY, LAVENDER}},
	{BOTANICAL_MEADOW, 120, 180, 4, {PARSLEY, TULIP, DAISY, LAVENDER}},
	{BOTANICAL_MEADOW, 130, 190, 2, {TULIP, WILLOW}},
};

void botanical_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	(void)thrown; /* none of its settings has a throw of its own */
	enum { LOOK, FULL, DEALT, LARGE, WILD, SHADE, TURN, DRAWING, THROWS };
	Botanical *b = &p->botanical;
	double t[THROWS];
	for (int i = 0; i < THROWS; i++) t[i] = rng_next(rng);
	const int look = pick_by(t[LOOK], sizeof LOOKS / sizeof *LOOKS);
	if (in_set) {
		botanical_wear(p);
	} else {
		const uint32_t *set = OWN_SETS[pick_by(t[DEALT], 8)];
		p->set = SET_ITS_OWN;
		p->color_count = 0;
		memset(p->colors, 0, sizeof p->colors);
		for (int i = 0; i < SET_MOST && set[i]; i++)
			p->colors[p->color_count++] = (Rgba){(uint8_t)(set[i] >> 16), (uint8_t)(set[i] >> 8), (uint8_t)set[i], 255};
	}
	p->variant = LOOKS[look].variant;
	p->size = js_round(LOOKS[look].low + t[LARGE] * (LOOKS[look].high - LOOKS[look].low));
	p->stray = js_round(30 + t[WILD] * 40) / 100;
	p->angle = (const int8_t[]){-30, -45, 0, 30, -90, 45}[pick_by(t[TURN], 6)];
	p->gap = 0.08;
	p->has_lines = false;
	p->line = L_SOLID;
	/* Never so few that the ground shows as a hole. */
	b->own[GARDEN_FULLNESS] = js_round(62 + t[FULL] * 28) / 100;
	b->own[GARDEN_DRAWING] = t[DRAWING] < 0.12 ? DRAWN_LINE : t[DRAWING] < 0.25 ? DRAWN_FLAT : DRAWN_SHADED;
	b->species_count = 0;
	for (int i = 0; i < LOOKS[look].count; i++) add_plant(b, LOOKS[look].plants[i]);
	const bool is_bare = p->variant == BOTANICAL_PRESSED || p->variant == BOTANICAL_WREATH || t[SHADE] < 0.35;
	b->shadows[0].own[SHADOW_STRENGTH] = is_bare ? 0 : js_round(8 + t[SHADE] * (color_lightness(p->colors[0]) < 0.5 ? 9 : 7)) / 100;
}

/* --- In links --- */

static enum LinkRead settings_from(const Members *m, int sort, void *thing);

static enum LinkRead things_from(Reader *r, const Setting *list, void *holder) {
	const int sort = list->least;
	uint8_t *count = count_in(holder, sort);
	Members item;
	char id[ID_ROOM];
	bool more;
	*count = 0;
	if (!next_is(r, '[')) return LINK_NOT;
	while (next_item(r, *count == 0, &item, id, &more)) {
		if (!more) return sort == SORT_SPECIES && !*count ? LINK_NOT : LINK_READ;
		if (*count == list->most) return LINK_NOT;
		for (int i = 0; i < *count; i++)
			if (strcmp(item_in(holder, sort, i), id) == 0) return LINK_NOT;
		char *thing = add_usual(holder, sort);
		strcpy(thing, id);
		const enum LinkRead read = settings_from(&item, sort, thing);
		if (read != LINK_READ) return read;
	}
	return LINK_NOT;
}

/* What's said of each of a thing's settings; the rest are as they are, but that a list of its own has what it usually does. */
static enum LinkRead settings_from(const Members *m, int sort, void *thing) {
	for (int i = 0; i < SORTS[sort].count; i++) {
		const Setting *setting = &SETTINGS[SORTS[sort].first + i];
		double *value = &own_in(thing, sort)[i];
		Reader r;
		if (!member(m, setting->name, &r)) {
			for (int k = 0; setting->is == IS_LIST && sort != SORT_GARDEN && k < setting->usual; k++) add_usual(thing, setting->least);
			continue;
		}
		if (setting->is == IS_LIST) {
			const enum LinkRead read = things_from(&r, setting, thing);
			if (read != LINK_READ) return read;
		} else if (setting->is == IS_ID) {
			/* One that no species can have is as good as none. */
			char id[ID_ROOM + 1];
			if (!read_string(&r, id, sizeof id) || strlen(id) >= ID_ROOM) return LINK_NOT;
			strcpy(((PlacedPlant *)thing)->species, id_is_one(id) ? id : "");
		} else if (setting->is == IS_FLAG) {
			bool is_so = false;
			if (!flag_of(m, setting->name, &is_so)) return LINK_NOT;
			*value = is_so;
		} else if (setting->is < IS_NAMED) {
			if (!number_of(m, setting->name, setting->least / 100.0, setting->most / 100.0, value) ||
				(setting->is == IS_WHOLE && *value != floor(*value)))
				return LINK_NOT;
		} else if (setting->is != NAMED_PLANT || !read_word(&r, "null")) {
			int named = 0;
			const enum LinkRead read = name_of(m, setting->name, NAMES[setting->is - IS_NAMED], setting->most / 100 + 1, &named);
			if (read != LINK_READ) return read;
			*value = named;
		}
	}
	return LINK_READ;
}

enum LinkRead botanical_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	if (!member(top, "botanical", &r)) return LINK_READ;
	return read_object(&r, &m) ? settings_from(&m, SORT_GARDEN, &p->botanical) : LINK_NOT;
}

/* In the order that Linjal's schema has them in. */
static void put_settings(Writer *w, int sort, void *thing) {
	for (int i = 0; i < SORTS[sort].count; i++) {
		const Setting *setting = &SETTINGS[SORTS[sort].first + i];
		const double value = own_in(thing, sort)[i];
		put(w, sort == SORT_GARDEN && !i ? "\"%s\":" : ",\"%s\":", setting->name);
		if (setting->is == IS_LIST) {
			for (int k = 0; k < *count_in(thing, setting->least); k++) {
				void *item = item_in(thing, setting->least, k);
				put(w, "%c{\"id\":\"%s\"", k ? ',' : '[', (char *)item);
				put_settings(w, setting->least, item);
			}
			put(w, *count_in(thing, setting->least) ? "]" : "[]");
		} else if (setting->is == IS_ID) {
			put(w, "\"%s\"", ((PlacedPlant *)thing)->species);
		} else if (setting->is == IS_FLAG) {
			put(w, value != 0 ? "true" : "false");
		} else if (setting->is < IS_NAMED) {
			put(w, "%.10g", value + 0.0);
		} else if (value < 0) {
			put(w, "null");
		} else {
			put(w, "\"%s\"", NAMES[setting->is - IS_NAMED][(int)value]);
		}
	}
	put(w, "}");
}

void botanical_put(Writer *w, const Pattern *p) {
	put(w, ",\"botanical\":{");
	put_settings(w, SORT_GARDEN, (void *)&p->botanical);
}
