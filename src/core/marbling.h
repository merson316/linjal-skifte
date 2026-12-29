#ifndef MARBLING_H
#define MARBLING_H
#include "turing.h"

/* What only Marbling goes by (MarblingSchema in Linjal's marbling/marblingSchema.ts). */
enum { NONPAREIL, BOUQUET, COMBED, FEATHERS, MARBLED_CHEVRONS, CURLS, STONES, RINGS_ON_WATER, AGATE, FLAMES, MARBLED_WAVES, WHIRL, HEARTS, BLOOMS, STORM, STIRRED,
	VEINED, STRATA, MARBLING_STYLES };
enum { DROPS_AUTO, DROPS_SCATTERED, DROPS_GRID, DROPS_ROWS, DROPS_BANDS, DROPS_RINGS, DROPS_RING, DROP_LAYOUTS };
enum { TOUCH_SWIRL, TOUCH_STROKE, TOUCH_COMB, TOUCH_DROP, TOUCH_BLOOM, TOUCH_RIPPLE, TOUCH_KINDS };
enum { MOST_TOUCHES = 32 };

/* One thing done to the ink by hand, after all that the style does. */
typedef struct {
	char id[ID_ROOM];
	int kind;
	double x, y, size, strength, angle, parts, color_shift, unrest;
} InkTouch;

typedef struct {
	int layout, mirror, touch_count; /* the mirror is one of Turing's */
	double progress, variation, ring_count, bare_share, hollow_share, pull, comb_gap, grip, comb_sway, cross_pull, swirl_count, swirl_size, swirl_turn,
		stroke_count, stroke_width, stir, stir_length, speck_count, speck_size, speck_spread, bleed, rim_strength, rim_width, relief, relief_width,
		light_angle, thinning, unevenness, patch_size, fold_strength, fold_count, sliced, slice_count, grain_strength;
	InkTouch touches[MOST_TOUCHES];
} Marbling;

extern const InkTouch USUAL_TOUCH;

#endif
