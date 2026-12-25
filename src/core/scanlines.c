#include <stdio.h>
#include <string.h>

#include "own.h"
#include "scanlines_parts.h"

/* Scanlines: an old tube screen seen from close by. What's on it is laid down as light (scanlines_pictures.c), rolled
 * over by bands and spoiled by faults here, and drawn in short upright strokes in level rows. A brighter one is longer
 * and wider, not only lighter; a dim one is a sliver. They're sorted by how bright they are into a few steps, since a
 * thousand of one size and colour are drawn as one. Linjal's patternScanlines.ts and screenStrokes.ts. */

enum {
	MOST_STROKES = 100000, /* lit or not: finer than that, the rows are taken larger */
	MOST_LIT = 105000,     /* pictures in colours of their own, one over another, are more than were counted on */
	MOST_LAID = 72,        /* how many times over everything on the screen is laid, ghosts and all */
	MOST_ACCENTS = 6,
	MOST_CELL_STROKES = MOST_OF_SCREEN * (MOST_ACCENTS + 1),
	FLICKERS = 24,         /* how many times static and flicker change in a turn */
	HALO_STEPS = 3
};
#define HAIR 1e-6

/* One of the strokes each cell has. */
typedef struct {
	int channel; /* of the light that it shows */
	Rgba color;
	double x, width, drop, strength;
	bool is_dark_unlit; /* it takes no part in the glow of a screen with nothing on it */
} CellStroke;

typedef struct {
	const Pattern *p;
	const Scanlines *s;
	const ScreenPicture *pictures;
	int picture_count;
	Rgba accents[MOST_ACCENTS]; /* colours of pictures, where strokes hang under one */
	int accent_count, own_count, stroke_count, channels; /* own ones are of one cell with no accents */
	CellStroke strokes[MOST_CELL_STROKES];
	double row, cell, x, y; /* in px, and where the first row starts */
	int cells;
	ScreenView view;
	double longest, shortest, thinnest;
} Screen;

/* A stroke that's lit: which lot it's in, and its middle in rows. */
typedef struct {
	Vec at;
	int lot;
} Lit;

static double thousandth(double x) { return js_round(x * 1000) / 1000; }
static bool same(Rgba a, Rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

/* --- Its strokes and their colours --- */

/* The strokes of a cell: somebody's own, or one of each colour, or two where one hangs under another. */
static int strokes_in(const Pattern *p, ScreenStroke out[MOST_OF_SCREEN]) {
	const Scanlines *s = &p->scanlines;
	if (s->stroke_count) {
		memcpy(out, s->strokes, sizeof s->strokes);
		return s->stroke_count;
	}
	const int own = p->color_count > 2 ? p->color_count - 1 : 1, most = s->is_over ? 2 : MOST_OF_SCREEN, count = own < most ? own : most;
	for (int i = 0; i < count; i++)
		/* Of three, the one in the middle is a little wider than those beside it. */
		out[i] = (ScreenStroke){.x = s->is_over ? 0.5 : thousandth((i + 0.5) / count), .strength = 1, .drop = thousandth(i * s->fringe_drop),
			.width = thousandth(s->is_over ? 0.72 + i * 0.04 : (count == 1 ? 0.62 : i % 3 == 1 ? 0.98 : 0.92) / count)};
	return count;
}

static void add_strokes(Screen *z) {
	const Pattern *p = z->p;
	ScreenStroke own[MOST_OF_SCREEN];
	const int count = z->own_count = strokes_in(p, own), others = p->color_count > 1 ? p->color_count - 1 : 1;
	/* The first on top, the rest hanging out under it: the last is the lowest, so it's drawn first. */
	const int lots = z->s->is_over ? z->accent_count + 1 : 1;
	z->stroke_count = count * lots;
	z->channels = z->s->is_over ? lots : count;
	for (int k = 0; k < lots; k++)
		for (int i = 0; i < count; i++) {
			const ScreenStroke *from = &own[i];
			const int color = 1 + i % others;
			CellStroke *to = &z->strokes[z->s->is_over ? k * count + count - 1 - i : i];
			*to = (CellStroke){.channel = z->s->is_over ? k : i, .x = from->x, .width = from->width * z->s->stroke_width,
				.drop = from->drop, .strength = from->strength, .is_dark_unlit = k > 0,
				.color = from->has_color ? from->color : p->colors[color < p->color_count ? color : 0]};
			if (k) to->color = i ? color_mix(z->accents[k - 1], p->colors[0], fmin(0.3 + i * 0.15, 0.8)) : z->accents[k - 1];
		}
}

static int last_ink(const ScreenPicture *picture) { return picture->ink_count ? picture->inks[picture->ink_count - 1] : 1; }

/* The colour a picture is in where strokes hang under one, if it isn't the main one. */
static bool accent_of(const Pattern *p, const ScreenPicture *picture, Rgba *color) {
	const int ink = last_ink(picture);
	if (picture->has_color) *color = picture->color;
	else if (ink > 1 && ink < p->color_count) *color = p->colors[ink];
	else return false;
	return true;
}

/* Which accent a colour is, from 1, or 0. */
static int accent_at(const Screen *z, Rgba color) {
	for (int i = 0; i < z->accent_count; i++)
		if (same(z->accents[i], color)) return i + 1;
	return 0;
}

static void add_accents(Screen *z) {
	Rgba color;
	for (int i = 0; i < z->picture_count && z->s->is_over; i++)
		if (accent_of(z->p, &z->pictures[i], &color) && !accent_at(z, color) && z->accent_count < MOST_ACCENTS)
			z->accents[z->accent_count++] = color;
}

/* Near enough to light. */
static void light_of(Rgba color, double out[3]) {
	const double parts[3] = {color.r / 255.0, color.g / 255.0, color.b / 255.0};
	for (int k = 0; k < 3; k++) out[k] = parts[k] * parts[k];
}

static double dot(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* How much of each stroke's light makes a colour: a dark one little of any. */
static void shares_of_color(const Screen *z, Rgba color, double *shares) {
	const int count = z->stroke_count;
	double wanted[3], parts[MOST_OF_SCREEN][3], most = 0, full = 0;
	light_of(color, wanted);
	for (int i = 0; i < count; i++) light_of(z->strokes[i].color, parts[i]), shares[i] = 0;
	for (int round = 0; round < 40; round++)
		for (int i = 0; i < count; i++) {
			double rest[3];
			for (int k = 0; k < 3; k++) {
				double sum = 0;
				for (int j = 0; j < count; j++) sum += j == i ? 0 : parts[j][k] * shares[j];
				rest[k] = wanted[k] - sum;
			}
			shares[i] = fmax(dot(rest, parts[i]) / fmax(dot(parts[i], parts[i]), 1e-6), 0);
		}
	for (int i = 0; i < count; i++) most = fmax(most, shares[i]);
	for (int i = 0; i < count; i++) shares[i] = most > 0 ? shares[i] / most : 1;
	/* How bright the strokes are in those shares, all lit, and how much of that the colour is. */
	for (int k = 0; k < 3; k++) {
		double sum = 0;
		for (int i = 0; i < count; i++) sum += parts[i][k] * shares[i];
		full = fmax(full, sum);
	}
	const double level = fmin(fmax(fmax(wanted[0], wanted[1]), wanted[2]) / fmax(full, 1e-6), 1);
	for (int i = 0; i < count; i++) shares[i] = js_round(sqrt(shares[i] * level) * 100) / 100;
}

/* What's left of a picture's light in a colour the pattern hasn't got, for each it's past the last. */
static double left_of(int ink, int most) { return ink > most ? pow(0.65, ink - most) : 1; }

/* How much of each channel of the light a picture is in. */
static void channels_lit(const Screen *z, const ScreenPicture *picture, double shares[MOST_OF_SCREEN]) {
	const int most = z->s->is_over ? z->p->color_count - 1 : z->channels;
	if (z->s->is_over) {
		Rgba color;
		const int own = accent_of(z->p, picture, &color) ? accent_at(z, color) : 0;
		for (int i = 0; i < z->channels; i++) shares[i] = 0;
		shares[own] = picture->has_color ? 1 : left_of(last_ink(picture), most);
	} else if (picture->has_color) {
		shares_of_color(z, picture->color, shares);
	} else {
		for (int i = 0; i < z->channels; i++) {
			shares[i] = !picture->ink_count;
			for (int k = 0; k < picture->ink_count; k++) {
				const int ink = picture->inks[k];
				if (ink > most || ink == i + 1) shares[i] = fmax(shares[i], left_of(ink, most));
			}
		}
	}
}

/* Whether strokes of a cell are so wide that they lie over each other, where their light has to add up. */
static bool are_crowded(const Screen *z) {
	for (int i = 0; i < z->stroke_count && !z->s->is_over; i++)
		for (int j = i + 1; j < z->stroke_count; j++) {
			const CellStroke *one = &z->strokes[i], *other = &z->strokes[j];
			const double apart = fabs(one->x - other->x);
			if (fmin(apart, 1 - apart) < (one->width + other->width) / 2 * 0.9) return true;
		}
	return false;
}

/* --- The light on it --- */

/* How large its rows and cells are, and where its first row is. */
static void lay_out(Screen *z, Arena *arena, double w, double h, double coarser) {
	const Scanlines *s = z->s;
	const double wide = fmax(w, 1), tall = fmax(h, 1), size = z->p->size;
	const double wanted = (wide / (size * s->cell_width) + 2) * (tall / size + 6) * z->own_count;
	/* In quarters, so cells a whole number of px wide are so still, and no broad stripes show. */
	const double larger = fmax(sqrt(wanted / MOST_STROKES), 1) * coarser, row = z->row = size * (ceil(larger * 4 - HAIR) / 4);
	const double cell = z->cell = row * s->cell_width;
	/* Laid out from the middle, a row or two past the edges, where fringes and longer strokes of rows outside still show. */
	const int rows = (int)ceil(tall / row / 2) * 2 + 2 + (s->stagger > 0 ? 2 : 0);
	const int cells = z->cells = (int)ceil(wide / cell / 2) * 2 + 2;
	z->x = (w - cells * cell) / 2, z->y = (h - rows * row) / 2;
	const double width = cells * s->cell_width;
	const bool is_fine = s->pixel_width < 0.5;
	const int pixels = is_fine ? cells * 2 : (int)fmax(js_round(cells / s->pixel_width), 1);
	z->view = (ScreenView){.rows = rows, .pixels = pixels, .width = width, .pixel = width / pixels, .is_fine = is_fine,
		.low = {-z->x / row, -z->y / row}, .high = {(w - z->x) / row, (h - z->y) / row},
		.covered = arena_alloc(arena, (size_t)pixels * sizeof(float))};
}

static void lay_all(const Screen *z, Arena *arena, float *const *light, double turn, Vec offset) {
	double shares[MOST_OF_SCREEN];
	for (int i = 0; i < z->picture_count; i++) {
		const ScreenPicture *picture = &z->pictures[i];
		channels_lit(z, picture, shares);
		lay_picture(arena, light, z->channels, &z->view, picture,
			(Laying){.turn = turn, .seed = z->p->seed * 31.0 + own_place(picture->id) * 7 + 5, .shares = shares, .offset = offset});
	}
}

/* Every picture, and what's left of where they were. */
static float **light_on(const Screen *z, Arena *arena) {
	const Scanlines *s = z->s;
	const double flow = z->p->finish.flow_shift;
	const size_t area = (size_t)z->view.rows * z->view.pixels;
	const int each = z->picture_count ? z->picture_count : 1, shown = MOST_LAID / each - 1;
	float **light = arena_alloc(arena, sizeof(float *[2 * MOST_OF_SCREEN])), **earlier = &light[MOST_OF_SCREEN];
	for (int k = 0; k < z->channels; k++) light[k] = arena_alloc(arena, area * sizeof(float));
	lay_all(z, arena, light, flow, (Vec){0, 0});
	for (int i = 0; i < s->ghost_count && i < shown; i++) {
		const ScreenGhost *ghost = &s->ghosts[i];
		for (int k = 0; k < z->channels; k++) {
			if (!earlier[k]) earlier[k] = arena_alloc(arena, area * sizeof(float));
			memset(earlier[k], 0, area * sizeof(float));
		}
		lay_all(z, arena, earlier, flow - ghost->lag, (Vec){ghost->x, ghost->y});
		for (int k = 0; k < z->channels; k++)
			for (size_t at = 0; at < area; at++) light[k][at] = (float)fmax(light[k][at], earlier[k][at] * ghost->strength);
	}
	if (z->view.is_fine || s->dither_strength <= 0) return light;
	/* Shading broken into whole pixels that are lit or not, as many of them as it was bright. */
	for (int k = 0; k < z->channels; k++)
		for (size_t at = 0; at < area; at++) {
			const float value = light[k][at];
			if (!(value > 0 && value < 1)) continue;
			const int row = (int)(at / z->view.pixels), i = (int)(at % z->view.pixels);
			light[k][at] = (float)between(value, value > (bayer(4, i % 4, row % 4) + 0.5) / 16, s->dither_strength);
		}
	return light;
}

/* --- What's done to it --- */

/* Where a thing that goes down the screen is, off it at both ends of its way. */
static double passing(double y, double height, double shift) { return turned(y + shift * (1 + height), 1 + height); }

static int flicker_of(const Scanlines *s) { return (int)floor(turned(s->flicker_shift, 1) * FLICKERS + HAIR); }

/* What the bands of light and the faults do to a row. */
typedef struct {
	double gain, lift, slide; /* how much brighter, what all of it gains, and how far to the right it's slid, in rows */
	unsigned lost; /* the strokes that don't come through */
} RowWay;

static RowWay way_of_row(const Screen *z, int row) {
	const Scanlines *s = z->s;
	const ScreenView *v = &z->view;
	const double tall = v->high.y - v->low.y, at = (row + 0.5 - v->low.y) / tall;
	RowWay way = {.gain = 1};
	char text[64];
	for (int i = 0; i < s->band_count; i++) {
		const ScreenBand *band = &s->bands[i];
		const double above = (passing(band->y, band->height, s->roll_shift * band->pace) - at) / band->height;
		/* A sharp lower edge with a long tail above it. */
		const double into = held(1 - above, 0, 1) * held(above * 14 + 0.5, 0, 1), much = into * into * band->strength;
		way.gain *= 1 + much * (much > 0 ? 0.9 : 1);
		way.lift += fmax(much, 0) * 0.2;
	}
	for (int i = 0; i < s->fault_count; i++) {
		const ScreenFault *fault = &s->faults[i];
		const double half = fault->height / 2, middle = passing(fault->y + half, fault->height, s->fault_shift * fault->pace) - half;
		const double off = fabs((at - middle) / half);
		if (off >= 1) continue;
		snprintf(text, sizeof text, "%s:%d:%u", fault->id, row - (int)js_round(middle * tall), (unsigned)z->p->seed);
		const double own = hash_unit(text) * 2 - 1, lean = (1 - off * off) * (1 - off * off);
		way.slide += fault->slide * (v->high.x - v->low.x) * between(lean, own * sqrt(1 - off), fault->tear);
		if (fault->lost_stroke > 0) way.lost |= 1u << ((int)fault->lost_stroke - 1);
	}
	if (s->flicker_strength > 0) {
		snprintf(text, sizeof text, "%d:%d:%u", row, flicker_of(s), (unsigned)z->p->seed);
		way.gain *= 1 - s->flicker_strength * 0.7 * hash_unit(text);
	}
	return way;
}

/* Reads a row of light anywhere along it, softened as a beam does that can't go on and off at once. Past an end it goes
 * on as it was. */
typedef struct {
	double *sums, half, pixel; /* all the light from the row's start to a pixel */
	int pixels;
} Reading;

static void read_row(Reading *r, const float *light, int row) {
	light += (size_t)row * r->pixels;
	for (int i = 0; i < r->pixels; i++) r->sums[i + 1] = r->sums[i] + light[i];
}

static double sum_to(const Reading *r, double at) {
	const double *sums = r->sums;
	if (at <= 0) return at * (sums[1] - sums[0]);
	if (at >= r->pixels) return sums[r->pixels] + (at - r->pixels) * (sums[r->pixels] - sums[r->pixels - 1]);
	const int i = (int)at;
	return sums[i] + (at - i) * (sums[i + 1] - sums[i]);
}

static double light_at(const Reading *r, double x) {
	const double at = x / r->pixel;
	if (r->half < 0.01) {
		const int i = (int)held(floor(at + HAIR), 0, r->pixels - 1);
		return r->sums[i + 1] - r->sums[i];
	}
	return (sum_to(r, at + r->half) - sum_to(r, at - r->half)) / (r->half * 2);
}

/* What becomes of a brightness: lifted or lowered, and its dark and light parted. */
static double tone_of(const Scanlines *s, double light) {
	const double hard = (s->contrast - 0.5) * 2, t = s->brightness == 0 ? light : pow(light, pow(2, -s->brightness * 1.4));
	return held(t + (t * t * (3 - 2 * t) - t) * (hard > 0 ? hard * 1.6 : hard), 0, 1);
}

/* How far out a place is, from 0 in the middle to 1 at the edge, to the fourth. */
static double far_out(double at, double low, double high) {
	const double u = (at - low) / (high - low) * 2 - 1, square = fmin(u * u, 1);
	return square * square;
}

/* The strokes that are lit: how many, of which no more than MOST_LIT are kept. */
static int light_strokes(const Screen *z, Arena *arena, float *const *light, Lit *lit) {
	const Scanlines *s = z->s;
	const ScreenView *v = &z->view;
	const double cell = s->cell_width, stagger = s->stagger / 2;
	const int steps = (int)s->light_steps;
	const bool staggered = stagger > 0.001;
	Reading here = {.half = fmax(s->softness * cell, 0) / 2 / v->pixel, .pixel = v->pixel, .pixels = v->pixels}, next = here;
	here.sums = arena_alloc(arena, (size_t)(v->pixels + 1) * sizeof(double));
	next.sums = arena_alloc(arena, (size_t)(v->pixels + 1) * sizeof(double));
	float *noise = NULL;
	if (s->noise_strength > 0) {
		const size_t area = (size_t)v->rows * z->cells;
		Rng rng = rng_make(z->p->seed * 977.0 + flicker_of(s) * 131 + 7);
		noise = arena_alloc(arena, area * sizeof(float));
		for (size_t i = 0; i < area; i++) noise[i] = (float)rng_next(&rng);
	}
	int count = 0;
	for (int row = 0; row < v->rows; row++) {
		const RowWay way = way_of_row(z, row);
		const double down = far_out(row + 0.5, v->low.y, v->high.y);
		for (int k = 0; k < z->stroke_count; k++) {
			const CellStroke *stroke = &z->strokes[k];
			const double least = stroke->is_dark_unlit ? 0 : s->screen_glow * 0.5 + way.lift;
			const double gain = (k < 32 && way.lost >> k & 1 ? 0 : way.gain) * stroke->strength;
			read_row(&here, light[stroke->channel], row);
			if (staggered) read_row(&next, light[stroke->channel], row + 1 < v->rows ? row + 1 : v->rows - 1);
			for (int i = 0; i < z->cells; i++) {
				const double x = (i + stroke->x) * cell, from = x - way.slide;
				const bool lower = staggered && i % 2;
				double bright = light_at(&here, from);
				if (lower) bright = between(bright, light_at(&next, from), stagger);
				bright = held(least + (1 - least) * bright, 0, 1);
				if (noise) {
					const double own = noise[(size_t)row * z->cells + i];
					bright += (own * own - bright * 0.6) * s->noise_strength;
				}
				/* The dark towards the edges. */
				if (s->edge_fade > 0)
					bright *= 1 - s->edge_fade * (1 - (1 - far_out((i + 0.5) / z->cells * v->width, v->low.x, v->high.x)) * (1 - down));
				bright = tone_of(s, held(bright * gain, 0, 1));
				if (bright < 0.02) continue;
				if (count < MOST_LIT)
					lit[count] = (Lit){{x, row + 0.5 + stroke->drop + (lower ? stagger : 0)}, k * steps + (int)held(floor(bright * steps + HAIR), 0, steps - 1)};
				count++;
			}
		}
	}
	return count;
}

/* --- Drawing them --- */

/* How bright a step is: the middle of what's sorted into it. */
static double light_of_step(const Scanlines *s, int step) { return (step + 0.5) / (s->light_steps - 0.5); }

/* How wide and long a lot's strokes are, in px. */
static Vec size_of_lot(const Screen *z, int lot) {
	const int steps = (int)z->s->light_steps;
	const double light = light_of_step(z->s, lot % steps);
	return (Vec){z->s->cell_width * z->strokes[lot / steps].width * between(z->thinnest, 1, light) * z->row,
		between(z->shortest, z->longest, light) * z->row};
}

/* What has to be laid over a colour, by adding light or by taking some away, to make another. */
static uint8_t laid_over(int from, int to, bool adds) {
	const double low = adds ? 255 - from : from, high = adds ? 255 - to : to, share = low < 1 ? 1 : held(high / low, 0, 1);
	return (uint8_t)js_round((adds ? 1 - share : share) * 255);
}

/* The colour of a layer of a lot's strokes, of so many: each a little smaller and lighter than the one under it. The
 * middle of the brightest is pale, and the ends are dark. */
static Rgba shade_of(const Screen *z, int lot, double inward, bool is_dark) {
	const int steps = (int)z->s->light_steps;
	const Rgba ground = z->p->colors[0], color = z->strokes[lot / steps].color;
	const double light = light_of_step(z->s, lot % steps);
	const Rgba full = color_mix(ground, color, held(0.06 + 1.15 * light, 0, 1));
	/* A dark colour has little light to turn pale by. */
	const int most = color.r > color.g ? color.r : color.g;
	const double lit = is_dark ? (most > color.b ? most : color.b) / 255.0 : 1;
	const Rgba bare = is_dark ? (Rgba){255, 255, 255, 255} : (Rgba){0, 0, 0, 255};
	const Rgba pale = color_mix(full, bare, z->s->heat * 0.6 * lit * light * light);
	const Rgba outer = color_mix(ground, full, 1 - z->s->tip_fade * 0.8 * ((1 - inward) * (1 - inward)));
	return color_mix(outer, pale, pow(inward, 1.5));
}

static void add_strokes_of(Maker *m, Rgba color, enum Blend blend, Vec size, const Vec *spots, int count) {
	if (!count) return;
	Item *item = add_item(m, I_DOTS, color);
	const double width = thousandth(size.x), length = thousandth(size.y);
	item->mark = M_PILL;
	item->blend = blend;
	item->size = held(width, 0.5, 200);
	item->stretch = held(length / fmax(width, 0.5), 0.1, 400);
	item->spots = spots;
	item->spot_count = count;
}

/* The lot's strokes where they are in the box, at `to`: how many of them show. */
static int place_strokes(const Screen *z, const Maker *m, const Lit *lit, int count, Vec size, Vec *to) {
	const double bulge = z->s->bulge * 0.1, mid_x = m->w / 2, mid_y = m->h / 2;
	int n = 0;
	for (int i = 0; i < count; i++) {
		double x = z->x + lit[i].at.x * z->row, y = z->y + lit[i].at.y * z->row;
		if (bulge > 0) {
			const double u = (x - mid_x) / mid_x, v = (y - mid_y) / mid_y;
			x = mid_x + (x - mid_x) * (1 - bulge * v * v);
			y = mid_y + (y - mid_y) * (1 - bulge * u * u);
		}
		if (x > -size.x && x < m->w + size.x && y > -size.y && y < m->h + size.y) to[n++] = (Vec){thousandth(x), thousandth(y)};
	}
	return n;
}

/* Each lot's strokes in its layers, the widest first, so their ends and sides fade; then the halos of the bright ones. */
static void draw_strokes(Maker *m, const Screen *z, const Lit *lit, int count) {
	const Scanlines *s = z->s;
	const Rgba ground = z->p->colors[0];
	const bool is_dark = ground.r * 0.3 + ground.g * 0.59 + ground.b * 0.11 < 140;
	const enum Blend mixed = is_dark ? BLEND_SCREEN : BLEND_MULTIPLY, blend = are_crowded(z) ? mixed : BLEND_OVER;
	const int steps = (int)s->light_steps, lots = z->stroke_count * steps;
	/* A lot's strokes one after the other, and the lots in their order, so those of steps side by side are too. */
	int *starts = arena_alloc(m->arena, (size_t)(lots + 1) * sizeof(int)), *shown = arena_alloc(m->arena, (size_t)(lots + 1) * sizeof(int));
	Lit *sorted = arena_alloc(m->arena, (size_t)(count + 1) * sizeof(Lit));
	Vec *spots = arena_alloc(m->arena, (size_t)(count + 1) * sizeof(Vec));
	for (int i = 0; i < count; i++) starts[lit[i].lot + 1]++;
	for (int i = 0; i < lots; i++) starts[i + 1] += starts[i];
	for (int i = 0; i < count; i++) sorted[starts[lit[i].lot]++] = lit[i];
	for (int i = 0, from = 0; i < lots; from = starts[i++])
		shown[i + 1] = shown[i] + place_strokes(z, m, &sorted[from], starts[i] - from, size_of_lot(z, i), &spots[shown[i]]);

	double widest = 0;
	for (int i = 0; i < z->stroke_count; i++) widest = fmax(widest, z->strokes[i].width);
	widest = widest * s->cell_width * z->row;
	const int layers = widest >= 9 ? 3 : widest >= 4 ? 2 : 1;
	for (int layer = 0; layer < layers; layer++)
		for (int i = 0; i < lots; i++) {
			/* 0 is the outermost, 1 the innermost; a stroke too small for layers is one between them. */
			const double inward = layers == 1 ? 0.8 : layer / (layers - 1.0), of = layers == 1 ? 1 : 1 - 0.42 * inward * s->tip_fade;
			Rgba color = shade_of(z, i, inward, is_dark);
			const Rgba under = layer ? shade_of(z, i, (layer - 1) / (layers - 1.0), is_dark) : ground;
			if (blend != BLEND_OVER)
				color = (Rgba){laid_over(under.r, color.r, is_dark), laid_over(under.g, color.g, is_dark), laid_over(under.b, color.b, is_dark), 255};
			const Vec size = size_of_lot(z, i);
			add_strokes_of(m, color, blend, (Vec){size.x * of, size.y * of}, &spots[shown[i]], shown[i + 1] - shown[i]);
		}

	/* Strokes side by side are a third of the light each, so from afar it's the halo that makes them add up: the smaller
	 * they are, the more of it. Large ones stay pure. */
	const double row = z->row;
	const double halo = s->halo * (s->is_over ? 0.7 * held((row - 22) / 14, 0, 1) : between(2, 0.45, held((row - 20) / 90, 0, 1)));
	if (halo <= 0) return;
	for (int k = 0; k < z->stroke_count; k++)
		for (int level = 0; level < HALO_STEPS; level++) {
			const double bright = between(0.3, 1, (level + 1.0) / HALO_STEPS);
			int from = 0, to;
			while (from < steps && light_of_step(s, from) <= bright - 0.7 / HALO_STEPS) from++;
			for (to = from; to < steps && light_of_step(s, to) <= bright + 1e-9;) to++;
			from = shown[k * steps + from], to = shown[k * steps + to];
			const Rgba bare = is_dark ? (Rgba){0, 0, 0, 255} : (Rgba){255, 255, 255, 255};
			add_strokes_of(m, color_mix(bare, z->strokes[k].color, held(halo * (is_dark ? 1 : 0.6) * bright, 0, 1)), mixed,
				(Vec){s->cell_width * row * 1.15, z->longest * row * 1.1}, &spots[from], to - from);
		}
}

void add_scanlines(Maker *m) {
	Screen *z = arena_alloc(m->arena, sizeof *z);
	const Scanlines *s = z->s = &m->p->scanlines;
	z->p = m->p;
	add_backdrop(m);
	if (s->deals_pictures) {
		ScreenPicture *dealt = arena_alloc(m->arena, MOST_DEALT * sizeof *dealt);
		z->picture_count = scanlines_deal(m->p, dealt);
		z->pictures = dealt;
	} else {
		z->picture_count = s->picture_count;
		z->pictures = s->pictures;
	}
	add_accents(z);
	add_strokes(z);
	/* One that hangs out under another shows best where the other stops short of the next row. */
	z->thinnest = between(1, 0.3, s->swell);
	z->longest = (s->is_over ? 0.86 : 1.04) * s->stroke_length;
	z->shortest = z->longest * z->thinnest;
	Lit *lit = arena_alloc(m->arena, MOST_LIT * sizeof *lit);
	double coarser = 1;
	int count;
	for (;;) {
		/* What a try takes is let go of with it. */
		Arena *arena = arena_new();
		lay_out(z, arena, m->w, m->h, coarser);
		count = light_strokes(z, arena, light_on(z, arena), lit);
		arena_free(arena);
		if (count <= MOST_LIT) break;
		coarser *= fmax(sqrt(count / (double)MOST_STROKES), 1.1);
	}
	draw_strokes(m, z, lit, count);
}
