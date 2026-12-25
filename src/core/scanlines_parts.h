#ifndef SCANLINES_PARTS_H
#define SCANLINES_PARTS_H
#include <stddef.h>

#include "scene_parts.h"

/* What the files of Scanlines share: a picture as a screen gets it, not shapes but light, one row after the other, each a
 * run of pixels. Lengths are in rows both ways, so a circle is a circle. */

typedef struct {
	int rows, pixels; /* a row has */
	double width, pixel; /* of the screen, and of a pixel */
	bool is_fine; /* pixels as fine as the screen's own cells: an edge then covers a part of one */
	Vec low, high; /* the part that's looked at: there are a few more rows and cells round it */
	float *covered; /* one row, all zero but while something is laid */
} ScreenView;

ScreenPicture scanlines_picture(void); /* one of which nothing is said */
/* What a seed puts on the screen of a style: how many. */
#define MOST_DEALT 3
int scanlines_deal(const Pattern *p, ScreenPicture dealt[MOST_DEALT]);

/* Lays one picture into the light, which has a row after row for each of its channels. */
typedef struct {
	double turn; /* how far everything has flowed */
	double seed;
	const double *shares; /* how much of each channel it's in */
	Vec offset; /* how far from its place, in shares of the screen */
} Laying;
void lay_picture(Arena *arena, float *const *light, int channels, const ScreenView *view, const ScreenPicture *picture, Laying how);

static inline double held(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double between(double a, double b, double t) { return a + (b - a) * t; }
static inline double turned(double x, double by) { return fmod(fmod(x, by) + by, by); } /* never below 0 */

#endif
