#include <string.h>

#include "pixel_parts.h"

/* The water of a Pixel land with what's mirrored in it, and the wooded land that lies in it. */

/* --- Pens and brushes --- */

struct Mirror {
	int foot, first; /* the first row anything of it can be seen in */
	const int *feet; /* of each column, along a shore */
	double share, still;
	int *pushes; /* how far aside each row of the picture is pushed, and 1 more than that; 0 where it isn't known yet */
	uint8_t *seen; /* a bit each: where a still water shows this by now, for what's nearer to go over */
	Bumps ripples[2];
};
enum { LOST = 1 << 20 };

double stillness_of(const Land *l) { return clamp((0.25 - l->land->water_stir) / 0.25, 0, 1); }

int sway_at(const Land *l, int y) {
	double near = (double)(y - l->horizon) / bigger(l->rows - l->horizon, 1);
	double reach = l->land->water_stir * (0.6 + near * 3) * most(l->unit / 130, 0.6);
#define SWAY(again) wave_of(l->seed + 71 + (again), y * 0.55)
	return whole((STIRRED(l->flow, 3, SWAY) - 0.5) * 2 * reach);
}

bool is_water(const Land *l, int ramp) {
	int first = l->palette.paints[PAINT_WATER][0];
	return first >= 0 && ramp >= first && ramp < first + 4;
}

bool is_ground(const Land *l, int x, int y) {
	if (x < 0 || y < 0 || x >= l->columns || y >= l->rows) return false;
	int ramp = l->ramp[y * l->columns + x];
	return ramp != RAMP_SKY && !is_water(l, ramp);
}

Pen mirrored(const Land *l, int foot, const int *feet, double share) {
	Mirror *m = arena_alloc(l->arena, sizeof *m);
	*m = (Mirror){.foot = foot, .first = foot, .feet = feet, .share = share, .still = stillness_of(l)};
	for (int x = 0; feet && x < l->columns; x++) m->first = x ? smaller(m->first, feet[x]) : feet[x];
	m->pushes = arena_alloc(l->arena, (size_t)l->rows * sizeof *m->pushes);
	if (m->still > 0.5 && is_water(l, l->palette.paints[PAINT_WATER][0]))
		m->seen = arena_alloc(l->arena, (size_t)l->rows * (size_t)l->columns / 8 + 1);
	m->ripples[0].seed = m->ripples[1].seed = l->seed + 95;
	return (Pen){l, m};
}

static int push_at(const Land *l, const Mirror *m, int row, int down) {
	double flow = l->flow;
	if (m->still > 0.5) {
		/* Hardly at first, and then in ripples that take a few rows together. */
#define WAVE(again) wave_of(l->seed + 96 + (again), row * 0.42)
#define LONE(again) chance(l->seed + 97 + (again), row, 0)
		double wave = STIRRED(flow, 1, WAVE), lone = STIRRED(flow, 2, LONE);
		double reach = least(0.6 + (row - m->first) * 0.075, 5) * most(l->unit / 270, 0.6);
		return whole(((wave - 0.5) * 1.5 + (lone - 0.5) * 0.7) * 2 * reach);
	}
	/* Whole rows of it are lost between the waves, more the farther down. Along a shore a row is lost whole, however far under
	 * each column it is. */
	double lost = (0.15 + l->land->water_stir * 0.6) * least((m->feet ? 14 : down) / 14.0, 1) * (1 - m->still * 0.96);
#define LUCKY(again) chance(l->seed + (again), row, 93)
	return STIRRED(flow, 3, LUCKY) < lost ? LOST : sway_at(l, row);
}

/* Something thrown over a plane that drifts along it, `way` pixels a turn. Two of it a turn apart go over into each other on the
 * way, so it's back where it was without ever turning round. */
double drifting_by(double flow, double now, double next) {
	return 0.5 + ((now - 0.5) * (1 - flow) + (next - 0.5) * flow) / hypot(1 - flow, flow);
}

/* How light a mirror's own tone is for what it shows: more light and dark than water in waves has. */
static double mirror_of(double lightness) { return 0.5 + (lightness - 0.36) * 7.2; }

void pen_at(const Pen *pen, int x, int y, Tone tone) {
	const Land *l = pen->l;
	Mirror *m = pen->mirror;
	set_pixel(l, x, y, tone);
	if (!m) return;
	int own = m->feet ? m->feet[within(x, 0, l->columns - 1)] : m->foot, down = floored((own - y) * m->share) + 1, row = own + down;
	if (down < 1 || row < 0 || row >= l->rows) return;
	if (!m->pushes[row]) m->pushes[row] = push_at(l, m, row, down) * 2 + 1;
	int push = (m->pushes[row] - 1) / 2, px = x + push, at = row * l->columns + px;
	if (push == LOST || px < 0 || px >= l->columns) return;
	Tone deeper = {tone.ramp, most(tone.level - 1, 0)};
	if (l->palette.paints[PAINT_WATER][0] >= 0) {
		/* Only water mirrors, not the sand that comes up through it. */
		if (!is_water(l, l->ramp[at]) && !(m->seen && m->seen[at >> 3] >> (at & 7) & 1)) return;
		if (m->seen) {
			/* Short streaks of water lie across it, more of them the farther down. */
#define STREAK(by, which) bumps_at(&m->ripples[which], (px - (by)) / (l->unit * 0.055), row * 0.83)
			double way = l->unit * 0.12, streak = DRIFTING(l->flow, way, STREAK);
			if (streak > 0.9 - least((row - m->first) / l->unit, 0.3) * 1.1) return;
			/* A mirror shows things in their own colours, a shade deeper. */
			m->seen[at >> 3] |= (uint8_t)(1 << (at & 7));
		} else {
			/* In the water's own tones, and darker; but for a thing's own colour. */
			const Palette *p = &l->palette;
			bool is_own = false;
			for (int i = 0; i < l->painted_count && !is_own; i++) is_own = l->painted[i] == tone.ramp;
			double light = p->lightness[p->ramps[tone.ramp].colors[within(whole(tone.level), 0, p->ramps[tone.ramp].steps)]];
			if (!is_own) deeper = (Tone){l->ramp[at], clamp(js_round(lerp(light * 4.6 - 0.5, mirror_of(light) - 0.5, m->still)), m->still > 0 ? 0 : 1, 4)};
		}
	}
	set_pixel(l, px, row, deeper);
}

/* A thing drawn once, to be put down again and again: there are hundreds of trees on a slope. */
typedef struct {
	int16_t x, y;
	int8_t paint, tone;
} Mark;
struct Stamp {
	Arena *arena;
	Mark *marks;
	int count, room, lift;
	int *places, reach; /* which mark is at a place, if it's one of this stamp there */
};

void dab(const Brush *b, int x, int y, int paint, double tone) {
	Stamp *s = b->stamp;
	if (b->shades) tone = clamp(tone + b->lift, 0, 3);
	if (!s) {
		pen_at(&b->pen, x, y, tone_of(b, paint, tone));
		return;
	}
	if (abs(x) > s->reach || abs(y) > s->reach) return;
	int *place = &s->places[(y + s->reach) * (2 * s->reach + 1) + x + s->reach];
	if (*place >= s->count || s->marks[*place].x != x || s->marks[*place].y != y) {
		if (s->count == s->room) {
			Mark *more = arena_alloc(s->arena, (size_t)(s->room = s->room * 2 + 512) * sizeof *more);
			if (s->count) memcpy(more, s->marks, (size_t)s->count * sizeof *more);
			s->marks = more;
		}
		*place = s->count++;
	}
	s->marks[*place] = (Mark){(int16_t)x, (int16_t)y, (int8_t)paint, (int8_t)bigger(whole(tone) + s->lift, 0)};
}

/* --- The water --- */

/* How shallow it is at a place. */
static double shoal_at(const Land *l, const Shoal *s, int x, int y) {
	double under = y - s->lines[x];
	if (s->is_bank) return 1 + under / s->reach;
	if (s->is_headland) {
		double in = clamp(s->side < 0 ? (s->to - x) / most(s->to - s->from, 1) : (x - s->from) / most(s->to - s->from, 1), 0, 1);
		return x < s->from || x > s->to || under < 0 ? 0 : 1 - under / (l->unit * (0.01 + in * 0.05));
	}
	double beside = most(most(s->from - x, x - s->to), 0) / 2.5, reach = l->unit * 0.03;
	return under >= 0 && under < reach && beside < reach ? 1 - sqrt(beside * beside + under * under) / reach : 0;
}

/* Stones on the bottom, each with a light top and a dark side, from a grid that's shaken. The nine round the last place are held
 * on to, since the next is nearly always among the same. */
typedef struct {
	uint32_t seed;
	int x, y;
	bool holds;
	double held[9][3];
} Stones;

static double stone_at(Stones *s, double x, double y) {
	int i = floored(x), j = floored(y);
	if (!s->holds || i != s->x || j != s->y) {
		for (int k = 0; k < 9; k++) {
			int px = i + k % 3 - 1, py = j + k / 3 - 1;
			s->held[k][0] = px + 0.15 + chance(s->seed, px, py) * 0.7;
			s->held[k][1] = py + 0.15 + chance(s->seed + 1, px, py) * 0.7;
			s->held[k][2] = chance(s->seed + 2, px, py);
		}
		s->x = i, s->y = j, s->holds = true;
	}
	double near = 9, next = 9, own = 0;
	for (int k = 0; k < 9; k++) {
		double away = sqrt(square(s->held[k][0] - x) + square(s->held[k][1] - y));
		if (away < near) next = near, near = away, own = s->held[k][2];
		else if (away < next) next = away;
	}
	return next - near < 0.12 ? 0.6 : own < 0.4 ? 1.6 : own < 0.8 ? 2.5 : 3.6;
}

/* Water with a colour and a depth of its own: deep farther out, clearer towards the shore until the bottom shows through, and
 * what's over it mirrored in its own tones. */
static void paint_colored_water(const Land *l) {
	uint32_t seed = l->seed;
	int columns = l->columns, deep = bigger(l->rows - l->horizon, 1);
	double unit = l->unit, stir = l->land->water_stir, still = stillness_of(l);
	/* Deep in a mirror lie only the large lights and darks, not each fold of a mountain. */
	int blur = still > 0.5 ? bigger(whole(unit * 0.026), 2) : 2;
	int near_ramp = ramp_of(l, PAINT_WATER, 0), far_ramp = ramp_of(l, PAINT_WATER, 1), shoal_ramp = ramp_of(l, PAINT_SHOAL, 0),
		bottom_ramp = ramp_of(l, PAINT_BOTTOM, 0);
	float *lit = arena_alloc(l->arena, (size_t)columns * sizeof *lit);
	Bumps lies = {.seed = seed + 401}, rags = {.seed = seed + 402}, stony = {.seed = seed + 404}, ripples = {.seed = seed + 81},
		others = {.seed = seed + 81 + STIR};
	Stones stones = {.seed = seed + 403};
	for (int y = l->horizon; y < l->rows; y++) {
		double near = (double)(y - l->horizon) / deep;
		int over = l->horizon - 1 - floored((y - l->horizon) * 1.35);
		/* Past the top of the picture a mirror turns back, as if the sky went on. */
		int up = within(still > 0.5 ? abs(over) : over, 0, l->rows - 1), push = sway_at(l, y);
		double length = unit * (0.06 + near * 0.16);
		for (int x = 0; x < columns; x++) lit[x] = (float)lightness_at(l, up * columns + within(x + push, 0, columns - 1));
		/* It holds less of what's over it the steeper it's looked down into. */
		double mirrors = lerp(0.62, 0.3, pow(near, 0.7)) + still * 0.32, squat = y * lerp(0.9, 0.42, near);
		for (int x = 0; x < columns; x++) {
			/* Water runs what it holds together, so single trees far off don't show in it. */
			double sum = 0;
			for (int i = -blur; i <= blur; i++) sum += (double)lit[within(x + i, 0, columns - 1)];
			double held = (double)(float)(sum / (blur * 2 + 1)), lie = bumps_at(&lies, x / (unit * 0.34), y / (unit * 0.075));
#define RIPPLE(again) bumps_at((again) ? &others : &ripples, x / length, squat)
			double ripple = STIRRED(l->flow, 2, RIPPLE);
			double tone = lerp(2.3, lerp(0.2 + held * 4, mirror_of(held), still), mirrors) - (1 - still * 0.9) +
				(lie - 0.5) * 1.3 * (1 - still * 0.75) + near * 2 * (1 - still * 0.6);
			if (y > l->horizon + 1) tone += ripple > 0.93 - stir * 0.16 ? 1 : ripple < 0.05 + stir * 0.13 ? -1 : 0;
			double shoal = 0;
			for (int i = 0; i < l->shoal_count; i++) shoal = most(shoal, shoal_at(l, &l->shoals[i], x, y));
			if (shoal > 0) shoal = shoal * (0.35 + l->land->clearness * 1.1) + (bumps_at(&rags, x / (unit * 0.05), y / (unit * 0.022)) - 0.5) * 0.34;
			if (shoal > 0.62) {
				/* Sand for the most part, with stones strewn together here and there. */
				double stone = bumps_at(&stony, x / (unit * 0.13), y / (unit * 0.06)) > 0.5 ? stone_at(&stones, x / (unit * 0.03), y / (unit * 0.015)) : 3;
				set_pixel(l, x, y, (Tone){bottom_ramp, clamp(js_round(stone + (shoal - 0.8) * 1.2 + (lie - 0.5)), 0, 5)});
				continue;
			}
			/* A mirror shows the sky over the shallows too, but where it's shallowest. */
			bool is_calm = still > 0.5;
			if (shoal > 0.26 && (!is_calm || shoal > 0.44 + (ripple - 0.5) * 0.5)) {
				set_pixel(l, x, y, (Tone){shoal_ramp, clamp(js_round((is_calm ? tone : least(tone, 2.9)) + shoal * 0.9), 0, is_calm ? 5 : 4)});
				continue;
			}
			/* Whole tones, but for a narrow way from one to the next, so it's calm. */
			double under = floor(tone), level = under + clamp((tone - under - 0.5) / 0.22 + 0.5, 0, 1);
			set_pixel(l, x, y, (Tone){near + (ripple - 0.5) * 0.05 < 0.05 ? far_ramp : near_ramp, clamp(level, 0, 5)});
		}
	}
}

/* Light that glints on moving water where the sky lies bright in it: a short stroke, and gone. */
static void paint_glints(const Land *l) {
	int ramp = ramp_of(l, PAINT_WATER, 0), wide = bigger(whole(l->unit * 0.07), 4), high = bigger(whole(l->unit * 0.022), 2);
	uint32_t seed = l->seed + 961;
	for (int j = 0; l->flow > 0 && j * high < l->rows - l->horizon - 3; j++)
		for (int i = 0; i * wide < l->columns; i++) {
			double luck = chance(seed, i, j), spell = spell_of(l->flow, 1 + floored(luck * 9), chance(seed + 3, i, j), 0.09);
			int x = floored((i + chance(seed + 1, i, j)) * wide), y = l->horizon + 3 + floored((j + chance(seed + 2, i, j)) * high);
			int at = y * l->columns + x; /* one just past the side goes by the row under it, and may reach back in */
			if (luck > 0.34 || spell < 0 || at >= l->rows * l->columns || l->ramp[at] != ramp || l->level[at] < 2.4f) continue;
			/* It grows from one pixel to a stroke and back. */
			double near = (double)(y - l->horizon) / bigger(l->rows - l->horizon, 1);
			int half = whole(sin(TAU / 2 * spell) * (1 + near * l->unit * 0.016));
			for (int px = bigger(x - half, 0); px <= smaller(x + half, l->columns - 1); px++)
				if (l->ramp[y * l->columns + px] == ramp) set_pixel(l, px, y, (Tone){ramp, 5});
		}
}

/* How many rows of a sun or moon are in sight over the hills. */
static int in_sight(const Land *l, const PixelLight *one) {
	int seen = 0, x = (int)one->x;
	double last = least(one->y + one->r, l->horizon);
	for (int y = bigger((int)one->y - floored(one->r), 0); x >= 0 && x < l->columns && y < last; y++) {
		int at = y * l->columns + x;
		seen += l->ramp[at] == RAMP_SKY && l->level[at] >= (float)(steps_of(l, RAMP_SKY) - 1);
	}
	return seen;
}

static void stroke(const Land *l, double from, double to, int y, double level) {
	for (int x = whole(from); x <= whole(to); x++) set_sky(l, x, y, level);
}

/* It narrows to nothing as the last of the light goes down, once a day is going by. */
static double shown_of(const Land *l, const PixelLight *light) {
	return lerp(1, least(in_sight(l, light) / most(light->r * 0.5, 1), 1), least(least(l->day, 1 - l->day) / 0.02, 1));
}

#define THROWN_OF(again) chance(own + (again), stroke_at, which)
static double thrown(const Land *l, uint32_t own, int stroke_at, int which) { return STIRRED(l->flow, 4, THROWN_OF); }

/* The way a sun or moon lays over the water: a stroke a row, whole far off, broken close by. */
static void paint_glitter(const Land *l, const PixelLight *light) {
	double stir = l->land->water_stir, shown = shown_of(l, light), r = light->r;
	int steps = steps_of(l, RAMP_SKY), deep = bigger(l->rows - l->horizon, 1);
	uint32_t own = l->seed + (uint32_t)(int)light->rest_x;
	for (int y = l->horizon; y < l->rows; y++) {
		double near = (double)(y - l->horizon) / deep;
		/* Strokes grow thicker towards the front, where the waves are nearer. */
		int at = (y - l->horizon) / bigger(whole(near * l->unit * 0.022), 1);
		double push = (thrown(l, own, at, 83) - 0.5) * r * stir * (0.3 + near * 1.6), luck = thrown(l, own, at, 84);
		double half = shown * r * lerp(0.95, 0.55, near) * lerp(1, 0.3 + luck * 0.95, least(0.35 + stir, 1)), x = light->x + push;
		if (at > 1 && luck < 0.1 + near * 0.6 * stir) continue;
		stroke(l, x - half, x + half, y, bigger(steps - 1, smaller(1, steps)));
		stroke(l, x - half * 0.72, x + half * 0.72, y, steps);
		/* A stray gleam to one side. */
		if (thrown(l, own, at, 85) < stir * 0.5 && near > 0.08) {
			double off = x + (chance(own, at, 86) < 0.5 ? -1 : 1) * half * (1.35 + chance(own, at, 87) * 0.6);
			stroke(l, off - half * 0.16, off + half * 0.16, y, steps);
		}
	}
}

/* The same on water with a colour of its own, which keeps more of it to itself: loose strokes that spread as they come nearer, in
 * the water's lightest tone and only at heart in the light's own. */
static void paint_colored_glitter(const Land *l, const PixelLight *light) {
	double stir = l->land->water_stir, shown = shown_of(l, light);
	int ramp = ramp_of(l, PAINT_WATER, 0), steps = steps_of(l, RAMP_SKY), deep = bigger(l->rows - l->horizon, 1);
	uint32_t own = l->seed + (uint32_t)(int)light->rest_x;
	for (int y = l->horizon + 1; y < l->rows; y++) {
		double near = (double)(y - l->horizon) / deep, spread = light->r * lerp(0.7, 1.5 + stir * 2, pow(near, 0.7)) * shown;
		int at = (y - l->horizon) / (near * l->unit > 90 ? 2 : 1) * 3;
		/* Fewer strokes to a row the nearer it is, and rows between with none. */
		for (int i = 0; i < 2; i++) {
			double luck = thrown(l, own, at + i, 84);
			if (luck < lerp(0.2, 0.62, near) + i * 0.2) continue;
			double x = light->x + (thrown(l, own, at + i, 83) - 0.5) * spread * (i == 0 ? 0.7 : 1.9);
			double half = spread * lerp(0.12, 0.62, thrown(l, own, at + i, 85)) * (i == 0 ? 1 : 0.4);
			/* What lies in the water, and the shallows near by, aren't lit by it. */
			for (int px = bigger(whole(x - half), 0); px <= smaller(whole(x + half), l->columns - 1); px++) {
				if (l->ramp[y * l->columns + px] != ramp) continue;
				bool is_heart = i == 0 && fabs(px - x) < half * 0.62 && luck > 0.55;
				set_pixel(l, px, y, is_heart ? (Tone){RAMP_SKY, steps} : (Tone){ramp, 5});
			}
		}
	}
}

/* Water in the colours of what's over it. */
static void paint_plain_water(const Land *l) {
	int columns = l->columns, steps = steps_of(l, RAMP_SKY), deep = bigger(l->rows - l->horizon, 1);
	double unit = l->unit, stir = l->land->water_stir;
	Bumps waves = {.seed = l->seed + 81}, others = {.seed = l->seed + 81 + STIR};
	for (int y = l->horizon; y < l->rows; y++) {
		double near = (double)(y - l->horizon) / deep, length = unit * (0.08 + near * 0.2);
		/* Seen from a little above, the water holds what's over it a little shorter. */
		int up = within(l->horizon - 1 - floored((y - l->horizon) * 1.35), 0, l->rows - 1), push = sway_at(l, y);
		for (int x = 0; x < columns; x++) {
			int from = within(x + push, 0, columns - 1), at = up * columns + from, of = l->ramp[at];
			/* A sun's own picture is in pieces, so the sky behind it is what's mirrored here. */
			bool is_sun = false;
			for (int i = 0; of == RAMP_SKY && l->level[at] >= (float)(steps - 1) && i < l->light_count; i++)
				is_sun |= hypot(from - l->lights[i].x, up - l->lights[i].y) <= l->lights[i].r + 1;
			/* The water keeps some of the light to itself. */
			double own = (double)(is_sun ? l->bare[at] : l->level[at]);
			if (of == RAMP_SKY) own = most(own - 0.3 - near * 0.35, 0);
			/* Waves: long level strokes, a step lighter or darker. */
#define WAVES(again) bumps_at((again) ? &others : &waves, x / length, y * 0.8)
			double wave = y > l->horizon + 1 ? STIRRED(l->flow, 2, WAVES) : 0.5;
			if (wave > 0.96 - stir * 0.16) own = least(floor(own) + 1, steps_of(l, of));
			else if (wave < 0.02 + stir * 0.12) own = most(ceil(own) - 1, 0);
			set_pixel(l, x, y, (Tone){of, own});
		}
	}
	/* A line of light where the land meets the water. */
	double shine = settled(l, l->hour.low * steps);
	for (int x = 0; x < columns; x++)
		if (wave_of(l->seed + 91, x / (unit * 0.12)) > 0.28) set_sky(l, x, l->horizon, shine);
}

void paint_water(const Land *l) {
	bool *seen = arena_alloc(l->arena, (size_t)l->light_count + 1), is_colored = ramp_of(l, PAINT_WATER, 0) >= 0;
	for (int i = 0; i < l->light_count; i++) seen[i] = in_sight(l, &l->lights[i]) > 0;
	if (is_colored) paint_colored_water(l), paint_glints(l);
	else paint_plain_water(l);
	for (int i = 0; i < l->light_count; i++)
		if (seen[i]) (is_colored ? paint_colored_glitter : paint_glitter)(l, &l->lights[i]);
}

/* --- Wooded land --- */

static double shore_width(const Shore *s) { return most(s->to - s->from, 1); }
/* How far in from its tip a column is, from 0 to 1. */
static double in_at(const Shore *s, double x) { return (s->side < 0 ? s->to - x : x - s->from) / shore_width(s); }
static double in_within(const Shore *s, double x) { return clamp(in_at(s, x), 0, 1); }

/* It comes nearer towards the picture's side. */
int shore_line(const Land *l, const Shore *s, double x) {
	double bay = (wave_of(s->seed + 61, x / (l->unit * 0.09)) - 0.5) * l->unit * 0.012;
	return whole(s->foot + bay + (s->side == 0 ? 0 : pow(in_within(s, x), 0.8) * s->tall * 0.13));
}

static int shore_ground(const Land *l, const Shore *s, double x) {
	double u = in_within(s, x), rise = s->side == 0 ? pow(most(1 - square(2 * u - 1), 0), 0.6) * 0.13 : pow(u, 0.7) * 0.36;
	double bump = 0.75 + wave_of(s->seed + 62, x / (l->unit * 0.07)) * 0.5;
	return whole(shore_line(l, s, x) - most(s->tall * rise * bump, 1));
}

static double shore_sun(const Land *l, const Shore *s, int x) { return bumps_of(s->seed + 63, x / (l->unit * 0.16), 0.5); }

/* Most of a wood is pines, but for the firs that stand out at its edge. */
static void paint_shore_trees(const Brush *b, const Shore *s, const Plant *trees, const int *order, int count, bool is_back) {
	for (int i = 0; i < count; i++) {
		Plant tree = trees[order[i]];
		if ((tree.sun > 0.45) != is_back) continue;
		tree.sun = (is_back ? 0 : 0.35) + shore_sun(b->pen.l, s, tree.x) * 0.75;
		bool is_pine = s->side != 0 && in_at(s, tree.x) > 0.25 && chance(tree.seed, 74, 0) < 0.7;
		paint_conifer(b, &tree, is_pine ? WOOD_PINE : FIR);
	}
}

void paint_shore(const Brush *b, const Shore *s) {
	const Land *l = b->pen.l;
	uint32_t seed = s->seed;
	bool is_island = s->side == 0;
	double wide = s->to - s->from, tall = s->tall, unit = l->unit;
#define PLACE(n, i) (s->from + ((i) + 0.15 + chance(seed, i, n) * 0.7) / (n) * wide)
	int woods = whole(wide / most(tall * 0.13, 2) * l->growth * (is_island ? 0.8 : 1.7)), count = 0;
	Plant *trees = arena_alloc(l->arena, (size_t)(woods + 1) * sizeof *trees);
	int *rows = arena_alloc(l->arena, (size_t)(woods + 1) * sizeof *rows);
	for (int i = 0; i < woods; i++) {
		int x = whole(PLACE(woods, i));
		double u = in_at(s, x), high = is_island ? 0.45 + 0.55 * most(1 - square(2.3 * u - 0.9), 0) : 0.42 + 0.58 * pow(clamp(u * 1.9, 0, 1), 0.8);
		double size = tall * high * (is_island ? 0.4 + chance(seed, i, 71) * 0.65 : 0.68 + chance(seed, i, 71) * 0.36);
		double back = chance(seed, i, 72); /* the trees behind stand on the far side of it, and hide the ground's edge */
		if (!(u > 0.04 && u < (is_island ? 0.93 : 1.2))) continue;
		rows[count] = whole(lerp(shore_line(l, s, x) - 2, shore_ground(l, s, x) + 1, is_island ? 0.6 : 0.35 + back * 0.65));
		trees[count] = (Plant){x, rows[count], size, seed * 7 + (uint32_t)i, s->light, back};
		count++;
	}
	const int *order = by_row(l->arena, rows, count);
	paint_shore_trees(b, s, trees, order, count, true);
	for (int x = bigger(floored(s->from), 0); x < smaller(raised(s->to), l->columns); x++) {
		int water = shore_line(l, s, x);
		double sun = shore_sun(l, s, x) * 0.8;
		for (int y = shore_ground(l, s, x); y <= water; y++) {
			double lie = bumps_of(seed + 64, x / (unit * 0.035), y / (unit * 0.016));
			bool is_grass = y < water - unit * 0.008 && l->growth > 0;
			dab(b, x, y, is_grass ? PAINT_TREE : PAINT_GROUND, clamp(is_grass ? 1 + lie * 2.2 + sun : 2.2 + lie * 2, 0, 4));
		}
		dab(b, x, water, PAINT_GROUND, 1);
	}
	paint_shore_trees(b, s, trees, order, count, false);
	int bushes = whole(wide / (unit * 0.03) * l->growth);
	for (int i = 0; i < bushes; i++) {
		int x = whole(PLACE(bushes, i));
		int y = whole(lerp(shore_ground(l, s, x), shore_line(l, s, x) - 1, 0.25 + chance(seed, i, 81) * 0.6));
		double size = unit * (0.02 + chance(seed, i, 82) * 0.035) * (is_island ? 0.7 : 1);
		if (chance(seed, i, 83) < 0.75) paint_bush(b, &(Plant){x, y, size, seed * 5 + (uint32_t)i, s->light, 0.3 + shore_sun(l, s, x) * 0.8});
		else paint_tuft(b, x, y, size * 0.6, seed + (uint32_t)i, 6, 0);
	}
	/* Pale stones along the water, heaped up at its tip. */
	int stones = whole(wide / (unit * 0.014));
	for (int i = 0; i < stones; i++) {
		double luck = chance(seed, i, 91), tip = is_island ? chance(seed, i, 92) : pow(chance(seed, i, 92), 1.7);
		int x = whole(s->side < 0 ? s->to - tip * wide : s->from + tip * wide);
		paint_pebble(b, x, shore_line(l, s, x) + (luck < 0.2), unit * (0.006 + pow(luck, 2.4) * 0.028) * (is_island ? 0.6 : 1 - tip * 0.5),
			seed + (uint32_t)i, s->light);
	}
}

/* Its tip runs out in a curve, farther off than the rest. */
int headland_line(const Land *l, const Shore *s, double x) {
	double u = in_within(s, x), bay = (wave_of(s->seed + 61, x / (l->unit * 0.11)) - 0.5) * l->unit * 0.014;
	return whole(s->foot + bay - square(most(1 - u / 0.05, 0)) * l->unit * 0.008 + pow(u, 1.25) * s->tall * 0.17);
}

/* The slope's own ridge, under its trees. */
static int headland_ridge(const Land *l, const Shore *s, double x) {
	double bump = 0.92 + (wave_of(s->seed + 62, x / (l->unit * 0.19)) - 0.5) * 0.3;
	return whole(headland_line(l, s, x) - s->tall * 0.8 * pow(in_within(s, x), 0.8) * bump);
}

static double beach_at(const Land *l, const Shore *s, double x) {
	double u = in_within(s, x);
	return most(l->unit * (least(u * 0.15, 0.006) + pow(u, 1.4) * 0.018) * (0.5 + wave_of(s->seed + 65, x / (l->unit * 0.05))), 1);
}

/* How many trees of each kind are drawn: enough that nobody finds the same one twice side by side. Each kind has them in three
 * shades, and firs and broad trees in three sizes. */
enum { TREE_FORMS = 7, STAMPS = TREE_FORMS * 3, SHRUBS = 6 };

static void stamp_trees(const Shore *s, double size, Stamp *stamps) {
	for (int kind = 0; kind <= SHRUBS; kind++)
		for (int i = 0; i < STAMPS; i++) {
			static const float suns[3][3] = {{0, 0.25f, 0.6f}, {0.2f, 0.4f, 0.65f}, {0.4f, 0.4f, 0.4f}};
			static const float sizes[3] = {0.5f, 0.72f, 1};
			int which = kind / 3; /* firs, crowns and shrubs */
			double by = kind == SHRUBS ? 0.34 : (kind % 3 == 1 ? 0.72 : (double)sizes[kind % 3]) *
				(which ? 0.5 + i * 3 % TREE_FORMS * 0.045 : 0.72 + i * 5 % TREE_FORMS * 0.085);
			Stamp *stamp = &stamps[kind * STAMPS + i];
			*stamp = stamps[0];
			stamp->marks = NULL;
			stamp->count = stamp->room = 0;
			stamp->lift = i % 3 == 2 ? 0 : -1;
			double sun = js_round((double)suns[which][i % 3] * 100) / 100;
			Plant plant = {0, 0, size * by, s->seed + (uint32_t)((which == 0 ? 11 : which == 1 ? 13 : 17) * i), s->light, sun};
			Brush own = {.stamp = stamp};
			if (which) paint_crown(&own, &plant);
			else paint_conifer(&own, &plant, FIR);
		}
}

/* Land that comes in from the side as a steep slope, wooded all over, with a stony beach along it. */
void paint_headland(const Brush *b, const Shore *s) {
	const Land *l = b->pen.l;
	uint32_t seed = s->seed;
	double tall = s->tall, unit = l->unit, growth = l->growth, wide = shore_width(s);
	Bumps suns = {.seed = seed + 63}, lies = {.seed = seed + 64};
	for (int x = bigger(floored(s->from), 0); x < smaller(raised(s->to), l->columns); x++) {
		int water = headland_line(l, s, x);
		double beach = beach_at(l, s, x);
		for (int y = bigger(headland_ridge(l, s, x), 0); y <= water; y++) {
			int over = water - y;
			double lie = bumps_at(&lies, x / (unit * 0.03), y / (unit * 0.013));
			if (over < beach) dab(b, x, y, PAINT_GROUND, over == 0 ? 2 : 3.4 + lie * 2);
			/* A strip of grass between the stones and the wood. */
			else dab(b, x, y, PAINT_TREE, over < beach + unit * 0.02 || growth <= 0.1 ? 2.2 + lie * 2 : lie * 1.3);
		}
	}
	double each = most(tall * 0.04, 1.6), size = most(tall * 0.23, 5);
	int ranks = bigger(whole(tall * 0.8 / (size * 0.3)), 2), abreast = raised(wide / each), count = growth <= 0.1 ? 0 : ranks * abreast;
	Stamp *stamps = arena_alloc(l->arena, (SHRUBS + 1) * STAMPS * sizeof *stamps);
	stamps[0] = (Stamp){.arena = l->arena, .reach = whole(size * 1.7) + 12};
	stamps[0].places = arena_alloc(l->arena, (size_t)square(2 * stamps[0].reach + 1) * sizeof *stamps[0].places);
	if (count) stamp_trees(s, size, stamps);
	int *columns = arena_alloc(l->arena, (size_t)(count * 2 + 1) * sizeof *columns), *rows = columns + count;
	for (int k = 0; k < count; k++) {
		int row = k / abreast, i = k % abreast, id = row * 512 + i;
		int x = columns[k] = whole(s->from + (i + chance(seed, id, 71)) * each);
		double down = (row + chance(seed, id, 72) * 0.9) / ranks;
		rows[k] = whole(lerp(headland_ridge(l, s, x), headland_line(l, s, x) - beach_at(l, s, x) - unit * 0.012, down));
	}
	const int *order = by_row(l->arena, rows, count);
	for (int k = 0; k < count; k++) {
		int one = order[k], id = one / abreast * 512 + one % abreast, x = columns[one], y = rows[one];
		double u = in_within(s, x);
		if (chance(seed, id, 73) >= 0.25 + growth * 0.6 || u < 0.03) continue;
		double sun = bumps_at(&suns, x / (unit * 0.13), y / (unit * 0.1)) + (chance(seed, id, 74) - 0.5) * 0.35;
		/* Broad trees keep together, more of them down by the water. */
		bool is_broad = bumps_at(&lies, x / (unit * 0.08) + 50, y / (unit * 0.06)) > 0.66;
		int form = floored(chance(seed, id, 75) * TREE_FORMS) * 3 + (sun > 0.74 ? 2 : sun > 0.44 ? 1 : 0);
		/* It comes nearer from its tip on, so its trees are smaller out there, and at its tip there's only scrub: the wood ends in a
		 * slope and not in a wall. */
		int near = within(floored(u * 3.4 + (chance(seed, id, 77) - 0.5) * 0.7), 0, 2);
		const Stamp *stamp = &stamps[(u < 0.05 + chance(seed, id, 76) * 0.12 ? SHRUBS : is_broad * 3 + near) * STAMPS + form];
		for (int i = 0; i < stamp->count; i++)
			dab(b, x + stamp->marks[i].x, y + stamp->marks[i].y, stamp->marks[i].paint, stamp->marks[i].tone);
	}
	int stones = whole(wide / (unit * 0.022));
	for (int i = 0; i < stones; i++) {
		int x = whole(s->from + chance(seed, i, 92) * wide), y = whole(headland_line(l, s, x) - chance(seed, i, 93) * beach_at(l, s, x));
		paint_pebble(b, x, y, unit * (0.004 + pow(chance(seed, i, 91), 3) * 0.018), seed + (uint32_t)i, s->light);
	}
}
