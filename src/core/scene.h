#ifndef SCENE_H
#define SCENE_H
#include <stdbool.h>

#include "geom.h"
#include "pattern.h"
#include "topology.h"

enum ItemType {
	I_FILL,      /* outlines filled with a colour */
	I_MESH_CELL, /* the same, side by side with the cells before and after it */
	I_LINE,      /* chains stroked with a colour */
	I_RADIAL,    /* a colour over everything, fading out from a place */
};

typedef struct {
	enum ItemType type;
	Rgba color;
	double opacity;
	Polys shape;
	const Chain *chains;
	int chain_count;
	double width, dash, gap; /* dash 0 is a solid line */
	bool round_cap;
	Vec center;
	double radius;
} Item;

typedef struct {
	double w, h;
	Rgba background;
	Item *items; /* the lowest first */
	int count;
} Scene;

/* A pattern as flat shapes, laid out in a box from 0,0 to w,h. */
Scene scene_make(Arena *arena, const Pattern *pattern, double w, double h);

#endif
