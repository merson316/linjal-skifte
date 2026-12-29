#ifndef CARVED_PARTS_H
#define CARVED_PARTS_H
#include "cards.h"
#include "scene_parts.h"
#include "throws.h"

/* What Carved's files share. */

/* Smooth hills between -1 and 1 or so: a few waves that cross, each swaying in place. */
enum { CARVED_WAVES = 7, MOST_LUMPS = 10 };
typedef struct {
	struct {
		double kx, ky, at;
	} waves[CARVED_WAVES];
} Hills;

/* A land by what was thrown for it. Places are shares of the picture's shorter side, from its middle. */
typedef struct {
	int style, count;
	double time, scale, winds; /* the time goes round once from 0 to 1, and how far it's wound about */
	Vec half, at;              /* half the picture's sides; and where its middle lies */
	double cos, sin, often, start, much, other;
	Hills hills, more, first, second;
	struct {
		Vec at, size;
		double off;
	} lumps[MOST_LUMPS];
} Land;
Land carved_land(int style, double seed, double time, Vec half, double winding, double scale);
double carved_height(const Land *land, double x, double y);

/* A pillar, and its outlines as shares of the picture's shorter side. A second one is a hole. */
enum { MOST_ROUND = 144 };
typedef struct {
	const CarvedPillar *of;
	Vec spots[2][MOST_ROUND];
	int counts[2], count;
} Pillar;
int carved_deal(double seed, CarvedPillar *out); /* what the seed puts in: most often one round thing, sometimes a few, or nothing */
Pillar carved_pillar(const CarvedPillar *of, double angularity);

#endif
