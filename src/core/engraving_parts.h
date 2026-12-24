#ifndef ENGRAVING_PARTS_H
#define ENGRAVING_PARTS_H
#include "own.h"
#include "oneline_parts.h" /* a line whose width changes as an outline */

/* What an Engraving's files share. The lines run over what's in the picture (engraving_lines.c), swell where it's dark
 * (engraving_light.c), are crossed by others where it's darker still, and break up into flicks towards the light. The things
 * are balls and tubes (engraving_forms.c) and heaps (engraving_heap.c); they lie on cloth or hang in a sky
 * (engraving_sheets.c), or over the sea (engraving_sea.c). What's behind something is cut, not covered. */

/* Less than shows, and far more than the last digits differ in: nothing's decided by which of two is longer, only by
 * whether one is longer by more than this. */
#define HAIR 1e-6
#define FAR_OFF (-1e6) /* from being under anything */

static inline double radians(double degrees) { return degrees * M_PI / 180; }
static inline double smooth(double t) {
	double at = clamp(t, 0, 1);
	return at * at * (3 - 2 * at);
}
/* As a grid of Linjal's holds a number. They're kept as doubles here all the same, or C would work with them in floats. */
static inline double as_float(double x) { return (float)x; }

typedef struct {
	double x, y, z; /* z towards whoever looks */
} Spot;
typedef struct {
	double x, y, z, r;
} Ball;
typedef struct {
	double min_x, min_y, max_x, max_y;
} Reach;

/* One laying of lines, and what it takes to be cut. */
typedef struct {
	double spacing, weight; /* in px, and the share of the paper it covers where it's darkest */
	double starts_at, breaks_over; /* the darkness it begins at, and how much more it takes until its lines are whole */
} Hatch;

/* A line as it's cut: where it runs, close together. */
typedef struct {
	double x, y, width; /* no width where it's lifted */
	double depth;       /* how near it is */
	double along, whole; /* how far along itself it is, and how whole it is there: under 1 it's in flicks */
} Place;
typedef struct {
	Place *v;
	int n, room;
	int line;        /* which it is */
	int flicks_round; /* after how many flicks it's back where it began, for one that goes round */
} Cut;

typedef struct {
	Vec at, out, into; /* the handles on towards the next one, and back towards the one before */
	double width;
} Knot;
/* All that's printed in an ink by one hatch: knots, and where each line of them ends. */
typedef struct {
	Knot *knots;
	int *ends;
	int knot_count, knot_room, count, room;
	int hatch;
	Rgba color;
} Ink;

typedef struct {
	double x, y, z, strength;
} Light;

/* Something seen flat on, measured at the corners of a grid of squares. */
typedef struct {
	double min_x, min_y, step;
	int columns, rows;
} Field;
static inline int field_count(const Field *field) { return field->columns * field->rows; }
static inline Vec corner_at(const Field *field, int k) {
	return (Vec){field->min_x + k % field->columns * field->step, field->min_y + k / field->columns * field->step};
}

/* Which balls reach each part of a box: those of part `i` from `starts[i]` on. */
typedef struct {
	double min_x, min_y, wide, tall;
	int *starts, *balls;
} Near;

/* Something that changes softly over a surface, asked for at the corners of a grid only where it's needed and evened out
 * between them, which every hatch of a form shares. */
typedef struct {
	double low, step_a, left, step_b;
	int wide, tall;
	double *known; /* below 0 where it hasn't been asked */
} Shading;

typedef struct Tube Tube;
typedef struct Heap Heap;

/* A solid thing: a run of balls, one for a ball and many close together for all else. Its outline, what it hides, the
 * shadow it throws and which of its own turns lie in front all come from them. */
typedef struct {
	const EngravedForm *own;
	Ball *balls, *shades; /* its shadow is thrown by fewer */
	int ball_count, shade_count;
	double turn; /* of its lines before a hatch turns them */
	Reach reach;
	bool has_mouth; /* an open tube is cut off flat */
	Spot mouth, facing;
	double mouth_radius;
	Near near; /* for what it hides */
	Reach near_reach;
	Tube *tubes;
	int tube_count;
	Heap *heap;
	Shading shading; /* of a ball, by how far it faces from whoever looks each way */
} Form;

typedef struct Sea Sea;

/* A link can ask for what would take minutes. Past the first of these no thing shades another any more, and past the second no
 * more lines are cut. What's thrown never takes a tenth of either. */
#define MOST_SHADED 6e8
#define MOST_WORK 1e9

typedef struct {
	Maker *m;
	const Engraving *e;
	Arena *arena; /* for all that isn't kept */
	double w, h, unit, size, seed, flow;
	int shade_count;  /* of all its forms together */
	bool is_pale;     /* a pale ink on a dark ground draws the light, not the dark */
	bool is_outdoors; /* no cloth, but a sky with its light in it */
	Light lights[MOST_LOTS];
	int light_count;
	Form *forms;
	int form_count;
	Ink inks[MOST_LOTS * (MOST_ENGRAVED + 1)];
	int ink_count;
	Cut cut;     /* the one in hand */
	Place *held; /* what's on the paper of it so far */
	int held_room;
	double *ons;
	double *work; /* how much has been worked out, about as many as the balls that places were held against */
	int *kept;
} Plate;

/* Where the lines being cut go: what hides them, where they end, and the ink. */
typedef struct {
	Plate *plate;
	const Hatch *hatch;
	double dx, dy;        /* how far off its place the plate is laid */
	bool has_forms;       /* those in front hide it, */
	const Form *but;      /* but for this one */
	const Form *outlined; /* only what's clearly another turn of this one does */
	const Form *ends;     /* it's cut where this one ends */
	const Sea *sea;
	bool is_water;        /* a line of the sea itself, not one behind it */
	double over, to;      /* how near what's in front it begins to thin, in line spacings, and how much is left there */
	double shortest;
	Ink *ink;
} Press;

static inline bool is_spent(const Plate *plate) { return *plate->work > MOST_WORK; }

/* --- Lines --- */

double width_at(const Hatch *hatch, int line, double apart, double dark);
static inline double whole_at(const Hatch *hatch, double dark) { return (dark - hatch->starts_at) / hatch->breaks_over; }
int rank_of(int line);
bool is_crowded_out(double spacing, int line, double apart); /* not there at all where all of them lie so close */
#define FLICK_LENGTH 3.4 /* in line spacings */

/* Room for one more in a list: twice as much each time there's none left. */
void *with_room(Arena *arena, void *v, int count, int *room, size_t each);
Cut *new_cut(Plate *plate, int line);
void cut_add(Plate *plate, Place place);
void print_cut(const Press *press, const Cut *cut);

/* How a grid of numbers slopes, in each direction. */
void slopes_of(Arena *arena, const Field *field, const double *values, double **across, double **down);
/* The lines of a hatch over a field: where `us` passes a whole number. `heap` says how near they are, if it's one's. */
void cut_field(const Press *press, const Field *field, const double *us, const double *darks, const double *alongs, const Form *heap);

/* From where to where a straight line lies within its limits: for each way it runs where it starts, how fast it goes,
 * and the least and most there is. False if nowhere. */
bool span_within(const double limits[2][4], double *from, double *to);

/* Soft hills and hollows from a seed, about -1 to 1, one about each 1 apart. */
double soft_noise(uint32_t seed, double x, double y);
static inline uint32_t noise_seed(double seed) { return rng_make(seed * 374761393).state; }

/* --- Light --- */

typedef struct {
	const Plate *plate;
	const Form *form;
	Light lights[MOST_LOTS];
} Lit;
Lit lit_form(const Plate *plate, const Form *form);
/* How much ink a place on it takes, by which way it faces and how shut in it is. */
double dark_at(const Lit *lit, Spot at, Spot facing, double shut);

/* How much of the sky over a place on the cloth the forms leave open, and how much of a light reaches it. */
double open_at(const Form *forms, int count, const Form *own, Spot at, Spot facing);
double reached_by(const Form *forms, int count, double shadows, const Light *light, const Form *own, Spot at);
double given_by(const Light *light, double unit, Spot at, Spot facing, double open, double seen, double gloss);
#define AMBIENT 0.1
/* How many of so many things shade a place: all, unless that's gone on for far too long. */
int shading_count(const Plate *plate, int count, int shades);
double toned(const Engraving *e, double dark);
static inline double dark_of(double bright) { return exp(-1.55 * bright); }

/* --- Forms --- */

#define LINE_STEP 6.0 /* how finely a line is walked, in px */
Form form_make(Plate *plate, const EngravedForm *own);
void form_cut(const Press *press, Form *form, const Lit *lit, double angle);
void form_outline(const Press *press, const Form *form);
/* A place on the outline in hand, by which way it faces and how much of its width it has. */
void outline_add(const Press *press, Spot at, Spot facing, double swell);

Reach reach_of(const Ball *balls, int count);
Near near_make(Arena *arena, const Ball *balls, int count, Reach reach, double spare, double about);
int near_part(const Near *near, double x, double y);
/* Makes it ready to be asked what it hides, up to `about` px beside it. */
void cover_make(Plate *plate, Form *form, double about);
double cover_at(const Form *form, double *work, double x, double y, double depth, double slack);

void cloud_make(Plate *plate, Form *form, Vec at, double radius);
void heap_cut(const Press *press, Form *form, const Lit *lit, double angle);
void heap_outline(const Press *press, const Form *form);
double heap_outside(const Form *form, double x, double y);
double heap_front(const Form *form, double x, double y);

/* --- What they lie on --- */

typedef struct {
	Field field;
	double *heights, *darks;
} Drape;
Drape drape_make(const Plate *plate);
void drape_cut(const Press *press, const Drape *cloth, double angle);

#define DISK 0.055 /* how far from its middle a light in the sky is left bare, as a share of the shorter side */
void sky_cut(const Press *press, double bottom);
void disk_cut(const Press *press, const Light *light);

double horizon_of(const Plate *plate); /* where the sea begins, down the page */
Sea *sea_make(const Plate *plate);
void sea_cut(const Press *press, const Sea *sea, double angle);
void sea_crests(const Press *press, const Sea *sea, double wide);
double sea_hides(const Sea *sea, double x, double y, double flat);
double sea_top(const Sea *sea, double x);

/* What makes the throws of one of a list its own. */
static inline double throws_of(const Plate *plate, const char *id) { return plate->seed * 17 + own_place(id) * 101; }

#endif
