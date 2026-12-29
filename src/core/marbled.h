#ifndef MARBLED_H
#define MARBLED_H
#include "geom.h"
#include "basics.h"

/* Ink on water, as what was done to it, the last thing first: a place on the sheet is taken back through all of it to the
 * drop its ink came from (Linjal's doc/look/marbled/). Lengths are in units from the sheet's middle. */
enum { INK_DROP, INK_COMB, INK_SWIRL, INK_RIPPLE, INK_PUSH, INK_PASS_OVER, INK_BAND };

/* `n` is as Linjal packs it: which kind it is, and what that goes by. */
typedef struct {
	float n[8];
	float ready[2]; /* what every place would work out again: of a comb what its grip comes to, of a band its way */
} InkStep;

/* How blunt a stylus is and how far off the ink still feels it, in reaches, and what's taken off for it to end there. */
#define PUSH_BLUNT 0.35
#define PUSH_FELT 5.0
#define PUSH_LEFT 0.009561601930543505

typedef struct {
	const InkStep *steps;
	int count;
	double unit;       /* how long one is, on the page */
	float half[2];     /* from the middle to the sheet's right and lower edges */
	float water[3];
	bool folds[2];     /* its left half lies on its right too, and its upper on its lower */
	float slid;        /* how far strips of it have slid aside */
	int slices;
	float bleed, rim[2], relief[2], light[2], thinning, uneven[2]; /* each how strong, and how wide or large */
	int seed;
	/* With more steps than a wallpaper has time for, which only a link asks for: not in as many places, and not for each pixel. */
	bool is_long;
	int coarse; /* for how many pixels each way one stands: 1, 2 or 4 */
} Marbled;

/* The colours, 0 to 1, of rows of pixels: the first one's middle, in units, and what a step to the next and one down add.
 * The first is where a block of `coarse` ones starts. Edges, and ink drawn out as thin as a pixel, are looked at in several places. */
void marbled_rows(const Marbled *ink, Vec from, Vec across, Vec down, int width, int height, float (*out)[3]);

#endif
