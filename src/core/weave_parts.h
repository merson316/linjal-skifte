#ifndef WEAVE_PARTS_H
#define WEAVE_PARTS_H
#include "num.h"
#include "scene_parts.h"

/* Only for Weave's own files. */

/* Makes a pattern whose settings are thrown one of the cloths, canes and ribbons a random weave can be. */
void weave_look(Pattern *p, Rng *rng, bool in_set);

/* Which strand is on top wherever two cross, as far as it repeats. */
typedef struct {
	int columns, rows;
	const bool *warp_over; /* a row after the other */
} Draft;

Draft weave_draft(Arena *arena, enum WeaveStyle style, const WeaveDraft *settings);
/* One that nobody drew, made as cloth is on a loom. */
Draft weave_random_draft(Arena *arena, Rng *rng);
/* A draft as rows of a draft of one's own, in whole repeats. */
void weave_rows_of(const Draft *draft, WeaveDraft *settings);

/* A stretch of a strand on top of those it crosses, in strands: where it starts and how many it goes over. */
typedef struct {
	int from, length;
} Float;
/* Those of a strand over a repeat, each whole; `out` has room for as many as the repeat is long. */
int weave_floats(const bool *over, int step, int repeat, bool wanted, Float *out);

/* A float along its strand from the middle, and those as long as it at even steps after it. */
typedef struct {
	double from, length, period, count; /* of which there may be no end, both ways */
} Run;

typedef struct {
	int index; /* counted from the middle of the picture */
	double offset, width;
	Rgba color;
	bool turns; /* into its next colour, between these places */
	Rgba next;
	double next_from, next_to;
	const Run *floats; /* where it's on top */
	int float_count;
	bool has_finish; /* not spun as the rest are */
	WeaveSpun finish;
} Strand;

/* Strands that run one way. */
typedef struct {
	Vec along, across;
	Strand *strands;
	int count, sort;   /* it goes by the warp's settings at 0, else by the weft's */
	double step, unit; /* from one strand it crosses to the next, on average, and what lengths in strands go by */
	double lap;        /* how much of a gap a float reaches across */
	double from, to;   /* past the picture's edges */
	double desktop_px; /* what a pixel of a desktop's picture comes to in this one */
} Lay;

/* What's drawn, the lowest first: a lay's strands whole, or its floats over what crossed them. */
typedef struct {
	int lay;
	bool floats;
} Pass;

#define MOST_LAYS 4
typedef struct {
	Lay lays[MOST_LAYS];
	Pass passes[2 * MOST_LAYS];
	int lay_count, pass_count;
} Cloth;

Cloth weave_cloth(Arena *arena, const Pattern *p, double w, double h);

/* Where a lay is in the picture: which way it runs, and how far it reaches from the middle. */
typedef struct {
	Vec along, across;
	double along_reach, across_reach;
} Way;
Way weave_way(double w, double h, double degrees);

static inline double remainder_of(double x, double by) { return fmod(fmod(x, by) + by, by); } /* never below 0 */
static inline double held(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }

/* What each number that a strand is thrown is for, so none repeats another. */
enum { SALT_COLOR = 1, SALT_WIDTH = 11, SALT_PLACE = 21, SALT_STREAK = 31, SALT_TURN = 41, SALT_STREAK_AT = 51, SALT_FIBER = 71,
	SALT_FINISH = 91 };
/* A number from 0 to 1 that belongs to one strand. */
static inline double of_strand(uint32_t seed, int salt, int index) {
	Rng rng = {seed * 73856093u ^ (uint32_t)index * 19349663u ^ (uint32_t)salt * 83492791u};
	return rng_next(&rng);
}

#endif
