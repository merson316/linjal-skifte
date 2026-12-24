#ifndef ONELINE_PARTS_H
#define ONELINE_PARTS_H
#include "scene_parts.h"

/* What One line's files share: the way it goes over a grid (oneline_routes.c), where that lies on the page
 * (oneline_course.c), a line whose width changes as an outline (oneline_outline.c), and what's drawn of it
 * all (oneline.c). */

static inline double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
static inline Vec lerp_vec(Vec a, Vec b, double t) { return (Vec){lerp(a.x, b.x, t), lerp(a.y, b.y, t)}; }
static inline double distance(Vec a, Vec b) { return hypot(a.x - b.x, a.y - b.y); }
/* What's left after dividing, never below 0. */
static inline double mod(double x, double by) { return fmod(fmod(x, by) + by, by); }

/* --- The way over the grid --- */

/* A square the line comes by: its middle, the grid's corner being at 0,0, and its side. */
typedef struct {
	double x, y, size;
} Square;

typedef struct {
	Square *v;
	int n;
	bool closed; /* the last is beside the first, so the line comes back round */
} Route;

/* How many squares go across and down a box for ones about `size` large. */
void route_grid(int style, double width, double height, double size, double count, int *columns, int *rows);
Route route_make(Arena *arena, int style, int columns, int rows, double seed, double stray, double count, bool runs_down);

/* A route made twice as fine wherever `is_finer` says so, `depth` times over: still one line that comes by
 * every square once. False if that's more than `most` squares. */
typedef bool (*IsFiner)(void *context, Square square, int level);
bool route_refine(Arena *arena, Route *route, int depth, IsFiner is_finer, void *context, double seed, int most);

/* --- Where it lies --- */

typedef struct {
	Vec p[4];
} Curve;

Vec curve_at(const Curve *curve, double t);
Curve curve_part(const Curve *curve, double from, double to);
bool curve_is_straight(const Curve *curve);

typedef struct {
	double min_x, min_y, max_x, max_y;
} Box;

/* A piece of the line as it lies on the page. */
typedef struct {
	Curve curve;
	double length, from; /* and how far along the whole line it starts */
	double rooms[3];     /* from one line to the next where it starts, halfway and where it ends */
	Vec places[2];       /* where it starts and ends before anything bends it: what's in the picture is there */
	bool is_straight, starts_sharp;
} Piece;

typedef struct Amount Amount;

typedef struct {
	Piece *pieces;
	int count;
	double length;
	bool closed;
	double square;     /* the side of one in the coarse grid */
	double room_share; /* how much of the room its pieces say is there both ways, where it isn't measured */
	double finest;     /* how much smaller than `square` the smallest it comes by is */
	Box box;           /* what it fills: the picture, less the ground left bare round it */
	Amount *amounts;   /* of each of the pattern's shapes */
} Course;

/* All that isn't kept in it is made in an arena of the caller's too, so that's best one of its own. */
Course course_make(Arena *arena, const Pattern *pattern, double w, double h);
double room_at(const Piece *piece, double t);
/* How much a place on the page is in one of the pattern's shapes, from 0 to 1. */
double amount_at(const Course *course, int focus, Vec at);
Vec way_at(const Piece *piece, double t); /* which way it goes there, 1 long */

double smooth_step(double t);

/* --- A line whose width changes --- */

typedef struct {
	const Curve *curves;
	const double *shares; /* of its width: one where each curve starts, and one where the last ends */
	int count;
	bool closed;
	double dash, gap, dash_from; /* as an Item has them: none for a whole line */
} Strand;

/* Its outline, `half` wide to either side where it has all of its width. */
void add_strand(Maker *m, Arena *scratch, Item *item, const Strand *strand, double half, enum Cap cap, bool miters);

#endif
