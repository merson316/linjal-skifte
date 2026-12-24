#ifndef SASHIKO_PARTS_H
#define SASHIKO_PARTS_H
#include "scene_parts.h"

/* What Sashiko is made of. Only for sashiko.c, sashiko_cloth.c and sashiko_motifs.c. */

/* A line of a motif from one place where lines meet or turn to the next: straight, or along a curve
 * given closely. Lengths are in motif sizes. */
typedef struct {
	Vec *spots;
	int n;
	int part; /* which of the motif's sorts of line it is */
} MotifLine;

typedef struct {
	Vec u, v; /* the two steps from one repeat to the next */
	MotifLine *lines;
	int count;
	bool one_stitch; /* every line is one stitch */
} Motif;
/* `which` is a style of Sashiko's; the seed deals only Steps. */
Motif motif_of(Arena *arena, int which, uint32_t seed);

/* A number from 0 to 1 for a few whole ones, the same every time: one stitch's own throw. */
double noise_of(uint32_t a, uint32_t b, uint32_t c, uint32_t d);
/* One of a list has its throws this far on for each it counts from the first, by its id. */
enum { THROWS_APART = 100 };

/* A side of an outline: a place on it, which way is in, and how far in what's sewn has to stay. */
typedef struct {
	Vec on, inward;
	double room;
} Edge;
typedef struct {
	double low, high; /* shares of a line */
} Stretch;
static inline double apart(Vec a, Vec b) { return hypot(a.x - b.x, a.y - b.y); }
static inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
static inline double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline Vec between(Vec a, Vec b, double t) { return (Vec){lerp(a.x, b.x, t), lerp(a.y, b.y, t)}; }
Vec outline_middle(Poly outline); /* of the box round it */
/* The side from one place to another of an outline with this middle; false if it's no longer than nothing. */
bool edge_of(Vec from, Vec to, Vec middle, Edge *edge);
/* All of them, with no room: how many. */
int edges_of(Poly outline, Edge *edges);
/* What a stretch of a straight line has inside edges; false if that's nothing. */
bool inside_of(Vec from, Vec to, const Edge *edges, int count, Stretch *kept);
/* A straight line as far as it's inside the picture, in place. */
bool inside_box(const Maker *m, Vec *from, Vec *to);

/* A piece of cloth: a patch of the pieced cloth, or a mend sewn on over it. */
typedef struct {
	int index; /* which it was made as: what's thrown for it goes by this */
	Poly outline;
	bool is_mend;
	int layer; /* the patches at 0, and each lot of mends over the one before */
	int motif, motif_place;
	double motif_scale, motif_turn;
	int cloth_color, shade_step;
	bool striped[MOST_LOTS];
	double fray_length;
	int threads[MOST_COLORS], thread_count; /* the colours that read as thread on it */
} Piece;
enum { MOST_PATCHES = 60, MOST_MENDS = 60 * MOST_LOTS, MOST_PIECES = MOST_PATCHES + MOST_MENDS };
/* The line two pieces were cut apart along, and the later of the two. */
typedef struct {
	Vec from, to;
	int piece;
} Seam;
typedef struct {
	Piece *pieces;
	Seam *seams;
	int count, seam_count;
} Cloth;
Cloth cloth_cut(Maker *m);
/* All that's drawn of it but for its first colour. */
void add_cloth(Maker *m, const Cloth *cloth, double size, double thread);

/* Lines gathered to be one item: thousands of them, to a thousandth. */
typedef struct {
	Vec from, to, out, into; /* the last two only if it's bent */
	bool bent;
	int sixths; /* of its thread's width that it's wide, or 0 if it's as wide as that */
} Line;
typedef struct {
	Line *v;
	int n, room;
} Lines;
Line *gather_line(Maker *m, Lines *lines, Vec from, Vec to);
double to_thousandth(double x);
Item *add_straight(Maker *m, const Lines *lines, Rgba color, double width, enum Cap cap);

/* A colour as see-through as Linjal writes it down. */
static inline Rgba with_alpha(Rgba c, double alpha) {
	c.a = (uint8_t)js_round(clamp(alpha, 0, 1) * 255);
	return c;
}

#endif
