#ifndef CITY_H
#define CITY_H
#include "basics.h"

/* What only an Isometric city goes by (CitySchema in Linjal's schema.ts). */
enum CityStyle { CITY_METROPOLIS, CITY_BLOCKS, CITY_OLD_TOWN };

/* Something put on its plan, which it's laid out round. */
enum CityPlaceKind { PLACE_CENTER, PLACE_TOWER, PLACE_PARK, PLACE_LAKE };
enum CityTop { TOP_SPIRE, TOP_CROWN, TOP_DOME, TOP_STEPS };
typedef struct {
	char id[ID_ROOM];
	uint8_t kind, top;
	uint8_t style; /* what's built round a center: 0 as in the rest of the city, or a CityStyle and 1 */
	bool is_placed;
	double x, y, height, reach;
} CityPlace;

/* What it has several sorts of: trees, what goes by, lights and clouds. */
enum CityList { CITY_TREES, CITY_TRAFFIC, CITY_LIGHTS, CITY_CLOUDS, CITY_LISTS };
enum { TREE_ROUND, TREE_POINTED, TREE_TALL };
enum { GOES_CARS, GOES_BUSES, GOES_BOATS };
enum { LIGHT_WINDOWS, LIGHT_LAMPS, LIGHT_BEACONS };
#define MOST_CITY_SORTS 12 /* of any of them */
typedef struct {
	char id[ID_ROOM];
	uint8_t kind;
	bool is_placed, has_color;
	Rgba color;
	double amount, size; /* a size is only for trees and clouds */
} CitySort;
typedef struct {
	int count;
	CitySort at[MOST_CITY_SORTS];
} CitySorts;

/* Colours of their own for some of its buildings. */
enum { COVERS_ALL, COVERS_WALLS, COVERS_ROOFS };
#define MOST_SET_COLORS 6
typedef struct {
	char id[ID_ROOM], place_id[ID_ROOM]; /* the place whose buildings have them, or "" for all over the city */
	uint8_t covers, color_count;
	bool is_placed;
	Rgba colors[MOST_SET_COLORS];
	double share;
} CityColors;

#define MOST_CITY_PLACES 24
#define MOST_CITY_SETS 12
typedef struct {
	double fullness, block_size, street_width, tilt, detail, greenery, hour, shadow_strength, contrast;
	bool by_quarter; /* coloured by the quarter they're in, not by how tall they are */
	int place_count, set_count;
	CityPlace places[MOST_CITY_PLACES];
	CitySorts sorts[CITY_LISTS];
	CityColors sets[MOST_CITY_SETS];
} City;

#endif
