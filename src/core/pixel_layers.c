#include "pixel_parts.h"

/* The land of each style: mountains, ground that rolls, dunes, a city's edge and its water, from the back to the front. */

/* --- Trees along the top of the ground --- */

static const uint8_t STYLE_TREES[] = {LOOKS_PINE, LOOKS_PALM, LOOKS_CACTUS, LOOKS_PINE, LOOKS_LEAFY, LOOKS_FIR, LOOKS_FIR};

DrawSprite *land_tree(const Land *l, int look, bool *is_pine) {
	for (int turn = 0; turn < 2; turn++, look = STYLE_TREES[l->style]) {
		*is_pine = look == LOOKS_PINE;
		switch (look) {
		case LOOKS_PINE: case LOOKS_FIR: case LOOKS_TALL: return draw_pine;
		case LOOKS_LEAFY: return draw_leafy;
		case LOOKS_PALM: return draw_palm;
		case LOOKS_CACTUS: return draw_cactus;
		case LOOKS_BARE: return draw_bare;
		}
	}
	return draw_pine;
}

double low_snow(const Land *l) { return l->snow > 0.45 ? l->snow : 0; }

/* Close where the wood is thick. */
static void paint_wood(const Land *l, const Stretch *s) {
	bool is_pine;
	DrawSprite *draw = land_tree(l, LOOKS_AUTO, &is_pine);
	Inks inks = inks_at(l, s->depth, PAINT_TREE);
	double apart = most(s->tall * (is_pine ? 0.3 : 0.5), 2);
	for (int i = 0, many = raised((s->to - s->from) / apart); i <= many; i++) {
		int x = whole(s->from + (i + (chance(s->seed, i, 1) - 0.5) * 0.8) * apart);
		/* A wood has clearings: where it's thin only its thickest parts stand. */
		double wood = wave_of(s->seed + 5, x / most(l->unit * 0.22, 6)) * 0.75 + chance(s->seed, i, 2) * 0.25;
		if (x < 0 || x >= l->columns || wood > s->share * 1.15) continue;
		Put put = {.pen = {l, NULL}, .inks = &inks, .x = x, .y = s->top[x] + 1, .is_plain = s->depth < 0.75 || s->tall < 9};
		draw(&put, &(Sprite){s->tall * (0.55 + 0.6 * chance(s->seed, i, 3)) * (1.1 - 0.35 * wood), s->seed * 31 + (uint32_t)i, light_at(l, x), low_snow(l)});
	}
}

/* --- A stretch of each sort --- */

static Stretch stretch_of(const Land *l, int sort, double depth, uint32_t seed) {
	Stretch s = {.sort = sort, .depth = depth, .seed = seed, .to = l->columns, .top = arena_alloc(l->arena, (size_t)l->columns * sizeof *s.top)};
	for (int x = 0; x < l->columns; x++) s.top[x] = sort == OF_AIR ? 0 : l->horizon;
	return s;
}

/* A range of mountains across the picture, those behind first. */
static Stretch mountains_of(const Land *l, double high, double depth, uint32_t seed, int look, double apart) {
	Stretch s = stretch_of(l, OF_MOUNTAINS, depth, seed);
	s.count = bigger(raised(l->columns / apart) + 2, 2);
	s.mountains = arena_alloc(l->arena, (size_t)s.count * sizeof *s.mountains);
	for (int i = 0; i < s.count; i++) {
		double tall = most(high * (0.45 + chance(seed, i, 1) * 0.6), 2);
		double wide = tall * (look == LOOKS_ROUND ? 2.6 : 1.35) * (0.85 + chance(seed, i, 2) * 0.5);
		Mountain one = {whole((i - 0.5 + (chance(seed, i, 3) - 0.5) * 0.7) * apart), whole(l->horizon - tall), l->horizon, wide,
			wide * (0.8 + chance(seed, i, 4) * 0.4), seed * 17 + (uint32_t)i, look, l->stray, most(l->snow - 0.5, 0) * 2};
		int at = i;
		for (; at > 0 && s.mountains[at - 1].peak > one.peak; at--) s.mountains[at] = s.mountains[at - 1];
		s.mountains[at] = one;
		Outline of = mountain_outline(l->arena, &one);
		for (int x = bigger(of.from, 0); x < of.from + of.wide && x < l->columns; x++) s.top[x] = smaller(s.top[x], of.tops[x - of.from]);
	}
	return s;
}

/* Ground that rolls: a hill, a bank, down to the picture's foot. */
static void paint_ground(const Land *l, const Stretch *s) {
	bool is_wooded = s->share > 0, is_white = low_snow(l) > 0;
	if (is_wooded) paint_wood(l, s);
	Inks inks = inks_at(l, s->depth, is_wooded ? PAINT_TREE : PAINT_GROUND);
	for (int x = 0; x < l->columns; x++) {
		int top = s->top[x], tuft = chance(s->seed, x, 21) < 0.4 ? whole(square(chance(s->seed, x, 22)) * s->grass) : 0;
		for (int y = bigger(top - tuft, 0); y < l->rows; y++)
			set_pixel(l, x, y, inks.of[!is_white || y < top ? INK_BASE : y < top + 2 ? INK_SNOW : INK_SNOW_DIM]);
	}
	if (!s->is_misty || l->land->mist == 0) return;
	/* Drifts of mist, thickest at the trees' feet and gone at their tops. */
	Mist mist = mist_over(l, s->depth, &inks);
	double high = l->unit * 0.13;
	for (int x = 0; x < l->columns; x++) {
#define ROLL(again) wave_of(s->seed + 3 + (again), x / (l->unit * 0.3))
		double drift = s->top[x] + (STIRRED(l->flow, 1, ROLL) - 0.6) * high * 0.8;
		for (int y = bigger(whole(drift - high), 0); y < l->rows; y++) {
			/* Out of it again further down, where the ground is near. */
			double t = least((y - drift + high) / high, 1 - (y - drift) / (high * 1.4));
			Tone tone;
			if (t > 0 && mist_at(&mist, x, y, whole(pow(t, 1.6) * l->land->mist * (1.1 - s->depth) * 14) / 8.0, &tone)) set_pixel(l, x, y, tone);
		}
	}
}

#define TURN 0.68 /* a long climb and a short fall */

/* How far along a dune a column is, from one hollow to the next, which dune that is and where its crest is. */
typedef struct {
	double rise, t, crest;
	int i;
} Dune;

static Dune dune_at(const Stretch *s, double x) {
	double u = x / s->apart + chance(s->seed, 1, 0) * 9 + (wave_of(s->seed + 2, x / (s->apart * 1.7)) - 0.5) * 0.5;
	int i = floored(u);
	double t = u - i, size = 0.45 + chance(s->seed, i, 3) * 0.55;
	double rise = t < TURN ? pow(sin(t / TURN * (TAU / 2) / 2), 1.5) : pow(cos((t - TURN) / (1 - TURN) * (TAU / 2) / 2), 1.6);
	return (Dune){rise * size, t, s->base - size * s->high, i};
}

/* Long crests, each with a face in the light and a slip face in shade under a sharp edge. */
static void paint_dunes(const Land *l, const Stretch *s) {
	Inks inks = inks_at(l, s->depth, PAINT_GROUND);
	double right = from_right(l, l->columns / 2.0);
	for (int x = 0; x < l->columns; x++) {
		int own = dune_at(s, x).i, ripple = whole(wave_of(s->seed + 9, x / (l->unit * 0.09)) * 3);
		for (int y = bigger(s->top[x], 0); y < l->rows; y++) {
			/* The slip face is a wedge from the crest down to the hollow, its edge bending a little. */
			double down = (y - (s->base - s->high)) / most(s->high, 1), bend = sin(down * 2.3 + chance(s->seed, own, 4) * 4) * s->apart * 0.025;
			Dune at = dune_at(s, x + bend);
			double fall = clamp((y - at.crest) / most((s->base - at.crest) * 1.15, 1), 0, 1);
			bool is_slip = at.t > TURN + fall * fall * (1 - TURN), is_from_left = right <= threshold_at(l, x, y);
			bool is_ripple = l->stray > 0.25 && down > 0.7 && (y + ripple) % 4 == 0 && wave_of(s->seed + 8, x / (l->unit * 0.05) + y * 3) > 0.72;
			set_pixel(l, x, y, inks.of[is_slip == is_from_left ? (is_slip ? INK_DARK : INK_BASE) : is_ripple ? INK_BASE : INK_LIT]);
		}
	}
}

/* One of a city's blocks, from the left. */
typedef struct {
	int from, to, roof, next;
	uint32_t seed;
	double crown;
} Block;

static Block block_at(const Land *l, const Stretch *s, int x, int n) {
	uint32_t seed = s->seed;
	int narrowest = bigger(whole(l->unit * 0.05), 3), wide = narrowest + whole(pow(chance(seed, n, 1), 1.4) * l->unit * 0.08);
	/* Highest downtown, off the middle, and lower towards the ends. */
	double middle = l->columns * (0.3 + chance(seed, 1, 99) * 0.4), town = exp(-square((x - middle) / (l->unit * 0.55)));
	double uneven = 0.4 + l->stray * 1.2;
	double share = 0.34 + uneven * 0.28 * (chance(seed, n, 2) - 0.5) + town * (0.32 + uneven * (0.8 * pow(chance(seed, n, 3), 1.5) - 0.32));
	return (Block){x, x + wide, whole(l->horizon - s->high * share),
		x + wide + (chance(seed, n, 5) < 0.25 ? whole(chance(seed, n, 6) * narrowest * 0.8) : 0), seed * 7 + (uint32_t)n, chance(seed, n, 4)};
}
#define EACH_BLOCK(b, l, s) \
	for (Block b = block_at(l, s, -whole(chance((s)->seed, 0, 0) * bigger(whole((l)->unit * 0.05), 3)), 0); b.from < (l)->columns; \
		b = block_at(l, s, b.next, (int)(b.seed - (s)->seed * 7) + 1))

static void paint_block(const Land *l, const Stretch *s, const Inks *inks, const Block *b) {
	const PixelHour *hour = &l->hour;
	int from = b->from, to = b->to, roof = b->roof, wide = to - from, light = light_at(l, from);
	int edge = s->depth > 0.35 && wide > 7 ? bigger(whole(wide * 0.16), 1) : 0, step = b->crown < 0.3 && wide > 6 ? whole(wide * 0.22) : 0;
	int cap = whole(low_snow(l) * l->unit * 0.014 * (0.6 + b->crown)), steps = steps_of(l, RAMP_SKY);
	for (int y = bigger(roof, 0); y < l->horizon; y++) {
		int inset = y < roof + (l->horizon - roof) * 0.14 ? step : 0;
		for (int x = from + inset; x < to - inset; x++)
			set_pixel(l, x, y, inks->of[(light < 0 ? x < from + inset + edge : x >= to - inset - edge) ? INK_LIT : INK_BASE]);
	}
	for (int y = roof; y < roof + cap && y < l->horizon; y++)
		for (int x = from + step; x < to - step; x++) set_pixel(l, x, y, inks->of[y == roof + cap - 1 && cap > 1 ? INK_SNOW_DIM : INK_SNOW]);
	if (b->crown > 0.72 && wide > 4)
		for (int y = whole(l->unit * (0.02 + chance(b->seed, 1, 0) * 0.045)); y > 0; y--) set_pixel(l, from + (wide >> 1), roof - y, inks->of[INK_BASE]);
	if (hour->lamps <= 0.1 || s->depth <= 0.15 || wide <= 4) return;
	/* Windows on a grid of the block's own, some floors lit nearly whole. */
	for (int y = roof + (step ? 3 : 2), gap = chance(b->seed, 2, 0) < 0.5 ? 2 : 3; y < l->horizon - 1; y += gap) {
		double share = chance(b->seed, y, 3) < 0.3 ? 0.6 : 0.16;
		for (int x = from + 1 + edge; x < to - 1; x += 2) {
			double luck = chance(b->seed, x, y + 9), often = chance(b->seed, x, y + 13);
			/* Lit one after another as it gets dark, and now and then somebody comes or goes. */
			bool is_gone = often < 0.16 && spell_of(l->flow, 1, often / 0.16, 0.35) >= 0;
			bool is_home = luck < share * 1.25 && spell_of(l->flow, 1, (luck / share - 1) * 4, 0.35) >= 0;
			if (hour->lamps > 0.12 + often * 0.85 * (l->day > 0) && (luck < share ? !is_gone : is_home))
				set_sky(l, x, y, bigger(steps - (chance(b->seed, x, y + 5) < 0.35), 0));
		}
	}
}

/* A city's edge: blocks in a row, their windows lit once it's dark. */
static void paint_blocks(const Land *l, const Stretch *s) {
	Inks inks = inks_at(l, s->depth, PAINT_ROCK);
	EACH_BLOCK(b, l, s) paint_block(l, s, &inks, &b);
	/* Haze between one row of blocks and the next, thickest at their feet. */
	Mist mist = mist_over(l, s->depth, &inks);
	int from = whole(l->horizon - s->high * 0.55);
	for (int y = bigger(from, 0); s->depth < 0.7 && y < l->horizon; y++) {
		double veil = whole(pow((double)(y - from) / bigger(l->horizon - from, 1), 1.4) * l->land->mist * (1 - s->depth) * 12) / 8.0;
		for (int x = 0; x < l->columns; x++) {
			Tone tone;
			if (y >= s->top[x] && mist_at(&mist, x, y, veil, &tone)) set_pixel(l, x, y, tone);
		}
	}
}

void paint_stretch(const Land *l, const Stretch *s) {
	switch (s->sort) {
	case OF_AIR: break;
	case OF_WATER: paint_water(l); break;
	case OF_MOUNTAINS:
		for (int i = 0; i < s->count; i++) paint_mountain(l, &s->mountains[i], s->depth);
		break;
	case OF_GROUND: paint_ground(l, s); break;
	case OF_DUNES: paint_dunes(l, s); break;
	case OF_BLOCKS: paint_blocks(l, s); break;
	}
}

/* --- The land of each style, from the horizon to the front --- */

/* Ground at one side that frames the picture. */
static double bank_row(const Land *l, int side, double high, int x) {
	double u = side < 0 ? (double)x / l->columns : 1 - (double)x / l->columns, rise = pow(clamp(1 - u / 0.52, 0, 1), 0.9);
	double bumps = (wave_of(l->seed + 43, x / (l->unit * 0.16)) - 0.5) * 0.36 + (wave_of(l->seed + 44, x / (l->unit * 0.05)) - 0.5) * 0.12;
	return rise == 0 ? l->rows + 1 : l->rows + 1 - l->unit * high * rise * (1 + bumps);
}

Stretch *lay_land(const Land *l, int *count) {
	int many = within(l->count, 1, 8), columns = l->columns, rows = l->rows, horizon = l->horizon;
	double unit = l->unit, up = 0.5 + l->height, high = most(unit, rows * 0.7);
	uint32_t seed = l->seed;
	Stretch *land = arena_alloc(l->arena, (size_t)(many + 3) * sizeof *land), *next = land;
	for (int i = 0; i < many + 2; i++) {
		double t = many == 1 ? 0.5 : i / (many - 1.0);
		switch (l->style) {
		case PIXEL_LAKE:
			if (i >= many) break;
			*next++ = mountains_of(l, unit * lerp(0.24, 0.08, t) * up, 0.08 + t * 0.34, seed * 5 + (uint32_t)i,
				t > 0.7 && many > 1 ? LOOKS_ROUND : LOOKS_ROCKY, most(unit * lerp(0.24, 0.08, t) * up * 1.7, 6));
			break;
		case PIXEL_ISLANDS:
			if (i >= many - 1) break;
			t = many <= 2 ? 0 : i / (many - 2.0);
			*next++ = mountains_of(l, unit * lerp(0.1, 0.06, t) * up, 0.05 + t * 0.25, seed * 5 + (uint32_t)i, LOOKS_ROUND, unit * (0.75 + i * 0.3));
			break;
		case PIXEL_DESERT:
			if (i >= many) break;
			*next = stretch_of(l, OF_DUNES, 0.42 + t * 0.58, seed * 5 + (uint32_t)i);
			next->base = horizon + (rows - horizon) * t * 0.72;
			next->high = unit * lerp(0.05, 0.2, t) * (0.4 + l->height);
			next->apart = unit * lerp(0.5, 1.5, t);
			for (int x = 0; x < columns; x++) next->top[x] = whole(next->base - dune_at(next, x).rise * next->high);
			next++;
			break;
		case PIXEL_FOREST: {
			if (i == 0) *next++ = mountains_of(l, unit * 0.26 * up, 0, seed * 5, LOOKS_ROCKY, unit * 0.4);
			t = i / (many + 1.0);
			double base = lerp(horizon, rows + unit * 0.04, pow(t, 1.15)), roll = unit * (0.05 + 0.1 * t) * (0.4 + l->height);
			*next = stretch_of(l, OF_GROUND, 0.1 + t * 0.9, seed * 9 + (uint32_t)i);
			for (int x = 0; x < columns; x++) next->top[x] = whole(base - roll * (wave_of(next->seed, x / (unit * lerp(0.35, 0.7, t)) + i * 3) * 1.6 - 0.5));
			next->is_misty = t < 1;
			next->tall = high * lerp(0.07, 0.42, pow(t, 1.4));
			next->share = l->growth == 0 ? 0 : t == 1 ? l->growth * 0.72 : 0.35 + l->growth * 0.8;
			next++;
			break;
		}
		case PIXEL_CITY:
			if (i >= many) break;
			t = many == 1 ? 1 : t;
			*next = stretch_of(l, OF_BLOCKS, 0.05 + t * 0.75, seed * 5 + (uint32_t)i);
			next->high = unit * lerp(0.34, 0.16, t) * up;
			EACH_BLOCK(b, l, next)
				for (int x = bigger(b.from, 0); x < b.to && x < columns; x++) next->top[x] = smaller(next->top[x], b.roof);
			next++;
			break;
		default:
			/* What's far off by an alpine lake is all things. */
			if (i == 0) *next++ = stretch_of(l, OF_AIR, 0, 0);
		}
	}
	if (l->style == PIXEL_LAKE) {
		*next = stretch_of(l, OF_GROUND, 0.5, seed + 42);
		for (int x = 0; x < columns; x++) next->top[x] = whole(horizon - unit * (0.004 + 0.022 * wave_of(seed + 41, x / (unit * 0.3))));
		next->tall = most(unit * 0.055, 3);
		next++->share = l->growth * 1.1;
	} else if (l->style == PIXEL_CITY) {
		*next = stretch_of(l, OF_GROUND, 1, seed + 46);
		for (int x = 0; x < columns; x++) next->top[x] = horizon - bigger(whole(unit * 0.012), 1);
		next->tall = most(unit * 0.045, 3);
		next++->share = l->growth * 0.7;
	}
	if (l->style != PIXEL_DESERT && l->style != PIXEL_FOREST) *next++ = stretch_of(l, OF_WATER, 0, 0);
	if (l->style == PIXEL_LAKE) {
		/* The bank is under the mountains, so the light has the open water. */
		int side = -side_of_light(seed);
		*next = stretch_of(l, OF_GROUND, 1, seed + 45);
		for (int x = 0; x < columns; x++) next->top[x] = whole(bank_row(l, side, least(0.2, (rows - horizon) / unit * 0.55), x));
		next->grass = unit * 0.025;
		next->tall = high * 0.4;
		next->share = l->growth * 0.95;
		if (side < 0) next->to = columns * 0.28;
		else next->from = columns * 0.72;
		next++;
	}
	*count = (int)(next - land);
	return land;
}
