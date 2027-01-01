#include "raster.h"
#include <stddef.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "crew.h"
#include "cutout.h"

/* The picture is drawn a band of rows at a time, in floating point, so it takes little memory
 * besides its own. An outline is drawn by the exact share of each pixel it covers: each of its
 * sides leaves, in every row it passes, the change in cover from one pixel to the next, and
 * summing a row from the left then gives the cover. */

#define BAND 32
#define BLOCK 64 /* pixels of a row */
enum { PIECE_STEPS = 24, FINER = 4, PIECE_MOST = 2 * PIECE_STEPS * FINER + 4 };

/* A colour, or where little is drawn yet the part of it there: `a` is how much is covered, to 255. */
typedef struct {
	float r, g, b, a;
} Ink;

/* fmin and fmax for what's done for each piece of each line: those are calls into the C library, which take longer than
 * all the rest. The second is given back if the first isn't a number. */
static inline double least(double a, double b) { return a < b ? a : b; }
static inline double most(double a, double b) { return a > b ? a : b; }

static inline float up_to(float a, float most) { return a < most ? a : most; }
/* The whole number under one that an int can hold. */
static inline int whole_under(double x) { return (int)x - (x < (int)x); }

static inline void lay(Ink *at, Ink ink, float share) {
	at->r += (ink.r - at->r) * share;
	at->g += (ink.g - at->g) * share;
	at->b += (ink.b - at->b) * share;
	at->a += (255 - at->a) * share;
}

/* A colour laid in one of the ways there are. */
static inline void lay_by(Ink *at, Ink ink, float share, enum Blend blend) {
	if (blend == BLEND_ADD) {
		at->r = up_to(at->r + ink.r * share, 255);
		at->g = up_to(at->g + ink.g * share, 255);
		at->b = up_to(at->b + ink.b * share, 255);
		at->a += (255 - at->a) * share;
		return;
	}
	const Ink under = *at, taken = {under.r * ink.r / 255, under.g * ink.g / 255, under.b * ink.b / 255, 255};
	if (blend == BLEND_MULTIPLY) ink = taken;
	if (blend == BLEND_SCREEN) ink = (Ink){under.r + ink.r - taken.r, under.g + ink.g - taken.g, under.b + ink.b - taken.b, 255};
	lay(at, ink, share);
}

typedef struct {
	int width, top, rows; /* the band: its first row and how many */
	double scale_x, scale_y;
	Ink *ink;
	float *change;    /* width + 2 to a row, all zero between outlines */
	int low[BAND], high[BAND]; /* where in each row `change` was written */
	Ink *cells;       /* sums of colour by cover, while drawing mesh cells */
	float *cover;     /* sums of cover; or the most there is, while drawing a line */
	int line_low[BAND], line_high[BAND]; /* where in each row the line is */
	bool *touched;    /* which blocks of each row it's in, as a line in many pieces leaves most of a row empty */
	const Item *painting; /* what's being drawn, if it has a paint of its own, or is laid in one */
	Ink *spare; /* for what's drawn by itself before it's laid over the rest, if anything is */
	Ink *apart; /* and for several layers that are see-through together */
	int finer;  /* how many times more steps round things have: a crop's can be very large */
	Vec round[PIECE_STEPS * FINER + 1]; /* half a circle in so many steps, kept as pieces of a line all have the same */
	int round_steps;
} Band;

/* A piece of a side within one row and within the width, `height` of the row long: below 0
 * when the side runs up. */
static void add_in_row(Band *b, int row, double x0, double x1, double height) {
	float *change = &b->change[(size_t)row * (b->width + 2)];
	double left = least(x0, x1), right = most(x0, x1);
	int first = (int)left, last = (int)ceil(right);
	if (last <= first) last = first + 1;
	if (first < b->low[row]) b->low[row] = first;
	if (last > b->high[row]) b->high[row] = last;
	if (last == first + 1) {
		double middle = (left + right) / 2 - first;
		change[first] += (float)(height * (1 - middle));
		change[first + 1] += (float)(height * middle);
		return;
	}
	/* Across several pixels: how much lies left of each pixel's right edge, less the last's. */
	double per = height / (right - left), before = 0, done = 0;
	for (int x = first; x < last; x++) {
		double from = most(left, x), to = least(right, x + 1);
		double part = (to - from) * per;
		double area = done + part * (x + 1 - (from + to) / 2);
		change[x] += (float)(area - before);
		before = area;
		done += part;
	}
	change[last] += (float)(height - before);
}

static void add_side(Band *b, Vec from, Vec to);

/* A side cut where it crosses x = `at`; true if it did. */
static bool cut_at(Band *b, Vec from, Vec to, double at) {
	if ((from.x < at) == (to.x < at) || from.x == at || to.x == at) return false;
	Vec middle = {at, from.y + (to.y - from.y) * (at - from.x) / (to.x - from.x)};
	add_side(b, from, middle);
	add_side(b, middle, to);
	return true;
}

/* In pixels, rows counted from the band's first. */
static void add_side(Band *b, Vec from, Vec to) {
	/* No row is where a place that isn't a number is. None should come, but it would be written outside the band. */
	if (!isfinite(from.x + from.y + to.x + to.y)) return;
	if (from.y == to.y || most(from.y, to.y) <= 0 || least(from.y, to.y) >= b->rows) return;
	/* What's beyond the left edge still covers all to its right, so it runs down the edge. */
	if (cut_at(b, from, to, 0) || cut_at(b, from, to, b->width)) return;
	bool up = from.y > to.y;
	Vec a = up ? to : from, c = up ? from : to;
	double slope = (c.x - a.x) / (c.y - a.y);
	if (a.y < 0) a = (Vec){a.x - a.y * slope, 0};
	if (c.y > b->rows) c = (Vec){c.x - (c.y - b->rows) * slope, b->rows};
	if (c.y <= a.y) return;
	for (int row = (int)a.y; row < c.y && row < b->rows; row++) {
		double y0 = most(a.y, row), y1 = least(c.y, row + 1);
		double x0 = least(most(a.x + (y0 - a.y) * slope, 0), b->width);
		double x1 = least(most(a.x + (y1 - a.y) * slope, 0), b->width);
		if (y1 <= y0) continue;
		add_in_row(b, row, x0, x1, up ? y0 - y1 : y1 - y0);
	}
}

static void clear_rows(Band *b) {
	for (int row = 0; row < b->rows; row++) {
		b->low[row] = b->width;
		b->high[row] = -1;
	}
}

/* Adds the sides of an outline, scaled to pixels of the whole picture. */
static void add_outline(Band *b, const Vec *p, int n, double scale_x, double scale_y) {
	double low = INFINITY, high = -INFINITY;
	for (int i = 0; i < n; i++) {
		low = least(p[i].y, low);
		high = most(p[i].y, high);
	}
	if (low * scale_y >= b->top + b->rows || high * scale_y <= b->top) return;
	for (int i = 0; i < n; i++) {
		Vec from = p[i], to = p[i + 1 < n ? i + 1 : 0];
		add_side(b, (Vec){from.x * scale_x, from.y * scale_y - b->top},
			(Vec){to.x * scale_x, to.y * scale_y - b->top});
	}
}

/* A paint along one row of pixels. */
typedef struct {
	const Paint *paint;
	double dx, whole, y, down; /* `down` is what the row's own place adds, for a linear one; `whole` where one that goes round starts, in turns */
	int next; /* the first stop past the pixel before: a strand of cloth can have hundreds */
} PaintRow;

/* Which way a place lies, in turns: near enough that no colour shows it, and many times faster than the C library's. */
static double turn_to(double y, double x) {
	const double across = fabs(x), down = fabs(y), far = across > down ? across : down;
	const double t = far > 0 ? (across > down ? down : across) / far : 0, s = t * t;
	double turn = t * (0.99997726 + s * (-0.33262347 + s * (0.19354346 + s * (-0.11643287 + s * (0.05265332 - s * 0.0117212))))) / (2 * M_PI);
	if (down >= across) turn = 0.25 - turn;
	if (x < 0) turn = 0.5 - turn;
	return y < 0 ? -turn : turn;
}

static PaintRow paint_row(const Band *b, const Paint *paint, int row) {
	double dx = paint->to.x - paint->from.x, dy = paint->to.y - paint->from.y, y = (b->top + row + 0.5) / b->scale_y - paint->from.y;
	return (PaintRow){paint, dx, paint->radius < 0 ? turn_to(dy, dx) : dx * dx + dy * dy, y, y * dy, 0};
}

/* Its colour in the middle of a pixel, `a` from 0 to 255. */
static Ink paint_at(const Band *b, PaintRow *along, int x) {
	const Paint *paint = along->paint;
	double from_x = (x + 0.5) / b->scale_x - paint->from.x;
	double turn = paint->radius < 0 ? turn_to(along->y, from_x) - along->whole : 0;
	double share = paint->radius < 0 ? turn - whole_under(turn) : paint->radial ? sqrt(from_x * from_x + along->y * along->y) / paint->radius :
		along->whole > 0 ? (from_x * along->dx + along->down) / along->whole : 0;
	int k = along->next;
	while (k < paint->count && paint->stops[k].offset <= share) k++;
	while (k > 0 && paint->stops[k - 1].offset > share) k--;
	along->next = k;
	const Stop *low = &paint->stops[k > 0 ? k - 1 : 0], *high = &paint->stops[k < paint->count ? k : paint->count - 1];
	float t = high->offset > low->offset ? (float)((share - low->offset) / (high->offset - low->offset)) : 0;
	return (Ink){low->color.r + (high->color.r - low->color.r) * t, low->color.g + (high->color.g - low->color.g) * t,
		low->color.b + (high->color.b - low->color.b) * t, low->color.a + (high->color.a - low->color.a) * t};
}

/* How strong the specks are in the middle of a pixel, evenly from one's middle to the next's. */
static float grain_at(const Band *b, const Grain *grain, int x, int row) {
	const Vec d = {(x + 0.5) / b->scale_x - grain->from.x, (b->top + row + 0.5) / b->scale_y - grain->from.y}, t = grain->turned;
	const double size = grain->size * (t.x * t.x + t.y * t.y);
	const double across = (d.x * t.x + d.y * t.y) / size - 0.5, down = (d.y * t.x - d.x * t.y) / size - 0.5;
	const int left = whole_under(across), top = whole_under(down);
	const float u = (float)(across - left), v = (float)(down - top);
	float rows[2];
	for (int k = 0; k < 2; k++) {
		const float *line = &grain->strengths[((top + k) & (GRAIN_TILE - 1)) * GRAIN_TILE];
		const float from = line[left & (GRAIN_TILE - 1)];
		rows[k] = from + (line[(left + 1) & (GRAIN_TILE - 1)] - from) * u;
	}
	return rows[0] + (rows[1] - rows[0]) * v;
}

enum Into { TO_INK, TO_CELLS, TO_LINE, TO_MASK };

/* Draws what the sides added so far enclose, and forgets them. */
static void sweep(Band *b, Rgba color, double opacity, enum Into into) {
	const Item *painting = b->painting;
	if (into == TO_INK && !(painting && painting->paint)) opacity *= color.a / 255.0;
	Ink ink = {color.r, color.g, color.b, 255};
	for (int row = 0; row < b->rows; row++) {
		if (b->high[row] < 0) continue;
		float *change = &b->change[(size_t)row * (b->width + 2)], sum = 0;
		size_t start = (size_t)row * b->width;
		int end = b->high[row] < b->width ? b->high[row] : b->width - 1;
		PaintRow paint = painting && painting->paint ? paint_row(b, painting->paint, row) : (PaintRow){0};
		for (int x = b->low[row]; x <= end; x++) {
			sum += change[x];
			float share = fabsf(sum);
			if (share < 1e-5f) continue;
			if (share > 1) share = 1;
			if (into == TO_CELLS) {
				Ink *cell = &b->cells[start + x];
				cell->r += ink.r * share;
				cell->g += ink.g * share;
				cell->b += ink.b * share;
				b->cover[start + x] += share;
				continue;
			}
			if (into == TO_LINE) {
				if (share > b->cover[start + x]) b->cover[start + x] = share;
				continue;
			}
			if (into == TO_MASK) {
				b->cells[start + x].a = share;
				continue;
			}
			if (painting) {
				Ink here = painting->paint ? paint_at(b, &paint, x) : ink, under = b->ink[start + x];
				if (painting->overlays) here = (Ink){fminf(under.r * 2, 255), fminf(under.g * 2, 255), fminf(under.b * 2, 255), here.a};
				share *= (float)opacity * here.a / 255;
				if (share <= 0) continue;
				if (painting->grain) share *= grain_at(b, painting->grain, x, row);
				lay_by(&b->ink[start + x], (Ink){here.r, here.g, here.b, 255}, share, painting->blend);
				continue;
			}
			lay(&b->ink[start + x], ink, share * (float)opacity);
		}
		if (into == TO_LINE) {
			if (b->low[row] < b->line_low[row]) b->line_low[row] = b->low[row];
			if (end > b->line_high[row]) b->line_high[row] = end;
			for (int k = b->low[row] / BLOCK; k <= end / BLOCK; k++) b->touched[row * (b->width / BLOCK + 1) + k] = true;
		}
		memset(&change[b->low[row]], 0, (size_t)(b->high[row] - b->low[row] + 1) * sizeof(float));
	}
}

/* Cells side by side share out each pixel between them, and leave nothing of what's under. */
static void finish_cells(Band *b) {
	for (size_t i = 0, n = (size_t)b->width * b->rows; i < n; i++) {
		float cover = b->cover[i];
		if (cover <= 0) continue;
		float share = cover < 1 ? cover : 1;
		if (share > 0.999f) share = 1;
		const Ink *cell = &b->cells[i];
		lay(&b->ink[i], (Ink){cell->r / cover, cell->g / cover, cell->b / cover, 255}, share);
	}
	memset(b->cells, 0, (size_t)b->width * b->rows * sizeof(Ink));
	memset(b->cover, 0, (size_t)b->width * b->rows * sizeof(float));
}

/* A straight piece of a line, in pixels, as wide as given at each end, and with either round or cut
 * straight: its outline. */
static int piece_outline(Band *b, Vec p[PIECE_MOST], Vec from, Vec to, const double widths[2], bool round_from, bool round_to) {
	double reach = most(widths[0], widths[1]) / 2, length = hypot(to.x - from.x, to.y - from.y);
	Vec along = length > 0 ? (Vec){(to.x - from.x) / length, (to.y - from.y) / length} : (Vec){1, 0};
	int steps = (int)least(most(ceil(sqrt(reach) * 4), 4), PIECE_STEPS * b->finer), n = 0; /* to half a circle */
	if (steps != b->round_steps) {
		b->round_steps = steps;
		/* From a quarter turn left of the way it points to a quarter right. */
		for (int i = 0; i <= steps; i++) {
			double turn = M_PI * (0.5 - (double)i / steps);
			b->round[i] = (Vec){cos(turn), sin(turn)};
		}
	}
	for (int end = 0; end < 2; end++) {
		Vec at = end ? from : to;
		bool round = end ? round_from : round_to;
		double side = end ? -widths[0] / 2 : widths[1] / 2;
		for (int i = 0; i <= steps; i += round ? 1 : steps) {
			double forward = round ? b->round[i].x * side : 0, left = b->round[i].y * side;
			p[n++] = (Vec){at.x + along.x * forward - along.y * left,
				at.y + along.y * forward + along.x * left};
		}
	}
	return n;
}

static void draw_piece(Band *b, Vec from, Vec to, const double widths[2], bool round_from,
	bool round_to) {
	double reach = most(widths[0], widths[1]) / 2;
	if (reach <= 0) return;
	if (most(from.y, to.y) + reach <= b->top || least(from.y, to.y) - reach >= b->top + b->rows) return;
	Vec p[PIECE_MOST];
	int n = piece_outline(b, p, from, to, widths, round_from, round_to);
	clear_rows(b);
	add_outline(b, p, n, 1, 1);
	sweep(b, (Rgba){0}, 1, TO_LINE);
}

/* A line's end moved on by half its width, for one that ends square. */
static Vec squared(Vec end, Vec other, double width) {
	double length = hypot(end.x - other.x, end.y - other.y);
	if (length <= 0) return end;
	return (Vec){end.x + (end.x - other.x) / length * width / 2, end.y + (end.y - other.y) / length * width / 2};
}

/* A chain as it's walked, in pixels. */
typedef struct {
	const Item *item;
	double width, whole; /* of the line, and how long all of it is if its width changes */
} Pen;

static double width_at(const Pen *pen, double along) {
	const Vec *stops = pen->item->widths;
	if (!stops) return pen->width;
	const double share = pen->whole > 0 ? along / pen->whole : 0;
	int i = 1;
	while (i < pen->item->width_count - 1 && share > stops[i].x) i++;
	const double part = fmin(fmax((share - stops[i - 1].x) / (stops[i].x - stops[i - 1].x), 0), 1);
	return pen->width * (stops[i - 1].y + (stops[i].y - stops[i - 1].y) * part);
}

/* From one place to another on a side that begins `before` along the line. */
static void draw_span(Band *b, const Pen *pen, Vec from, Vec to, double before, bool round_from,
	bool round_to) {
	const double after = before + hypot(to.x - from.x, to.y - from.y);
	double at = before, width = width_at(pen, before);
	/* In parts wherever its width starts to change otherwise. */
	const Vec start = from;
	for (int i = 1; i < pen->item->width_count - 1; i++) {
		const double stop = pen->item->widths[i].x * pen->whole;
		if (stop <= at || stop >= after) continue;
		const double t = (stop - before) / (after - before), there = pen->width * pen->item->widths[i].y;
		const Vec middle = {start.x + (to.x - start.x) * t, start.y + (to.y - start.y) * t};
		draw_piece(b, from, middle, (double[]){width, there}, round_from, true);
		from = middle, at = stop, width = there, round_from = true;
	}
	draw_piece(b, from, to, (double[]){width, width_at(pen, after)}, round_from, round_to);
}

#define MITER_MOST 10 /* how far a sharp corner reaches, in halves of its line's width */

/* The corner of a line where it turns, out to where its edges meet. A round one is drawn under it. */
static void draw_miter(Band *b, Vec from, Vec at, Vec to, double width) {
	double before = hypot(at.x - from.x, at.y - from.y), after = hypot(to.x - at.x, to.y - at.y), half = width / 2;
	if (before <= 0 || after <= 0) return;
	Vec u = {(at.x - from.x) / before, (at.y - from.y) / before}, v = {(to.x - at.x) / after, (to.y - at.y) / after};
	double turn = u.x * v.y - u.y * v.x, straight = 1 + u.x * v.x + u.y * v.y;
	/* 2 over this is the square of how many halves away the tip is. */
	if (fabs(turn) < 1e-6 || 2 > straight * MITER_MOST * MITER_MOST) return;
	if (at.y + half * MITER_MOST <= b->top || at.y - half * MITER_MOST >= b->top + b->rows) return;
	double side = turn > 0 ? half : -half, back = fmin(half, before), on = fmin(half, after);
	/* The outer side of each piece is to the left of its way when it turns right, on a page whose y is down. */
	Vec a = {at.x + u.y * side, at.y - u.x * side}, c = {at.x + v.y * side, at.y - v.x * side};
	Vec tip = {at.x + (u.y + v.y) * side / straight, at.y - (u.x + v.x) * side / straight};
	const Vec p[5] = {{a.x - u.x * back, a.y - u.y * back}, tip, {c.x + v.x * on, c.y + v.y * on}, at, at};
	clear_rows(b);
	add_outline(b, p, 4, 1, 1);
	sweep(b, (Rgba){0}, 1, TO_LINE);
}

/* How far along a side the first and the last place are where a line that reaches so far round it can show. */
static void side_shown(const Band *b, Vec from, Vec to, double reach, double shown[2]) {
	double length = hypot(to.x - from.x, to.y - from.y);
	const double starts[] = {from.x, from.y - b->top}, ways[] = {to.x - from.x, to.y - from.y}, mosts[] = {b->width, b->rows};
	shown[0] = 0, shown[1] = length;
	for (int axis = 0; axis < 2; axis++) {
		double way = ways[axis] / length;
		if (!(fabs(way) > 1e-9)) continue;
		double a = (-reach - starts[axis]) / way, c = (mosts[axis] + reach - starts[axis]) / way;
		shown[0] = fmax(shown[0], fmin(a, c));
		shown[1] = fmin(shown[1], fmax(a, c));
	}
}

static void draw_chain(Band *b, const Item *item, const Chain *chain) {
	double scale = sqrt(b->scale_x * b->scale_y), along = 0, low = INFINITY, high = -INFINITY;
	/* As far as its ends and corners can reach, and a little over. */
	double reach = item->width * scale * (item->miters ? MITER_MOST : 1) + 1;
	for (int k = 0; k < chain->n; k++) {
		low = least(chain->p[k].y * b->scale_y, low);
		high = most(chain->p[k].y * b->scale_y, high);
	}
	if (high + reach <= b->top || low - reach >= b->top + b->rows) return;
	Pen pen = {item, item->width * scale, 0};
	int sides = chain->closed ? chain->n : chain->n - 1;
	bool on = true, started = true; /* drawing, and at the start of a dash */
	bool round = item->cap == CAP_ROUND, square = item->cap == CAP_SQUARE;
	double left = item->dash * scale;
	if (item->dash > 0 && item->dash_from != 0) {
		double whole = item->dash + item->gap, into = fmod(fmod(item->dash_from, whole) + whole, whole);
		on = into < item->dash;
		left = (on ? item->dash - into : whole - into) * scale;
	}
	for (int k = 0; item->widths && k < sides; k++) {
		Vec from = chain->p[k], to = chain->p[(k + 1) % chain->n];
		pen.whole += hypot((to.x - from.x) * b->scale_x, (to.y - from.y) * b->scale_y);
	}
	for (int k = 0; k < sides; k++) {
		Vec from = chain->p[k], to = chain->p[(k + 1) % chain->n];
		from = (Vec){from.x * b->scale_x, from.y * b->scale_y};
		to = (Vec){to.x * b->scale_x, to.y * b->scale_y};
		/* Most of a long line is in other bands. Only dashes and widths that change go by how far along it is. */
		if (item->dash <= 0 && !item->widths && (most(from.y, to.y) + reach <= b->top || least(from.y, to.y) - reach >= b->top + b->rows)) continue;
		double length = hypot(to.x - from.x, to.y - from.y), at = 0;
		if (item->dash <= 0) {
			bool first = !chain->closed && k == 0, last = !chain->closed && k == sides - 1;
			Vec a = first && square ? squared(from, to, pen.width) : from;
			draw_span(b, &pen, a, last && square ? squared(to, from, pen.width) : to, along, round || !first, round || !last);
		}
		double shown[2] = {0};
		if (item->dash > 0 && length > 0) side_shown(b, from, to, reach, shown);
		/* Past what shows, only a line that goes on round a corner has dashes left to count. */
		const bool is_last = !chain->closed && k == sides - 1;
		while (item->dash > 0 && at < length && !(is_last && at > shown[1])) {
			double next = least(at + left, length);
			bool ends = at + left <= length, stops = ends || (item->cuts_dashes && is_last);
			if (on && (next < shown[0] || at > shown[1])) started = false;
			else if (on) {
				Vec a = {from.x + (to.x - from.x) * at / length, from.y + (to.y - from.y) * at / length};
				Vec c = {from.x + (to.x - from.x) * next / length,
					from.y + (to.y - from.y) * next / length};
				Vec start = started && square ? squared(a, to, pen.width) : a;
				if (stops && square) c = squared(c, from, pen.width);
				/* Round where the line turns a corner mid-dash, whatever its ends are, but for a dash that's shorter
				 * than it's wide: that would reach out past its ends. */
				bool turns = item->dash >= item->width;
				draw_span(b, &pen, start, c, along + at, round || (!started && turns), round || (!stops && turns));
				started = false;
			}
			left -= next - at;
			at = next;
			if (ends) {
				on = !on;
				started = on;
				left = (on ? item->dash : item->gap) * scale;
			}
		}
		along += length;
		if (item->miters && (chain->closed || k + 1 < sides)) {
			Vec after = chain->p[(k + 2) % chain->n];
			draw_miter(b, from, to, (Vec){after.x * b->scale_x, after.y * b->scale_y}, pen.width);
		}
	}
}

/* The colour of a line at a share of the way through its ramp. */
static Ink ramp_at(const Item *item, double share) {
	double at = fmin(fmax(share, 0), 1) * (item->ramp_count - 1);
	int from = (int)fmin(at, item->ramp_count - 2);
	float t = (float)(at - from);
	Rgba a = item->ramp[from], b = item->ramp[from + 1];
	return (Ink){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 255};
}

/* How much of each pixel lies inside some outlines, in `cells`: whoever asks clears them again. */
static void mask_by(Band *b, const Polys *within) {
	clear_rows(b);
	for (int i = 0; i < within->n; i++) add_outline(b, within->v[i].p, within->v[i].n, b->scale_x, b->scale_y);
	sweep(b, (Rgba){0}, 1, TO_MASK);
}

/* All of a line's pieces are gathered first and then drawn at once, so it's no heavier where they
 * overlap. */
static void draw_line(Band *b, const Item *item, double w, double h) {
	for (int row = 0; row < b->rows; row++) {
		b->line_low[row] = b->width;
		b->line_high[row] = -1;
	}
	for (int i = 0; i < item->chain_count; i++) draw_chain(b, item, &item->chains[i]);
	if (item->within) {
		mask_by(b, item->within);
		for (size_t i = 0, n = (size_t)b->width * b->rows; i < n; i++) b->cover[i] *= b->cells[i].a;
		memset(b->cells, 0, (size_t)b->width * b->rows * sizeof(Ink));
	}
	double angle = item->ramp_angle * M_PI / 180, c = cos(angle), s = sin(angle);
	double reach = fabs(c) * w + fabs(s) * h, step = reach > 0 ? c / b->scale_x / reach : 0;
	Ink ink = {item->color.r, item->color.g, item->color.b, 255};
	/* One colour can be see-through itself; those of a ramp or a paint are in their place. */
	float whole = (float)(item->opacity * (item->paint || item->ramp_count > 1 ? 255 : item->color.a) / 255);
	for (int row = 0; row < b->rows; row++) {
		int low = b->line_low[row], high = b->line_high[row];
		if (high < low) continue;
		float *cover = &b->cover[(size_t)row * b->width];
		Ink *line = &b->ink[(size_t)row * b->width];
		double y = (b->top + row + 0.5) / b->scale_y - h / 2;
		double first = reach > 0 ? (y * s + (0.5 / b->scale_x - w / 2) * c) / reach + 0.5 : 0;
		PaintRow paint = item->paint ? paint_row(b, item->paint, row) : (PaintRow){0};
		bool *touched = &b->touched[row * (b->width / BLOCK + 1)];
		for (int k = low / BLOCK; k <= high / BLOCK; k++) {
			if (!touched[k]) continue;
			touched[k] = false;
			const int from = k * BLOCK > low ? k * BLOCK : low, to = k * BLOCK + BLOCK - 1 < high ? k * BLOCK + BLOCK - 1 : high;
			for (int x = from; x <= to; x++) {
				if (cover[x] <= 0) continue;
				float share = cover[x] * whole;
				if (item->ramp_count > 1) ink = ramp_at(item, first + x * step);
				if (item->paint) {
					ink = paint_at(b, &paint, x);
					share *= ink.a / 255;
					if (share <= 0) continue;
					ink.a = 255;
				}
				lay_by(&line[x], ink, share, item->blend);
			}
			memset(&cover[from], 0, (size_t)(to - from + 1) * sizeof(float));
		}
	}
}

static void draw_radial(Band *b, const Item *item) {
	const double alpha[] = {0xe6 / 255.0, 0x66 / 255.0, 0};
	double cx = item->center.x * b->scale_x, cy = item->center.y * b->scale_y;
	double reach = item->radius * sqrt(b->scale_x * b->scale_y);
	Ink ink = {item->color.r, item->color.g, item->color.b, 255};
	for (int row = 0; row < b->rows; row++) {
		double dy = b->top + row + 0.5 - cy, half = reach * reach - dy * dy;
		if (half <= 0) continue;
		half = sqrt(half);
		int from = (int)fmax(floor(cx - half), 0), to = (int)fmin(ceil(cx + half), b->width);
		Ink *line = &b->ink[(size_t)row * b->width];
		float up = (float)(dy * dy), per = (float)(2 / reach);
		for (int x = from; x < to; x++) {
			float dx = (float)(x + 0.5 - cx), at = sqrtf(dx * dx + up) * per, share;
			if (at < 1) share = (float)(alpha[0] + (alpha[1] - alpha[0]) * at);
			else if (at < 2) share = (float)(alpha[1] + (alpha[2] - alpha[1]) * (at - 1));
			else continue;
			lay(&line[x], ink, share);
		}
	}
}

static Vec turned_by(Vec at, Vec turned) {
	return (Vec){at.x * turned.x - at.y * turned.y, at.x * turned.y + at.y * turned.x};
}

/* Small marks can come in a hundred lots, so only the blocks they're in are gone through. */
static void sweep_blocks(Band *b, const Item *item) {
	const Ink ink = {item->color.r, item->color.g, item->color.b, 255};
	const float whole = (float)(item->opacity * item->color.a / 255);
	const int blocks = b->width / BLOCK + 1;
	for (int row = 0; row < b->rows; row++) {
		float *change = &b->change[(size_t)row * (b->width + 2)], sum = 0;
		Ink *line = &b->ink[(size_t)row * b->width];
		bool *touched = &b->touched[row * blocks];
		if (b->high[row] < 0) continue;
		const int most = b->high[row] < b->width ? b->high[row] : b->width - 1; /* a side can end past the edge */
		for (int k = b->low[row] / BLOCK; k <= most / BLOCK; k++) {
			if (!touched[k]) {
				sum = 0;
				continue;
			}
			touched[k] = false;
			for (int x = k * BLOCK, end = x + BLOCK < b->width ? x + BLOCK : b->width; x < end; x++) {
				sum += change[x];
				change[x] = 0;
				float share = fabsf(sum);
				if (share < 1e-5f) continue;
				if (share > 1) share = 1;
				share *= whole;
				lay_by(&line[x], ink, share, item->blend);
			}
		}
		change[b->width] = change[b->width + 1] = 0;
	}
}

/* A mark's outlines at each of its places: `across` and `down` are what a step each way of theirs is in pixels. */
static void draw_shapes(Band *b, const Item *item, const Polys *shape, Vec across, Vec down) {
	const int blocks = b->width / BLOCK + 1;
	double rx = 0, ry = 0;
	for (int i = 0; i < shape->n; i++)
		for (int k = 0; k < shape->v[i].n; k++) {
			const Vec p = shape->v[i].p[k];
			rx = most(fabs(p.x * across.x + p.y * down.x), rx), ry = most(fabs(p.x * across.y + p.y * down.y), ry);
		}
	clear_rows(b);
	for (int i = 0; i < item->spot_count; i++) {
		const Vec at = {item->spots[i].x * b->scale_x, item->spots[i].y * b->scale_y - b->top};
		if (at.y + ry <= 0 || at.y - ry >= b->rows || at.x + rx <= 0 || at.x - rx >= b->width) continue;
		for (int j = 0; j < shape->n; j++) {
			const Poly *one = &shape->v[j];
			Vec from = {0, 0};
			for (int k = -1; k < one->n; k++) {
				const Vec p = one->p[k < 0 ? one->n - 1 : k], to = {at.x + p.x * across.x + p.y * down.x, at.y + p.x * across.y + p.y * down.y};
				if (k >= 0) add_side(b, from, to);
				from = to;
			}
		}
		const int low = (int)fmax(at.x - rx, 0) / BLOCK, high = (int)fmin(at.x + rx + 1, b->width) / BLOCK;
		for (int row = (int)fmax(at.y - ry, 0); row < b->rows && row < at.y + ry; row++)
			for (int k = low; k <= high; k++) b->touched[row * blocks + k] = true;
	}
	sweep_blocks(b, item);
}

/* Strokes whose sides are all but straight and whose ends taper. */
static void draw_pills(Band *b, const Item *item) {
	enum { MOST_STEPS = 16 };
	const double near = hypot(item->turned.x, item->turned.y), grown = near > 0 ? near : 1;
	const double rx = item->size / 2 * b->scale_x * grown, ry = item->size * item->stretch / 2 * b->scale_y * grown;
	const int steps = (int)fmin(fmax(ceil(sqrt(fmin(rx, ry) * 7.5)), 2), MOST_STEPS), n = steps * 4;
	Vec outline[4 * MOST_STEPS];
	for (int i = 0; i < steps; i++) {
		/* A quarter, from the top to the widest, and the same the other ways. */
		const double t = (double)i / steps, u = 1 - t;
		const double x = rx * (3 * u * u * t * 0.7 + 3 * u * t * t + t * t * t), y = ry * (u * u * u + 3 * u * u * t + 3 * u * t * t * 0.9);
		outline[i] = (Vec){x, -y};
		outline[2 * steps + i] = (Vec){-x, y};
		if (!i) continue;
		outline[2 * steps - i] = (Vec){x, y};
		outline[4 * steps - i] = (Vec){-x, -y};
	}
	outline[steps] = (Vec){rx, 0};
	outline[3 * steps] = (Vec){-rx, 0};
	Poly pill = {outline, n};
	const Polys shape = {&pill, 1, 1};
	const Vec way = near > 0 ? (Vec){item->turned.x / near, item->turned.y / near} : (Vec){1, 0};
	draw_shapes(b, item, &shape, way, (Vec){-way.y, way.x});
}

/* Marks alike, all together: where two meet there's no seam. */
static void draw_dots(Band *b, const Item *item) {
	if (item->mark == M_PILL) {
		draw_pills(b, item);
		return;
	}
	if (item->shape.n) {
		const Vec way = item->turned.x || item->turned.y ? item->turned : (Vec){1, 0};
		draw_shapes(b, item, &item->shape, (Vec){way.x * b->scale_x, way.y * b->scale_y}, (Vec){-way.y * b->scale_x, way.x * b->scale_y});
		return;
	}
	double size = item->size, half = size / 2, line = fmax(size * 0.22, 0.5), near = hypot(item->turned.x, item->turned.y);
	const Vec turned = near > 0 ? item->turned : (Vec){1, 0};
	double scale = sqrt(b->scale_x * b->scale_y) * (near > 0 ? near : 1);
	bool drawn = item->mark == M_RING || item->mark == M_CROSS; /* in lines */
	/* Turned, a square's corner is what reaches farthest. */
	double reach = (half * (near > 0 ? near * 1.5 : 1) + (drawn ? line / 2 * (near > 0 ? near : 1) : 0)) * b->scale_y;
	enum { MOST = 64 * FINER };
	int sides = (int)fmin(fmax(ceil(sqrt(half * scale) * 8), 8), 64 * b->finer), n = 0;
	Vec outline[MOST], hole[MOST], spot[MOST];
	if (item->mark == M_SQUARE) {
		const Vec square[4] = {{-half, -half}, {half, -half}, {half, half}, {-half, half}};
		memcpy(outline, square, sizeof square);
		n = 4;
	} else if (item->mark == M_DIAMOND) {
		const Vec diamond[4] = {{0, -half}, {half, 0}, {0, half}, {-half, 0}};
		memcpy(outline, diamond, sizeof diamond);
		n = 4;
	} else if (item->mark != M_CROSS) {
		double out = half + (drawn ? line / 2 : 0), in = half - line / 2;
		for (n = 0; n < sides; n++) {
			double turn = 2 * M_PI * n / sides;
			outline[n] = (Vec){cos(turn) * out, sin(turn) * out};
			hole[n] = (Vec){cos(turn) * in, -sin(turn) * in};
		}
	}
	for (int k = 0; k < n && near > 0; k++) {
		outline[k] = turned_by(outline[k], turned);
		if (item->mark == M_RING) hole[k] = turned_by(hole[k], turned);
	}
	clear_rows(b);
	for (int i = 0; i < item->spot_count; i++) {
		Vec at = item->spots[i];
		double y = at.y * b->scale_y;
		if (y + reach <= b->top || y - reach >= b->top + b->rows) continue;
		if (item->mark == M_CROSS) {
			double x = at.x * b->scale_x, width[2] = {line * scale, line * scale};
			Vec piece[PIECE_MOST];
			for (int k = 0; k < 2; k++) {
				Vec arm = turned_by((Vec){k ? 0 : half, k ? half : 0}, turned);
				arm = (Vec){arm.x * b->scale_x, arm.y * b->scale_y};
				int count = piece_outline(b, piece, (Vec){x - arm.x, y - arm.y}, (Vec){x + arm.x, y + arm.y}, width, true, true);
				add_outline(b, piece, count, 1, 1);
			}
			continue;
		}
		for (int k = 0; k < n; k++) spot[k] = (Vec){at.x + outline[k].x, at.y + outline[k].y};
		add_outline(b, spot, n, b->scale_x, b->scale_y);
		if (item->mark != M_RING) continue;
		for (int k = 0; k < n; k++) spot[k] = (Vec){at.x + hole[k].x, at.y + hole[k].y};
		add_outline(b, spot, n, b->scale_x, b->scale_y);
	}
	sweep(b, item->color, item->opacity, TO_INK);
}

static void draw_specks(Band *b, const Item *item) {
	double scale = sqrt(b->scale_x * b->scale_y);
	clear_rows(b);
	for (int i = 0; i < item->spot_count; i++) {
		const Speck *speck = &item->specks[i];
		Vec from = {speck->from.x * b->scale_x, speck->from.y * b->scale_y};
		Vec to = {speck->to.x * b->scale_x, speck->to.y * b->scale_y}, piece[PIECE_MOST];
		double width[2] = {speck->width * scale, speck->width * scale};
		if (fmax(from.y, to.y) + width[0] <= b->top || fmin(from.y, to.y) - width[0] >= b->top + b->rows) continue;
		Vec start = item->cap == CAP_SQUARE ? squared(from, to, width[0]) : from;
		if (item->cap == CAP_SQUARE) to = squared(to, from, width[0]);
		bool round = item->cap == CAP_ROUND;
		add_outline(b, piece, piece_outline(b, piece, start, to, width, round, round), 1, 1);
	}
	sweep(b, item->color, item->opacity, TO_INK);
}

/* Each pixel has all that lies in it by its share, so squares meet without a seam at any size, much smaller ones too. */
static void draw_pixels(Band *b, const PixelGrid *g) {
	double wide = g->cell * b->scale_x, high = g->cell * b->scale_y, left = g->left * b->scale_x, top = g->top * b->scale_y;
	Ink *line = b->cells; /* one row of squares, as wide as the picture */
	int held = -1;
	for (int y = 0; y < b->rows; y++) {
		Ink *out = &b->ink[(size_t)y * b->width];
		double from = fmax((b->top + y - top) / high, 0), to = fmin((b->top + y + 1 - top) / high, g->rows);
		float bare = 1 - (float)(fmax(to - from, 0) * high);
		for (int x = 0; x < b->width; x++) out[x] = (Ink){out[x].r * bare, out[x].g * bare, out[x].b * bare, 255};
		for (int row = (int)from; row < to; row++) {
			float share = (float)((fmin(to, row + 1) - fmax(from, row)) * high);
			if (share <= 0) continue;
			if (row != held) memset(line, 0, (size_t)b->width * sizeof *line);
			for (int i = 0; row != held && i < g->columns; i++) {
				Rgba color = g->colors[g->at[(size_t)row * (size_t)g->columns + (size_t)i]];
				double start = fmax(left + i * wide, 0), end = fmin(left + (i + 1) * wide, b->width);
				for (int x = (int)start; x < end; x++) {
					float part = (float)(fmin(end, x + 1) - fmax(start, x));
					line[x].r += color.r * part;
					line[x].g += color.g * part;
					line[x].b += color.b * part;
				}
			}
			held = row;
			for (int x = 0; x < b->width; x++) {
				out[x].r += line[x].r * share;
				out[x].g += line[x].g * share;
				out[x].b += line[x].b * share;
			}
		}
	}
	memset(line, 0, (size_t)b->width * sizeof *line);
}

/* The same in a crop, which may be turned: runs of a colour side by side, as cells are. */
static void draw_turned_pixels(Band *b, const Item *item) {
	const PixelGrid *g = item->grid;
	const Vec turned = {item->turned.x * g->cell, item->turned.y * g->cell};
	for (int row = 0; row < g->rows; row++) {
		const uint16_t *at = &g->at[(size_t)row * (size_t)g->columns];
		const Vec ends = turned_by((Vec){g->columns, 0}, turned), down = turned_by((Vec){0, 1}, turned);
		const Vec start = {item->center.x + down.x * row, item->center.y + down.y * row};
		double low = start.y + fmin(ends.y, 0) + fmin(down.y, 0), high = start.y + fmax(ends.y, 0) + fmax(down.y, 0);
		if (low * b->scale_y >= b->top + b->rows || high * b->scale_y <= b->top) continue;
		for (int from = 0, to; from < g->columns; from = to) {
			for (to = from + 1; to < g->columns && at[to] == at[from];) to++;
			const Vec a = {start.x + turned.x * from, start.y + turned.y * from}, c = {start.x + turned.x * to, start.y + turned.y * to};
			const Vec run[4] = {a, c, {c.x + down.x, c.y + down.y}, {a.x + down.x, a.y + down.y}};
			clear_rows(b);
			add_outline(b, run, 4, b->scale_x, b->scale_y);
			sweep(b, g->colors[at[from]], 1, TO_CELLS);
		}
	}
	finish_cells(b);
}

/* A marbled sheet, worked out for each pixel. */
static void draw_ink(Band *b, const Item *item) {
	const Vec turned = item->turned;
	const double each = (turned.x * turned.x + turned.y * turned.y) * item->ink->unit, x = 1 / (b->scale_x * each), y = 1 / (b->scale_y * each);
	const Vec across = {turned.x * x, -turned.y * x}, down = {turned.y * y, turned.x * y};
	enum { TALL = 32 };
	float block[TALL * BLOCK][3];
	for (int row = 0; row < b->rows; row += TALL)
		for (int from = 0; from < b->width; from += BLOCK) {
			const double left = from + 0.5 - item->center.x * b->scale_x, top = b->top + row + 0.5 - item->center.y * b->scale_y;
			const int width = b->width - from < BLOCK ? b->width - from : BLOCK, height = b->rows - row < TALL ? b->rows - row : TALL;
			marbled_rows(item->ink, (Vec){across.x * left + down.x * top, across.y * left + down.y * top}, across, down, width, height, block);
			for (int k = 0; k < width * height; k++) {
				const float *color = block[k];
				b->ink[(size_t)(row + k / width) * b->width + from + k % width] = (Ink){color[0] * 255, color[1] * 255, color[2] * 255, 255};
			}
		}
}

/* A row of pixels of flat areas as it's gone across: how much each pixel differs from the one before it. */
typedef struct {
	Ink *change;
	int width;
	double scale;
	float share; /* how much of the row this line across it stands for */
	Rgba was;
} AreaRow;

static void change_color(void *held, double x, Rgba color) {
	AreaRow *row = held;
	const double at = x * row->scale;
	const int pixel = (int)at;
	if (pixel < row->width) {
		const float after = (float)(at - pixel);
		const float by[3] = {(float)(color.r - row->was.r) * row->share, (float)(color.g - row->was.g) * row->share, (float)(color.b - row->was.b) * row->share};
		for (int k = 0; k < 2 && pixel + k < row->width; k++) {
			Ink *to = &row->change[pixel + k];
			const float part = k ? after : 1 - after;
			to->r += by[0] * part, to->g += by[1] * part, to->b += by[2] * part;
		}
	}
	row->was = color;
}

/* Each row of pixels by so many lines across it: where the colours change along those is worked out exactly. */
static void draw_areas(Band *b, const Item *item, double w) {
	enum { ACROSS = 16 };
	for (int row = 0; row < b->rows; row++) {
		Ink *change = &b->cells[(size_t)row * b->width], *line = &b->ink[(size_t)row * b->width], sum = {0, 0, 0, 255};
		for (int i = 0; i < ACROSS; i++) {
			AreaRow held = {.change = change, .width = b->width, .scale = b->scale_x, .share = 1.0f / ACROSS};
			cutout_walk(item->cut, (b->top + row + (i + 0.5) / ACROSS) / b->scale_y, w, change_color, &held);
		}
		for (int x = 0; x < b->width; x++) {
			sum.r += change[x].r, sum.g += change[x].g, sum.b += change[x].b;
			line[x] = sum;
		}
		memset(change, 0, (size_t)b->width * sizeof *change);
	}
}

static void draw_items(Band *b, const Scene *scene, int from, int to) {
	for (int i = from; i < to; i++) {
		const Item *item = &scene->items[i];
		if (item->type == I_LINE && !item->shape.n) {
			draw_line(b, item, scene->w, scene->h);
		} else if (item->type == I_RADIAL) {
			draw_radial(b, item);
		} else if (item->type == I_DOTS) {
			draw_dots(b, item);
		} else if (item->type == I_INK) {
			draw_ink(b, item);
		} else if (item->type == I_AREAS) {
			draw_areas(b, item, scene->w);
		} else if (item->type == I_SPECKS) {
			draw_specks(b, item);
		} else if (item->type == I_PIXELS) {
			if (scene->crops) draw_turned_pixels(b, item);
			else draw_pixels(b, item->grid);
		} else {
			bool cell = item->type == I_MESH_CELL;
			clear_rows(b);
			for (int k = 0; k < item->shape.n; k++)
				add_outline(b, item->shape.v[k].p, item->shape.v[k].n, b->scale_x, b->scale_y);
			b->painting = (item->paint || item->grain || item->blend) && !cell ? item : NULL;
			sweep(b, item->color, item->opacity, cell ? TO_CELLS : TO_INK);
			b->painting = NULL;
			if (cell && (i + 1 == scene->count || scene->items[i + 1].type != I_MESH_CELL))
				finish_cells(b);
		}
	}
}

/* --- Glow: what a layer draws, blurred, behind it --- */

typedef struct {
	float *v; /* how much there is of it, and of each colour if it has more than one */
	int width, height, channels, shrink;
	float left, top; /* where the picture starts on it, in the picture's pixels */
	Ink ink; /* if it has one */
} Glow;

/* Three times over, which is all but the bell curve it's meant to be. Along one line of `count`,
 * `next` apart; `line` holds a copy. */
static void blur_line(float *at, int count, int next, double reach, float *line) {
	int whole = (int)reach;
	float part = (float)(reach - whole), share = (float)(1 / (reach * 2 + 1));
	for (int pass = 0; pass < 3; pass++) {
		/* With room for what's past either end, which is nothing. */
		float *from = line + whole + 1;
		memset(line, 0, (size_t)(count + 2 * whole + 3) * sizeof(float));
		for (int i = 0; i < count; i++) from[i] = at[i * next];
		double sum = 0;
		for (int i = -whole; i <= whole; i++) sum += i < count ? from[i] : 0;
		for (int i = 0; i < count; i++) {
			at[i * next] = ((float)sum + part * (from[i - whole - 1] + from[i + whole + 1])) * share;
			sum += from[i + whole + 1] - from[i - whole];
		}
	}
}

/* The same down several columns side by side at once, as one after another would go all over memory. */
enum { ABREAST = 16 };
static void blur_columns(float *at, int count, int next, int columns, double reach, float *lines) {
	int whole = (int)reach;
	float part = (float)(reach - whole), share = (float)(1 / (reach * 2 + 1));
	for (int pass = 0; pass < 3; pass++) {
		float *from = lines + (size_t)(whole + 1) * ABREAST;
		memset(lines, 0, (size_t)(count + 2 * whole + 3) * ABREAST * sizeof(float));
		for (int i = 0; i < count; i++) memcpy(&from[(size_t)i * ABREAST], &at[(size_t)i * next], (size_t)columns * sizeof(float));
		double sum[ABREAST] = {0};
		for (int i = 0; i <= whole && i < count; i++)
			for (int k = 0; k < columns; k++) sum[k] += from[(size_t)i * ABREAST + k];
		for (int i = 0; i < count; i++) {
			float *to = &at[(size_t)i * next];
			const float *here = &from[(ptrdiff_t)i * ABREAST], *first = here - (ptrdiff_t)whole * ABREAST;
			const float *before = first - ABREAST, *after = here + (size_t)(whole + 1) * ABREAST;
			for (int k = 0; k < columns; k++) {
				to[k] = ((float)sum[k] + part * (before[k] + after[k])) * share;
				sum[k] += after[k] - first[k];
			}
		}
	}
}

static bool band_make(Band *b, const Scene *scene, int width, double scale_x, double scale_y) {
	size_t area = (size_t)width * BAND;
	*b = (Band){.width = width, .finer = scene->crops ? FINER : 1, .scale_x = scale_x, .scale_y = scale_y, .ink = malloc(area * sizeof(Ink)),
		.cells = calloc(area, sizeof(Ink)), .cover = calloc(area, sizeof(float)),
		.change = calloc(((size_t)width + 2) * BAND, sizeof(float)),
		.touched = calloc(((size_t)width / BLOCK + 1) * BAND, sizeof(bool))};
	bool parted = false, together = false;
	for (int i = 0; i < scene->layer_count; i++) {
		parted |= scene->layers[i].opacity < 1 || scene->layers[i].blend || scene->layers[i].clip;
		together |= scene->layers[i].together > 0;
	}
	if (parted) b->spare = malloc(area * sizeof(Ink));
	if (together) b->apart = malloc(area * sizeof(Ink));
	return b->ink && b->cells && b->cover && b->change && b->touched && (b->spare || !parted) && (b->apart || !together);
}

static void band_free(Band *b) {
	free(b->ink);
	free(b->cells);
	free(b->cover);
	free(b->change);
	free(b->touched);
	free(b->spare);
	free(b->apart);
}

/* Made smaller the wider it is: it's too soft to tell. False if memory runs out. */
#define GLOW_MOST (64 << 20) /* bytes that all of a picture's glows take together */

static bool glow_make(Glow *glow, const Scene *whole_scene, const Layer *layer, int width, int height, int glowing) {
	double scale_x = width / whole_scene->w, scale_y = height / whole_scene->h;
	Scene wider = *whole_scene;
	const Scene *scene = &wider;
	int first = layer->first;
	if (layer->glowing) {
		wider.items = layer->glowing;
		wider.count = layer->count;
		first = 0;
		width += (int)ceil(layer->beside * 2 * scale_x);
		height += (int)ceil(layer->beside * 2 * scale_y);
	}
	double wide = layer->glow_radius / 2 * sqrt(scale_x * scale_y);
	const Rgba *color = &scene->items[first].color;
	*glow = (Glow){.shrink = 1, .channels = 1, .left = (float)(layer->beside * scale_x), .top = (float)(layer->beside * scale_y), .ink = {color->r, color->g, color->b, 255}};
	for (int i = first; i < first + layer->count; i++)
		if (memcmp(&scene->items[i].color, color, sizeof *color) != 0) glow->channels = 4;
	double whole = (double)width * height * glow->channels * sizeof(float) * glowing;
	while (glow->shrink < 32 && (wide / glow->shrink >= 3 || whole / glow->shrink / glow->shrink > GLOW_MOST)) glow->shrink *= 2;
	wide /= glow->shrink;
	glow->width = (width + glow->shrink - 1) / glow->shrink;
	glow->height = (height + glow->shrink - 1) / glow->shrink;
	const int w = glow->width, h = glow->height, c = glow->channels;
	double reach = (sqrt(4 * wide * wide + 1) - 1) / 2;
	Band b;
	bool ready = band_make(&b, scene, w, scale_x / glow->shrink, scale_y / glow->shrink);
	glow->v = malloc((size_t)w * h * c * sizeof(float));
	size_t along = (size_t)w + 2 * (size_t)reach + 4, down = ((size_t)h + 2 * (size_t)reach + 4) * ABREAST;
	float *line = malloc((along > down ? along : down) * sizeof(float));
	ready = ready && glow->v && line;
	for (b.top = 0; ready && b.top < h; b.top += BAND) {
		b.rows = h - b.top < BAND ? h - b.top : BAND;
		memset(b.ink, 0, (size_t)w * b.rows * sizeof(Ink));
		draw_items(&b, scene, first, first + layer->count);
		float *out = &glow->v[(size_t)b.top * w * c];
		if (c == 4) memcpy(out, b.ink, (size_t)w * b.rows * sizeof(Ink));
		else
			for (size_t i = 0; i < (size_t)w * b.rows; i++) out[i] = b.ink[i].a;
	}
	for (int k = 0; ready && k < c; k++)
		for (int y = 0; y < h; y++) blur_line(&glow->v[(size_t)y * w * c + k], w, c, reach, line);
	for (int x = 0; ready && x < w * c; x += ABREAST)
		blur_columns(&glow->v[x], h, w * c, w * c - x < ABREAST ? w * c - x : ABREAST, reach, line);
	free(line);
	band_free(&b);
	return ready;
}

static void draw_glow(Band *b, const Glow *glow, double strength) {
	const int w = glow->width, c = glow->channels;
	for (int row = 0; row < b->rows; row++) {
		float y = (b->top + row + 0.5f + glow->top) / glow->shrink - 0.5f;
		int y0 = (int)floorf(y), y1 = y0 + 1;
		float v = y - y0;
		if (y0 < 0) y0 = 0;
		if (y1 >= glow->height) y1 = glow->height - 1;
		const float *upper = &glow->v[(size_t)y0 * w * c], *lower = &glow->v[(size_t)y1 * w * c];
		Ink *line = &b->ink[(size_t)row * b->width];
		for (int x = 0; x < b->width; x++) {
			float at = (x + 0.5f + glow->left) / glow->shrink - 0.5f, got[4] = {0};
			int x0 = (int)floorf(at), x1 = x0 + 1;
			float u = at - x0;
			if (x0 < 0) x0 = 0;
			if (x1 >= w) x1 = w - 1;
			for (int k = 0; k < c; k++) {
				float top = upper[x0 * c + k] + (upper[x1 * c + k] - upper[x0 * c + k]) * u;
				float bottom = lower[x0 * c + k] + (lower[x1 * c + k] - lower[x0 * c + k]) * u;
				got[k] = top + (bottom - top) * v;
			}
			float cover = got[c - 1] / 255;
			if (cover < 1e-3f) continue;
			Ink ink = c == 1 ? glow->ink : (Ink){got[0] / cover, got[1] / cover, got[2] / cover, 255};
			/* As strong as asked by laying it over itself. */
			for (double left = strength; left > 0.01; left -= 1) lay(&line[x], ink, cover * (float)(left < 1 ? left : 1));
		}
	}
}

/* The part of a band that something's in: from one place up to another, both ways. */
typedef struct {
	int left, right, top, bottom;
} Part;

/* What a layer of outlines and lines can reach; all of the band for anything else. */
static Part part_of(const Band *b, const Scene *scene, const Layer *layer) {
	const Part whole = {0, b->width, 0, b->rows};
	double left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY;
	for (int i = layer->first; i < layer->first + layer->count; i++) {
		const Item *item = &scene->items[i];
		if ((item->type != I_FILL && item->type != I_LINE) || item->miters) return whole;
		const double reach = (item->type == I_LINE ? item->width : 0) + 2 / b->scale_x + 2 / b->scale_y;
		for (int k = 0; k < item->shape.n + item->chain_count; k++) {
			const Vec *p = k < item->shape.n ? item->shape.v[k].p : item->chains[k - item->shape.n].p;
			const int n = k < item->shape.n ? item->shape.v[k].n : item->chains[k - item->shape.n].n;
			for (int at = 0; at < n; at++) {
				left = least(p[at].x - reach, left), right = most(p[at].x + reach, right);
				top = least(p[at].y - reach, top), bottom = most(p[at].y + reach, bottom);
			}
		}
	}
	left *= b->scale_x, right *= b->scale_x, top = top * b->scale_y - b->top, bottom = bottom * b->scale_y - b->top;
	if (!(left < b->width && right > 0 && top < b->rows && bottom > 0)) return (Part){0};
	return (Part){(int)most(left, 0), (int)least(right + 1, b->width), (int)most(top, 0), (int)least(bottom + 1, b->rows)};
}

/* What's drawn by itself, from here on: into this instead, which is empty. Gives what was drawn on before. */
static Ink *begin_apart(Band *b, Ink *apart, Part part) {
	Ink *under = b->ink;
	b->ink = apart;
	for (int row = part.top; row < part.bottom; row++)
		memset(&apart[(size_t)row * b->width + part.left], 0, (size_t)(part.right - part.left) * sizeof(Ink));
	return under;
}

/* And laid over what it was begun on. */
static void end_apart(Band *b, Ink *under, double opacity, enum Blend blend, Part part) {
	for (int row = part.top; row < part.bottom; row++)
		for (size_t i = (size_t)row * b->width + part.left, end = i + (size_t)(part.right - part.left); i < end; i++) {
			const Ink at = b->ink[i];
			const float cover = at.a / 255;
			if (cover <= 0) continue;
			lay_by(&under[i], (Ink){at.r / cover, at.g / cover, at.b / cover, 255}, cover * (float)opacity, blend);
		}
	b->ink = under;
}

/* A layer's items, drawn by themselves first if they're see-through together. */
static void draw_layer(Band *b, const Scene *scene, const Layer *layer, const Glow *glow) {
	if (layer->clip) {
		/* Drawn over a copy of all that's under it, and as much of that kept as shows. */
		Ink *whole = b->ink;
		const size_t area = (size_t)b->width * b->rows;
		memcpy(b->spare, whole, area * sizeof(Ink));
		b->ink = b->spare;
		draw_items(b, scene, layer->first, layer->first + layer->count);
		b->ink = whole;
		mask_by(b, layer->clip);
		for (size_t i = 0; i < area; i++)
			if (b->cells[i].a > 0) lay(&whole[i], b->spare[i], b->cells[i].a);
		memset(b->cells, 0, area * sizeof(Ink));
		return;
	}
	if (glow->v) draw_glow(b, glow, layer->glow_strength * layer->opacity);
	if (layer->opacity >= 1 && !layer->blend) {
		draw_items(b, scene, layer->first, layer->first + layer->count);
		return;
	}
	const Part part = part_of(b, scene, layer);
	if (part.right <= part.left) return;
	Ink *under = begin_apart(b, b->spare, part);
	draw_items(b, scene, layer->first, layer->first + layer->count);
	end_apart(b, under, layer->opacity, layer->blend, part);
}

static void draw_band(Band *b, const Scene *scene, const Glow *glows) {
	Ink ground = {scene->background.r, scene->background.g, scene->background.b, 255};
	for (size_t i = 0, n = (size_t)b->width * b->rows; i < n; i++) b->ink[i] = ground;
	int drawn = 0, last = -1; /* of the layers that are see-through together */
	Ink *under = NULL;
	double fade = 1;
	for (int i = 0; i < scene->layer_count; i++) {
		const Layer *layer = &scene->layers[i];
		draw_items(b, scene, drawn, layer->first);
		if (layer->together > 0) {
			under = begin_apart(b, b->apart, (Part){0, b->width, 0, b->rows});
			fade = layer->fade;
			last = i + layer->together - 1;
		}
		draw_layer(b, scene, layer, &glows[i]);
		if (i == last) end_apart(b, under, fade, BLEND_OVER, (Part){0, b->width, 0, b->rows});
		drawn = layer->first + layer->count;
	}
	draw_items(b, scene, drawn, scene->count);
}

/* A place in an 8 by 8 square of steps from 0 to 1, spread so that none stands out. */
static float step_at(int x, int y) {
	int value = 0;
	for (int bit = 0; bit < 3; bit++) {
		int a = (x >> bit) & 1, c = (y >> bit) & 1;
		value |= (((a ^ c) << 1) | c) << (2 * (2 - bit));
	}
	return (value + 0.5f) / 64;
}

static void write_band(const Band *b, uint8_t *pixels, bool fades) {
	float steps[8][8];
	for (int y = 0; y < 8; y++)
		for (int x = 0; x < 8; x++) steps[y][x] = fades ? step_at(x, y) : 0.5f;
	for (int row = 0; row < b->rows; row++) {
		uint8_t *out = &pixels[(size_t)(b->top + row) * b->width * 4];
		const Ink *in = &b->ink[(size_t)row * b->width];
		const float *step = steps[(b->top + row) & 7];
		for (int x = 0; x < b->width; x++, out += 4) {
			float up = step[x & 7];
			out[0] = (uint8_t)fminf(in[x].b + up, 255);
			out[1] = (uint8_t)fminf(in[x].g + up, 255);
			out[2] = (uint8_t)fminf(in[x].r + up, 255);
			out[3] = 255;
		}
	}
}

/* A picture being drawn by several at once, each a band at a time. */
typedef struct {
	const Scene *scene;
	const Glow *glows;
	int width, height, next; /* the top of the next band that nobody has */
	uint8_t *pixels;
	bool fades, drawn;
} Drawing;

static void draw_bands(void *with) {
	Drawing *to = with;
	Band b;
	/* Whoever has no memory for it leaves it to the others. */
	if (band_make(&b, to->scene, to->width, to->width / to->scene->w, to->height / to->scene->h)) {
		while ((b.top = __atomic_fetch_add(&to->next, BAND, __ATOMIC_RELAXED)) < to->height) {
			b.rows = to->height - b.top < BAND ? to->height - b.top : BAND;
			draw_band(&b, to->scene, to->glows);
			write_band(&b, to->pixels, to->fades);
		}
		__atomic_store_n(&to->drawn, true, __ATOMIC_RELAXED);
	}
	band_free(&b);
}

bool raster_draw(const Scene *scene, int width, int height, uint8_t *pixels) {
	if (width < 1 || height < 1 || width > RASTER_MOST || height > RASTER_MOST) return false;
	Glow *glows = calloc((size_t)scene->layer_count + 1, sizeof(Glow));
	bool ready = glows != NULL, fades = false;
	int glowing = 0;
	for (int i = 0; i < scene->layer_count; i++) glowing += scene->layers[i].glow_radius > 0;
	for (int i = 0; i < scene->count; i++) fades |= scene->items[i].type == I_RADIAL || scene->items[i].type == I_INK || scene->items[i].paint;
	for (int i = 0; i < scene->layer_count && ready; i++) {
		const Layer *layer = &scene->layers[i];
		if (!layer->count || layer->glow_radius <= 0 || layer->glow_strength <= 0) continue;
		ready = glow_make(&glows[i], scene, layer, width, height, glowing);
		fades = true;
	}
	Drawing drawing = {.scene = scene, .glows = glows, .width = width, .height = height, .pixels = pixels, .fades = fades};
	if (ready) crew_work(draw_bands, &drawing, (height + BAND - 1) / BAND);
	for (int i = 0; glows && i < scene->layer_count; i++) free(glows[i].v);
	free(glows);
	return drawing.drawn;
}

/* Kinds that go by how many there are, and not by how large, need more or fewer. */
static void set_count_for(Pattern *p, int percent) {
	double more = 100.0 / percent;
	switch (p->kind) {
	case K_RAYS: case K_RINGS: case K_WAVES: case K_PEAKS: case K_STEPS: break;
	case K_CHEVRONS:
		if (p->variant == V_CLASSIC) return;
		break;
	case K_BUBBLES: case K_BLOBS: case K_WASH: case K_CONFETTI: case K_MARBLING: more *= more; break;
	default: return;
	}
	p->count = (int)(p->count * more + 0.5);
	if (p->count < 2) p->count = 2;
}

Pattern layout_of(const Pattern *pattern, int percent, int screen_w, int screen_h, double *w,
	double *h) {
	double scale = (screen_w < screen_h ? screen_w : screen_h) / 1080.0 * percent / 100;
	*w = screen_w / scale;
	*h = screen_h / scale;
	Pattern sized = *pattern;
	if (percent != 100) set_count_for(&sized, percent);
	return sized;
}

bool draw_preview_of(const Pattern *pattern, int percent, int screen_w, int screen_h, int width,
	int height, uint8_t *pixels) {
	if (screen_w < 1 || screen_h < 1 || percent < 1) return false;
	double w, h;
	Pattern sized = layout_of(pattern, percent, screen_w, screen_h, &w, &h);
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, &sized, w, h);
	bool drawn = raster_draw(&scene, width, height, pixels);
	arena_free(arena);
	return drawn;
}

bool draw_pattern_sized(const Pattern *pattern, int percent, int width, int height,
	uint8_t *pixels) {
	return draw_preview_of(pattern, percent, width, height, width, height, pixels);
}

bool draw_pattern(const Pattern *pattern, int width, int height, uint8_t *pixels) {
	return draw_pattern_sized(pattern, 100, width, height, pixels);
}
