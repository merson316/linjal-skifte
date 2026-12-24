#ifndef PIXEL_PARTS_H
#define PIXEL_PARTS_H
#include <stdlib.h>

#include "scene_parts.h"

/* What the files of a Pixel land share: a landscape painted from the back to the front on a screen of whole pixels, each a step
 * on a ramp of the pattern's own colours. */

static inline double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
static inline double most(double a, double b) { return a > b ? a : b; }
static inline double least(double a, double b) { return a < b ? a : b; }
static inline int whole(double x) { return (int)js_round(x); }
static inline int floored(double x) { return (int)floor(x); }
static inline int raised(double x) { return (int)ceil(x); }
static inline int bigger(int a, int b) { return a > b ? a : b; }
static inline int smaller(int a, int b) { return a < b ? a : b; }
static inline int within(int x, int low, int high) { return smaller(bigger(x, low), high); }
static inline double square(double x) { return x * x; }
static inline double wrapped(double x, double by) { return fmod(fmod(x, by) + by, by); }
static inline double thousandths(double x) { return js_round(x * 1000) / 1000; }

PixelThing pixel_thing(const char *id, enum PixelSort sort); /* as it's when nothing is said of it */

/* --- Luck --- */

double chance(uint32_t seed, int a, int b); /* 0 to 1, always the same for the same three */
double wave_of(uint32_t seed, double x);    /* hills and hollows along a line, one a unit apart, from 0 to 1 */
/* The same over a plane, which holds on to the four throws round the last place: the next is nearly always between them. */
typedef struct {
	uint32_t seed;
	int x, y;
	bool holds;
	double held[4];
} Bumps;
double bumps_at(Bumps *bumps, double x, double y);
static inline double bumps_of(uint32_t seed, double x, double y) { return bumps_at(&(Bumps){.seed = seed}, x, y); }

/* --- Colours --- */

enum { RAMP_SKY, RAMP_LAND };
enum { TONES = 6, HAZES = 4 };
enum { PAINT_SHOAL = PIXEL_PAINTS, PAINT_BOTTOM, ALL_PAINTS }; /* shallow water, and the bottom under it */

typedef struct {
	uint16_t colors[MOST_COLORS]; /* dark to light, by their places among all */
	int steps;                    /* over its darkest */
} Ramp;

/* A step of a ramp: 1.5 is half of the second and half of the third. */
typedef struct {
	int ramp;
	double level;
} Tone;

/* How light everything is at an hour, from 0 (a set's darkest colour) to 1 (its lightest). */
typedef struct {
	double top, low;       /* the sky, over the picture and at the horizon */
	double near, far, lit; /* the land nearest and farthest, and how much lighter it is in the light */
	double bright;         /* land with colours of its own */
	double cloud, belly, stars, lamps;
} PixelHour;

/* A thing's own colour, so far off. */
typedef struct {
	Rgba color;
	int haze, ramp;
} OwnRamp;

typedef struct {
	Rgba *colors; /* the pattern's own first */
	float *lightness;
	int count;
	Ramp *ramps;
	int ramp_count;
	int paints[ALL_PAINTS][HAZES]; /* the ramp of a paint so far off, or -1 */
	OwnRamp *things;
	int thing_count;
} Palette;

typedef struct {
	double x, y, r, rest_x;
} PixelLight;

/* How shallow the water is round a thing: from 0 where it's deep to 1 right at the land. */
typedef struct {
	const int *lines; /* the waterline at each column, or a bank's top */
	double from, to, reach;
	int side;
	bool is_bank, is_headland;
} Shoal;

typedef struct {
	Arena *arena;
	const PixelLand *land;
	int columns, rows, horizon, style;
	double unit; /* about the picture's height, less in one that's tall and narrow */
	double thresholds[8][8]; /* when a pixel takes the next colour as the tone at its place rises */
	uint32_t seed;
	PixelHour hour;
	PixelLight *lights; /* suns, then moons */
	int light_count;
	double lit_rest, lit_now; /* the column the land is lit from, if there's a light */
	double flow, day;         /* how far into its turn what moves by itself is, and the day */
	bool own_land;            /* its colours aren't the sky's */
	Palette palette;
	float *level, *bare; /* of each pixel, and as they were in the sky before a light was painted on it */
	uint16_t *ramp;
	/* As the thing goes by them that's being painted. */
	const PixelThing *of;
	double stray, height, growth, snow;
	int count;
	int *painted; /* the ramps that are a thing's own colour */
	int painted_count;
	Shoal *shoals;
	int shoal_count;
} Land;

PixelHour pixel_hour(double time);
bool pixel_moon_up(double hour);
void pixel_palette(Land *l, const Pattern *p, const PixelThing *things, int count);
int ramp_of(const Land *l, int paint, int haze); /* or -1 where it has no colour of its own */
int ramp_of_color(const Land *l, Rgba color, int haze);

/* --- The screen --- */

static inline void set_pixel(const Land *l, int x, int y, Tone tone) {
	if (x < 0 || y < 0 || x >= l->columns || y >= l->rows) return;
	l->level[y * l->columns + x] = (float)tone.level;
	l->ramp[y * l->columns + x] = (uint16_t)tone.ramp;
}
static inline void set_sky(const Land *l, int x, int y, double level) { set_pixel(l, x, y, (Tone){RAMP_SKY, level}); }
static inline int steps_of(const Land *l, int ramp) { return l->palette.ramps[ramp].steps; }
void set_thresholds(Land *l);
static inline double threshold_at(const Land *l, int x, int y) { return l->thresholds[y & 7][x & 7]; }
double lightness_at(const Land *l, int at);
double lightness_of(const Land *l, Tone tone);

/* What a pixel of something is, which the hour and the distance turn into a colour. */
enum Ink { INK_BASE, INK_LIT, INK_DARK, INK_SNOW, INK_SNOW_DIM, INK_PALE, INK_PALE_DIM, INK_LAMP, INKS };
typedef struct {
	Tone of[INKS];
} Inks;

double depth_of(const Land *l, double y); /* 0 for the farthest land, 1 at the picture's foot */
double sky_tone_at(const Land *l, double y);
double stepped_sky(const Land *l, double tone);
double settled(const Land *l, double level); /* a whole step, but for while a day goes by */
Inks inks_at(const Land *l, double depth, int paint);

/* Mist over a layer: false where the land shows through it. */
typedef struct {
	const Land *l;
	Tone sky, pale;
	bool is_far;
} Mist;
Mist mist_over(const Land *l, double depth, const Inks *inks);
bool mist_at(const Mist *mist, int x, int y, double veil, Tone *tone);

/* What puts a pixel of a tone down: on the screen alone, or in the water under it as well. */
typedef struct Mirror Mirror;
typedef struct {
	const Land *l;
	Mirror *mirror; /* if it's over water */
} Pen;
void pen_at(const Pen *pen, int x, int y, Tone tone);

/* What a pixel of something is painted in, from 0 in deep shade to 5 in full light. */
typedef struct Stamp Stamp;
typedef struct Brush {
	Pen pen;
	struct {
		int ramp;
		double base, by;
	} paints[PIXEL_PAINTS];
	const struct Brush *soil; /* what bark is painted with, no lighter than so */
	int lightest;
	bool shades; /* no lighter than 3, once it's this much lighter */
	int lift;
	Stamp *stamp; /* where it's kept, to be put down again and again */
} Brush;
Brush brush_with(Pen pen, double depth);
Tone tone_of(const Brush *brush, int paint, double tone);
void dab(const Brush *brush, int x, int y, int paint, double tone);

double from_right(const Land *l, double x); /* how much is lit from the right: 0 or 1, but for while a sun passes */
static inline int light_at(const Land *l, double x) { return from_right(l, x) > 0.5 ? 1 : -1; }

/* --- How it moves --- */

/* Two settings move it, `flowShift` and `dayShift`, each back where it was at every whole turn. While both are 0 all here gives
 * what the still picture has. */
double turn_of(double shift);
enum { STIR = 7919 };
/* Something thrown that changes into another and back, `rounds` times a turn: `now` and `other` are its two throws. */
double stirred_by(double flow, int rounds, double now, double other);
#define STIRRED(flow, rounds, throw_of) ((flow) == 0 ? throw_of(0) : stirred_by(flow, rounds, throw_of(0), throw_of(STIR)))
double drifting_by(double flow, double now, double next);
/* `throw_of(by, which)` is it moved along so far: `which` of the two tells its fields apart. */
#define DRIFTING(flow, way, throw_of) ((flow) == 0 ? throw_of(0, 0) : \
	drifting_by(flow, throw_of(js_round((flow) * (way)), 0), throw_of(js_round(((flow) - 1) * (way)), 1)))
double swaying(double flow, int rounds, double luck);
double spell_of(double flow, int rounds, double luck, double share); /* below 0 out of it */
double light_column(const Land *l, double reach);
int things_at_day(const Land *l, PixelThing *things, int count); /* there's room for one more */

/* --- What's painted --- */

/* A sprite is drawn from where it stands: x to either side of its middle, y up from its foot. */
typedef struct {
	Pen pen;
	const Inks *inks;
	int x, y;
	bool is_flipped;
	bool is_plain; /* so far off that a tree is a silhouette and no more */
} Put;
typedef struct {
	double tall;
	uint32_t seed;
	int light;   /* -1 from the left, 1 from the right */
	double snow; /* how much lies on it */
} Sprite;
typedef void DrawSprite(const Put *put, const Sprite *look);
DrawSprite draw_pine, draw_leafy, draw_palm, draw_cactus, draw_bare, draw_cabin, draw_lighthouse, draw_sail, draw_rowing;
/* What each pixel of a cloud is, by its ink: 0 for none of it. */
typedef struct {
	uint8_t *inks;
	int left, foot, wide, high; /* the column and the row, up from its base, of the first */
} CloudMap;
CloudMap draw_cloud(Arena *arena, bool is_flat, double wide, uint32_t seed, int light);
static inline int cloud_at(const CloudMap *map, int x, int y) {
	x -= map->left, y -= map->foot;
	return x < 0 || y < 0 || x >= map->wide || y >= map->high ? 0 : map->inks[y * map->wide + x];
}
enum { CLOUD_DARK = 1, CLOUD_BASE, CLOUD_LIT };
void draw_bird(const Land *l, int x, int y, double wide, int beat);

/* What stands near enough to be seen for what it is. */
typedef struct {
	int x, y; /* its foot */
	double tall; /* a trunk's or a branch's own measure is how wide */
	uint32_t seed;
	int light;
	double sun; /* how much it's in the sun, from 0 to 1 */
} Plant;
enum Conifer { FIR, WOOD_PINE, TALL_PINE };
void paint_pebble(const Brush *b, int x, int y, double wide, uint32_t seed, int light);
void paint_tuft(const Brush *b, int x, int y, double tall, uint32_t seed, int blades, double sway);
void paint_boulder(const Brush *b, const Plant *at, int look, int side);
void paint_conifer(const Brush *b, const Plant *tree, enum Conifer which);
void paint_bush(const Brush *b, const Plant *at);
void paint_crown(const Brush *b, const Plant *at);
void paint_trunk(const Brush *b, const Plant *at, double moss, int side, bool is_rooted);
void paint_broadleaf(const Brush *b, const Plant *at, double moss, int side, bool is_rooted);
void paint_branch(const Brush *b, const Plant *at, int side);
void paint_spruce(const Brush *b, const Plant *at, bool is_rooted);
void paint_young_spruce(const Brush *b, const Plant *at, bool is_rooted);
void paint_undergrowth(const Brush *b, const Plant *at, const PixelThing *thing);
bool is_ground(const Land *l, int x, int y); /* and not water or air */

/* A shore that comes in from one side, or an island. */
typedef struct {
	double from, to; /* the columns it lies between */
	int foot;        /* the row of its waterline at the end nearer the middle */
	double tall;     /* its tallest trees */
	uint32_t seed;
	int light, side; /* the side of the picture it comes in from, or 0 */
} Shore;
int shore_line(const Land *l, const Shore *shore, double x);
int headland_line(const Land *l, const Shore *shore, double x);
void paint_shore(const Brush *b, const Shore *shore);
void paint_headland(const Brush *b, const Shore *shore);
typedef struct {
	double x, y, half; /* where it's highest, and how far it reaches to either side */
	uint32_t seed;
	double ruggedness; /* how deep its bays are cut, 1 as a rule */
} Bank;
int bank_top(const Land *l, const Bank *bank, int x);
void paint_bank(const Brush *b, const Bank *bank, int light, bool is_stony);
/* Places by their rows, those of one row as they were. */
int *by_row(Arena *arena, const int *rows, int count);

/* What's far off. */
typedef struct {
	int x, peak, foot;
	double left, right; /* how far it reaches to either side at its foot */
	uint32_t seed;
	int look;
	double roughness, snow;
} Mountain;
typedef struct {
	int from, wide, *tops;
} Outline;
Outline mountain_outline(Arena *arena, const Mountain *mountain);
void paint_mountain(const Land *l, const Mountain *mountain, double depth);
enum RangeForm { FORM_CRAGS, FORM_MASSIF, FORM_RIDGE, FORM_SUMMIT };
/* A range right across the picture, or a wooded hill. */
typedef struct {
	int x, foot; /* where it's highest */
	double tall;
	uint32_t seed;
	double depth;
	int turn; /* which way round it is */
} Long;
void paint_range(const Land *l, const Long *range, enum RangeForm form);
void paint_hill(const Land *l, const Long *hill, double tree);
float *overcast_of(const Land *l, const char *id, double layering);
void paint_overcast(const Land *l, const float *clouds, const PixelDeck *deck);
typedef struct {
	double x, y, wide;
	uint32_t seed;
	int side;
} Cloud;
void paint_low_cloud(const Land *l, const float *clouds, const Cloud *at);
void paint_crest_cloud(const Land *l, const float *clouds, const Cloud *at, const int *tops);
void paint_slope_cloud(const Land *l, const Cloud *at);

/* The water. */
double stillness_of(const Land *l);  /* how near to a mirror it is, from 0 where it's stirred to 1 */
int sway_at(const Land *l, int y);   /* how far a row of it is pushed aside */
bool is_water(const Land *l, int ramp);
void paint_water(const Land *l);
/* A pen that paints what stands in the water upside down under its foot too, or under a line of them. */
Pen mirrored(const Land *l, int foot, const int *feet, double share);

void paint_canoe(const Land *l, const PixelThing *thing, int foot, uint32_t seed, double tall);
/* The land of a style lies in stretches, one before the other, each with where its ground is at every column, so whatever is put in
 * the picture finds the ground it stands on. */
typedef struct {
	enum { OF_AIR, OF_WATER, OF_MOUNTAINS, OF_GROUND, OF_DUNES, OF_BLOCKS } sort;
	int *top;
	double depth;
	uint32_t seed;
	Mountain *mountains;
	int count;
	double base, high, apart; /* a dune's foot, how high these are, and how far it is from one to the next */
	double grass;             /* how high it stands, in pixels */
	double tall, share, from, to; /* its trees, how much of it they cover, and the columns they're kept to */
	bool is_misty;            /* mist lies on it, before what stands nearer */
} Stretch;
Stretch *lay_land(const Land *l, int *count);
void paint_stretch(const Land *l, const Stretch *stretch);
/* What stands on the land or in the water. */
typedef struct {
	const PixelThing *thing;
	int on, foot; /* a stretch and a row */
} Standing;
void find_shoals(Land *l, const Standing *standing, int count);
void paint_standing(const Land *l, const Standing *standing, bool is_water);
DrawSprite *land_tree(const Land *l, int look, bool *is_pine); /* or the style's own */
double low_snow(const Land *l); /* on trees and roofs, once it's well down the mountains */
uint32_t seed_of_thing(const Land *l, const PixelThing *thing);

/* The things in a land, somebody's own or what the seed deals, with room for one more. */
PixelThing *pixel_things(Arena *arena, const Pattern *p, int *count);
int side_of_light(uint32_t seed);
bool chimney_of(const Sprite *look, int *x, int *y);

#endif
