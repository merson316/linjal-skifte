#include "raster.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The picture is drawn a band of rows at a time, in floating point, so it takes little memory
 * besides its own. An outline is drawn by the exact share of each pixel it covers: each of its
 * sides leaves, in every row it passes, the change in cover from one pixel to the next, and
 * summing a row from the left then gives the cover. */

#define BAND 64

typedef struct {
	float r, g, b;
} Ink;

typedef struct {
	int width, top, rows; /* the band: its first row and how many */
	double scale_x, scale_y;
	Ink *ink;
	float *change;    /* width + 2 to a row, all zero between outlines */
	int low[BAND], high[BAND]; /* where in each row `change` was written */
	Ink *cells;       /* sums of colour by cover, while drawing mesh cells */
	float *cover;     /* sums of cover; or the most there is, while drawing a line */
	int line_low[BAND], line_high[BAND]; /* where in each row the line is */
} Band;

/* A piece of a side within one row and within the width, `height` of the row long: below 0
 * when the side runs up. */
static void add_in_row(Band *b, int row, double x0, double x1, double height) {
	float *change = &b->change[(size_t)row * (b->width + 2)];
	double left = fmin(x0, x1), right = fmax(x0, x1);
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
		double from = fmax(left, x), to = fmin(right, x + 1);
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
	if (from.y == to.y || fmax(from.y, to.y) <= 0 || fmin(from.y, to.y) >= b->rows) return;
	/* What's beyond the left edge still covers all to its right, so it runs down the edge. */
	if (cut_at(b, from, to, 0) || cut_at(b, from, to, b->width)) return;
	bool up = from.y > to.y;
	Vec a = up ? to : from, c = up ? from : to;
	double slope = (c.x - a.x) / (c.y - a.y);
	if (a.y < 0) a = (Vec){a.x - a.y * slope, 0};
	if (c.y > b->rows) c = (Vec){c.x - (c.y - b->rows) * slope, b->rows};
	if (c.y <= a.y) return;
	for (int row = (int)a.y; row < c.y && row < b->rows; row++) {
		double y0 = fmax(a.y, row), y1 = fmin(c.y, row + 1);
		double x0 = fmin(fmax(a.x + (y0 - a.y) * slope, 0), b->width);
		double x1 = fmin(fmax(a.x + (y1 - a.y) * slope, 0), b->width);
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
		low = fmin(low, p[i].y);
		high = fmax(high, p[i].y);
	}
	if (low * scale_y >= b->top + b->rows || high * scale_y <= b->top) return;
	for (int i = 0; i < n; i++) {
		Vec from = p[i], to = p[i + 1 < n ? i + 1 : 0];
		add_side(b, (Vec){from.x * scale_x, from.y * scale_y - b->top},
			(Vec){to.x * scale_x, to.y * scale_y - b->top});
	}
}

enum Into { TO_INK, TO_CELLS, TO_LINE };

/* Draws what the sides added so far enclose, and forgets them. */
static void sweep(Band *b, Rgba color, double opacity, enum Into into) {
	Ink ink = {color.r, color.g, color.b};
	for (int row = 0; row < b->rows; row++) {
		if (b->high[row] < 0) continue;
		float *change = &b->change[(size_t)row * (b->width + 2)], sum = 0;
		size_t start = (size_t)row * b->width;
		int end = b->high[row] < b->width ? b->high[row] : b->width - 1;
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
			share *= (float)opacity;
			Ink *at = &b->ink[start + x];
			at->r += (ink.r - at->r) * share;
			at->g += (ink.g - at->g) * share;
			at->b += (ink.b - at->b) * share;
		}
		if (into == TO_LINE) {
			if (b->low[row] < b->line_low[row]) b->line_low[row] = b->low[row];
			if (end > b->line_high[row]) b->line_high[row] = end;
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
		Ink *at = &b->ink[i], *cell = &b->cells[i];
		at->r += (cell->r / cover - at->r) * share;
		at->g += (cell->g / cover - at->g) * share;
		at->b += (cell->b / cover - at->b) * share;
	}
	memset(b->cells, 0, (size_t)b->width * b->rows * sizeof(Ink));
	memset(b->cover, 0, (size_t)b->width * b->rows * sizeof(float));
}

/* A straight piece of a line, in pixels, as wide as given at each end, and with either round or cut
 * straight. */
static void draw_piece(Band *b, Vec from, Vec to, const double widths[2], bool round_from,
	bool round_to) {
	double reach = fmax(widths[0], widths[1]) / 2, length = hypot(to.x - from.x, to.y - from.y);
	if (reach <= 0) return;
	if (fmax(from.y, to.y) + reach <= b->top || fmin(from.y, to.y) - reach >= b->top + b->rows) return;
	Vec along = length > 0 ? (Vec){(to.x - from.x) / length, (to.y - from.y) / length} : (Vec){1, 0};
	enum { MOST = 24 };
	int steps = (int)fmin(fmax(ceil(sqrt(reach) * 4), 4), MOST); /* to half a circle */
	Vec p[2 * MOST + 4];
	int n = 0;
	for (int end = 0; end < 2; end++) {
		Vec at = end ? from : to;
		bool round = end ? round_from : round_to;
		double side = end ? -widths[0] / 2 : widths[1] / 2;
		for (int i = 0; i <= steps; i += round ? 1 : steps) {
			/* From a quarter turn left of the way it points to a quarter right. */
			double turn = M_PI * (0.5 - (double)i / steps);
			double forward = round ? cos(turn) * side : 0, left = sin(turn) * side;
			p[n++] = (Vec){at.x + along.x * forward - along.y * left,
				at.y + along.y * forward + along.x * left};
		}
	}
	clear_rows(b);
	add_outline(b, p, n, 1, 1);
	sweep(b, (Rgba){0}, 1, TO_LINE);
}

/* A chain as it's walked, in pixels. */
typedef struct {
	const Item *item;
	double width, whole; /* of the line, and how long all of it is if it tapers */
} Pen;

static double width_at(const Pen *pen, double along) {
	if (!pen->item->tapers) return pen->width;
	return pen->width * fmax(1 - fabs(along / pen->whole * 2 - 1), 0);
}

/* From one place to another on a side that begins `before` along the line. */
static void draw_span(Band *b, const Pen *pen, Vec from, Vec to, double before, bool round_from,
	bool round_to) {
	double after = before + hypot(to.x - from.x, to.y - from.y), half = pen->whole / 2;
	if (pen->item->tapers && before < half && after > half) {
		double t = (half - before) / (after - before);
		Vec middle = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t};
		draw_piece(b, from, middle, (double[]){width_at(pen, before), pen->width}, round_from, true);
		draw_piece(b, middle, to, (double[]){pen->width, width_at(pen, after)}, true, round_to);
		return;
	}
	draw_piece(b, from, to, (double[]){width_at(pen, before), width_at(pen, after)}, round_from,
		round_to);
}

static void draw_chain(Band *b, const Item *item, const Chain *chain) {
	double scale = sqrt(b->scale_x * b->scale_y), along = 0;
	Pen pen = {item, item->width * scale, 0};
	int sides = chain->closed ? chain->n : chain->n - 1;
	bool on = true, started = true; /* drawing, and at the start of a dash */
	double left = item->dash * scale;
	for (int k = 0; item->tapers && k < sides; k++) {
		Vec from = chain->p[k], to = chain->p[(k + 1) % chain->n];
		pen.whole += hypot((to.x - from.x) * b->scale_x, (to.y - from.y) * b->scale_y);
	}
	for (int k = 0; k < sides; k++) {
		Vec from = chain->p[k], to = chain->p[(k + 1) % chain->n];
		from = (Vec){from.x * b->scale_x, from.y * b->scale_y};
		to = (Vec){to.x * b->scale_x, to.y * b->scale_y};
		double length = hypot(to.x - from.x, to.y - from.y), at = 0;
		if (item->dash <= 0) draw_span(b, &pen, from, to, along, true, true);
		while (item->dash > 0 && at < length) {
			double next = fmin(at + left, length);
			bool ends = at + left <= length;
			if (on) {
				Vec a = {from.x + (to.x - from.x) * at / length, from.y + (to.y - from.y) * at / length};
				Vec c = {from.x + (to.x - from.x) * next / length,
					from.y + (to.y - from.y) * next / length};
				/* Round where the line turns a corner mid-dash, whatever its ends are. */
				draw_span(b, &pen, a, c, along + at, item->round_cap || !started, item->round_cap || !ends);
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
	}
}

/* The colour of a line at a share of the way through its ramp. */
static Ink ramp_at(const Item *item, double share) {
	double at = fmin(fmax(share, 0), 1) * (item->ramp_count - 1);
	int from = (int)fmin(at, item->ramp_count - 2);
	float t = (float)(at - from);
	Rgba a = item->ramp[from], b = item->ramp[from + 1];
	return (Ink){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

/* All of a line's pieces are gathered first and then drawn at once, so it's no heavier where they
 * overlap. */
static void draw_line(Band *b, const Item *item, double w, double h) {
	for (int row = 0; row < b->rows; row++) {
		b->line_low[row] = b->width;
		b->line_high[row] = -1;
	}
	for (int i = 0; i < item->chain_count; i++) draw_chain(b, item, &item->chains[i]);
	double angle = item->ramp_angle * M_PI / 180, c = cos(angle), s = sin(angle);
	double reach = fabs(c) * w + fabs(s) * h, step = reach > 0 ? c / b->scale_x / reach : 0;
	Ink ink = {item->color.r, item->color.g, item->color.b};
	for (int row = 0; row < b->rows; row++) {
		int low = b->line_low[row], high = b->line_high[row];
		if (high < low) continue;
		float *cover = &b->cover[(size_t)row * b->width];
		Ink *line = &b->ink[(size_t)row * b->width];
		double y = (b->top + row + 0.5) / b->scale_y - h / 2;
		double first = reach > 0 ? (y * s + (0.5 / b->scale_x - w / 2) * c) / reach + 0.5 : 0;
		for (int x = low; x <= high; x++) {
			if (cover[x] <= 0) continue;
			float share = cover[x] * (float)item->opacity;
			if (item->ramp_count > 1) ink = ramp_at(item, first + x * step);
			line[x].r += (ink.r - line[x].r) * share;
			line[x].g += (ink.g - line[x].g) * share;
			line[x].b += (ink.b - line[x].b) * share;
		}
		memset(&cover[low], 0, (size_t)(high - low + 1) * sizeof(float));
	}
}

static void draw_radial(Band *b, const Item *item) {
	const double alpha[] = {0xe6 / 255.0, 0x66 / 255.0, 0};
	double cx = item->center.x * b->scale_x, cy = item->center.y * b->scale_y;
	double reach = item->radius * sqrt(b->scale_x * b->scale_y);
	Ink ink = {item->color.r, item->color.g, item->color.b};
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
			line[x].r += (ink.r - line[x].r) * share;
			line[x].g += (ink.g - line[x].g) * share;
			line[x].b += (ink.b - line[x].b) * share;
		}
	}
}

static void draw_band(Band *b, const Scene *scene) {
	Ink ground = {scene->background.r, scene->background.g, scene->background.b};
	for (size_t i = 0, n = (size_t)b->width * b->rows; i < n; i++) b->ink[i] = ground;
	for (int i = 0; i < scene->count; i++) {
		const Item *item = &scene->items[i];
		if (item->type == I_LINE) {
			draw_line(b, item, scene->w, scene->h);
		} else if (item->type == I_RADIAL) {
			draw_radial(b, item);
		} else {
			bool cell = item->type == I_MESH_CELL;
			clear_rows(b);
			for (int k = 0; k < item->shape.n; k++)
				add_outline(b, item->shape.v[k].p, item->shape.v[k].n, b->scale_x, b->scale_y);
			sweep(b, item->color, item->opacity, cell ? TO_CELLS : TO_INK);
			if (cell && (i + 1 == scene->count || scene->items[i + 1].type != I_MESH_CELL))
				finish_cells(b);
		}
	}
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

bool raster_draw(const Scene *scene, int width, int height, uint8_t *pixels) {
	if (width < 1 || height < 1 || width > RASTER_MOST || height > RASTER_MOST) return false;
	size_t area = (size_t)width * BAND;
	Band b = {.width = width, .scale_x = width / scene->w, .scale_y = height / scene->h,
		.ink = malloc(area * sizeof(Ink)), .cells = calloc(area, sizeof(Ink)),
		.cover = calloc(area, sizeof(float)),
		.change = calloc(((size_t)width + 2) * BAND, sizeof(float))};
	bool ready = b.ink && b.cells && b.cover && b.change, fades = false;
	for (int i = 0; i < scene->count; i++) fades |= scene->items[i].type == I_RADIAL;
	for (b.top = 0; ready && b.top < height; b.top += BAND) {
		b.rows = height - b.top < BAND ? height - b.top : BAND;
		draw_band(&b, scene);
		write_band(&b, pixels, fades);
	}
	free(b.ink);
	free(b.cells);
	free(b.cover);
	free(b.change);
	return ready;
}

/* Kinds that go by how many there are, and not by how large, need more or fewer. */
static Pattern with_count_for(Pattern p, int percent) {
	double more = 100.0 / percent;
	switch (p.kind) {
	case K_RAYS: case K_RINGS: case K_WAVES: case K_PEAKS: case K_STEPS: break;
	case K_CHEVRONS:
		if (p.variant == V_CLASSIC) return p;
		break;
	case K_BUBBLES: case K_BLOBS: case K_WASH: case K_CONFETTI: more *= more; break;
	default: return p;
	}
	p.count = (int)(p.count * more + 0.5);
	if (p.count < 2) p.count = 2;
	return p;
}

Pattern layout_of(const Pattern *pattern, int percent, int screen_w, int screen_h, double *w,
	double *h) {
	double scale = (screen_w < screen_h ? screen_w : screen_h) / 1080.0 * percent / 100;
	*w = screen_w / scale;
	*h = screen_h / scale;
	return percent == 100 ? *pattern : with_count_for(*pattern, percent);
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
