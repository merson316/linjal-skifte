#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "icons.h"
#include "own.h"
#include "scene_parts.h"

/* Nu Industrial, Linjal's patternNuIndustrial.ts: the marks a machine is covered in, all on one grid
 * and in flat colours. The random numbers are drawn in Linjal's order: each moves the next along.
 *
 * What's drawn is gathered by how high it lies and its colour, so a sheet of hundreds of marks is a
 * dozen or two of items. */

#define MOST_PLACES 520 /* cells in a sheet: smaller ones are drawn as small as this allows */
#define COUNT(list) ((int)(sizeof(list) / sizeof *(list)))
#define TEXT_ROOM 64

typedef struct {
	double x, y, w, h;
} Rect;

/* What lies on what: fields and tapes at 0, guides at 0.25, plates at 0.5, guides over plates at 1, then
 * what's printed on them and what's printed on that. */
enum Sort { FILLS, LINES, DOTS };

/* What's of one level and colour, and of one width or size. */
typedef struct {
	enum Sort sort;
	double level, width; /* to a hundredth */
	Rgba color;
	enum Mark mark;
	Loops loops;
	Chain *chains;
	Vec *spots;
	int count, room; /* of either */
} Group;

typedef struct {
	Rect rect;
	Rgba color;
} Plate;

typedef struct {
	int columns, rows;
	double across, down; /* a cell's sides */
	double cell;
	bool *taken;
} Grid;

typedef struct {
	int column, row, wide, tall;
} Spot;

typedef struct {
	const Pattern *p;
	const Industrial *n;
	Arena *arena; /* of its own: only what's drawn in the end is kept longer */
	Glyphs *glyphs;
	double w, h, flow, unit; /* an eighth of a cell, which every detail is measured in */
	Grid grid;
	Group *groups;
	int group_count, group_room;
	Plate *plates;
	int plate_count, plate_room;
	Loops outlines;
} Sheet;

/* What a mark is drawn with. */
typedef struct {
	Sheet *s;
	Rng *rng;
	double unit, level;
	Rgba ground, ink, accent;
} Pen;

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double wrapped(double x) { return fmod(fmod(x, 1) + 1, 1); }
static bool alike(Rgba a, Rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

static int pick(Rng *rng, int count) {
	int at = (int)(rng_next(rng) * count);
	return at < count ? at : count - 1;
}
#define PICK(rng, ...) (((const double[]){__VA_ARGS__})[pick(rng, COUNT(((const double[]){__VA_ARGS__})))])

/* --- What's drawn, gathered --- */

/* As JavaScript writes a number with two decimals: a half goes up. */
static double hundredths(double x) { return (double)floorl((long double)x * 100 + 0.5L) / 100.0; }

static Group *group_of(Sheet *s, enum Sort sort, double level, Rgba color, double width, enum Mark mark) {
	for (int i = 0; i < s->group_count; i++) {
		Group *g = &s->groups[i];
		if (g->sort == sort && g->level == level && alike(g->color, color) && g->width == width && g->mark == mark) return g;
	}
	if (s->group_count == s->group_room) {
		s->group_room = s->group_room ? s->group_room * 2 : 32;
		Group *grown = arena_alloc(s->arena, (size_t)s->group_room * sizeof(Group));
		if (s->group_count) memcpy(grown, s->groups, (size_t)s->group_count * sizeof(Group));
		s->groups = grown;
	}
	Group *g = &s->groups[s->group_count++];
	*g = (Group){.sort = sort, .level = level, .width = width, .color = color, .mark = mark};
	return g;
}

static void fill(Sheet *s, double level, Rgba color, Loops loops) {
	loops_join(s->arena, &group_of(s, FILLS, level, color, 0, M_MIXED)->loops, loops);
}

static void fill_one(Sheet *s, double level, Rgba color, Loop loop) {
	loops_add(s->arena, &group_of(s, FILLS, level, color, 0, M_MIXED)->loops, loop);
}

/* A line of one width, straight from place to place. */
static void line(Sheet *s, double level, Rgba color, double width, const Vec *spots, int count, bool closed) {
	Group *g = group_of(s, LINES, level, color, hundredths(width), M_MIXED);
	if (g->count == g->room) {
		g->room = g->room ? g->room * 2 : 16;
		Chain *grown = arena_alloc(s->arena, (size_t)g->room * sizeof(Chain));
		if (g->count) memcpy(grown, g->chains, (size_t)g->count * sizeof(Chain));
		g->chains = grown;
	}
	Vec *kept = arena_alloc(s->arena, (size_t)count * sizeof(Vec));
	memcpy(kept, spots, (size_t)count * sizeof(Vec));
	g->chains[g->count++] = (Chain){.p = kept, .n = count, .closed = closed};
}

static void dots(Sheet *s, double level, Rgba color, enum Mark mark, double size, const Vec *spots, int count) {
	Group *g = group_of(s, DOTS, level, color, hundredths(size), mark);
	if (g->count + count > g->room) {
		g->room = (g->count + count) * 2;
		Vec *grown = arena_alloc(s->arena, (size_t)g->room * sizeof(Vec));
		if (g->count) memcpy(grown, g->spots, (size_t)g->count * sizeof(Vec));
		g->spots = grown;
	}
	memcpy(&g->spots[g->count], spots, (size_t)count * sizeof(Vec));
	g->count += count;
}

/* An outline with its curves cut into straight sides, going round as a clock's hands do, or the other
 * way if it's a hole. */
static Path flattened(Maker *m, const Loop *loop) {
	Path path = {0};
	for (int i = 0; i < loop->n; i++) {
		Node a = loop->v[i], b = loop->v[(i + 1) % loop->n];
		if (a.has_out || b.has_into)
			path_curve(m, &path, a.at, (Vec){a.at.x + a.out.x, a.at.y + a.out.y}, (Vec){b.at.x + b.into.x, b.at.y + b.into.y}, b.at);
		else path_add(m, &path, a.at);
	}
	double area = poly_signed_area((Poly){path.p, path.n});
	if (loop->hole ? area > 0 : area < 0)
		for (int i = 0, k = path.n - 1; i < k; i++, k--) {
			Vec kept = path.p[i];
			path.p[i] = path.p[k];
			path.p[k] = kept;
		}
	return path;
}

static void add_group(Maker *m, const Group *g) {
	if (g->sort == FILLS) {
		Item *item = add_item(m, I_FILL, g->color);
		for (int i = 0; i < g->loops.n; i++) {
			Path path = flattened(m, &g->loops.v[i]);
			add_outline(m, item, &path);
		}
		return;
	}
	if (g->sort == LINES) {
		Item *item = add_item(m, I_LINE, g->color);
		Chain *chains = arena_alloc(m->arena, (size_t)g->count * sizeof(Chain));
		for (int i = 0; i < g->count; i++) {
			chains[i] = g->chains[i];
			chains[i].p = arena_alloc(m->arena, (size_t)chains[i].n * sizeof(Vec));
			memcpy(chains[i].p, g->chains[i].p, (size_t)chains[i].n * sizeof(Vec));
		}
		item->chains = chains;
		item->chain_count = g->count;
		item->width = g->width;
		item->cap = CAP_BUTT;
		item->miters = true;
		return;
	}
	Item *item = add_item(m, I_DOTS, g->color);
	Vec *spots = arena_alloc(m->arena, (size_t)g->count * sizeof(Vec));
	memcpy(spots, g->spots, (size_t)g->count * sizeof(Vec));
	item->mark = g->mark;
	item->size = clamp(g->width, 0.5, 200);
	item->spots = spots;
	item->spot_count = g->count;
}

/* --- Colours --- */

/* How light a colour looks, for telling whether one can be read on another. */
static double light_of(Rgba c) {
	const double parts[3] = {c.r, c.g, c.b}, weights[3] = {0.2126, 0.7152, 0.0722};
	double light = 0;
	for (int i = 0; i < 3; i++)
		light += weights[i] * (parts[i] / 255 <= 0.04 ? parts[i] / 3294 : pow((parts[i] / 255 + 0.055) / 1.055, 2.4));
	return light;
}

static double contrast(Rgba one, Rgba other) {
	double a = light_of(one) + 0.05, b = light_of(other) + 0.05;
	return fmax(a, b) / fmin(a, b);
}

/* The colour that reads best on another, and the others that can be read on it at all. */
typedef struct {
	Rgba ink, accents[MOST_COLORS];
	int count;
} Inks;

static Inks inks_on(Rgba ground, const Pattern *p) {
	Inks inks = {.ink = ground, .accents = {ground}, .count = 1};
	double most = -1;
	for (int i = 0; i < p->color_count; i++) {
		double reads = contrast(p->colors[i], ground);
		if (!alike(p->colors[i], ground) && reads > most) most = reads, inks.ink = p->colors[i];
	}
	if (most < 0) return inks;
	inks.count = 0;
	for (int i = 0; i < p->color_count; i++)
		if (!alike(p->colors[i], ground) && !alike(p->colors[i], inks.ink) && contrast(p->colors[i], ground) > 1.7)
			inks.accents[inks.count++] = p->colors[i];
	if (!inks.count) inks.accents[inks.count++] = inks.ink;
	return inks;
}

/* The grounds that something lies across. */
typedef struct {
	Rgba colors[MOST_COLORS + 1];
	int count;
} Grounds;

static void add_ground(Grounds *grounds, Rgba color) {
	for (int i = 0; i < grounds->count; i++)
		if (alike(grounds->colors[i], color)) return;
	grounds->colors[grounds->count++] = color;
}

static double worst_of(const Grounds *grounds, Rgba color) {
	double worst = HUGE_VAL;
	for (int i = 0; i < grounds->count; i++) worst = fmin(worst, contrast(color, grounds->colors[i]));
	return worst;
}

/* The ink for what lies across them: the colour whose worst contrast with them is best. */
static Rgba ink_across(const Grounds *grounds, const Pattern *p, double *worst) {
	Rgba ink = p->colors[0];
	*worst = worst_of(grounds, ink);
	for (int i = 1; i < p->color_count; i++) {
		double other = worst_of(grounds, p->colors[i]);
		if (other > *worst) *worst = other, ink = p->colors[i];
	}
	return ink;
}

/* Where to start in a list, by a share of the way through it. */
static int first_of(double share, int count) { return (int)fmin(floor(share * count), count - 1); }

/* The colour of the plate on top at a place, or the sheet's own. */
static Rgba ground_at(const Sheet *s, double x, double y) {
	for (int i = s->plate_count - 1; i >= 0; i--) {
		Rect r = s->plates[i].rect;
		if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) return s->plates[i].color;
	}
	return s->p->colors[0];
}

static Grounds grounds_of(const Sheet *s, Rect r) {
	static const double steps[5] = {0.01, 0.25, 0.5, 0.75, 0.99};
	Grounds grounds = {0};
	for (int u = 0; u < 5; u++)
		for (int v = 0; v < 5; v++) add_ground(&grounds, ground_at(s, r.x + r.w * steps[u], r.y + r.h * steps[v]));
	return grounds;
}

static Pen pen_on(Sheet *s, Rng *rng, Rgba on, double level) {
	Inks inks = inks_on(on, s->p);
	Pen pen = {.s = s, .rng = rng, .unit = s->unit, .level = level, .ground = on, .ink = inks.ink, .accent = inks.ink};
	/* The colour a share of the way through them, or the next after it that can be read: one that
	 * no longer can changes only what had it. */
	int count = s->p->color_count, first = first_of(rng_next(rng), count);
	for (int i = 0; i < count; i++) {
		Rgba color = s->p->colors[(first + i) % count];
		for (int k = 0; k < inks.count; k++)
			if (alike(inks.accents[k], color)) {
				pen.accent = color;
				return pen;
			}
	}
	return pen;
}

/* --- Words --- */

static const char *const WORDS[] = {"VENT", "LOCK", "INLET", "OUTLET", "VALVE", "PORT", "CORE", "CHECK", "HOLD", "SEAL",
	"INTAKE", "COOLANT", "UNIT", "SERVICE", "RELEASE", "STERILE", "FRAGILE", "PRESSURE", "HATCH", "RESET"};

static const char *word_of(Rng *rng) { return WORDS[pick(rng, COUNT(WORDS))]; }

static void digits_of(Rng *rng, int count, char *out) {
	for (int i = 0; i < count; i++) out[i] = (char)('0' + (int)(rng_next(rng) * 10));
	out[count] = 0;
}

/* Numbers that say something else to some, never shown as a code. */
static bool is_loaded(const char *text) {
	static const char *const loaded[] = {"88", "14", "18", "69", "666", "420"};
	char digits[TEXT_ROOM];
	int n = 0;
	for (; *text; text++)
		if (*text >= '0' && *text <= '9') digits[n++] = *text;
	digits[n] = 0;
	for (int i = 0; i < COUNT(loaded); i++)
		if (strstr(digits, loaded[i])) return true;
	return false;
}

enum { CODE_ROOM = 8 };
static void any_code(Rng *rng, char out[CODE_ROOM]) {
	char letter = "ABCDEFGHJKLMNPRSTUVWXYZ"[pick(rng, 23)], made[4][CODE_ROOM * 2], one[4], two[4];
	digits_of(rng, 2, one);
	snprintf(made[0], sizeof made[0], "%c-%s", letter, one);
	digits_of(rng, 1, one), digits_of(rng, 2, two);
	snprintf(made[1], sizeof made[0], "%c%s/%s", letter, one, two);
	digits_of(rng, 2, one), digits_of(rng, 1, two);
	snprintf(made[2], sizeof made[0], "%s.%s", one, two);
	digits_of(rng, 3, one);
	snprintf(made[3], sizeof made[0], "%s-%c", one, letter);
	/* Six letters at most. */
	snprintf(out, CODE_ROOM, "%.7s", made[pick(rng, 4)]);
}

static void two_digits(Rng *rng, char out[CODE_ROOM]) { digits_of(rng, 2, out); }

/* What's thrown until it's one that says nothing. */
static void plain_of(Rng *rng, void (*made)(Rng *, char *), char out[CODE_ROOM]) {
	for (int tries = 0; tries < 12; tries++) {
		made(rng, out);
		if (!is_loaded(out)) return;
	}
	strcpy(out, "07");
}

void industrial_code(Rng *rng, char out[CODE_ROOM]) { plain_of(rng, any_code, out); }

typedef struct {
	int font;
	double tall, stretch, spacing; /* how tall a capital is, and how much wider than drawn: 0 for as drawn */
	bool upright; /* up the side */
} Lettering;

/* Sets words with their top left at a place; gives how long they came out. */
static double write_text(const Pen *pen, const char *text, double x, double y, Lettering how) {
	Sheet *s = pen->s;
	double tall = how.tall, stretch = how.stretch > 0 ? how.stretch : 1;
	double wide = letters_width(text, how.font, how.spacing) * tall * stretch;
	Place place = how.upright ? (Place){x + tall, y + wide, tall * stretch, tall, -TAU / 4} : (Place){x, y + tall, tall * stretch, tall, 0};
	fill(s, pen->level, pen->ink, loops_placed(s->arena, letters_of(s->arena, s->glyphs, text, how.font, how.spacing), place));
	return wide;
}

/* How tall words must be to be no longer than there's room for. */
static double tall_to_fit(const char *text, int font, double room, double most, double stretch) {
	return fmin(most, room / fmax(letters_width(text, font, 0) * stretch, 0.1));
}

/* --- Marks --- */

static Loop box(const Pen *pen, double x, double y, double w, double h) { return loop_box(pen->s->arena, x, y, w, h, false); }

static Loop placed_one(Sheet *s, Loop loop, Place place) { return loops_placed(s->arena, (Loops){&loop, 1, 1}, place).v[0]; }

static int cut_across(const Vec *from, int count, double edge, bool left, Vec *out) {
	int n = 0;
	for (int i = 0; i < count; i++) {
		Vec a = from[i], b = from[(i + 1) % count];
		bool a_in = left ? a.x >= edge : a.x <= edge, b_in = left ? b.x >= edge : b.x <= edge;
		if (a_in) out[n++] = a;
		if (a_in != b_in && a.x != edge && b.x != edge)
			out[n++] = (Vec){edge, a.y + ((b.y - a.y) * (edge - a.x)) / (b.x - a.x)};
	}
	return n;
}

/* Slanted stripes across a box, `share` of each step filled. They run on by as many whole steps a loop
 * as come nearest to `pace`, so fine ones go as fast as coarse ones. */
static void hatching(Sheet *s, double level, Rgba color, Rect r, double step, double share, double pace) {
	Loops loops = {0};
	double on = fmod(s->flow * fmax(js_round(pace / step), 1), 1);
	for (double at = -step; at < r.w + r.h + step; at += step) {
		double from = r.x + at + on * step, to = from + step * share;
		/* It leans left as it goes down. */
		const Vec corners[4] = {{from, r.y}, {to, r.y}, {to - r.h, r.y + r.h}, {from - r.h, r.y + r.h}};
		Vec cut[8], left[16];
		int n = cut_across(left, cut_across(corners, 4, r.x, true, left), r.x + r.w, false, cut);
		if (n > 2) loops_add(s->arena, &loops, loop_of(s->arena, cut, n, false));
	}
	fill(s, level, color, loops);
}

static Loops icon_thrown(const Sheet *s, double seed) { return icon_of(s->arena, seed, s->flow, s->n->icon_set); }

/* An icon's outline as short straight sides. */
static void add_icon_line(const Pen *pen, Rgba color, const Loop *loop) {
	Vec *spots = arena_alloc(pen->s->arena, (size_t)loop->n * 8 * sizeof(Vec));
	int n = 0;
	for (int i = 0; i < loop->n; i++) {
		Node a = loop->v[i], b = loop->v[(i + 1) % loop->n];
		if (!a.has_out && !b.has_into) {
			spots[n++] = a.at;
			continue;
		}
		Vec c1 = {a.at.x + a.out.x, a.at.y + a.out.y}, c2 = {b.at.x + b.into.x, b.at.y + b.into.y};
		for (int step = 0; step < 8; step++) {
			double t = step / 8.0, u = 1 - t, wa = u * u * u, wb = 3 * u * u * t, wc = 3 * u * t * t, wd = t * t * t;
			spots[n++] = (Vec){wa * a.at.x + wb * c1.x + wc * c2.x + wd * b.at.x, wa * a.at.y + wb * c1.y + wc * c2.y + wd * b.at.y};
		}
	}
	line(pen->s, pen->level, color, fmax(pen->unit * 0.14, 0.75), spots, n, true);
}

static void icon_mark(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	double x = r.x + r.w / 2, y = r.y + r.h / 2, half = fmin(r.w, r.h) / 2;
	Loops loops = icon_thrown(s, floor(rng_next(pen->rng) * 1e6));
	double style = rng_next(pen->rng);
	Rgba color = rng_next(pen->rng) < 0.3 ? pen->accent : pen->ink;
	enum IconStyle wanted = s->n->icon_style;
	if (wanted == ICON_MIXED) wanted = style < 0.62 ? ICON_SOLID : style < 0.88 ? ICON_PLATE : ICON_OUTLINE;
	double scale = half * (wanted == ICON_PLATE ? (style < 0.75 ? 0.66 : 0.58) : wanted == ICON_OUTLINE ? 0.94 : 1);
	loops = loops_placed(s->arena, loops, (Place){x, y, scale, scale, 0});
	if (wanted == ICON_PLATE) {
		fill_one(s, pen->level, color, style < 0.75 ?
			loop_cut_box(s->arena, x - half, y - half, half * 2, half * 2, half * 0.3, CUT_TOP_RIGHT, false) :
			loop_circle(s->arena, (Vec){x, y}, half, false));
		loops_invert(loops);
	}
	if (wanted != ICON_OUTLINE) fill(s, pen->level, color, loops);
	else
		for (int i = 0; i < loops.n; i++) add_icon_line(pen, color, &loops.v[i]);
}

/* Bars of different widths, with their number under them. */
static void barcode(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	double unit = pen->unit, thin = fmax(unit * 0.16, 1);
	bool is_tall = r.h > r.w * 1.3;
	double along = is_tall ? r.h : r.w, across = is_tall ? r.w : r.h, digits = unit * 0.5;
	double tall = fmin(across - digits * 1.8, along * 0.7);
	Loops loops = {0};
	for (double at = 0; at < along;) {
		double wide = fmin(PICK(pen->rng, 1, 1, 2, 3) * thin, along - at);
		loops_add(s->arena, &loops, is_tall ? box(pen, r.x, r.y + at, tall, wide) : box(pen, r.x + at, r.y, wide, tall));
		at += wide + PICK(pen->rng, 1, 1, 2, 3) * thin;
	}
	fill(s, pen->level, pen->ink, loops);
	char number[16];
	digits_of(pen->rng, (int)fmax(fmin(floor(along / (digits * 0.95)), 14), 1), number);
	if (is_tall) write_text(pen, number, r.x + tall + digits * 0.7, r.y, (Lettering){.font = FONT_MONO, .tall = digits, .upright = true});
	else write_text(pen, number, r.x, r.y + tall + digits * 0.7, (Lettering){.font = FONT_MONO, .tall = digits});
	double start = rng_next(pen->rng);
	if (start >= 0.5) return;
	/* The reader's light, there and back. */
	double at = (1 - fabs(fmod(s->flow + start, 1) * 2 - 1)) * (along - thin * 2);
	fill_one(s, pen->level + 1, pen->accent, is_tall ? box(pen, r.x - unit * 0.4, r.y + at, tall + unit * 0.8, thin * 2) :
		box(pen, r.x + at, r.y - unit * 0.4, thin * 2, tall + unit * 0.8));
}

/* A square of cells some machine can read. */
static void matrix(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	double side = fmin(r.w, r.h) / 2 * 2;
	int count = (int)clamp(js_round(side / (pen->unit * 0.55)), 7, 18);
	bool cells[18 * 18];
	for (int i = 0; i < count * count; i++) cells[i] = rng_next(pen->rng) < 0.5;
	/* Solid along two sides and every other cell along the others, so it reads as one block. */
	for (int row = 0; row < count; row++)
		for (int column = 0; column < count; column++) {
			bool *cell = &cells[row * count + column];
			if (column == 0 || row == count - 1) *cell = true;
			else if (row == 0) *cell = column % 2 == 0;
			else if (column == count - 1) *cell = row % 2 == 1;
		}
	fill(s, pen->level, pen->ink, loops_of_cells(s->arena, cells, count, count, r.x, r.y, side / count));
}

/* Columns of numbers in pairs or threes. */
static void readout(const Pen *pen, Rect r) {
	double tall = pen->unit * 0.52, step = tall * 1.75;
	int rows = (int)clamp(floor(r.h / step), 1, 7);
	bool hex = rng_next(pen->rng) < 0.5;
	int group = hex ? 2 : 3;
	double wide = tall * 0.83 * (group + 1);
	int columns = (int)clamp(floor((r.w + tall * 0.8) / wide), 1, 8);
	for (int row = 0; row < rows; row++) {
		int filled = row == rows - 1 && rows > 1 ? (int)ceil(rng_next(pen->rng) * columns) : columns;
		char text[TEXT_ROOM] = "";
		for (int i = 0; i < filled; i++) {
			double at = rng_next(pen->rng);
			/* Some count on as the loop goes, and are back where they were at its end. */
			double now = at + (at < 0.4 ? floor(pen->s->flow * 12) / 12 : 0);
			int value = (int)floor(fmod(now, 1) * (hex ? 256 : 1000));
			size_t length = strlen(text);
			snprintf(text + length, sizeof text - length, hex ? "%s%02X" : "%s%03d", i ? " " : "", value);
		}
		write_text(pen, text, r.x, r.y + row * step, (Lettering){.font = FONT_MONO, .tall = tall});
	}
}

/* A rule with its steps marked, and where it stands. */
static void ruler(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	bool is_tall = r.h > r.w;
	double unit = pen->unit, along = is_tall ? r.h : r.w, step = unit * 0.5, thin = fmax(unit * 0.1, 0.75);
	int count = (int)floor(along / step), first = (int)floor(rng_next(pen->rng) * 9);
	Loops loops = {0};
	for (int i = 0; i <= count; i++) {
		double tall = unit * (i % 10 == 0 ? 1.5 : i % 5 == 0 ? 1 : 0.55);
		loops_add(s->arena, &loops, is_tall ? box(pen, r.x + 0, r.y + i * step, tall, thin) : box(pen, r.x + i * step, r.y + 0, thin, tall));
		if (i % 10 == 0 && (i + 3) * step < along) {
			char text[16];
			snprintf(text, sizeof text, "%02d", first + i / 10);
			Lettering how = {.font = FONT_MONO, .tall = unit * 0.5};
			if (is_tall) write_text(pen, text, r.x + unit * 1.8, r.y + i * step, how);
			else write_text(pen, text, r.x + i * step + unit * 0.3, r.y + unit * 1.1, how);
		}
	}
	fill(s, pen->level, pen->ink, loops);
	double at = rng_next(pen->rng), stands = clamp(at + (sin(TAU * (s->flow + at)) - sin(TAU * at)) * 0.3, 0, 1);
	Loop pointer = loop_of(s->arena, (Vec[]){{0, 0}, {0.5, 0.9}, {-0.5, 0.9}}, 3, false);
	double scale = unit * 0.8;
	fill_one(s, pen->level, pen->accent, placed_one(s, pointer, is_tall ?
		(Place){r.x + unit * 2.9, r.y + stands * count * step, scale, scale, -TAU / 4} :
		(Place){r.x + stands * count * step, r.y + unit * 1.9, scale, scale, 0}));
}

/* A dial: steps round it, an arc as far as it reads, a hand. */
static void dial(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	double x = r.x + r.w / 2, y = r.y + r.h / 2, half = fmin(r.w, r.h) / 2;
	static const double sweeps[3][2] = {{TAU * 0.375, TAU * 0.75}, {TAU * 0.5, TAU * 0.5}, {-TAU * 0.25, TAU}};
	int kind = pick(pen->rng, 3), ticks = (int)PICK(pen->rng, 24, 36, 48);
	double from = sweeps[kind][0], sweep = sweeps[kind][1];
	bool round = kind == 2;
	Loops loops = {0};
	for (int i = 0; i < ticks + !round; i++) {
		bool longer = i % (ticks / 12) == 0;
		Loop tick = longer ? box(pen, 0.8, -0.012, 0.2, 0.024) : box(pen, 0.89, -0.007, 0.11, 0.014);
		loops_add(s->arena, &loops, placed_one(s, tick, (Place){x, y, half, half, from + (sweep * i) / ticks}));
	}
	double start = rng_next(pen->rng) * 0.8 + 0.1;
	double reads = round ? start + s->flow : clamp(start + (sin(TAU * (s->flow + start)) - sin(TAU * start)) * 0.3, 0.02, 0.98);
	double lit = round ? start : reads;
	fill(s, pen->level, pen->ink, loops);
	fill_one(s, pen->level, pen->accent, loop_band(s->arena, (Vec){x, y}, half * 0.72, half * 0.56, from, from + sweep * lit));
	Loop hand = loop_of(s->arena, (Vec[]){{0.17, -0.035}, {0.5, -0.012}, {0.5, 0.012}, {0.17, 0.035}}, 4, false);
	fill_one(s, pen->level, pen->ink, placed_one(s, hand, (Place){x, y, half, half, from + sweep * reads}));
	fill_one(s, pen->level, pen->ink, loop_circle(s->arena, (Vec){x, y}, half * 0.14, false));
	fill_one(s, pen->level, pen->ink, loop_circle(s->arena, (Vec){x, y}, half * 0.06, true));
}

/* Bars that show how much of each there is. */
static void levels(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	bool is_tall = r.h > r.w * 1.2;
	double unit = pen->unit, along = is_tall ? r.h : r.w, across = is_tall ? r.w : r.h;
	int rows = (int)clamp(floor(across / (unit * 1.1)), 1, 6), parts = (int)clamp(floor(along / (unit * 0.6)), 4, 32);
	double step = across / rows, wide = along / parts;
	for (int row = 0; row < rows; row++) {
		double start = rng_next(pen->rng);
		bool hot = rng_next(pen->rng) < 0.25;
		double full = clamp(0.15 + start * 0.8 + (sin(TAU * (s->flow + start)) - sin(TAU * start)) * 0.2, 0.05, 1);
		double lit = js_round(full * parts), tall = fmin(step * 0.55, unit * 0.9);
		for (int i = 0; i < parts; i++) {
			/* What isn't lit is a mark to say where it would be. */
			double high = i < lit ? tall : tall * 0.2, at = i * wide, off = row * step + tall - high;
			fill_one(s, pen->level, hot ? pen->accent : pen->ink, is_tall ?
				box(pen, r.x + off, r.y + along - at - wide * 0.7, high, wide * 0.7) : box(pen, r.x + at, r.y + off, wide * 0.7, high));
		}
	}
}

static void hatch(const Pen *pen, Rect r) {
	double step = pen->unit * PICK(pen->rng, 0.5, 0.5, 0.8, 2);
	Rgba color = rng_next(pen->rng) < 0.3 ? pen->accent : pen->ink;
	hatching(pen->s, pen->level, color, r, step, 0.5, pen->unit * 8);
}

static void checker(const Pen *pen, Rect r) {
	double side = pen->unit * PICK(pen->rng, 0.35, 0.5, 1);
	int columns = (int)fmax(floor(r.w / side), 1), rows = (int)fmax(floor(fmin(r.h, r.w) / side), 1);
	/* A hair smaller than its square, so corners that meet don't join. */
	for (int row = 0; row < rows; row++)
		for (int column = row % 2; column < columns; column += 2)
			fill_one(pen->s, pen->level, pen->ink, box(pen, r.x + column * side, r.y + row * side, side * 0.995, side * 0.995));
}

/* Specks that shrink from one side to the other. */
static void ramp(const Pen *pen, Rect r) {
	enum { STEPS = 7 };
	double step = pen->unit * PICK(pen->rng, 0.5, 0.65, 0.9);
	int columns = (int)fmax(floor(r.w / step), 1), rows = (int)fmax(floor(r.h / step), 1);
	enum Mark shape = (const enum Mark[]){M_SQUARE, M_CIRCLE, M_CROSS}[pick(pen->rng, 3)];
	int way = pick(pen->rng, 3);
	Rgba color = rng_next(pen->rng) < 0.35 ? pen->accent : pen->ink;
	Vec *spots = arena_alloc(pen->s->arena, (size_t)columns * rows * sizeof(Vec));
	uint8_t *sizes = arena_alloc(pen->s->arena, (size_t)columns * rows);
	for (int i = 0; i < columns * rows; i++) {
		double u = (i % columns + 0.5) / columns, v = (i / columns + 0.5) / rows;
		double share = way == 0 ? u : way == 1 ? 1 - v : fmin(hypot(u * 2 - 1, v * 2 - 1), 1);
		/* There and back once a loop, from where it is at rest. */
		double tone = 1 - fabs(fmod(share / 2 + pen->s->flow, 1) * 2 - 1);
		sizes[i] = (uint8_t)fmin(floor((1 - tone) * STEPS), STEPS - 1);
	}
	for (int size = 0; size < STEPS; size++) {
		int n = 0;
		for (int i = 0; i < columns * rows; i++)
			if (sizes[i] == size) spots[n++] = (Vec){r.x + (i % columns + 0.5) * step, r.y + (i / columns + 0.5) * step};
		if (n) dots(pen->s, pen->level, color, shape, step * lerp(0.14, 0.9, size / (STEPS - 1.0)), spots, n);
	}
}

/* Grooves side by side that all step aside at the same place. */
static void ribs(const Pen *pen, Rect r) {
	double step = pen->unit * PICK(pen->rng, 0.5, 0.75);
	bool is_tall = r.h > r.w;
	double along = is_tall ? r.h : r.w, across = is_tall ? r.w : r.h, jog = fmin(across * 0.35, along * 0.3);
	int count = (int)fmax(floor((across - jog) / step), 1);
	double at = along * (0.2 + rng_next(pen->rng) * 0.3);
	double back = at + jog + (along - at - jog * 2) * (0.3 + rng_next(pen->rng) * 0.5);
	bool returns = rng_next(pen->rng) < 0.6 && back + jog < along, flipped = rng_next(pen->rng) < 0.5;
	double lean = tan(TAU / 16);
	Rgba color = rng_next(pen->rng) < 0.4 ? pen->accent : pen->ink;
	for (int i = 0; i <= count; i++) {
		double y = i * step, late = i * step * lean;
		Vec spots[6] = {{0, y}, {at - late, y}, {at - late + jog, y + jog}, {along, y + jog}};
		if (returns) {
			spots[3] = (Vec){back + late, y + jog};
			spots[4] = (Vec){back + late + jog, y};
			spots[5] = (Vec){along, y};
		}
		int n = returns ? 6 : 4;
		for (int k = 0; k < n; k++) {
			double off = flipped ? across - spots[k].y : spots[k].y;
			spots[k] = is_tall ? (Vec){r.x + off, r.y + spots[k].x} : (Vec){r.x + spots[k].x, r.y + off};
		}
		line(pen->s, pen->level, color, fmax(step * 0.4, 0.6), spots, n, false);
	}
}

/* A code in letters as large as fit. */
static void code(const Pen *pen, Rect r) {
	char text[CODE_ROOM];
	industrial_code(pen->rng, text);
	double unit = pen->unit;
	bool upright = r.h > r.w * 1.4;
	double along = upright ? r.h : r.w, across = upright ? r.w : r.h;
	int look = pick(pen->rng, 3), font = look == 2 ? FONT_POSTER : FONT_GROTESK;
	double stretch = look == 1 ? 1.35 : 1, tall = tall_to_fit(text, font, along, across * 0.9, stretch);
	write_text(pen, text, r.x, r.y, (Lettering){.font = font, .tall = tall, .stretch = stretch, .upright = upright});
	if (upright || across - tall <= unit * 1.4) return;
	double small = unit * 0.5;
	write_text(pen, word_of(pen->rng), r.x, r.y + tall + unit * 0.7, (Lettering){.font = FONT_MONO, .tall = small});
	Rgba color = rng_next(pen->rng) < 0.5 ? pen->accent : pen->ink;
	fill_one(pen->s, pen->level, color, box(pen, r.x + along * 0.55, r.y + tall + unit * 0.7, along * 0.45, small));
}

/* A word with what it's about under it, in small print. */
static void label(const Pen *pen, Rect r) {
	double unit = pen->unit;
	const char *word = word_of(pen->rng);
	bool upright = r.h > r.w * 1.4;
	double along = upright ? r.h : r.w, across = upright ? r.w : r.h;
	double tall = tall_to_fit(word, FONT_GROTESK, along, fmin(across * 0.45, unit * 2.6), 1);
	write_text(pen, word, r.x, r.y, (Lettering){.font = FONT_GROTESK, .tall = tall, .upright = upright});
	double small = unit * 0.45, room = floor((across - tall - unit * 0.6) / (small * 1.7));
	for (int i = 0; i < fmin(room, 3); i++) {
		char text[TEXT_ROOM], number[4], its[CODE_ROOM];
		const char *about = word_of(pen->rng);
		digits_of(pen->rng, 3, number);
		industrial_code(pen->rng, its);
		snprintf(text, sizeof text, "%s %s/%s", about, number, its);
		double off = tall + unit * 0.6 + i * small * 1.7, fit = fmax(floor(along / (small * 0.83)), 1);
		if (fit < (double)strlen(text)) text[(int)fit] = 0;
		for (size_t end = strlen(text); end && text[end - 1] == ' '; end--) text[end - 1] = 0;
		write_text(pen, text, r.x + (upright ? off : 0), r.y + (upright ? 0 : off),
			(Lettering){.font = FONT_MONO, .tall = small, .upright = upright});
	}
}

/* Arrows one after another; as the loop goes, each lights in turn. */
static void arrows(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	bool is_tall = r.h > r.w;
	double along = is_tall ? r.h : r.w, across = is_tall ? r.w : r.h;
	/* Three at least, so they show a way rather than stand as a mark. */
	double tall = fmin(across, along / 2.5), step = tall * 0.62;
	int count = (int)fmax(floor((along - tall * 0.5) / step), 3);
	double turn = is_tall ? PICK(pen->rng, TAU / 4, -TAU / 4) : PICK(pen->rng, 0, TAU / 2);
	/* None is lit at rest, and then each in turn, twice a loop. */
	int lit = (int)floor(s->flow * (count + 1) * 2) % (count + 1) - 1;
	for (int i = 0; i < count; i++) {
		double at = (i - (count - 1) / 2.0) * (step / tall) * 2;
		Loop one = loop_of(s->arena, (Vec[]){{at - 0.6, -1}, {at, -1}, {at + 0.6, 0}, {at, 1}, {at - 0.6, 1}, {at, 0}}, 6, false);
		fill_one(s, pen->level, i == lit ? pen->accent : pen->ink,
			placed_one(s, one, (Place){r.x + r.w / 2, r.y + r.h / 2, tall / 2, tall / 2, turn}));
	}
}

enum MarkSort { ICON, CODE, GAUGE, TEXTURE, LETTERING };
typedef struct {
	enum MarkSort sort;
	void (*draw)(const Pen *, Rect);
	double shortest, longest; /* how many times as long as wide its room may be */
} MarkKind;
static const MarkKind MARKS[] = {{ICON, icon_mark, 1, 1.2}, {CODE, barcode, 1.4, 8}, {CODE, matrix, 1, 1.5},
	{CODE, readout, 1, 6}, {GAUGE, ruler, 2, 99}, {GAUGE, dial, 1, 1.2}, {GAUGE, levels, 1, 8}, {TEXTURE, hatch, 1, 99},
	{TEXTURE, checker, 1, 99}, {TEXTURE, ramp, 1, 8}, {TEXTURE, ribs, 1, 99}, {LETTERING, code, 1, 6},
	{LETTERING, label, 1.4, 6}, {LETTERING, arrows, 1.4, 99}};
#define MARK_KINDS COUNT(MARKS)

typedef struct {
	const MarkKind *v[MARK_KINDS];
	int n;
} Marks;

static double share_of(const Industrial *n, enum MarkSort sort) {
	return (const double[]){n->icon_share, n->code_share, n->gauge_share, n->texture_share, n->lettering_share}[sort];
}

/* Puts one among those already in order, after any it's level with. */
static void add_in_order(Marks *marks, double *keys, const MarkKind *mark, double key) {
	int at = marks->n++;
	for (; at > 0 && keys[at - 1] > key; at--) {
		keys[at] = keys[at - 1];
		marks->v[at] = marks->v[at - 1];
	}
	keys[at] = key;
	marks->v[at] = mark;
}

/* The marks a sheet has at all: as many different ones as asked for, given out to the sorts by their
 * shares one at a time, so a sort turned up is sure to be there. */
static Marks marks_of(const Sheet *s) {
	Rng rng = rng_make((double)s->p->seed * 3571 + 19);
	Marks waiting = {0}, taken = {0};
	double keys[MARK_KINDS];
	int already[LETTERING + 1] = {0};
	for (int i = 0; i < MARK_KINDS; i++) add_in_order(&waiting, keys, &MARKS[i], rng_next(&rng));
	while (taken.n < s->n->mark_kinds) {
		int next = -1;
		double most = 0;
		for (int i = 0; i < waiting.n; i++) {
			double claim = share_of(s->n, waiting.v[i]->sort) / (already[waiting.v[i]->sort] + 1);
			if (claim > most) next = i, most = claim;
		}
		if (next < 0) break;
		already[waiting.v[next]->sort]++;
		taken.v[taken.n++] = waiting.v[next];
		for (waiting.n--; next < waiting.n; next++) waiting.v[next] = waiting.v[next + 1];
	}
	return taken;
}

/* Draws one of the sheet's marks in its room, or in as much of that as suits it. */
static void draw_mark(const Pen *pen, Rect r, const Marks *marks) {
	bool is_tall = r.h > r.w;
	double along = is_tall ? r.h : r.w, across = is_tall ? r.w : r.h, lasting = along / across;
	/* Each draws a time to wait, shorter the larger its sort's share, so a share turned up only ever
	 * brings its own sort forward. Icons are one mark where the other sorts have three or four. */
	Marks turns = {0};
	double waits[MARK_KINDS];
	for (int i = 0; i < marks->n; i++) {
		double wait = -log(1 - rng_next(pen->rng));
		double share = share_of(pen->s->n, marks->v[i]->sort) * (marks->v[i]->sort == ICON ? 3 : 1);
		if (share > 0) add_in_order(&turns, waits, marks->v[i], wait / share);
	}
	if (!turns.n) return;
	const MarkKind *chosen = NULL;
	for (int i = 0; i < turns.n && !chosen; i++)
		if (lasting >= turns.v[i]->shortest * 0.98 && lasting <= turns.v[i]->longest) chosen = turns.v[i];
	for (int i = 0; i < turns.n && !chosen; i++)
		if (lasting > turns.v[i]->longest) chosen = turns.v[i];
	if (!chosen) chosen = turns.v[0];
	double longer = fmin(along, across * chosen->longest), wider = fmin(across, along / chosen->shortest);
	chosen->draw(pen, (Rect){r.x, r.y, is_tall ? wider : longer, is_tall ? longer : wider});
}

/* --- The sheet's grid --- */

static Rect inset(Rect r, double by) { return (Rect){r.x + by, r.y + by, fmax(r.w - by * 2, 1), fmax(r.h - by * 2, 1)}; }

static Grid grid_of(Arena *arena, double w, double h, double size) {
	double wanted = fmax(fmax(size, sqrt((w * h) / MOST_PLACES)), 8);
	Grid grid = {.columns = (int)fmax(js_round(w / wanted), 1), .rows = (int)fmax(js_round(h / wanted), 1)};
	grid.across = w / grid.columns;
	grid.down = h / grid.rows;
	grid.cell = fmin(grid.across, grid.down);
	grid.taken = arena_alloc(arena, (size_t)grid.columns * grid.rows * sizeof(bool));
	return grid;
}

static bool is_free(const Grid *grid, Spot at) {
	if (at.column < 0 || at.row < 0 || at.column + at.wide > grid->columns || at.row + at.tall > grid->rows) return false;
	for (int y = at.row; y < at.row + at.tall; y++)
		for (int x = at.column; x < at.column + at.wide; x++)
			if (grid->taken[y * grid->columns + x]) return false;
	return true;
}

static void take(Grid *grid, Spot at) {
	for (int y = at.row > 0 ? at.row : 0; y < at.row + at.tall && y < grid->rows; y++)
		for (int x = at.column > 0 ? at.column : 0; x < at.column + at.wide && x < grid->columns; x++)
			grid->taken[y * grid->columns + x] = true;
}

static Rect rect_of(const Grid *grid, Spot at) {
	return (Rect){at.column * grid->across, at.row * grid->down, at.wide * grid->across, at.tall * grid->down};
}

/* Lays a plate of a colour, its corners taken off by chance if there's any (`rng`). At level 0 it's a
 * field or a tape, which runs on past the edge, so only what lies on them has corners to take off. */
static void lay(Sheet *s, Rect r, Rgba color, Rng *rng, double level) {
	if (s->plate_count == s->plate_room) {
		s->plate_room = s->plate_room ? s->plate_room * 2 : 32;
		Plate *grown = arena_alloc(s->arena, (size_t)s->plate_room * sizeof(Plate));
		if (s->plate_count) memcpy(grown, s->plates, (size_t)s->plate_count * sizeof(Plate));
		s->plates = grown;
	}
	s->plates[s->plate_count++] = (Plate){r, color};
	int cuts = 0;
	for (int i = 0; i < 4 && rng; i++) cuts |= (rng_next(rng) < (i % 2 ? 0.6 : 0.3)) << i;
	double corner = s->n->corner_size * s->grid.cell;
	enum Corners style = level == 0 ? CORNERS_SQUARE : s->n->corner_style;
	Loop plate = style == CORNERS_ROUND && corner > 0 ? loop_round_box(s->arena, r.x, r.y, r.w, r.h, corner, false) :
		style == CORNERS_CUT ? loop_cut_box(s->arena, r.x, r.y, r.w, r.h, corner, cuts, false) :
		loop_box(s->arena, r.x, r.y, r.w, r.h, false);
	fill_one(s, level, color, plate);
	loops_add(s->arena, &s->outlines, plate);
}

/* --- Marks drawn large --- */

/* Corners round a mark and a line out to what it's called, as on a drawing of a part. */
static void add_callouts(const Pen *pen, Rect r) {
	Sheet *s = pen->s;
	double unit = pen->unit, thin = fmax(unit * 0.09, 0.75), reach = unit * 1.4;
	double right = r.x + r.w, bottom = r.y + r.h;
	const double corners[4][4] = {{r.x, r.y, 1, 1}, {right, r.y, -1, 1}, {right, bottom, -1, -1}, {r.x, bottom, 1, -1}};
	for (int i = 0; i < 4; i++) {
		const double *c = corners[i];
		line(s, pen->level, pen->ink, thin, (Vec[]){{c[0] + c[2] * reach, c[1]}, {c[0], c[1]}, {c[0], c[1] + c[3] * reach}}, 3, false);
	}
	double tall = unit * 0.6;
	char text[TEXT_ROOM], its[CODE_ROOM];
	const char *name = word_of(pen->rng);
	industrial_code(pen->rng, its);
	snprintf(text, sizeof text, "%s %s", name, its);
	double left = fmax(r.x, unit), top = fmax(r.y, unit);
	write_text(pen, text, left + unit * 0.7, top + unit * 0.7, (Lettering){.font = FONT_MONO, .tall = tall});
	const int steps = 24;
	double low = fmin(bottom, s->h - unit) - unit * 0.7;
	for (int i = 0; i <= steps; i++) {
		double high = i % 6 == 0 ? unit * 0.7 : unit * 0.35;
		fill_one(s, pen->level, pen->ink, box(pen, r.x + r.w * 0.3 + (r.w * 0.4 * i) / steps, low - high, thin, high));
	}
	/* What the scale reads, which goes along it and back. */
	double reading = 0.25 + ((1 - cos(TAU * s->flow)) / 2) * 0.5, pointer = unit * 0.4;
	fill_one(s, 4, pen->accent, box(pen, r.x + r.w * (0.3 + 0.4 * reading) - pointer / 2, low - unit * 0.7 - pointer * 1.4, pointer, pointer));
	/* Out from somewhere on it to the side with the most room. */
	double u = 0.62 + rng_next(pen->rng) * 0.16, v = 0.24 + rng_next(pen->rng) * 0.2;
	Vec from = {r.x + r.w * u, r.y + r.h * v};
	double end = fmin(right + unit * 5, s->w - unit * 5);
	if (!(s->w - right > r.x) || end <= right) return;
	Vec bend = {from.x + (from.y - (r.y + unit * 3)), r.y + unit * 3};
	line(s, 4, pen->accent, thin * 1.4, (Vec[]){from, bend, {end, bend.y}}, 3, false);
	fill_one(s, 4, pen->accent, loop_circle(s->arena, from, unit * 0.35, false));
	fill_one(s, 4, pen->accent, box(pen, end, bend.y - unit * 0.35, unit * 0.7, unit * 0.7));
	industrial_code(pen->rng, its);
	write_text(pen, its, end + unit * 1.1, bend.y - tall / 2, (Lettering){.font = FONT_MONO, .tall = tall});
}

/* The square a mark drawn large fills. */
static Rect room_of(const Sheet *s, const Hero *hero) {
	double side = fmin(s->w, s->h) * hero->size;
	return (Rect){s->w * hero->x - side / 2, s->h * hero->y - side / 2, side, side};
}

static void hero_dial(const Pen *pen, Place put) {
	Sheet *s = pen->s;
	for (int ring = 0; ring < 7; ring++) {
		double outer = 1 - ring * 0.125, deep = PICK(pen->rng, 0.02, 0.05, 0.08);
		int parts = (int)PICK(pen->rng, 1, 2, 3, 4, 12, 36, 72);
		double full = PICK(pen->rng, 0.3, 0.55, 0.8, 0.95), pace = PICK(pen->rng, 1, -1, 0, 2, -2);
		double start = rng_next(pen->rng) * TAU + s->flow * TAU * pace, step = TAU / parts;
		Rgba color = rng_next(pen->rng) < 0.25 ? pen->accent : pen->ink;
		for (int i = 0; i < parts; i++)
			fill_one(s, pen->level, color, placed_one(s,
				loop_band(s->arena, (Vec){0, 0}, outer, outer - deep, start + i * step, start + (i + full) * step), put));
	}
	fill_one(s, pen->level, pen->ink, placed_one(s, loop_circle(s->arena, (Vec){0, 0}, 0.07, false), put));
}

/* Grooves one inside the next round a cut corner, the same on both sides. */
static void hero_ribs(const Pen *pen, Place put) {
	Sheet *s = pen->s;
	const int count = 13;
	double step = 1.0 / (count + 1), cut = 0.35 + rng_next(pen->rng) * 0.4, slot = 0.06 + rng_next(pen->rng) * 0.12;
	bool open = rng_next(pen->rng) < 0.5;
	for (int groove = 0; groove < count; groove++) {
		double off = groove * step * 0.9, a = 1 - off, c = clamp(cut - off * 0.586, 0, a - slot);
		Vec side[6] = {{slot, -a}, {a - c, -a}, {a, -a + c}, {a, open ? 1 : a - c}, {a - c, a}, {slot, a}};
		int n = open ? 4 : 6;
		for (int way = 1; way >= -1; way -= 2) {
			Vec spots[6];
			for (int i = 0; i < n; i++) {
				double u = side[i].x * way, v = side[i].y;
				spots[i] = (Vec){put.x + (u * cos(put.turn) - v * sin(put.turn)) * put.sx,
					put.y + (u * sin(put.turn) + v * cos(put.turn)) * put.sx};
			}
			line(s, pen->level, pen->ink, put.sx * step * 0.45, spots, n, false);
		}
	}
	fill_one(s, pen->level, pen->accent, placed_one(s, loop_cut_box(s->arena, -slot * 0.5, -1, slot, 0.7, slot * 0.4, CUT_ALL, false), put));
	fill_one(s, pen->level, pen->accent, placed_one(s, loop_circle(s->arena, (Vec){0, 0.02}, slot * 0.8, false), put));
}

/* Blades round a middle, each a step longer or shorter than the last. */
static void hero_burst(const Pen *pen, Place put) {
	Sheet *s = pen->s;
	int count = (int)PICK(pen->rng, 36, 48, 72), waves = (int)PICK(pen->rng, 2, 3, 4, 6);
	double step = TAU / count, inner = 0.24 + rng_next(pen->rng) * 0.2, deep = 0.25 + rng_next(pen->rng) * 0.3;
	int hot = (int)PICK(pen->rng, 6, 9, 12);
	for (int lit = 0; lit < 2; lit++)
		for (int i = 0; i < count; i++) {
			if ((i % hot == 0) != lit) continue;
			double wave = cos(TAU * (((double)i / count) * waves - s->flow));
			fill_one(s, pen->level, lit ? pen->accent : pen->ink, placed_one(s, loop_band(s->arena, (Vec){0, 0},
				1 - (deep * (1 - wave)) / 2, inner, step * i, step * (i + 0.5)), put));
		}
	fill_one(s, pen->level, pen->ink, placed_one(s, loop_circle(s->arena, (Vec){0, 0}, inner * 0.8, false), put));
	fill_one(s, pen->level, pen->ink, placed_one(s, loop_circle(s->arena, (Vec){0, 0}, inner * 0.55, true), put));
}

/* A mark drawn large. What lies under it is left empty, whole cells of it. */
static void add_hero(Sheet *s, const Hero *hero, Grid *under) {
	if (hero->subject == SUBJECT_NONE) return;
	/* Its own throw goes by its id, so one taken away leaves the others as they were. */
	uint32_t thrown = rng_make((double)s->p->seed * 6151 + hero->take * 7927 + 41).state;
	Rng rng = {(uint32_t)own_place(hero->id) ^ thrown};
	double half = (fmin(s->w, s->h) * hero->size) / 2, x = s->w * hero->x, y = s->h * hero->y, worst;
	Grounds grounds = grounds_of(s, room_of(s, hero));
	Pen pen = pen_on(s, &rng, ground_at(s, x, y), 3);
	pen.ink = ink_across(&grounds, s->p, &worst);
	/* Its accent is another colour than its ink, where there's one that reads on every ground. */
	if (alike(pen.accent, pen.ink))
		for (int i = 0; i < s->p->color_count; i++)
			if (!alike(s->p->colors[i], pen.ink) && worst_of(&grounds, s->p->colors[i]) > 1.7) {
				pen.accent = s->p->colors[i];
				break;
			}
	Place put = {x, y, half, half, (hero->turn / 360) * TAU};
	double across = half, down = half, unit = s->unit;
	switch (hero->subject) {
	case SUBJECT_NUMBER: {
		char text[CODE_ROOM];
		if (rng_next(&rng) < 0.5) plain_of(&rng, two_digits, text);
		else industrial_code(&rng, text);
		int font = pick(&rng, 3) == 0 ? FONT_GROTESK : FONT_POSTER;
		double wide = letters_width(text, font, 0), tall = fmin(1.7, (s->w * 0.92) / wide / half);
		Loops loops = letters_of(s->arena, s->glyphs, text, font, 0);
		loops = loops_placed(s->arena, loops, (Place){(-wide * tall) / 2, tall / 2, tall, tall, 0});
		fill(s, pen.level, pen.ink, loops_placed(s->arena, loops, put));
		across = (half * wide * tall) / 2 + unit;
		down = (half * tall) / 2 + unit;
		break;
	}
	case SUBJECT_DIAL: hero_dial(&pen, put); break;
	case SUBJECT_RIBS: hero_ribs(&pen, put); break;
	case SUBJECT_BURST: hero_burst(&pen, put); break;
	default: fill(s, pen.level, pen.ink, loops_placed(s->arena, icon_thrown(s, floor(rng_next(&rng) * 1e6)), put));
	}
	Rect r = {x - across, y - down, across * 2, down * 2};
	/* Only where it's all on one ground: the cuts are drawn in it, and would show on another. */
	if (hero->groove_depth > 0 && grounds.count == 1) {
		const int count = 26;
		double step = r.h / count;
		for (int i = 0; i < count; i++) {
			/* Wider from one end to the other. Each comes in from nothing and is gone again as it
			 * leaves, so none blinks. */
			double at = i + s->flow, deep = (at / count) * fmin(count - at, 1) * hero->groove_depth * 0.9;
			if (deep * step > 0.3)
				line(s, 4, pen.ground, deep * step, (Vec[]){{r.x - 1, r.y + at * step}, {r.x + r.w + 1, r.y + at * step}}, 2, false);
		}
	}
	Rect around = inset(r, -unit);
	if (hero->has_callouts) add_callouts(&pen, around);
	int left = (int)floor(around.x / under->across), top = (int)floor(around.y / under->down);
	take(under, (Spot){left, top, (int)ceil((around.x + around.w) / under->across) - left,
		(int)ceil((around.y + around.h) / under->down) - top});
}

/* --- Guides, small print and what else there is --- */

/* Marks that everything lines up with. Those along the edges are cut there. */
static void add_guides(Sheet *s, double level) {
	const Grid *grid = &s->grid;
	double cell = grid->cell;
	for (int i = 0; i < s->n->guide_count; i++) {
		const Guide *g = &s->n->guides[i];
		if (g->style == GUIDES_NONE || g->strength == 0) continue;
		int step = (int)g->step;
		double reach = (cell * g->size * step) / 2, thin = fmax(cell * 0.012, 0.75);
		for (int row = 0; row <= grid->rows; row += step)
			for (int column = 0; column <= grid->columns; column += step) {
				Rect at = rect_of(grid, (Spot){column, row, 1, 1});
				Rgba ground = ground_at(s, clamp(at.x, 1, s->w - 1), clamp(at.y, 1, s->h - 1));
				Rgba color = color_mix(ground, inks_on(ground, s->p).ink, g->strength);
				if (g->style == GUIDES_SQUARES) {
					double side = cell * g->size * 0.5, left = clamp(at.x - side / 2, 0, s->w), top = clamp(at.y - side / 2, 0, s->h);
					fill_one(s, level, color, loop_box(s->arena, left, top, clamp(at.x + side / 2, 0, s->w) - left,
						clamp(at.y + side / 2, 0, s->h) - top, false));
				} else if (g->style == GUIDES_CORNERS) {
					if (row >= grid->rows || column >= grid->columns) continue;
					Rect whole = rect_of(grid, (Spot){column, row, step < grid->columns - column ? step : grid->columns - column,
						step < grid->rows - row ? step : grid->rows - row});
					double a = at.x + cell * 0.06, b = at.y + cell * 0.06;
					double c = at.x + whole.w - cell * 0.06, d = at.y + whole.h - cell * 0.06;
					line(s, level, color, thin, (Vec[]){{a, b + reach}, {a, b}, {a + reach, b}}, 3, false);
					line(s, level, color, thin, (Vec[]){{c - reach, d}, {c, d}, {c, d - reach}}, 3, false);
				} else {
					/* Lines go a hair past halfway to the next, so there's no gap between them. */
					bool lines = g->style == GUIDES_LINES;
					double wide = lines ? (at.w * step) / 2 + thin : reach, tall = lines ? (at.h * step) / 2 + thin : reach;
					line(s, level, color, thin, (Vec[]){{clamp(at.x - wide, 0, s->w), at.y}, {clamp(at.x + wide, 0, s->w), at.y}}, 2, false);
					line(s, level, color, thin, (Vec[]){{at.x, clamp(at.y - tall, 0, s->h)}, {at.x, clamp(at.y + tall, 0, s->h)}}, 2, false);
				}
			}
	}
}

/* Small print along the top of a plate, and its number in the corner. */
static void add_small_print(const Pen *pen, Rect r) {
	double tall = pen->unit * 0.45;
	char text[CODE_ROOM];
	Lettering how = {.font = FONT_MONO, .tall = tall};
	industrial_code(pen->rng, text);
	write_text(pen, text, r.x, r.y, how);
	digits_of(pen->rng, 2, text);
	if (r.w > pen->unit * 6) write_text(pen, text, r.x + r.w - letters_width(text, FONT_MONO, 0) * tall, r.y, how);
}

/* --- A poster --- */

/* Flat fields and next to nothing on them. Where things go is composed, not thrown: everything hangs
 * from one margin or stands on a third, there's one large thing at most, and one touch of a third
 * colour. */
typedef struct {
	Sheet *s;
	Rng rng;
	double base, small;
	bool has_icons, has_text;
} Poster;

static Pen poster_pen(Poster *o, double x, double y) {
	Rgba on = ground_at(o->s, x, y);
	Inks inks = inks_on(on, o->s->p);
	return (Pen){.s = o->s, .rng = &o->rng, .unit = o->base / 8, .level = 2, .ground = on, .ink = inks.ink, .accent = inks.accents[0]};
}

static void poster_icon(Poster *o, double x, double y, double side) {
	Sheet *s = o->s;
	double seed = floor(rng_next(&o->rng) * 1e6);
	if (!o->has_icons) return;
	Pen pen = poster_pen(o, clamp(x, 0, s->w), clamp(y, 0, s->h));
	fill(s, 2, pen.ink, loops_placed(s->arena, icon_thrown(s, seed), (Place){x + side / 2, y + side / 2, side / 2, side / 2, 0}));
}

/* A line of small print, the `row`th from a place, set to the right of it or back from it. */
static void poster_line(Poster *o, const char *text, double x, double y, int row, bool from_right) {
	if (!o->has_text) return;
	double wide = letters_width(text, FONT_MONO, 0.08) * o->small;
	Pen pen = poster_pen(o, x + (from_right ? -1 : 1), y);
	write_text(&pen, text, from_right ? x - wide : x, y + row * o->small * 1.9,
		(Lettering){.font = FONT_MONO, .tall = o->small, .spacing = 0.08});
}

static double poster_heading(Poster *o, const char *text, double x, double y, double tall, int font) {
	if (!o->has_text) return 0;
	Pen pen = poster_pen(o, x + 1, y + 1);
	return write_text(&pen, text, x, y, (Lettering){.font = font, .tall = tall});
}

static void line_of(Poster *o, char out[TEXT_ROOM]) {
	char its[CODE_ROOM];
	const char *word = word_of(&o->rng);
	industrial_code(&o->rng, its);
	snprintf(out, TEXT_ROOM, "%s %s", word, its);
}

static void add_poster(Sheet *s) {
	const Pattern *p = s->p;
	const Industrial *n = s->n;
	double w = s->w, h = s->h, shorter = fmin(w, h), flow = s->flow;
	double base = clamp(p->size, shorter * 0.03, shorter * 0.35), edge = fmax(shorter * 0.065, base * 0.35);
	double left = edge, top = edge, right = w - edge, bottom = h - edge, middling = base * 0.42, small = base * 0.11;
	bool portrait = h > w;
	Poster poster = {.s = s, .rng = rng_make((double)p->seed * 8191 + 77), .base = base, .small = small,
		.has_icons = n->icon_share > 0, .has_text = n->lettering_share > 0};
	Poster *o = &poster;
	Rng *rng = &o->rng;
	enum Composition composition = n->composition;
	if (composition == COMPOSED_AUTO) {
		Rng own = rng_make((double)p->seed * 6007 + 41);
		composition = (enum Composition)(COMPOSED_CORNER + pick(&own, COMPOSITIONS - 1));
	}
	Rgba ground = p->colors[0], main = inks_on(ground, p).ink, field = main;
	/* The field's colour: one that something can be read on beside the ground. It's only spent where
	 * there's a field, else it's left for the touch. */
	bool has_field = false;
	int others = p->color_count - 1, first = first_of(rng_next(rng), others);
	for (int i = 0; i < others; i++) {
		Grounds both = {.colors = {ground}, .count = 1};
		Rgba color = p->colors[1 + (first + i) % others];
		double worst;
		add_ground(&both, color);
		ink_across(&both, p, &worst);
		if (worst > 1.6) {
			field = color;
			break;
		}
	}
	const char *word = word_of(rng);
	char number[CODE_ROOM], one[TEXT_ROOM], two[TEXT_ROOM];
	industrial_code(rng, number);
	bool low_right = true; /* which end of the right margin is left for what else there is */
	switch (composition) {
	case COMPOSED_CORNER: {
		low_right = rng_next(rng) < 0.7;
		double y = low_right ? bottom - middling - small * 4.6 : top + base * 1.15;
		poster_icon(o, left, y - base * 1.15, base * 0.9);
		poster_heading(o, word, left, y, middling, FONT_GROTESK);
		line_of(o, one), line_of(o, two);
		poster_line(o, one, left, y + middling + small * 1.7, 0, false);
		poster_line(o, two, left, y + middling + small * 1.7, 1, false);
		poster_line(o, number, right, low_right ? top : bottom - small, 0, true);
		break;
	}
	case COMPOSED_BAND: {
		bool side = !portrait && rng_next(rng) < 0.3;
		double deep = shorter * (0.16 + rng_next(rng) * 0.2);
		Rect place = side ? (Rect){0, 0, deep, h} : (Rect){0, h - deep, w, deep};
		has_field = true;
		lay(s, place, field, NULL, 0);
		Rect inner = inset(place, edge * 0.55);
		const char *text = rng_next(rng) < 0.6 ? word : number;
		if (side) {
			if (o->has_text) {
				double tall = tall_to_fit(text, FONT_POSTER, inner.h, inner.w, 1);
				Pen pen = poster_pen(o, inner.x, inner.y);
				write_text(&pen, text, inner.x, inner.y + inner.h - letters_width(text, FONT_POSTER, 0) * tall,
					(Lettering){.font = FONT_POSTER, .tall = tall, .upright = true});
			}
		} else {
			double wide = poster_heading(o, text, inner.x, inner.y, tall_to_fit(text, FONT_POSTER, inner.w * 0.7, inner.h, 1), FONT_POSTER);
			line_of(o, one);
			poster_line(o, one, inner.x + wide + base * 0.25, inner.y + small * 0.2, 0, false);
			poster_line(o, number, inner.x + wide + base * 0.25, inner.y + small * 0.2, 1, false);
		}
		poster_icon(o, right - base * 0.7, top, base * 0.7);
		break;
	}
	case COMPOSED_CROP: {
		/* Something far too large, run off the edge. */
		bool icon = o->has_icons && (!o->has_text || rng_next(rng) < 0.55);
		double side = shorter * (1.15 + rng_next(rng) * 0.55);
		if (icon) {
			double y = h / 2 - side * (0.38 + rng_next(rng) * 0.24);
			poster_icon(o, w - side * 0.72, y, side);
		} else {
			char text[CODE_ROOM];
			plain_of(rng, two_digits, text);
			double wide = letters_width(text, FONT_POSTER, 0) * (side * 0.92);
			poster_heading(o, text, w - wide * 0.86, h - side * 0.8, side * 0.92, FONT_POSTER);
		}
		line_of(o, one);
		poster_line(o, one, left, top, 0, false);
		poster_line(o, number, left, top, 1, false);
		break;
	}
	case COMPOSED_SPLIT: {
		double share = PICK(rng, 1.0 / 3, 0.382, 0.5, 0.618);
		Rect place = portrait ? (Rect){0, h * (1 - share), w, h * share} : (Rect){w * (1 - share), 0, w * share, h};
		has_field = true;
		lay(s, place, field, NULL, 0);
		double side = fmin(place.w, place.h) * 0.42, y = portrait ? top : bottom - middling - small * 2.7;
		poster_icon(o, place.x + (place.w - side) / 2, place.y + (place.h - side) / 2, side);
		poster_heading(o, word, left, y, middling, FONT_GROTESK);
		poster_line(o, number, left, y + middling + small * 1.7, 0, false);
		break;
	}
	case COMPOSED_ROW: {
		int count = 3 + (int)(rng_next(rng) * 4);
		double side = base * 0.55;
		for (int i = 0; i < count; i++) poster_icon(o, left + i * side * 1.5, bottom - side, side);
		poster_heading(o, word, left, top, middling, FONT_GROTESK);
		line_of(o, one);
		poster_line(o, one, left, top + middling + small * 1.7, 0, false);
		poster_line(o, number, left, top + middling + small * 1.7, 1, false);
		break;
	}
	case COMPOSED_BLOCK: {
		/* One plate on the sixths of the sheet. */
		double across = w / 6, down = h / 6;
		Rect place = {.w = across * (portrait ? 3 : 2), .h = down * (portrait ? 2 : 3)};
		place.x = across * (1 + floor(rng_next(rng) * 2.99));
		place.y = down * (1 + floor(rng_next(rng) * 2));
		place.x = fmin(place.x, w - place.w - across * 0.5);
		has_field = true;
		lay(s, place, field, rng, 0.5);
		Rect inner = inset(place, base * 0.22);
		double tall = tall_to_fit(word, FONT_GROTESK, inner.w, middling, 1), side = fmin(inner.w, inner.h) * 0.42;
		poster_heading(o, word, inner.x, inner.y, tall, FONT_GROTESK);
		poster_line(o, number, inner.x, inner.y + inner.h - small, 0, false);
		poster_icon(o, inner.x + inner.w - side, inner.y + inner.h - side, side);
		line_of(o, one);
		poster_line(o, one, place.x, place.y + place.h + small * 1.6, 0, false);
		break;
	}
	case COMPOSED_MIDDLE: {
		double side = shorter * (0.16 + rng_next(rng) * 0.16), x = w / 2, y = h / 2;
		poster_icon(o, x - side / 2, y - side / 2, side);
		snprintf(one, sizeof one, "%s %s", word, number);
		double wide = letters_width(one, FONT_MONO, 0.08) * small;
		poster_line(o, one, x - wide / 2, o->has_icons ? bottom - small : y - small / 2, 0, false);
		break;
	}
	default: {
		/* One bar right across, and something small standing on it. */
		double deep = base * (0.12 + rng_next(rng) * 0.3), y = h * PICK(rng, 0.382, 0.618, 2.0 / 3), side = base * 0.75;
		bool hatched = rng_next(rng) < 0.5;
		has_field = true;
		if (hatched) hatching(s, 2, alike(field, ground) ? main : field, (Rect){0, y, w, deep}, deep * 1.2, 0.5, base);
		else lay(s, (Rect){0, y, w, deep}, field, NULL, 0);
		poster_icon(o, left, y - side - base * 0.2, side);
		snprintf(one, sizeof one, "%s %s", word, number);
		line_of(o, two);
		poster_line(o, one, left, y + deep + small * 1.7, 0, false);
		poster_line(o, two, left, y + deep + small * 1.7, 1, false);
	}
	}
	/* The one touch of another colour, and what else there's to be: little by little, at the edges. */
	Inks inks = inks_on(ground, p);
	Rgba touch = main;
	for (int i = inks.count - 1; i >= 0; i--)
		if (!has_field || !alike(inks.accents[i], field)) touch = inks.accents[i];
	/* Against the right margin, or the left where something large runs off the right. The longest is
	 * left out where it would run into something else down there. */
	bool tight = composition == COMPOSED_CROP || composition == COMPOSED_MIDDLE || composition == COMPOSED_SPLIT;
	int count = (int)fmin(1 + js_round(n->fullness * 1.4 * 3), tight ? 3 : 4);
	double x = composition == COMPOSED_CROP ? left + base * (const double[]){0.16, 0.9, 2.6}[count - 1] : right;
	double y = low_right ? bottom : top + base * 0.4;
	/* The touch goes up the margin and back. */
	double away = ((1 - cos(TAU * flow)) / 2) * h * 0.36, side = base * 0.16;
	fill_one(s, 2, touch, loop_box(s->arena, x - side, y - side + (low_right ? -away : away), side, side, false));
	Pen pen = poster_pen(o, x - 1, y - 1);
	if (count > 1) hatching(s, 2, pen.ink, (Rect){x - base * 0.9, y - base * 0.16, base * 0.6, base * 0.16}, base * 0.07, 0.5, base * 0.5);
	if (count > 2) barcode(&pen, (Rect){x - base * 2.6, y - base * 0.4, base * 1.5, base * 0.4});
	if (count > 3) ruler(&pen, (Rect){x - base * 6, y - base * 0.35, base * 3, base * 0.35});
}

/* --- Tapes --- */

/* Across the box, each printed over and over, that run past as the loop goes. */
static void add_tapes(Sheet *s, Rng *thrown, const Marks *marks) {
	const Pattern *p = s->p;
	const Industrial *n = s->n;
	const Grid *grid = &s->grid;
	/* Once round is as long as the box and the longest print, so none is seen twice. */
	const int round = grid->columns + 6;
	double width = grid->across, height = grid->down;
	for (int row = 0; row < grid->rows;) {
		double throw_of = floor(rng_next(thrown) * 1e9);
		Rng rng = rng_make(throw_of);
		int tall = rng_next(&rng) < p->stray ? (int)PICK(&rng, 2, 2, 3) : 1, way = row % 2 == 0 ? 1 : -1;
		if (tall > grid->rows - row) tall = grid->rows - row;
		bool plain = rng_next(&rng) >= n->accent_share * 1.4 || p->color_count < 2;
		Rgba tape = plain ? p->colors[0] : p->colors[1 + (int)(rng_next(&rng) * (p->color_count - 1))];
		/* On whole px, so no hairline of the ground shows between one tape and the next. */
		double y = js_round(row * height), deep = js_round((row + tall) * height) - y;
		if (!alike(tape, p->colors[0])) lay(s, (Rect){0, y, width * grid->columns, deep}, tape, NULL, 0);
		for (int at = 0; at < round;) {
			Rng own = rng_make(throw_of + at * 131 + 7);
			int wide = (int)(tall > 1 ? PICK(&own, 2, 3, 4, 6) : PICK(&own, 1, 1, 2, 3, 4));
			if (wide > round - at) wide = round - at;
			double is_plate = rng_next(&own), dealt = rng_next(&own), is_there = rng_next(&own);
			Pen pen = pen_on(s, &own, tape, 2);
			double moved = fmod(fmod(at + s->flow * way * round, round) + round, round);
			double start = moved > grid->columns ? moved - round : moved;
			Rect place = {start * width, y, wide * width, deep};
			at += wide;
			Rgba others[MOST_COLORS];
			int count = 0;
			for (int i = 0; i < p->color_count; i++)
				if (!alike(p->colors[i], tape)) others[count++] = p->colors[i];
			bool on_plate = is_plate < n->accent_share && count > 0;
			if (on_plate) lay(s, place, others[(int)(dealt * count)], &own, 0.5);
			if (is_there >= 0.35 + n->fullness * 0.65) continue;
			if (on_plate) pen = pen_on(s, &own, others[(int)(dealt * count)], 2);
			draw_mark(&pen, inset(place, grid->cell / 8), marks);
		}
		row += tall;
	}
}

/* --- The whole --- */

/* A field or two of another colour, whole columns or rows of it at an edge. */
static void add_fields(Sheet *s, Rng *thrown) {
	const Pattern *p = s->p;
	const Industrial *n = s->n;
	bool there[2];
	there[0] = rng_next(thrown) < n->accent_share * 1.6;
	there[1] = rng_next(thrown) < n->accent_share * 0.8;
	for (int i = 0; i < 2; i++) {
		double share = rng_next(thrown);
		int side = (int)(rng_next(thrown) * 4), others = p->color_count - 1;
		double dealt = rng_next(thrown);
		if (!there[i] || others < 1) continue;
		bool across = side % 2 == i;
		int whole = across ? s->grid.rows : s->grid.columns;
		int deep = (int)fmax(js_round(whole * (0.12 + share * 0.26)), 1), at = side < 2 ? 0 : whole - deep;
		Rect field = rect_of(&s->grid, across ? (Spot){0, at, s->grid.columns, deep} : (Spot){at, 0, deep, s->grid.rows});
		int first = first_of(dealt, others);
		for (int k = 0; k < others; k++) {
			Rgba color = p->colors[1 + (first + k) % others];
			/* Under a large mark, only a colour that leaves one to draw it in on every ground. */
			bool fits = true;
			for (int hero = 0; hero < n->hero_count && fits; hero++) {
				Rect room = room_of(s, &n->heroes[hero]);
				if (n->heroes[hero].subject == SUBJECT_NONE || !(room.x < field.x + field.w && field.x < room.x + room.w &&
					room.y < field.y + field.h && field.y < room.y + room.h))
					continue;
				Grounds grounds = grounds_of(s, room);
				double worst;
				add_ground(&grounds, color);
				ink_across(&grounds, p, &worst);
				fits = worst > 1.8;
			}
			if (!fits) continue;
			lay(s, field, color, NULL, 0);
			break;
		}
	}
}

/* The size of a plate: larger ones oftener as the layout strays from even. */
static void extent_of(const Sheet *s, Rng *rng, Spot *at) {
	static const uint8_t sizes[11][2] = {{2, 1}, {2, 1}, {1, 2}, {2, 2}, {2, 2}, {3, 1}, {3, 2}, {1, 3}, {4, 1}, {3, 3}, {4, 2}};
	if (rng_next(rng) > s->p->stray * 1.1) return;
	const uint8_t *size = sizes[pick(rng, 11)];
	at->wide = size[0];
	at->tall = size[1];
}

/* What's in the cells of a sheet, of panels or of icons. */
static void add_cells(Sheet *s, const Grid *under, const Marks *marks) {
	const Pattern *p = s->p;
	const Industrial *n = s->n;
	Grid *grid = &s->grid;
	double unit = s->unit, gap = grid->cell * p->gap;
	/* How many of a sheet's places are filled: more where they're larger and so fewer. */
	double filled = 1 - pow(1 - n->fullness * 0.7, 1 + fmin(p->stray * 1.1, 1) * 1.2);
	for (int i = 0; i < grid->columns * grid->rows; i++) {
		Spot at = {i % grid->columns, i / grid->columns, 1, 1};
		/* A cell's own numbers, so a change to one leaves the others as they were. */
		Rng rng = rng_make((double)p->seed * 40503 + at.row * 1013 + at.column * 7 + 11);
		if (p->variant != V_ICONS) extent_of(s, &rng, &at);
		double is_there = rng_next(&rng), is_plate = rng_next(&rng), dealt = rng_next(&rng), is_printed = rng_next(&rng);
		/* The largest it can be here of what it wants. */
		bool fits = false;
		for (int less = 0; less < 3 && !fits; less++) {
			if (less) at.tall = 1;
			if (less > 1) at.wide = 1;
			fits = is_free(grid, at) && grounds_of(s, rect_of(grid, at)).count == 1;
		}
		if (!fits) continue;
		/* Its room is taken whether or not anything's in it, so filling the sheet up only ever adds. */
		take(grid, at);
		if (p->variant == V_SHEET) {
			if (is_there >= filled || !is_free(under, at)) continue;
			Rect whole = rect_of(grid, at), room = inset(whole, unit * 0.8);
			Rgba on = ground_at(s, whole.x + 1, whole.y + 1);
			if (is_plate < n->accent_share * 0.6 && p->color_count > 1) {
				Rgba others[MOST_COLORS];
				int count = 0;
				for (int k = 0; k < p->color_count; k++)
					if (!alike(p->colors[k], on)) others[count++] = p->colors[k];
				if (count) on = others[(int)(dealt * count)];
				lay(s, whole, on, &rng, 0.5);
				room = inset(whole, unit);
			}
			Pen pen = pen_on(s, &rng, on, 2);
			draw_mark(&pen, room, marks);
			continue;
		}
		Rect whole = inset(rect_of(grid, at), gap / 2);
		Rgba color = is_plate < n->accent_share && p->color_count > 1 ? p->colors[1 + (int)(dealt * (p->color_count - 1))] : p->colors[0];
		if (!alike(color, p->colors[0]) || gap > 0 || p->has_lines) lay(s, whole, color, &rng, 0.5);
		Pen pen = pen_on(s, &rng, color, 2);
		Rect room = inset(whole, unit * (p->variant == V_ICONS ? 1.4 : 1));
		if (p->variant == V_ICONS) {
			icon_mark(&pen, room);
			continue;
		}
		if (is_there >= 0.35 + n->fullness * 0.65) continue;
		if (is_printed < n->fine_print) {
			add_small_print(&pen, room);
			room.y += unit * 1.1;
			room.h -= unit * 1.1;
		}
		draw_mark(&pen, room, marks);
	}
}

/* A line round each plate, over them and under what's printed on them. */
static void add_plate_lines(Maker *m, const Sheet *s) {
	Item *item = add_item(m, I_LINE, own_line(s->p, inks_on(s->p->colors[0], s->p).ink));
	Chain *chains = arena_alloc(m->arena, (size_t)s->outlines.n * sizeof(Chain));
	for (int i = 0; i < s->outlines.n; i++) {
		Path path = flattened(m, &s->outlines.v[i]);
		chains[i] = (Chain){.p = path.p, .n = path.n, .closed = true};
	}
	item->chains = chains;
	item->chain_count = s->outlines.n;
	set_stroke(item, s->p, s->p->line_width);
}

/* The sheet in one set of colours. */
static void add_sheet(Maker *m) {
	const Pattern *p = m->p;
	Arena *arena = arena_new();
	Glyphs glyphs = {0};
	Sheet sheet = {.p = p, .n = &p->industrial, .arena = arena, .glyphs = &glyphs, .w = m->w, .h = m->h,
		.flow = wrapped(p->finish.flow_shift), .grid = grid_of(arena, m->w, m->h, p->size)};
	Sheet *s = &sheet;
	/* Kept apart from the rest, so a large mark that moves hides what it comes to lie over and moves
	 * nothing else. */
	Grid under = grid_of(arena, m->w, m->h, p->size);
	s->unit = s->grid.cell / 8;
	Rng thrown = rng_make((double)p->seed * 2654435 + 5);
	Marks marks = marks_of(s);
	if (p->variant == V_POSTER) add_poster(s);
	else if (p->variant == V_TAPE) add_tapes(s, &thrown, &marks);
	else {
		if (p->variant == V_SHEET) {
			add_fields(s, &thrown);
			add_guides(s, 0.25);
			for (int i = 0; i < p->industrial.hero_count; i++) add_hero(s, &p->industrial.heroes[i], &under);
		}
		add_cells(s, &under, &marks);
		if (p->variant != V_SHEET) add_guides(s, 1);
	}

	add_backdrop(m);
	/* The lowest first; of one level fills, then lines, then dots, each as they first came. */
	int *order = arena_alloc(arena, ((size_t)s->group_count + 1) * sizeof(int)), plates = 0;
	for (int i = 0; i < s->group_count; i++) {
		const Group *one = &s->groups[i];
		int at = i;
		for (; at > 0; at--) {
			const Group *other = &s->groups[order[at - 1]];
			if (other->level < one->level || (other->level == one->level && other->sort <= one->sort)) break;
			order[at] = order[at - 1];
		}
		order[at] = i;
	}
	for (int i = 0; i < s->group_count; i++) {
		const Group *g = &s->groups[order[i]];
		if (g->sort == FILLS && (g->level == 0 || g->level == 0.5)) plates = i + 1;
	}
	for (int i = 0; i <= s->group_count; i++) {
		if (i == plates && p->has_lines && s->outlines.n) add_plate_lines(m, s);
		if (i < s->group_count) add_group(m, &s->groups[order[i]]);
	}
	arena_free(arena);
}

static const Pattern *turned(Arena *arena, const Pattern *p, int by) {
	Pattern *out = arena_alloc(arena, sizeof *out);
	*out = *p;
	for (int i = 0; i < p->color_count; i++) out->colors[i] = p->colors[(i + by) % p->color_count];
	return out;
}

/* The colours turn by a wipe, never by blending: halfway between two of them everything would be one
 * grey. Each place on is the whole sheet in those colours, and the next one is drawn over it as far
 * across as it has come. Each is held a while before the next comes. */
void add_industrial(Maker *m) {
	const Pattern *whole = m->p;
	int count = whole->color_count, by = 0;
	double share = 0;
	if (count > 1) {
		double steps = wrapped(whole->finish.color_offset) * count;
		by = (int)floor(steps);
		share = clamp((steps - by - 0.2) / 0.6, 0, 1);
		/* All the way across, there's nothing left of the one before to draw. */
		if (share > 0.999) by++, share = 0;
		share = share * share * (3 - 2 * share);
	}
	m->p = turned(m->arena, whole, by);
	add_sheet(m);
	if (share > 0) {
		m->p = turned(m->arena, whole, by + 1);
		Layer *layer = add_layer(m);
		double w = m->h > m->w ? m->w : lerp(0, m->w, share), h = m->h > m->w ? lerp(0, m->h, share) : m->h;
		Polys *clip = arena_alloc(m->arena, sizeof *clip);
		polys_add(m->arena, clip, (Vec[]){{0, 0}, {w, 0}, {w, h}, {0, h}}, 4);
		layer->clip = clip;
		add_sheet(m);
	}
	m->p = whole;
}
