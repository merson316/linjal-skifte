#ifndef GLASSLIGHTS_H
#define GLASSLIGHTS_H
#include "basics.h"

/* What only Glass lights goes by (GlassLightsSchema in Linjal's schema.ts). */
enum GlassLayout { GLASS_LOOSE, GLASS_HORIZON, GLASS_PLANET, GLASS_NESTED, GLASS_FROTH, GLASS_STRING };
enum GlassShape { GLASS_BUBBLE, GLASS_TRIANGLE, GLASS_SQUARE, GLASS_STAR, GLASS_FLOWER, GLASS_HEART, GLASS_DROP, GLASS_BLOB, GLASS_SHAPES,
	GLASS_MIXED = GLASS_SHAPES };
enum { MOST_GLASS_PIECES = 24, MOST_GLASS_ECHOES = 8 };

typedef struct {
	char id[ID_ROOM];
	int shape; /* 0 is the pattern's own, and the others are one more than they are */
	double x, y, size, strength, rim, film, turn, angle, color_shift, pace;
} GlassPiece;

typedef struct {
	bool deals_pieces; /* the seed places them: then `pieces` aren't there */
	int shape, mixing, piece_count;
	double turn, scale, brightness, rim_width, lit_share, split, film_bands, film, echo_count, echo_strength, lopsided, glow, spark_amount,
		haze_strength, squash, corner_count, angularity, wobble_count, wobble_depth, swirl, trail_count, trail_step, drift, grain_strength, grain_size;
	GlassPiece pieces[MOST_GLASS_PIECES];
} GlassLights;

extern const GlassPiece USUAL_GLASS_PIECE;

#endif
