#ifndef FLUX_PARTS_H
#define FLUX_PARTS_H
#include "cards.h"
#include "throws.h"

int flux_deal(uint32_t seed, int variant, FluxPart parts[MOST_FLUX_PARTS]); /* the parts a seed puts in: how many */

/* How far through a loop it is, from 0 to 1. */
static inline double in_loop(const Pattern *p) { return p->finish.flow_shift - floor(p->finish.flow_shift); }

/* One line of light, before the screen it's seen on has worn it. */
typedef struct {
	Rgba color;
	double level, width, wear, fade; /* how bright from 0 to 1, how wide in finest lines, how worn next to the rest, and what's left at its end */
	bool is_soft;                    /* it comes up from nothing at its start and goes down to it at its end */
	const Room *window;
} Ray;

/* What a part is drawn in. */
typedef struct {
	Maker *m;
	double short_side, time, density, thin;
	void *to;
	void (*shine)(void *to, Path *spots, const Ray *ray);
} FluxRoom;
void flux_part_rays(const FluxRoom *room, const FluxPart *part, int index, const Room *window);

#endif
