#ifndef BOTANICAL_PARTS_H
#define BOTANICAL_PARTS_H
#include "oneline_parts.h"

#define PI (TAU / 2)

/* What a Botanical's files share: the room its plants find (botanical_room.c), what grows there (botanical_garden.c, laid out
 * by its style in botanical_styles.c), how it stands at a moment (botanical_moves.c), the outlines it's drawn with
 * (botanical_leaves.c), its flowers (botanical_flowers.c), the rest of its things (botanical_things.c), and the sheets all
 * of that comes to (botanical.c). */

typedef struct {
	Vec *v;
	int n;
} Places;

/* Less than this between two decides nothing, so it's the first of two alike that's taken, and not the one a last digit favours. */
#define HAIR 1e-6

/* A list with room for one more, moved if it has to be. */
void *room_for(Arena *arena, void *list, int count, int *room, size_t each);

/* --- Room --- */

typedef struct {
	Vec at;
	double r, cover; /* how much of it presses, and how far all that's drawn there reaches */
} Round;

/* A round that stands in a room. Things have their number for owner; stems have -1 and down, and which of their places it is. */
typedef struct {
	Vec at;
	double r, cover;
	int owner, spot;
} Stood;

typedef struct {
	Arena *arena;
	double w, h, bucket, pad, most;
	bool goes_round;
	/* How far it is from the middle of each small square to anything. */
	double *bare, across, down;
	int columns, rows;
	/* What stands in each larger square, in the order it came. */
	int *heads, *tails, wide, high, margin;
	struct Node {
		int stood, next;
	} *nodes;
	Stood *stood;
	int node_count, node_room, stood_count, stood_room;
} Room;

typedef double (*Allowed)(void *context, Vec at); /* how much room there is at a place, whatever stands near */
Room room_make(Arena *arena, double w, double h, double scale, bool goes_round, Allowed allowed, void *context);
void room_add(Room *room, Round round, int owner, int spot);
Vec room_barest(const Room *room, double *reach);
void room_close(Room *room, Vec at, double reach); /* leaves a place be: whatever was tried there didn't fit */

/* Goes by every round that may come nearer to a place than `reach`. */
typedef struct {
	const Room *room;
	Vec at, by; /* where it looks, and how that was moved from the place that was asked for */
	int i, j, to_i, from_j, to_j, node;
} Near;
Near room_near(const Room *room, Vec at, double reach);
const Stood *near_next(Near *near, double *off); /* and how far its rim is */

/* The ways that take something to each of its copies that shows, on a picture that goes round its own edges. */
typedef struct {
	int from_i, to_i, from_j, to_j;
} Copies;
Copies copies_shown(double w, double h, Box bounds, double pad);

/* --- What grows --- */

typedef struct Stem Stem;
struct Stem {
	Places spots;
	const PlantSpecies *species;
	double width, taper; /* where it starts, in px, and its end as a share of that */
	Stem *parent;
	int parent_spot, number;
	bool is_endless; /* it goes on into its own copy, so it has no root to bend from */
	double from, to; /* when it starts to grow and when it's done, in steps of its own */
	int entry;       /* the spot it grows from, for one that goes round */
	double scale;    /* how large what's on it is */
	double shrink;   /* how small the leaves at its end are */
};

/* How a leaf lies: flat, seen edge on, curled round, or with an edge folded over. */
enum { LIES_FLAT, LIES_ON_EDGE, LIES_CURLED, LIES_FOLDED };

/* How a flower happens to be. */
typedef struct {
	double view; /* how far it's turned from us: 0 is full face, a quarter turn from the side */
	double cup;  /* how far its petals stand up round its heart: 0 lies flat, 1 is all but closed, 2 a tall cup */
	double held; /* how much of the green leaves under it there is to be seen */
	bool is_bud;
} FlowerLook;

enum { MOST_ROUNDS = 8, MOST_THROWS = 12 };
typedef struct {
	int sort; /* which list of its species it's from: ON_LEAVES and so on */
	const Stem *stem;
	int spot;       /* which of the stem's it sits at */
	double heading; /* which way it goes */
	int layer;      /* what lies under it: 0 for nothing */
	Round rounds[MOST_ROUNDS];
	int round_count;
	double throws[MOST_THROWS];
	const double *own; /* its settings */
	const PlantFlower *flower;
	double length; /* of a leaf; how far the others reach from their middle */
	double bend, stalk;
	int side, lie;
	bool is_behind; /* the stems, not over them */
	FlowerLook look;
} Thing;

typedef struct {
	Stem **stems;
	int stem_count, stem_room;
	Thing *things;
	int thing_count, thing_room;
	int *sets; /* another for each thing than that of any near it in its layer, if that was asked for */
} Garden;

/* The bands things are drawn in, the lowest first. */
enum { STEM_BAND = 1, BAND_COUNT = 6 };
int band_of(const Thing *thing);

/* What's to grow: all of it, or only the leaves of a shadow behind it. */
typedef struct {
	const Pattern *p;
	double w, h, size, seed, fullness, overlap;
	bool is_shadow;
} Planting;
Garden garden_grow(Arena *arena, const Planting *planting, bool sets_apart);

/* Growing, for the styles that lay the main stems. */
typedef struct {
	const Planting *what;
	Arena *arena;
	Garden *garden;
	Room *room;
	Rng *rng;
	double unit; /* the longest leaf, in px */
	double lushness, sky;
	double opened, opened_from; /* how many flowers have opened, and where their views start from */
} Growing;

typedef struct {
	double radius; /* how much room there is for it */
	double blooms; /* how often it's a flower, as a share of how often its kind of plant has one */
	double rank;   /* how large it is beside the rest */
	double press;  /* how hard a flower may press on what's there, or 0 for as hard as any */
	bool is_leading, is_bud;
} Ending;

double thrown(Growing *g);
int list_count(const Growing *g, const PlantSpecies *species, int list);
Stem *planted(Growing *g, Stem stem);
void with_end(Growing *g, Stem *stem, Ending ending);
void with_leaves(Growing *g, Stem *stem, double from, double to);
/* A twig from a stem along so many places, or to one: it sets out no further than `stand` from the way the stem goes. */
Stem twig_along(const Growing *g, Stem *parent, int spot, Places spots, double scale, double thickness);
Stem twig_to(const Growing *g, Stem *parent, int spot, Vec to, double pull, double stand, double scale);
Stem stem_between(const Growing *g, Vec root, Vec tip, double arch, const PlantSpecies *species, double scale, double from);
double head_of(const Growing *g, const PlantSpecies *species); /* how far what a stem ends in reaches past its tip, at most, as a share of a leaf */
double share_of_spot(const Stem *stem, int spot); /* how far along its growing a stem gets there */
double room_over(const Growing *g, const Stem *stem); /* what's at its end, if its plants stand whole in the picture */

double way_along(Places spots, int i); /* which way it runs at one of its spots */
double length_of_spots(Places spots);
/* A line that sets out one way and bends evenly round to a place. */
Places arched_to(Arena *arena, Vec from, double heading, Vec to, double pull, double step);

/* What each style is like. */
extern const struct PlantStyle {
	void (*lay)(Growing *g);
	bool goes_round; /* over the picture's edges */
	bool is_cut;     /* bare places get cut sprigs of their own, not twigs from what's there */
	bool is_whole;   /* its plants stand whole in the picture */
	double lushness; /* how much more than elsewhere its leaves may lie over each other */
	Allowed allowed; /* of a Growing */
} PLANT_STYLES[BOTANICAL_STYLES];

/* --- Outlines --- */

/* A place on an outline, with the handles of the curves that come in and go out there. */
typedef struct {
	Vec at, into, out;
	bool has_into, has_out;
} Knot;
typedef struct {
	Knot *v;
	int n;
} Loop;
typedef struct {
	Loop *v;
	int n, room;
} Loops;
void keep_loop(Arena *arena, Loops *loops, Loop loop);

/* What runs up the middle of a leaf: a line that bends evenly all the way. */
typedef struct {
	Vec base;
	double heading, bend, length;
} Rib;
Vec rib_at(const Rib *rib, double t);

/* How wide a leaf is along its length, as a share of its widest. */
typedef struct {
	double start, end, most;
} Widths;
Widths widths_of(double belly, double tip);
double width_at_share(const Widths *widths, double t);

typedef struct {
	int form;
	double half, belly, tip, parts, depth, sharpness, teeth;
} LeafCut;
typedef struct {
	double turn;    /* from -1 to 1: seen from one side, that half is narrower */
	int shade_side; /* which half is in shade */
	double fold;    /* how much of an edge folds over */
	bool is_edge_on;
	int veins;      /* to a side; 0 for the rib alone, below 0 for not even that */
	double rib_width;
	double scale;   /* how large it's drawn, for what there's room for in it */
} LeafLie;
/* A leaf's outline, the half of it in shade, its rib, its veins, where an edge folds over, and the half nearer to us of one
 * that's seen edge on. */
enum { LEAF_BODIES, LEAF_HALVES, LEAF_RIBS, LEAF_VEINS, LEAF_FOLDS, LEAF_NEAR, LEAF_LAYERS };
void leaf_drawn(Arena *arena, const Rib *rib, const LeafCut *cut, const LeafLie *lie, Loops drawn[LEAF_LAYERS]);
Loop leaf_wedge(Arena *arena, const Rib *rib, double from, double to, double wide);
Loop drop_of(Arena *arena, const Rib *rib, double half, double belly, double tip, double scale); /* a plain leaf's outline alone */

Loop line_through(Arena *arena, const Vec *spots, int count);
Loop line_between(Arena *arena, Vec from, Vec bow, Vec to);
Loop line_straight(Arena *arena, Vec from, Vec to);
Loop round_loop(Arena *arena, Vec at, double radius, double squash, double way);
/* A tendril's lines, one or two. */
int tendril_spots(Arena *arena, Vec from, double heading, int side, double radius, double turns, const double *throws, Places lines[2]);

/* Where a flower is and how it's seen. Its petals stand up from its foot by `rise` and by `curl` more at their ends, `reach`
 * px out, so a ring of them is a bowl. */
typedef struct {
	Vec at;
	double heading, view, rise, curl, reach;
} Facing;
Vec facing_at(const Facing *facing, double angle, double far);
double faces_us(const Facing *facing, double angle, double t); /* how squarely we see it: its inside above 0 */
Loop petal_loop(Arena *arena, const Facing *facing, double angle, double half, double foot, double reach, int form);

FlowerLook flower_look(const PlantFlower *flower, const double *throws, bool is_leading);
FlowerLook flower_opening(FlowerLook look, double open);
void look_room(const FlowerLook *look, double *on, double *r); /* in shares of its radius: how far on its middle is, and how wide */

/* --- At a moment --- */

typedef struct {
	Vec *spots;
	double *turns; /* how far each has turned from where it grew */
} Posed;
typedef struct {
	const Garden *garden;
	Posed *posed; /* each stem, by its number */
	bool is_still;
	Vec wave; /* the one it comes in, in waves to a px */
	double wind, breeze, shift;
} Blown;
Blown garden_blown(Arena *arena, const Garden *garden, const Pattern *p, double w, double h, double size);
double blown_turn(const Blown *blown, const Thing *thing);
double garden_whole(const Garden *garden); /* how long it takes to grow */
/* The stretches of a stem there are so far: how many, and each as shares of its length. */
int stem_grown(const Stem *stem, double growth, double whole, double stretches[2][2]);
/* How large a thing is by then, and the thing as it is. */
double thing_grown(Thing *thing, double growth, double whole, double leaf[LEAF_OWN]);
Places up_to(Arena *arena, Places spots, double share, double from);
Loop drawn_in(Arena *arena, Loop loop, Vec to, double by);

/* --- Drawing --- */

/* The levels inside one layer, the lowest first; a flower has as many again for each of its rows. */
enum { PUT_UNDER, PUT_BODY, PUT_INSIDE, PUT_LINES, PUT_OVER, PUT_TOP };

/* What something is drawn in at one level: areas of a colour, or lines where they have a width. */
typedef struct {
	Rgba color, rim_color; /* the ground's, if that isn't said */
	double line_width, rim;
	double taper; /* how wide a line is at its end, as a share of where it starts; 0 where it's the same */
	bool is_flared, has_rim_color;
} Pen;

typedef struct {
	Arena *arena;    /* of what's only needed until it's put */
	const Pattern *p;
	const double *own; /* the settings of all of it */
	Rgba ground, lightest;
	bool is_dark, is_line;
	double fine, rim, scale; /* how wide a fine line is and a rim, and how large it's all drawn beside what's usual */
} Drawing;
void put_at(Drawing *d, int level, const Pen *pen, const Loops *loops);
/* The same for a thing's own outline, which is left empty and gets a line where that's asked for. */
void put_body(Drawing *d, int level, const Pen *pen, const Loops *loops);
void put_stalk(Drawing *d, const Pen *pen, const Loops *loops); /* among the stems, so it grows out of them */
void put_one(Drawing *d, int level, const Pen *pen, Loop loop);
void body_one(Drawing *d, int level, const Pen *pen, Loop loop);

Rgba ink_of(const Drawing *d, double number);
Rgba ink_glow(Rgba color); /* a petal's shade, which is more of its own colour */
Rgba ink_back(const Drawing *d, Rgba color); /* of a leaf, where it folds over */

/* Where a thing sits on its stem as that stands at a moment. */
typedef struct {
	Vec at;
	double turn;  /* how far it has turned from how it grew */
	double grew;  /* which way it grew */
	double grown; /* how large it is, as a share of what it will be */
	double way;   /* which way the stem runs there */
	const Vec *tail; /* the stem from its foot to there */
} Seat;
void draw_flower(Drawing *d, const Thing *thing, const Seat *seat);
void draw_plant_thing(Drawing *d, const Thing *thing, const Seat *seat);

#endif
