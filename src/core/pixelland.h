#ifndef PIXELLAND_H
#define PIXELLAND_H
#include "basics.h"

/* What only a Pixel land goes by (PixelLandSchema in Linjal's schema.ts). A colour whose `a` is 0 and a share below 0
 * are none of its own: Linjal's null. Each of a list starts with its id. */
#define MOST_PIXEL_THINGS 40
#define MOST_PIXEL_DECKS 4 /* and falls */

enum PixelStyle { PIXEL_LAKE, PIXEL_ISLANDS, PIXEL_DESERT, PIXEL_FOREST, PIXEL_CITY, PIXEL_ALPINE, PIXEL_SHORE };
enum PixelSort { THING_SUN, THING_MOON, THING_CLOUD, THING_BIRDS, THING_PEAK, THING_ISLAND, THING_TREE, THING_HOUSE, THING_BOAT,
	THING_RANGE, THING_HILLS, THING_SHORE, THING_ROCK, THING_BANK, THING_REEDS, THING_TRUNK, THING_BRANCH, THING_UNDERGROWTH,
	THING_SORTS };
enum PixelLook { LOOKS_AUTO, LOOKS_FULL, LOOKS_CRESCENT, LOOKS_STRIPED, LOOKS_PUFFY, LOOKS_FLAT, LOOKS_ROCKY, LOOKS_ROUND, LOOKS_MESA,
	LOOKS_PINE, LOOKS_LEAFY, LOOKS_PALM, LOOKS_CACTUS, LOOKS_BARE, LOOKS_CABIN, LOOKS_LIGHTHOUSE, LOOKS_SAIL, LOOKS_ROWING, LOOKS_CANOE,
	LOOKS_LOW, LOOKS_FIR, LOOKS_TALL, LOOKS_WOODED, LOOKS_SHARP, LOOKS_SPRUCE, LOOKS_YOUNG, LOOKS_BROAD, LOOKS_HEADLAND, LOOKS_MASSIF,
	LOOKS_SLOPE, LOOKS_STONY, LOOKS_EVEN, LOOKS_CREST, LOOKS_SUMMIT, LOOKS_COUNT };
enum PixelFalls { FALL_NONE, FALL_RAIN, FALL_SNOW };
enum PixelGrid { GRID_NONE, GRID_CHECKS, GRID_FINE, GRID_SMOOTH, GRID_LINES };
/* What the land is made of, in the order of the colours of its own. */
enum PixelPaint { PAINT_ROCK, PAINT_TREE, PAINT_WATER, PAINT_GROUND, PIXEL_PAINTS };

typedef struct {
	char id[ID_ROOM];
	Rgba color;
	double amount;
} PixelFlower;

typedef struct {
	char id[ID_ROOM];
	uint8_t sort, look, flower_count; /* PixelSort and PixelLook */
	bool is_calm, is_flipped;
	Rgba color, own[PIXEL_PAINTS]; /* there's no water of its own */
	double x, y, size, count, people, moss;
	double growth, snow_cover, roughness; /* below 0 as the land */
	PixelFlower flowers[MOST_LOTS];
} PixelThing;

typedef struct {
	char id[ID_ROOM];
	int sort;
	double amount;
} PixelFall;

typedef struct {
	char id[ID_ROOM];
	double cover, layering;
} PixelDeck;

typedef struct {
	double hour, day_shift, horizon, mist, snow_cover, star_amount, growth, water_stir, clearness;
	Rgba haze, own[PIXEL_PAINTS];
	int grid, fall_count, deck_count, thing_count;
	bool deals_things;
	PixelFall falls[MOST_PIXEL_DECKS];
	PixelDeck decks[MOST_PIXEL_DECKS];
	PixelThing things[MOST_PIXEL_THINGS];
} PixelLand;

#endif
