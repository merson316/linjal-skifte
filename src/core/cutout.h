#ifndef CUTOUT_H
#define CUTOUT_H
#include <stdbool.h>

#include "crop.h"
#include "geom.h"
#include "midcentury.h"

/* Flat shapes cut out of each other, as Mid-century has them: every place has the one colour that the shapes over it and the lines
 * it's past give it, so there's nothing under another and no seam. */

typedef struct {
	Vec a, b;
	uint8_t piece, band;
} CutSide;

/* A straight line across the picture, and how far all that's past it has slid. */
typedef struct {
	Vec on, along, slide;
} CutLine;

typedef struct {
	uint8_t count, first; /* of its bands: how many, and which of all of them is the outermost */
	uint8_t part;         /* the one part of the picture it's seen in, from 1, or 0 */
	bool mixes;           /* lets what's behind it be seen */
} CutPiece;

enum { MOST_BANDS = 90, MOST_LINES = MOST_MID_CUTS + 23, CUT_ROWS = 128 };
typedef struct Cutout {
	const CutSide *sides;
	int side_count;
	double top, row; /* the rows that sides are sorted into: where the first starts, and how tall they are */
	const int *starts, *sorted;
	const CutLine *lines; /* the first of them cuts, where the ground changes too, and the others strips */
	int line_count, cut_count;
	const CutPiece *pieces; /* the one in front last */
	int piece_count;
	const uint8_t *bands, *grounds; /* the colour of each, by its number; a ground past each cut */
	const float *throws; /* for what shows where two cross: of each colour, for each band behind each piece */
	const Rgba *colors;
	int color_count;
	bool swaps, blends;
} Cutout;

static inline bool is_past(Vec on, Vec along, Vec at) { return (at.x - on.x) * -along.y + (at.y - on.y) * along.x < 0; }

/* Sorts the sides into rows: once they're where they'll be. */
void cutout_sort(Arena *arena, Cutout *cut, double h);
Cutout *cutout_seen(Arena *arena, const Cropping *to, const Cutout *cut, double h);
/* Goes across the picture at a height, and says from where on there's which colour. */
void cutout_walk(const Cutout *cut, double y, double w, void (*from)(void *held, double x, Rgba color), void *held);
/* The lines between two colours, all of it `w` by `h`. */
Polys cutout_edges(Arena *arena, const Cutout *cut, double w, double h);

#endif
