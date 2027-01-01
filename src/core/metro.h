#ifndef METRO_H
#define METRO_H
#include "basics.h"

/* A map of lines that run together, part and meet, as Linjal's Metro. */

enum { METRO_INTERCHANGE, METRO_TRUNK, METRO_ORBITAL, METRO_CORRIDOR, METRO_GRID, METRO_SIXTY, METRO_CALM, METRO_STYLES };
enum { RUN_SOLID, RUN_HOLLOW, RUN_STRIPED, RUN_DASHED };
enum { STOP_TICK, STOP_DOT, STOP_RING, STOP_BAR };
enum { MET_RING, MET_JOINED, MET_CAPSULE };
enum { MOST_METRO_RIVERS = 6, MOST_METRO_HUBS = 16, MOST_METRO_LINES = 24, MOST_TOGETHER = 6 };

typedef struct {
	char id[ID_ROOM];
	double x, y, angle, width, bend; /* a place it goes through and its width are shares of the picture */
} MetroRiver;

/* A place where lines meet, and a line through some of those, that someone put there. */
typedef struct {
	char id[ID_ROOM];
	double x, y, size;
	bool is_labelled;
} MetroHub;
typedef struct {
	char id[ID_ROOM];
	uint8_t hubs[MOST_METRO_HUBS]; /* by their places in the list */
	int hub_count, style;          /* 0 for what its place gives it, and then one more than RUN_SOLID and so on */
	double width;
	Rgba color;                    /* see-through for what its place gives it */
	bool is_loop;
} MetroLine;

typedef struct {
	double line_width, most_together, bundle_gap, togetherness, straightness, corner_rounding, ends_inside, loop_count;
	double styled_share, station_share, station_size, interchange_size, name_share, name_size;
	double train_share, train_length, train_rounds, drawn, glow, bulge, melt, slip, unravel, relief;
	double river_strength, zone_count, zone_stops, zone_variety, zone_strength;
	int line_style, crossings, station_mark, interchange_mark, name_turn, zone_shape;
	int river_count, hub_count, line_count;
	bool deals_hubs; /* laid out by the style, whatever `hubs` has */
	MetroRiver rivers[MOST_METRO_RIVERS];
	MetroHub hubs[MOST_METRO_HUBS];
	MetroLine lines[MOST_METRO_LINES];
} Metro;

#endif
