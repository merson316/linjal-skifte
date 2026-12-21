#include <stdlib.h>
#include <string.h>

#include "scene_parts.h"

/* Linjal's Dither: a soft picture (clouds, lit balls, ripples) in no more than its few colours, its
 * tones made by how many specks of the next colour lie among those of the last. */

#define MOST_SPECKS 36000
#define SIDE 128 /* of the noise that specks can go on by */

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double wrap(double x) { return fmod(fmod(x, 1) + 1, 1); }

/* --- When a speck goes on as the tone at its place rises --- */

/* An ordered square of thresholds, each twice as fine as the last. */
static int bayer(int side, int x, int y) {
	static const int add[2][2] = {{0, 2}, {3, 1}};
	if (side == 1) return 0;
	int half = side / 2;
	return bayer(half, x % half, y % half) * 4 + add[y / half][x / half];
}

typedef struct {
	double value;
	int place;
} Ranked;

static int by_value(const void *a, const void *b) {
	const Ranked *one = a, *other = b;
	if (one->value != other->value) return one->value < other->value ? -1 : 1;
	return one->place - other->place;
}

/* Noise less its own surroundings: evenly strewn, without the clumps that plain noise has. */
static double *even_noise(Maker *m) {
	Rng rng = rng_make((double)m->p->seed * 331 + 7);
	double *plain = arena_alloc(m->arena, SIDE * SIDE * sizeof(double));
	double *ranks = arena_alloc(m->arena, SIDE * SIDE * sizeof(double));
	Ranked *sharp = arena_alloc(m->arena, SIDE * SIDE * sizeof(Ranked));
	for (int i = 0; i < SIDE * SIDE; i++) plain[i] = rng_next(&rng);
	for (int i = 0; i < SIDE * SIDE; i++) {
		double around = 0;
		for (int dy = -1; dy <= 1; dy++)
			for (int dx = -1; dx <= 1; dx++)
				around += plain[(i / SIDE + dy + SIDE) % SIDE * SIDE + (i % SIDE + dx + SIDE) % SIDE];
		sharp[i] = (Ranked){plain[i] - around / 9, i};
	}
	qsort(sharp, SIDE * SIDE, sizeof *sharp, by_value);
	for (int i = 0; i < SIDE * SIDE; i++) ranks[sharp[i].place] = (i + 0.5) / (SIDE * SIDE);
	return ranks;
}

static double threshold(enum Method method, const double *noise, int column, int row) {
	switch (method) {
	case D_BAYER2:
	case D_BAYER4:
	case D_BAYER8: {
		int side = method == D_BAYER2 ? 2 : method == D_BAYER4 ? 4 : 8;
		return (bayer(side, column % side, row % side) + 0.5) / (side * side);
	}
	case D_DOTS: /* that grow from the middles of a grid laid at 45 degrees, as a printed screen's do */
		return clamp(0.5 - (cos((column + row) / 8.0 * TAU) + cos((column - row) / 8.0 * TAU)) / 4.2, 0.02, 0.98);
	case D_LINES: return ((const int[]){0, 2, 3, 1}[row % 4] + 0.5 + (column % 2 - 0.5) * 0.3) / 4;
	case D_CROSSHATCH: {
		/* One pen's lines, then the other's across them, then both again between, then the rest. */
		int one = (column + row) % 6, other = ((column - row) % 6 + 6) % 6;
		return (one == 0 ? 1.5 : other == 0 ? 4 : one == 3 ? 6.5 : other == 3 ? 9 : one % 2 == 0 ? 12 : 16) / 18;
	}
	default: return noise[row % SIDE * SIDE + column % SIDE];
	}
}

/* How a method passes a speck's error on: to which specks after it, and how much of it. */
typedef struct {
	int dx, dy;
	double share;
} Spread;
static const Spread SMOOTH[] = {{1, 0, 7 / 16.0}, {-1, 1, 3 / 16.0}, {0, 1, 5 / 16.0}, {1, 1, 1 / 16.0}};
/* Only three quarters is passed on, so lights and darks stay clean. */
static const Spread CRISP[] = {{1, 0, 0.125}, {2, 0, 0.125}, {-1, 1, 0.125}, {0, 1, 0.125}, {1, 1, 0.125}, {0, 2, 0.125}};

/* --- The picture --- */

typedef struct {
	double x, y, size;
} Ball; /* or a soft light */

typedef struct {
	const Pattern *p;
	Noise land, bent;
	int many, ball_count;
	Ball *balls;
	double light[3];
} Picture;

/* The land with its hills this far apart. */
static double hills(const Picture *of, double x, double y, double apart) {
	return noise_at(&of->land, x / apart * 100 + 5000, y / apart * 100 + 5000);
}

static Picture picture_make(Maker *m) {
	const Pattern *p = m->p;
	const Finish *f = &p->finish;
	Picture of = {.p = p, .many = p->count > 1 ? p->count : 1};
	double drift = f->field_shift - js_round(f->field_shift);
	of.land = noise_make(m->arena, p->seed + 47.0, 100, p->stray * 0.8);
	noise_drift(&of.land, drift, f->field_reach);
	of.bent = noise_make(m->arena, p->seed + 71.0, 100, 0.3);
	of.balls = arena_alloc(m->arena, (size_t)of.many * sizeof(Ball));
	Rng rng = rng_make((double)p->seed * 1543 + 9);
	if (p->variant == V_ORBS) {
		/* Each on a little round of its own. */
		for (int i = 0; i < of.many; i++) {
			double x = rng_next(&rng), y = rng_next(&rng), size = rng_next(&rng), turn = TAU * rng_next(&rng);
			double angle = turn + TAU * drift * (i % 2 ? -1 : 1), reach = 0.1 + f->field_reach * 0.5;
			of.balls[i] = (Ball){(x - 0.5) * 1.5 + reach * (cos(angle) - cos(turn)),
				(y - 0.5) * 0.95 + reach * (sin(angle) - sin(turn)), 0.1 + pow(size, 1.6) * 0.26};
		}
		of.ball_count = of.many;
	}
	if (p->variant == V_BALLS) {
		for (int tries = 0; of.ball_count < of.many && tries < of.many * 60; tries++) {
			Ball ball;
			ball.size = 0.4 * (0.45 + rng_next(&rng) * 0.75) / pow(sqrt(of.many), 0.85);
			ball.x = (rng_next(&rng) - 0.5) * 1.7;
			ball.y = (rng_next(&rng) - 0.5) * 0.95;
			bool clear = true;
			for (int i = 0; i < of.ball_count && clear; i++)
				clear = hypot(of.balls[i].x - ball.x, of.balls[i].y - ball.y) > of.balls[i].size + ball.size * 0.95;
			if (clear) of.balls[of.ball_count++] = ball;
		}
		double swirl = TAU * f->flow_shift;
		of.light[0] = cos(swirl - 2.3) * 0.75;
		of.light[1] = sin(swirl - 2.3) * 0.75;
		of.light[2] = 0.62;
	}
	return of;
}

/* How light the picture is at a place, about 0 to 1: from its middle, in shares of the shorter side,
 * already turned by the angle. */
static double picture_at(const Picture *of, double x, double y) {
	const double stray = of->p->stray, flow = of->p->finish.flow_shift, many = of->many;
	switch (of->p->variant) {
	case V_ORBS: {
		double sum = 0;
		for (int i = 0; i < of->ball_count; i++) {
			const Ball *b = &of->balls[i];
			sum += b->size * b->size / ((x - b->x) * (x - b->x) + (y - b->y) * (y - b->y) + 0.002);
		}
		return 1 - exp(-sum * 0.75) + (hills(of, x, y, 0.2) - 0.5) * stray * 0.35;
	}
	case V_BALLS:
		for (int i = 0; i < of->ball_count; i++) {
			const Ball *b = &of->balls[i];
			double u = (x - b->x) / b->size, v = (y - b->y) / b->size, flat = u * u + v * v;
			if (flat > 1) continue;
			double lit = u * of->light[0] + v * of->light[1] + sqrt(1 - flat) * of->light[2];
			/* A little light comes back round the dark side. */
			return clamp(lit, 0, 1) * 0.95 + 0.12 * flat * flat * flat + 0.05 +
				(hills(of, x, y, b->size * 0.5) - 0.5) * stray * 0.7;
		}
		return 0;
	case V_RIPPLES: {
		double far = hypot(x, y) + (hills(of, x, y, 0.5) - 0.5) * stray * 0.35;
		return (0.5 + 0.5 * cos(TAU * (far * many * 1.1 - flow))) * (1.05 - far * 0.45);
	}
	case V_SPIRAL: {
		double far = hypot(x, y), turn = atan2(y, x) / TAU, bend = log(far + 0.06) * 0.9 * (1 + stray);
		return (0.5 + 0.5 * cos(TAU * (turn * many + bend * many - flow))) * fmin(far * 5, 1);
	}
	case V_MARBLE: {
		double push_x = hills(of, x, y, 0.55) - 0.5, push_y = hills(of, x + 9, y + 4, 0.55) - 0.5;
		double vein = hills(of, x + push_x * 1.5, y + push_y * 1.5, 0.42);
		return 0.5 + 0.5 * sin(TAU * (vein * many * 0.8 + x * 0.35 - flow));
	}
	case V_RIDGES: {
		/* Peaks where the land crosses its middle height, as mountains seen from above. */
		double high = 1 - fabs(hills(of, x, y, 0.5) - 0.5) * 5.2;
		return high <= 0 ? 0 : pow(high, 1.4) * (0.45 + hills(of, x + 3, y - 6, 0.8));
	}
	case V_SWEEP: {
		/* There and back, so a turn of it has no seam. */
		double rough = (hills(of, x, y, 0.45) - 0.5) * stray * 0.7;
		return 1 - fabs(wrap(x * many * 0.28 + 0.25 + rough - flow) * 2 - 1);
	}
	case V_SEA:
		return 0.5 + 0.25 * sin(TAU * (x * many * 0.45 + flow)) +
			0.25 * sin(TAU * (y * many * 0.6 + sin(TAU * x * 0.7) * 0.35 * (0.4 + stray) - flow));
	default: return (hills(of, x, y, 0.55) - 0.5) * 2.1 + 0.5;
	}
}

/* --- Its specks --- */

typedef struct {
	const Maker *m;
	Picture picture;
	int columns, rows, *pushes;
	double cell, row_tall, side, c, s;
	Vec middle;
} Specks;

static double tone_at(const Specks *k, int column, int row) {
	const Dither *d = &k->m->p->dither;
	double x = ((column + 0.5 + k->pushes[row]) * k->cell - k->middle.x) / k->side;
	double y = ((row + 0.5) * k->row_tall - k->middle.y) / k->side;
	if (d->warp > 0) {
		double a = noise_at(&k->picture.bent, x * 260 + 900, y * 260 + 900);
		double b = noise_at(&k->picture.bent, x * 260 + 4000, y * 260 + 2000);
		x += (a - 0.5) * d->warp * 1.4;
		y += (b - 0.5) * d->warp * 1.4;
	}
	double raw = picture_at(&k->picture, x * k->c + y * k->s, y * k->c - x * k->s);
	double tone = clamp((raw - 0.5) * d->contrast + 0.5 + d->brightness, 0, 1);
	if (d->inverts) tone = 1 - tone;
	if (d->edge_fade > 0) {
		double u = (column + 0.5) / k->columns * 2 - 1, v = (row + 0.5) / k->rows * 2 - 1;
		double out = clamp((hypot(u, v) - (1.25 - d->edge_fade * 1.1)) / 0.65, 0, 1);
		tone *= 1 - out * out * (3 - 2 * out);
	}
	return tone;
}

void add_dither(Maker *m) {
	enum { FADES = 5 };
	const Pattern *p = m->p;
	const Dither *d = &p->dither;
	const int levels = mark_count(p), fades = d->shrink > 0 ? FADES : 1;
	Specks k = {.m = m, .picture = picture_make(m), .middle = center_at(m), .side = fmin(m->w, m->h) * d->scale};
	double wanted = fmax(fmax(p->size, sqrt(m->w * m->h / MOST_SPECKS)), 1);
	/* Whole specks across and down, square but for the hair that rows are apart to fill the box. */
	k.columns = (int)fmax(js_round(m->w / wanted), 1);
	k.cell = m->w / k.columns;
	k.rows = (int)fmax(js_round(m->h / k.cell), 1);
	k.row_tall = m->h / k.rows;
	double turn = (p->angle - 45) * TAU / 360;
	k.c = cos(turn);
	k.s = sin(turn);
	/* Rows in stretches of a few, some pushed aside. */
	k.pushes = arena_alloc(m->arena, ((size_t)k.rows + 9) * sizeof(int));
	Rng rng = rng_make((double)p->seed * 727 + 13);
	for (int row = 0; row < k.rows;) {
		int stretch = 1 + (int)(rng_next(&rng) * 9);
		double off = rng_next(&rng) < 0.45 ? rng_next(&rng) - 0.5 : 0;
		for (int i = 0; i < stretch; i++) k.pushes[row++] = (int)js_round(off * d->glitch * k.columns * 0.5);
	}
	const Spread *spread = d->method == D_SMOOTH ? SMOOTH : d->method == D_CRISP ? CRISP : NULL;
	int spreads = d->method == D_SMOOTH ? 4 : 6;
	double *errors = spread ? arena_alloc(m->arena, (size_t)k.columns * (k.rows + 2) * sizeof(double)) : NULL;
	const double *noise = d->method == D_NOISE ? even_noise(m) : NULL;
	/* The look of each speck, from 1: its colour, and how much it has shrunk. */
	uint8_t *looks = arena_alloc(m->arena, (size_t)k.columns * k.rows);
	int counts[MOST_COLORS * FADES + 1] = {0};
	for (int row = 0; row < k.rows; row++) {
		for (int column = 0; column < k.columns; column++) {
			double tone = tone_at(&k, column, row);
			int level;
			if (spread) {
				double sought = tone * levels + errors[row * k.columns + column] * d->strength;
				level = (int)clamp(js_round(sought), 0, levels);
				double left = clamp(sought - level, -1, 1);
				for (int i = 0; i < spreads; i++)
					if (column + spread[i].dx >= 0 && column + spread[i].dx < k.columns)
						errors[(row + spread[i].dy) * k.columns + column + spread[i].dx] += left * spread[i].share;
			} else {
				double at = threshold(d->method, noise, column, row);
				level = (int)clamp(floor(tone * levels + lerp(0.5, 1 - at, d->strength)), 0, levels);
				if (tone <= 0) level = 0; /* nothing at all where the picture is black */
			}
			if (!level) continue;
			int look = (level - 1) * fades + (int)fmin(floor(tone * fades), fades - 1) + 1;
			looks[row * k.columns + column] = (uint8_t)look;
			counts[look]++;
		}
	}
	add_backdrop(m);
	bool tight = p->mark == M_SQUARE && p->gap == 0 && d->shrink == 0;
	double overlap = tight ? fmin(k.cell * 0.06, 0.4) : 0;
	for (int look = 1; look <= levels * fades; look++) {
		if (!counts[look]) continue;
		int level = (look - 1) / fades, fade = (look - 1) % fades;
		double grown = fades > 1 ? lerp(1, 0.3 + 0.7 * fade / (fades - 1), d->shrink) : 1;
		/* The darker half has no light to give, and each colour's glow is by itself. */
		Layer *layer = add_layer(m);
		if (level >= levels / 2 && d->glow_strength > 0) {
			layer->glow_radius = d->glow_reach;
			layer->glow_strength = d->glow_strength;
		}
		Item *item = add_item(m, I_DOTS, mark_colors(p)[level]);
		item->mark = p->mark;
		/* Specks that touch lap a hair, so nothing shows between two colours. */
		item->size = fmax(fmax(k.cell, k.row_tall) * (1 - p->gap) * grown + overlap, 0.5);
		Vec *spots = arena_alloc(m->arena, (size_t)counts[look] * sizeof(Vec));
		for (int i = 0; i < k.columns * k.rows; i++)
			if (looks[i] == look)
				spots[item->spot_count++] = (Vec){(i % k.columns + 0.5) * k.cell, (i / k.columns + 0.5) * k.row_tall};
		item->spots = spots;
	}
}
