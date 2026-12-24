#include "pixel_parts.h"

/* What stands in a Pixel land, on its ground or in its water. */

/* What a thing's own shape is thrown from: its id, so taking one away changes no other. */
uint32_t seed_of_thing(const Land *l, const PixelThing *thing) {
	uint32_t sum = 7;
	for (const char *at = thing->id; *at; at++) sum = (sum * 31 + (uint8_t)*at) % 99991;
	return l->seed * 19 + sum;
}

/* The next to either side of the first by turns: 0, 1, -1, 2, -2. */
static int by_turns(int i) { return (i % 2 ? 1 : -1) * ((i + 1) / 2); }

/* A shore or a wooded island as it lies in the picture. */
static Shore shore_of(const Land *l, const PixelThing *thing, int foot) {
	double x = thing->x * l->columns, tall = most(thing->size * l->unit, 2);
	uint32_t seed = seed_of_thing(l, thing);
	int side = thing->sort != THING_SHORE ? 0 : thing->x < 0.5 ? -1 : 1;
	double half = tall * (1.25 + chance(seed, 3, 0) * 0.4);
	return (Shore){side == 0 ? x - half : side < 0 ? -l->unit * 0.02 : x, side == 0 ? x + half : side < 0 ? x : l->columns + l->unit * 0.02,
		foot, tall, seed, light_at(l, x), side};
}

static Bank bank_of(const Land *l, const PixelThing *thing) {
	return (Bank){thing->x * l->columns, thing->y * l->rows, thing->size * l->unit, seed_of_thing(l, thing),
		thing->roughness < 0 ? 1 : thing->roughness * 2};
}

static bool is_shore(const PixelThing *thing) {
	return thing->sort == THING_SHORE || (thing->sort == THING_ISLAND && thing->look == LOOKS_WOODED);
}

/* Where the things in the water make it shallow. */
void find_shoals(Land *l, const Standing *standing, int count) {
	l->shoals = arena_alloc(l->arena, (size_t)(count + 1) * sizeof *l->shoals);
	for (int i = 0; i < count; i++) {
		const PixelThing *thing = standing[i].thing;
		bool is_bank = thing->sort == THING_BANK, is_headland = thing->look == LOOKS_HEADLAND;
		if (!is_bank && !is_shore(thing)) continue;
		int *lines = arena_alloc(l->arena, (size_t)l->columns * sizeof *lines);
		Shore shore = shore_of(l, thing, standing[i].foot);
		Bank bank = bank_of(l, thing);
		for (int x = 0; x < l->columns; x++)
			lines[x] = is_bank ? bank_top(l, &bank, x) : is_headland ? headland_line(l, &shore, x) : shore_line(l, &shore, clamp(x, shore.from, shore.to));
		l->shoals[l->shoal_count++] = (Shoal){lines, shore.from, shore.to, most((l->rows - l->horizon) * 0.42, 1), shore.side, is_bank, is_headland};
	}
}

/* The trees for somebody standing right among them, and those of an alpine lake. */
static bool paint_near_trees(const Brush *b, const PixelThing *thing, const Plant *first, int side, bool is_rooted) {
	uint32_t seed = first->seed;
	double tall = first->tall;
	bool is_near = thing->look == LOOKS_SPRUCE || thing->look == LOOKS_YOUNG || thing->look == LOOKS_BROAD;
	if (!is_near && thing->look != LOOKS_FIR && thing->look != LOOKS_TALL) return false;
	for (int i = 0; i < thing->count; i++) {
		Plant one = *first;
		if (!is_near) {
			one.x += whole(by_turns(i) * tall * 0.3);
			if (i) one.tall = tall * (0.6 + chance(seed, i, 2) * 0.35);
			one.seed = seed + (uint32_t)i;
			one.sun = thing->look == LOOKS_TALL ? 0.25 : 0.5;
			paint_conifer(b, &one, thing->look == LOOKS_FIR ? FIR : TALL_PINE);
			continue;
		}
		/* The rest of a row to either side of the first, some behind it and some before. */
		if (i) {
			one.x = whole(first->x + (by_turns(i) * tall * 0.36 + (chance(seed, i, 6) - 0.5) * tall * 0.3));
			one.y += whole((chance(seed, i, 7) - 0.4) * tall * 0.12);
			one.tall = tall * (0.38 + chance(seed, i, 2) * 0.55);
			one.seed = seed + (uint32_t)i * 5;
		}
		if (thing->look == LOOKS_SPRUCE) paint_spruce(b, &one, is_rooted);
		else if (thing->look == LOOKS_YOUNG) paint_young_spruce(b, &one, is_rooted);
		else paint_broadleaf(b, &one, thing->moss, side, is_rooted);
	}
	return true;
}

/* What an alpine lake is made of, each painted with a brush for how far off it is. False if it's nothing of that. */
static bool paint_scenery(const Land *l, const PixelThing *thing, bool is_water, int foot) {
	int x = whole(thing->x * l->columns), side = thing->is_flipped ? -1 : 1;
	uint32_t seed = seed_of_thing(l, thing);
	double unit = l->unit, tall = most(thing->size * unit, 2), depth = depth_of(l, foot);
	Plant at = {x, foot, tall, seed, light_at(l, x), 0};
	if (thing->sort == THING_RANGE) {
		enum RangeForm form = thing->look == LOOKS_ROCKY ? FORM_CRAGS : thing->look == LOOKS_MASSIF ? FORM_MASSIF :
			thing->look == LOOKS_SUMMIT ? FORM_SUMMIT : FORM_RIDGE;
		double far = form == FORM_MASSIF || form == FORM_SUMMIT ? 0.35 : 0.75;
		paint_range(l, &(Long){x, foot, tall, seed, least(depth * far, 0.4), side}, form);
		return true;
	}
	if (thing->sort == THING_HILLS) {
		paint_hill(l, &(Long){x, foot, tall, seed, depth, 1}, most(unit * lerp(0.012, 0.03, clamp((depth - 0.36) / 0.14, 0, 1)), 2));
		return true;
	}
	if (thing->sort == THING_BOAT && thing->look == LOOKS_CANOE) {
		paint_canoe(l, thing, foot, seed, tall);
		return true;
	}
	Pen plain = {l, NULL};
	Brush soil = brush_with(plain, 1), dry = brush_with(plain, thing->sort == THING_BRANCH ? 1 : most(depth, 0.5));
	/* By itself bark is the darkest of the ground's colour; in one of its own it's all its tones. */
	dry.soil = &soil;
	dry.lightest = thing->own[PAINT_GROUND].a ? TONES - 1 : 2;
	if (is_shore(thing) && thing->look == LOOKS_HEADLAND) {
		/* Large as it is, it stands well off, and the air shows on it. */
		Shore shore = shore_of(l, thing, foot);
		int *lines = arena_alloc(l->arena, (size_t)l->columns * sizeof *lines);
		for (int i = 0; i < l->columns; i++) lines[i] = headland_line(l, &shore, i);
		Brush off = brush_with(plain, clamp(0.4 + (double)(foot - l->horizon) / bigger(l->rows - l->horizon, 1) * 0.9, 0.3, 1));
		off.pen = mirrored(l, 0, lines, 0.85);
		paint_headland(&off, &shore);
		return true;
	}
	if (thing->sort == THING_BANK) {
		Bank bank = bank_of(l, thing);
		paint_bank(&dry, &bank, at.light, thing->look == LOOKS_STONY);
		return true;
	}
	Brush wet = dry;
	if (is_water) wet.pen = mirrored(l, foot, NULL, 0.85);
	if (is_shore(thing)) {
		Shore shore = shore_of(l, thing, foot);
		paint_shore(&wet, &shore);
		return true;
	}
	bool is_rooted = is_ground(l, within(x, 0, l->columns - 1), smaller(foot + 1, l->rows - 1));
	switch (thing->sort) {
	case THING_ROCK:
		for (int i = (int)thing->count - 1; i >= 0; i--) {
			Plant one = {x + whole(by_turns(i) * tall * 0.7), foot, i ? tall * (0.3 + chance(seed, i, 4) * 0.35) : tall, seed + (uint32_t)i, at.light, 0};
			int look = thing->look == LOOKS_SHARP || thing->look == LOOKS_AUTO ? LOOKS_SHARP : thing->look == LOOKS_ROCKY ? LOOKS_ROCKY : LOOKS_ROUND;
			paint_boulder(&wet, &one, look, side);
		}
		return true;
	case THING_REEDS:
		for (int i = 0; i < thing->count; i++)
			paint_tuft(&wet, x + whole((chance(seed, i, 1) - 0.5) * thing->count * tall * 0.9), foot, tall, seed + (uint32_t)i, whole(6 + tall * 0.9),
				swaying(l->flow, 3, chance(seed, i, 7)) * least(tall * 0.12, 2));
		return true;
	case THING_UNDERGROWTH: paint_undergrowth(&dry, &at, thing); return true;
	case THING_TRUNK: paint_trunk(&wet, &at, thing->moss, side, is_rooted); return true;
	case THING_BRANCH: paint_branch(&dry, &at, side); return true;
	case THING_TREE: return paint_near_trees(&wet, thing, &at, side, is_rooted);
	default: return false;
	}
}

/* A mound under what stands in the water. */
typedef struct {
	double half, high; /* 0 for none */
	uint32_t seed;
} Mound;

static int mound_at(const Mound *m, int dx) {
	if (!m->high) return 0;
	double u = dx / m->half;
	return whole(m->high * pow(most(1 - u * u, 0), 0.8) * (0.35 + wave_of(m->seed, u * 2.2 + 9) * 0.95));
}

static void paint_mound(const Put *put, const Mound *m, int light) {
	double half = m->half, high = m->high;
	for (int dx = -raised(half); dx <= half; dx++)
		for (int y = 0, top = mound_at(m, dx); y <= top; y++)
			pen_at(&put->pen, put->x + dx, put->y - y, put->inks->of[y >= top - high * 0.12 && dx * light > -half * 0.3 ? INK_LIT : INK_BASE]);
	/* A strip of sand along its foot, that the water doesn't show. */
	for (int y = 0; y < bigger(whole(high * 0.14), high > 3); y++)
		for (int reach = raised(half * 1.04) - y * 2, dx = -reach; dx <= reach; dx++)
			set_pixel(put->pen.l, put->x + dx, put->y - y, put->inks->of[INK_PALE_DIM]);
}

/* Smoke from a cabin's chimney: puffs that rise, lean with the wind and thin out. */
static void paint_smoke(const Land *l, const Sprite *cabin, int x, int stand, int side) {
	enum { PUFFS = 5 };
	int cx, cy, steps = steps_of(l, RAMP_SKY), way = chance(l->seed, 78, 0) < 0.5 ? -1 : 1;
	if (!chimney_of(cabin, &cx, &cy)) return;
	x += side * cx;
	stand -= cy;
	double tone = least(settled(l, sky_tone_at(l, smaller(stand, l->horizon)) * steps) + 1, steps);
	for (int i = 0; i < PUFFS; i++) {
		double along = wrapped((i + 0.6) / PUFFS + l->flow * 4, 1), r = cabin->tall * 0.12 * least(least(along * 4, 1), (1 - along) * 1.8);
		double mx = x + way * cabin->tall * 0.5 * pow(along, 1.6), my = stand - 1 - cabin->tall * 0.95 * along;
		for (int py = floored(my - r); py <= my + r; py++)
			for (int px = floored(mx - r * 1.3); px <= mx + r * 1.3; px++)
				if (hypot((px - mx) / 1.3, py - my) <= r) set_sky(l, px, py, tone);
	}
}

/* A mountain by itself, or one that stands in the water. */
static void paint_peak(const Land *l, const PixelThing *thing, bool is_water, int foot, uint32_t own, double tall) {
	int look = thing->look == LOOKS_ROUND || thing->look == LOOKS_MESA ? thing->look : LOOKS_ROCKY;
	double wide = tall * (look == LOOKS_ROUND ? 1.9 : look == LOOKS_MESA ? 1.35 : 1.15), depth = depth_of(l, foot);
	Mountain mountain = {whole(thing->x * l->columns), whole(foot - tall), foot, wide * (0.85 + chance(own, 1, 0) * 0.4),
		wide * (0.85 + chance(own, 2, 0) * 0.4), own, look, l->stray, l->snow};
	paint_mountain(l, &mountain, is_water ? depth : least(depth, 0.42) * 0.7);
	if (!is_water) return;
	/* Its other half, read back from what was just painted. */
	Outline of = mountain_outline(l->arena, &mountain);
	for (int x = bigger(of.from, 0); x < smaller(of.from + of.wide, l->columns); x++)
		for (int y = bigger(of.tops[x - of.from], 0); y <= foot; y++) {
			int below = 2 * foot + 1 - y, at = y * l->columns + x;
			if (below < l->rows) set_pixel(l, x + sway_at(l, below), below, (Tone){l->ramp[at], most((double)l->level[at] - 0.5, 0)});
		}
}

void paint_standing(const Land *l, const Standing *standing, bool is_water) {
	const PixelThing *thing = standing->thing;
	int foot = standing->foot, x = whole(thing->x * l->columns), flip = thing->is_flipped ? -1 : 1, count = (int)thing->count;
	if (paint_scenery(l, thing, is_water, foot)) return;
	bool is_house = thing->sort == THING_HOUSE, is_tree = thing->sort == THING_TREE, is_island = thing->sort == THING_ISLAND, is_pine;
	uint32_t own = seed_of_thing(l, thing);
	double tall = most(thing->size * l->unit, 2), depth = depth_of(l, foot);
	if (thing->sort == THING_PEAK || (is_island && (!is_water || thing->look == LOOKS_ROCKY || thing->look == LOOKS_ROUND))) {
		paint_peak(l, thing, is_water, foot, own, tall);
		return;
	}
	/* Darker than the ground it's on, to be told from it. */
	Inks inks = inks_at(l, is_house ? depth : least(depth + 0.25, 1), is_tree || is_island ? PAINT_TREE : PAINT_GROUND);
	/* The water holds what stands in it a little shorter, as it does the land behind. */
	Put put = {.pen = {l, NULL}, .inks = &inks, .x = x, .y = foot, .is_flipped = thing->is_flipped};
	if (is_water) put.pen = mirrored(l, foot, NULL, is_island ? 0.6 : 0.8);
	/* A house and a boat would turn round with the light. */
	int light = (is_tree || is_island ? light_at(l, x) : l->light_count && l->lit_rest > x ? 1 : -1) * flip;
	Sprite look = {tall, own, light, low_snow(l)};
	Mound mound = {.seed = own};
	if (is_island) {
		mound.half = tall * (0.95 + chance(own, 3, 0) * 0.4);
		mound.high = most(tall * 0.24, 1);
		paint_mound(&put, &mound, light);
		DrawSprite *draw = land_tree(l, LOOKS_AUTO, &is_pine);
		int palms = l->growth > 0 ? whole(1 + l->growth * least(tall / 9, 5)) : 0;
		for (int i = 0; i < palms; i++) {
			int dx = whole((((i + 0.5) / palms - 0.5) * 1.15 + (chance(own, i, 5) - 0.5) * 0.2) * mound.half);
			look.tall = tall * (0.5 + 0.35 * chance(own, i, 6)) * (1 - fabs(dx / mound.half) * 0.3);
			look.seed = own + (uint32_t)i;
			put.x = x + dx;
			put.y = foot - mound_at(&mound, dx);
			if (look.tall >= 7) draw(&put, &look);
		}
		return;
	}
	if (is_tree) {
		DrawSprite *draw = land_tree(l, thing->look, &is_pine);
		double apart = tall * (is_pine ? 0.42 : 0.55), half = (count - 1) / 2.0 * apart;
		if (is_water) {
			mound.half = half + tall * 0.34;
			mound.high = most(tall * 0.12, 1);
			paint_mound(&put, &mound, light);
		}
		for (int i = 0; i < count; i++) {
			int dx = whole(i * apart - half + (count > 1 ? (chance(own, i, 1) - 0.5) * apart * 0.5 : 0));
			if (count > 1) look.tall = tall * (0.7 + chance(own, i, 2) * 0.3);
			look.seed = own + (uint32_t)i;
			put.x = x + dx;
			put.y = foot - mound_at(&mound, dx);
			draw(&put, &look);
		}
		return;
	}
	if (is_house) {
		bool is_tower = thing->look == LOOKS_LIGHTHOUSE;
		if (is_water) {
			mound.half = tall * (is_tower ? 0.8 : 1.7);
			mound.high = most(tall * 0.16, 1);
			paint_mound(&put, &mound, light);
		}
		put.y -= bigger(mound_at(&mound, 0) - 1, 0);
		(is_tower ? draw_lighthouse : draw_cabin)(&put, &look);
		if (!is_tower) paint_smoke(l, &look, x, put.y, flip);
		return;
	}
	look.snow = 0;
	/* They ride the waves, a pixel up and down. */
	int ride = tall > 6 && l->land->water_stir > 0 ? whole(sin(TAU * l->flow * 4) * 0.8) : 0;
	for (int i = 0; i < count; i++) {
		/* The rest of a fleet to either side of the first, a little smaller. */
		put.x = x + whole(by_turns(i) * tall * 1.3);
		put.y = foot + (i % 2 ? -ride : ride);
		look.tall = tall * (i ? 0.8 : 1);
		look.seed = own + (uint32_t)i;
		(thing->look == LOOKS_ROWING ? draw_rowing : draw_sail)(&put, &look);
	}
}
