#ifndef RIDGELINES_PARTS_H
#define RIDGELINES_PARTS_H
#include "scene_parts.h"

/* What the files of Ridgelines share: its land (ridgelines_land.c), its colours (ridgelines_colors.c),
 * the sky and the suns behind it (ridgelines_sky.c), and what draws them (ridgelines.c). */

static inline double clamped(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double mixed(double a, double b, double t) { return a + (b - a) * t; }
static inline double smoothly(double from, double to, double value) {
	double t = clamped((value - from) / (to - from), 0, 1);
	return t * t * (3 - 2 * t);
}
static inline double wrapped(double value, double by) { return fmod(fmod(value, by) + by, by); }
static inline double to_hundredth(double x) { return js_round(x * 100) / 100 + 0.0; }

/* How hard two colours are to tell apart: 1 for as good as one, 0 for two. */
double ridge_alikeness(Rgba a, Rgba b);

/* --- The land: lines one in front of the other, each a height for every place across --- */

/* The places across that every line is measured at. */
typedef struct {
	double *xs;
	int count; /* of the steps between them, a power of two */
	double step;
	double finest; /* the finest thing worth drawing: a finer one would only look like noise */
} Places;

typedef struct {
	double along;    /* from the farthest that's whole, 0, to the nearest, 1 */
	double shown;    /* how much of it: a line comes in at the back and goes out at the front */
	double base, rise; /* where it lies where the land is flat, and how high its peaks can be */
	double gap;      /* how far it is there to the next */
	double *heights; /* over the flat at each place, as shares of `rise` */
	double *ys;      /* and where that puts it */
	double crossing, apart; /* where the lines across it do: the middle one, and from one to the next */
} Ridge;

typedef struct {
	Places places;
	Ridge *lines; /* the farthest first */
	int count;
} Land;
Land land_make(Maker *m);

/* --- Its colours --- */

/* Not rounded until it's drawn. */
typedef struct {
	double v[3];
} Tint;

static inline Tint tint_of(Rgba c) { return (Tint){{c.r, c.g, c.b}}; }
static inline Tint tint_mix(Tint a, Tint b, double t) {
	return (Tint){{mixed(a.v[0], b.v[0], t), mixed(a.v[1], b.v[1], t), mixed(a.v[2], b.v[2], t)}};
}
Rgba tint_color(Tint tint);

#define RUN_STEPS 64
typedef struct {
	Tint steps[RUN_STEPS + 1]; /* from one end of some colours to the other */
} ColorRun;

/* What lights the slopes: from the left below 0 and from the right above it, or an orb from where it is. */
typedef struct {
	bool is_orb;
	double strength, at;
	Tint color;
} Light;

/* An orb whose light lies on flat land. */
typedef struct {
	double at, size, strength;
	Tint color;
} Shine;

typedef struct {
	const Ridgelines *r;
	const Places *places;
	Tint ground, horizon, last, lit, own;
	bool has_own, is_dark, is_filled;
	bool line_plain, land_plain; /* one colour all along */
	ColorRun all, below;         /* `below` is without the last, the peaks' */
	struct {
		double from;
		Tint color;
	} bands[MOST_LOTS]; /* the lowest first */
	Light lights[MOST_LOTS + MOST_ORBS];
	Shine shining[MOST_ORBS];
	int light_count, shining_count;
	int reach; /* how many places to each side a slope is taken over */
	double shorter;
} Looks;
Looks *looks_make(Maker *m, const Places *places);
/* What shows through a line that's only partly there: the ground, or the sky at the back. */
Tint air_at(const Looks *looks, const Ridge *line);
Tint land_color(const Looks *looks, const Ridge *line, double height);
/* At one of a line's places, with the light there on it. */
Tint lit_land_color(const Looks *looks, const Ridge *line, double at, double height);
Tint line_color(const Looks *looks, const Ridge *line, double at, double height);

/* --- What's drawn, side by side --- */

/* Straight, or a curve with a handle at each end, given from that end. */
typedef struct {
	Vec from, to, out, into;
	bool curved;
	bool starts; /* a line of its own: it doesn't go on from the one before */
	double at;   /* the place along its line that it's coloured by */
} Edge;
typedef struct {
	Edge *v;
	int count, room;
} Edges;
void edges_add(Arena *arena, Edges *edges, Edge edge);

/* What a paint is laid across: as Linjal has it, all ends of the sides, and two thirds of the handles. */
typedef struct {
	double left, top, right, bottom;
} Extent;
Extent extent_with(Extent extent, Vec at);
Extent edges_extent(const Edges *edges);

/* A side from its start, without its end, in steps. */
void edge_path(Maker *m, Path *path, const Edge *edge);
/* As chains, a new one wherever a line starts. */
void edges_chains(Maker *m, Item *item, const Edges *edges, bool closed);

static inline Rgba see_through(Rgba color, double share) {
	color.a = share < 0.999 ? (uint8_t)js_round(clamped(share, 0, 1) * 255) : 255;
	return color;
}

/* --- Behind the land --- */

bool has_sky_light(const Pattern *p); /* lit towards the horizon */
Rgba horizon_color(const Pattern *p);
void add_sky(Maker *m);
void add_orbs(Maker *m);

#endif
