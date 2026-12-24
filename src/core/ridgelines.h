#ifndef RIDGELINES_H
#define RIDGELINES_H
#include "basics.h"

/* What only Ridgelines goes by (RidgelinesSchema in Linjal's schema.ts): how its land lies, how it's
 * seen, and what it's drawn with. A seed gives a landform or none, up to three orbs, and one each of the rest. */
enum LandStyle { LAND_MASSIF, LAND_RANGE, LAND_ISLANDS, LAND_DUNES, LAND_CRATER, LAND_VALLEY };
enum LandformShape { LANDFORM_MOUNTAIN, LANDFORM_CRATER };
enum OrbStyle { ORB_FULL, ORB_FADING, ORB_RING, ORB_LINES };
enum HiddenLines { HIDDEN_CUT, HIDDEN_COVERED, HIDDEN_SHOWN };
enum LandColors { LAND_BY_LINE, LAND_BY_HEIGHT, LAND_BY_PEAKS, LAND_IN_ONE };
enum LandFill { LAND_UNFILLED, LAND_FLAT, LAND_IN_MIST };

typedef struct {
	char id[ID_ROOM];
	enum LandformShape shape;
	double x, y, height, width;
	bool is_placed; /* by someone: only Linjal's throws go by it */
} Landform;           /* a peak, or below 0 a valley, where it's put on the land */
#define MOST_LANDFORMS 12

typedef struct {
	char id[ID_ROOM];
	enum OrbStyle style;
	double angle, size, x, y, tone, fill_opacity, separation, halo, shine, slope_light;
	bool is_placed;
} Orb; /* a sun, a moon or a planet */
#define MOST_ORBS 12

typedef struct {
	char id[ID_ROOM];
	double from, tone;
} PeakBand; /* a colour that the land has from some height up */

typedef struct {
	char id[ID_ROOM];
	double strength, tint, tone;
} SideLight; /* from the left below 0, and from the right above it */

typedef struct {
	double spread, land_shift, likeness, sharpness, tremble, depth, winding, horizon_curve, room_above, room_below,
		room_beside, width_growth, cross_line_count, peak_line, haze, sky_light, glow_strength, glow_reach;
	enum HiddenLines hidden_lines;
	enum LandColors colors_by;
	enum LandFill land_fill;
	int landform_count, band_count, light_count, orb_count;
	Landform landforms[MOST_LANDFORMS];
	PeakBand peak_bands[MOST_LOTS];
	SideLight lights[MOST_LOTS];
	Orb orbs[MOST_ORBS]; /* the farthest first */
} Ridgelines;

#endif
