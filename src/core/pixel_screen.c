#include <string.h>

#include "pixel_parts.h"

/* The screen a Pixel land is painted on, its colours, its hours and how it moves. */

/* --- Luck --- */

double chance(uint32_t seed, int a, int b) {
	uint32_t h = seed * 374761393u + (uint32_t)a * 668265263u + (uint32_t)b * 506952121u;
	h = (h ^ h >> 13) * 1274126177u;
	h = (h ^ h >> 16) * 2246822519u;
	return (h ^ h >> 15) / 4294967296.0;
}

static double smooth(double t) { return t * t * (3 - 2 * t); }

double wave_of(uint32_t seed, double x) {
	int i = floored(x);
	double a = chance(seed, i, 0), b = chance(seed, i + 1, 0);
	return a + (b - a) * smooth(x - i);
}

double bumps_at(Bumps *b, double x, double y) {
	int i = floored(x), j = floored(y);
	double *held = b->held;
	if (!b->holds || i != b->x || j != b->y) {
		bool is_next = b->holds && i == b->x + 1 && j == b->y;
		held[0] = is_next ? held[1] : chance(b->seed, i, j);
		held[2] = is_next ? held[3] : chance(b->seed, i, j + 1);
		held[1] = chance(b->seed, i + 1, j);
		held[3] = chance(b->seed, i + 1, j + 1);
		b->x = i, b->y = j, b->holds = true;
	}
	double u = smooth(x - i), top = held[0] * (1 - u) + held[1] * u, under = held[2] * (1 - u) + held[3] * u;
	return top + (under - top) * smooth(y - j);
}

/* --- The hours --- */

#define NIGHT {0, 0.36, 0, 0.2, 0.2, 0.42, 0.42, 0.2, 1, 1}
#define DAWN {0.34, 0.98, 0.04, 0.62, 0.24, 0.72, 1, 0.72, 0.12, 1}
#define DAY {0.5, 0.84, 0.12, 0.56, 0.3, 1, 1, 0.78, 0, 0}
#define DUSK {0.02, 0.84, 0, 0.42, 0.22, 0.56, 0.94, 0.6, 0.45, 1}

/* The hours that look like one of those, and between which one turns into the next. */
PixelHour pixel_hour(double time) {
	enum { HOURS = 10, PARTS = sizeof(PixelHour) / sizeof(double) };
	static const float from[HOURS] = {0, 4, 6, 7, 10, 15.5f, 18.5f, 19.5f, 21.5f, 24};
	static const uint8_t which[HOURS] = {0, 0, 1, 1, 2, 2, 3, 3, 0, 0};
	static const double looks[][PARTS] = {NIGHT, DAWN, DAY, DUSK};
	double hour = time == 24 ? 24 : wrapped(time, 24);
	int next = 1;
	while (from[next] < hour) next++;
	double share = (hour - (double)from[next - 1]) / ((double)from[next] - (double)from[next - 1]);
	double parts[PARTS];
	for (int i = 0; i < PARTS; i++) parts[i] = lerp(looks[which[next - 1]][i], looks[which[next]][i], share);
	return (PixelHour){parts[0], parts[1], parts[2], parts[3], parts[4], parts[5], parts[6], parts[7], parts[8], parts[9]};
}

bool pixel_moon_up(double hour) { return hour < 5 || hour > 20.5; }

/* --- The colours --- */

enum { SKY_COLORS = 5, OWN_LAND_FROM = 7 }; /* how many the sky takes where the land has some of its own */

static Lab mixed(Lab a, Lab b, double t) { return (Lab){lerp(a.l, b.l, t), lerp(a.a, b.a, t), lerp(a.b, b.b, t)}; }

/* Whether a screen can show it: past that, its channels are cut off and its hue drifts. */
static bool is_shown(Lab c) {
	double l = c.l + 0.3963377774 * c.a + 0.2158037573 * c.b, m = c.l - 0.1055613458 * c.a - 0.0638541728 * c.b,
		s = c.l - 0.0894841775 * c.a - 1.291485548 * c.b;
	l *= l * l, m *= m * m, s *= s * s;
	const double channels[3] = {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
		-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s, -0.0041960863 * l - 0.7034186147 * m + 1.707614701 * s};
	bool shown = true;
	for (int i = 0; i < 3; i++) shown &= channels[i] >= -0.00002 && channels[i] <= 1.0002;
	return shown;
}

/* As strong as it can be shown, if it's stronger. */
static Rgba shown_color(Lab c) {
	c.l = clamp(c.l, 0, 1);
	double chroma = hypot(c.a, c.b);
	if (chroma > 0) {
		double low = 0, high = 0.4;
		for (int step = 0; step < 14; step++) {
			double middle = (low + high) / 2;
			if (is_shown((Lab){c.l, c.a / chroma * middle, c.b / chroma * middle})) low = middle;
			else high = middle;
		}
		if (chroma > low) c.a *= low / chroma, c.b *= low / chroma;
	}
	return color_of_lab(c, 255);
}

/* A colour's tones, from deep shade to full light: the one picked is the fourth. Shade leans to blue and light to yellow, as it
 * does under a sky. */
static void tones_of(Rgba color, Lab tones[TONES]) {
	static const double darker[] = {0.4, 0.58, 0.79, 1}, lighter[] = {0.3, 0.68};
	Lab own = color_lab(color);
	for (int i = 0; i < TONES; i++) {
		if (i < 4) {
			tones[i] = mixed(own, (Lab){0.2, -0.012, -0.05}, (1 - darker[i]) * 0.55);
			tones[i].l = own.l * darker[i];
		} else {
			tones[i] = mixed(own, (Lab){0.97, -0.004, 0.026}, lighter[i - 4]);
			tones[i].l = least(tones[i].l, 0.98);
		}
	}
}

/* What the tones of an hour are made with. */
typedef struct {
	Palette *of;
	Lab night, air;
	double bright, mist;
} Mixer;

static int add_ramp(const Mixer *m, const Lab tones[TONES], int haze) {
	static const double hazes[HAZES] = {0, 0.2, 0.4, 0.52}; /* how much of the air's colour each step farther off takes */
	double far = least(hazes[haze] * (0.55 + m->mist * 1.1), 0.9);
	Ramp *ramp = &m->of->ramps[m->of->ramp_count];
	ramp->steps = TONES - 1;
	for (int i = 0; i < TONES; i++) {
		ramp->colors[i] = (uint16_t)m->of->count;
		m->of->colors[m->of->count++] = shown_color(mixed(mixed(tones[i], m->night, (1 - m->bright) * 0.85), m->air, far));
	}
	return m->of->ramp_count++;
}

static bool same_color(Rgba a, Rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static void add_own_ramps(const Mixer *m, Rgba color, int from, int to) {
	Lab tones[TONES];
	Palette *p = m->of;
	if (!color.a) return;
	tones_of(color, tones);
	for (int haze = from; haze < to; haze++) {
		bool known = false;
		for (int i = 0; i < p->thing_count && !known; i++) known = p->things[i].haze == haze && same_color(p->things[i].color, color);
		if (!known) p->things[p->thing_count++] = (OwnRamp){color, haze, add_ramp(m, tones, haze)};
	}
}

/* Some of the pattern's colours from dark to light. */
static void sort_ramp(Ramp *ramp, const Rgba *colors, int from, int to) {
	int count = 0;
	for (int i = from; i < to; i++) {
		int at = count++;
		for (; at > 0 && color_lightness(colors[ramp->colors[at - 1]]) > color_lightness(colors[i]); at--)
			ramp->colors[at] = ramp->colors[at - 1];
		ramp->colors[at] = (uint16_t)i;
	}
	ramp->steps = count - 1;
}

static const uint8_t LAND_PAINTS[] = {PAINT_ROCK, PAINT_TREE, PAINT_GROUND};

/* By itself it's one row of colours for the sky and one for all the land. What the land is made of can each have a colour of its
 * own, which then gives a short row of tones, and the same again paler for what's far off. */
void pixel_palette(Land *l, const Pattern *p, const PixelThing *things, int count) {
	Palette *of = &l->palette;
	const PixelLand *land = l->land;
	/* Three colours of a thing's own at four distances at most, its own and those of its flowers. */
	int most_ramps = 2 + ALL_PAINTS * HAZES + count * (3 * HAZES + 1 + MOST_LOTS);
	of->ramps = arena_alloc(l->arena, (size_t)most_ramps * sizeof *of->ramps);
	of->things = arena_alloc(l->arena, (size_t)most_ramps * sizeof *of->things);
	of->colors = arena_alloc(l->arena, (size_t)(MOST_COLORS + most_ramps * TONES) * sizeof *of->colors);
	of->count = p->color_count;
	for (int i = 0; i < of->count; i++) of->colors[i] = p->colors[i];
	l->own_land = of->count >= OWN_LAND_FROM;
	sort_ramp(&of->ramps[RAMP_SKY], p->colors, 0, l->own_land ? SKY_COLORS : of->count);
	sort_ramp(&of->ramps[RAMP_LAND], p->colors, l->own_land ? SKY_COLORS : 0, of->count);
	of->ramp_count = 2;

	const Ramp *sky = &of->ramps[RAMP_SKY];
	Mixer m = {.of = of, .night = color_lab(p->colors[sky->colors[0]]), .bright = l->hour.bright, .mist = land->mist};
	m.night.l = least(m.night.l, 0.27);
	/* The air is as the sky is low down, a little darker. */
	m.air = land->haze.a ? mixed(color_lab(land->haze), m.night, (1 - m.bright) * 0.85) :
		mixed(color_lab(p->colors[sky->colors[whole(clamp(l->hour.low, 0, 1) * sky->steps)]]),
			color_lab(p->colors[sky->colors[whole(sky->steps * 0.3)]]), 0.9);
	memset(of->paints, -1, sizeof of->paints);
	static const uint8_t order[][2] = {{PAINT_ROCK, 4}, {PAINT_TREE, 4}, {PAINT_GROUND, 3}, {PAINT_WATER, 2}};
	Lab tones[TONES];
	for (int i = 0; i < 4; i++) {
		int paint = order[i][0];
		if (!land->own[paint].a) continue;
		tones_of(land->own[paint], tones);
		for (int haze = 0; haze < order[i][1]; haze++) of->paints[paint][haze] = add_ramp(&m, tones, haze);
	}
	if (land->own[PAINT_WATER].a) {
		/* Shallow water, and the bottom under a hand's breadth of it. */
		Lab under[TONES];
		tones_of(land->own[PAINT_GROUND].a ? land->own[PAINT_GROUND] : (Rgba){0x9c, 0x94, 0x78, 255}, under);
		for (int i = 0; i < 2; i++) {
			Lab through[TONES];
			for (int k = 0; k < TONES; k++) {
				through[k] = mixed(tones[k], under[k], i ? 0.72 : 0.36);
				through[k].l *= i ? 0.84 : 0.93;
			}
			of->paints[i ? PAINT_BOTTOM : PAINT_SHOAL][0] = add_ramp(&m, through, 0);
		}
	}
	for (int i = 0; i < count; i++) {
		const PixelThing *thing = &things[i];
		bool is_far = thing->sort == THING_RANGE || thing->sort == THING_HILLS;
		for (int k = 0; k < 3; k++)
			add_own_ramps(&m, thing->own[LAND_PAINTS[k]], is_far, thing->sort == THING_PEAK || is_far ? HAZES : HAZES - 1);
		add_own_ramps(&m, thing->color, 0, 1);
		for (int k = 0; k < thing->flower_count; k++) add_own_ramps(&m, thing->flowers[k].color, 0, 1);
	}
	of->lightness = arena_alloc(l->arena, (size_t)of->count * sizeof *of->lightness);
	for (int i = 0; i < of->count; i++) of->lightness[i] = (float)color_lightness(of->colors[i]);
}

int ramp_of_color(const Land *l, Rgba color, int haze) {
	for (; haze >= 0; haze--)
		for (int i = 0; i < l->palette.thing_count; i++)
			if (l->palette.things[i].haze == haze && same_color(l->palette.things[i].color, color)) return l->palette.things[i].ramp;
	return RAMP_LAND;
}

int ramp_of(const Land *l, int paint, int haze) {
	if (l->of && paint != PAINT_WATER && paint < PIXEL_PAINTS && l->of->own[paint].a) return ramp_of_color(l, l->of->own[paint], haze);
	while (haze > 0 && l->palette.paints[paint][haze] < 0) haze--;
	return l->palette.paints[paint][haze];
}

/* --- The screen --- */

static int bayer(int side, int x, int y) {
	static const uint8_t add[2][2] = {{0, 2}, {3, 1}};
	int half = side / 2;
	return half ? bayer(half, x % half, y % half) * 4 + add[y / half][x / half] : 0;
}

void set_thresholds(Land *l) {
	int grid = l->land->grid, side = grid == GRID_CHECKS ? 2 : grid == GRID_FINE ? 4 : 8;
	for (int y = 0; y < 8; y++)
		for (int x = 0; x < 8; x++)
			l->thresholds[y][x] = grid == GRID_NONE ? 0.5 : grid == GRID_LINES ? ((const uint8_t[]){0, 2, 1, 3}[y & 3] + 0.5) / 4 :
				(bayer(side, x & (side - 1), y & (side - 1)) + 0.5) / (side * side);
}

double lightness_of(const Land *l, Tone tone) {
	const Ramp *ramp = &l->palette.ramps[tone.ramp];
	return l->palette.lightness[ramp->colors[within(whole(tone.level), 0, ramp->steps)]];
}

double lightness_at(const Land *l, int at) { return lightness_of(l, (Tone){l->ramp[at], l->level[at]}); }

double depth_of(const Land *l, double y) {
	return y <= l->horizon ? 0.5 * clamp(1 - (l->horizon - y) / (l->unit * 0.24), 0, 1) :
		0.5 + 0.5 * (y - l->horizon) / bigger(l->rows - l->horizon, 1);
}

double sky_tone_at(const Land *l, double y) {
	return lerp(l->hour.top, l->hour.low, pow(clamp(y / bigger(l->horizon, 1), 0, 1), 1.25));
}

/* Flat for most of the way from one colour to the next, and dithered where the one turns into the other. */
double stepped_sky(const Land *l, double tone) {
	double level = clamp(tone, 0, 1) * steps_of(l, RAMP_SKY), under = floor(level);
	return under + clamp((level - under - 0.5) / 0.6 + 0.5, 0, 1);
}

/* Large areas are never dithered. Only while a day goes by is there a short while between two, so land never turns from one
 * colour to the next all at once. */
double settled(const Land *l, double level) {
	double soft = 0.4 * least(least(l->day, 1 - l->day) / 0.01, 1);
	if (soft == 0) return js_round(level);
	double under = floor(level);
	return under + clamp((level - under - 0.5) / soft + 0.5, 0, 1);
}

Inks inks_at(const Land *l, double depth, int paint) {
	const PixelHour *hour = &l->hour;
	int sky = steps_of(l, RAMP_SKY), land = steps_of(l, RAMP_LAND);
	/* Whole colours, but for a row so short that it has nothing between light and dark. */
	int by = land > 2 ? 1 : 2;
#define SETTLE(tone, steps) (settled(l, clamp(tone, 0, 1) * (steps) * by) / by)
	double air = pow(1 - depth, 1.3) * l->land->mist * 0.55, day = clamp((hour->bright - 0.42) / 0.58, 0, 1);
	double own = l->own_land ? lerp(lerp(0.74, 0.9, day), lerp(-0.1, 0.3, day), pow(depth, 0.8)) :
		lerp(lerp(hour->far, hour->near, depth), hour->low, air);
	double base = SETTLE(own, land), step = 1.0 / by;
	double lit = least(most(SETTLE(own + hour->lit, land), base + step), land);
	double pale = lerp(0.6, 1, clamp((hour->bright - 0.42) / 0.12, 0, 1));
	double level = SETTLE(lerp(pale, hour->low, air), sky), dim = SETTLE(lerp(pale - 0.3, hour->low, air), sky);
	dim = clamp(dim, 0, most(level - step, 0));
	Inks inks = {{[INK_BASE] = {RAMP_LAND, base}, [INK_LIT] = {RAMP_LAND, lit}, [INK_DARK] = {RAMP_LAND, most(base - step, 0)},
		[INK_SNOW] = {RAMP_SKY, level}, [INK_SNOW_DIM] = {RAMP_SKY, dim}, [INK_PALE] = {RAMP_SKY, level},
		[INK_PALE_DIM] = {RAMP_SKY, dim}, [INK_LAMP] = {RAMP_LAND, 0}}};
	if (hour->lamps > 0.3) inks.of[INK_LAMP] = (Tone){RAMP_SKY, sky};
	int ramp = ramp_of(l, paint, depth >= 0.53 ? 0 : depth >= 0.44 ? 1 : depth >= 0.2 ? 2 : 3);
	if (ramp >= 0) {
		inks.of[INK_BASE] = (Tone){ramp, 2};
		inks.of[INK_LIT] = (Tone){ramp, 4};
		inks.of[INK_DARK] = (Tone){ramp, 1};
	}
	return inks;
}

/* First the land a step paler and then, far off alone, the sky's own light, so no dark land is ever dotted with the sky's
 * lightest. */
Mist mist_over(const Land *l, double depth, const Inks *inks) {
	Tone base = inks->of[INK_BASE];
	double paler = (l->day > 0 ? base.level : floor(base.level)) + 1;
	return (Mist){l, {RAMP_SKY, settled(l, l->hour.low * steps_of(l, RAMP_SKY))}, {base.ramp, least(paler, steps_of(l, base.ramp))},
		depth < 0.35};
}

bool mist_at(const Mist *mist, int x, int y, double veil, Tone *tone) {
	if (veil <= 0) return false;
	double threshold = threshold_at(mist->l, x, y);
	bool is_sky = mist->is_far && veil * 2 - 1 > threshold;
	*tone = is_sky ? mist->sky : mist->pale;
	return is_sky || veil * (mist->is_far ? 2 : 1) > threshold;
}

Brush brush_with(Pen pen, double depth) {
	Brush brush = {.pen = pen};
	const Land *l = pen.l;
	for (int paint = 0; paint < PIXEL_PAINTS; paint++) {
		Inks inks = inks_at(l, depth, paint);
		brush.paints[paint].ramp = inks.of[INK_BASE].ramp;
		brush.paints[paint].base = inks.of[INK_BASE].level;
		brush.paints[paint].by = bigger(steps_of(l, RAMP_LAND), 1);
	}
	return brush;
}

Tone tone_of(const Brush *brush, int paint, double tone) {
	int ramp = brush->paints[paint].ramp;
	tone = js_round(tone);
	if (ramp != RAMP_LAND) return (Tone){ramp, clamp(tone, 0, TONES - 1)};
	return (Tone){RAMP_LAND, clamp(js_round(brush->paints[paint].base + (tone - 2.4) * brush->paints[paint].by / 4), 0,
		steps_of(brush->pen.l, RAMP_LAND))};
}

/* --- How it moves --- */

double turn_of(double shift) {
	double turn = wrapped(shift, 1);
	return turn > 1 - 1e-7 || turn < 1e-7 ? 0 : turn;
}

/* It goes round a circle through its two throws, so it's never still or all alike. */
double stirred_by(double flow, int rounds, double now, double other) {
	enum { WATER_STEPS = 64 };
	double angle = TAU * rounds * floor(flow * WATER_STEPS) / WATER_STEPS;
	return 0.5 + (now - 0.5) * cos(angle) + (other - 0.5) * sin(angle);
}

/* Back and forth `rounds` times a turn, from -1 to 1 round where it is at rest, by its own luck. */
double swaying(double flow, int rounds, double luck) {
	return flow == 0 ? 0 : (sin(TAU * (flow * rounds + luck)) - sin(TAU * luck)) / (1 + fabs(sin(TAU * luck)));
}

/* Whether something is in a short spell of its own, `share` of each of its rounds; never at rest. */
double spell_of(double flow, int rounds, double luck, double share) {
	double at = wrapped(flow * rounds + share + luck * (1 - share), 1);
	return flow > 0 && at < share ? at / share : -1;
}

/* How high a sun or a moon stands at an hour, from -1 to 1, and how far across. A sun sets as the moon rises. */
static Vec height_at(bool is_moon, double hour) {
	double since = wrapped(hour - (is_moon ? 20.2 : 5.5), 24), up = is_moon ? 9.6 : 15;
	double turn = since < up ? 0.5 * since / up : 0.5 + 0.5 * (since - up) / (24 - up);
	return (Vec){-cos(TAU * turn), sin(TAU * turn)};
}

/* The things once some of a day has gone by: a sun goes round from where it was put, over the sky, down behind the land and back
 * there a day later. Where there's a sun and no moon, a moon comes up when it's down, and the other way round. */
int things_at_day(const Land *l, PixelThing *things, int count) {
	const double ACROSS = 0.36, OUT_OF_SIGHT = 0.15;
	double hour = l->land->hour;
	bool has[2] = {false, false};
	PixelThing first = {0};
	for (int i = 0; i < count && l->day > 0; i++) {
		PixelThing *one = &things[i];
		if (one->sort > THING_MOON) continue;
		if (!has[0] && !has[1]) first = *one;
		has[one->sort] = true;
		Vec rest = height_at(one->sort, hour), now = height_at(one->sort, hour + l->day * 24);
		double r = one->size * l->unit / 2, y = one->y * l->rows, by = now.y - rest.y;
		/* Near the picture's top at its highest, and right out of sight soon after it's down. */
		double climb = most(y - most(r * 1.5, l->horizon * 0.2), 0) / most(1 - rest.y, 0.25);
		double fall = most(l->horizon + r * 2.2 - y, 0) / most(rest.y + OUT_OF_SIGHT, 0.15);
		one->x += (now.x - rest.x) * ACROSS * (rest.x * (one->x - 0.5) < 0 ? -1 : 1);
		one->y = (y - by * (by > 0 ? climb : fall)) / l->rows;
	}
	if (has[0] == has[1]) return count;
	int sort = has[0];
	Vec rest = height_at(sort, hour), now = height_at(sort, hour + l->day * 24);
	PixelThing *added = &things[count];
	*added = first;
	added->sort = (uint8_t)sort;
	added->look = LOOKS_AUTO;
	added->size = first.size * (sort ? 0.72 : 1.2);
	/* Out of sight while the day hasn't begun, since it isn't in the picture then. */
	double up = now.y - most(rest.y + OUT_OF_SIGHT, 0), r = added->size * l->unit / 2;
	added->x = 0.5 + now.x * ACROSS * (height_at(first.sort, hour).x * (first.x - 0.5) < 0 ? -1 : 1);
	added->y = (up > 0 ? l->horizon - up * (l->horizon * 0.74) : l->horizon + least(-up / OUT_OF_SIGHT, 1) * r * 2.2) / l->rows;
	return count + 1;
}

/* How much of something is lit from the right: the light goes over it a pixel at a time as the sun passes, and at rest it's lit
 * from one side alone. */
double from_right(const Land *l, double x) {
	if (!l->light_count) return 0;
	const double HALF = 0.06;
	double rest = (l->lit_rest - x) / l->columns, now = (l->lit_now - x) / l->columns;
	/* As if it stood clear of it at rest, however near it is. */
	double clear = rest > 0 ? most(HALF - rest, 0) : least(-HALF - rest, 0);
	return clamp((now + clear * most(1 - fabs(now - rest) / 0.2, 0)) / (HALF * 2) + 0.5, 0, 1);
}

/* Between the sun and the moon as one goes down. */
double light_column(const Land *l, double reach) {
	double highest = INFINITY, sum = 0, x = 0;
	for (int i = 0; i < l->light_count; i++) highest = least(highest, l->lights[i].y);
	for (int turn = 0; turn < 2; turn++)
		for (int i = 0; i < l->light_count; i++) {
			double weight = clamp(1 - (l->lights[i].y - highest) / reach, 0, 1);
			if (turn) x += l->lights[i].x * weight / sum;
			else sum += weight;
		}
	return x;
}
