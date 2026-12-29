#ifndef FOLDED_H
#define FOLDED_H
#include "basics.h"

/* What only Folded goes by (FoldedSchema in Linjal's folded/foldedSchema.ts). */
enum FoldedStyle { FOLDED_SCREEN, FOLDED_ACCORDION, FOLDED_ROWS, FOLDED_CAROUSEL, FOLDED_SCROLL, FOLDED_BOOK, FOLDED_RIBBON, FOLDED_STAIRS, FOLDED_TOWER,
	FOLDED_VILLAGE, FOLDED_CROSSING, FOLDED_MAZE };
enum Fold { FOLD_ZIGZAG, FOLD_RING, FOLD_SPIRAL, FOLD_FAN, FOLD_WAVE, FOLD_KINDS };
enum FillingKind { FILLING_NONE, FILLING_UPRIGHTS, FILLING_LEVELS, FILLING_GRID, FILLING_DIAGONALS, FILLING_FAN, FILLING_ARCHES, FILLING_DOTS, FILLING_KINDS };
enum { MOST_SCREENS = 80, MOST_FILLINGS = 12 };

/* One strip of panels, folded and stood on end. */
typedef struct {
	char id[ID_ROOM];
	int fold;
	double x, y, width, height, panel_count, depth, overlap, unevenness, turn, climb;
} FoldedScreen;
/* What some of the panels are filled with. */
typedef struct {
	char id[ID_ROOM];
	int kind;
	double share, color_number, closeness, thickness;
} Filling;

typedef struct {
	bool deals_screens, deals_fillings; /* the style and the seed put them in: then the lists aren't there */
	int screen_count, filling_count;
	double above, perspective, folded, open_reach, solidity, tint, edge_width, fill_width, middle_strength, middle_count, taper, wear, shake, overrun,
		echo_count, echo_strength, echo_fold, echo_shift, echo_angle, misprint, washed;
	FoldedScreen screens[MOST_SCREENS];
	Filling fillings[MOST_FILLINGS];
} Folded;

extern const FoldedScreen USUAL_SCREEN;
extern const Filling USUAL_FILLING;

#endif
