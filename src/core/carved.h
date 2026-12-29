#ifndef CARVED_H
#define CARVED_H
#include "basics.h"

/* What only Carved goes by (CarvedSchema in Linjal's carved/carvedSchema.ts). */
enum CarvedLand { CARVED_WINDING, CARVED_RIBBONS, CARVED_HILLS, CARVED_CANYON, CARVED_DUNES, CARVED_BOWL, CARVED_RIPPLES, CARVED_WHIRL, CARVED_ISLANDS,
	CARVED_BLOCKS, CARVED_CRATE, CARVED_FLOWER, CARVED_DOMES };
enum PillarKind { PILLAR_ROUND, PILLAR_SQUARE, PILLAR_TRIANGLE, PILLAR_STAR, PILLAR_HEART, PILLAR_RING, PILLAR_CROSS, PILLAR_DROP, PILLAR_KINDS };
enum CarvedColoring { CARVED_BY_TURNS, CARVED_BY_HEIGHT, CARVED_BY_WALLS };
enum { MOST_PILLARS = 24 };

typedef struct {
	char id[ID_ROOM];
	int kind;
	bool is_in_front;
	double x, y, size, turn, height, color_number, ring_count;
} CarvedPillar;

typedef struct {
	bool deals_pillars; /* the seed puts some in as well */
	int coloring, pillar_count;
	double scale, winding, bunching, bunch_count, depth, depth_growth, fall_angle, spread, spread_x, spread_y, band_count, darkness, light_angle, contrast,
		rim_strength, rim_width, shadow_strength, shadow_length, top_shade, roughness, angularity, wear, wear_size, fade, sheet_margin, torn_edge,
		paper_strength, paper_size;
	Rgba shade_color, sheet_color; /* see-through if it's to go by the pattern's own */
	CarvedPillar pillars[MOST_PILLARS];
} Carved;

extern const CarvedPillar USUAL_PILLAR;

#endif
