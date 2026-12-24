#ifndef CITY_PARTS_H
#define CITY_PARTS_H
#include <string.h>

#include "own.h"
#include "scene_parts.h"

/* What the files of an Isometric city share. It's planned (city_plan.c), built up block by block (city_blocks.c) and
 * drawn from the front to the back (city_built.c). What each face shows over all that's nearer is cut out exactly
 * (city_horizon.c), so what's drawn is gathered by what it is, thousands of faces in a few dozen shapes. */

static inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
static inline double held(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double smoothly(double from, double to, double x) {
	double t = held((x - from) / (to - from), 0, 1);
	return t * t * (3 - 2 * t);
}

/* One more in an array that's twice as long each time it's full. */
void *room_for_one(Arena *arena, void *items, int count, size_t size);
#define ADD(arena, items, count, ...) \
	((items) = room_for_one(arena, items, count, sizeof *(items)), (items)[(count)++] = (__VA_ARGS__))

/* Places by a number, from the lowest up, and those alike in the order they're in. */
typedef struct {
	double key;
	int at;
} Ordered;
void order_up(Ordered *some, int count);

/* A stretch of the plan, in plots: `i` goes down to the right and `j` down to the left. */
typedef struct {
	double i0, j0, i1, j1;
} Plot;
typedef struct {
	Plot *v;
	int n;
} Plots;
static inline Plot inset(Plot p, double by) { return (Plot){p.i0 + by, p.j0 + by, p.i1 - by, p.j1 - by}; }
Plots plots_united(Arena *arena, const Plot *plots, int count); /* the same ground, with none over another */

/* --- What's nearer hides what's behind it --- */

/* A face by its upper and its lower edge, each from left to right between the same two ends. */
typedef struct {
	Vec upper[24], lower[36];
	int uppers, lowers;
} Face;
Face face_of(const Vec *corners, int count); /* of one with no hollows, either way round */

/* How high up the picture is covered so far. */
typedef struct {
	Maker *m;
	double min_x, max_x, min_y;
	Path line, next, over, under, out;
	Polys seen;
} Horizon;
Horizon horizon_new(Maker *m, double min_x, double max_x, double min_y, double max_y);
Horizon horizon_part(const Horizon *whole, double from, double to); /* as it is now between two places */
const Polys *horizon_seen(Horizon *h, const Face *face); /* the pieces that show, as they are until the next are asked */
void horizon_cover(Horizon *h, const Face *face);
bool horizon_shows(const Horizon *h, double x, double y);

/* --- Colours --- */

/* The light at an hour. */
typedef struct {
	double night, gold, blue; /* how much of each, from 0 to 1 */
	double shadow_length;     /* on the plan, for how high what throws it stands: below 0 the other way */
	double shadow_share, windows;
	double from_left; /* 1 if it comes from the left, 0 from the right */
} CityLight;
CityLight city_light(double hour);

enum Facing { UP, LIGHT, SHADE, SLOPE_LIGHT, SLOPE_SHADE, SLOPE_BACK, FACINGS };
#define SHADES 12 /* from the lowest buildings to the tallest */

/* What an outline is, for its colour. */
enum PartKind { P_GROUND, P_PAVEMENT, P_LAWN, P_PATH, P_MARKING, P_WATER, P_RIPPLE, P_SHALLOWS, P_MORNING, P_EVENING, P_QUAY_LIGHT, P_QUAY_SHADE,
	P_TREE_LIGHT, P_TREE_SHADE, P_HULL, P_GLASS, P_SHADOW, P_CLOUD_SHADOW, P_BEAM, P_FACE, P_MIRROR, P_OWN_TREE, P_VEHICLE, P_WINDOW,
	P_LAMP, P_BEACON, P_CLOUD };
typedef uint32_t Part;
/* `at` is its shade, or its place in a list; `percent` how much darker it is, or how far lit. */
#define PART(kind, at, facing, set, percent) \
	((Part)(kind) | (Part)(at) << 5 | (Part)(facing) << 10 | (Part)(set) << 13 | (Part)(percent) << 17)
#define FACE(at, facing, percent, set) PART(P_FACE, at, facing, set, percent)
#define CAR_SHADES 4 /* after those of buildings */

typedef struct {
	const City *city;
	CityLight light;
	bool is_dark;
	double after_dark, paleness, dusk_a, dusk_b, dusk_hue;
	Lab dark_lab;
	Rgba ground, dark, bright, lamp, window, water, water_now;
	int ramp_counts[MOST_CITY_SETS + 1];
	Rgba ramps[MOST_CITY_SETS + 1][MOST_COLORS]; /* the pattern's own, and each set's */
} Hues;
Hues hues_of(const Pattern *p, CityLight light);
Rgba hue_of(const Hues *h, Part part);

/* --- The plan --- */

typedef struct {
	double half_w, half_h, rise; /* half a plot on the page, and one plot of height */
	Vec middle;
} View;
static inline Vec view_at(const View *v, double i, double j, double z) {
	return (Vec){v->middle.x + (i - j) * v->half_w, v->middle.y + (i + j) * v->half_h - z * v->rise};
}

/* A block, or the street after it, along one way. */
typedef struct {
	double from, to;
	int index; /* counted from the middle block */
	bool is_street, is_avenue;
} Track;
typedef struct {
	Track *v;
	int n;
} Tracks;

typedef struct {
	const CityPlace *own;
	double i, j, plots;
} Laid;

/* A tower put down by hand: the block it's in, and where its top is kept in the picture. */
typedef struct {
	int a, b, place;
	double y;
	Plot plot;
} TowerAt;

/* --- What stands --- */

enum { BOX, DRUM, DOME };
enum { FLAT, RIDGE_I, RIDGE_J, POINT, SAW };
enum { W_NONE, W_GRID, W_BANDS, W_STRIPS, W_FEW };

/* A lit window that a lake may show. */
typedef struct {
	bool on_light;
	uint8_t at; /* which light */
	double from, to, low, high;
} Pane;

typedef struct Volume {
	Plot plot;
	double z0, z1, pitch, shade, roof_shade, salt;
	uint8_t kind, roof, windows, wall_set, roof_set, on_count;
	bool is_green, is_plain, is_mirrored;
	int place, stamp, pane_count;
	Pane *panes;
	struct Volume *on[2]; /* what stands on it, from the front */
} Volume;

typedef struct {
	Volume *volume; /* or it's a tree */
	double away, i, j, radius, height;
	int sort;
} Standing;

/* What's to be filled as one: one thing on one level. */
typedef struct {
	int level, next;
	uint8_t section;
	Part part;
	Rgba color;
	Polys loops;
} Lot;
enum { STILL, SHADOWS, MOVING };

/* The levels, in thousandths. From 1 up each is a story of buildings on buildings. */
enum { ON_PAVEMENT = 100, ON_LAWN = 200, ON_PATH = 300, ON_WATER = 400, ON_MARKING = 500, ON_SHADOW = 600, ON_LAMP = 700, ON_TRAFFIC = 800,
	ON_STORY = 1000, ON_WINDOW = 998000, ON_BEACON = 999000, ON_SKY = 1000000 };

typedef struct {
	int a, b, first, count;
	bool is_open; /* something may move there */
} Cell;

typedef struct {
	Maker *m;
	Arena *arena;
	const Pattern *p;
	const City *city;
	double seed, w, h, unit, flow; /* a unit is a px of a picture 1080 px along its shorter side */
	Hues hues;
	Lot *lots;
	int lot_count, heads[256];
	View view;
	double tallest, highest, lowered;
	Laid places[MOST_CITY_PLACES];
	int home_i[MOST_CITY_PLACES], home_j[MOST_CITY_PLACES];
	Tracks along_i, along_j;
	int8_t *greens; /* the park or lake there and 2, by block, or 0 if not yet known */
	struct Wave {
		double x, y, start;
	} waves[2][5];
	TowerAt towers[MOST_CITY_PLACES];
	int tower_count;
	Standing *standing;
	int standing_count, cell_count, volume_count;
	Cell *cells;
	Volume **volumes; /* with those that stand on others */
	Plots lawns, paths, pools, lakes, shades; /* the last are the shadows on the ground */
	Horizon horizon, **fronts; /* what stands before each cell where something moves */
	double lit, shadow_length; /* the houses' own is to a thousandth */
	Vec *lamps; /* on the plan */
	int lamp_count;
} Town;

/* A source of numbers of its own for each place of the plan. */
Rng own_random(double seed, double a, double b, int salt);
void plan_make(Town *t);
double growth_at(const Town *t, double i, double j);
double quarter_at(const Town *t, double i, double j);
double tower_height(const Town *t, double height, double y);
int style_of(const Town *t, const Track *across, const Track *down);
uint32_t centers_of(const Town *t, const Track *across, const Track *down); /* a bit for each place */
int green_of(const Town *t, const Track *across, const Track *down);       /* the park or lake there, or -1 */
int park_over(const Town *t, int a, int b); /* the one a street is part of */

/* Those of a list that are of some kinds, a bit for each: how much they come to, and which one takes a number from 0
 * to 1 (-1 if they come to nothing). */
#define KIND(kind) (1u << (kind))
double sorts_total(const CitySorts *sorts, unsigned kinds);
int sort_dealt(const CitySorts *sorts, unsigned kinds, double at);

/* What stands in a block, put with the rest. True if its houses belong together. */
bool block_build(Town *t, Plot block, int a, int b, int style);
void green_build(Town *t, Plot block, int a, int b, int place);

/* Puts an outline with others of its part and level; without corners it only keeps their place. */
void put_loop(Town *t, int section, int level, Part part, const Vec *corners, int count);
Poly in_picture(Town *t, const Vec *corners, int count); /* what's left of it there */
void put_flat(Town *t, int section, int level, Part part, const Vec *plan, int count); /* on the plan, on the ground */
void put_plot(Town *t, int section, int level, Part part, Plot plot);
bool put_seen(Town *t, Horizon *h, int section, int level, Part part, const Face *face);

void city_build(Town *t);
int lamp_light(const Town *t, Vec at); /* which of the city's lights a street lamp has, or -1 */
bool is_mirrored(const Plot *lake, const Volume *one, const View *view);
void water_lay(Town *t);
void moves_lay(Town *t);
void clouds_lay(Town *t);

#endif
