#ifndef ICONS_H
#define ICONS_H
#include <stdbool.h>

#include "geom.h"
#include "lettering.h"
#include "num.h"
#include "pattern.h"

/* What Nu Industrial is drawn of: outlines, the icons made of them from a seed, and letters. */

/* A corner of an outline, with how far its curve's handles reach from it, where it has any. */
typedef struct {
	Vec at, out, into;
	bool has_out, has_into;
} Node;

typedef struct {
	Node *v;
	int n;
	bool hole; /* cut out of what's round it */
} Loop;

typedef struct {
	Loop *v;
	int n, room;
} Loops;

void loops_add(Arena *arena, Loops *loops, Loop loop);
void loops_join(Arena *arena, Loops *loops, Loops more);

Loop loop_of(Arena *arena, const Vec *corners, int count, bool hole);
Loop loop_box(Arena *arena, double x, double y, double w, double h, bool hole);
enum { CUT_TOP_LEFT = 1, CUT_TOP_RIGHT = 2, CUT_LOW_RIGHT = 4, CUT_LOW_LEFT = 8, CUT_ALL = 15 };
Loop loop_cut_box(Arena *arena, double x, double y, double w, double h, double cut, int which, bool hole);
Loop loop_round_box(Arena *arena, double x, double y, double w, double h, double radius, bool hole);
Loop loop_circle(Arena *arena, Vec at, double radius, bool hole);
/* A piece of a ring from one angle to another; with no inner radius, a slice. */
Loop loop_band(Arena *arena, Vec at, double outer, double inner, double from, double to);

/* Outlines moved to a place, resized and then turned. */
typedef struct {
	double x, y, sx, sy, turn;
} Place;
Loops loops_placed(Arena *arena, Loops loops, Place place);
/* What's filled and what's empty swapped, to cut them out of a plate. */
void loops_invert(Loops loops);

/* The outlines of a grid's filled cells, each `side` large. */
Loops loops_of_cells(Arena *arena, const bool *filled, int columns, int rows, double x, double y, double side);

/* The icon of a seed, in a square from -1 to 1, `flow` of the way round its motion. */
Loops icon_of(Arena *arena, double seed, double flow, enum IconSet set);

/* The letters used so far, each a capital 1 tall and standing on 0. */
typedef struct {
	Loops of[FONT_COUNT][LETTER_COUNT];
	bool known[FONT_COUNT][LETTER_COUNT];
} Glyphs;
/* Words from x = 0. */
Loops letters_of(Arena *arena, Glyphs *glyphs, const char *text, int font, double spacing);
double letters_width(const char *text, int font, double spacing);

#endif
