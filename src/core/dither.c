#include <stdlib.h>
#include <string.h>

#include "scene_parts.h"

/* Linjal's Dither: a soft picture (clouds, lit balls, ripples) in no more than its few colours, its
 * tones made by how many specks of the next colour lie among those of the last. */

#define MOST_SPECKS 36000
#define MOST_MARKS 5000  /* of the larger ones: past those they're drawn larger still */
#define MOST_SMALL 24000 /* of the smallest squares, few of them drawn */
#define SIDE 128 /* of the noise that specks can go on by */

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double wrap(double x) { return fmod(fmod(x, 1) + 1, 1); }

/* --- When a speck goes on as the tone at its place rises --- */

int bayer(int side, int x, int y) {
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
static double *even_noise(Arena *arena, double seed) {
	Rng rng = rng_make(seed * 331 + 7);
	double *plain = arena_alloc(arena, SIDE * SIDE * sizeof(double));
	double *ranks = arena_alloc(arena, SIDE * SIDE * sizeof(double));
	Ranked *sharp = arena_alloc(arena, SIDE * SIDE * sizeof(Ranked));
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

uint8_t *dithered(Arena *arena, const Dithering *as, int columns, int rows, const double *tones) {
	const int spreads = as->method == D_SMOOTH ? 4 : 6;
	const Spread *spread = as->method == D_SMOOTH ? SMOOTH : as->method == D_CRISP ? CRISP : NULL;
	double *errors = spread ? arena_alloc(arena, (size_t)columns * (size_t)(rows + 2) * sizeof *errors) : NULL;
	const double *noise = as->method == D_NOISE ? even_noise(arena, as->seed) : NULL;
	uint8_t *made = arena_alloc(arena, (size_t)columns * rows);
	for (int at = 0; at < columns * rows; at++) {
		const int row = at / columns, column = at % columns;
		int level;
		if (spread) {
			double sought = tones[at] * as->levels + errors[at] * as->strength;
			level = (int)clamp(js_round(sought), 0, as->levels);
			double left = clamp(sought - level, -1, 1);
			for (int i = 0; i < spreads; i++)
				if (column + spread[i].dx >= 0 && column + spread[i].dx < columns)
					errors[at + spread[i].dy * columns + spread[i].dx] += left * spread[i].share;
		} else {
			double from = threshold(as->method, noise, column, row);
			level = (int)clamp(floor(tones[at] * as->levels + lerp(0.5, 1 - from, as->strength)), 0, as->levels);
			if (tones[at] <= 0) level = 0; /* nothing at all where the picture is black */
		}
		made[at] = (uint8_t)level;
	}
	return made;
}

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

/* --- What it's drawn with --- */

typedef struct {
	Maker *m;
	Picture picture;
	int levels;
	double side, c, s;
	Vec middle;
} Drawn;

/* How light it is at a place in shares of the box, or `aside` px from there. */
static double tone_at(const Drawn *k, double across, double down, double aside) {
	const Dither *d = &k->m->p->dither;
	double x = (across * k->m->w + aside - k->middle.x) / k->side, y = (down * k->m->h - k->middle.y) / k->side;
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
		double out = clamp((hypot(across * 2 - 1, down * 2 - 1) - (1.25 - d->edge_fade * 1.1)) / 0.65, 0, 1);
		tone *= 1 - out * out * (3 - 2 * out);
	}
	return tone;
}

static double *numbers(const Drawn *k, int count) { return arena_alloc(k->m->arena, (size_t)count * sizeof(double)); }

/* Rows in stretches of a few, some pushed aside: how far each is, as a share of the width. */
static double *pushes_of(const Drawn *k, int rows) {
	double *pushes = numbers(k, rows + 9);
	Rng rng = rng_make((double)k->m->p->seed * 727 + 13);
	for (int row = 0; row < rows;) {
		int stretch = 1 + (int)(rng_next(&rng) * 9);
		double off = rng_next(&rng) < 0.45 ? rng_next(&rng) - 0.5 : 0;
		for (int i = 0; i < stretch; i++) pushes[row++] = off * k->m->p->dither.glitch * 0.5;
	}
	return pushes;
}

/* What comes next is in a colour, counted from 1. The darker half has no light to give, and each colour's glow is by itself. */
static Item *add_level(const Drawn *k, enum ItemType type, int level) {
	const Dither *d = &k->m->p->dither;
	Layer *layer = add_layer(k->m);
	if (level > k->levels / 2 && d->glow_strength > 0) {
		layer->glow_radius = d->glow_reach;
		layer->glow_strength = d->glow_strength;
	}
	return add_item(k->m, type, mark_colors(k->m->p)[level - 1]);
}

/* Many marks of one outline, those of a colour and a size together. */
typedef struct {
	int level, count, at;
	double size, key; /* to a hundredth */
} Lot;
typedef struct {
	const Drawn *k;
	enum Mark mark;
	Lot *lots;
	Vec *spots; /* of all of them, in the order they were found */
	int *lot_of;
	int lot_count, count, room;
} Dots;

enum { MOST_DOT_LOTS = MOST_COLORS * 48 };

static Dots dots_new(const Drawn *k, enum Mark mark, int room) {
	Arena *arena = k->m->arena;
	return (Dots){.k = k, .mark = mark, .room = room, .lots = arena_alloc(arena, MOST_DOT_LOTS * sizeof(Lot)),
		.spots = arena_alloc(arena, ((size_t)room + 1) * sizeof(Vec)), .lot_of = arena_alloc(arena, ((size_t)room + 1) * sizeof(int))};
}

static void dots_add(Dots *dots, int level, double size, Vec at) {
	double key = js_round(size * 100);
	int lot = 0;
	while (lot < dots->lot_count && (dots->lots[lot].level != level || dots->lots[lot].key != key)) lot++;
	if (dots->count == dots->room || lot == MOST_DOT_LOTS) return;
	if (lot == dots->lot_count) dots->lots[dots->lot_count++] = (Lot){.level = level, .size = size, .key = key};
	dots->lots[lot].count++;
	dots->spots[dots->count] = at;
	dots->lot_of[dots->count++] = lot;
}

/* The darker colours first, and of each the smaller. */
static void dots_draw(Dots *dots) {
	for (int done = 0; done < dots->lot_count; done++) {
		int next = -1;
		for (int i = 0; i < dots->lot_count; i++) {
			const Lot *one = &dots->lots[i], *best = &dots->lots[next < 0 ? i : next];
			if (one->count && (next < 0 || one->level < best->level || (one->level == best->level && one->size < best->size))) next = i;
		}
		Lot *lot = &dots->lots[next];
		Item *item = add_level(dots->k, I_DOTS, lot->level);
		item->mark = dots->mark;
		item->size = fmax(lot->size, 0.5);
		Vec *spots = arena_alloc(dots->k->m->arena, (size_t)lot->count * sizeof(Vec));
		for (int i = 0; i < dots->count; i++)
			if (dots->lot_of[i] == next) spots[item->spot_count++] = dots->spots[i];
		item->spots = spots;
		lot->count = 0;
	}
}

/* Whole marks across and down the box, about as large as wanted. */
typedef struct {
	int columns, rows;
	double wide, tall;
} Grid;
static Grid grid_of(const Maker *m, double wide, double tall, int most) {
	double grown = fmax(sqrt(m->w * m->h / most / (wide * tall)), 1);
	int columns = (int)fmax(js_round(m->w / (wide * grown)), 1);
	int rows = (int)fmax(js_round(m->h / (m->w / columns * (tall / wide))), 1);
	return (Grid){columns, rows, m->w / columns, m->h / rows};
}

/* How a mark's size follows the picture, in so few steps that marks alike go together. */
static double shrunk(double tone, double shrink) { return shrink > 0 ? lerp(1, 0.3 + 0.7 * (fmin(floor(tone * 5), 4) / 4), shrink) : 1; }

static void add_specks(const Drawn *k) {
	const Pattern *p = k->m->p;
	double wanted = fmax(fmax(p->size, sqrt(k->m->w * k->m->h / MOST_SPECKS)), 1);
	/* Whole specks across and down, square but for the hair that rows are apart to fill the box. */
	const int columns = (int)fmax(js_round(k->m->w / wanted), 1);
	const double cell = k->m->w / columns;
	const int rows = (int)fmax(js_round(k->m->h / cell), 1);
	const double row_tall = k->m->h / rows, *pushes = pushes_of(k, rows);
	double *tones = numbers(k, columns * rows);
	for (int i = 0; i < columns * rows; i++)
		tones[i] = tone_at(k, (i % columns + 0.5) / columns, (i / columns + 0.5) / rows, js_round(pushes[i / columns] * columns) * cell);
	const uint8_t *levels = dithered(k->m->arena, &(Dithering){k->m->p->dither.method, k->levels, k->m->p->seed, k->m->p->dither.strength}, columns, rows, tones);
	/* Specks that touch lap a hair, so nothing shows between two colours. */
	bool tight = p->mark == M_SQUARE && p->gap == 0 && p->dither.shrink == 0;
	double overlap = tight ? fmin(cell * 0.06, 0.4) : 0;
	Dots dots = dots_new(k, p->mark, columns * rows);
	for (int i = 0; i < columns * rows; i++)
		if (levels[i])
			dots_add(&dots, levels[i], fmax(cell, row_tall) * (1 - p->gap) * shrunk(tones[i], p->dither.shrink) + overlap,
				(Vec){(i % columns + 0.5) * cell, (i / columns + 0.5) * row_tall});
	dots_draw(&dots);
}

/* Rows of dashes, each as long as it's light where it lies: a speck in the dark, all but a line in the light. */
static void add_dashes(const Drawn *k) {
	const Pattern *p = k->m->p;
	const Grid g = grid_of(k->m, p->size * 5, p->size * 2, MOST_MARKS);
	const double thick = g.tall * 0.7 * (1 - p->gap), *pushes = pushes_of(k, g.rows), longest = fmax(g.wide - thick * 0.18, thick);
	const int most = (g.columns + 1) * g.rows;
	Dots dots = dots_new(k, M_CIRCLE, most);
	Vec *ends = arena_alloc(k->m->arena, (size_t)most * 2 * sizeof(Vec));
	uint8_t *levels = arena_alloc(k->m->arena, (size_t)most);
	int count = 0;
	for (int row = 0; row < g.rows; row++) {
		/* Every other row lies over the last one's gaps, as bricks do; one more reaches in from the side. */
		const bool aside = row % 2;
		for (int column = aside ? -1 : 0; column < g.columns; column++) {
			double across = (column + (aside ? 1 : 0.5)) / g.columns, tone = tone_at(k, across, (row + 0.5) / g.rows, pushes[row] * k->m->w);
			double length = longest * tone;
			if (length < thick * 0.16) continue;
			/* Not broken up: flat steps, the ground's only where it's all but dark. */
			int level = (int)fmin(floor(tone * k->levels), k->levels - 1) + 1;
			Vec at = {across * k->m->w, (row + 0.5) * g.tall};
			if (length <= thick) {
				/* Smaller than its line is wide it's a dot, in few sizes. */
				dots_add(&dots, level, thick * ceil(length / thick * 6) / 6, at);
				continue;
			}
			double half = (length - thick) / 2;
			ends[count * 2] = (Vec){at.x - half, at.y};
			ends[count * 2 + 1] = (Vec){at.x + half, at.y};
			levels[count++] = (uint8_t)level;
		}
	}
	dots_draw(&dots);
	for (int level = 1; level <= k->levels; level++) {
		Chain *chains = arena_alloc(k->m->arena, ((size_t)count + 1) * sizeof(Chain));
		int mine = 0;
		for (int i = 0; i < count; i++)
			if (levels[i] == level) chains[mine++] = (Chain){.p = &ends[i * 2], .n = 2};
		if (!mine) continue;
		Item *line = add_level(k, I_LINE, level);
		line->chains = chains;
		line->chain_count = mine;
		line->width = thick;
		line->cap = CAP_ROUND;
	}
}

/* Squares that split into four, and those again, where the picture changes: large where it's even, fine along its edges. */
typedef struct {
	const Drawn *k;
	Grid g;
	const double *tones, *chances;
	Dots dots;
} Splitting;

static void lay_square(Splitting *s, int left, int top, int side) {
	const Pattern *p = s->k->m->p;
	const Dither *d = &p->dither;
	const Grid *g = &s->g;
	if (left >= g->columns || top >= g->rows) return;
	const double chance = s->chances[top * g->columns + left], strewn = d->strength * 0.22;
	const int levels = s->k->levels;
	const bool whole = left + side <= g->columns && top + side <= g->rows;
	double low = 1, high = 0, sum = 0;
	for (int row = top; whole && row < top + side; row++)
		for (int column = left; column < left + side; column++) {
			double tone = s->tones[row * g->columns + column];
			low = fmin(low, tone);
			high = fmax(high, tone);
			sum += tone;
		}
	/* Where two colours meet it goes on splitting, as far from there as they're strewn among each other. */
	bool mixed = js_round(low * levels - strewn) != js_round(high * levels + strewn);
	if (!whole || (side > 1 && mixed && chance > 0.1)) {
		int half = side / 2;
		for (int i = 0; i < 4; i++) lay_square(s, left + i % 2 * half, top + i / 2 * half, half);
		return;
	}
	double tone = sum / (side * side);
	/* Fine ones are strewn between two colours, as specks are; a large one takes the nearer. */
	double stray = d->strength * (chance - 0.5) * 0.9 / side;
	int level = tone <= 0 ? 0 : (int)js_round(tone * levels + stray);
	if (level <= 0) return;
	/* There's always a hairline between them, or nobody would see how they split. */
	double across = fmax(g->wide, g->tall) * (side - fmax(p->gap, 0.08));
	dots_add(&s->dots, level < levels ? level : levels, across * shrunk(tone, d->shrink),
		(Vec){(left + side / 2.0) * g->wide, (top + side / 2.0) * g->tall});
}

static void add_split_squares(const Drawn *k) {
	enum { LARGEST = 8 }; /* in the smallest ones along a side */
	const Pattern *p = k->m->p;
	const Grid g = grid_of(k->m, p->size, p->size, MOST_SMALL);
	const int count = g.columns * g.rows;
	double *tones = numbers(k, count), *chances = numbers(k, count);
	Rng rng = rng_make((double)p->seed * 577 + 3);
	for (int i = 0; i < count; i++) {
		tones[i] = tone_at(k, (i % g.columns + 0.5) / g.columns, (i / g.columns + 0.5) / g.rows, 0);
		chances[i] = rng_next(&rng);
	}
	Splitting s = {k, g, tones, chances, dots_new(k, M_SQUARE, count)};
	for (int top = 0; top < g.rows; top += LARGEST)
		for (int left = 0; left < g.columns; left += LARGEST) lay_square(&s, left, top, LARGEST);
	dots_draw(&s.dots);
}

/* Squares halved from corner to corner, each half a colour of its own. */
static void add_halves(const Drawn *k) {
	const Pattern *p = k->m->p;
	const Grid g = grid_of(k->m, p->size * 3, p->size * 3, MOST_MARKS);
	const int count = g.columns * g.rows;
	const double *pushes = pushes_of(k, g.rows);
	bool *falls = arena_alloc(k->m->arena, (size_t)count * sizeof(bool));
	double *tones = numbers(k, count * 2);
	Rng rng = rng_make((double)p->seed * 743 + 11);
	for (int i = 0; i < count; i++) falls[i] = rng_next(&rng) < 0.5;
	/* The halves of a row one after the other: the left one, then the right. */
	for (int i = 0; i < count * 2; i++) {
		const int row = i / 2 / g.columns, column = i / 2 % g.columns, half = i % 2;
		tones[i] = tone_at(k, (column + (half ? 2 / 3.0 : 1 / 3.0)) / g.columns, (row + (falls[i / 2] == !half ? 2 / 3.0 : 1 / 3.0)) / g.rows,
			pushes[row] * k->m->w);
	}
	const uint8_t *levels = dithered(k->m->arena, &(Dithering){k->m->p->dither.method, k->levels, k->m->p->seed, k->m->p->dither.strength}, g.columns * 2, g.rows, tones);
	Dots dots = dots_new(k, M_SQUARE, count);
	Polys halves[MOST_COLORS] = {{0}};
	const bool tight = p->gap == 0 && p->dither.shrink == 0;
	for (int i = 0; i < count; i++) {
		const int left = levels[i * 2], right = levels[i * 2 + 1], lower = left < right ? left : right;
		const double share = (1 - p->gap) * shrunk((tones[i * 2] + tones[i * 2 + 1]) / 2, p->dither.shrink);
		const Vec at = {(i % g.columns + 0.5) * g.wide, (i / g.columns + 0.5) * g.tall};
		/* The whole square in the lower colour, and the half of the higher one on it: no seam between. */
		if (lower) dots_add(&dots, lower, fmax(g.wide, g.tall) * share + (tight ? fmin(g.wide * 0.04, 1) : 0), at);
		if (left == right) continue;
		/* A hair past its square, so nothing shows between halves of one colour. */
		const double lap = tight ? fmin(g.wide * 0.02, 0.5) : 0, dx = g.wide * share / 2 + lap, dy = g.tall * share / 2 + lap;
		/* All the same way round, or those that lap would take from each other. */
		const int side = left > right ? -1 : 1;
		const double way = falls[i] ? -side : side, down = -side * dy;
		polys_add(k->m->arena, &halves[(left > right ? left : right) - 1], (Vec[]){{at.x - way * dx, at.y - down}, {at.x + way * dx, at.y + down},
			{at.x + side * dx, falls[i] == (side == 1) ? at.y - dy : at.y + dy}}, 3);
	}
	dots_draw(&dots);
	for (int i = 0; i < k->levels; i++)
		if (halves[i].n) add_level(k, I_FILL, i + 1)->shape = halves[i];
}

void add_dither(Maker *m) {
	const Pattern *p = m->p;
	double turn = (p->angle - 45) * TAU / 360;
	const Drawn k = {.m = m, .picture = picture_make(m), .levels = mark_count(p), .side = fmin(m->w, m->h) * p->dither.scale, .c = cos(turn),
		.s = sin(turn), .middle = center_at(m)};
	add_backdrop(m);
	if (p->mark == M_DASH) add_dashes(&k);
	else if (p->mark == M_SPLIT) add_split_squares(&k);
	else if (p->mark == M_HALF) add_halves(&k);
	else add_specks(&k);
}
