#ifndef MIDCENTURY_PARTS_H
#define MIDCENTURY_PARTS_H
#include "geom.h"
#include "pattern.h"

/* The pieces and the cuts of a pattern in a picture so large: its own, or those the seed composes for its style. */
typedef struct {
	int piece_count, cut_count;
	MidPiece pieces[MOST_MID_PIECES];
	MidCut cuts[MOST_MID_CUTS];
} MidLaid;
void mid_century_lay(const Pattern *pattern, double w, double h, MidLaid *out);

#endif
