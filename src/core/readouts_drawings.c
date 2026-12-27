#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "readouts_parts.h"

/* The instruments of Readouts: each draws itself in a box from a throw of its own and a moment of its loop, and says what
 * it reads there, counted or measured off the drawing. As Linjal's patternInstruments.ts has them. */

enum { MOST_SPOTS = 280 };

static int count_of(int from, int to, double detail) { return (int)js_round(part_way(from, to, detail)); }
static double thrown(Sheet *s) { return rng_next(&s->rng); }
/* From `least`, and up to `more` over it. */
static double from_up(Sheet *s, double least, double more) { return least + thrown(s) * more; }
static Vec middle_in(const Room *box) { return (Vec){box->x + box->width / 2, box->y + box->height / 2}; }
static double reach_in(const Room *box) { return fmin(box->width, box->height) / 2; }
static Vec out_from(Vec at, double angle, double far) { return (Vec){at.x + cos(angle) * far, at.y + sin(angle) * far}; }
static double in_degrees(double angle) { return angle * 180 / M_PI; }

__attribute__((format(printf, 3, 4))) static void say(Fact *fact, const char *label, const char *format, ...) {
	va_list values;
	va_start(values, format);
	const bool is_live = *format == '!'; /* it changes as the instrument moves */
	vsnprintf(fact->value, sizeof fact->value, format + is_live, values);
	va_end(values);
	fact->label = label, fact->is_live = is_live;
}
/* So that none is below 0 only by a hair. */
static double hundredths(double x) { return fabs(x) < 0.005 ? 0 : x; }
static double tenths(double x) { return fabs(x) < 0.05 ? 0 : x; }
static int whole(double x) { return (int)js_round(x); }

static void side(Sheet *s, Vec a, Vec b, Rgba color, double width, double dash) { pen_line(s->pen, (Vec[]){a, b}, 2, color, width, dash, 0); }
static void across(Sheet *s, double from, double to, double y, Rgba color, double width, double dash) { side(s, (Vec){from, y}, (Vec){to, y}, color, width, dash); }
static void down(Sheet *s, double x, double from, double to, Rgba color, double width, double dash) { side(s, (Vec){x, from}, (Vec){x, to}, color, width, dash); }
static void ring(Sheet *s, Vec at, double radius, Rgba color, double width) {
	Vec p[161];
	pen_line(s->pen, p, arc_of(p, at, radius, radius, 0, TAU, 0), color, width, 0, PEN_CLOSED);
}
static void disc(Sheet *s, Vec at, double radius, Rgba color) {
	Vec p[161];
	pen_area(s->pen, color);
	pen_outline(s->pen, p, arc_of(p, at, radius, radius, 0, TAU, 0));
}

/* A smooth line of chance that comes back after a loop, about -1 to 1. */
typedef struct {
	int waves;
	double whole;
	struct {
		double often, from, laps;
	} parts[6];
} Sway;
static Sway sway_make(Sheet *s, int waves, int most) {
	Sway sway = {.waves = waves};
	for (int i = 0; i < waves; i++) {
		const double often = (i + 1) * (0.7 + thrown(s) * 0.6), from = thrown(s) * TAU, way = thrown(s) < 0.5 ? -1 : 1;
		sway.parts[i].often = often, sway.parts[i].from = from;
		sway.parts[i].laps = way * (1 + floor(thrown(s) * (i + 1 < most ? i + 1 : most)));
		sway.whole += 1 / (1 + i * 0.8);
	}
	sway.whole *= 0.62;
	return sway;
}
static double sway_at(const Sway *sway, double at, double time) {
	double sum = 0;
	for (int i = 0; i < sway->waves; i++) sum += 1 / (1 + i * 0.8) * sin(sway->parts[i].often * at * TAU + sway->parts[i].from + sway->parts[i].laps * time * TAU);
	return sum / sway->whole;
}

/* Short lines round a circle, every so many of them longer. */
static void ticks_round(Sheet *s, Vec at, double radius, int amount, int every, double length, double turn) {
	for (int i = 0; i < amount; i++) {
		const double angle = (double)i / amount * TAU + turn;
		const bool is_long = i % every == 0;
		side(s, out_from(at, angle, radius - (is_long ? length : length * 0.45)), out_from(at, angle, radius), is_long ? s->inks.ink : s->inks.mid, s->thin, 0);
	}
}

typedef struct {
	double x, y, z;
} Place;
static Place turned(Place p, double round, double over) {
	const double c = cos(round), n = sin(round), x = p.x * c + p.z * n, z = p.z * c - p.x * n;
	return (Place){x, p.y * cos(over) - z * sin(over), z * cos(over) + p.y * sin(over)};
}

static void draw_field(Sheet *s, Fact *facts) {
	const Room box = s->box;
	const double shorter = fmin(box.width, box.height), step = shorter / count_of(8, 26, s->detail);
	const int columns = (int)floor(box.width / step), rows = (int)floor(box.height / step);
	Vec poles[3];
	const int pole_count = 2 + (int)(thrown(s) * 2);
	for (int i = 0; i < pole_count; i++) {
		const double x = from_up(s, 0.18, 0.64), y = from_up(s, 0.18, 0.64), far = from_up(s, 0.04, 0.08), angle = thrown(s) * TAU + s->time * TAU * (i % 2 ? -1 : 1);
		poles[i] = (Vec){box.x + box.width * (x + cos(angle) * far), box.y + box.height * (y + sin(angle) * far)};
	}
	const double left = box.x + (box.width - columns * step) / 2, top = box.y + (box.height - rows * step) / 2, near = shorter * 0.6 * s->accent_share;
	double strongest = 0;
	for (int i = 0; i < rows * columns; i++) {
		const double x = left + (i % columns + 0.5) * step, y = top + (i / columns + 0.5) * step;
		Vec f = {0, 0};
		bool is_near = false;
		for (int k = 0; k < pole_count; k++) {
			const double dx = x - poles[k].x, dy = y - poles[k].y, far = hypot(dx, dy) + step * 0.4, pull = (k % 2 ? -1 : 1) / (far * far);
			f.x += pull * dx, f.y += pull * dy;
			is_near |= k == 0 && far < near;
		}
		const double strength = fmax(hypot(f.x, f.y), 1e-12), length = step * part_way(0.2, 0.42, between(strength * step * 3, 0, 1));
		strongest = fmax(strongest, strength);
		const Vec u = {f.x / strength * length, f.y / strength * length};
		pen_line(s->pen, (Vec[]){{x - u.x, y - u.y}, {x + u.x, y + u.y}}, 2, is_near ? s->inks.accent : s->inks.ink, s->thin * 1.2, 0, PEN_ROUND);
	}
	for (int i = 0; i < pole_count; i++) ring(s, poles[i], step * 0.3, i % 2 ? s->inks.ink : s->inks.accent, s->thin * 1.4);
	say(&facts[0], "NEEDLES", "%d", columns * rows);
	say(&facts[1], "POLES", "%d", pole_count);
	say(&facts[2], "PEAK", "!%.2f", hundredths(strongest * step));
}

static double windowed(double share) { return pow(sin(share * M_PI), 0.7); }

static void draw_trace(Sheet *s, Fact *facts) {
	enum { PIECES = 170 };
	const Room box = s->box;
	const Inks *inks = &s->inks;
	const int channels = count_of(2, 8, s->detail);
	Sway waves[8];
	for (int i = 0; i < channels; i++) waves[i] = sway_make(s, 4, 3);
	const double middle = box.y + box.height / 2;
	for (int i = 0; i <= 8; i++) down(s, box.x + box.width * i / 8, box.y, box.y + box.height, inks->faint, s->thin, 3);
	across(s, box.x, box.x + box.width, middle, inks->mid, s->thin, 0);
	Vec spots[PIECES + 1];
	double sums[PIECES + 1] = {0};
	for (int k = 0; k < channels; k++) {
		for (int i = 0; i <= PIECES; i++) {
			const double share = (double)i / PIECES, at = sway_at(&waves[k], share * 1.6, s->time);
			sums[i] += at;
			spots[i] = (Vec){box.x + box.width * share, middle - at * windowed(fmin(share, 1)) * box.height * 0.17};
		}
		pen_line(s->pen, spots, PIECES + 1, inks->mid, s->thin, 0, 0);
	}
	int peak = 0;
	for (int i = 0; i <= PIECES; i++) {
		sums[i] *= windowed((double)i / PIECES) * 0.42 / sqrt(channels);
		if (sums[i] > sums[peak]) peak = i;
		spots[i].y = middle - between(sums[i], -0.92, 0.92) * box.height * 0.5;
	}
	pen_line(s->pen, spots, PIECES + 1, inks->accent, s->thin * 2, 0, PEN_GLOWS);
	const Vec at = spots[peak];
	down(s, at.x, at.y, box.y + box.height, inks->accent, s->thin, 4);
	disc(s, at, s->thin * 4, inks->accent);
	disc(s, at, s->thin * 2, inks->ground);
	const double where = (double)peak / PIECES;
	say(&facts[0], "CHANNELS", "%d", channels);
	say(&facts[1], "PEAK AT", "!%.2f", hundredths(where));
	say(&facts[2], "PEAK", "!%.2f", hundredths(sums[peak]));
	if (!s->has_words) return;
	char words[24];
	snprintf(words, sizeof words, "PEAK %s", facts[2].value);
	pen_text(s->pen, words, (Vec){at.x + s->type * (where > 0.75 ? -1 : 1), at.y - s->type * 0.3}, inks->accent, s->type, where > 0.75 ? TO_RIGHT : TO_LEFT, false, true);
}

static void draw_sweep(Sheet *s, Fact *facts) {
	static const char *const WORDS[] = {"000", "090", "180", "270"};
	const Inks *inks = &s->inks;
	const Vec at = middle_in(&s->box);
	const double radius = reach_in(&s->box) - (s->has_words ? s->type * 1.5 : 0), angle = thrown(s) * TAU + s->time * TAU, wide = part_way(0.12, 2.6, s->accent_share);
	Vec sector[42] = {at};
	arc_of(&sector[1], at, radius, radius, angle - wide, angle, 40);
	pen_area(s->pen, inks->tint);
	pen_outline(s->pen, sector, 42);
	const int rings = count_of(2, 7, s->detail);
	for (int i = 1; i <= rings; i++) ring(s, at, radius * i / rings, i == rings ? inks->ink : inks->mid, s->thin);
	ticks_round(s, at, radius, 72, 18, radius * 0.07, 0);
	across(s, at.x - radius, at.x + radius, at.y, inks->faint, s->thin, 0);
	down(s, at.x, at.y - radius, at.y + radius, inks->faint, s->thin, 0);
	for (int i = 0; i < 4; i++) pen_dots(s->pen, i / 2 ? inks->accent : inks->ink, radius * (i % 2 ? 0.07 : 0.035), 5);
	const int echoes = count_of(5, 22, s->detail);
	int seen = 0;
	for (int i = 0; i < echoes; i++) {
		const double way = thrown(s) * TAU, far = sqrt(from_up(s, 0.03, 0.85)), since = left_of(angle - way, TAU) / TAU;
		const bool is_large = thrown(s) > 0.6, is_seen = since < wide / TAU;
		seen += is_seen;
		pen_dot(s->pen, out_from(at, way, far * radius), part_way(1, 0.25, between(since * 1.6, 0, 1)), is_seen ? inks->accent : inks->ink, radius * (is_large ? 0.07 : 0.035), 5);
	}
	pen_line(s->pen, (Vec[]){at, out_from(at, angle, radius)}, 2, inks->accent, s->thin * 2, 0, PEN_GLOWS);
	for (int i = 0; s->has_words && i < 4; i++) {
		const int x = i % 2 ? 2 - i : 0, y = i % 2 ? 0 : i - 1;
		pen_text(s->pen, WORDS[i], (Vec){at.x + x * (radius + s->type * 0.5), at.y + y * (radius + s->type * 0.95)}, inks->mid, s->type * 0.85,
			x == 0 ? TO_MIDDLE : x > 0 ? TO_LEFT : TO_RIGHT, false, false);
	}
	say(&facts[0], "ECHOES", "%d", echoes);
	say(&facts[1], "IN SECTOR", "!%02d", seen);
	say(&facts[2], "BEARING", "!%03d~", (int)floor(left_of(angle / TAU * 360 + 90, 360)));
}

/* Lines where samples cross a level: how many. */
static int contours_drawn(Sheet *s, const double *values, int columns, int rows, double step, Vec most, double level, Rgba color, double width) {
	Arena *own = arena_new();
	int count;
	Contour *lines = step_contours(own, values, columns, rows, step, most, level, &count);
	for (int i = 0; i < count; i++) {
		for (int k = 0; k < lines[i].n; k++) lines[i].spots[k].x += s->box.x, lines[i].spots[k].y += s->box.y;
		pen_line(s->pen, lines[i].spots, lines[i].n, color, width, 0, lines[i].closed ? PEN_CLOSED : 0);
	}
	arena_free(own);
	return count;
}

static void draw_merge(Sheet *s, Fact *facts) {
	const Room box = s->box;
	const Inks *inks = &s->inks;
	const double shorter = fmin(box.width, box.height), step = shorter / 64;
	struct {
		double x, y, size;
	} drops[12];
	const int amount = 4 + (int)(thrown(s) * 4 * fmin(box.width / box.height, 2));
	for (int i = 0; i < amount; i++) {
		const double x = from_up(s, 0.14, 0.72), y = from_up(s, 0.16, 0.68), size = from_up(s, 0.09, 0.12), far = from_up(s, 0.05, 0.1), from = thrown(s) * TAU;
		const double angle = from + (thrown(s) < 0.5 ? 1 : -1) * s->time * TAU;
		drops[i].x = box.width * x + cos(angle) * far * shorter, drops[i].y = box.height * y + sin(angle) * far * shorter, drops[i].size = size * shorter;
	}
	const int columns = (int)ceil(box.width / step), rows = (int)ceil(box.height / step), levels = count_of(3, 14, s->detail);
	Arena *own = arena_new();
	double *values = arena_alloc(own, (size_t)(columns + 1) * (size_t)(rows + 1) * sizeof *values);
	for (int row = 0; row <= rows; row++)
		for (int column = 0; column <= columns; column++)
			for (int i = 0; i < amount; i++) {
				const double dx = column * step - drops[i].x, dy = row * step - drops[i].y;
				values[row * (columns + 1) + column] += drops[i].size * drops[i].size / (dx * dx + dy * dy + 1);
			}
	int bodies = 0;
	for (int i = 0; i < levels; i++) {
		const bool is_accent = i && (double)i / levels > 1 - s->accent_share;
		const int found = contours_drawn(s, values, columns, rows, step, (Vec){0, 0}, part_way(0.62, 5, pow((double)i / (levels - 1), 1.7)),
			i ? is_accent ? inks->accent : inks->mid : inks->ink, s->thin * (i ? 1 : 2.2));
		if (!i) bodies = found;
		pen_line(s->pen, NULL, 0, is_accent ? inks->accent : inks->mid, s->thin, 0, 0);
	}
	arena_free(own);
	for (int i = 0; i < amount; i++) pen_dot(s->pen, (Vec){box.x + drops[i].x, box.y + drops[i].y}, 1, inks->accent, s->thin * 5, 1);
	say(&facts[0], "SOURCES", "%d", amount);
	say(&facts[1], "LEVELS", "%d", levels);
	say(&facts[2], "BODIES", "!%02d", bodies);
}

static void draw_lattice(Sheet *s, Fact *facts) {
	const Room box = s->box;
	const double step = fmin(box.width, box.height) / count_of(9, 34, s->detail);
	const int columns = (int)floor(box.width / step), rows = (int)floor(box.height / step);
	const double left = box.x + (box.width - columns * step) / 2, top = box.y + (box.height - rows * step) / 2;
	double lamps[3][3], least = 1, most = 0;
	for (int i = 0; i < 3; i++) lamps[i][0] = thrown(s) * 1.2 - 0.6, lamps[i][1] = thrown(s) - 0.5, lamps[i][2] = from_up(s, 2, 5);
	for (int i = 0; i < rows * columns; i++) {
		const int column = i % columns, row = i / columns;
		const double u = (column + 0.5 - columns / 2.0) / rows, v = (row + 0.5) / rows - 0.5;
		double wave = 0;
		for (int k = 0; k < 3; k++) wave += cos(hypot(u - lamps[k][0], v - lamps[k][1]) * lamps[k][2] * TAU - (k == 1 ? -1 : 1) * s->time * TAU);
		const double share = pow(between(0.5 + wave / 3 * 0.62, 0.04, 1), 1.5);
		least = fmin(least, share), most = fmax(most, share);
		pen_dot(s->pen, (Vec){left + (column + 0.5) * step, top + (row + 0.5) * step}, fmax(share, 0.12), share > 1 - s->accent_share * 0.8 ? s->inks.accent : s->inks.ink, step * 0.86, 9);
	}
	say(&facts[0], "DOTS", "%d^%d", columns, rows);
	say(&facts[1], "LEAST", "!%.2f", hundredths(least));
	say(&facts[2], "MOST", "!%.2f", hundredths(most));
}

static void draw_punch(Sheet *s, Fact *facts) {
	const Room box = s->box;
	const Inks *inks = &s->inks;
	const int rows = count_of(5, 14, s->detail);
	const double tall = box.height / rows, wide = tall * 0.46;
	const int columns = (int)floor(box.width / wide);
	Arena *own = arena_new();
	bool *holes = arena_alloc(own, (size_t)rows * (size_t)columns + 1);
	double by[14];
	for (int row = 0; row < rows; row++) {
		const double often = from_up(s, 0.28, 0.4), laps = 1 + floor(thrown(s) * 3);
		for (int i = 0; i < columns; i++) holes[row * columns + i] = thrown(s) < often;
		by[row] = floor(s->time * columns * (row % 2 ? -laps : laps) + 1e-6);
	}
	const int read_from = (int)floor(columns * from_up(s, 0.2, 0.4));
	const int read_wide = (int)fmax(js_round(columns * s->accent_share * 0.6), s->accent_share > 0);
	const double edge = box.x + (box.width - columns * wide) / 2;
	int punched = 0, sum = 0;
	for (int i = 0; i < rows * columns; i++) {
		const int row = i / columns, column = i % columns;
		const double x = box.x + (column + 0.5) * wide + (box.width - columns * wide) / 2, y = box.y + (row + 0.5) * tall;
		const bool is_hole = holes[row * columns + (int)left_of(column + by[row], columns)], is_read = column >= read_from && column < read_from + read_wide;
		punched += is_hole;
		if (is_read) sum = (sum * 2 + is_hole) % 65521;
		const double high = tall * (is_hole ? 0.34 : 0.05);
		down(s, x, y - high, y + high, is_read ? inks->accent : is_hole ? inks->ink : inks->mid, is_hole ? wide * 0.55 : s->thin * 1.2, 0);
	}
	arena_free(own);
	for (int i = 0; read_wide && i < 2; i++) down(s, edge + (read_from + i * read_wide) * wide, box.y, box.y + box.height, inks->accent, s->thin, 0);
	say(&facts[0], "PLACES", "%d", rows * columns);
	say(&facts[1], "PUNCHED", "%d", punched);
	say(&facts[2], "SUM", "!%05d", sum);
}

typedef struct {
	const Sheet *s;
	Sway land, fine;
	double fault, lean, drop;
	int layers;
} Strata;
static double strata_height(const Strata *of, double x, int layer, bool is_past) {
	const Room *box = &of->s->box;
	const double depth = (double)layer / of->layers;
	return box->y + box->height * (0.2 + depth * 0.8 + (sway_at(&of->land, x * 0.9 + depth * 0.25, of->s->time) * 0.11 +
		sway_at(&of->fine, x * 1.8 + depth, of->s->time) * 0.02) * (1 - depth * 0.7) + (is_past ? of->drop * (1 - depth * 0.3) : 0));
}
enum { STRATA_SPOTS = 81 };
static void strata_side(Vec *out, const Strata *of, int layer, bool is_past) {
	const Room *box = &of->s->box;
	/* The fault leans, so a layer is cut where it comes to the line itself, on either side. */
	double low = of->fault - of->lean, high = of->fault + of->lean;
	for (int i = 0; i < 16; i++) {
		const double x = (low + high) / 2, deep = (strata_height(of, x, layer, is_past) - box->y) / box->height;
		*(x > of->fault + ((deep - 0.1) / 0.9 - 0.5) * of->lean ? &high : &low) = x;
	}
	for (int i = 0; i < STRATA_SPOTS; i++) {
		const double x = part_way(is_past ? low : 0, is_past ? 1 : low, i / 80.0);
		out[i] = (Vec){box->x + box->width * x, strata_height(of, x, layer, is_past)};
	}
}

static void draw_strata(Sheet *s, Fact *facts) {
	const Room box = s->box;
	Strata of = {.s = s, .layers = count_of(6, 26, s->detail)};
	of.land = sway_make(s, 4, 1), of.fine = sway_make(s, 5, 2);
	of.fault = from_up(s, 0.3, 0.4), of.lean = from_up(s, 0.12, 0.16), of.drop = from_up(s, 0.08, 0.1) * (1 + 0.5 * sin(s->time * TAU));
	const int seam = (int)floor(of.layers * from_up(s, 0.35, 0.35));
	Vec spots[STRATA_SPOTS * 2], under[STRATA_SPOTS];
	if (s->accent_share > 0) {
		const int thick = (int)fmax(js_round(of.layers * s->accent_share * 0.45), 1);
		pen_area(s->pen, s->inks.accent);
		for (int is_past = 0; is_past < 2; is_past++) {
			strata_side(spots, &of, seam, is_past);
			strata_side(under, &of, seam + thick < of.layers ? seam + thick : of.layers, is_past);
			for (int i = 0; i < STRATA_SPOTS; i++) spots[STRATA_SPOTS + i] = under[STRATA_SPOTS - 1 - i];
			pen_outline(s->pen, spots, STRATA_SPOTS * 2);
		}
	}
	for (int i = 0; i < (of.layers + 1) * 2; i++) {
		strata_side(spots, &of, i / 2, i % 2);
		pen_line(s->pen, spots, STRATA_SPOTS, i / 2 % 4 ? s->inks.mid : s->inks.ink, s->thin * (i / 2 ? 1 : 2.4), 0, 0);
	}
	side(s, (Vec){box.x + box.width * (of.fault - 0.5 * of.lean), box.y + box.height * 0.1}, (Vec){box.x + box.width * (of.fault + 0.5 * of.lean), box.y + box.height}, s->inks.ink, s->thin, 5);
	say(&facts[0], "LAYERS", "%d", of.layers);
	say(&facts[1], "SEAM", "%02d%%", whole((double)seam / of.layers * 100));
	say(&facts[2], "THROW", "!%.1f", tenths(of.drop * 100));
}

static void draw_aperture(Sheet *s, Fact *facts) {
	const Vec at = middle_in(&s->box);
	const double radius = reach_in(&s->box), inner = radius * 0.84, open = from_up(s, 0.3, 0.2) + 0.2 * sin(s->time * TAU), turn = thrown(s) * TAU + 0.3 * sin(s->time * TAU);
	const int blades = count_of(5, 24, s->detail);
	ticks_round(s, at, radius, 120, 10, radius * 0.06, 0);
	ring(s, at, inner, s->inks.ink, s->thin * 1.6);
	Vec hole[25];
	for (int i = 0; i <= blades; i++) hole[i] = out_from(at, (double)i / blades * TAU + turn, inner * open);
	pen_area(s->pen, s->inks.accent);
	pen_outline(s->pen, hole, blades);
	for (int i = 0; i < blades; i++) {
		/* On from the opening's side to where it meets the ring. */
		const Vec a = hole[i], b = hole[i + 1];
		const double length = hypot(b.x - a.x, b.y - a.y), ux = (b.x - a.x) / length, uy = (b.y - a.y) / length, ox = a.x - at.x, oy = a.y - at.y;
		const double along = -(ox * ux + oy * uy), off = ox * ox + oy * oy - along * along, far = along + sqrt(fmax(inner * inner - off, 0));
		side(s, a, (Vec){a.x + ux * far, a.y + uy * far}, s->inks.ink, s->thin * 1.2, 0);
	}
	say(&facts[0], "BLADES", "%d", blades);
	say(&facts[1], "OPEN", "!%02d%%", whole(open * open * 100));
	say(&facts[2], "F/", "!%.1f", tenths(1.2 / open));
}

static void draw_orbits(Sheet *s, Fact *facts) {
	const Inks *inks = &s->inks;
	const Vec at = middle_in(&s->box);
	const double radius = reach_in(&s->box);
	const int amount = count_of(3, 11, s->detail);
	const double tilt = from_up(s, -30, 60) * M_PI / 180, squash = from_up(s, 0.4, 0.5);
	int chosen = (int)floor(amount * from_up(s, 0.4, 0.55));
	if (chosen > amount - 1) chosen = amount - 1;
	double reading = 0;
	for (int i = 0; i < amount; i++) {
		const double far = radius * part_way(0.17, 0.98, pow((i + 1.0) / amount, 1.15)), from = thrown(s) * TAU, size = from_up(s, 0.02, 0.035);
		const double angle = from + s->time * TAU * fmax(js_round(amount - i - thrown(s)), 1), wide = part_way(0.2, 3, s->accent_share);
		const bool is_chosen = i == chosen;
		/* The way it's swept, all of it, and where it is. */
		Vec swept[62] = {at}, round[110], spot = at;
		for (int k = 0; k <= 171; k++) {
			const double way = k < 61 ? part_way(angle - wide, angle, k / 60.0) : k < 171 ? TAU * (k - 61) / 110.0 : angle, x = cos(way) * far, y = sin(way) * far * squash;
			*(k < 61 ? &swept[k + 1] : k < 171 ? &round[k - 61] : &spot) = (Vec){at.x + x * cos(tilt) - y * sin(tilt), at.y + x * sin(tilt) + y * cos(tilt)};
		}
		if (is_chosen) {
			pen_area(s->pen, inks->tint);
			pen_outline(s->pen, swept, 62);
			reading = left_of(angle / TAU * 360, 360);
		}
		pen_line(s->pen, round, 110, is_chosen ? inks->accent : inks->mid, s->thin * (is_chosen ? 1.8 : 1), 0, PEN_CLOSED);
		disc(s, spot, radius * size, is_chosen ? inks->accent : inks->ink);
	}
	disc(s, at, radius * 0.055, inks->ink);
	say(&facts[0], "BODIES", "%d", amount);
	say(&facts[1], "TILT", "%02d~", whole(in_degrees(acos(squash))));
	say(&facts[2], "PHASE", "!%03d~", (int)floor(reading));
}

static double band_at(const Sway *slow, const Sway *wave, double x, double time) {
	return between((0.32 + 0.34 * sway_at(slow, x, time) + 0.26 * sway_at(wave, x * 4, time)) * (1.15 - x * 0.6), 0.02, 1);
}

static void draw_spectrum(Sheet *s, Fact *facts) {
	enum { MOST_BARS = 144 };
	const Room box = s->box;
	const Inks *inks = &s->inks;
	const int bars = (int)fmax(js_round(count_of(16, 90, s->detail) * fmin(box.width / box.height, 1.6)), 8);
	/* The scale stands beside the bars, not under them. */
	const double left = box.x + (s->has_words ? s->type * 2.6 : 0), wide = (box.x + box.width - left) / bars, base = box.y + box.height;
	const Sway wave = sway_make(s, 6, 4), slow = sway_make(s, 3, 1);
	double values[MOST_BARS];
	int best = 0;
	for (int i = 0; i < bars; i++) {
		values[i] = band_at(&slow, &wave, (double)i / bars, s->time);
		if (values[i] > values[best]) best = i;
	}
	const double near = fmax(js_round(bars * s->accent_share * 0.3), 1);
	for (int i = 0; i < bars; i++) {
		const double x = left + (i + 0.5) * wide;
		const bool is_best = s->accent_share > 0 && abs(i - best) < near;
		down(s, x, base, base - values[i] * box.height * 0.92, is_best ? inks->accent : inks->ink, wide * 0.52, 0);
		/* The highest it's been this last while hangs over it. */
		double held = 0;
		for (int k = 0; k < 6; k++) held = fmax(held, band_at(&slow, &wave, (double)i / bars, s->time - k * 0.02));
		across(s, x - wide * 0.26, x + wide * 0.26, base - held * box.height * 0.92 - s->thin * 3, is_best ? inks->accent : inks->mid, s->thin, 0);
	}
	for (int i = 0; i <= 4; i++) {
		const double y = base - box.height * 0.92 * (i / 4.0);
		char words[8];
		across(s, left, box.x + box.width, y, i ? inks->faint : inks->ink, s->thin, i ? 3 : 0);
		snprintf(words, sizeof words, "%d", i * 25);
		if (s->has_words && i) pen_text(s->pen, words, (Vec){left - s->type * 0.8, y}, inks->mid, s->type * 0.8, TO_RIGHT, false, false);
	}
	say(&facts[0], "BANDS", "%d", bars);
	say(&facts[1], "HIGHEST", "!%03d", best + 1);
	say(&facts[2], "LEVEL", "!%.2f", hundredths(values[best]));
}

/* A globe's lines: north to south, round it, or a way from one place to another. */
typedef struct {
	enum { GLOBE_EAST, GLOBE_NORTH, GLOBE_WAY } what;
	Vec at;
	double radius, spin, over, value, apart;
	Place from, to;
} Globe;
static Place on_globe(double north, double east) { return (Place){cos(north) * sin(east), -sin(north), cos(north) * cos(east)}; }
static Vec globe_place(const Globe *g, double share, double *z) {
	Place p = on_globe(g->what == GLOBE_EAST ? share * TAU : g->value, g->what == GLOBE_EAST ? g->value : share * TAU);
	if (g->what == GLOBE_WAY) {
		const double lift = (1 + sin(share * M_PI) * 0.16) / sin(g->apart), k = sin((1 - share) * g->apart) * lift, l = sin(share * g->apart) * lift;
		p = (Place){g->from.x * k + g->to.x * l, g->from.y * k + g->to.y * l, g->from.z * k + g->to.z * l};
	}
	p = turned(p, g->spin, g->over);
	*z = p.z;
	return (Vec){g->at.x + p.x * g->radius, g->at.y + p.y * g->radius};
}
/* The part of a line on the near side is drawn full, the far side faint. */
static void globe_line(Sheet *s, const Globe *g, Rgba color, double width, Rgba far) {
	Vec run[73];
	int count = 0;
	bool is_near = true;
	for (int i = 0; i <= 72; i++) {
		double z;
		const Vec spot = globe_place(g, i / 72.0, &z);
		if (!i) is_near = z >= 0;
		run[count++] = spot;
		const bool turns = (z >= 0) != is_near;
		if (!turns && i < 72) continue;
		if (count > 1) pen_line(s->pen, run, count, is_near ? color : far, is_near ? width : s->thin, 0, 0);
		if (turns) is_near = z >= 0, run[0] = spot, count = 1;
	}
	pen_line(s->pen, NULL, 0, color, width, 0, 0);
	pen_line(s->pen, NULL, 0, far, s->thin, 0, 0);
}

static void draw_globe(Sheet *s, Fact *facts) {
	const Inks *inks = &s->inks;
	Globe g = {.at = middle_in(&s->box), .radius = reach_in(&s->box)};
	g.over = from_up(s, -34, 68) * M_PI / 180, g.spin = thrown(s) * TAU + s->time * TAU;
	const int lines = count_of(6, 18, s->detail);
	for (int i = 0; i < lines; i++) {
		g.value = (double)i / lines * M_PI;
		globe_line(s, &g, inks->mid, s->thin, inks->faint);
	}
	g.what = GLOBE_NORTH;
	for (int i = 1; i < lines / 2.0 + 1; i++) {
		g.value = ((double)i / (lines / 2 + 1) - 0.5) * M_PI;
		globe_line(s, &g, inks->mid, s->thin, inks->faint);
	}
	/* A way from one place to another, the shortest there is. */
	for (int i = 0; i < 2; i++) {
		const double north = (thrown(s) - 0.5) * 1.6;
		*(i ? &g.to : &g.from) = on_globe(north, thrown(s) * 1.4 + i * 1.5);
	}
	g.what = GLOBE_WAY, g.apart = acos(between(g.from.x * g.to.x + g.from.y * g.to.y + g.from.z * g.to.z, -1, 1));
	globe_line(s, &g, inks->accent, s->thin * 2.2, inks->tint);
	for (int i = 0; i < 2; i++) {
		double z;
		const Vec spot = globe_place(&g, i, &z);
		pen_dot(s->pen, spot, 1, z >= 0 ? inks->accent : inks->tint, g.radius * 0.06, 1);
		pen_dots(s->pen, z >= 0 ? inks->tint : inks->accent, g.radius * 0.06, 1);
	}
	ring(s, g.at, g.radius, inks->ink, s->thin * 1.8);
	say(&facts[0], "LINES", "%d", lines);
	say(&facts[1], "WAY", "%03d~", whole(in_degrees(g.apart)));
	say(&facts[2], "TURNED", "!%03d~", (int)floor(left_of(g.spin / TAU * 360, 360)));
}

static void draw_figure(Sheet *s, Fact *facts) {
	static const uint8_t PAIRS[][2] = {{1, 2}, {2, 3}, {3, 4}, {3, 5}, {4, 5}, {5, 6}};
	enum { PIECES = 240 };
	const Inks *inks = &s->inks;
	const Vec at = middle_in(&s->box);
	const double r = reach_in(&s->box) * 0.94;
	const uint8_t *pair = PAIRS[(int)(thrown(s) * 6)];
	const int lines = count_of(1, 12, s->detail);
	const double now = thrown(s) * TAU + s->time * TAU;
	pen_line(s->pen, (Vec[]){{at.x - r, at.y - r}, {at.x + r, at.y - r}, {at.x + r, at.y + r}, {at.x - r, at.y + r}}, 4, inks->faint, s->thin, 0, PEN_CLOSED);
	for (int i = lines - 1; i >= 0; i--) {
		Vec spots[PIECES];
		for (int k = 0; k < PIECES; k++) spots[k] = (Vec){at.x + sin(pair[0] * TAU * k / PIECES + now - i * 0.055) * r, at.y + sin(pair[1] * TAU * k / PIECES) * r};
		pen_line(s->pen, spots, PIECES, i == 0 ? inks->accent : i < lines / 2.0 ? inks->mid : inks->faint, s->thin * (i ? 1 : 2), 0, PEN_CLOSED | (i ? 0 : PEN_GLOWS));
	}
	const Vec spot = {at.x + sin(pair[0] * s->time * TAU + now) * r, at.y + sin(pair[1] * s->time * TAU) * r};
	for (int i = 0; i < 2; i++) {
		const Vec end = i ? (Vec){at.x - r, spot.y} : (Vec){spot.x, at.y + r};
		side(s, spot, end, inks->ink, s->thin, 3);
		pen_dot(s->pen, end, 1, inks->ink, s->thin * 5, 1);
	}
	pen_dot(s->pen, spot, 1, inks->ink, s->thin * 9, 1);
	say(&facts[0], "RATIO", "%d:%d", pair[0], pair[1]);
	say(&facts[1], "TRACES", "%d", lines);
	say(&facts[2], "PHASE", "!%03d~", (int)floor(left_of(now / TAU * 360, 360)));
}

typedef struct {
	int count;
	double at[4], sizes[4];
} Quakes;
/* The paper runs on under the pen, so each tremor goes along its row and down to the next. */
static double tremor_at(const Quakes *quakes, double now, int rows) {
	double sum = 0.035;
	for (int i = 0; i < quakes->count; i++) {
		const double since = left_of(left_of(now, rows) - quakes->at[i], rows);
		if (since < 1.4) sum += quakes->sizes[i] * (1 - exp(-since * 60)) * exp(-since * 4.5);
	}
	return sum;
}

static void draw_drum(Sheet *s, Fact *facts) {
	enum { PIECES = 260 };
	const Room box = s->box;
	const int rows = count_of(6, 22, s->detail);
	const double tall = box.height / rows;
	Quakes quakes = {.count = 2 + (int)(thrown(s) * 3)};
	for (int i = 0; i < quakes.count; i++) quakes.at[i] = thrown(s) * rows, quakes.sizes[i] = from_up(s, 0.4, 1);
	double strongest = 0;
	for (int row = 0; row < rows; row++) {
		const Sway fine = sway_make(s, 6, 6);
		const double often = from_up(s, 38, 22), from = thrown(s) * TAU, start = row - s->time * rows;
		const bool is_loud = tremor_at(&quakes, start + 0.5, rows) > 0.4 || tremor_at(&quakes, start + 0.2, rows) > 0.4;
		Vec spots[PIECES + 1];
		for (int i = 0; i <= PIECES; i++) {
			const double x = (double)i / PIECES, size = tremor_at(&quakes, start + x, rows);
			strongest = fmax(strongest, size);
			spots[i] = (Vec){box.x + box.width * x, box.y + (row + 0.5) * tall + sin(x * often * TAU + from + sway_at(&fine, x, s->time) * 2) * size * tall * 1.5};
		}
		pen_line(s->pen, spots, PIECES + 1, s->accent_share > 0 && is_loud ? s->inks.accent : s->inks.ink, s->thin, 0, 0);
		pen_line(s->pen, NULL, 0, s->inks.accent, s->thin, 0, 0);
	}
	say(&facts[0], "HOURS", "%d", rows);
	say(&facts[1], "EVENTS", "%02d", quakes.count);
	say(&facts[2], "STRONGEST", "!%.1f", tenths(strongest * 4));
}

static void draw_phases(Sheet *s, Fact *facts) {
	const Room box = s->box;
	const int amount = count_of(8, 40, s->detail), columns = (int)between(js_round(sqrt(amount * (box.width / box.height))), 1, amount);
	const int rows = (amount + columns - 1) / columns, all = columns * rows;
	const double step = fmin(box.width / columns, box.height / rows), radius = step * 0.36;
	const int now = (int)floor(left_of(s->time, 1) * all + 1e-6) % all;
	const Vec middle = middle_in(&box);
	/* First the moons, then tonight's, and then what's round each. */
	pen_area(s->pen, s->inks.ink);
	for (int i = 0; i <= all; i++) {
		const int one = i == all ? now : i;
		if (i == all) pen_area(s->pen, s->inks.accent);
		else if (i == now) continue;
		/* The lit side: half the rim, and the edge between light and dark back. */
		const Vec at = {middle.x + (one % columns - (columns - 1) / 2.0) * step, middle.y + (one / columns - (rows - 1) / 2.0) * step};
		const double phase = (one + 0.5) / all;
		const int way = phase < 0.5 ? 1 : -1;
		Vec p[49], back[25];
		arc_of(p, at, radius, radius, -M_PI / 2, way > 0 ? M_PI / 2 : -M_PI * 1.5, 24);
		arc_of(back, at, radius * cos(phase * TAU) * way, radius, M_PI / 2, -M_PI / 2, 24);
		for (int k = 1; k < 24; k++) p[24 + k] = back[k];
		pen_outline(s->pen, p, 48);
	}
	for (int i = 0; i <= all; i++) {
		const int one = i == all ? now : i;
		const Vec at = {middle.x + (one % columns - (columns - 1) / 2.0) * step, middle.y + (one / columns - (rows - 1) / 2.0) * step};
		ring(s, at, radius * (i == all ? 1.24 : 1), i == all ? s->inks.accent : s->inks.mid, s->thin * (i == all ? 1.5 : 1));
	}
	say(&facts[0], "NIGHTS", "%d", all);
	say(&facts[1], "NIGHT", "!%02d", now + 1);
	say(&facts[2], "LIT", "!%03d%%", whole((0.5 - 0.5 * cos((now + 0.5) / all * TAU)) * 100));
}

static void draw_sky(Sheet *s, Fact *facts) {
	const Inks *inks = &s->inks;
	const Vec at = middle_in(&s->box);
	const double radius = reach_in(&s->box), turn = s->time * TAU;
	ring(s, at, radius * 0.31, inks->faint, s->thin);
	ring(s, at, radius * 0.62, inks->faint, s->thin);
	for (int i = 0; i < 12; i++) side(s, out_from(at, i / 12.0 * TAU + turn, 0.08 * radius), out_from(at, i / 12.0 * TAU + turn, 0.93 * radius), inks->faint, s->thin, 0);
	ring(s, at, radius * 0.93, inks->ink, s->thin * 1.4);
	ticks_round(s, at, radius, 144, 12, radius * 0.05, turn);
	const int stars = count_of(40, 260, s->detail), signs = count_of(1, 5, s->accent_share * 1.4);
	for (int i = 0; i < stars; i++) {
		const double angle = thrown(s) * TAU, far = sqrt(thrown(s)) * 0.9;
		pen_dot(s->pen, out_from(at, angle + turn, far * radius), 0.12 + pow(thrown(s), 6), inks->ink, radius * 0.045, 6);
	}
	int joined = 0;
	for (int i = 0; i < signs; i++) {
		double angle = (double)i / signs * TAU + thrown(s), far = from_up(s, 0.35, 0.35);
		const int steps = 5 + (int)(thrown(s) * 3);
		Vec spots[8];
		for (int k = 0; k < steps; k++) {
			spots[k] = out_from(at, angle + turn, far * radius);
			angle += from_up(s, 0.12, 0.24);
			far = between(far + (thrown(s) - 0.5) * 0.34, 0.15, 0.85);
		}
		joined += steps;
		pen_line(s->pen, spots, steps, inks->accent, s->thin * 1.3, 0, 0);
		for (int k = 0; k < steps; k++) pen_dot(s->pen, spots[k], 1, inks->accent, radius * 0.034, 1);
	}
	say(&facts[0], "STARS", "%d", stars + joined);
	say(&facts[1], "SIGNS", "%02d", signs);
	say(&facts[2], "HOUR", "!%02d", (int)floor(s->time * 24) % 24);
}

static void draw_seedhead(Sheet *s, Fact *facts) {
	const Vec at = middle_in(&s->box);
	const double radius = reach_in(&s->box);
	const int seeds = count_of(120, 720, s->detail), every = (const uint8_t[]){8, 13, 21, 34}[(int)(thrown(s) * 4)];
	const double lit = fmax(js_round(every * s->accent_share), s->accent_share > 0), most = radius / sqrt(seeds) * 1.75;
	for (int i = 0; i < seeds; i++) {
		const double far = sqrt((i + 0.5) / seeds), breath = 0.72 + 0.28 * sin(far * 9 - s->time * TAU * 2);
		pen_dot(s->pen, out_from(at, i * 2.399963229728653 + s->time * TAU, far * (radius - most / 2)), breath * part_way(0.42, 1, far), i % every < lit ? s->inks.accent : s->inks.ink, most, 8);
	}
	say(&facts[0], "SEEDS", "%d", seeds);
	say(&facts[1], "SPIRALS", "%d", every);
	say(&facts[2], "STEP", "137.5~");
}

static void draw_lens(Sheet *s, Fact *facts) {
	const Room box = s->box;
	const Inks *inks = &s->inks;
	const double cy = box.y + box.height / 2, x = box.x + box.width * (0.3 + 0.05 * sin(s->time * TAU)), high = fmin(box.height * 0.42, box.width * 0.34);
	const double focal = fmin(box.width * 0.36, high * 1.9) * (1 + 0.22 * sin(s->time * TAU + thrown(s) * 3)), thick = high * high / (focal * 1.7) / 2;
	const double bow = (high * high + thick * thick) / (2 * thick), reach = asin(between(high / bow, 0, 1)), right = box.x + box.width;
	Vec glass[50];
	for (int i = 0; i < 50; i++) {
		const double way = i < 25 ? 1 : -1, angle = part_way(-reach, reach, i % 25 / 24.0);
		glass[i] = (Vec){x + way * (thick - bow + cos(angle) * bow), cy + way * sin(angle) * bow};
	}
	pen_area(s->pen, inks->tint);
	pen_outline(s->pen, glass, 50);
	pen_line(s->pen, glass, 50, inks->ink, s->thin * 1.6, 0, PEN_CLOSED);
	across(s, box.x, right, cy, inks->mid, s->thin, 5);
	const int rays = count_of(5, 31, s->detail);
	for (int i = 0; i < rays; i++) {
		/* Rays by the rim meet a little sooner, as they do in a real one. */
		const double y = ((double)i / (rays - 1) - 0.5) * 2 * high * 0.9, meets = focal * (1 - 0.16 * (y / high) * (y / high));
		const bool is_lit = fabs(y / high) <= s->accent_share * 0.95;
		pen_line(s->pen, (Vec[]){{box.x, cy + y}, {x, cy + y}, {right, cy + y * (1 - (right - x) / meets)}}, 3, is_lit ? inks->accent : inks->ink, s->thin * (is_lit ? 1.4 : 1), 0, 0);
	}
	for (int way = -1; way < 2; way += 2) pen_dot(s->pen, (Vec){x + way * focal, cy}, 1, inks->ink, s->thin * 7, 1);
	say(&facts[0], "RAYS", "%d", rays);
	say(&facts[1], "FOCAL", "!%.2f", hundredths(focal / high));
	say(&facts[2], "POWER", "!%.2f", hundredths(high / focal));
}

static void draw_pendulum(Sheet *s, Fact *facts) {
	const Inks *inks = &s->inks;
	const double radius = reach_in(&s->box), length = radius * 1.7, wide = from_up(s, 24, 9) * M_PI / 180, now = sin(s->time * TAU * 2) * wide;
	const Vec middle = middle_in(&s->box), from = {middle.x, middle.y - radius * 0.92};
	const int shots = count_of(9, 41, s->detail);
	/* Half a swing, flashed at even times: close together where it turns. */
	for (int i = 0; i < shots; i++) {
		const Vec bob = out_from(from, M_PI / 2 - sin(((double)i / (shots - 1) - 0.5) * M_PI) * wide, length);
		side(s, from, bob, inks->faint, s->thin, 0);
		ring(s, bob, radius * 0.07, inks->mid, s->thin);
	}
	Vec swing[41];
	arc_of(swing, from, length, length, M_PI / 2 + wide * 1.12, M_PI / 2 - wide * 1.12, 40);
	pen_line(s->pen, swing, 41, inks->ink, s->thin, 3, 0);
	across(s, from.x - radius * 0.3, from.x + radius * 0.3, from.y, inks->ink, s->thin * 2.4, 0);
	const Vec bob = out_from(from, M_PI / 2 - now, length);
	side(s, from, bob, inks->accent, s->thin * 1.8, 0);
	disc(s, bob, radius * 0.09, inks->accent);
	say(&facts[0], "FLASHES", "%d", shots);
	say(&facts[1], "SWING", "%02d~", whole(wide * 360 / M_PI));
	say(&facts[2], "ANGLE", "!%.1f~", tenths(in_degrees(now)));
}

static void draw_dial(Sheet *s, Fact *facts) {
	enum { MOST_DAYS = 300 };
	const Inks *inks = &s->inks;
	const Vec at = middle_in(&s->box);
	const double radius = reach_in(&s->box), inner = radius * 0.4, outer = radius * 0.97;
	const int days = count_of(60, MOST_DAYS, s->detail);
	const Sway season = sway_make(s, 2, 1), day = sway_make(s, 6, 3);
	/* Round and back to where it began: what's read is a circle in a field of chance. */
	double values[MOST_DAYS];
	int best = 0;
	for (int i = 0; i < days; i++) {
		const double angle = (double)i / days * TAU;
		values[i] = between(0.45 + 0.3 * sway_at(&season, cos(angle) * 0.4 + 0.5, s->time) + 0.32 * sway_at(&day, sin(angle) * 1.6 + cos(angle * 2) * 0.7, s->time), 0.05, 1);
		if (values[i] > values[best]) best = i;
	}
	for (int i = 0; i < days; i++) {
		const double angle = (double)i / days * TAU - M_PI / 2;
		const int off = abs(i - best), away = off < days - off ? off : days - off;
		side(s, out_from(at, angle, inner), out_from(at, angle, part_way(inner, outer, values[i])), away < days * s->accent_share / 2 ? inks->accent : inks->ink,
			fmin(inner * TAU / days, s->thin * 6) * 0.5, 0);
	}
	for (int i = 0; i < 12; i++) pen_dot(s->pen, out_from(at, i / 12.0 * TAU - M_PI / 2, inner * 0.86), 1, inks->mid, radius * 0.025, 1);
	ring(s, at, outer, inks->faint, s->thin);
	say(&facts[0], "DAYS", "%d", days);
	say(&facts[1], "BEST DAY", "!%03d", best + 1);
	say(&facts[2], "HIGH", "!%.2f", hundredths(values[best]));
}

static double hump(double x) { return exp(-x * x); }

static void draw_wake(Sheet *s, Fact *facts) {
	enum { PIECES = 130 };
	const Room box = s->box;
	const int lines = count_of(11, 47, s->detail);
	const double cx = box.x + box.width * 0.3, cy = box.y + box.height / 2, radius = fmin(box.height * 0.17, box.width * 0.14), spin = from_up(s, 0.5, 0.9), swing = sin(s->time * TAU);
	for (int i = 0; i < lines; i++) {
		const double y0 = ((i + 0.5) / lines - 0.5) * box.height, near = hump(y0 / (radius * 1.7));
		const bool is_near = fabs(y0) / box.height < s->accent_share * 0.4;
		Vec spots[PIECES + 1];
		for (int k = 0; k <= PIECES; k++) {
			const double x = box.x + box.width * k / PIECES, dx = x - cx, behind = fmax(dx - radius * 0.7, 0) / radius;
			/* Round it: a line keeps as much flow between it and the middle, so it swells out. */
			const double far = part_way(fabs(y0), sqrt(y0 * y0 + radius * radius * 1.02), hump(dx / (radius * 1.35)));
			const double wag = sin(behind * 1.25 - s->time * TAU * 2) * radius * 0.75 * spin * near * (1 - exp(-behind * 0.35));
			spots[k] = (Vec){x, cy + (y0 >= 0 ? far : -far) + wag + swing * radius * 0.05 * near};
		}
		pen_line(s->pen, spots, PIECES + 1, is_near ? s->inks.accent : s->inks.ink, s->thin * (is_near ? 1.4 : 1), 0, 0);
	}
	disc(s, (Vec){cx, cy}, radius * 0.92, s->inks.ink);
	say(&facts[0], "LINES", "%d", lines);
	say(&facts[1], "BODY", "%.2f", hundredths(radius * 2 / box.height));
	say(&facts[2], "SHED", "%.2f", hundredths(spin * 0.2));
}

static Vec coil_place(const Room *box, double share, double off) {
	return box->width >= box->height ? (Vec){box->x + box->width * share, box->y + box->height / 2 + off} : (Vec){box->x + box->width / 2 + off, box->y + box->height * share};
}

static void draw_coil(Sheet *s, Fact *facts) {
	enum { PIECES = 160 };
	const Room box = s->box;
	const Inks *inks = &s->inks;
	const double wide = fmin(box.width, box.height), turns = from_up(s, 1.2, 1.3) * between(fmax(box.width, box.height) / wide, 1, 2.2), reach = wide * 0.32;
	const int rungs = (int)js_round(count_of(9, 30, s->detail) * turns * 0.6);
	int lit = 0;
	for (int i = 0; i < rungs; i++) {
		const double share = (i + 0.5) / rungs;
		const bool is_lit = thrown(s) < s->accent_share;
		double angles[2];
		Vec ends[2];
		for (int k = 0; k < 2; k++) angles[k] = share * turns * TAU + k * 2.4 + s->time * TAU, ends[k] = coil_place(&box, share, sin(angles[k]) * reach);
		lit += is_lit;
		side(s, ends[0], ends[1], is_lit ? inks->accent : inks->mid, s->thin * 1.4, 0);
		for (int k = 0; k < 2; k++) pen_dot(s->pen, ends[k], part_way(0.5, 1, 0.5 + 0.5 * cos(angles[k])), is_lit ? inks->accent : inks->ink, wide * 0.05, 5);
	}
	for (int k = 0; k < 2; k++) {
		Vec spots[PIECES + 1];
		for (int i = 0; i <= PIECES; i++) spots[i] = coil_place(&box, (double)i / PIECES, sin((double)i / PIECES * turns * TAU + k * 2.4 + s->time * TAU) * reach);
		pen_line(s->pen, spots, PIECES + 1, inks->ink, s->thin * 1.8, 0, 0);
	}
	say(&facts[0], "PAIRS", "%d", rungs);
	say(&facts[1], "MARKED", "%02d", lit);
	say(&facts[2], "TURNS", "%.1f", tenths(turns));
}

static void draw_cube(Sheet *s, Fact *facts) {
	enum { MOST_SIDE = 6 };
	const Vec middle = middle_in(&s->box);
	const double radius = reach_in(&s->box);
	const int n = count_of(2, MOST_SIDE, s->detail), all = n * n * n, steps[] = {1, n, n * n};
	const double turn = thrown(s) * 0.8 + 0.3 + s->time * TAU, over = -0.5 - thrown(s) * 0.25;
	Vec at[MOST_SIDE * MOST_SIDE * MOST_SIDE];
	double deep[MOST_SIDE * MOST_SIDE * MOST_SIDE];
	for (int i = 0; i < all; i++) {
		const Place p = turned((Place){i % n / (n - 1.0) - 0.5, i / n % n / (n - 1.0) - 0.5, i / n / n / (n - 1.0) - 0.5}, turn, over);
		const double near = 1 / (1 - p.z * 0.22);
		at[i] = (Vec){middle.x + p.x * radius * 1.14 * near, middle.y + p.y * radius * 1.14 * near}, deep[i] = p.z;
	}
	for (int i = 0; i < all; i++)
		for (int way = 0; way < 3; way++)
			if (i / steps[way] % n < n - 1) side(s, at[i], at[i + steps[way]], s->inks.mid, s->thin, 0);
	/* What's marked is a cap: what lies nearest the middle of one side, and under it. */
	int marked = 0;
	for (int i = 0; i < all; i++) {
		const double half = (n - 1) / 2.0, off = fmax(fabs(i % n - half), fabs(i / n / n - half)) + (n - 1 - i / n % n) * 0.5;
		const bool is_lit = s->accent_share > 0 && off <= s->accent_share * (n + 0.6) * 0.8 + 0.01;
		marked += is_lit;
		pen_dot(s->pen, at[i], between(0.72 + deep[i] * 0.45, 0.3, 1), is_lit ? s->inks.accent : s->inks.ink, radius / n * 0.26, 6);
	}
	say(&facts[0], "NODES", "%d", all);
	say(&facts[1], "BONDS", "%d", 3 * n * n * (n - 1));
	say(&facts[2], "MARKED", "%02d", marked);
}

static void draw_gauges(Sheet *s, Fact *facts) {
	enum { MARKS = 40 };
	const Room box = s->box;
	const int amount = (int)fmax(js_round(count_of(3, 9, s->detail) * between(box.width / box.height, 0.6, 1.6)), 2), chosen = (int)(thrown(s) * amount);
	const double step = box.width / amount, bottom = box.y + box.height - (s->has_words ? s->type * 2 : 0), tall = bottom - box.y;
	double reading = 0;
	for (int i = 0; i < amount; i++) {
		const Sway wave = sway_make(s, 3, 2);
		const double value = between(0.5 + sway_at(&wave, 0, s->time) * 0.42, 0.02, 0.98), x = box.x + (i + 0.5) * step, y = bottom - value * tall;
		const Rgba color = i == chosen ? s->inks.accent : s->inks.ink;
		for (int k = 0; k <= MARKS; k++) {
			const bool is_under = (double)k / MARKS <= value;
			across(s, x - step * (k % 10 == 0 ? 0.34 : k % 5 == 0 ? 0.24 : 0.15), x, bottom - (double)k / MARKS * tall, is_under ? color : s->inks.mid, s->thin * (is_under ? 1.5 : 1), 0);
			pen_line(s->pen, NULL, 0, is_under ? s->inks.mid : color, s->thin * (is_under ? 1 : 1.5), 0, 0);
		}
		const double size = fmin(fmax(step * 0.16, s->thin * 4), tall * 0.05);
		pen_area(s->pen, color);
		pen_outline(s->pen, (Vec[]){{x + size * 0.4, y}, {x + size * 1.9, y - size * 0.8}, {x + size * 1.9, y + size * 0.8}}, 3);
		if (s->has_words) {
			char words[8];
			snprintf(words, sizeof words, "%02d", whole(value * 100));
			pen_text(s->pen, words, (Vec){x, bottom + s->type * 1.5}, color, s->type, TO_MIDDLE, false, true);
		}
		if (i == chosen) reading = value;
	}
	say(&facts[0], "GAUGES", "%d", amount);
	say(&facts[1], "WATCHED", "%02d", chosen + 1);
	say(&facts[2], "READS", "!%.2f", hundredths(reading));
}

static void draw_relief(Sheet *s, Fact *facts) {
	enum { HILLS = 5 };
	const Room box = s->box;
	const Inks *inks = &s->inks;
	double hills[HILLS][4];
	for (int i = 0; i < HILLS; i++) {
		for (int k = 0; k < 4; k++) hills[i][k] = from_up(s, (const double[]){0.1, 0.1, 0.1, 0.4}[k], (const double[]){0.8, 0.8, 0.18, 0.6}[k]);
		const double angle = thrown(s) * TAU + s->time * TAU;
		hills[i][0] += 0.07 * cos(angle), hills[i][1] += 0.07 * sin(angle);
	}
	const double share = box.width / box.height, step = fmin(box.width, box.height) / 56;
	const int columns = (int)ceil(box.width / step), rows = (int)ceil(box.height / step), lines = count_of(7, 30, s->detail);
	Arena *own = arena_new();
	double *values = arena_alloc(own, (size_t)(columns + 1) * (size_t)(rows + 1) * sizeof *values), high = 0;
	Vec top = {box.x, box.y};
	for (int i = 0; i < (rows + 1) * (columns + 1); i++) {
		const Vec at = {fmin(i % (columns + 1) * step, box.width), fmin(i / (columns + 1) * step, box.height)};
		const double u = at.x / box.width, v = at.y / box.height;
		values[i] = 0.06 * sin(u * 9 + 1) * cos(v * 7);
		for (int k = 0; k < HILLS; k++) {
			const double dx = (u - hills[k][0]) * fmax(share, 1), dy = (v - hills[k][1]) / fmin(share, 1);
			values[i] += hills[k][3] * exp(-(dx * dx + dy * dy) / (hills[k][2] * hills[k][2]) / 2);
		}
		if (values[i] > high) high = values[i], top = (Vec){box.x + at.x, box.y + at.y};
	}
	for (int i = 1; i <= lines; i++) {
		const double level = (double)i / (lines + 1) * 1.5, width = s->thin * (i % 5 ? 1 : 1.8);
		const Rgba color = level > 1.5 * (1 - s->accent_share) ? inks->accent : i % 5 ? inks->mid : inks->ink;
		pen_line(s->pen, NULL, 0, color, width, 0, 0);
		contours_drawn(s, values, columns, rows, step, (Vec){box.width, box.height}, level, color, width);
	}
	arena_free(own);
	const double size = s->thin * 5;
	across(s, top.x - size, top.x + size, top.y, inks->ink, s->thin * 2, 0);
	down(s, top.x, top.y - size, top.y + size, inks->ink, s->thin * 2, 0);
	say(&facts[0], "HILLS", "%d", HILLS);
	say(&facts[1], "LINES", "%d", lines);
	say(&facts[2], "TOP", "!%04d", whole(high * 1000));
}

const Drawing DRAWINGS[INSTRUMENTS] = {
	{"NEEDLE FIELD", "NF", false, draw_field}, {"WAVE TRACE", "WT", false, draw_trace}, {"SWEEP", "SW", true, draw_sweep},
	{"MERGE LINES", "ML", false, draw_merge}, {"DOT LATTICE", "DL", false, draw_lattice}, {"PUNCHED TAPE", "PT", false, draw_punch},
	{"STRATA", "ST", false, draw_strata}, {"APERTURE", "AP", true, draw_aperture}, {"ORBITS", "OR", true, draw_orbits},
	{"SPECTRUM", "SP", false, draw_spectrum}, {"GLOBE", "GL", true, draw_globe}, {"PHASE FIGURE", "PF", true, draw_figure},
	{"TREMOR DRUM", "TD", false, draw_drum}, {"PHASES", "PH", false, draw_phases}, {"STAR CHART", "SC", true, draw_sky},
	{"SEED HEAD", "SH", true, draw_seedhead}, {"LENS", "LN", false, draw_lens}, {"PENDULUM", "PD", true, draw_pendulum},
	{"YEAR DIAL", "YD", true, draw_dial}, {"WAKE", "WK", false, draw_wake}, {"COIL", "CO", false, draw_coil},
	{"CRYSTAL", "CR", true, draw_cube}, {"GAUGES", "GA", false, draw_gauges}, {"RELIEF", "RL", false, draw_relief},
};

void instrument_draw(int instrument, Sheet sheet, Fact *facts) {
	for (int i = 0; i < 3; i++) facts[i] = (Fact){.label = ""};
	sheet.pen->stretched += fmax(sheet.box.width, sheet.box.height) / fmin(sheet.box.width, sheet.box.height);
	if (sheet.pen->stretched > MOST_STRETCHED) return;
	sheet.rng = rng_make(sheet.seed);
	DRAWINGS[instrument].draw(&sheet, facts);
}
