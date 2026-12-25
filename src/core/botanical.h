#ifndef BOTANICAL_H
#define BOTANICAL_H
#include "basics.h"

/* What only a Botanical goes by (BotanicalSchema in Linjal's schema.ts): what grows in it, species by species, plants
 * that someone put in their place, and the leaves behind it all. */
enum BotanicalStyle { BOTANICAL_TRAILING, BOTANICAL_FOLIAGE, BOTANICAL_CLIMBING, BOTANICAL_SCATTERED, BOTANICAL_MEADOW,
	BOTANICAL_WREATH, BOTANICAL_BORDER, BOTANICAL_PRESSED, BOTANICAL_STYLES };

/* Everything here is an id and settings by number, each list of them in the order of a table in botanical_own.c, so links
 * and named plants are read and written in one way. A place is taken by a list too, where Linjal has one in between. */
enum { LEAF_SHARE, LEAF_FORM, LEAF_SCALE, LEAF_WIDTH, LEAF_BELLY, LEAF_TIP, LEAF_PARTS, LEAF_DEPTH, LEAF_SHARPNESS, LEAF_TEETH,
	LEAF_ARCH, LEAF_FOLD, LEAF_COLOR, LEAF_SHADE_COLOR, LEAF_BACK_COLOR, LEAF_OWN };
enum { PETAL_FORM, PETAL_COUNT, PETAL_REACH, PETAL_WIDTH, PETAL_TURN, PETAL_COLOR, PETAL_FOOT_COLOR, PETAL_FOOT_REACH, PETAL_OWN };
enum { FLOWER_SHARE, FLOWER_FORM, FLOWER_SCALE, FLOWER_TILT, FLOWER_CUP, FLOWER_CLOSED, FLOWER_PETALS, FLOWER_HEART,
	FLOWER_HEART_COLOR, FLOWER_STAMENS, FLOWER_OWN };
enum { BERRY_SHARE, BERRY_FORM, BERRY_SCALE, BERRY_COUNT, BERRY_COLOR, BERRY_OWN };
enum { TENDRIL_SHARE, TENDRIL_SCALE, TENDRIL_TURNS, TENDRIL_COLOR, TENDRIL_OWN };
enum { SPECIES_PLANT, SPECIES_SHARE, SPECIES_ORDER, SPECIES_SPACING, SPECIES_ANGLE, SPECIES_ARCH, SPECIES_THICKNESS, SPECIES_COLOR,
	SPECIES_LISTS, SPECIES_OWN = SPECIES_LISTS + 4 };
enum { PLANT_SPECIES, PLANT_X, PLANT_Y, PLANT_TIP_X, PLANT_TIP_Y, PLANT_ARCH, PLANT_SCALE, PLANT_IS_PLACED, PLANT_OWN };
enum { SHADOW_STRENGTH, SHADOW_SCALE, SHADOW_FULLNESS, SHADOW_OWN };
enum { GARDEN_SPECIES, GARDEN_PLANTS, GARDEN_SHADOWS, GARDEN_FULLNESS, GARDEN_OVERLAP, GARDEN_DRAWING, GARDEN_DETAIL, GARDEN_BREEZE,
	GARDEN_GROWTH, GARDEN_OWN };

enum { LEAF_BLADE, LEAF_LOBED, LEAF_PALM, LEAF_FROND };
enum { PETAL_ROUND, PETAL_POINTED, PETAL_NOTCHED, PETAL_FRILLED, PETAL_NARROW };
enum { FLOWER_OPEN, FLOWER_CUPPED, FLOWER_SPIKE, FLOWER_UMBEL };
enum { BERRY_ROUND, BERRY_BUD, BERRY_SEED };
enum { LEAVES_ALTERNATE, LEAVES_OPPOSITE, LEAVES_WHORLED };
enum { DRAWN_FLAT, DRAWN_SHADED, DRAWN_LINE };

/* What a species has some of, in the order they're in links. */
enum { ON_LEAVES, ON_FLOWERS, ON_BERRIES, ON_TENDRILS, ON_STEMS };
enum { MOST_SPECIES = 8, MOST_ON_STEM = 6, MOST_PETALS = 8, MOST_PLANTS = 24, MOST_SHADOWS = 4 };

typedef struct {
	char id[ID_ROOM];
	double own[LEAF_OWN];
} PlantLeaf;
typedef struct {
	char id[ID_ROOM];
	double own[PETAL_OWN];
} PetalRing;
typedef struct {
	char id[ID_ROOM];
	uint8_t petal_count;
	double own[FLOWER_OWN];
	PetalRing petals[MOST_PETALS];
} PlantFlower;
typedef struct {
	char id[ID_ROOM];
	double own[BERRY_OWN];
} PlantBerries;
typedef struct {
	char id[ID_ROOM];
	double own[TENDRIL_OWN];
} PlantTendrils;
typedef struct {
	char id[ID_ROOM];
	uint8_t counts[ON_STEMS];
	double own[SPECIES_OWN];
	PlantLeaf leaves[MOST_ON_STEM];
	PlantFlower flowers[MOST_ON_STEM];
	PlantBerries berries[MOST_ON_STEM];
	PlantTendrils tendrils[MOST_ON_STEM];
} PlantSpecies;
typedef struct {
	char id[ID_ROOM], species[ID_ROOM]; /* the id of the one it's of */
	double own[PLANT_OWN];
} PlacedPlant;
typedef struct {
	char id[ID_ROOM];
	double own[SHADOW_OWN];
} PlantShadow;

typedef struct {
	uint8_t species_count, plant_count, shadow_count;
	double own[GARDEN_OWN];
	PlantSpecies species[MOST_SPECIES];
	PlacedPlant plants[MOST_PLANTS];
	PlantShadow shadows[MOST_SHADOWS];
} Botanical;

#endif
