#ifndef SCENE_H
#define SCENE_H
#include <stdbool.h>

#include "geom.h"
#include "marbled.h"
#include "pattern.h"
#include "topology.h"

enum ItemType {
	I_FILL,      /* outlines filled with a colour as one: no seam where two meet, and one that goes round
	              * the other way is a hole */
	I_MESH_CELL, /* the same, side by side with the cells before and after it */
	I_LINE,      /* chains stroked with a colour */
	I_RADIAL,    /* a colour over everything, fading out from a place */
	I_DOTS,      /* many marks alike, in a colour */
	I_SPECKS,    /* many short lines of a colour, each with a width of its own */
	I_PIXELS,    /* squares side by side in rows, each in one of a few colours */
	I_INK,       /* a marbled sheet over everything */
	I_AREAS,     /* flat shapes cut out of each other, over everything */
};

/* How a colour is laid over what's under it: covering it, or adding light to it or taking some away. */
enum Blend { BLEND_OVER, BLEND_SCREEN, BLEND_MULTIPLY, BLEND_ADD };

enum Cap { CAP_BUTT, CAP_ROUND, CAP_SQUARE };

typedef struct {
	Vec from, to;
	double width;
} Speck;

typedef struct {
	double cell, left, top; /* how wide a square is, and where the first one starts */
	int columns, rows;
	const uint16_t *at;     /* which colour each has, a row at a time */
	const Rgba *colors;
	int color_count;
} PixelGrid;

/* Colours along a line or out from a place, as a canvas lays them: each part of the way between two
 * stops, with how much each covers. */
typedef struct {
	double offset; /* 0 to 1, in their order */
	Rgba color;    /* `a` counts */
} Stop;
typedef struct {
	bool radial;
	Vec from, to;  /* where a straight one starts and ends; the middle of a radial one is `from` */
	double radius; /* of a radial one; below 0 it goes round the middle instead, as a clock does, from where `to` lies */
	const Stop *stops;
	int count;
} Paint;

/* Specks of a colour, each its own strength: a square of them, over and over from the page's corner. */
enum { GRAIN_TILE = 256 };
typedef struct {
	double size; /* a speck, across */
	const float *strengths;
	Vec from, turned; /* where the first one is seen, and what a step across has become: a crop's */
} Grain;

typedef struct {
	enum ItemType type;
	Rgba color; /* `a` counts, but not of an I_RADIAL or an I_MESH_CELL */
	double opacity;
	Polys shape; /* of I_DOTS, that of a mark round 0, 0, if it has one of its own; of an I_LINE too, where it's been worked out what the line covers: that's filled, then */
	const Chain *chains;
	int chain_count;
	double width, dash, gap; /* dash 0 is a solid line */
	double dash_from;        /* how far into a dash and its gap a line starts */
	const Vec *widths;       /* how much of its width it has (y) so far along it (x, from 0 to 1), if that changes */
	int width_count;
	Rgba ramp[MOST_COLORS];  /* colours along an angle in place of the one, if there are any */
	int ramp_count;
	double ramp_angle;
	const Paint *paint;      /* of an I_FILL or an I_LINE, in place of its colour, if there's one */
	bool overlays;           /* an I_FILL whose paint is white: it brightens what's bright under it, as a canvas's overlay does */
	const Grain *grain;      /* of an I_FILL: it's only its specks */
	enum Cap cap;
	bool miters;             /* sharp where it turns, not round */
	bool cuts_dashes;        /* a dash that the line's end cuts short ends as others do, as on a canvas; else it's round */
	const Polys *within;     /* a line only shows inside these outlines, if there are any */
	enum Mark mark;
	double size; /* of dots, across */
	double stretch; /* how many times as tall as that a pill or a square with a shape of its own is */
	enum Blend blend; /* of pills, lines and I_FILL */
	const Vec *spots;
	const Speck *specks;
	int spot_count; /* of either */
	const PixelGrid *grid; /* of I_PIXELS */
	const Marbled *ink;    /* of I_INK, its middle at `center` */
	const struct Cutout *cut; /* of I_AREAS */
	Vec center;    /* of an I_RADIAL; and in a crop, where the first of I_PIXELS starts */
	double radius;
	Vec turned;    /* in a crop, what a step across has become: `size` and `grid` are as before it */
} Item;

/* Items drawn together as one: faded as one, and with a glow behind all of them. */
typedef struct {
	int first, count;
	double opacity;
	double glow_radius, glow_strength; /* a radius of 0 is none */
	enum Blend blend;  /* laid as one over what's under them */
	const Polys *clip; /* they only show inside this, if there is one */
	Item *glowing; /* in a crop, what glows as in a picture this much wider on every side: `beside` */
	double beside;
	int together; /* this one and those after it, so many in all, are see-through as one: `fade` is how much shows */
	double fade;
} Layer;

typedef struct {
	double w, h;
	Rgba background;
	Item *items; /* the lowest first */
	int count;
	Layer *layers; /* of some of them, in their order */
	int layer_count;
	bool crops; /* a part shown nearer */
} Scene;

/* A pattern as flat shapes, laid out in a box from 0,0 to w,h. */
Scene scene_make(Arena *arena, const Pattern *pattern, double w, double h);

#endif
