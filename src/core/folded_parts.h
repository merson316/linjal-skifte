#ifndef FOLDED_PARTS_H
#define FOLDED_PARTS_H
#include "cards.h"
#include "scene_parts.h"
#include "throws.h"

enum { MOST_PANELS = 120 };

/* A panel seen from above: where its two sides stand, `y` towards you, how high it's lifted, and how long it is when it's laid flat. */
typedef struct {
	Vec from, to;
	double lift, length;
} PlanPanel;

int folded_deal(const Pattern *p, double wide, FoldedScreen *out); /* `wide` times as wide as tall */
int fillings_deal(const Pattern *p, Filling *out);
/* Every panel of a screen, round its middle and as wide as it is: how many. */
int plan_of(const FoldedScreen *screen, double seed, double folded, double time, double open_reach, PlanPanel out[MOST_PANELS]);

#endif
