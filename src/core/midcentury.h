#ifndef MIDCENTURY_H
#define MIDCENTURY_H
#include "basics.h"

/* What only Mid-century goes by (MidCenturySchema in Linjal's midCentury/midCenturySchema.ts). */
enum MidCenturyStyle { MID_MIX, MID_ARCHES, MID_HILLS, MID_CIRCLES, MID_LEAVES, MID_PEBBLES, MID_RIBBONS, MID_TOTEM, MID_ATOMIC, MID_STYLES };
enum PieceShape { PIECE_ARCH, PIECE_DISC, PIECE_HALF, PIECE_QUARTER, PIECE_LEAF, PIECE_PEBBLE, PIECE_BOOMERANG, PIECE_STAR, PIECE_HILL, PIECE_RIBBON, PIECE_SHAPES };
enum PieceCrossing { PIECE_AUTO, PIECE_MIXES, PIECE_HIDES, PIECE_CROSSINGS };
enum { MOST_MID_PIECES = 40, MOST_MID_CUTS = 6 };

/* One large flat shape. The later in the list, the further in front. */
typedef struct {
	char id[ID_ROOM];
	int shape, crossing;
	double x, y, size, proportion, turn, bend, band_count, color_number, part_number;
} MidPiece;
/* A straight line across the picture where the colour behind changes. */
typedef struct {
	char id[ID_ROOM];
	double x, y, turn, slide, color_number;
} MidCut;

typedef struct {
	bool deals_pieces, deals_cuts; /* the style and the seed put them in: then the lists aren't there */
	bool blends, swaps_colors;
	int piece_count, cut_count;
	double scale, spread, band_count, heart, lean, band_turn, mix_share, wobble, ripple, ripple_count, swirl, strip_count, strip_slide, strip_angle, drift, sway;
	MidPiece pieces[MOST_MID_PIECES];
	MidCut cuts[MOST_MID_CUTS];
} MidCentury;

extern const MidPiece USUAL_MID_PIECE;
extern const MidCut USUAL_MID_CUT;

#endif
