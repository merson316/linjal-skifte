#ifndef METRO_PARTS_H
#define METRO_PARTS_H
#include "circuit_parts.h"

/* A Metro laid out: where its lines meet, which way each takes, which lies beside which, and where they stop. */

/* A place of the lattice. Places are told by whole numbers, so nothing hangs on a last digit. */
typedef struct {
	int c, r;
} Node;
typedef struct {
	Node *v;
	int n;
} Nodes;

#define HAIR 1e-6
#define UNIT 1000.0 /* a step, in the whole numbers that say how far apart places are */
enum { MOST_ENDS = 2, MOST_HERE = MOST_TOGETHER * 2, MOST_WAYS_BY = 4 };

typedef struct {
	Node at;
	bool is_placed;
	uint32_t ids; /* a bit for each that someone placed here */
} MetHub;

typedef struct {
	char id[ID_ROOM];
	Node stops[MOST_METRO_HUBS + MOST_ENDS];
	int8_t hub_of[MOST_METRO_HUBS + MOST_ENDS]; /* the hub each stop is, or -1 */
	int8_t hubs[MOST_METRO_HUBS];
	int stop_count, hub_count;
	bool is_loop, is_own, ends_inside[2];
	Nodes course; /* the way it takes, if that's known beforehand */
} LinePlan;

/* A line that has found its way: one step from each place to the next, and a loop ends where it began. */
typedef struct {
	LinePlan plan;
	Nodes places;
	int *ways, *tracks, *together; /* of each step: which way, on which track, and how many lines lie on that */
	double *slots;                 /* and how far it lies to the right of the track's middle, going its way, in lines */
} Running;

/* Lines that lie one way, from the leftmost to the rightmost. */
typedef struct {
	int line;
	double slot;
} Slot;
typedef struct {
	int way, n;
	Slot slots[MOST_HERE];
} TrackHere;
typedef struct {
	TrackHere here;
	Node from;
	int steps[MOST_TOGETHER]; /* which of its steps each line is on, and whether it goes the way the track does, by `senses` */
	int8_t senses[MOST_TOGETHER];
} MetroTrack;

typedef struct {
	Node at;
	bool is_met; /* or lines end there */
	int track_count, line_count;
	TrackHere tracks[MOST_WAYS_BY]; /* the one that most lie on first */
	int lines[MOST_HERE * MOST_WAYS_BY];
} Station;

typedef struct {
	Vec at;
	const TrackHere *here;
} MetroStop;

typedef struct {
	Maker *m;
	const Metro *own;
	const Lattice *lattice;
	int ways, half, columns, rows, half_columns, half_rows, many, count;
	double step, seed;
	Vec middle, turn;  /* as a cosine and a sine */
	Vec headings[8];   /* which way each step goes in px */
	MetHub hubs[MOST_METRO_HUBS];
	int hub_count;
	LinePlan *plans;
	Running *lines;
	MetroTrack *tracks;
	int *track_at;     /* by the place it's read from and its way: one more than its number, or 0 */
	Node *made;        /* interchanges where lines have to change sides */
	Station *stations;
	MetroStop *stops;
	int plan_count, line_count, track_count, made_count, station_count, stop_count;
	double unravel, pitch, room_pitch, width; /* how far it is from one line to the next, also where room is made for them, and how wide one is */
} Rails;

Vec rail_at(const Rails *o, double c, double r);
Vec rail_heading(const Rails *o, Node at, int way); /* as `headings` has it, to the last digit there */
Node rail_near(const Rails *o, Vec at);
bool rail_inside(const Rails *o, Node at, double within);
Vec rail_units(const Rails *o, Node at);
Node rail_of_units(const Rails *o, Vec at);
int rails_between(const Rails *o, Node a, Node b);
static inline int rail_index(const Rails *o, Node at) { return at.r * o->columns + at.c; }
static inline Node rail_node(const Rails *o, int at) { return (Node){at % o->columns, at / o->columns}; }
static inline int around(int value, int by) { return (value % by + by) % by; }
int rail_way(const Rails *o, Node from, Node to);

void rails_lay(Rails *o);      /* the lattice and its hubs */
void rails_plan(Rails *o);     /* which hubs each line goes through */
void rails_route(Rails *o);    /* the way it takes */
void rails_bundle(Rails *o);   /* which lies beside which, and the stations */
void rails_stop(Rails *o);     /* and the other stops */
int tracks_by(const Rails *o, Node at, TrackHere out[MOST_WAYS_BY]);
/* Where a line lies in px, with so much from one line to the next. */
void rail_course(const Rails *o, const Running *line, double pitch, Path *out);
static inline double eased(double share) {
	const double t = between(share, 0, 1);
	return t * t * (3 - 2 * t);
}
static inline Vec moved_by(Vec at, Vec way, double by) { return (Vec){at.x + way.x * by, at.y + way.y * by}; }
static inline Vec rail_right(const Rails *o, int way) { return (Vec){-o->headings[way].y, o->headings[way].x}; } /* of a step */
double rail_wider(const Rails *o, Vec at); /* how much further apart lines are there, in the widths between them */
double rail_hub_size(const Rails *o, Node at);
Path *rail_lines(const Rails *o, double pitch); /* all of them, going on past the picture's edge where they leave it */

/* What lies under the lines, and the names beside them. */
void rails_river(const Rails *o, int index, Path *out);
Path *rails_zones(const Rails *o); /* the innermost first */
Vec rails_middle(const Rails *o);  /* of its hubs */
enum { NAME_ROOM = 24 };
typedef struct {
	char text[NAME_ROOM];
	Vec middle, half, at; /* `at` is where its station is */
	double rank;
	const Station *station;
	const TrackHere *here;
} MetroName;
MetroName *rails_names(const Rails *o, double size, int *count);
int tick_side(const Rails *o, int line, int way); /* which side of its line a stop's tick is on */

#endif
