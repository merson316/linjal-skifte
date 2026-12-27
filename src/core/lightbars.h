#ifndef LIGHTBARS_H
#define LIGHTBARS_H
#include "basics.h"

/* What only Light bars go by (LightBarsSchema in Linjal's schema.ts). */
enum LightLayout { BARS_SIDE, BARS_FAN, BARS_BLOOM, BARS_NESTED, BARS_WAVE, BARS_SPIRAL, LIGHT_LAYOUTS };
enum LightShape { BARS_ANY, BARS_BAR, BARS_PETAL, BARS_CIRCLE, BARS_HOOP, BARS_ARCH, BARS_BLOCK, BARS_DIAMOND, BARS_TRIANGLE, BARS_DROP, BARS_CURVE, LIGHT_SHAPES };
enum Mixing { MIXED_AUTO, MIXED_LIGHT, MIXED_INK }; /* of Split colour too */
enum { MOST_LIGHT_ROWS = 12 };

typedef struct {
	char id[ID_ROOM];
	int layout, shape; /* enums; never BARS_ANY */
	double x, y, length, width, spread, inset, angle, count_scale, strength, color_shift, pace;
} LightRow;

typedef struct {
	bool deals_rows; /* the seed lays them out: then `rows` aren't there */
	int shape, mixing, own_count;
	double row_count, length, width, spread, brightness, color_span, slide, dark_share, side_fade, end_fade, edge_strength, grain_strength, grain_size,
		twist, climb, wave_depth, wave_count, stagger, cut_share, cut_count, cut_step, taper;
	LightRow rows[MOST_LIGHT_ROWS];
} LightBars;

extern const LightRow USUAL_LIGHT_ROW;

#endif
