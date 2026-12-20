#ifndef PATTERN_H
#define PATTERN_H
#include <stdbool.h>
#include <stdint.h>

enum Kind {
	K_TRIANGLES, K_SHARDS, K_SPLINTERS, K_SQUARES, K_HEXAGONS, K_STRIPES, K_RAYS,
	K_WAVES, K_PEAKS, K_STEPS, K_BUBBLES, K_RINGS, K_DOTS, K_BLOBS, K_WASH, KIND_COUNT
};
enum Coloring { C_GRADIENT, C_PALETTE, C_FACETS };
enum Shape { G_LINEAR, G_RADIAL, G_CONIC, G_SPIRAL };
enum Line { L_SOLID, L_DASHED, L_DOTTED };

#define SET_COUNT 12

typedef struct {
	uint8_t r, g, b, a;
} Rgba;

typedef struct {
	enum Kind kind;
	double size, stray, height, angle, line_width;
	int count;
	enum Coloring coloring;
	enum Shape shape;
	bool has_lines;
	enum Line line;
	Rgba colors[4];
	int color_count;
	int set; /* which colour set the colours are from */
	uint32_t seed;
} Pattern;

extern const char *const KIND_NAMES[KIND_COUNT];
extern const char *const SET_NAMES[SET_COUNT];
extern const uint32_t SET_COLORS[SET_COUNT][4]; /* 0xrrggbb, dark first */

/* A whole pattern at random; the same seed is the same pattern. */
Pattern pattern_random(uint32_t seed);

/* Four colours made up from a seed that go together, dark first. */
void pattern_made_up_colors(uint32_t seed, Rgba out[4]);

#endif
