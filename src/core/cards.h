#ifndef CARDS_H
#define CARDS_H
#include "ascii_parts.h"

enum { MOST_DEALT = 100 }; /* a link can ask for more cards, too small to see */
#define CHARACTER_WIDTH 0.6 /* of its height */

/* What the patterns made of cards share, Readouts and Figures: the pen they draw with, as Linjal's patternPen.ts, and where their
 * cards lie, their inks, their frames and what bends what's drawn on them, as its patternCards.ts. */

typedef struct {
	double x, y, width, height;
} Room;

/* All that's alike and drawn after the same area: one thing to draw. */
typedef struct {
	enum { GATHERED_LINES, GATHERED_AREA, GATHERED_DOTS } what;
	int areas, how;
	Rgba color;
	double size, dash, gap; /* how wide a line, or how large a dot or a character */
	char letter;       /* with GLYPH_BOLD in `how` */
	Chain *chains;
	int chain_count, chain_room;
	Path spots;
	Polys outlines;
	Rgba rim; /* of a line round an area */
	const Paint *paint; /* of an area, in place of its colour */
	double turn; /* of type, in degrees */
} Gathered;

typedef struct {
	Gathered *v;
	int n, room;
} Gatherings;

/* What it does to every place on its way: a hand's tremor, steps, a winding, a swelling, and strips that have slid aside. */
typedef struct {
	double wobble, stepped, twist, bulge, sliced, slice_count;
} Bends;
enum { MOST_SLICES = 40 };
typedef struct {
	Bends by;
	Vec middle;
	double reach, step;
	struct {
		double often, cos, sin, from, across, down;
	} shakes[5];
	double slices[MOST_SLICES];
} Bend;

/* Paper that's been turned round a place, and drawn on larger or smaller. */
typedef struct {
	Vec middle;
	double cos, sin, scale;
} Turned;

typedef struct {
	Maker *m;
	Gatherings drawn, halos, typed;
	int areas;
	const Room *window; /* where drawing is let through, if not everywhere */
	const Bend *bend;
	Vec (*melt)(const void *melted, Vec at); /* in place of the bend, if there is one */
	const void *melted;
	const Turned *turned; /* if it is: all but type */
	double slack;         /* how far past a whole number of pieces a bent line still has that many */
	double dash, gap;     /* of lines, in widths, if they're not to be as long as each other */
	bool draws_squares;   /* dots are */
	bool is_mute;       /* writes nothing */
	enum Blend blend;   /* how all it draws is mixed with what's under it, but for what's PEN_OVER */
	double stretched;   /* how long and thin what's drawn was, all added up */
	double work; /* how many places it has drawn through, bent ones and all */
	Path laid, bent, run;
	Arena *scratch;     /* for lines whose width changes */
} Pen;

/* The marks an instrument makes go by how many times longer than it's wide it is. Only a link that means harm comes to this many. */
enum { MOST_STRETCHED = 6000 };
enum { PEN_CLOSED = 1, PEN_ROUND = 2, PEN_GLOWS = 4, GLYPH_BOLD = 8, PEN_SQUARES = 16, PEN_SMOOTH = 32, PEN_OWN = 64, PEN_OVER = 128, PEN_FACE = 256 };
enum { TO_LEFT, TO_MIDDLE, TO_RIGHT }; /* where type starts, stands round or ends */

void pen_line(Pen *pen, const Vec *spots, int count, Rgba color, double width, double dash, int how);
void pen_line_into(Pen *pen, Gathered *into, const Vec *spots, int count, bool closed); /* what's left of it in the pen's window */
void pen_area(Pen *pen, Rgba color); /* the outlines after it are its own */
void pen_outline(Pen *pen, const Vec *spots, int count);
void pen_hole(Pen *pen, const Vec *spots, int count); /* in what's round it */
void pen_two(Pen *pen, double x1, double y1, double x2, double y2, Rgba color, double width); /* a straight line */
void pen_dot(Pen *pen, Vec at, double share, Rgba color, double most, int steps);
void pen_dots(Pen *pen, Rgba color, double most, int steps); /* their place in the order, before there are any */
void pen_text(Pen *pen, const char *words, Vec at, Rgba color, double size, int align, bool is_bold, bool is_live);
/* What Map asks for besides: curved through its places, as wide at each as its share says, or in the pattern's own style (PEN_OWN). It's not
 * bent, and dashes and gaps are in widths. */
typedef struct {
	Rgba color;
	double width, dash, gap;
	const double *shares;
	int how;
} PenLine;
void pen_curve(Pen *pen, const Vec *spots, int count, const PenLine *as);
void pen_rimmed_area(Pen *pen, Rgba color, Rgba rim, double width); /* with a line round it, if that has a width */
void pen_curved_outline(Pen *pen, const Vec *spots, int count, bool is_hole);
typedef struct {
	Rgba color, halo; /* no halo if that's see-through */
	double size, spacing, turn; /* the room between letters is in sizes, and the turn in degrees, round where they're put */
	int align, face;
	bool is_bold;
} PenType;
void pen_ready(Pen *pen, const PenType *as, const char *letters); /* their place in the order, before there are any */
void pen_type(Pen *pen, const char *words, Vec at, const PenType *as);
double type_width(const char *words, double size, int face, double spacing);
bool line_in_room(Vec a, Vec b, const Room *w, double *from, double *to); /* the part of a straight line inside it, as shares of the way along: false for none */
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

/* What's counted or measured off a drawing. A format that starts with ! is of something that changes as it moves. */
__attribute__((format(printf, 3, 4))) void say(Fact *fact, const char *label, const char *format, ...);

enum { LAID_SHEET, LAID_STRIP, LAID_BOARD };
/* Where cards are, as shares of a picture that's `aspect` times as wide as it's tall. There has to be room for one more than `count`. */
void lay_places(Room *places, int count, int layout, double aspect, double seed);
int cards_dealt(const Pattern *p); /* how many there are, if they're dealt */
/* A card with `place` for its middle and its size. Dealt ones stand a whole gap from the picture's edge, and others half of one. */
Room card_room(const Maker *m, Room place, double gap, bool is_dealt);
void draw_card_ground(Pen *pen, const Room *room, Rgba color);
Room room_inside(Room room, double by);
int letters_in(double room, double size);

double contrast_of(Rgba one, Rgba other); /* how well one colour can be read on another, from 1 to 21 */
Inks inks_of(const Pattern *p, int ground, double color_shift);
Inks inks_faded(Inks inks, double left); /* as they'd be left behind, `left` of the way still there */
void draw_frame(Pen *pen, const Room *room, int style, const Inks *inks, double thin, double unit);
bool bend_make(Bend *bend, Bends by, const Room *box, double seed, double thin); /* false if it's as it was */

#endif
