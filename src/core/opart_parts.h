#ifndef OPART_PARTS_H
#define OPART_PARTS_H
#include "scene_parts.h"

/* What the files of Op art share: how the plane is bent, and the figure as it lies on the page. */

/* One bend of the plane, in px on the page. */
typedef struct {
	enum WarpKind kind;
	Vec at;
	double reach;
	double strength; /* a bulge's middle comes out e to this as large, a twirl's turns by it, a wave swings by it */
	double fall;     /* how it ends at its rim: 1 at an edge, as a ball does, more like a hill */
	Vec along;       /* which way a roll bends and a wave runs */
	double waves, run;
} Bend;

/* Where a place comes to lie, and what becomes of a step across from it and of one down. */
typedef struct {
	Vec at, across, down;
} Bent;

typedef struct {
	Vec low, high;
} Box;

Bent bend_place(const Bend *bends, int count, Vec at, bool back);
Vec bend_way(double degrees);
double bend_nearness(const Bend *bend, Vec at); /* 1 in its middle, 0 at its rim */
double bend_hold(const Bend *bend, Vec at);     /* the same of how much it pushes */

/* A piece of an outline: where it goes, and its curve's two handles. */
typedef struct {
	Vec to, out, into;
	bool curved;
} Piece;
typedef struct {
	Vec start;
	Piece *pieces;
	int n, room;
} Loop;

/* A part of the figure in ink. */
typedef struct {
	Loop loop, over; /* the second lies over all the first ones; with no pieces there's none */
	Vec middle;
	int turn; /* which ink it's in */
} Inked;

/* The flat sheet that a figure is on, and what's been made of it. */
typedef struct {
	Maker *m;
	const Bend *bends;
	int bend_count, turns; /* how many inks take turns */
	Vec middle;
	double cos, sin;
	Box shown; /* the part of the sheet that's in the picture */
	Loop making;
	Inked *inked;
	int count, room;
} Sheet;

#define CLOSE_ENOUGH 0.1 /* how far a curve may lie from the true one, in px */

Sheet sheet_make(Maker *m, const Bend *bends, int bend_count, int turns);
void loop_start(Sheet *s, Vec at);
void loop_add(Sheet *s, Piece piece);
bool loop_shows(const Loop *loop, Box box);
Loop loop_kept(Sheet *s); /* the one being made, to keep */
void ink_add(Sheet *s, Inked inked);

/* How the squares of a board lie: rows as wide as each other, or with more ink than ground by turns. */
typedef struct {
	double size, wide, inset;
} Board;
Board board_make(double ink_share, double size);
double board_line(const Board *board, int k);

static inline int floor_mod(int value, int by) { return (value % by + by) % by; }
static inline int floor_half(int value) { return (value - floor_mod(value, 2)) / 2; }

void ink_checks(Sheet *s);
void ink_stripes(Sheet *s);
void ink_dots(Sheet *s);
void ink_cubes(Sheet *s);
void ink_tunnels(Sheet *s);

#endif
