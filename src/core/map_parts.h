#ifndef MAP_PARTS_H
#define MAP_PARTS_H
/* What a line, an area or words are drawn with is named where it's asked for, and the rest is 0. */
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

#include "cards.h"
#include "coral_parts.h"

/* What Map's files share: its land (map_land.c), its towns and roads (map_places.c), the sheet it's drawn on (map_sheet.c), the signs that
 * maps have in common (map_signs.c), and its styles (map_styles.c, map_charts.c and map_flight.c). */

/* Samples over a rectangle round 0, 0: `columns` + 1 of them across, and `wide` from the first to the last. */
typedef struct {
	int columns, rows;
	double *values, wide, tall;
} Field;
static inline Vec field_place(const Field *f, int c, int r) {
	return (Vec){((double)c / f->columns - 0.5) * f->wide, ((double)r / f->rows - 0.5) * f->tall};
}

typedef struct {
	Poly spots;
	double *flows;
} River;

typedef struct {
	Vec at;
	double height;
	int place; /* in the order they were come to */
} Top;

/* Places over the land and a little past it. */
typedef struct {
	double step, left, top;
	int columns, rows;
} Net;
static inline Vec net_place(const Net *net, int i) {
	return (Vec){net->left + i % net->columns * net->step, net->top + i / net->columns * net->step};
}

typedef struct {
	Field grid; /* heights, from below 0 under the sea to 1 on the highest top */
	Net net;    /* for finding towns and roads by */
	double *heights, *flows;
	River *rivers; /* from its spring to where it meets a larger one */
	Top *tops;     /* the highest first */
	int river_count, top_count;
} Land;

typedef struct {
	double width, height, past; /* how large the map is, and how far past its sides it's drawn */
	int land;
	const Pattern *p;
} LandWants;

Land map_land_make(Arena *arena, const LandWants *wants);
double land_height(const Land *land, double x, double y);

enum { MOST_TOWNS = 26 + MOST_MAP_PIECES, NAME_ROOM = 9, MOST_NAMES = 120 };
typedef struct {
	Vec at;
	char name[NAME_ROOM];
	int rank; /* 0 for a village, 1 for a town, 2 for the largest */
} Town;
typedef struct {
	Poly spots;
	bool is_main;
} Road;
typedef struct {
	Arena *arena;
	const Land *land;
	Town towns[MOST_TOWNS];
	Road roads[MOST_TOWNS + 2];
	Poly railways[2];
	int town_count, road_count, railway_count;
	Noise patches, bushes;
} Places;
/* Made-up names, no two alike. */
void map_names(char (*names)[NAME_ROOM], double seed, int count);
void places_make(Places *places, Arena *arena, const Land *land, double width, double height, double seed, const Vec *own, int own_count);
double wood_at(const Places *places, double x, double y); /* above 0 there are trees */
/* A way over the land that keeps off steep ground. */
Poly way_to(const Places *places, Vec from, Vec to, double steep);

/* --- The sheet it's drawn on --- */

/* It's measured in units of its own, a hundredth of the pattern's size, about its middle, so a map drawn larger has larger letters and signs too. */
typedef struct {
	Rgba paper, relief, water, green, accent, ink, field;
	const Rgba *all, *ramp; /* but the paper, and after it */
	int count;
	bool is_dark;
} MapInks;

typedef struct {
	Maker *m;
	const Pattern *p;
	const Map *own;
	const MapLook *look;
	Pen pen;
	Arena *arena; /* for what's gone once it's drawn */
	MapInks inks;
	double unit, width, height, seed, sea, flow, rise, level_step, interval, highest;
	Vec origin, sun;
	Land land;
	Places *known;
	double (*taken)[4]; /* what's written keeps off what's written already */
	int taken_count, taken_room, asked;
	bool never_slips; /* no ink is out of its place, however it's printed */
} Sheet;

Sheet *map_sheet_make(Maker *m, Arena *arena, const MapLook *look, double size);
double share_of(const Sheet *s, int part); /* how much of it there is: 1 is the style's own, and past that it goes on to all of it */
const Places *places_of(Sheet *s);
Vec lifted_at(const Sheet *s, Vec at, const double *level); /* where a place comes on the picture; without a level, by how high it is */
Rng rng_named(const Sheet *s, int name);
static inline double height_at(const Sheet *s, Vec at) { return land_height(&s->land, at.x, at.y); }
static inline bool is_dry(const Sheet *s, Vec at) { return height_at(s, at) > s->sea + 0.004; }

typedef struct {
	Rgba color;
	double width, dash, gap; /* dashes in widths */
	int how;                 /* of PEN_ */
	const double *shares, *level;
} Ink;
void lay_line(Sheet *s, const Vec *spots, int count, const Ink *ink);
#define LINE(s, spots, count, ...) lay_line(s, spots, count, &(Ink){__VA_ARGS__})
#define STROKE(s, ax, ay, bx, by, ...) lay_line(s, (Vec[]){{ax, ay}, {bx, by}}, 2, &(Ink){__VA_ARGS__})

typedef struct {
	Rgba color, rim;
	double width;      /* of a line round it, if it has one */
	const bool *holes; /* which of them are */
	bool is_smooth;
	const double *level;
} Cover;
void lay_area(Sheet *s, const Polys *outlines, const Cover *cover);
#define AREA(s, outlines, ...) lay_area(s, outlines, &(Cover){__VA_ARGS__})
#define SHAPE(s, spots, count, ...) lay_area(s, &(Polys){&(Poly){spots, count}, 1, 1}, &(Cover){__VA_ARGS__})
void lay_dots(Sheet *s, const Vec *spots, int count, Rgba color, double size);

typedef struct {
	Polys outlines;
	bool *holes;
} Regions;
Regions land_above(Sheet *s, double level);
void fill_above(Sheet *s, double level, Rgba color);
typedef double (*ValueAt)(void *of, double x, double y);
Field field_of(Sheet *s, ValueAt value_at, void *of, double apart); /* a coarser grid of anything worked out from a place */
void fill_where(Sheet *s, const Field *field, double level, Rgba color);
double light_at(const Sheet *s, Vec at); /* how steeply a place faces the sun, below 0 where it's turned away */
Vec slope_at(const Sheet *s, Vec at);

/* What a map is made of, from the ground up. */
void shade_land(Sheet *s, Rgba dark, Rgba light, double strength, int steps);
void tint_land(Sheet *s, double from, Rgba color); /* what's over a height, unless that's under water */
typedef struct {
	Poly spots;
	double level;
	bool closed;
} Heavy;
/* Contour lines: the heavy ones, and how many of them. */
int lay_contours(Sheet *s, Rgba color, bool is_sea, double opacity, Heavy **heavy);
void flood_land(Sheet *s, const Rgba *waters, int count, Rgba shore, double width);
void lay_woods(Sheet *s, Rgba color);
void lay_rivers(Sheet *s, Rgba color, double strength);
/* One level of a field, in lines no shorter than `least` places. */
void lay_level(Sheet *s, const Field *field, double level, int least, double tolerance, const Ink *ink);
int dry_runs(Sheet *s, Poly spots, Poly *runs); /* the parts of a line that are: there's room for a third as many as it has places */
int towns_shown(Sheet *s, Town *towns);
int roads_shown(Sheet *s, Road **roads);
int railways_shown(Sheet *s, Poly **lines);

void keep_off(Sheet *s, Vec at, double reach_x, double reach_y);
bool has_room(const Sheet *s, Vec at, double reach_x, double reach_y);
typedef struct {
	Rgba color, halo, box; /* a label's halo is the paper's colour, unless it's `bare`; a box round it is filled with `box` */
	double size, spacing, turn;
	double gap; /* how far from its place a label is set: 7 unless it's said */
	int align, face, steps; /* a LETTERING_, and how many steps further out it may go for room */
	bool is_bold, bare, is_centered;
} Words;
void lay_words(Sheet *s, const char *words, Vec at, const Words *as);
#define WORDS(s, words, at, ...) lay_words(s, words, at, &(Words){__VA_ARGS__})
void ready_words(Sheet *s, const Words *as, const char *letters); /* the digits, if that's NULL */
/* Beside a place, wherever there's room for them. */
void lay_label(Sheet *s, Vec at, const char *const *lines, int count, const Words *as);
#define LABEL(s, at, words, ...) lay_label(s, at, (const char *[]){words}, 1, &(Words){__VA_ARGS__})

int strewn(Sheet *s, int name, double apart, int most, Vec **spots); /* no two near each other, in an order that never changes */
enum { MOST_TRAVELERS = 60 };
typedef struct {
	Vec at, way;
	double size;
} Traveler;
int travelers_on(const Sheet *s, const Poly *lines, int count, double each, Traveler *out);
int metres_at(const Sheet *s, Vec at);
int metres_of(const Sheet *s, double level); /* what's written on a contour line */

/* --- Lines and outlines --- */

Vec *spots_for(Sheet *s, int count);
Poly thinned(Sheet *s, const Vec *spots, int count, bool closed, double tolerance);
Poly chain_of(Sheet *s, const Vec *spots, int count, int most, double reach); /* each the nearest to the last */
Vec along_line(const Vec *spots, int count, double share, Vec *way);
/* Places evenly along a line, one a call, from `*k` 0 on: false once there are no more. */
typedef struct {
	int at;
	double left;
	Vec spot, way;
} Spaced;
bool spaced_along(Spaced *on, const Vec *spots, int count, double apart);
Poly rounder(Sheet *s, Poly spots, bool closed, int passes);
Poly ring_of(Sheet *s, Vec at, double radius, int sides);
Poly blob_of(Sheet *s, Vec at, double radius, Rng *rng, double squash, double unevenness, int sides);
Vec out_from(Vec at, double share, double by); /* `share` of a turn from north */
/* The outline of a sign, turned to a way and put in its place. */
Poly placed(Sheet *s, const Vec *outline, int count, Vec at, double size, Vec way);

static inline Rgba see_through(Rgba color, double alpha) {
	color.a = (uint8_t)js_round(between(alpha, 0, 1) * 255);
	return color;
}
static inline Rgba rgb(uint32_t hex) { return (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255}; }
bool is_dark(Rgba color);

/* --- The signs that maps share --- */

enum { SIGN_LINES, SIGN_TICKS, SIGN_CROSSES };
typedef struct {
	int columns, rows; /* half as many lines as there are each way */
	double step;
} Grid;
Grid draw_grid(Sheet *s, Rgba color, double apart, double width, int sort, bool has_numbers);
void draw_map_frame(Sheet *s, Rgba paper, Rgba ink);
void draw_compass_star(Sheet *s, Vec at, double radius, Rgba accent);
void draw_compass_rose(Sheet *s, Vec at, double radius, Rgba color);
void draw_houses(Sheet *s, Rgba color, double largest);
void draw_railways(Sheet *s, Rgba color, Rgba light, double width); /* black and white, if `light` isn't see-through */
typedef struct {
	Rgba casing, fill, minor, minor_fill;
	double width;
	bool dashes_minor;
} RoadInks;
int draw_roads(Sheet *s, const RoadInks *as, Road **roads);
int tops_on(const Sheet *s, int most, Vec *tops);
enum { TOP_TRIANGLE, TOP_DOT, TOP_RING };
void draw_tops(Sheet *s, Rgba color, int sort, double size, int most, bool in_feet);
void draw_crossings(Sheet *s, const double *uprights, int count, ValueAt value_at, void *of, const double *levels, int level_count,
	void (*write)(Sheet *s, Vec at, double level, const Words *as), const Words *as);
void draw_contour_numbers(Sheet *s, const Heavy *heavy, int count, Rgba color, Rgba halo);
enum { GOES_PLANE, GOES_SHIP, GOES_ARROW, GOES_TRAIN, GOES_DOT };
void draw_travelers(Sheet *s, const Poly *lines, int count, int kind, Rgba color, double size, double each, Rgba rim); /* a rim if it isn't see-through */
void draw_trees(Sheet *s, Rgba color, double size, double apart);
void draw_pieces(Sheet *s);
void draw_clouds(Sheet *s);
void draw_folds(Sheet *s);

/* --- What trades share --- */

typedef struct {
	Rgba color, halo; /* the paper's, if that's not said */
	double sizes[3], gap; /* 9, 11.5 and 16, and 9, if they aren't said */
	int face;
	bool is_upper;
} Names;
void name_towns(Sheet *s, const Names *as);
#define NAMES(s, ...) name_towns(s, &(Names){__VA_ARGS__})
enum { HAS_ROADS = 1, HAS_RAILWAYS = 2, HAS_TOWNS = 4 };
void draw_the_rest(Sheet *s, int drawn); /* what a style hasn't, but can be asked for */
int trails_over(Sheet *s, int count, bool is_dry, Poly *trails); /* ways over the land between far places */

/* The trades that don't share a file with add_map(). */
void draw_flight(Sheet *s);
void draw_atlas(Sheet *s);
void draw_geology(Sheet *s);
void draw_ski(Sheet *s);
void draw_old_world(Sheet *s);
void draw_weather(Sheet *s);
void draw_survey(Sheet *s);
void draw_relief(Sheet *s);
void draw_cut_paper(Sheet *s);
void draw_laser_scan(Sheet *s);
void draw_recon(Sheet *s);
void draw_moon(Sheet *s);

#endif
