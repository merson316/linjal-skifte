#include "city_parts.h"

/* What stands in an Isometric city: buildings, as boxes, roofs, drums and domes standing on one another, and trees, given
 * from the front to the back. A block is one thing: a row of slabs, a yard with houses all round it, two rows of small ones
 * with a ridge, a few towers, a square. What stands in it is of one sort and nearly one height, which is what makes a city
 * look laid out and not thrown. */

/* What's thrown for a building, or given it by its block. */
typedef struct {
	double height, shade, roof_shade, detail, salt;
	uint8_t windows;
	bool is_still; /* throws nothing of its own: a plain house, or a round tower where that fits */
	Rng rng;
} Brief;

typedef struct {
	Town *t;
	Plot block;
	int style, a, b, tree_sort;
	bool is_alike;
	double growth, quarter, sort, way, rhythm;
	uint8_t windows;
	Rng rng;
} Block;

static double draw(Brief *brief) { return brief->is_still ? 0.99 : rng_next(&brief->rng); }
static double salt_of(Rng *rng) { return floor(rng_next(rng) * 1e6); }

static double length_of(Plot p) { return p.i1 - p.i0; }
static double depth_of(Plot p) { return p.j1 - p.j0; }
static double side_of(Plot p) { return fmin(length_of(p), depth_of(p)); }
static Vec middle_of(Plot p) { return (Vec){(p.i0 + p.i1) / 2, (p.j0 + p.j1) / 2}; }

/* A part of a plot, by shares of its length and depth. */
static Plot part_of(Plot p, double i0, double j0, double i1, double j1) {
	return (Plot){lerp(p.i0, p.i1, i0), lerp(p.j0, p.j1, j0), lerp(p.i0, p.i1, i1), lerp(p.j0, p.j1, j1)};
}

/* --- Buildings --- */

static Volume *volume(Town *t, const Plot *plot, double z0, double z1, double shade) {
	Volume *one = arena_alloc(t->arena, sizeof *one);
	*one = (Volume){.plot = *plot, .z0 = z0, .z1 = z1, .shade = shade, .roof_shade = shade, .place = -1};
	return one;
}

/* One with windows, by which its throws for them go as well. */
static Volume *walled(Town *t, const Plot *plot, double z0, double z1, double shade, int windows, double salt) {
	Volume *one = volume(t, plot, z0, z1, shade);
	one->windows = (uint8_t)windows;
	one->salt = salt;
	return one;
}

static Volume *stand(Volume *on, Volume *one) { return on->on[on->on_count++] = one; }

static Volume *garden(Town *t, const Plot *plot, double z, double tall, double shade) {
	Volume *one = volume(t, plot, z, z + tall, shade);
	one->is_green = true;
	return one;
}

/* The small things on a flat roof: a stair head, a tank on legs, machines, a garden. */
static void roof_things(Town *t, Volume *on, Plot roof, double z, Brief *brief) {
	double what = draw(brief), where = draw(brief), turn = draw(brief), is_in = draw(brief), shade = brief->shade;
	if (side_of(roof) < 0.45 || is_in > 0.25 + brief->detail * 0.75) return;
	if (what < 0.2) {
		stand(on, garden(t, (Plot[]){inset(roof, 0.14)}, z, 0.05, shade));
		return;
	}
	const Plot room = inset(roof, 0.12);
	double wide = what < 0.4 ? 0.34 : what < 0.72 ? 0.42 : 0.3, deep = what < 0.72 ? 0.34 : 0.3;
	bool has_two = what >= 0.72 && length_of(roof) > 0.95;
	/* Two machines side by side, the one in front first. */
	for (int k = 0; k < 1 + has_two; k++) {
		double i0 = lerp(room.i0, fmax(room.i1 - wide, room.i0), what < 0.72 ? where : k ? 0.1 : 0.9);
		double j0 = lerp(room.j0, fmax(room.j1 - deep, room.j0), turn);
		Volume *one = stand(on, volume(t, &(Plot){i0, j0, fmin(i0 + wide, room.i1), fmin(j0 + deep, room.j1)}, z,
			z + (what < 0.4 ? 0.34 : what < 0.72 ? 0.2 : 0.13), what < 0.4 ? held(shade + 0.18, 0, 1) : shade));
		if (what < 0.4) one->kind = DRUM;
	}
}

/* Tiers on tiers, each a step in from the one under it. */
static Volume *tiered(Town *t, Plot plot, Brief *b) {
	int count = b->height > 5 ? 4 : b->height > 3 ? 3 : 2;
	double step = fmin(0.13 + draw(b) * 0.07, side_of(plot) * 0.32 / (count - 1)), first = 0.42 + draw(b) * 0.2, topped = draw(b), from = 0;
	Volume *lowest = NULL, *under = NULL;
	for (int at = 0; at < count; at++) {
		/* Each tier takes so much of what's left, the last all of it. */
		double to = at == count - 1 ? b->height : from + (b->height - from) * (at == 0 ? first : 0.55);
		Volume *tier = walled(t, &plot, from, to, held(b->shade + at * 0.03, 0, 1), b->windows, b->salt + at * 7);
		if (under) stand(under, tier);
		else lowest = tier;
		under = tier;
		from = to;
		if (at < count - 1) plot = inset(plot, step);
	}
	if (topped >= 0.4) {
		roof_things(t, under, plot, from, b);
		return lowest;
	}
	/* A thin mast in the middle. */
	Vec at = middle_of(inset(plot, step));
	Volume *foot = stand(under, volume(t, &(Plot){at.x - 0.1, at.y - 0.1, at.x + 0.1, at.y + 0.1}, from, from + 0.12, b->shade));
	stand(foot, volume(t, &(Plot){at.x - 0.028, at.y - 0.028, at.x + 0.028, at.y + 0.028}, from + 0.12, from + b->height * 0.18, 1));
	return lowest;
}

/* A tower on a corner of a low base that fills the plot. */
static Volume *on_base(Town *t, Plot plot, Brief *b) {
	double side = draw(b), wide = 0.58 + draw(b) * 0.14, has_garden = draw(b), low = fmin(0.5 + draw(b) * 0.5, b->height * 0.4);
	const Plot inner = inset(plot, 0.08);
	double i = side < 0.5 ? 0 : 1 - wide, j = side < 0.25 || side > 0.75 ? 0 : 1 - wide;
	Plot place = part_of(inner, i, j, i + wide, j + wide);
	Volume *base = walled(t, &plot, 0, low, b->shade * 0.85, W_BANDS, b->salt + 3);
	if (has_garden < 0.6 && i == 0 && length_of(plot) > 1.2)
		stand(base, garden(t, (Plot[]){part_of(inner, wide + 0.06, 0.06, 1, 0.94)}, low, 0.05, b->shade));
	Volume *tower = stand(base, walled(t, &place, low, b->height, b->shade, b->windows, b->salt));
	roof_things(t, tower, place, b->height, b);
	return base;
}

/* Steps down to one side, a garden on each. */
static Volume *stepped(Town *t, Plot plot, Brief *b) {
	bool along_i = length_of(plot) >= depth_of(plot), is_garden = draw(b) < 0.55;
	int count = (int)held(js_round(fmax(length_of(plot), depth_of(plot)) / 0.5), 2, 5);
	Volume *lowest = NULL, *under = NULL;
	double z = 0;
	for (int at = 0; at < count; at++) {
		/* The low end faces the front, so every step shows. */
		double share = 1 - (double)at / count, top = z + b->height / count, next = share - 1.0 / count;
		Volume *step = walled(t, (Plot[]){along_i ? part_of(plot, 0, 0, share, 1) : part_of(plot, 0, 0, 1, share)}, z, top,
			held(b->shade + at * 0.02, 0, 1), b->windows, b->salt + at * 5);
		if (under) stand(under, step);
		else lowest = step;
		if (is_garden && at < count - 1)
			stand(step, garden(t, (Plot[]){inset(along_i ? part_of(plot, next, 0, share, 1) : part_of(plot, 0, next, 1, share), 0.08)}, top,
				0.04, b->shade));
		under = step;
		z = top;
	}
	return lowest;
}

/* A house with a ridge, and with a chimney on it or two, the more detail there is. */
static Volume *house(Town *t, Plot plot, Brief *b, uint8_t along) {
	bool along_i = along == RIDGE_I;
	double lengthwise = along_i ? length_of(plot) : depth_of(plot), deep = along_i ? depth_of(plot) : length_of(plot), pitch = deep * 0.42;
	double first = draw(b), second = draw(b), at_end = draw(b);
	const double thick = 0.075;
	Volume *one = walled(t, &plot, 0, b->height, b->shade, b->windows, b->salt);
	one->roof_shade = b->roof_shade;
	one->roof = along;
	one->pitch = pitch;
	if (lengthwise < 0.4 || deep < 0.4) return one;
	for (int k = 0; k < 2; k++) {
		if (k ? first >= b->detail * 0.75 : second >= b->detail * 0.35) continue;
		double share = k == 0 ? 0.82 : at_end < 0.5 ? 0.18 : 0.5;
		/* Across the ridge; it starts where the slope before it is. */
		Vec at = along_i ? (Vec){lerp(plot.i0, plot.i1, share), (plot.j0 + plot.j1) / 2} :
			(Vec){(plot.i0 + plot.i1) / 2, lerp(plot.j0, plot.j1, share)};
		stand(one, volume(t, &(Plot){at.x - thick, at.y - thick, at.x + thick, at.y + thick}, b->height + pitch * (1 - thick * 2 / deep),
			b->height + pitch + 0.13, b->shade));
	}
	return one;
}

/* A low hall with a row of ridges, or a flat one with lights in its roof. */
static Volume *hall(Town *t, Plot plot, Brief *b) {
	bool is_saw = draw(b) < 0.6;
	Volume *one = walled(t, &plot, 0, b->height, b->shade, W_BANDS, b->salt);
	if (is_saw) one->roof = SAW, one->pitch = 0.22;
	else roof_things(t, one, plot, b->height, b);
	return one;
}

/* A tower or a house for a plot: what's thrown for it, among what suits its height. */
static Volume *building(Town *t, Plot plot, Brief *b) {
	double what = draw(b), side = side_of(plot), height = b->height;
	if (height > 1.6 && side > 0.9) {
		if (what < 0.5) return tiered(t, plot, b);
		if (what < 0.72 && side > 1.4) return on_base(t, plot, b);
		if (what > 0.9 && fabs(length_of(plot) - depth_of(plot)) < 0.3) {
			Volume *drum = walled(t, &plot, 0, height, b->shade, b->windows, b->salt);
			Volume *top = stand(drum, walled(t, (Plot[]){inset(plot, 0.2)}, height, height + 0.25, b->shade, W_NONE, b->salt));
			drum->kind = top->kind = DRUM;
			return drum;
		}
	}
	if (height > 0.8 && height < 4 && what > 0.6 && what < 0.78 && side > 0.8) return stepped(t, plot, b);
	/* One plain house, its height all it has. */
	Volume *one = walled(t, &plot, 0, height, b->shade, b->windows, b->salt);
	roof_things(t, one, plot, height, b);
	return one;
}

/* One of the towers someone puts down: taller than what's round it, and topped with something. */
static Volume *landmark(Town *t, const TowerAt *tower, double salt) {
	/* The stories over its base: how far in each is, and where it ends, as a share of its height. */
	static const struct {
		uint8_t in, to;
	} stories[4][3] = {[TOP_SPIRE] = {{16, 62}, {30, 80}}, [TOP_CROWN] = {{16, 84}, {26, 93}, {40, 100}},
		[TOP_DOME] = {{16, 45}, {34, 68}, {40, 100}}};
	const CityPlace *place = &t->city->places[tower->place];
	const Plot plot = inset(tower->plot, 0.1);
	double height = tower_height(t, place->height, tower->y), z = place->top == TOP_DOME ? height * 0.18 : place->top == TOP_CROWN ? 0.35 : 0.4;
	Volume *lowest = NULL, *under = NULL;
	if (place->top == TOP_STEPS) {
		for (int k = 0; k < 6; k++) {
			Volume *step = walled(t, (Plot[]){inset(plot, side_of(plot) * 0.4 / 6 * k)}, height * k / 6, height * (k + 1) / 6, 1, W_BANDS,
				salt + k);
			if (under) stand(under, step);
			else lowest = step;
			under = step;
		}
	} else {
		lowest = under = walled(t, &plot, 0, z, 0.8, W_BANDS, salt + 1);
		for (int k = 0; k < 3 && stories[place->top][k].to; k++) {
			double to = stories[place->top][k].to == 100 ? height : height * (stories[place->top][k].to / 100.0);
			under = stand(under, walled(t, (Plot[]){inset(plot, stories[place->top][k].in / 100.0)}, z, to, 1, k < 2 ? W_STRIPS : W_NONE, salt));
			if (place->top == TOP_DOME && k) under->kind = k == 1 ? DRUM : DOME;
			z = to;
		}
		if (place->top == TOP_SPIRE) under->roof = POINT, under->pitch = height * 0.2;
	}
	lowest->place = tower->place;
	return lowest;
}

/* --- Trees --- */

static void put_volume(Town *t, Volume *one, double away) { ADD(t->arena, t->standing, t->standing_count,
	(Standing){.volume = one, .away = away}); }

/* A tree of one of the city's sorts, or none where it has none: `large` is how large it's thrown. */
static void put_tree(Town *t, int sort, double i, double j, double wide, double large) {
	static const uint8_t looks[3][3] = {{100, 34, 14}, {100, 60, 35}, {70, 60, 32}}; /* how wide, how tall and how much more */
	if (sort < 0) return;
	const CitySort *own = &t->city->sorts[CITY_TREES].at[sort];
	const uint8_t *is = looks[own->kind];
	ADD(t->arena, t->standing, t->standing_count, (Standing){NULL, i + j, i, j, wide * (is[0] / 100.0) * own->size,
		(is[1] / 100.0 + large * (is[2] / 100.0)) * own->size, sort});
}

/* What stands from so far on in the list, from the front. */
static void front_first(Town *t, int from) {
	int count = t->standing_count - from;
	if (count < 2) return;
	Ordered *order = arena_alloc(t->arena, (size_t)count * sizeof *order);
	Standing *before = arena_alloc(t->arena, (size_t)count * sizeof *before), *some = t->standing + from;
	memcpy(before, some, (size_t)count * sizeof *before);
	for (int i = 0; i < count; i++) order[i] = (Ordered){-before[i].away, i};
	order_up(order, count);
	for (int i = 0; i < count; i++) some[i] = before[order[i].at];
}

static void trees_in(Block *b, Plot plot, double apart, double share) {
	int columns = (int)floor(length_of(plot) / apart), rows = (int)floor(depth_of(plot) / apart);
	/* Taken from the front, along the way it's looked at. */
	for (int away = 0; away <= columns + rows - 2; away++) {
		for (int k = away - rows + 1 > 0 ? away - rows + 1 : 0; k <= away && k < columns; k++) {
			int column = columns - 1 - k, row = rows - 1 - (away - k);
			Rng own = own_random(b->t->seed, b->a * 97 + column, b->b * 89 + row, 5);
			double is_in = rng_next(&own), x = rng_next(&own), y = rng_next(&own), large = rng_next(&own);
			if (is_in >= share * b->t->city->greenery * 1.4) continue;
			put_tree(b->t, b->tree_sort, plot.i0 + (column + 0.5 + (x - 0.5) * 0.5) * length_of(plot) / columns,
				plot.j0 + (row + 0.5 + (y - 0.5) * 0.5) * depth_of(plot) / rows, apart * (0.26 + large * 0.12), large);
		}
	}
}

/* In a row along the edges of a plot. */
static void trees_round(Block *b, Plot plot, double apart) {
	Town *t = b->t;
	int from = t->standing_count;
	int columns = (int)fmax(js_round(length_of(plot) / apart), 1), rows = (int)fmax(js_round(depth_of(plot) / apart), 1);
	if (t->city->greenery <= 0.08) return;
	for (int column = 0; column <= columns; column++)
		for (int row = 0; row <= rows; row++)
			if (column == 0 || row == 0 || column == columns || row == rows)
				put_tree(t, b->tree_sort, lerp(plot.i0, plot.i1, (double)column / columns), lerp(plot.j0, plot.j1, (double)row / rows),
					apart * 0.32, 0.5);
	front_first(t, from);
}

/* --- Blocks --- */

static double height_at(const Block *b, Plot plot, double share) {
	const Town *t = b->t;
	Vec at = middle_of(plot);
	double here = growth_at(t, at.x, at.y), usual = 0.42 + t->tallest * pow(here, 1.7);
	/* Where it's tall most houses stay under the few that rise over them, as a skyline does. */
	double height = usual * lerp(1, lerp(0.7 + share * 0.6, 0.4 + pow(share, 1.6) * 1.25, here), t->p->stray);
	/* A tall house cut off by the picture's edge looks like a mistake; low ones just go on past it. */
	double room = fmax(fmax(view_at(&t->view, plot.i0, plot.j0, 0).y / t->view.rise - 0.6, t->tallest * 0.4), 1);
	return fmin(height, room * lerp(0.86, 1, share));
}

/* From the lowest buildings' at 0 to the tallest's at 1. */
static double shade_of(const Block *b, double height) {
	double tallest = b->t->tallest;
	if (b->t->city->by_quarter) return held(b->quarter * 0.85 + height / tallest * 0.25, 0, 1);
	return held(pow(height / (tallest * 0.85), 0.62) * 0.92 + (b->quarter - 0.5) * 0.55, 0, 1);
}

static Brief brief_for(const Block *b, Plot plot, int salt) {
	Brief brief = {.windows = b->windows, .detail = b->style == CITY_BLOCKS ? 0 : b->t->city->detail,
		.rng = own_random(b->t->seed, b->a * 64 + js_round(plot.i0 - b->block.i0) * 8, b->b * 64 + js_round(plot.j0 - b->block.j0) * 8, salt)};
	brief.height = height_at(b, plot, rng_next(&brief.rng));
	brief.shade = brief.roof_shade = shade_of(b, brief.height);
	brief.salt = salt_of(&brief.rng);
	return brief;
}

/* A house as those beside it are. */
static void put_alike(const Block *b, Plot plot, double height, double shade, double salt) {
	Brief brief = {height, shade, shade, b->t->city->detail, salt, b->windows, true, {0}};
	put_volume(b->t, building(b->t, plot, &brief), 0);
}

enum Filling { AS_BUILDINGS, AS_BLOCKS, AS_HALLS };

/* A plot cut in two again and again, each part so many plots a side at most, and built up: the front one first. */
static void fill_parts(Block *b, Plot plot, double most, enum Filling how) {
	double length = length_of(plot), depth = depth_of(plot), longer = fmax(length, depth), share = rng_next(&b->rng), stops = rng_next(&b->rng);
	if (longer <= 1.01 || (longer <= most + 0.01 && stops < 0.75)) {
		Brief brief = brief_for(b, plot, 1);
		plot = inset(plot, how == AS_HALLS ? 0.12 : 0.07);
		if (how == AS_HALLS) brief.height = 0.5 + brief.height * 0.12;
		put_volume(b->t, how == AS_HALLS ? hall(b->t, plot, &brief) : how == AS_BUILDINGS ? building(b->t, plot, &brief) :
			walled(b->t, &plot, 0, brief.height, brief.shade, W_FEW, brief.salt), 0);
		return;
	}
	double cut = held(js_round(longer * (0.3 + share * 0.4)), 1, fmax(longer - 1, 1));
	Plot front = plot, back = plot;
	if (length >= depth) front.i0 = back.i1 = plot.i0 + cut;
	else front.j0 = back.j1 = plot.j0 + cut;
	fill_parts(b, front, most, how);
	fill_parts(b, back, most, how);
}

#define PATCH(b, list, ...) plot_add((b)->t->arena, &(b)->t->list, (Plot[]){__VA_ARGS__})

/* Houses along all four sides, one height and one look, and a garden in the middle. */
static void fill_yard(Block *b, Plot plot) {
	const Plot yard = inset(plot, 0.95);
	b->is_alike = true;
	PATCH(b, lawns, yard);
	Brief brief = brief_for(b, plot, 2);
	double low = held(brief.height, 0.6, 2.2);
	const Plot wings[4] = {{yard.i1, plot.j0, plot.i1, plot.j1}, {plot.i0, yard.j1, yard.i1 - 0.02, plot.j1},
		{yard.i0 + 0.02, plot.j0, yard.i1 - 0.02, yard.j0}, {plot.i0, plot.j0, yard.i0, yard.j1 - 0.02}};
	for (int k = 0; k < 4; k++) {
		if (k == 2) trees_in(b, inset(yard, 0.05), 0.5, 0.75);
		double rises = rng_next(&brief.rng) < 0.3 ? 0.34 : 0;
		put_alike(b, wings[k], low + rises, brief.shade + rises * 0.12, brief.salt + k);
	}
}

/* Long houses side by side, all alike, with green between them. */
static void fill_slabs(Block *b, Plot plot) {
	bool along_i = b->way < 0.5;
	double across = along_i ? depth_of(plot) : length_of(plot);
	int count = (int)fmax(js_round(across / 1.35), 1);
	double step = across / count;
	b->is_alike = true;
	PATCH(b, lawns, plot);
	Brief brief = brief_for(b, plot, 2);
	double climbs = (rng_next(&brief.rng) - 0.5) * b->t->p->stray * 0.7;
	for (int k = count - 1; k >= 0; k--) {
		double from = k * step + 0.08, to = from + step * 0.58, tall = fmax(brief.height * (1 + climbs * (k - (count - 1) / 2.0)), 0.5);
		Plot part = plot, green = plot;
		if (along_i) part.j0 = plot.j0 + from, part.j1 = plot.j0 + to, green.j0 = plot.j0 + to + 0.05, green.j1 = plot.j0 + (k + 1) * step;
		else part.i0 = plot.i0 + from, part.i1 = plot.i0 + to, green.i0 = plot.i0 + to + 0.05, green.i1 = plot.i0 + (k + 1) * step;
		trees_in(b, green, fmin(step * 0.36, 0.48), 0.6);
		put_alike(b, part, tall, shade_of(b, tall), brief.salt + k);
	}
}

/* Two rows of small houses with a ridge, back to back, their gardens between. */
static void fill_rows(Block *b, Plot plot) {
	Town *t = b->t;
	bool along_i = length_of(plot) >= depth_of(plot);
	double lengthwise = along_i ? length_of(plot) : depth_of(plot), deep = fmin((along_i ? depth_of(plot) : length_of(plot)) * 0.36, 1);
	int count = (int)fmax(js_round(lengthwise / 0.72), 2);
	PATCH(b, lawns, plot);
	double height = brief_for(b, plot, 2).height, shade = shade_of(b, 0.5);
	for (int front = 1; front >= 0; front--) {
		for (int k = count - 1; k >= 0; k--) {
			double from = k * lengthwise / count + 0.05, to = (k + 1) * lengthwise / count - 0.05;
			Plot part = plot;
			if (along_i) part.i0 = plot.i0 + from, part.i1 = plot.i0 + to;
			else part.j0 = plot.j0 + from, part.j1 = plot.j0 + to;
			if (along_i && front) part.j0 = plot.j1 - deep;
			else if (along_i) part.j1 = plot.j0 + deep;
			else if (front) part.i0 = plot.i1 - deep;
			else part.i1 = plot.i0 + deep;
			Brief brief = {.shade = shade, .detail = t->city->detail, .windows = W_FEW,
				.rng = own_random(t->seed, b->a * 31 + k, b->b * 37 + front, 7)};
			brief.height = held(height * 0.7, 0.36, 0.8) + rng_next(&brief.rng) * 0.12 * t->p->stray;
			brief.roof_shade = held(shade + 0.26 + rng_next(&brief.rng) * 0.12, 0, 1);
			brief.salt = salt_of(&brief.rng);
			put_volume(t, house(t, part, &brief, along_i ? RIDGE_I : RIDGE_J), 0);
		}
		if (!front) break;
		Plot green = plot;
		if (along_i) green.j0 += deep + 0.05, green.j1 = plot.j1 - deep - 0.05;
		else green.i0 += deep + 0.05, green.i1 = plot.i1 - deep - 0.05;
		trees_in(b, green, 0.48, 0.6);
	}
}

/* Houses wall to wall, every roof with a ridge. */
static void town_wing(Block *b, Plot part, uint8_t along, double low, int salt) {
	Town *t = b->t;
	Rng own = own_random(t->seed, b->a * 41 + salt, b->b * 43, 8);
	for (double from = along == RIDGE_I ? length_of(part) : depth_of(part); from > 0.05;) {
		double wide = 0.5 + rng_next(&own) * 0.65;
		if (from - wide < 0.45) wide = from;
		Plot place = part;
		if (along == RIDGE_I) place.i0 = part.i0 + from - wide, place.i1 = part.i0 + from;
		else place.j0 = part.j0 + from - wide, place.j1 = part.j0 + from;
		Brief brief = {.height = low * lerp(1, 0.72 + rng_next(&own) * 0.6, t->p->stray), .detail = t->city->detail, .windows = W_FEW};
		brief.shade = shade_of(b, brief.height) * 0.62;
		brief.roof_shade = 0.72 + rng_next(&own) * 0.2;
		brief.salt = salt_of(&own);
		brief.rng = own;
		put_volume(t, house(t, place, &brief, along), 0);
		own = brief.rng;
		from -= wide;
	}
}

/* An old town's block: houses round its yards. */
static void fill_town(Block *b, Plot plot) {
	const Plot yard = inset(plot, 0.86);
	double low = held(brief_for(b, plot, 2).height, 0.55, 1.7);
	if (side_of(yard) < 0.3) {
		town_wing(b, plot, length_of(plot) >= depth_of(plot) ? RIDGE_I : RIDGE_J, low, 1);
		return;
	}
	PATCH(b, lawns, yard);
	town_wing(b, (Plot){yard.i1, plot.j0, plot.i1, plot.j1}, RIDGE_J, low, 1);
	town_wing(b, (Plot){plot.i0, yard.j1, yard.i1, plot.j1}, RIDGE_I, low, 2);
	trees_in(b, yard, 0.45, 0.7);
	town_wing(b, (Plot){yard.i0, plot.j0, yard.i1, yard.j0}, RIDGE_I, low, 3);
	town_wing(b, (Plot){plot.i0, plot.j0, yard.i0, yard.j1}, RIDGE_J, low, 4);
}

static void fill_plot(Block *b, Plot plot) {
	if (b->style == CITY_BLOCKS) fill_parts(b, plot, 1.5, AS_BLOCKS);
	else if (b->style == CITY_OLD_TOWN) fill_town(b, plot);
	else if (b->growth > 0.42) fill_parts(b, plot, 2, AS_BUILDINGS);
	else if (side_of(plot) >= 2.6 && b->sort < 0.3) fill_yard(b, plot);
	else if (b->sort < 0.55 && fmax(length_of(plot), depth_of(plot)) >= 2) fill_slabs(b, plot);
	else if (b->growth < 0.2 && b->sort < 0.82) fill_rows(b, plot);
	else if (b->growth < 0.26 && b->sort > 0.9) {
		PATCH(b, lawns, plot);
		fill_parts(b, plot, 2.4, AS_HALLS);
	} else fill_parts(b, plot, 1.6, AS_BUILDINGS);
}

/* What's left of a plot round another inside it: two parts before it and two after it, from the front. */
static void round_of(Plot whole, Plot inner, Plot parts[4]) {
	parts[0] = parts[3] = whole;
	parts[0].i0 = inner.i1;
	parts[1] = (Plot){inner.i0, inner.j1, inner.i1, whole.j1};
	parts[2] = (Plot){inner.i0, whole.j0, inner.i1, inner.j0};
	parts[3].i1 = inner.i0;
}
static bool is_room(Plot p) { return length_of(p) > 0.4 && depth_of(p) > 0.4; }

static bool is_here(const Block *b, const TowerAt *tower) { return tower->a == b->a && tower->b == b->b; }

/* A plot built up as its block is, round the towers someone put in it: those of its own among `left`. */
static void fill(Block *b, Plot plot, uint32_t left) {
	Town *t = b->t;
	int at = 0;
	while (at < t->tower_count && !(left >> at & 1)) at++;
	if (at == t->tower_count) {
		fill_plot(b, plot);
		return;
	}
	const TowerAt *tower = &t->towers[at];
	Plot parts[4];
	round_of(plot, tower->plot, parts);
	for (int k = 0; k < 4; k++) {
		if (k == 2) {
			const Laid *place = &t->places[tower->place];
			Rng own = own_random(t->seed, place->i * 10, place->j * 10, 9);
			put_volume(t, landmark(t, tower, salt_of(&own)), 0);
		}
		if (!is_room(parts[k])) continue;
		uint32_t inside = 0;
		for (int i = at + 1; i < t->tower_count; i++) {
			const Plot *one = &t->towers[i].plot, *part = &parts[k];
			if ((left >> i & 1) && one->i0 >= part->i0 - 0.01 && one->i1 <= part->i1 + 0.01 && one->j0 >= part->j0 - 0.01 &&
				one->j1 <= part->j1 + 0.01)
				inside |= 1u << i;
		}
		fill(b, parts[k], inside);
	}
}

/* --- Open ground --- */

/* A field to play on, with its lines, and trees round it. */
static void fill_pitch(Block *b, Plot inside) {
	PATCH(b, lawns, inside);
	const Plot field = inset(inside, 0.55);
	if (side_of(field) < 0.8) {
		trees_in(b, inside, 0.62, 0.5);
		return;
	}
	/* What a line goes round, as hundredths along the field and across it. */
	static const uint8_t rounds[4][4] = {{0, 0, 50, 100}, {50, 0, 100, 100}, {0, 25, 17, 75}, {83, 25, 100, 75}};
	bool along_i = length_of(field) >= depth_of(field);
	const double line = 0.045;
	for (int k = 0; k < 4; k++) {
		double r[4];
		for (int i = 0; i < 4; i++) r[i] = rounds[k][i] / 100.0;
		Plot p = along_i ? part_of(field, r[0], r[1], r[2], r[3]) : part_of(field, r[1], r[0], r[3], r[2]);
		PATCH(b, paths, (Plot){p.i0 - line, p.j0 - line, p.i0 + line, p.j1 + line});
		PATCH(b, paths, (Plot){p.i1 - line, p.j0 - line, p.i1 + line, p.j1 + line});
		PATCH(b, paths, (Plot){p.i0 - line, p.j0 - line, p.i1 + line, p.j0 + line});
		PATCH(b, paths, (Plot){p.i0 - line, p.j1 - line, p.i1 + line, p.j1 + line});
	}
	trees_round(b, inset(inside, 0.2), 0.5);
}

static bool is_clear(const Block *b, Plot one, double by) {
	for (int i = 0; i < b->t->tower_count; i++) {
		const TowerAt *tower = &b->t->towers[i];
		const Plot *p = &tower->plot;
		if (is_here(b, tower) && !(one.i1 < p->i0 - by || one.i0 > p->i1 + by || one.j1 < p->j0 - by || one.j0 > p->j1 + by)) return false;
	}
	return true;
}

/* The square an old town keeps open round its towers, so they stand free of the roofs. */
static void fill_round_towers(Block *b, Plot inside) {
	Town *t = b->t;
	int first = -1, from = t->standing_count;
	PATCH(b, lawns, inside);
	for (int i = 0; i < t->tower_count; i++) {
		if (!is_here(b, &t->towers[i])) continue;
		if (first < 0) first = i;
		PATCH(b, paths, inset(t->towers[i].plot, -0.3));
	}
	/* A fountain beside the first, where there's room for one: the largest there can be. */
	Plot parts[4], pool = {0};
	double largest = 0.3;
	round_of(inset(inside, 0.4), inset(t->towers[first].plot, -0.3), parts);
	for (int k = 0; k < 4; k++) {
		Vec at = middle_of(parts[k]);
		double half = fmin(side_of(parts[k]), 1.8) * 0.3;
		Plot one = {at.x - half, at.y - half, at.x + half, at.y + half};
		if (is_room(parts[k]) && half > largest && is_clear(b, one, 0.3)) largest = half, pool = one;
	}
	if (largest > 0.3) {
		PATCH(b, paths, inset(pool, -0.16));
		PATCH(b, pools, pool);
	}
	trees_round(b, inset(inside, 0.2), 0.42);
	int kept = from;
	for (int i = from; i < t->standing_count; i++) {
		const Standing one = t->standing[i];
		if (is_clear(b, (Plot){one.i, one.j, one.i, one.j}, 0.25)) t->standing[kept++] = one;
	}
	/* The room there was is still there: the list only gets longer from here. */
	t->standing_count = kept;
	for (int i = first; i < t->tower_count; i++) {
		const TowerAt *tower = &t->towers[i];
		if (!is_here(b, tower)) continue;
		const Laid *place = &t->places[tower->place];
		Rng own = own_random(t->seed, place->i * 10, place->j * 10, 9);
		put_volume(t, landmark(t, tower, salt_of(&own)), (tower->plot.i0 + tower->plot.i1 + tower->plot.j0 + tower->plot.j1) / 2);
	}
	front_first(t, from);
}

/* An open square: a grove, a field to play on, or a lawn or paving round a fountain. */
static void fill_square(Block *b, Plot inside) {
	if (b->rhythm < 0.42) {
		PATCH(b, lawns, inside);
		trees_in(b, inside, 0.62, 0.62);
		return;
	}
	if (b->rhythm < 0.62) {
		fill_pitch(b, inside);
		return;
	}
	Vec at = middle_of(inside);
	double half = side_of(inside) * 0.2;
	const Plot pool = {at.x - half, at.y - half, at.x + half, at.y + half};
	if (b->rhythm < 0.82) {
		PATCH(b, lawns, inside);
		PATCH(b, paths, (Plot){at.x - 0.12, inside.j0, at.x + 0.12, inside.j1});
		PATCH(b, paths, (Plot){inside.i0, at.y - 0.12, inside.i1, at.y + 0.12});
	} else {
		PATCH(b, paths, inset(inside, 0.55));
	}
	PATCH(b, paths, inset(pool, -0.14));
	PATCH(b, pools, pool);
	trees_round(b, inset(inside, 0.24), 0.52);
}

bool block_build(Town *t, Plot block, int a, int bb, int style) {
	Block b = {.t = t, .block = block, .style = style, .a = a, .b = bb, .rng = own_random(t->seed, a, bb, 3)};
	static const uint8_t windows[] = {W_GRID, W_GRID, W_BANDS, W_STRIPS, W_FEW};
	b.sort = rng_next(&b.rng);
	b.windows = windows[pick_by(rng_next(&b.rng), 5)];
	if (style == CITY_BLOCKS) b.windows = W_FEW;
	b.way = rng_next(&b.rng);
	double is_empty = rng_next(&b.rng);
	b.rhythm = rng_next(&b.rng);
	/* Trees of one sort stand together. */
	Rng own = own_random(t->seed, a, bb, 14);
	b.tree_sort = sort_dealt(&t->city->sorts[CITY_TREES], ~0u, rng_next(&own));
	Vec at = middle_of(block);
	b.growth = growth_at(t, at.x, at.y);
	b.quarter = quarter_at(t, at.x, at.y);
	uint32_t towers = 0;
	for (int i = 0; i < t->tower_count; i++) towers |= (uint32_t)is_here(&b, &t->towers[i]) << i;
	const Plot inside = inset(block, 0.14);
	/* Blocks go one by one as the city empties, those left staying as they were, and the middle of it last. */
	if (style == CITY_OLD_TOWN && towers) fill_round_towers(&b, inside);
	else if (towers || is_empty < 0.1 + t->city->fullness * (0.88 + b.growth * 0.25)) fill(&b, inside, towers);
	else fill_square(&b, inside);
	return b.is_alike;
}

/* A park's block: trees in groves, paths across it and now and then a pond. A lake's has only the towers in it. */
void green_build(Town *t, Plot block, int a, int bb, int place) {
	Block b = {.t = t, .a = a, .b = bb, .rng = own_random(t->seed, a, bb, 11)};
	const CitySorts *trees = &t->city->sorts[CITY_TREES];
	const int from = t->standing_count, main = sort_dealt(trees, ~0u, rng_next(&b.rng));
	int columns = (int)floor(length_of(block) / 0.5), rows = (int)floor(depth_of(block) / 0.5);
	double path_i = lerp(block.i0, block.i1, 0.3 + rng_next(&b.rng) * 0.4), path_j = lerp(block.j0, block.j1, 0.3 + rng_next(&b.rng) * 0.4);
	if (t->city->places[place].kind == PLACE_PARK) {
		Plot pond = {INFINITY, INFINITY, -INFINITY, -INFINITY};
		if (rng_next(&b.rng) < 0.5 && columns > 5 && rows > 5) {
			pond = part_of((Plot){block.i0, block.j0, path_i, path_j}, 0.18, 0.18, 0.82, 0.82);
			PATCH(&b, pools, pond);
		}
		PATCH(&b, paths, (Plot){path_i - 0.09, block.j0, path_i + 0.09, block.j1});
		PATCH(&b, paths, (Plot){block.i0, path_j - 0.09, block.i1, path_j + 0.09});
		for (int column = 0; column < columns; column++) {
			for (int row = 0; row < rows; row++) {
				Rng own = own_random(t->seed, a * 97 + column, bb * 89 + row, 12);
				double is_in = rng_next(&own), x = rng_next(&own), y = rng_next(&own), large = rng_next(&own), is_other = rng_next(&own);
				double i = block.i0 + (column + 0.5 + (x - 0.5) * 0.7) * length_of(block) / columns;
				double j = block.j0 + (row + 0.5 + (y - 0.5) * 0.7) * depth_of(block) / rows;
				/* Thick in some places and open in others. */
				double grove = 0.5 + 0.5 * sin(i * 1.3 + t->seed) * cos(j * 1.1 - t->seed * 0.7);
				if (is_in >= t->city->greenery * (0.25 + grove * 1.1) || fmin(fabs(i - path_i), fabs(j - path_j)) < 0.24 ||
					(i > pond.i0 - 0.2 && i < pond.i1 + 0.2 && j > pond.j0 - 0.2 && j < pond.j1 + 0.2) || !is_clear(&b, (Plot){i, j, i, j}, 0.2))
					continue;
				/* Mostly of one sort, with a few others among them. */
				put_tree(t, is_other < 0.2 ? sort_dealt(trees, ~0u, rng_next(&own)) : main, i, j, 0.15 + large * 0.09, large);
			}
		}
	}
	for (int i = 0; i < t->tower_count; i++)
		if (is_here(&b, &t->towers[i])) put_volume(t, landmark(t, &t->towers[i], salt_of(&b.rng)), t->towers[i].plot.i1 + t->towers[i].plot.j1);
	front_first(t, from);
}
