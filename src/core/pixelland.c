#include <string.h>

#include "own.h"
#include "pixel_parts.h"

/* A landscape as pixel art. It's painted from the back to the front on a screen of whole pixels, each a step on a ramp of the
 * pattern's own colours. The sky and the land's layers come first, each layer knowing where its ground is at every column, and then
 * what stands on it. */

#define SKY_GLOW 0.4 /* how far the light of the sun or moon spreads through the sky */

/* --- The sky --- */

static void paint_stars(const Land *l) {
	uint32_t seed = l->seed;
	double stars = l->hour.stars * l->land->star_amount;
	int steps = bigger(steps_of(l, RAMP_SKY), 1);
	/* A star at most to each square of a grid, so none crowd each other. */
	int apart = bigger(whole(l->unit / 22), 3);
	for (int j = 0; stars > 0 && j * apart < l->horizon; j++)
		for (int i = 0; i * apart < l->columns; i++) {
			int x = floored((i + 0.12 + chance(seed, i, j + 500) * 0.76) * apart), y = floored((j + 0.12 + chance(seed, i, j + 900) * 0.76) * apart);
			double high = most(1 - (double)y / bigger(l->horizon, 1), 0), luck = chance(seed, i, j + 1300);
			if (x >= l->columns || y >= l->horizon || luck > stars * 0.75 * pow(high, 0.7)) continue;
			double under = (double)l->level[y * l->columns + x];
			double level = js_round(least(under + (luck < stars * 0.16 * high ? steps : most(steps / 2.0, 1)), steps));
			/* Each goes faint for a moment, some more often than others, and out at the middle of it. */
			double spell = spell_of(l->flow, 1 + floored(chance(seed, i, j + 1700) * 3), chance(seed, i, j + 2100), 0.12);
			if (level - under < 0.8 || (spell > 0.25 && spell < 0.75)) continue;
			set_sky(l, x, y, level);
			if (luck >= stars * 0.035 * high || l->unit <= 70 || spell >= 0) continue;
			for (int arm = 0; arm < 4; arm++)
				set_sky(l, x + (arm == 0) - (arm == 1), y + (arm == 2) - (arm == 3), least(js_round(under) + 1, steps));
		}
}

static void paint_sky(const Land *l) {
	int steps = bigger(steps_of(l, RAMP_SKY), 1);
	double far = l->unit * (0.35 + SKY_GLOW * 0.5);
	for (int y = 0; y < smaller(l->horizon + 1, l->rows); y++) {
		double tone = sky_tone_at(l, y), level = stepped_sky(l, tone);
		for (int x = 0; x < l->columns; x++) {
			/* Rings of light round the sun, a step at a time. */
			double lift = 0;
			for (int i = 0; i < l->light_count; i++) {
				const PixelLight *one = &l->lights[i];
				/* The glow of one that has gone down goes after it. */
				double share = clamp(1 - (one->y - l->horizon) / (far * 0.45), 0, 1), away = hypot(x - one->x, (y - one->y) * 1.15);
				if (share > 0 && away < far) lift = most(lift, pow(1 - away / far, 1.6) * share * SKY_GLOW * 0.9 / sqrt(steps));
			}
			set_sky(l, x, y, lift > 0 && tone < l->hour.low ? stepped_sky(l, least(tone + lift, l->hour.low)) : level);
		}
	}
	paint_stars(l);
	/* A shooting star, once in every turn, where the stars are out. */
	double out = (l->flow - 0.62) / 0.045, along = l->unit * 0.45, tail = along * 0.4 * least(1, (1 - out) * 2.5);
	if (out <= 0 || out >= 1 || l->hour.stars * l->land->star_amount < 0.25) return;
	int side = chance(l->seed, 47, 0) < 0.5 ? -1 : 1;
	double from = l->columns * (0.5 - side * (0.05 + chance(l->seed, 48, 0) * 0.3)), top = l->horizon * (0.08 + chance(l->seed, 49, 0) * 0.15);
	for (int i = 0; i < tail && along * out >= i; i++)
		set_sky(l, whole(from + side * (along * out - i)), whole(top + (along * out - i) * 0.5), bigger(steps_of(l, RAMP_SKY) - (i > tail * 0.35), 0));
}

static void paint_sun(const Land *l, const PixelThing *thing) {
	/* A moon's craters: where each is and how wide, in hundredths of its radius. */
	static const int8_t craters[][3] = {{-30, -35, 26}, {35, 10, 20}, {-15, 45, 17}, {30, -50, 11}, {-60, 12, 12}};
	int steps = steps_of(l, RAMP_SKY), cx = whole(thing->x * l->columns), cy = whole(thing->y * l->rows), side = thing->is_flipped ? -1 : 1;
	double r = most(thing->size * l->unit / 2, 1.2), dim = most(steps - 1, least(settled(l, l->hour.low * steps), steps));
	bool is_moon = thing->sort == THING_MOON;
	int look = thing->look != LOOKS_AUTO ? thing->look : is_moon && chance(l->seed, 77, 0) < 0.55 ? LOOKS_CRESCENT : LOOKS_FULL;
	/* Bars cut from its lower half, thicker the lower they are. */
	int bar = bigger(whole(r * 0.2), 2);
	for (int dy = -floored(r); dy <= r; dy++) {
		int half = floored(sqrt(r * r - dy * dy));
		if (look == LOOKS_STRIPED && dy > 0 && (double)(dy % bar) / bar < 0.2 + dy / r * 0.4) continue;
		for (int dx = -half; dx <= half; dx++) {
			if (look == LOOKS_CRESCENT && hypot(dx + side * r * 0.5, dy + r * 0.18) < r * 0.88) continue;
			bool is_crater = false;
			for (int i = 0; i < 5 && is_moon && look == LOOKS_FULL && r > 4; i++)
				is_crater |= hypot(dx / r - craters[i][0] / 100.0 * side, dy / r - craters[i][1] / 100.0) < craters[i][2] / 100.0;
			set_sky(l, cx + dx, cy + dy, is_crater ? dim : steps);
		}
	}
}

/* A cloud, on its way with the wind: it comes up out of nothing, is whole for a while and is worn away from its ends in, as another
 * takes its place behind it. At rest it's the first alone, whole and where it was put. */
static void paint_cloud(const Land *l, const PixelThing *thing) {
	const double WAY = 0.2; /* how far the wind takes it in a turn, as a share of the picture */
	int steps = steps_of(l, RAMP_SKY), flip = thing->is_flipped ? -1 : 1, way = chance(l->seed, 78, 0) < 0.5 ? -1 : 1;
	uint32_t own = seed_of_thing(l, thing);
	/* Those of one sky are of one sort, and go one way. */
	bool is_flat = thing->look == LOOKS_AUTO ? chance(l->seed, 79, 0) < 0.5 : thing->look == LOOKS_FLAT;
	double wide = thing->size * l->unit;
	for (int is_next = l->flow > 0; is_next >= 0; is_next--) {
		double along = wrapped(l->flow + (is_next ? 0 : 0.5), 1), worn = (1 - clamp(least(along, 1 - along) / 0.3, 0, 1)) * wide * 0.56;
		int cx = whole((thing->x + (along - 0.5) * WAY * way) * l->columns);
		int cy = whole(thing->y * l->rows + (is_next ? (chance(own, 41, 0) - 0.5) * l->unit * 0.06 : 0));
		/* Told from the sky it's in: at least a step lighter on top, its underside between the two. */
		double sky = sky_tone_at(l, cy) * steps, lit = clamp(most(settled(l, l->hour.cloud * steps), settled(l, sky + 1.1)), 0, steps);
		double belly = clamp(most(settled(l, l->hour.belly * steps), settled(l, sky - 0.5)), 0, most(lit - 1, 0));
		double base = lit - clamp(lit - belly - 1, 0, 1);
		CloudMap map = draw_cloud(l->arena, is_flat, wide * (is_next ? 0.75 + chance(own, 42, 0) * 0.35 : 1), own + (is_next ? 5113 : 0),
			light_at(l, cx) * flip);
		/* How far each row is left standing once its ends are worn away. */
		double *ends = arena_alloc(l->arena, (size_t)(map.high + 1) * 2 * sizeof *ends);
		for (int row = 0; row <= map.high; row++) {
			int first = map.wide, last = -1;
			for (int i = 0; i < map.wide && row < map.high; i++)
				if (map.inks[row * map.wide + i]) first = smaller(first, i), last = i;
			ends[row * 2] = map.left + first + worn;
			ends[row * 2 + 1] = map.left + last - worn;
		}
#define IS_LEFT(x, row) (x >= ends[(row) * 2] && x <= ends[(row) * 2 + 1])
		for (int row = 0; row < map.high; row++)
			for (int x = map.left; x < map.left + map.wide; x++) {
				int y = map.foot + row, ink = cloud_at(&map, x, y);
				if (!ink || !IS_LEFT(x, row)) continue;
				/* What was inside it and is its top now takes the light. */
				bool is_top = ink == CLOUD_BASE && worn > 0 && !IS_LEFT(x, row + 1) && cloud_at(&map, x, y + 1);
				set_sky(l, cx + flip * x, cy - y, ink == CLOUD_LIT || is_top ? lit : ink == CLOUD_BASE ? base : belly);
			}
	}
}

static void paint_birds(const Land *l, const PixelThing *thing) {
	uint32_t own = seed_of_thing(l, thing);
	int side = thing->is_flipped ? -1 : 1;
	/* Over the picture and out of it, and in again at the other side. */
	double each = clamp(thing->size * l->unit / 7, 3, most(l->unit * 0.06, 3)), flock = ceil(thing->count / 2 + 1) * each * 1.6;
	double lap = l->columns + flock * 2, lead = wrapped(thing->x * l->columns + flock + side * l->flow * lap, lap) - flock;
	double lift = sin(TAU * l->flow * 2) * l->unit * 0.025;
	for (int i = 0; i < thing->count; i++) {
		/* A loose wedge behind the one that leads. */
		int arm = i % 2 == 0 ? 1 : -1, back = (i + 1) / 2;
		draw_bird(l, whole(lead - side * back * each * (1.1 + chance(own, i, 61) * 0.5)),
			whole(thing->y * l->rows + lift + arm * back * each * (0.55 + chance(own, i, 62) * 0.35)), each,
			floored(chance(own, i, 63) * 4) + floored(l->flow * 96));
	}
}

/* Rain or snow, over everything. */
static void paint_fall(const Land *l, const PixelFall *fall) {
	uint32_t seed = l->seed + (uint32_t)own_place(fall->id) * 977;
	int steps = steps_of(l, RAMP_SKY), apart = bigger(whole(l->unit / (10 + fall->amount * 22)), 3);
	bool is_snow = fall->sort == FALL_SNOW;
	/* They come in over the top and go out at the foot, a whole number of times a turn. */
	int across = raised((double)l->columns / apart), down = raised((double)l->rows / apart), lap_x = across * apart, lap_y = down * apart;
	for (int j = 0; j < down; j++)
		for (int i = 0; i < across; i++) {
			double luck = chance(seed, i, j + 4000);
			int laps = is_snow ? (luck < 0.35 ? 2 : 1) : 9 + floored(luck * 4), start = floored((j + chance(seed, i, j + 3000)) * apart);
			int y = (start + floored(l->flow * laps * lap_y)) % lap_y;
			double sway = is_snow ? (sin(TAU * (l->flow * 3 + luck * 7)) - sin(TAU * luck * 7)) * l->unit * 0.012 : (start - y) / 2.0;
			int x = (int)wrapped(floored((i + chance(seed, i, j + 2000)) * apart) + whole(sway), lap_x);
			if (is_snow) {
				int wide = luck < 0.16 && l->unit > 90 ? 2 : 1;
				for (int k = 0; k < wide * wide; k++)
					set_sky(l, x + k % wide, y + k / wide, l->hour.bright > 0.5 || luck < 0.5 ? steps : bigger(steps - 1, 1));
				continue;
			}
			for (int k = 0; k < bigger(whole(l->unit * (0.015 + luck * 0.03)), 2); k++) {
				int px = x - (k >> 1), py = y + k;
				if (py < l->rows && px >= 0 && px < l->columns)
					set_sky(l, px, py, least(js_round((double)l->level[py * l->columns + px]) + 1, steps));
			}
		}
}

/* --- Everything there is to paint --- */

static bool is_low(const PixelThing *thing) {
	return thing->sort == THING_CLOUD && (thing->look == LOOKS_LOW || thing->look == LOOKS_SLOPE || thing->look == LOOKS_CREST);
}

/* Where a thing stands: the nearest layer whose ground is over its foot; one in the air comes down. */
static Standing stand_on(const Land *l, const Stretch *land, int count, const PixelThing *thing) {
	int x = within(whole(thing->x * l->columns), 0, l->columns - 1), wanted = whole(thing->y * l->rows), on = -1;
	if (thing->sort == THING_RANGE || thing->sort == THING_HILLS) return (Standing){thing, 0, smaller(wanted, l->horizon)};
	if (thing->sort == THING_BRANCH) return (Standing){thing, count - 1, wanted};
	for (int i = 0; i < count; i++) {
		if (thing->sort == THING_BOAT && land[i].sort == OF_WATER) return (Standing){thing, i, bigger(wanted, l->horizon + 1)};
		if (land[i].top[x] <= wanted) on = i;
	}
	return on < 0 ? (Standing){thing, 0, land[0].top[x]} : (Standing){thing, on, wanted};
}

/* The land as a thing goes by it: with what it's made of, and how it is, where that's its own. What it takes to work it out is given
 * back at once. */
static void paint_one(const Land *l, const Standing *standing, bool is_water) {
	const PixelThing *thing = standing->thing;
	Land own = *l;
	own.of = thing;
	if (thing->roughness >= 0) own.stray = thing->roughness;
	if (thing->growth >= 0) own.growth = thing->growth;
	if (thing->snow_cover >= 0) own.snow = thing->snow_cover;
	own.arena = arena_new();
	paint_standing(&own, standing, is_water);
	arena_free(own.arena);
}

/* Low cloud lies on the mountains, behind the hills. */
static void paint_low(const Land *l, const PixelThing *things, int count, const float *heaps, const Land *before) {
	int *tops = arena_alloc(l->arena, (size_t)l->columns * sizeof *tops);
	for (int x = 0; x < l->columns; x++)
		for (int at = x; tops[x] < l->horizon && l->ramp[at] == before->ramp[at] && l->level[at] == before->level[at]; at += l->columns) tops[x]++;
	for (int i = 0; i < count; i++) {
		const PixelThing *thing = &things[i];
		Cloud cloud = {thing->x * l->columns, thing->y * l->rows, thing->size * l->unit, seed_of_thing(l, thing), thing->is_flipped ? -1 : 1};
		if (!is_low(thing)) continue;
		if (thing->look == LOOKS_SLOPE) paint_slope_cloud(l, &cloud);
		else if (thing->look == LOOKS_CREST) paint_crest_cloud(l, heaps, &cloud, tops);
		else paint_low_cloud(l, heaps, &cloud);
	}
}

static void paint_land(Land *l, const PixelThing *things, int count) {
	size_t area = (size_t)l->columns * (size_t)l->rows;
	int layers, standing_count = 0, lows = 0;
	Stretch *land = lay_land(l, &layers);
	/* From the back to the front; a branch hangs before everything that stands. */
	Standing *standing = arena_alloc(l->arena, (size_t)(count + 1) * sizeof *standing);
	for (int i = 0; i < count; i++) {
		lows += is_low(&things[i]);
		if (things[i].sort <= THING_BIRDS) continue;
		Standing one = stand_on(l, land, layers, &things[i]);
		int at = standing_count++;
#define PLACE_OF(s) ((s).on * 2 + ((s).thing->sort == THING_BRANCH))
		for (; at > 0 && (PLACE_OF(standing[at - 1]) > PLACE_OF(one) || (PLACE_OF(standing[at - 1]) == PLACE_OF(one) && standing[at - 1].foot > one.foot)); at--)
			standing[at] = standing[at - 1];
		standing[at] = one;
	}
	find_shoals(l, standing, standing_count);

	paint_sky(l);
	memcpy(l->bare, l->level, area * sizeof *l->bare);
	for (int i = 0; i < count; i++)
		if (things[i].sort <= THING_MOON) paint_sun(l, &things[i]);
	/* Cloud lying low is of the nearest deck, or by itself under a clear sky. */
	const float *heaps = NULL;
	for (int i = 0; i < l->land->deck_count; i++) {
		const PixelDeck *deck = &l->land->decks[i];
		if (deck->cover <= 0) continue;
		heaps = overcast_of(l, deck->id, deck->layering);
		paint_overcast(l, heaps, deck);
	}
	if (lows && !heaps) heaps = overcast_of(l, "d1", 0);
	for (int i = 0; i < count; i++)
		if (things[i].sort == THING_CLOUD && !is_low(&things[i])) paint_cloud(l, &things[i]);
	for (int i = 0; i < layers; i++) {
		bool is_water = land[i].sort == OF_WATER, has_lows = i == 0 && lows;
		paint_stretch(l, &land[i]);
		Land before = *l;
		if (has_lows) {
			before.level = arena_alloc(l->arena, area * sizeof *before.level);
			before.ramp = arena_alloc(l->arena, area * sizeof *before.ramp);
			memcpy(before.level, l->level, area * sizeof *before.level);
			memcpy(before.ramp, l->ramp, area * sizeof *before.ramp);
		}
#define IS_FAR(s) ((s).thing->sort == THING_RANGE || (s).thing->sort == THING_PEAK)
		for (int k = 0; k < standing_count && has_lows; k++)
			if (standing[k].on == i && IS_FAR(standing[k])) paint_one(l, &standing[k], is_water);
		if (has_lows) paint_low(l, things, count, heaps, &before);
		for (int k = 0; k < standing_count; k++)
			if (standing[k].on == i && !(has_lows && IS_FAR(standing[k]))) paint_one(l, &standing[k], is_water);
	}
	for (int i = 0; i < count; i++)
		if (things[i].sort == THING_BIRDS) paint_birds(l, &things[i]);
	for (int i = 0; i < l->land->fall_count; i++)
		if (l->land->falls[i].sort != FALL_NONE && l->land->falls[i].amount > 0) paint_fall(l, &l->land->falls[i]);
}

/* What there is to paint on, in what light, and where the light comes from. */
static void set_out(Land *l, const Pattern *p, PixelThing *things, int *count) {
	const PixelLand *land = &p->pixel_land;
	int rested = *count;
	double *rests = arena_alloc(l->arena, (size_t)(rested + 1) * sizeof *rests);
	for (int i = 0; i <= rested; i++) rests[i] = i < rested ? things[i].x : 0.5;
	size_t area = (size_t)l->columns * (size_t)l->rows;
	l->level = arena_alloc(l->arena, area * sizeof *l->level);
	l->bare = arena_alloc(l->arena, area * sizeof *l->bare);
	l->ramp = arena_alloc(l->arena, area * sizeof *l->ramp);
	l->unit = least(l->rows, sqrt((double)l->columns * l->rows) * 0.8);
	l->horizon = within(whole(land->horizon * l->rows), 1, bigger(l->rows - 1, 1));
	l->day = turn_of(land->day_shift);
	l->flow = turn_of(p->finish.flow_shift);
	l->hour = pixel_hour(l->day > 0 ? land->hour + l->day * 24 : land->hour);
	set_thresholds(l);
	pixel_palette(l, p, things, rested);
	l->painted = arena_alloc(l->arena, (size_t)(rested + 1) * sizeof *l->painted);
	for (int i = 0; i < rested; i++)
		if (things[i].color.a) l->painted[l->painted_count++] = ramp_of_color(l, things[i].color, 0);
	/* The sky keeps its lightest colour for the sun and the clouds. */
	double lightest = 1 - 0.66 / most(steps_of(l, RAMP_SKY), 1.4);
	l->hour.low = least(l->hour.low, lightest);
	l->hour.top = least(l->hour.top, lightest);
	*count = things_at_day(l, things, rested);
	l->lights = arena_alloc(l->arena, (size_t)(*count + 1) * sizeof *l->lights);
	for (int sort = THING_SUN; sort <= THING_MOON; sort++)
		for (int i = 0; i < *count; i++)
			if (things[i].sort == sort)
				l->lights[l->light_count++] = (PixelLight){whole(things[i].x * l->columns), whole(things[i].y * l->rows),
					most(things[i].size * l->unit / 2, 1.2), whole(rests[i] * l->columns)};
	if (!l->light_count) return;
	l->lit_rest = l->lights[0].rest_x;
	l->lit_now = l->day > 0 ? light_column(l, l->unit * 0.35) : l->lights[0].x;
}

/* Which of the colours each pixel is in the end, by their order: the sky's, the land's and then those of what it's made of. */
static void resolve(const Land *l, PixelGrid *grid) {
	const Palette *p = &l->palette;
	uint16_t *at = arena_alloc(l->arena, (size_t)l->columns * (size_t)l->rows * sizeof *at), *ranks = arena_alloc(l->arena, (size_t)p->count * sizeof *ranks);
	Rgba *colors = arena_alloc(l->arena, (size_t)p->count * sizeof *colors);
	for (int i = 0; i < p->ramp_count; i++)
		for (int k = 0; k <= p->ramps[i].steps; k++) {
			int color = p->ramps[i].colors[k];
			if (ranks[color]) continue;
			colors[grid->color_count++] = p->colors[color];
			ranks[color] = (uint16_t)grid->color_count;
		}
	for (int y = 0; y < l->rows; y++)
		for (int x = 0; x < l->columns; x++) {
			int i = y * l->columns + x;
			const Ramp *ramp = &p->ramps[l->ramp[i]];
			double value = clamp((double)l->level[i], 0, ramp->steps);
			int under = floored(value + 1e-4);
			at[i] = (uint16_t)(ranks[ramp->colors[smaller(under + (value - under > threshold_at(l, x, y) + 1e-4), ramp->steps)]] - 1);
		}
	grid->at = at;
	grid->colors = colors;
}

/* Whole px, from the bottom up. */
PixelGrid pixel_screen(const Maker *m, double size) {
	enum { MOST_PIXELS = 170000 }; /* past that they're drawn larger */
	int finest = raised(sqrt(m->w * m->h / MOST_PIXELS) - 1e-6), coarsest = bigger(floored(least(m->w, m->h) / 12), 1);
	int cell = within(whole(size), bigger(finest, 1), bigger(bigger(coarsest, finest), 1));
	int columns = bigger(raised(m->w / cell - 1e-6), 1), rows = bigger(floored(m->h / cell + 1e-6), 1);
	return (PixelGrid){.cell = cell, .left = -floor((columns * cell - m->w) / 2), .top = m->h - rows * cell, .columns = columns, .rows = rows};
}

/* What's left over the first row is as most of that row is. */
void add_pixel_land(Maker *m) {
	const Pattern *p = m->p;
	int count;
	const PixelGrid screen = pixel_screen(m, p->size);
	Land l = {.arena = m->arena, .land = &p->pixel_land, .columns = screen.columns, .rows = screen.rows,
		.style = p->variant, .seed = p->seed, .stray = p->stray, .height = p->height, .growth = p->pixel_land.growth, .snow = p->pixel_land.snow_cover,
		.count = p->count};
	PixelThing *things = pixel_things(m->arena, p, &count);
	set_out(&l, p, things, &count);
	paint_land(&l, things, count);
	PixelGrid *grid = arena_alloc(m->arena, sizeof *grid);
	*grid = screen;
	resolve(&l, grid);
	int *found = arena_alloc(m->arena, (size_t)grid->color_count * sizeof *found), most_of = grid->at[0];
	for (int x = 0; x < l.columns; x++) found[grid->at[x]]++;
	for (int x = 0; x < l.columns; x++)
		if (found[grid->at[x]] > found[most_of]) most_of = grid->at[x];
	add_backdrop(m);
	m->scene.items[m->scene.count - 1].color = m->scene.background = grid->colors[most_of];
	add_item(m, I_PIXELS, grid->colors[0])->grid = grid;
}
