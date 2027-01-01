#include <stdlib.h>
#include <string.h>

#include "circuit_parts.h"

/* Linjal's Circuit board: chips, traces between them that each find their own way over a grid of places, and light that runs along. */

enum { NO_CHIPS, SCATTERED_CHIPS, MIDDLE_CHIP, CHIPS_IN_ROWS };
enum { NO_PULL, PULL_OUT, PULL_ALONG, PULL_ROUND };
enum { SETS_OFF_ANYWHERE, SETS_OFF_SIDE, SETS_OFF_MIDDLE };
static const struct {
	uint8_t ways, chips, is_round, pull, sets_off;
	float length;                                          /* times the setting */
	int8_t fullness, straightness, togetherness, windings; /* hundredths, added to it */
} LOOKS[BOARD_STYLES] = {
	[BOARD_SCATTERED] = {WAYS_EIGHTHS, SCATTERED_CHIPS, .length = 1},
	[BOARD_PROCESSOR] = {WAYS_EIGHTHS, MIDDLE_CHIP, .pull = PULL_OUT, .length = 1.6f},
	[BOARD_ROUND] = {WAYS_EIGHTHS, MIDDLE_CHIP, .is_round = 1, .pull = PULL_OUT, .length = 1.6f},
	[BOARD_MODULES] = {WAYS_EIGHTHS, CHIPS_IN_ROWS, .length = 0.7f},
	[BOARD_TRACES] = {WAYS_EIGHTHS, .length = 1.2f},
	[BOARD_BUS] = {WAYS_EIGHTHS, .pull = PULL_ALONG, .sets_off = SETS_OFF_SIDE, .length = 6, .straightness = 20, .togetherness = 30},
	[BOARD_RIBBON] = {WAYS_EIGHTHS, .pull = PULL_OUT, .sets_off = SETS_OFF_MIDDLE, .length = 5, .togetherness = 40},
	[BOARD_VORTEX] = {WAYS_EIGHTHS, MIDDLE_CHIP, .is_round = 1, .pull = PULL_ROUND, .length = 3},
	[BOARD_WINDINGS] = {WAYS_EIGHTHS, .length = 3, .windings = 100},
	[BOARD_STREETS] = {WAYS_SQUARE, SCATTERED_CHIPS, .length = 1.2f},
	[BOARD_HONEY] = {WAYS_HEX, .length = 1.3f},
	[BOARD_CALM] = {WAYS_EIGHTHS, .pull = PULL_ALONG, .sets_off = SETS_OFF_SIDE, .length = 4, .fullness = -60, .straightness = 30, .togetherness = 40},
};
enum { MOST_PLACES = 26000 }; /* past that its traces are laid out wider */
/* A link can have so many lights on its chips, each folded over, that they'd take a minute: past as many, chips stay as they are. */
enum { MOST_CHIP_LIGHTS = 400000 };

typedef struct {
	int kind;
	Vec at, half; /* in px of the board as it lies unturned */
	double share;
} Chip;
typedef struct {
	Vec from, to;
} Leg;

typedef struct {
	Maker *m;
	const Circuit *own;
	int style, columns, rows, chip_count, leg_count, start_count;
	bool is_hex;
	const Lattice *lattice;
	double pitch, unit, wide, tall;
	Vec middle, least, turn; /* the least corner of what it covers unturned, and how far it's turned */
	Vec heart;               /* the place in its middle, as a column and row */
	Chip *chips;
	Leg *legs;
	Start *starts;
} Layout;

static Vec turned_about(Vec at, Vec middle, double c, double s) {
	const double x = at.x - middle.x, y = at.y - middle.y;
	return (Vec){middle.x + x * c - y * s, middle.y + x * s + y * c};
}

static Vec place_at(const Layout *o, double c, double r) {
	const double u = c - o->heart.x, v = r - o->heart.y;
	return (Vec){o->middle.x + (u + v * o->lattice->down.x) * o->pitch, o->middle.y + v * o->lattice->down.y * o->pitch};
}

/* The place nearest a spot, unrounded. */
static Vec place_of(const Layout *o, Vec at) {
	const double v = (at.y - o->middle.y) / (o->pitch * o->lattice->down.y);
	return (Vec){(at.x - o->middle.x) / o->pitch - v * o->lattice->down.x + o->heart.x, v + o->heart.y};
}

/* Whether it lies clear of the rest. One that's kept is put there all the same. */
static bool put_chip(Layout *o, Rng *rng, int kind, Vec at, Vec half, bool is_kept) {
	Chip chip = {kind, at, half, 0};
	if (!o->is_hex) {
		/* Its sides lie halfway between places, so its legs are all as long. */
		const Vec place = place_of(o, at);
		const double hc = half.x / o->pitch, hr = half.y / (o->pitch * o->lattice->down.y);
		const Vec from = {js_round(place.x - hc), js_round(place.y - hr)};
		const Vec to = {fmax(js_round(place.x + hc), from.x + 1), fmax(js_round(place.y + hr), from.y + 1)};
		chip.at = place_at(o, (from.x + to.x) / 2, (from.y + to.y) / 2);
		chip.half = (Vec){((to.x - from.x) / 2 + 0.5) * o->pitch, ((to.y - from.y) / 2 + 0.5) * o->pitch};
	}
	chip.share = rng_next(rng);
	bool is_clear = true;
	for (int i = 0; i < o->chip_count && is_clear; i++) {
		const Chip *other = &o->chips[i];
		is_clear = fabs(other->at.x - chip.at.x) > other->half.x + chip.half.x + o->pitch * 4 ||
			fabs(other->at.y - chip.at.y) > other->half.y + chip.half.y + o->pitch * 4;
	}
	if (is_clear || is_kept) o->chips[o->chip_count++] = chip;
	return is_clear;
}

static void lay_chips(Layout *o) {
	const Pattern *p = o->m->p;
	const Circuit *own = o->own;
	Rng rng = rng_make(p->seed * 53.0 + 11);
	const int count = (int)js_round(p->count), sort = LOOKS[o->style].chips, kind = LOOKS[o->style].is_round ? CHIP_ROUND : CHIP_SQUARE;
	const double large = o->unit * 0.13 * own->chip_size;
	const int across = (int)fmax(js_round(sqrt(count * o->wide / o->tall)), 1), down = (int)fmax(js_round((double)count / across), 1);
	const int most = sort == CHIPS_IN_ROWS ? across * down : count;
	o->chips = arena_alloc(o->m->arena, (size_t)(MOST_CIRCUIT_PARTS + most + 1) * sizeof *o->chips);
	for (int i = 0; i < own->part_count; i++) {
		/* Where it was put is on the picture, and the board may be turned. */
		const CircuitPart *part = &own->parts[i];
		const Vec at = turned_about((Vec){part->x * o->m->w, part->y * o->m->h}, o->middle, o->turn.x, -o->turn.y);
		const double half = part->size * o->unit / 2;
		put_chip(o, &rng, part->kind, at, (Vec){half * (part->kind == CHIP_ROUND || part->kind == CHIP_HOLE ? 1 : part->stretch), half}, true);
	}
	if (sort == NO_CHIPS || count < 1) return;
	if (sort == MIDDLE_CHIP) {
		const double half = large * 1.55;
		put_chip(o, &rng, kind, o->middle, (Vec){half * (kind == CHIP_ROUND ? 1 : 1.12), half}, false);
	}
	if (sort == CHIPS_IN_ROWS) {
		const double half = fmin(fmin(large * 0.8, o->wide / across * 0.27), o->tall / down * 0.27);
		for (int i = 0; i < most; i++) {
			const Vec at = {o->least.x + (i % across + 0.5) / across * o->wide, o->least.y + (i / across + 0.5) / down * o->tall};
			put_chip(o, &rng, kind, at, (Vec){half, half}, false);
		}
		return;
	}
	for (int i = 0; i < count - (sort == MIDDLE_CHIP); i++) {
		const double size = rng_next(&rng), wide = rng_next(&rng), side = rng_next(&rng), sort_of = rng_next(&rng);
		const double half = large * (i ? part_way(0.42, 0.9, size) : 1.15), stretch = part_way(0.75, 1.5, wide);
		const bool is_round = sort_of < 0.18, is_strip = !is_round && sort_of < 0.34;
		const Vec shape = is_round ? (Vec){half * 0.5, half * 0.5} :
			!is_strip              ? (Vec){half * sqrt(stretch), half / sqrt(stretch)} :
			side < 0.5             ? (Vec){half * 1.7, half * 0.28} :
									 (Vec){half * 0.28, half * 1.7};
		/* Tried in a few places; where the board is full it's left out. */
		for (int k = 0; k < 14; k++) {
			Vec at;
			at.x = part_way(o->least.x + shape.x * 0.4, o->least.x + o->wide - shape.x * 0.4, rng_next(&rng));
			at.y = part_way(o->least.y + shape.y * 0.4, o->least.y + o->tall - shape.y * 0.4, rng_next(&rng));
			if (put_chip(o, &rng, is_round ? CHIP_ROUND : is_strip ? CHIP_STRIP : CHIP_SQUARE, at, shape, false)) break;
		}
	}
}

/* How far outside a chip a spot is, in px: below 0 inside it. */
static double far_from(const Chip *chip, Vec at) {
	if (chip->kind == CHIP_ROUND || chip->kind == CHIP_HOLE) return js_hypot(at.x - chip->at.x, at.y - chip->at.y) - chip->half.x;
	return fmax(fabs(at.x - chip->at.x) - chip->half.x, fabs(at.y - chip->at.y) - chip->half.y);
}

static bool is_free(const Layout *o, int c, int r) {
	const Vec spot = place_at(o, c, r);
	if (o->is_hex && (spot.x < o->least.x - o->pitch * 2 || spot.x > o->least.x + o->wide + o->pitch * 2)) return false;
	for (int i = 0; i < o->chip_count; i++)
		if (!(far_from(&o->chips[i], spot) > o->pitch * 0.45)) return false;
	return true;
}

typedef struct {
	Vec spot, out;
	int column, row;
	double round;
} Pin;
static int by_round(const void *one, const void *other) {
	const Pin *a = one, *b = other;
	if (a->round != b->round) return a->round < b->round ? -1 : 1;
	return a->row != b->row ? a->row - b->row : a->column - b->column;
}

static double sign_of(double x) { return (x > 0) - (x < 0); }

/* Every chip's legs, going round it: each a place just outside, heading straight away from it. */
static void lay_legs(Layout *o) {
	Arena *arena = o->m->arena;
	const int all = o->columns * o->rows;
	uint8_t *pinned = arena_alloc(arena, (size_t)all);
	memset(pinned, 0, (size_t)all);
	Pin *pins = arena_alloc(arena, (size_t)all * sizeof *pins);
	o->legs = arena_alloc(arena, (size_t)all * sizeof *o->legs);
	o->starts = arena_alloc(arena, (size_t)(all + o->rows + o->columns * 2) * sizeof *o->starts);
	const double pitch = o->pitch;
	for (int k = 0; k < o->chip_count; k++) {
		const Chip *chip = &o->chips[k];
		if (chip->kind == CHIP_HOLE || chip->kind == CHIP_BARE) continue;
		const Vec half = chip->half, low = place_of(o, (Vec){chip->at.x - half.x - pitch * 2, chip->at.y - half.y - pitch * 2});
		const Vec high = place_of(o, (Vec){chip->at.x + half.x + pitch * 2, chip->at.y + half.y + pitch * 2});
		const double slack = o->is_hex ? o->rows / 2.0 : 0;
		int count = 0;
		for (int r = (int)fmax(floor(low.y), 0); r <= ceil(high.y) && r < o->rows; r++) {
			for (int c = (int)fmax(floor(low.x - slack), 0); c <= ceil(high.x + slack) && c < o->columns; c++) {
				if (pinned[r * o->columns + c]) continue;
				const Vec spot = place_at(o, c, r);
				const double far = far_from(chip, spot), dx = spot.x - chip->at.x, dy = spot.y - chip->at.y;
				if (far < pitch * 0.45 || far > pitch * 1.4) continue;
				Vec out;
				if (chip->kind == CHIP_ROUND) {
					const double from = js_hypot(dx, dy);
					out = (Vec){dx / from, dy / from};
				} else {
					/* Not at its corners, and along one side alone on a strip. */
					const double over_x = fabs(dx) - half.x, over_y = fabs(dy) - half.y;
					if ((over_x < 0) == (over_y < 0) || !(far < pitch * (o->is_hex ? 1.3 : 0.6))) continue;
					out = over_x > over_y ? (Vec){sign_of(dx), 0} : (Vec){0, sign_of(dy)};
					if (chip->kind == CHIP_STRIP && (half.x > half.y) != (out.x == 0)) continue;
				}
				pins[count++] = (Pin){spot, out, c, r, atan2(dy, dx)};
			}
		}
		qsort(pins, (size_t)count, sizeof *pins, by_round);
		for (int i = 0; i < count; i++) {
			const Pin *pin = &pins[i];
			const double far = far_from(chip, pin->spot);
			pinned[pin->row * o->columns + pin->column] = 1;
			o->starts[o->start_count++] = (Start){pin->column, pin->row, step_towards(o->lattice, pin->out), k};
			o->legs[o->leg_count++] = (Leg){{pin->spot.x - pin->out.x * far, pin->spot.y - pin->out.y * far}, pin->spot};
		}
	}
}

/* Traces that set off side by side from one end of the board. */
static void lay_ends(Layout *o) {
	const int sets_off = LOOKS[o->style].sets_off;
	const double fullness = between(o->own->fullness + LOOKS[o->style].fullness / 100.0 + 0.4, 0.05, 1);
	Rng rng = rng_make(o->m->p->seed * 19.0 + 1);
	if (sets_off == SETS_OFF_SIDE) {
		const int column = o->is_hex ? (int)fmax(ceil(place_of(o, (Vec){o->least.x - o->pitch, 0}).x), 0) : 0;
		for (int r = 0; r < o->rows;) {
			const int bundle = 1 + (int)(rng_next(&rng) * 9), first = r;
			/* However few there are, one lies near the middle. */
			const bool is_on = rng_next(&rng) < fullness || (r <= o->heart.y && r + bundle > o->heart.y);
			for (; r < first + bundle && r < o->rows; r++)
				if (is_on) o->starts[o->start_count++] = (Start){column, r, 0, 500 + first};
			r += rng_next(&rng) < 0.5;
		}
	} else if (sets_off == SETS_OFF_MIDDLE) {
		const int wide = (int)js_round(o->columns * 0.32 * fullness), heading = step_towards(o->lattice, (Vec){0, -1});
		for (int k = -wide; k <= wide; k++)
			o->starts[o->start_count++] = (Start){(int)js_round(o->heart.x + k + (o->is_hex ? -o->rows / 4.0 : 0)), o->rows - 1, heading, 500 + (k + wide) / 5};
	}
}

static Vec pull_at(const void *of, int c, int r) {
	const Layout *o = of;
	const int pull = LOOKS[o->style].pull;
	if (pull == PULL_ALONG) return (Vec){0.55, 0};
	const Vec spot = place_at(o, c, r);
	const Vec about = LOOKS[o->style].sets_off == SETS_OFF_MIDDLE ? (Vec){o->middle.x, o->least.y + o->tall + o->unit * 0.35} : o->middle;
	const double x = spot.x - about.x, y = spot.y - about.y, length = js_hypot(x, y), far = length ? length : 1;
	if (pull == PULL_OUT) return (Vec){x / far * 0.8, y / far * 0.8};
	return (Vec){-y / far * 0.95 + x / far * 0.25, x / far * 0.95 + y / far * 0.25};
}

/* --- Lines --- */

/* Its corners, each cut off by up to `reach` with a curve in short pieces. */
void line_rounded(Maker *m, const Path *line, double reach, int pieces, Path *out) {
	for (int i = 0; i < line->n; i++) {
		const Vec at = line->p[i];
		if (reach <= 0 || !i || i == line->n - 1) {
			path_add(m, out, at);
			continue;
		}
		Vec cut[2];
		for (int k = 0; k < 2; k++) {
			const double x = line->p[i + 2 * k - 1].x - at.x, y = line->p[i + 2 * k - 1].y - at.y, long_by = js_hypot(x, y), far = long_by ? long_by : 1, by = fmin(reach, far / 2) / far;
			cut[k] = (Vec){at.x + x * by, at.y + y * by};
		}
		for (int k = 0; k <= pieces; k++) {
			const double t = (double)k / pieces, a = (1 - t) * (1 - t), b = 2 * t * (1 - t), c = t * t;
			path_add(m, out, (Vec){cut[0].x * a + at.x * b + cut[1].x * c, cut[0].y * a + at.y * b + cut[1].y * c});
		}
	}
}

static void corners_of(Maker *m, const Layout *o, const Route *route, double reach, Path *out) {
	Path at = {0};
	for (int i = 0; i < route->count; i++) {
		const int16_t *one = route->places[i];
		if (i && i < route->count - 1 && one[0] - one[-2] == one[2] - one[0] && one[1] - one[-1] == one[3] - one[1]) continue;
		path_add(m, &at, place_at(o, one[0], one[1]));
	}
	line_rounded(m, &at, reach, 5, out);
}

double line_length(const Path *line) {
	double sum = 0;
	for (int i = 1; i < line->n; i++) sum += js_hypot(line->p[i].x - line->p[i - 1].x, line->p[i].y - line->p[i - 1].y);
	return sum;
}

/* The part of a line from one length along it to another; nothing where that's off its ends. */
void line_part(Maker *m, const Path *line, double from, double to, Path *part) {
	double gone = 0;
	part->n = 0;
	for (int i = 1; i < line->n; i++) {
		const Vec a = line->p[i - 1], b = line->p[i];
		const double length = js_hypot(b.x - a.x, b.y - a.y), start = fmax(from - gone, 0), end = fmin(to - gone, length);
		if (end > start && length > 0) {
			if (!part->n) path_add(m, part, (Vec){a.x + (b.x - a.x) * start / length, a.y + (b.y - a.y) * start / length});
			path_add(m, part, (Vec){a.x + (b.x - a.x) * end / length, a.y + (b.y - a.y) * end / length});
		}
		gone += length;
	}
}

/* --- What's drawn --- */

typedef struct {
	Path spots, shown; /* all of it, and as much as has been drawn */
	double length, width, light, part_at, part_kind; /* the light is where it runs, or below 0 */
	bool is_done, has_part;
	Rgba color;
} Trace;

/* What each colour of a set is for; a set of few does more with each. */
typedef struct {
	Rgba ground, trace, accent, chip, on_chip, light, shadow;
} BoardInks;

typedef struct {
	const Layout *o;
	Pen pen;
	Bending bending;
	BoardInks inks;
	double time;
	bool is_bent, flips_x, flips_y;
	int chip_lights;
	Path line, part; /* used over and over */
} Drawing;

static const Rgba WHITE = {255, 255, 255, 255}, BLACK = {0, 0, 0, 255};

static BoardInks board_inks(const Pattern *p) {
	const int n = p->color_count;
	BoardInks k = {.ground = p->colors[0]};
	const bool is_light = color_lightness(k.ground) > 0.5;
	k.trace = n > 1 ? p->colors[1] : WHITE, k.accent = n > 2 ? p->colors[2] : k.trace;
	k.chip = n > 3 ? p->colors[3] : color_mix(k.ground, BLACK, is_light ? 0.82 : 0.6);
	/* The first of these that shows on the chips. */
	const Rgba shows[] = {k.accent, k.trace, k.ground, WHITE};
	k.on_chip = k.accent;
	for (int i = 3; i >= 0; i--)
		if (fabs(color_lightness(shows[i]) - color_lightness(k.chip)) > 0.3) k.on_chip = shows[i];
	/* On a pale board with no colour for it, light is a gap that runs along. */
	k.light = n > 4 ? p->colors[4] : is_light ? k.ground : color_mix(k.accent, WHITE, 0.6);
	k.shadow = color_mix(k.ground, BLACK, is_light ? 0.18 : 0.5);
	return k;
}

static Vec flipped(const Drawing *d, Vec at) {
	return (Vec){d->flips_x ? 2 * d->o->middle.x - at.x : at.x, d->flips_y ? 2 * d->o->middle.y - at.y : at.y};
}

Bending bending_make(Maker *m, double melt, double bulge, double unit, double time) {
	Bending made = {.melt = melt, .bulge = bulge, .unit = unit, .drift = sin(time * TAU) * unit * 0.02, .reach = js_hypot(m->w, m->h) / 2, .middle = {m->w / 2, m->h / 2}};
	for (int i = 0; melt > 0 && i < 2; i++) made.melts[i] = noise_make(m->arena, m->p->seed + 31.0 + i, unit * 0.55, 0.15);
	return made;
}

Vec bending_at(const Bending *by, Vec at) {
	Vec to = at;
	if (by->melt > 0) {
		const double far = by->melt * by->unit * 0.55;
		to.x += (noise_at(&by->melts[0], at.x + by->drift, at.y) - 0.5) * far;
		to.y += (noise_at(&by->melts[1], at.x, at.y + by->drift) - 0.5) * far;
	}
	if (by->bulge != 0) {
		const double dx = to.x - by->middle.x, dy = to.y - by->middle.y, far = fmin(js_hypot(dx, dy) / by->reach, 1), grown = 1 + by->bulge * 0.75 * (1 - far * far);
		to = (Vec){by->middle.x + dx * grown, by->middle.y + dy * grown};
	}
	return to;
}

/* Where a place on the picture is once the board has melted, swollen and been folded over. */
static Vec melted(const void *by, Vec at) {
	const Drawing *d = by;
	return flipped(d, bending_at(&d->bending, at));
}

/* Straight lines stay straight unless the board is bent, which the pen then does on their way. */
static Vec shown(const Drawing *d, Vec at) {
	const Vec on = turned_about(at, d->o->middle, d->o->turn.x, d->o->turn.y);
	return d->is_bent ? on : flipped(d, on);
}

static void draw_line(Drawing *d, const Path *line, Vec by, Rgba color, double width, int how) {
	d->line.n = 0;
	for (int i = 0; i < line->n; i++) path_add(d->o->m, &d->line, shown(d, (Vec){line->p[i].x + by.x, line->p[i].y + by.y}));
	pen_line(&d->pen, d->line.p, d->line.n > 1 ? d->line.n : 0, color, width, 0, how);
}

static void draw_block(Drawing *d, Vec at, Vec way, double from, double to, double half, Rgba color) {
	const double pitch = d->o->pitch, u[] = {from, to, to, from}, v[] = {-half, -half, half, half};
	Vec block[4];
	for (int i = 0; i < 4; i++) block[i] = shown(d, (Vec){at.x + (u[i] * way.x - v[i] * way.y) * pitch, at.y + (u[i] * way.y + v[i] * way.x) * pitch});
	pen_area(&d->pen, color), pen_outline(&d->pen, block, 4);
}

static void draw_round(Drawing *d, Vec at, double radius, Rgba color) {
	Vec round[162];
	const int n = arc_of(round, at, radius, radius, 0, TAU, 0);
	for (int i = 0; i < n; i++) round[i] = shown(d, round[i]);
	pen_area(&d->pen, color), pen_outline(&d->pen, round, n);
}

/* A small part on its trace. */
static void draw_part(Drawing *d, const Trace *trace) {
	const double at = trace->length * part_way(0.3, 0.7, trace->part_at), pitch = d->o->pitch;
	line_part(d->o->m, &trace->spots, at - 0.01, at + 0.01, &d->part);
	if (d->part.n < 2) return;
	const Vec a = d->part.p[0], b = d->part.p[1];
	const double angle = atan2(b.y - a.y, b.x - a.x);
	const Vec way = {cos(angle), sin(angle)};
	if (trace->part_kind < 0.55) {
		draw_block(d, a, way, -0.95, 0.95, 0.36, d->inks.accent);
		draw_block(d, a, way, -0.55, 0.55, 0.36, d->inks.chip);
	} else {
		draw_round(d, a, pitch * 0.56, d->inks.accent);
		draw_round(d, a, pitch * 0.4, d->inks.chip);
	}
}

static int chip_outline(const Drawing *d, const Chip *chip, Vec half, double by, Vec *out) {
	int n = 4;
	const double x = half.x - by, y = half.y - by;
	if (chip->kind == CHIP_ROUND || chip->kind == CHIP_HOLE) n = arc_of(out, chip->at, fmax(x, 0.1), fmax(y, 0.1), 0, TAU, 0);
	else for (int i = 0; i < 4; i++) out[i] = (Vec){chip->at.x + (i == 1 || i == 2 ? x : -x), chip->at.y + (i > 1 ? y : -y)};
	for (int i = 0; i < n; i++) out[i] = shown(d, out[i]);
	return n;
}

static void draw_chip(Drawing *d, const Chip *chip, bool is_first) {
	Pen *pen = &d->pen;
	const Circuit *own = d->o->own;
	const double pitch = d->o->pitch, x = chip->at.x, y = chip->at.y;
	const Vec half = {chip->half.x - pitch * 0.12, chip->half.y - pitch * 0.12};
	Vec outline[162];
	int n = chip_outline(d, chip, half, 0, outline);
	if (own->relief > 0) {
		const double by = own->relief * pitch * 0.9;
		Vec shadow[162];
		for (int i = 0; i < n; i++) shadow[i] = (Vec){outline[i].x + by * 0.7, outline[i].y + by};
		pen_area(pen, d->inks.shadow), pen_outline(pen, shadow, n);
	}
	pen_area(pen, chip->kind == CHIP_HOLE ? d->inks.accent : d->inks.chip), pen_outline(pen, outline, n);
	if (chip->kind == CHIP_HOLE) {
		n = chip_outline(d, chip, half, fmin(half.x * 0.3, pitch * 0.8), outline);
		pen_area(pen, d->inks.ground), pen_outline(pen, outline, n);
		return;
	}
	const double thin = fmax(pitch * 0.09, 0.4), least = fmin(half.x, half.y), detail = own->chip_detail;
	const Rgba ink = d->inks.on_chip;
	if (detail > 0 && least > pitch * 0.8) {
		n = chip_outline(d, chip, half, fmin(pitch * 0.55, least * 0.3), outline);
		pen_line(pen, outline, n, ink, thin * fmin(detail / 0.3, 1), 0, PEN_CLOSED);
	}
	/* The dot that says which way round it goes. */
	if (detail >= 0.35 && least > pitch * 2)
		pen_dot(pen, shown(d, (Vec){chip->kind == CHIP_ROUND ? x : x - half.x + pitch * 1.5, y - half.y + pitch * 1.5}), 1, ink, pitch * 0.5, 1);
	if (detail > 0.6 && least > pitch * 2.6) {
		const double core = fmin(least * 0.5, least - pitch * 2);
		const int cells = (int)fmax(js_round(core / (pitch * 0.55)), 2);
		/* They grow in, so a chip doesn't change all at once as this is turned up. */
		const double most = fmin(core * 1.7 / (cells - 1) / 1.5, pitch * 0.6) * fmin((detail - 0.6) / 0.2, 1);
		if ((d->chip_lights += cells * cells) > MOST_CHIP_LIGHTS) return;
		for (int i = 0; i < cells * cells; i++) {
			const double u = (double)(i % cells) / (cells - 1) - 0.5, v = (double)(i / cells) / (cells - 1) - 0.5;
			const double beat = sin((d->time + chip->share + js_hypot(u, v) * 0.7) * TAU);
			pen_dot(pen, shown(d, (Vec){x + u * core * 1.7, y + v * core * 1.7}), between(0.55 + 0.45 * beat, 0.15, 1), ink, most, 4);
		}
	} else if (detail >= 0.35 && is_first && !d->is_bent && d->o->turn.y == 0 && d->o->turn.x == 1 && least > pitch * 1.6) {
		char words[8];
		Rng rng = rng_make(floor(chip->share * 1e6) + 3);
		industrial_code(&rng, words);
		const double type = fmin(least * 0.42, (half.x * 2 - pitch * 2) / ((double)strlen(words) * 0.62));
		if (type > 4) pen_text(pen, words, chip->at, ink, type, TO_MIDDLE, false, false);
	}
}

static Trace *traces_of(const Layout *o, const BoardInks *inks, const Route *routes, int count) {
	Maker *m = o->m;
	const Pattern *p = m->p;
	const Circuit *own = o->own;
	Trace *traces = arena_alloc(m->arena, (size_t)(count + 1) * sizeof *traces);
	/* The accent is for a few alone, where there are colours besides. */
	Rgba marks[MOST_COLORS];
	int mark_total = 0;
	for (int i = 0; i < mark_count(p); i++)
		if (i != 2 || mark_count(p) < 3) marks[mark_total++] = mark_colors(p)[i];
	for (int i = 0; i < count; i++) {
		const Route *route = &routes[i];
		Trace *t = &traces[i];
		Rng rng = rng_make(p->seed * 41.0 + i * 7.0 + 1);
		double r[7];
		for (int k = 0; k < 7; k++) r[k] = rng_next(&rng);
		*t = (Trace){.color = inks->trace, .light = r[2] < own->light_share ? r[3] : -1, .part_at = r[5], .part_kind = r[6]};
		corners_of(m, o, route, own->corner_rounding * o->pitch * 1.6, &t->spots);
		t->length = line_length(&t->spots);
		/* Those drawn first are done first, and the last just as everything is drawn. */
		const double late = route->is_from_chip ? route->share * 0.35 : 0.2 + route->share * 0.4;
		const double done = own->drawn >= 1 ? 1 : between((own->drawn - late) / (1 - late - 0.1), 0, 1);
		t->is_done = done >= 1, t->shown = t->spots;
		if (!t->is_done) t->shown = (Path){0}, line_part(m, &t->spots, 0, t->length * done, &t->shown);
		if (own->coloring == TRACED_BY_BUNDLE) t->color = marks[(int)left_of(route->owner * 7.0 + p->seed, mark_total)];
		if (own->coloring == TRACED_BY_LENGTH) t->color = color_ramp(marks, mark_total, js_round(between(route->count / (own->trace_length * 1.6), 0, 1) * 5) / 5);
		if (own->coloring == TRACED_ACROSS)
			t->color = color_ramp(marks, mark_total, js_round(between(t->spots.p[t->spots.n / 2].x / m->w, 0, 1) * 9) / 9);
		if (r[1] < own->accent_share) t->color = inks->accent;
		t->width = fmin(o->pitch * own->trace_width * (r[0] < own->width_variation * 0.4 ? 1 + own->width_variation * 1.4 : 1), o->pitch);
		t->has_part = r[4] < own->part_share && t->length > o->pitch * 5;
	}
	return traces;
}

static void draw_board(Drawing *d, const Trace *traces, int count, const uint8_t *taken, bool is_first) {
	static const double DASHES[4][2] = {[TRACED_DASHED] = {2.4, 2.4}, [TRACED_DOTTED] = {0.01, 2}};
	const Layout *o = d->o;
	const Circuit *own = o->own;
	const BoardInks *inks = &d->inks;
	Pen *pen = &d->pen;
	const double pitch = o->pitch, seed = o->m->p->seed;
	const Vec here = {0, 0};
	pen->areas++;
	if (own->relief > 0) {
		const double by = own->relief * pitch * 0.45;
		for (int i = 0; i < count; i++) draw_line(d, &traces[i].shown, (Vec){by * 0.7, by}, inks->shadow, traces[i].width * 1.05, PEN_ROUND);
		pen->areas++;
	}
	/* Free places as holes in the board, in a copper of its own. */
	for (int i = 0; own->via_share > 0 && i < o->columns * o->rows; i++)
		if (!taken[i] && left_of(sin(i * 12.9898 + seed) * 43758.5453, 1) < own->via_share)
			pen_dot(pen, shown(d, place_at(o, i % o->columns, i / o->columns)), 1, color_mix(inks->trace, inks->ground, 0.45), pitch * 0.24, 1);
	for (int i = 0; i < o->leg_count; i++)
		draw_line(d, &(Path){(Vec[]){o->legs[i].from, o->legs[i].to}, 2, 2}, here, inks->accent, pitch * fmax(own->trace_width, 0.2), 0);
	pen->dash = DASHES[own->drawn_as][0], pen->gap = DASHES[own->drawn_as][1];
	for (int i = 0; i < count; i++) draw_line(d, &traces[i].shown, here, traces[i].color, traces[i].width, PEN_ROUND);
	pen->dash = pen->gap = 0;
	if (own->drawn_as == TRACED_HOLLOW) {
		pen->areas++;
		for (int i = 0; i < count; i++) draw_line(d, &traces[i].shown, here, inks->ground, traces[i].width * 0.5, PEN_ROUND);
	}

	/* Light runs along, its tail fading behind it. */
	pen->areas++;
	enum { TAIL = 4 };
	const double all = own->light_length * pitch;
	for (int k = 0; k < TAIL; k++)
		for (int i = 0; i < count; i++) {
			const Trace *t = &traces[i];
			if (t->light < 0 || !t->is_done) continue;
			const double end = left_of(d->time * own->light_rounds + t->light, 1) * (t->length + all);
			line_part(o->m, &t->spots, fmax(end - all * (1 - (double)k / TAIL), 0), fmin(end, t->length), &d->part);
			draw_line(d, &d->part, here, color_mix(t->color, inks->light, pow((k + 1.0) / TAIL, 0.8)), t->width * 1.02, PEN_ROUND | (k == TAIL - 1 ? PEN_GLOWS : 0));
		}
	for (int i = 0; i < count; i++)
		if (traces[i].has_part && traces[i].is_done) draw_part(d, &traces[i]);

	/* Pads at both ends of every trace. */
	pen->areas++;
	for (int round = 0; round < (own->pad_size > 0 ? own->pads == PAD_DOTS ? 1 : 2 : 0); round++) {
		pen->draws_squares = !round && own->pads == PAD_SQUARES;
		for (int i = 0; i < count; i++)
			for (int end = 0; end < 1 + traces[i].is_done; end++)
				pen_dot(pen, shown(d, traces[i].spots.p[end ? traces[i].spots.n - 1 : 0]), 1, round ? inks->ground : inks->accent,
					pitch * own->pad_size * (round ? 0.46 : 1), 1);
		pen->draws_squares = false;
		pen->areas++;
	}
	/* Chips lie over everything that runs under them. */
	for (int i = 0; i < o->chip_count; i++)
		if (o->chips[i].kind != CHIP_BARE) draw_chip(d, &o->chips[i], is_first);
}

void add_circuit_board(Maker *m) {
	const Pattern *p = m->p;
	const Circuit *own = &p->circuit;
	add_backdrop(m);
	Layout o = {.m = m, .own = own, .style = p->variant, .unit = fmin(m->w, m->h), .middle = {m->w / 2, m->h / 2}};
	const double angle = p->angle / 360 * TAU;
	o.turn = (Vec){cos(angle), sin(angle)};
	Vec most = {-INFINITY, -INFINITY};
	o.least = (Vec){INFINITY, INFINITY};
	for (int i = 0; i < 4; i++) {
		const Vec corner = turned_about((Vec){i % 2 ? m->w : 0, i / 2 ? m->h : 0}, o.middle, o.turn.x, -o.turn.y);
		o.least = (Vec){fmin(o.least.x, corner.x), fmin(o.least.y, corner.y)}, most = (Vec){fmax(most.x, corner.x), fmax(most.y, corner.y)};
	}
	o.wide = most.x - o.least.x, o.tall = most.y - o.least.y;
	o.lattice = &LATTICES[(own->corners ? own->corners : LOOKS[p->variant].ways) - 1];
	o.is_hex = o.lattice->count == 6;
	o.pitch = fmax(p->size, sqrt(o.wide * o.tall / MOST_PLACES));
	/* Two places past each side, so what runs off the picture does so out of sight. */
	o.rows = (int)ceil(o.tall / (o.pitch * o.lattice->down.y)) + 4;
	o.columns = (int)ceil(o.wide / o.pitch) + 4 + (o.is_hex ? (o.rows + 1) / 2 : 0);
	o.heart = (Vec){(o.columns - 1) / 2.0, (o.rows - 1) / 2.0};
	lay_chips(&o);
	lay_legs(&o);
	lay_ends(&o);

	uint8_t *taken = arena_alloc(m->arena, (size_t)(o.columns * o.rows));
	for (int i = 0; i < o.columns * o.rows; i++) taken[i] = !is_free(&o, i % o.columns, i / o.columns);
	const double added[] = {LOOKS[p->variant].fullness / 100.0, LOOKS[p->variant].straightness / 100.0, LOOKS[p->variant].togetherness / 100.0};
	const float length = LOOKS[p->variant].length;
	int count;
	const Route *routes = routes_of(m->arena, &(RouteWants){.lattice = o.lattice, .columns = o.columns, .rows = o.rows, .starts = o.starts,
		.start_count = o.start_count, .fullness = between(own->fullness + added[0], 0, 1), .longest = own->trace_length * (js_round(length * 10) / 10),
		.straightness = between(own->straightness + added[1], 0, 1), .togetherness = between(own->togetherness + added[2], 0, 1),
		.windings = fmax(own->windings, LOOKS[p->variant].windings / 100.0), .seed = p->seed, .pull = LOOKS[p->variant].pull ? pull_at : NULL, .of = &o}, taken, &count);

	Drawing d = {.o = &o, .pen = {.m = m}, .inks = board_inks(p), .time = p->finish.flow_shift - floor(p->finish.flow_shift),
		.is_bent = own->melt > 0 || own->bulge != 0};
	d.bending = bending_make(m, own->melt, own->bulge, o.unit, d.time);
	const Trace *traces = traces_of(&o, &d.inks, routes, count);
	/* Folded over, each part of the picture is drawn through a window of its own. */
	for (int k = 0; k < 4; k++) {
		const int i = k >> 1 | (k & 1) << 1; /* down before across */
		if (i & ~own->mirror) continue;
		d.flips_x = i & MIRROR_SIDES, d.flips_y = i & MIRROR_ENDS;
		const double w = own->mirror & MIRROR_SIDES ? m->w / 2 : m->w, h = own->mirror & MIRROR_ENDS ? m->h / 2 : m->h;
		const Room pane = {d.flips_x ? w : 0, d.flips_y ? h : 0, w, h};
		d.pen.window = &pane;
		if (d.is_bent) d.pen.melt = melted, d.pen.melted = &d;
		draw_board(&d, traces, count, taken, !i);
	}
	pen_end(&d.pen, fmin(own->glow, 1), fmin(fmax(o.pitch * 0.9 * own->glow, 0.5), 2000));
}
