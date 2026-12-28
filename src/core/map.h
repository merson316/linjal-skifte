#ifndef MAP_H
#define MAP_H
#include "turing.h"

/* What only Map goes by (MapSchema in Linjal's schema.ts). */
enum { MAP_HIKING, MAP_MILITARY, MAP_FLIGHT, MAP_SEA, MAP_ORIENTEERING, MAP_ATLAS, MAP_GEOLOGY, MAP_SKI, MAP_OLD_WORLD, MAP_WEATHER, MAP_SURVEY, MAP_RELIEF,
	MAP_CUT_PAPER, MAP_LASER_SCAN, MAP_RECON, MAP_MOON, MAP_STYLES };
enum { GROUND_AUTO, GROUND_HILLS, GROUND_MOUNTAINS, GROUND_PLAINS, GROUND_CANYON, GROUND_COAST, GROUND_ISLANDS, GROUND_ISLAND, GROUND_VOLCANO, GROUND_CRATERS };
enum { LETTERING_AUTO, LETTERING_PLAIN, LETTERING_SERIF, LETTERING_ITALIC, LETTERING_TYPED };
enum { MAP_HILL, MAP_VOLCANO_PIECE, MAP_CRATER, MAP_TOWN, MAP_AIRFIELD, MAP_FLAG, MAP_CROSS, MAP_TARGET, MAP_ZONE, MAP_COMPASS };
/* How much there is of each part, 1 being as much as the style has. */
enum { MAP_SHADING, MAP_HEIGHT_COLORS, MAP_WOODS, MAP_RIVERS, MAP_TOWNS, MAP_ROADS, MAP_RAILWAYS, MAP_SYMBOLS, MAP_OVERPRINT, MAP_NAMES, MAP_GRID, MAP_TRAVELERS,
	MAP_SHARES };
enum { MOST_MAP_PIECES = 24 };

typedef struct {
	char id[ID_ROOM];
	int kind;
	double x, y, size, height;
} MapPiece;

typedef struct {
	int land, lettering, mirror, piece_count; /* the mirror is one of Turing's */
	double rain, roughness, sea_level, terraces, swirl, lift, shares[MAP_SHARES], letter_size, grid_spacing, climb, clouds, folds, misprint;
	bool has_frame;
	MapPiece pieces[MOST_MAP_PIECES];
} Map;

/* What a style draws its map with when nothing is turned up or down. */
typedef struct {
	uint8_t land, lettering;
	uint8_t shares[MAP_SHARES]; /* in hundredths */
	uint8_t count, line_tenths, heavy_every, climb;
	bool has_no_lines;
} MapLook;
extern const MapLook MAP_LOOKS[MAP_STYLES];

#endif
