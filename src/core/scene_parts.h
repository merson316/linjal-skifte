#ifndef SCENE_PARTS_H
#define SCENE_PARTS_H
#include <math.h>

#include "color.h"
#include "num.h"
#include "scene.h"

/* What the kinds that aren't a mesh share. Only for scene.c, marks.c, contours.c, flow.c, heat.c, dither.c, industrial.c and the files of the later kinds. */

#define TAU 6.283185307179586
#define QUARTER 0.5522847498 /* the handles of a quarter of a circle drawn as one curve */

typedef struct {
	Arena *arena;
	const Pattern *p;
	double w, h;
	Scene scene;
	int room, layer_room;
	double dashes;     /* that lines of changing width have been cut into: a link's could have no end of them */
	double zoom;       /* how near it's shown: curves are as many times finer */
	bool has_backdrop; /* the first item is what the others lie on */
} Maker;

/* An outline or a line as it's being made. */
typedef struct {
	Vec *p;
	int n, room;
} Path;

Item *add_item(Maker *m, enum ItemType type, Rgba color);
/* What's added from here until the next, or the end, is one layer. */
Layer *add_layer(Maker *m);
void end_layer(Maker *m);
void add_backdrop(Maker *m); /* the whole box in the first colour */

void path_add(Maker *m, Path *path, Vec at);
/* A curve from `a` to `d`, without `d`, in steps that lie within 0.05 of it. */
void path_curve(Maker *m, Path *path, Vec a, Vec b, Vec c, Vec d);

void add_outline(Maker *m, Item *item, const Path *path);
void add_ellipse(Maker *m, Item *item, Vec at, double rx, double ry);
int outline_round(Vec *out, Vec at, double radius, int sides, double turn);
/* A mark reaching `radius` from a place. `pick`, from 0 to 1, chooses among mixed ones. */
void add_mark(Maker *m, Item *item, enum Mark mark, Vec at, double radius, double turn, double pick);

Rgba outline_color(const Pattern *pattern); /* of the lines round what's filled */
/* A filled shape with a line round it, in the pattern's own style. It's kept by its place. */
void add_outlined(Maker *m, const Item *filled);

Polys one_line(Maker *m, const Path *path);
/* Lines in the pattern's own style; `how` as for topology_find. */
Item *add_lines(Maker *m, Polys lines, int how, Rgba color, double width);
void set_stroke(Item *line, const Pattern *pattern, double width);

void add_plaid(Maker *m);
void add_scales(Maker *m);
void add_arches(Maker *m);
void add_confetti(Maker *m);
void add_truchet(Maker *m);
void add_contours(Maker *m);
void add_flow(Maker *m);
void add_heatmap(Maker *m);
void add_dither(Maker *m);
void add_industrial(Maker *m);
void add_sashiko(Maker *m);
void add_ridgelines(Maker *m);
void add_weave(Maker *m);
void add_one_line(Maker *m);
void add_op_art(Maker *m);
void add_city(Maker *m);
void add_pixel_land(Maker *m);
void add_guilloche(Maker *m);
void add_engraving(Maker *m);
void add_botanical(Maker *m);
void add_spectrogram(Maker *m);
void add_scanlines(Maker *m);
void add_growth(Maker *m);
void add_split_color(Maker *m);
void add_light_bars(Maker *m);
void add_glass_lights(Maker *m);
void add_ascii(Maker *m);
void add_readouts(Maker *m);
void add_figures(Maker *m);
void add_turing(Maker *m);
void add_circuit_board(Maker *m);
void add_coral(Maker *m);
void add_map(Maker *m);
void add_flux(Maker *m);
void add_carved(Maker *m);
void add_black_hole(Maker *m);
void add_folded(Maker *m);
void add_wireframe(Maker *m);
void add_marbling(Maker *m);
void add_petals(Maker *m);
void add_mid_century(Maker *m);
void add_metro(Maker *m);

void industrial_code(Rng *rng, char out[8]); /* a code as Nu Industrial prints them */

/* The outline of a character `size` tall round 0, 0: one of ASCII_TYPED, or of those that ASCII draws. */
Polys character_outline(Maker *m, char letter, bool is_bold, double size);
/* The same in a face that maps are lettered in, where that has it, and how wide it's set then, for its size. */
enum { FACE_TYPED, FACE_PLAIN, FACE_SERIF, FACE_ITALIC };
Polys letter_outline(Maker *m, char letter, int face, bool is_bold, double size);
double letter_width(char letter, int face);
extern const char MAP_LETTERS[];
extern const uint16_t MAP_WIDTHS[3][64];
extern const uint8_t MAP_STEPS[];

/* What Light bars and Glass lights share. A shape laid as light or as ink, with a line of its own round it if lines are asked for: then as
 * one. Specks over all of it. And whether its colours add up as light. */
void add_blended(Maker *m, const Item *filled, enum Blend blend);
void add_grain(Maker *m, Rgba color, double strength, double size, int seed, enum Blend blend);
bool adds_light(const Pattern *pattern, int mixing);

/* The colour of lines a pattern draws of its own: the one chosen, if there is one. */
static inline Rgba own_line(const Pattern *p, Rgba otherwise) {
	return p->finish.has_line_color ? p->finish.line_color : otherwise;
}

static inline Vec center_at(const Maker *m) {
	return (Vec){m->w * m->p->center_x, m->h * m->p->center_y};
}

static inline double farthest_corner(const Maker *m) {
	Vec at = center_at(m);
	return hypot(fmax(at.x, m->w - at.x), fmax(at.y, m->h - at.y));
}

/* The colours marks are drawn in: all but the first, which is the ground they lie on. */
static inline int mark_count(const Pattern *p) { return p->color_count > 1 ? p->color_count - 1 : 1; }
static inline const Rgba *mark_colors(const Pattern *p) { return &p->colors[p->color_count > 1]; }
static inline Rgba mark_ramp(const Pattern *p, double share) {
	return color_ramp(mark_colors(p), mark_count(p), share);
}

/* Whole pixels about this large over the box, with no colours yet. */
PixelGrid pixel_screen(const Maker *m, double size);

/* From 0 to 1 for a place, the same every time. */
double throw_at(int x, int y, uint32_t seed);

/* An ordered square of thresholds, each twice as fine as the last. */
int bayer(int side, int x, int y);
/* The colour at each place of a grid, by how light it is there: 0 for the ground's. */
typedef struct {
	enum Method method;
	int levels; /* how many colours there are besides the ground's */
	double seed, strength; /* how much of each step between two colours is broken into specks */
} Dithering;
uint8_t *dithered(Arena *arena, const Dithering *as, int columns, int rows, const double *tones);

/* A smooth field of noise, about 0 to 1 anywhere, with hills `scale` apart. */
typedef struct {
	double *values, scale, share[4], whole;
	Vec drift[4]; /* of each octave, in its own grid's squares */
} Noise;
Noise noise_make(Arena *arena, double seed, double scale, double roughness);
/* Has each octave go round a circle of its own: as it was after a whole turn. */
void noise_drift(Noise *noise, double turn, double reach);
double noise_at(const Noise *noise, double x, double y);

/* A line through places with fewer of them, none of those left out further than `tolerance` from
 * it, in place: how many are left. */
int line_simplify(Arena *arena, Vec *spots, int count, double tolerance);

/* A smooth line through places, as Linjal's smoothLineParts: the two handles of the side from place
 * `i` to the next. */
void line_handles(const Vec *spots, int count, bool closed, int i, Vec *out, Vec *into);

/* Where a grid of samples over the box crosses a level. The outermost samples are a step outside it,
 * and hold -1, so every line is closed; they're counted as on its edge. */
typedef struct {
	Vec *spots;
	int n;
	bool closed;
} Contour;
Contour *box_contours(Arena *arena, const double *values, int columns, int rows, double w, double h, double level,
	int *count);
/* The same where samples are `step` apart from 0, 0 on, none taken to be further than `most` unless that's 0. */
Contour *step_contours(Arena *arena, const double *values, int columns, int rows, double step, Vec most, double level, int *count);
/* And where they're spread evenly over a rectangle round 0, 0. With a rim, another sample lies past each side, on no line. */
Contour *field_contours(Arena *arena, const double *values, int columns, int rows, double wide, double tall, bool has_rim, double level, int *count);
bool contour_holds(const Contour *outline, Vec at);

#endif
