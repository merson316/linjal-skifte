#ifndef GROWTH_H
#define GROWTH_H
#include "basics.h"

/* What only Growth goes by (GrowthSchema in Linjal's schema.ts). */
enum GrowthStyle { GROWTH_MIXED, GROWTH_FALLING, GROWTH_DRIFTING, GROWTH_SLANTED, GROWTH_TERRACES, GROWTH_MISTY, GROWTH_STYLES };
enum GrowsFrom { FROM_TOP, FROM_BOTTOM, FROM_LEFT, FROM_RIGHT };
enum { MOST_SHADES = 64 };

typedef struct {
	int grows_from; /* enum GrowsFrom */
	bool is_mirrored;
	double grown, bed_size, fine_beds, aside_share, slant_share, rod_amount, rod_width, calm_share, color_stray, bed_stray, flatness,
		gradient_hold, gradient_tilt, shade_count, glint_strength, glint_length;
} Growth;

#endif
