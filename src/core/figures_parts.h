#ifndef FIGURES_PARTS_H
#define FIGURES_PARTS_H
#include "cards.h"

/* A figure's room: drawn round `at` as far as `reach`, from a throw and a moment of its loop, by the settings of its pattern. */
typedef struct {
	Pen *pen;
	const Figures *own;
	Vec at;
	double reach, time, seed, thin, density;
	Inks inks;
	Rng rng;
} Figure;

/* A link can ask for so many, so large and so bent, that they'd take minutes: past as many places as this, cards stay empty. */
enum { MOST_FIGURE_WORK = 4000000 };

typedef struct {
	const char *title;
	void (*draw)(Figure *f, Fact *facts); /* and two facts: what it's made of */
} FigureDrawing;
extern const FigureDrawing FIGURE_DRAWINGS[FIGURE_KINDS];

#endif
