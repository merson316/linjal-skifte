#ifndef READOUTS_PARTS_H
#define READOUTS_PARTS_H
#include "ascii_parts.h"

enum { MOST_DEALT = 100 }; /* a link can ask for more cards, too small to see */
#define CHARACTER_WIDTH 0.6 /* of its height */

/* The pen that Readouts draws with, as Linjal's patternPen.ts, and the instruments it draws. */

typedef struct {
	double x, y, width, height;
} Room;

/* All that's alike and drawn after the same area: one thing to draw. */
typedef struct {
	enum { GATHERED_LINES, GATHERED_AREA, GATHERED_DOTS } what;
	int areas, how;
	Rgba color;
	double size, dash; /* how wide a line, or how large a dot or a character */
	char letter;       /* with GLYPH_BOLD in `how` */
	Chain *chains;
	int chain_count, chain_room;
	Path spots;
	Polys outlines;
} Gathered;

typedef struct {
	Gathered *v;
	int n, room;
} Gatherings;

/* What it does to every place on its way: a hand's tremor, steps, a winding and a swelling. */
typedef struct {
	const Readouts *own;
	Vec middle;
	double reach, step;
	struct {
		double often, cos, sin, from, across, down;
	} shakes[5];
} Bend;

typedef struct {
	Maker *m;
	Gatherings drawn, typed;
	int areas;
	const Room *window; /* where drawing is let through, if not everywhere */
	const Bend *bend;
	bool is_mute;       /* writes nothing */
	double stretched;   /* how long and thin what's drawn was, all added up */
	Path bent, run;
} Pen;

/* The marks an instrument makes go by how many times longer than it's wide it is. Only a link that means harm comes to this many. */
enum { MOST_STRETCHED = 6000 };
enum { PEN_CLOSED = 1, PEN_ROUND = 2, PEN_GLOWS = 4, GLYPH_BOLD = 8 };
enum { TO_LEFT, TO_MIDDLE, TO_RIGHT }; /* where type starts, stands round or ends */

void pen_line(Pen *pen, const Vec *spots, int count, Rgba color, double width, double dash, int how);
void pen_area(Pen *pen, Rgba color); /* the outlines after it are its own */
void pen_outline(Pen *pen, const Vec *spots, int count);
void pen_dot(Pen *pen, Vec at, double share, Rgba color, double most, int steps);
void pen_dots(Pen *pen, Rgba color, double most, int steps); /* their place in the order, before there are any */
void pen_text(Pen *pen, const char *words, Vec at, Rgba color, double size, int align, bool is_bold, bool is_live);
void pen_end(Pen *pen, double glow, double glow_radius);     /* and it's all in the scene */

/* A circle, or part of one: how many places. With `pieces` 0 as many as it needs, up to 160. */
int arc_of(Vec *out, Vec at, double rx, double ry, double from, double to, int pieces);

typedef struct {
	Rgba ground, ink, mid, faint, accent, tint;
} Inks;

typedef struct {
	const char *label;
	char value[16];
	bool is_live;
} Fact;

typedef struct {
	Pen *pen;
	Room box;
	double time, seed, detail, accent_share, thin, type;
	bool has_words;
	Inks inks;
	Rng rng;
} Sheet;

typedef struct {
	const char *title, *code;
	bool is_round;
	void (*draw)(Sheet *s, Fact *facts);
} Drawing;
extern const Drawing DRAWINGS[INSTRUMENTS];

/* What it reads: three facts. */
void instrument_draw(int instrument, Sheet sheet, Fact *facts);

#endif
