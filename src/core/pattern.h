#ifndef PATTERN_H
#define PATTERN_H
#include <stdbool.h>
#include <stdint.h>

/* New kinds go at the end: settings are kept by these numbers. */
enum Kind {
	K_TRIANGLES, K_SHARDS, K_SPLINTERS, K_SQUARES, K_HEXAGONS, K_STRIPES, K_RAYS,
	K_WAVES, K_PEAKS, K_STEPS, K_BUBBLES, K_RINGS, K_DOTS, K_BLOBS, K_WASH,
	K_CELLS, K_CUBES, K_BRICKS, K_HERRINGBONE, K_CHEVRONS, K_QUILT, K_PENROSE,
	K_PLAID, K_SCALES, K_ARCHES, K_CONFETTI, K_CONTOURS, K_TRUCHET, K_FLOW, KIND_COUNT
};
#define OLD_KIND_COUNT (K_WASH + 1)

enum Family { F_MESH, F_LAYERS, F_STREWN, F_LINES, FAMILY_COUNT };
enum Coloring { C_GRADIENT, C_PALETTE, C_FACETS, C_TILED };
enum Shape { G_LINEAR, G_RADIAL, G_CONIC, G_SPIRAL };
enum Line { L_SOLID, L_DASHED, L_DOTTED };
enum Mark { M_MIXED, M_STRIP, M_CIRCLE, M_SQUARE, M_DIAMOND, M_TRIANGLE, M_HEXAGON, M_STAR, M_CROSS };

/* A kind's own takes on itself, by their place in its list. */
enum { V_BANDS, V_LINES };
enum { V_RUNNING, V_STACKED, V_BASKET };
enum { V_GINGHAM, V_TARTAN };
enum { V_RINGED, V_FLAT };
enum { V_CORNERS, V_RAINBOWS, V_ROUND };
enum { V_CONTOUR_LINES, V_CONTOUR_BANDS, V_CONTOUR_MAP };
enum { V_ARCS, V_DIAGONALS, V_HALVES };
enum { V_EVEN, V_TAPERED };

#define SET_COUNT 17
#define OLD_SET_COUNT 12
#define SET_RETIRED (SET_COUNT + 3) /* Woodland, which only old seeds still give */
#define MOST_COLORS 5

typedef struct {
	uint8_t r, g, b, a;
} Rgba;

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
	Rgba colors[MOST_COLORS];
	int color_count;
	int set; /* which colour set the colours are from */
	uint32_t seed;
} Pattern;

typedef struct {
	int low, high;
} Span;

typedef struct {
	const char *name, *id; /* for people, and in Linjal's links */
	enum Family family;
	Span sizes, counts;
	int variant_count;
	const char *variants[3];
	int mark_count;
	enum Mark marks[7]; /* the first is its usual one */
} KindInfo;

typedef struct {
	const char *name;
	int count;
	uint32_t colors[MOST_COLORS]; /* 0xrrggbb, the background first */
} ColorSet;

extern const KindInfo KINDS[KIND_COUNT];
extern const enum Kind KIND_ORDER[KIND_COUNT]; /* a family at a time, as Linjal lists them */
extern const ColorSet SETS[SET_COUNT];
extern const ColorSet WOODLAND;

/* A whole pattern at random; the same seed is the same pattern. */
Pattern pattern_random(uint32_t seed);

/* The same with everything thrown for this kind. */
Pattern pattern_random_of(uint32_t seed, enum Kind kind);

/* What a seed gave before Linjal had more kinds. */
Pattern pattern_random_old(uint32_t seed);

/* A seed as it's kept: with this bit it's one from before. */
#define SEED_OLD ((uint64_t)1 << 32)
Pattern pattern_of(uint64_t seed);

/* Whether it's drawn in lines, rather than filled. */
bool pattern_is_lines(const Pattern *pattern);
/* Whether its filled shapes can have a line round them. */
bool pattern_takes_outlines(const Pattern *pattern);

/* Four colours made up from a seed that go together, dark first. */
void pattern_made_up_colors(uint32_t seed, Rgba out[4]);

#endif
