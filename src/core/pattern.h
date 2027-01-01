#ifndef PATTERN_H
#define PATTERN_H
#include <stdbool.h>
#include <stdint.h>

#include "ascii.h"
#include "basics.h"
#include "botanical.h"
#include "city.h"
#include "engraving.h"
#include "blackhole.h"
#include "carved.h"
#include "flux.h"
#include "folded.h"
#include "glasslights.h"
#include "growth.h"
#include "guilloche.h"
#include "lightbars.h"
#include "oneline.h"
#include "opart.h"
#include "pixelland.h"
#include "readouts.h"
#include "figures.h"
#include "turing.h"
#include "circuit.h"
#include "coral.h"
#include "map.h"
#include "marbling.h"
#include "midcentury.h"
#include "ridgelines.h"
#include "petals.h"
#include "metro.h"
#include "sashiko.h"
#include "scanlines.h"
#include "spectrogram.h"
#include "splitcolor.h"
#include "weave.h"
#include "wireframe.h"

/* New kinds go at the end: settings are kept by these numbers. */
enum Kind {
	K_TRIANGLES, K_SHARDS, K_SPLINTERS, K_SQUARES, K_HEXAGONS, K_STRIPES, K_RAYS,
	K_WAVES, K_PEAKS, K_STEPS, K_BUBBLES, K_RINGS, K_DOTS, K_BLOBS, K_WASH,
	K_CELLS, K_CUBES, K_BRICKS, K_HERRINGBONE, K_CHEVRONS, K_QUILT, K_PENROSE,
	K_PLAID, K_SCALES, K_ARCHES, K_CONFETTI, K_CONTOURS, K_TRUCHET, K_FLOW,
	K_HEATMAP, K_DITHER, K_INDUSTRIAL, K_SASHIKO, K_RIDGELINES, K_WEAVE, K_ONE_LINE, K_OP_ART, K_CITY, K_PIXEL_LAND,
	K_GUILLOCHE, K_ENGRAVING, K_BOTANICAL, K_SPECTROGRAM, K_SCANLINES,
	K_GROWTH, K_SPLIT_COLOR, K_LIGHT_BARS, K_GLASS_LIGHTS, K_ASCII, K_READOUTS, K_FIGURES, K_TURING, K_CIRCUIT, K_CORAL, K_MAP,
	K_FLUX, K_CARVED, K_BLACK_HOLE, K_FOLDED, K_WIREFRAME, K_MARBLING, K_MID_CENTURY, K_PETALS, K_METRO, KIND_COUNT
};
#define OLD_KIND_COUNT (K_WASH + 1)
#define V13_KIND_COUNT (K_FLOW + 1) /* in Skifte 1.1 to 1.3 */
#define V15_KIND_COUNT (K_DITHER + 1) /* in Skifte 1.4 and 1.5 */
#define V16_KIND_COUNT (K_INDUSTRIAL + 1) /* in Skifte 1.6 */
#define V17_KIND_COUNT (K_SCANLINES + 1) /* in Skifte 1.7 */
#define V18_KIND_COUNT (K_MAP + 1) /* in Skifte 1.8 */
#define V20_KIND_COUNT (K_MARBLING + 1) /* in Skifte 1.9 and 2.0 */
#define ALL_KINDS (((uint64_t)2 << (KIND_COUNT - 1)) - 1) /* a bit for each */

enum Family { F_MESH, F_LAYERS, F_STREWN, F_LINES, FAMILY_COUNT };
/* What a wallpaper looks like, as people choose them; a family is how it's drawn, and the seeds go by it. */
enum Style { STYLE_SCENES, STYLE_GRAPHIC, STYLE_FABRIC, STYLE_ABSTRACT, STYLE_COUNT };
enum Coloring { C_GRADIENT, C_PALETTE, C_FACETS, C_TILED };
enum Shape { G_LINEAR, G_RADIAL, G_CONIC, G_SPIRAL };
enum Line { L_SOLID, L_DASHED, L_DOTTED };
enum Mark { M_MIXED, M_STRIP, M_CIRCLE, M_SQUARE, M_DIAMOND, M_TRIANGLE, M_HEXAGON, M_STAR, M_CROSS, M_RING,
	M_DASH, M_SPLIT, M_HALF, /* of Dither alone: as long as it's light, split where there's more to see, and halved across */
	M_PILL /* a stroke of light, of Scanlines alone: a link can't ask for one */,
	M_CHARACTER /* and a typed one, of ASCII, Readouts and Figures alone */ };
enum Ends { E_AUTO, E_ROUND, E_SQUARE, E_FLAT };
enum Side { S_CENTER, S_INSIDE, S_OUTSIDE };

/* A kind's own takes on itself, by their place in its list. */
enum { V_BANDS, V_LINES };
enum { V_RUNNING, V_STACKED, V_BASKET };
enum { V_GINGHAM, V_TARTAN };
enum { V_RINGED, V_FLAT };
enum { V_CORNERS, V_RAINBOWS, V_ROUND };
enum { V_CONTOUR_LINES, V_CONTOUR_BANDS, V_CONTOUR_MAP };
enum { V_ARCS, V_DIAGONALS, V_HALVES };
enum { V_EVEN, V_TAPERED };
enum { V_TRAILS, V_ARCS_OVER, V_ORBITS, V_STREETS };
enum { V_CLOUDS, V_ORBS, V_BALLS, V_RIPPLES, V_SPIRAL, V_MARBLE, V_RIDGES, V_SEA, V_SWEEP };
enum { V_SHEET, V_POSTER, V_PANELS, V_ICONS, V_TAPE };
enum { V_CARD_SHEET, V_SINGLE_CARD, V_CARD_STRIP, V_CARD_BOARD };
enum { V_UP, V_DOWN, V_CLASSIC }; /* the last as Skifte 1.0 had them: only its seeds give it */

#define SET_COUNT 17
#define OLD_SET_COUNT 12
#define SET_RETIRED (SET_COUNT + 3) /* Woodland, which only old seeds still give */
#define SET_LINK (SET_COUNT + 4)    /* the colours of a link that was opened */
#define SET_ITS_OWN (SET_COUNT + 8) /* colours that a kind has for itself */

/* What only a heat map goes by (HeatSchema in Linjal's schema.ts). Its lists are only in links: a
 * seed gives one ground, one lot of specks, and no places. */
enum Ground { GROUND_NONE, GROUND_BANDS, GROUND_SQUARES, GROUND_HEXAGONS };
enum Route { ROUTE_STRAIGHT, ROUTE_CURVED, ROUTE_WAVY, ROUTE_WANDERING };
typedef struct {
	char id[ID_ROOM];
	enum Ground style;
	double strength, steps, cell_size, cell_gap;
} HeatGround;
typedef struct {
	char id[ID_ROOM];
	double count, size, variation, spread, twinkle;
} HeatSpecks;
typedef struct {
	char id[ID_ROOM];
	double x, y, pull;
} Hotspot;
#define MOST_HOTSPOTS 24
typedef struct {
	char id[ID_ROOM];
	uint8_t stops[MOST_HOTSPOTS], stop_count; /* the hotspots it goes through, by their place */
	bool in_step;
	enum Route route;
	double bend, wave_count, path_count, fan, pulse_strength, pulse_count, pulse_speed, sway;
} HeatConnection;
#define MOST_CONNECTIONS 48
typedef struct {
	double path_count, bundling, linger, stray_share, reach, exposure, contrast, swell, glow_strength, glow_reach,
		pulse_strength, pulse_count;
	int ground_count, specks_count, point_count, connection_count;
	HeatGround grounds[MOST_LOTS];
	HeatSpecks specks[MOST_LOTS];
	Hotspot points[MOST_HOTSPOTS];
	HeatConnection connections[MOST_CONNECTIONS];
} Heat;

/* And what only a dither does. */
enum Method { D_BAYER2, D_BAYER4, D_BAYER8, D_DOTS, D_LINES, D_CROSSHATCH, D_NOISE, D_SMOOTH, D_CRISP };
typedef struct {
	enum Method method;
	bool inverts;
	double strength, scale, brightness, contrast, warp, edge_fade, shrink, glitch, glow_strength, glow_reach;
} Dither;

/* And what only Nu Industrial does. Its lists have one of each from a seed, and more only in links. */
enum Composition { COMPOSED_AUTO, COMPOSED_CORNER, COMPOSED_BAND, COMPOSED_CROP, COMPOSED_SPLIT, COMPOSED_ROW, COMPOSED_BLOCK,
	COMPOSED_MIDDLE, COMPOSED_STRIPE, COMPOSITIONS };
enum IconSet { ICONS_ALL, ICONS_PARTS, ICONS_MARKS, ICONS_SIGNS };
enum IconStyle { ICON_SOLID, ICON_PLATE, ICON_OUTLINE, ICON_MIXED };
enum Corners { CORNERS_SQUARE, CORNERS_CUT, CORNERS_ROUND };
enum Subject { SUBJECT_ICON, SUBJECT_NUMBER, SUBJECT_DIAL, SUBJECT_RIBS, SUBJECT_BURST, SUBJECT_NONE };
enum Guides { GUIDES_SQUARES, GUIDES_CROSSES, GUIDES_CORNERS, GUIDES_LINES, GUIDES_NONE };
typedef struct {
	char id[ID_ROOM];
	enum Subject subject;
	bool has_callouts;
	double take, size, x, y, turn, groove_depth;
} Hero; /* a mark drawn large */
typedef struct {
	char id[ID_ROOM];
	enum Guides style;
	double step, size, strength;
} Guide; /* marks that everything lines up with */
typedef struct {
	enum Composition composition;
	enum IconSet icon_set;
	enum IconStyle icon_style;
	enum Corners corner_style;
	double fullness, accent_share, mark_kinds, icon_share, code_share, gauge_share, texture_share, lettering_share,
		fine_print, corner_size;
	int hero_count, guide_count;
	Hero heroes[MOST_LOTS];
	Guide guides[MOST_LOTS];
} Industrial;

/* What Linjal's links can say of any pattern, and seeds never do: as it is when nothing is said. */
typedef struct {
	bool has_line_color;
	Rgba line_color;
	double line_opacity, gap_scale, dash_scale, dash_offset; /* 1, 1, 1, 0 */
	enum Ends ends;
	enum Side side;
	int heavy_every;     /* contours: 5 */
	double shade_strength; /* 1 */
	double color_offset, field_shift, field_reach, flow_shift; /* 0, 0, 0.25, 0 */
} Finish;
extern const Finish USUAL_FINISH;

/* Which part of a pattern shows, only from a link: nearer, turned, and moved as far as there's room, from 0 to 1.
 * All zeroes is the whole of it. */
typedef struct {
	double zoom, x, y, rotation;
} Crop;

enum { LEFT_MOTION = 1, LEFT_MARGIN = 2, LEFT_FINISH = 4 };

typedef struct {
	enum Kind kind;
	int variant;
	enum Mark mark;
	double size, stray, height, angle, line_width;
	double center_x, center_y; /* shares of the box */
	double twist, gap;
	int count;
	enum Coloring coloring;
	enum Shape shape;
	bool has_lines;
	enum Line line;
	bool old; /* dealt its colours as the first version did */
	bool sorts_shards; /* shuffles those of Splinters as Skifte did up to 1.4 */
	Rgba colors[MOST_COLORS];
	int color_count;
	uint8_t shares[MOST_COLORS]; /* how much of a mesh each colour takes, beside the others */
	int share_count;             /* as many as there are colours, or 0 if they're all alike */
	int set; /* which colour set the colours are from */
	uint8_t left_out; /* of what a link had: some of these */
	Crop crop;
	uint32_t seed;
	double swell, swell_scale; /* of Truchet's arcs, only from a link: 0 and 1 */
	Finish finish;
	union { /* what only its own kind goes by */
		Dither dither;
		Heat heat;
		Industrial industrial;
		Sashiko sashiko;
		Ridgelines ridgelines;
		Weave weave;
		OneLine one_line;
		OpArt op_art;
		City city;
		PixelLand pixel_land;
		Guilloche guilloche;
		Engraving engraving;
		Botanical botanical;
		Spectrogram spectrogram;
		Scanlines scanlines;
		Growth growth;
		SplitColor split;
		LightBars light_bars;
		GlassLights glass_lights;
		Ascii ascii;
		Readouts readouts;
		Figures figures;
		Turing turing;
		Circuit circuit;
		Coral coral;
		Map map;
		Flux flux;
		Carved carved;
		BlackHole black_hole;
		Folded folded;
		Wireframe wireframe;
		Marbling marbling;
		MidCentury mid_century;
		Petals petals;
		Metro metro;
	};
} Pattern;

typedef struct {
	int low, high;
} Span;

typedef struct {
	const char *name, *id; /* for people, and in Linjal's links */
	enum Family family;
	enum Style style;
	Span sizes, counts;
	int variant_count;
	const char *variants[18];
	int mark_count;
	enum Mark marks[8]; /* the first is its usual one */
	int since;          /* the first Skifte that has it, 14 for 1.4; 0 for those before that */
} KindInfo;

typedef struct {
	const char *name;
	int count;
	uint32_t colors[MOST_COLORS]; /* 0xrrggbb, the background first */
} ColorSet;

extern const KindInfo KINDS[KIND_COUNT];
extern const enum Kind KIND_ORDER[KIND_COUNT]; /* a family at a time, as Linjal lists them */
uint64_t kinds_of_style(enum Style style); /* a bit for each */
extern const ColorSet SETS[SET_COUNT];
extern const ColorSet WOODLAND;

/* A whole pattern at random; the same seed is the same pattern. */
Pattern pattern_random(uint32_t seed);

/* The same with everything thrown for this kind. */
Pattern pattern_random_of(uint32_t seed, enum Kind kind);

/* What a seed gave before Linjal had more kinds. */
Pattern pattern_random_old(uint32_t seed);

/* What a seed gave in Skifte 1.9 and 2.0. For a kind, if there is one. */
Pattern pattern_random_v20(uint32_t seed, const enum Kind *kind);

/* What a seed gave in Skifte 1.8. For a kind, if there is one. */
Pattern pattern_random_v18(uint32_t seed, const enum Kind *kind);

/* What a seed gave in Skifte 1.7. For a kind, if there is one. */
Pattern pattern_random_v17(uint32_t seed, const enum Kind *kind);

/* What a seed gave in Skifte 1.6. For a kind, if there is one. */
Pattern pattern_random_v16(uint32_t seed, const enum Kind *kind);

/* What a seed gave in Skifte 1.5. For a kind, if there is one. */
Pattern pattern_random_v15(uint32_t seed, const enum Kind *kind);

/* What a seed gave in Skifte 1.4. For a kind, if there is one. */
Pattern pattern_random_v14(uint32_t seed, const enum Kind *kind);

/* What a seed gave in Skifte 1.1 to 1.3. For a kind, if there is one. */
Pattern pattern_random_v13(uint32_t seed, const enum Kind *kind);

/* What a seed gave in Skifte 1.0. For a kind, if there is one. */
Pattern pattern_random_v1(uint32_t seed, const enum Kind *kind);

/* What a seed gives, in the colours of its set where its kind has some of its own for it. */
Pattern pattern_in_set(uint64_t seed);

/* A seed says above its 32 bits how many times what seeds give has changed since it was thrown, so
 * that a picture in use stays as it is. */
#define SEED_V20 ((uint64_t)1 << 32)   /* from Skifte 1.9 and 2.0 */
#define SEED_V18 ((uint64_t)2 << 32)   /* from Skifte 1.8 */
#define SEED_V17 ((uint64_t)3 << 32)   /* from Skifte 1.7 */
#define SEED_V16 ((uint64_t)4 << 32)   /* from Skifte 1.6 */
#define SEED_V15 ((uint64_t)5 << 32)   /* from Skifte 1.5 */
#define SEED_V14 ((uint64_t)6 << 32)   /* from Skifte 1.4 */
#define SEED_V13 ((uint64_t)7 << 32)   /* from Skifte 1.1 to 1.3 */
#define SEED_V1 ((uint64_t)8 << 32)    /* from Skifte 1.0 */
#define SEED_FIRST ((uint64_t)9 << 32) /* from before Linjal had more kinds */
#define SEED_CHANGES 9                 /* one more each time, and one more for each of those above */
Pattern pattern_of(uint64_t seed);
/* Only its kind, without working out the rest of it. */
enum Kind pattern_kind_of(uint64_t seed);

/* A colour's part of the whole, from 0 to 1. */
double pattern_share(const Pattern *pattern, int color);

/* Whether it's drawn in lines, rather than filled. */
bool pattern_is_lines(const Pattern *pattern);
/* Whether its filled shapes can have a line round them. */
bool pattern_takes_outlines(const Pattern *pattern);

/* A style as Linjal names it now, and whether its lines are on: its Contours have other names than
 * Skifte's, whose bands with lines over them are V_CONTOUR_MAP. */
const char *pattern_linjal_variant(const Pattern *pattern, bool *lines);

/* What its colours are called. */
const char *pattern_colors_name(const Pattern *pattern);
const char *colors_name(int set);

/* Four colours made up from a seed that go together, dark first. */
void pattern_made_up_colors(uint32_t seed, Rgba out[4]);

#endif
