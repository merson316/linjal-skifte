#include "scene_parts.h"

/* Linjal's Growth: a gradient that grew. Every cell takes its colour from the one it grew out of, over it, beside it or at a
 * slant, and which of those goes by the bed it lies in, so a bed is a flat slab of what reached its edge. Here and there a cell
 * begins with a colour of its own instead, which the cells after it take over: a rod, as long as its bed. */

enum Way { ON, RIGHT, LEFT, SLANT_RIGHT, SLANT_LEFT, SOFT };
enum { MOST_BEDS = 700 };

typedef struct {
	double x, y, width, height; /* in shares of the grid */
	double lively;              /* how many rods it has, beside the others */
	double off;                 /* how far its colour is from the gradient where it begins, from -1 to 1 */
	double age;
	uint8_t way;
} Bed;

static double lerp(double a, double b, double t) { return a + (b - a) * t; }

/* From 0 to 1 for a place, the same every time. */
static double throw_at(int x, int y, uint32_t seed) {
	uint32_t h = ((uint32_t)x + 0x9e37u) * 0x85ebca6bu ^ ((uint32_t)y + 0x79b9u) * 0xc2b2ae35u ^ seed;
	h = (h ^ h >> 15) * 0x2c1b3c6du;
	h = (h ^ h >> 12) * 0x297a2d39u;
	return (h ^ h >> 15) / 4294967296.0;
}

/* The ground first, then beds, those later over the earlier: large ones and fine ones between. */
static Bed *beds_of(Maker *m, double wide, int *count) {
	const Pattern *p = m->p;
	const Growth *g = &p->growth;
	/* How much of the picture each style's beds give to each way, in hundredths: on, aside, at a slant and soft. */
	static const uint8_t WAYS[GROWTH_STYLES][4] = {{36, 20, 36, 8}, {86, 5, 5, 4}, {16, 74, 6, 4}, {14, 4, 80, 2}, {62, 38, 0, 0}, {20, 10, 20, 50}};
	static const uint8_t GROUND[GROWTH_STYLES] = {ON, ON, RIGHT, SLANT_RIGHT, ON, SOFT};
	double shares[4], all = 0;
	for (int i = 0; i < 4; i++) shares[i] = WAYS[p->variant][i] / 100.0;
	shares[1] = shares[1] * g->aside_share * 2;
	shares[2] = shares[2] * g->slant_share * 2;
	for (int i = 0; i < 4; i++) all += shares[i];
	Rng rng = rng_make((double)p->seed * 7919 + 17);
	double reach = lerp(0.05, 0.62, g->bed_size);
	*count = (int)js_round(lerp(24, MOST_BEDS, pow(g->fine_beds, 1.6)));
	Bed *beds = arena_alloc(m->arena, (size_t)(*count + 1) * sizeof *beds);
	beds[0] = (Bed){.lively = 0.4, .way = GROUND[p->variant]};
	for (int i = 0; i < *count; i++) {
		double t[8];
		for (int k = 0; k < 8; k++) t[k] = rng_next(&rng);
		double large = fmax((1 - i / 40.0) * 0.9, 0) + 0.32 * pow(t[0], 5);
		double width = (0.012 + reach * large * (0.55 + 0.9 * t[1])) / wide, height = 0.012 + reach * large * (0.3 + 1.1 * t[2]) * 0.8;
		double left = t[5] * all;
		int at = 0;
		while (at < 4 && (left -= shares[at]) >= 0) at++;
		beds[i + 1] = (Bed){t[3] * (1 + width) - width, t[4] * (1 + height) - height, width, height,
			.lively = t[2] < g->calm_share ? 0 : pow((t[2] - g->calm_share) / (1.001 - g->calm_share), 1.5) * 2.6,
			.off = (t[7] * 2 - 1) * fabs(t[7] * 2 - 1) * g->bed_stray * 0.5, .age = floor(throw_at(i, 5, p->seed) * 97),
			.way = at == 1 ? (t[6] < 0.7 ? RIGHT : LEFT) : at == 2 ? (t[6] < 0.5 ? SLANT_RIGHT : SLANT_LEFT) : at == 3 ? SOFT : ON};
	}
	return beds;
}

/* A picture so many cells wide and deep, from its first row on. */
typedef struct {
	const Growth *g;
	int across, along, wide;
	const Bed *beds;
	uint16_t *bed; /* which one each cell lies in */
	float *tone;   /* how far along the colours it is, from 0 to 1 */
	float *age;    /* how many cells back the one lies that it took its colour from in the first place */
	double tilt, often, inside, between;
	uint32_t key;
} Grown;

static double own_tone(const Grown *o, int x, int y) { return (y + 0.5 + (x + 0.5 - o->across / 2.0) * o->tilt) / o->along; }

/* Gives a cell the colour of the one it grows from, by its place; that one is below 0 outside. */
static void settle(Grown *o, int x, int y, int from, bool aside, int slant) {
	int at = y * o->across + x;
	const Bed *bed = &o->beds[o->bed[at]];
	double own = own_tone(o, x, y);
	/* A wide rod begins on several cells side by side at once. */
	int u = aside ? x : (int)floor((x - slant * y) / (double)o->wide), v = aside ? y / o->wide : y;
	bool begins = throw_at(u, v, o->key) < o->often * bed->lively;
	if (from < 0 || begins) {
		double off = begins ? throw_at(u, v, o->key + 77) * 2 - 1 : 0;
		o->tone[at] = (float)(own + ((off > 0) - (off < 0)) * (0.25 + 0.75 * fabs(off)) * o->g->color_stray * 0.6);
		o->age[at] = begins ? (float)floor(throw_at(u, v, o->key + 191) * 97) : 0;
		return;
	}
	bool same = o->bed[from] == o->bed[at];
	o->tone[at] = (float)(same ? lerp((double)o->tone[from], own, o->inside) : lerp((double)o->tone[from], own + bed->off, o->between));
	/* Every bed's glints are a little out of step with the next one's. */
	o->age[at] = same ? o->age[from] + 1 : (float)bed->age;
}

static Grown grow(Maker *m, int across, int along) {
	const Growth *g = &m->p->growth;
	size_t cells = (size_t)across * along;
	int count, grown = g->is_mirrored ? (across + 1) / 2 : across;
	const Bed *beds = beds_of(m, fmax((double)grown / along, 1), &count);
	Grown o = {g, across, along, (int)js_round(g->rod_width), beds, arena_alloc(m->arena, cells * sizeof(uint16_t)),
		arena_alloc(m->arena, cells * sizeof(float)), arena_alloc(m->arena, cells * sizeof(float)), .tilt = tan(g->gradient_tilt * M_PI / 180),
		.key = (m->p->seed + 11) * 0x9e3779b1u};
	o.often = g->rod_amount * 0.02 / o.wide;
	/* Inside a bed a colour goes back to the gradient little by little, unless beds are flat, and where another begins it goes some
	 * of the way at once. */
	o.inside = fmin((g->gradient_hold * 5 * (1 - g->flatness) + 0.15 * g->gradient_hold) / along, 0.5);
	o.between = g->gradient_hold * lerp(0.2, 0.85, g->flatness);
	for (int i = 1; i <= count; i++) {
		const Bed *b = &beds[i];
		int left = (int)fmax(js_round(b->x * grown), 0), right = (int)fmin(js_round((b->x + b->width) * grown), grown);
		int top = (int)fmax(js_round(b->y * along), 0), bottom = (int)fmin(js_round((b->y + b->height) * along), along);
		for (int y = top; y < bottom; y++)
			for (int x = left; x < right; x++) o.bed[y * across + x] = (uint16_t)i;
	}
	for (int y = 0; y < along; y++) {
		int row = y * across;
#define WAY(x) beds[o.bed[row + (x)]].way
#define OVER(x) (y > 0 && (x) >= 0 && (x) < grown ? row - across + (x) : -1)
		for (int x = 0; x < grown; x++) {
			int way = WAY(x), slant = way == SLANT_RIGHT ? 1 : way == SLANT_LEFT ? -1 : 0;
			if (way == RIGHT) settle(&o, x, y, x > 0 && WAY(x - 1) != LEFT ? row + x - 1 : OVER(x), true, 0);
			else settle(&o, x, y, OVER(x - slant), false, slant);
			if (way == SOFT) {
				float *at = &o.tone[row + x];
				*at = (float)((double)*at * 0.55 + (double)(x > 0 ? at[-1] : *at) * 0.3 + own_tone(&o, x, y) * 0.15);
			}
		}
		/* Those that grow the other way are settled from the far side, once what they start at is. */
		for (int x = grown - 2; x >= 0; x--)
			if (WAY(x) == LEFT) settle(&o, x, y, row + x + 1, true, 0);
		for (int x = grown; x < across; x++) {
			int from = row + across - 1 - x;
			o.tone[row + x] = o.tone[from];
			o.age[row + x] = o.age[from];
			o.bed[row + x] = o.bed[from];
		}
	}
	return o;
}

/* It grows down in strands, broad ones with narrow ones in them, some ahead of others: how much later one is. */
static double strand_late(const Pattern *p, int u, int across) {
	int at = p->growth.is_mirrored && across - 1 - u < u ? across - 1 - u : u;
	return (double)(float)(throw_at(at / 53, 0, p->seed) * 0.2 + throw_at(at / 14, 1, p->seed) * 0.12 + throw_at(at / 3, 2, p->seed) * 0.08);
}

void add_growth(Maker *m) {
	const Pattern *p = m->p;
	const Growth *g = &p->growth;
	PixelGrid *grid = arena_alloc(m->arena, sizeof *grid);
	*grid = pixel_screen(m, p->size);
	const int columns = grid->columns, rows = grid->rows;
	const bool aside = g->grows_from == FROM_LEFT || g->grows_from == FROM_RIGHT, back = g->grows_from == FROM_BOTTOM || g->grows_from == FROM_RIGHT;
	const int across = aside ? rows : columns, along = aside ? columns : rows;
	const Grown grown = grow(m, across, along);
	/* The colours from the first to the last in as many shades. */
	grid->color_count = (int)g->shade_count;
	Rgba *shades = arena_alloc(m->arena, (size_t)grid->color_count * sizeof *shades);
	for (int i = 0; i < grid->color_count; i++) shades[i] = color_ramp(p->colors, p->color_count, (double)i / (grid->color_count - 1));
	uint16_t *pixels = arena_alloc(m->arena, (size_t)columns * rows * sizeof *pixels);
	for (int y = 0; y < rows; y++)
		for (int x = 0; x < columns; x++) {
			int u = aside ? y : x, v = aside ? x : y, from = (back ? along - 1 - v : v) * across + u;
			/* What isn't there yet is the first colour. */
			if (g->grown < 1 && (double)v / along + strand_late(p, u, across) >= g->grown * 1.4) continue;
			double value = (double)grown.tone[from];
			if (g->glint_strength > 0) {
				double turn = (double)grown.age[from] / g->glint_length - p->finish.flow_shift;
				value += g->glint_strength * 0.5 * pow(0.5 + 0.5 * cos((turn - floor(turn)) * TAU), 6);
			}
			pixels[y * columns + x] = (uint16_t)js_round(fmin(fmax(value, 0), 1) * (grid->color_count - 1));
		}
	grid->at = pixels;
	grid->colors = shades;
	add_backdrop(m);
	m->scene.items[m->scene.count - 1].color = m->scene.background = shades[0];
	add_item(m, I_PIXELS, shades[0])->grid = grid;
}
