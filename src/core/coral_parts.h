#ifndef CORAL_PARTS_H
#define CORAL_PARTS_H
#include "coral.h"
#include "scene_parts.h"

/* What coral.c and coral_growth.c share. */

typedef struct {
	Vec *spots; /* where its points start out, going round */
	int n, owner;
	bool is_hole;
} CoralLoop;

/* Lines at one moment: where every point is, and where each line's points start, and past the last. */
typedef struct {
	double *xs, *ys;
	int *starts;
} CoralStage;

typedef struct {
	const Coral *own;
	int grows; /* one of GROWS_ */
	bool is_floor;
	CoralLoop *loops;
	int loop_count, middle_count, stone_count, most; /* the most points there can be */
	Vec *middles; /* where each coral started */
	struct {
		Vec at;
		double radius;
	} stones[MOST_CORAL_PIECES];
	double apart, unit; /* how far lines keep apart */
	Vec least, past;    /* where they stay */
	Vec heart, up;      /* the picture's middle, and which way is up on it */
	Noise patches, soil, flows[2];
	int symmetry;       /* how many times the one coral repeats itself on its way round `middle` */
	Vec middle;
	int seed;
} CoralBed;

/* The cosine and sine of a share of a turn, rounded to what every browser agrees on. */
Vec coral_turn(double share);

/* The lines at some ages from 0, as they start out, to 1, as far as they'll grow: the youngest first. */
CoralStage *coral_ages(Arena *arena, const CoralBed *bed, const double *ages, int count);

#endif
