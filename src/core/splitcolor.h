#ifndef SPLITCOLOR_H
#define SPLITCOLOR_H
#include "basics.h"

/* What only Split colour goes by (SplitSchema in Linjal's schema.ts). */
enum SplitStyle { SPLIT_SCRIBBLE, SPLIT_HATCHING, SPLIT_ZIGZAG, SPLIT_LOOPS, SPLIT_MESH };
enum SplitKind { SPLIT_ANY, SPLIT_RING, SPLIT_KNOT, SPLIT_BALL, SPLIT_SHELL, SPLIT_SPRING, SPLIT_VASE, SPLIT_GOBLET, SPLIT_PAWN, SPLIT_CLOTH, SPLIT_CUBE,
	SPLIT_GEM, SPLIT_CRYSTAL, SPLIT_COLUMN, SPLIT_PYRAMID, SPLIT_DISC, SPLIT_DONUT, SPLIT_CRESCENT, SPLIT_HEART, SPLIT_STAR, SPLIT_FLOWER, SPLIT_DROP,
	SPLIT_ARCH, SPLIT_PERSON, SPLIT_LETTER, SPLIT_KINDS };
enum { MOST_SPLIT_FIGURES = 16 };

typedef struct {
	char id[ID_ROOM];
	int figure; /* enum SplitKind, never SPLIT_ANY */
	int letter; /* from A to Z, then from 0 to 9 */
	double x, y, size, turn, tilt, angle, line_scale, pace;
} SplitFigure;

typedef struct {
	bool deals_figures, shows_far_side; /* the seed deals them: then `figures` aren't there */
	int subject, mixing, own_count;     /* enums SplitKind and Mixing */
	double figure_count, finer_by, smaller_by, distance, angle, twist, fan, line_angle, line_bend, angularity, corner_count, wring, ripple_depth,
		ripple_count, slip_distance, slip_count, turn_lag, crowding, raggedness, loose_share, loose_angle, loose_reach, loose_gather, piece_length,
		piece_spin, piece_loss;
	SplitFigure figures[MOST_SPLIT_FIGURES];
} SplitColor;

extern const SplitFigure USUAL_SPLIT_FIGURE;

#endif
