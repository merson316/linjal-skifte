#include "own.h"
#include "pixel_parts.h"

/* What's far off in a Pixel land: single mountains, ranges right across the picture, wooded hills before them, and heavy cloud over
 * it all. */

static double ridged(double n) { return 1 - fabs(2 * n - 1); }

/* --- One mountain, worked out as a small map of what every pixel of it is --- */

/* The slopes an outline takes, across for each row down: whole steps, so its edge runs clean. */
static double clean_slope(double wanted) {
	static const double slopes[] = {1.0 / 3, 1.0 / 2, 1, 2, 3, 4};
	double best = slopes[0];
	for (int i = 1; i < 6; i++)
		if (fabs(log(slopes[i] / wanted)) < fabs(log(best / wanted))) best = slopes[i];
	return best;
}

/* The first row of a mountain at each column it reaches, from its left end. */
Outline mountain_outline(Arena *arena, const Mountain *m) {
	int x = m->x, peak = m->peak, foot = m->foot, tall = bigger(foot - peak, 1), from = floored(x - m->left);
	int wide = bigger(raised(x + m->right) - from + 1, 1);
	Outline of = {from, wide, arena_alloc(arena, (size_t)wide * sizeof *of.tops)};
	for (int i = 0; i < wide; i++) {
		double reach = from + i < x ? m->left : m->right, u = (from + i - x) / reach;
		of.tops[i] = foot;
		if (m->look == LOOKS_ROUND) {
			double bend = (wave_of(m->seed, i / most(tall * 0.8, 4)) - 0.5) * m->roughness * 0.3;
			of.tops[i] = whole(foot - tall * clamp(pow(most(1 - u * u, 0), 1.4) * (1 + bend), 0, 1.2));
		} else if (m->look == LOOKS_MESA) {
			/* A flat top, cliffs, and a skirt of fallen rock. */
			u = fabs(u);
			double notch = floor(wave_of(m->seed, (from + i) / most(reach * 0.16, 2)) * 3) / 3, edge = 0.56 + notch * 0.1 * m->roughness;
			double top = u < edge * 0.72 ? 1 : u < edge ? 0.92 - (notch > 0.4 ? 0.1 : 0) : 0;
			of.tops[i] = whole(foot - tall * most(top, pow(clamp((1 - u) / (1 - edge), 0, 1), 1.3) * 0.42));
		}
	}
	if (m->look == LOOKS_ROUND || m->look == LOOKS_MESA) return of;
	of.tops[within(x - from, 0, wide - 1)] = peak;
	for (int side = -1; side <= 1; side += 2) {
		double reach = side < 0 ? m->left : m->right, cx = x;
		int cy = peak;
		for (int n = 0; n < 400 && cy < foot && fabs(cx - x) < reach + 2; n++) {
			/* Steeper near the summit; now and then a shoulder, or a lower peak of its own. The summit itself keeps to plain slopes, or it
			 * would be a spike or a shelf. */
			double t = (double)(cy - peak) / tall, wild = pow(2, (chance(m->seed, n, side + 5) - 0.5) * 3 * m->roughness);
			double slant = reach / tall * (0.62 + t * 0.75) * wild, slope = clean_slope(t < 0.3 ? clamp(slant, 0.5, 2) : slant);
			bool rises = t > 0.2 && chance(m->seed, n, side + 9) < 0.16 * m->roughness + 0.04;
			int down = bigger(whole(tall * (0.05 + chance(m->seed, n, side + 13) * 0.12)), 1);
			for (int i = 0, steps = rises ? raised(down * 0.5) : down; i < steps; i++) {
				double next = cx + side * slope;
				int row = cy + (rises ? -1 : 1);
				for (int c = whole(cx); c != whole(next) + side; c += side)
					if (c >= from && c < from + wide) of.tops[c - from] = smaller(slope < 1 ? cy : row, foot);
				cx = next;
				cy = row;
			}
		}
	}
	return of;
}

/* What each pixel of a mountain is; 0 is none of it. */
enum { NOTHING, FLANK, LIT_SIDE, DARK_SIDE, SNOWY, SNOWY_DIM };
static const uint8_t CLASS_INKS[] = {INK_BASE, INK_BASE, INK_LIT, INK_DARK, INK_SNOW, INK_SNOW_DIM};

/* Lone pixels in a map given to what's round them: clusters and no noise. */
static void without_specks(uint8_t *map, int wide, int tall) {
	for (int at = 0; at < 2 * wide * tall; at++) {
		uint8_t *own = &map[at % (wide * tall)];
		int x = at % wide, y = at / wide % tall;
		if (!*own) continue;
		int l = x > 0 ? own[-1] : 0, r = x < wide - 1 ? own[1] : 0, u = y > 0 ? own[-wide] : 0, d = y < tall - 1 ? own[wide] : 0;
		int alike = (l == *own) + (r == *own) + (u == *own) + (d == *own);
		if (alike >= 2) continue;
		*own = (uint8_t)(l && l == r ? l : u && u == d ? u : alike ? *own : l ? l : r ? r : u ? u : d ? d : *own);
	}
}

/* Its rows from its highest place down; `light` is the side it's lit from. */
static uint8_t *mountain_map(Arena *arena, const Mountain *m, const Outline *of, int first, int rows, int light) {
	uint32_t seed = m->seed;
	int tall = bigger(m->foot - m->peak, 1), wide = of->wide;
	uint8_t *map = arena_alloc(arena, (size_t)wide * (size_t)rows);
	Bumps folds[2] = {{.seed = seed + 7}, {.seed = seed + 7}};
	double spine = m->x;
	for (int row = 0; row < rows; row++) {
		int y = first + row;
		double t = (double)(y - m->peak) / tall;
		/* The ridge comes down to the viewer in long bends, away from the light on the whole. */
		if (y > m->peak)
			spine += ((chance(seed, floored((y - m->peak) / most(tall * 0.11, 2)), 31) - 0.5) * 2.4 - light * 0.35) *
				(m->look == LOOKS_ROUND ? 0.6 : 1);
		for (int i = 0; i < wide; i++) {
			if (y < of->tops[i]) continue;
			uint8_t *at = &map[row * wide + i];
			int cx = of->from + i;
			if (m->look == LOOKS_MESA) {
				int layer = floored((t * 7 + (wave_of(seed, cx / 9.0) - 0.5) * 0.4) * 1.2);
				bool is_band = (layer % 3 + 3) % 3 == 1, is_cliff = y - of->tops[i] < tall * 0.55 && of->tops[i] < m->foot - tall * 0.45;
				bool is_crack = is_cliff && chance(seed, floored(cx / 2.0), 3) < 0.2, is_facing = (cx - m->x) * light > -m->left * 0.12;
				*at = y == of->tops[i] ? LIT_SIDE : is_crack ? DARK_SIDE : is_facing ? (is_band ? FLANK : LIT_SIDE) : is_band ? DARK_SIDE : FLANK;
				continue;
			}
			double reach = most((cx < spine ? spine - of->from : of->from + wide - spine) * 0.5 + tall * t, 2), s = (cx - spine) / reach;
			bool is_lit = s * light > 0;
			/* Folds fan out from the summit and run down with the slope. */
			double fold = bumps_at(&folds[is_lit], s * 5.5 + (is_lit ? 40 : 0), t * 2.6 + fabs(s) * 1.4);
			double cut = m->look == LOOKS_ROUND ? 0.8 : 0.66 - m->roughness * 0.1;
			*at = is_lit ? (fold > cut ? FLANK : LIT_SIDE) : fold > cut + 0.04 ? FLANK : DARK_SIDE;
			if (m->snow <= 0 || m->look != LOOKS_ROCKY) continue;
			double edge = m->snow * (0.75 + (wave_of(seed + 3, s * 7 + 20) - 0.5) * 0.9);
			if (t < edge || (t < edge * 1.5 && fold < 0.3)) *at = (is_lit ? fold > cut + 0.06 : fold <= cut) ? SNOWY_DIM : SNOWY;
		}
	}
	without_specks(map, wide, rows);
	return map;
}

/* How thick the mist lies, in a few even steps. */
static double veil_of(const Land *l, double t, double depth) { return whole(t * l->land->mist * (1 - depth) * 12) / 8.0; }

void paint_mountain(const Land *l, const Mountain *m, double depth) {
	/* Lit from the sun's side, and from the left where the sun is right behind it. */
	double right = from_right(l, m->x + (m->foot - m->peak) * 0.1);
	Outline of = mountain_outline(l->arena, m);
	int first = m->foot;
	for (int i = 0; i < of.wide; i++) first = smaller(first, of.tops[i]);
	int rows = m->foot - first + 1;
	const uint8_t *map = mountain_map(l->arena, m, &of, first, rows, right > 0 ? 1 : -1), *over = map;
	/* While the sun passes, the light comes down the slope a row at a time. */
	if (right > 0 && right < 1) over = mountain_map(l->arena, m, &of, first, rows, -1);
	Inks inks = inks_at(l, depth, PAINT_ROCK);
	Mist mist = mist_over(l, depth, &inks);
	for (int row = bigger(-first, 0); row < rows && first + row < l->rows; row++) {
		int y = first + row;
		/* Mist lies at its foot, thinning upward. */
		double veil = veil_of(l, pow(clamp((y - (m->foot - l->unit * 0.2)) / (l->unit * 0.2), 0, 1), 1.5), depth);
		for (int i = bigger(-of.from, 0); i < of.wide && of.from + i < l->columns; i++) {
			int own = (row >= right * rows ? over : map)[row * of.wide + i];
			Tone tone;
			if (own == NOTHING) continue;
			if (!mist_at(&mist, of.from + i, y, veil, &tone)) tone = inks.of[CLASS_INKS[own]];
			set_pixel(l, of.from + i, y, tone);
		}
	}
}

/* --- Ranges --- */

typedef struct {
	double at, most, rise;
} Horn;

/* A steep summit and the lower ones on its long shoulders: which of them a column belongs to, and how high the mountain is there. */
static Horn horn_at(double u, uint32_t seed) {
	/* Where each is, how high, and how steep to either side. */
	static const float horns[][4] = {{0, 1, 1.02f, 0.8f}, {0.66f, 0.6f, 0.8f, 0.62f}, {-0.62f, 0.5f, 0.66f, 0.8f}, {1.3f, 0.4f, 0.6f, 0.42f},
		{-1.25f, 0.3f, 0.36f, 0.6f}};
	Horn best = {.rise = -INFINITY};
	for (int i = 0; i < 5; i++) {
		double part[4];
		for (int k = 0; k < 4; k++) part[k] = js_round((double)horns[i][k] * 100) / 100;
		double at = i ? part[0] + (chance(seed + 6, i, 0) - 0.5) * 0.24 : 0, high = i ? part[1] * (0.85 + chance(seed + 7, i, 0) * 0.3) : 1;
		Horn one = {at, high, high - pow(fabs(u - at), 0.86) * part[u < at ? 2 : 3]};
		if (one.rise > best.rise) best = one;
	}
	return best;
}

/* The first row of a range at a column. Crags are long shoulders, broken into teeth; a massif is one great mountain, whose shoulders
 * run down to nothing at either side; a ridge keeps its height, with low saddles between broad summits. */
static int range_top(const Long *r, enum RangeForm form, double roughness, int at) {
	double u = (at - r->x) / r->tall, high, low = 0, top = 1.2;
	uint32_t seed = r->seed;
#define WAVE(n, by, from) wave_of(seed + (n), u * (by) + (from))
#define TOOTH(n, by, from) (ridged(WAVE(n, by, from)) - 0.5)
	if (form == FORM_CRAGS) {
		double teeth = TOOTH(2, 2.1, 40) * 0.12 + TOOTH(3, 5.3, 80) * 0.085 + TOOTH(4, 13, 160) * 0.06;
		high = 0.8 + 0.13 * exp(-square(u / 1.6)) + (WAVE(1, 0.75, 20) - 0.5) * 0.24 + teeth * (0.4 + roughness * 1.2);
		low = 0.15;
	} else if (form == FORM_MASSIF) {
		/* Broad at its top, with summits side by side along it. */
		double slope = clamp(1 - (hypot(u / (u < 0 ? 1.75 : 1.9), 0.13) - 0.05), 0, 1);
		double shoulder = (WAVE(1, 1.9, 20) - 0.5) * 0.3 * least(slope * 3, 1);
		/* Bare rock is broken, and the woods lower down lie smooth on it. */
		double teeth = TOOTH(2, 3.3, 40) * 0.2 + TOOTH(3, 8.3, 80) * 0.1 + TOOTH(4, 19, 160) * 0.05;
		if (slope <= 0) return r->foot + 1;
		high = pow(slope, 0.92) * (0.97 + shoulder) + teeth * (slope * slope) * (0.4 + roughness * 0.9);
	} else if (form == FORM_RIDGE) {
		double teeth = TOOTH(3, 4.1, 80) * 0.07 + TOOTH(4, 11, 160) * 0.045;
		high = 0.84 + 0.05 * exp(-square(u / 1.3)) + (WAVE(1, 0.5, 20) - 0.5) * 0.1 + TOOTH(2, 1.35, 40) * 0.22 + teeth * (0.4 + roughness);
		low = 0.2;
		top = 1.15;
	} else {
		u *= r->turn;
		double rise = horn_at(u, seed).rise;
		double teeth = (TOOTH(2, 3.3, 40) - 0.1) * 0.1 + (TOOTH(3, 8.3, 80) - 0.1) * 0.07 + (TOOTH(4, 19, 160) - 0.1) * 0.04;
		if (rise <= 0) return r->foot + 1;
		high = rise + teeth * (0.5 + roughness * 0.8) * clamp(rise * 4, 0, 1);
		top = 1.05;
	}
	return whole(r->foot - r->tall * clamp(high, low, top));
}

/* What a place on a mountain is once its rock's tones are used up: snow in the light, or in shade. */
enum { SNOW_FROM = 7 };

/* Lone pixels given to what's round them, so rock is planes and not noise. */
static void clean_rock(uint8_t *map, int wide, int rows) {
	for (int y = 1; y < rows - 1; y++)
		for (int x = 1; x < wide - 1; x++) {
			uint8_t *own = &map[y * wide + x], l = own[-1], r = own[1], u = own[-wide], d = own[wide];
			if (*own && l && r && u && d && (l == *own) + (r == *own) + (u == *own) + (d == *own) < 2) *own = l == r ? l : u;
		}
}

/* A rugged range: buttresses and gullies lit from one side, snow left in the gullies. */
void paint_range(const Land *l, const Long *range, enum RangeForm form) {
	/* On a ridge and a summit snow lies in its own light and shade, with the wood in points up their ribs. */
	bool is_summit = form == FORM_SUMMIT, is_fine = form == FORM_RIDGE || is_summit;
	int columns = l->columns, foot = range->foot, first = foot, turn = range->turn, *tops = arena_alloc(l->arena, (size_t)columns * sizeof *tops);
	double tall = range->tall, depth = range->depth, roughness = l->stray, snow = l->snow;
	uint32_t seed = range->seed;
	for (int x = 0; x < columns; x++) {
		tops[x] = range_top(range, form, roughness, x);
		first = smaller(first, tops[x]);
	}
	first = bigger(first, 0);
	/* Down to the water, whatever stands in front of it. */
	int high = bigger(smaller(l->horizon, l->rows - 1) - first + 1, 0), wide = columns + 2;
	/* How far each place stands out: ribs of rock that run down and fan out, smaller on larger. */
	float *rock = arena_alloc(l->arena, (size_t)wide * (size_t)(high + 1) * sizeof *rock);
	double *fans = arena_alloc(l->arena, (size_t)wide * sizeof *fans);
	Horn *horns = arena_alloc(l->arena, (size_t)wide * sizeof *horns);
	Bumps leans = {.seed = seed + 20}, ribs = {.seed = seed + 21}, folds = {.seed = seed + 22}, cracks = {.seed = seed + 23},
		chips = {.seed = seed + 24};
#define HORN_U(i) (((i) - 1 - range->x) / tall * turn)
	for (int i = 0; i < wide; i++) {
		fans[i] = (wave_of(seed + 19, (i - 1) / tall * 1.4) - 0.5) * (is_fine ? 0.8 : 1.5);
		if (is_summit) horns[i] = horn_at(HORN_U(i), seed);
	}
	/* How far below its own summit a place is. */
#define UNDER_HORN(i, row) most(horns[i].most - (foot - first - (row)) / tall, 0)
	for (int row = 0; row <= high; row++)
		for (int i = 0; i < wide; i++) {
			double u = (i - 1) / tall, v = (first + row - tops[within(i - 1, 0, columns - 1)]) / tall;
			/* They spread as they come down, one way from one summit and the other from the next. On a summit they all come down from its
			 * top. */
			double from = is_summit ? horns[i].at + (HORN_U(i) - horns[i].at) / (0.34 + UNDER_HORN(i, row)) * 0.72 : u + fans[i] * v;
			double lean = from + (bumps_at(&leans, u * 2.2, v * 2.6) - 0.5) * (is_fine ? 0.24 : 0.4);
			rock[row * wide + i] = (float)(ridged(bumps_at(&ribs, lean * 3.1, v * 2.1)) + ridged(bumps_at(&folds, lean * 7.3 + 9, v * 4.6)) * 0.55 +
				ridged(bumps_at(&cracks, lean * 15 + 9, v * 11)) * (0.14 + roughness * 0.2) +
				ridged(bumps_at(&chips, lean * 29 + 9, v * 23)) * (0.03 + roughness * 0.1));
		}
#define ROCK(at) ((double)rock[at])
	uint8_t *map = arena_alloc(l->arena, (size_t)columns * (size_t)high + 1);
	/* From a height on, first in the hollows and at last on all but the steepest ribs. */
	double snow_line = lerp(1.02, 0.1, snow), slant = tall * 0.021;
	Bumps broads = {.seed = seed + 30}, streaks = {.seed = seed + 34}, lines = {.seed = seed + 40};
	for (int x = 0; x < columns; x++) {
		int light = light_at(l, x);
		double patch = wave_of(seed + 33, x / tall * 2.1);
		for (int row = bigger(tops[x] - first, 0); row < high && tops[x] <= foot; row++) {
			int at = row * wide + x + 1;
			double t = (first + row - tops[x]) / tall, up = (foot - first - row) / tall;
			double across = (ROCK(at + 1) - ROCK(at - 1)) * -light, down = ROCK(at) - ROCK(smaller(row + 1, high) * wide + x + 1);
			/* Broad sides of the mountain lie in the light or out of it, as cloud goes over. */
			double broad = bumps_at(&broads, x / tall * 1.3, t * 1.2) - 0.5, face = 0;
			/* A summit has two faces, with a crooked edge between them from its top down. */
			if (is_summit) {
				double under = UNDER_HORN(x + 1, row);
				double edge = horns[x + 1].at + (wave_of(seed + 35, under * 7) - 0.4) * 0.3 * least(under * 2, 1);
				face = clamp((HORN_U(x + 1) - edge) * 9, -1, 1) * light * turn * clamp(1.3 - under, 0.35, 1);
			}
			double tone = 2.7 + across * slant * 12 + down * slant * 7 + broad * 1.5 + face * 0.95;
			/* Beds of rock run across it, dipping a little. */
			tone += wave_of(seed + 31, t * 21 + x / tall * 2.2) < 0.2 ? -0.7 : 0;
			int own = within(whole(tone), 1, 4) + 1;
			bool is_snow = false;
			if (is_fine) {
				is_snow = snow > 0 && least((up - snow_line) * 1.5, 0.42) + (1 - ROCK(at)) * 0.75 + (patch - 0.5) * 0.5 > 0.1;
			} else if (snow > 0 && (form != FORM_MASSIF || up > 0.5) && t > 0.06 && t < 0.35 + snow * 0.9 && patch > 0.92 - snow * 0.75) {
				/* It lies in the narrow gullies, a streak to each. */
				is_snow = ridged(bumps_at(&streaks, x / tall * 7 + t * 2.2, t * 1.6)) > 0.99 - snow * 0.14 || (snow > 0.7 && ROCK(at) < 0.9);
			}
			/* Its light side, its shaded one, and the blue of its deepest folds. */
			double tilt = is_fine ? across * slant * 12 + broad * 1.4 + face * 0.8 : 0;
			map[row * columns + x] = (uint8_t)(!is_snow ? own : tilt > -0.1 ? SNOW_FROM : tilt > -0.75 ? SNOW_FROM + 1 : SNOW_FROM + 2);
		}
	}
	clean_rock(map, columns, high);
	Brush brush = brush_with((Pen){l, NULL}, depth);
	int steps = steps_of(l, RAMP_SKY);
	/* The air has colours of its own for land that has. The rest pales in drifts, up from its foot. */
	bool is_hazy = ramp_of(l, PAINT_ROCK, 0) < 0;
	Inks inks = inks_at(l, depth, PAINT_ROCK);
	Mist mist = mist_over(l, depth, &inks);
	for (int row = 0; row < high; row++) {
		int y = first + row;
		double veil = veil_of(l, pow(clamp(1 - (foot - y) / (tall * 0.75), 0, 1), 1.3), depth), climb = (foot - y) / tall;
		for (int x = 0; x < columns; x++) {
			int own = map[row * columns + x];
			double out = ROCK(row * wide + x + 1);
			Tone drift;
			if (!own) continue;
			if (is_hazy && mist_at(&mist, x, y, veil, &drift)) {
				set_pixel(l, x, y, drift);
				continue;
			}
			/* Wood climbs up out of the valley, along the ribs. */
			double line = 0.16 + l->growth * 0.3 + (bumps_at(&lines, x / tall * 3.4, climb * 3) - 0.5) * 0.5 +
				(is_fine ? (chance(seed + 41, x, 0) - 0.5) * 0.07 + (out - 1) * 0.12 : 0);
			/* Its folds show through the woods on one great mountain. */
			if (own < SNOW_FROM && climb < line && out > 0.55) dab(&brush, x, y, PAINT_TREE, form != FORM_CRAGS ? own - 1 : own > 3 ? 2 : 1);
			else if (own < SNOW_FROM) dab(&brush, x, y, PAINT_ROCK, own - 1);
			else set_sky(l, x, y, bigger(steps - (is_fine ? own - SNOW_FROM : chance(seed, x >> 2, y >> 1) < 0.3), 0));
		}
	}
}

/* A hill covered in trees: row upon row of small spires, each lit on one side, in patches of sun and of shade. Far off the rows are
 * so close that it's no more than a nap on it. */
void paint_hill(const Land *l, const Long *hill, double tree) {
	uint32_t seed = hill->seed;
	int columns = l->columns, foot = hill->foot, first = foot, last = bigger(foot, l->horizon), *tops = arena_alloc(l->arena, (size_t)columns * sizeof *tops);
	double tall = hill->tall, unit = l->unit, depth = hill->depth;
	Brush brush = brush_with((Pen){l, NULL}, depth);
	Bumps large = {.seed = seed + 9}, small = {.seed = seed + 10};
#define SUN(x, y) (bumps_at(&large, (x) / unit * 5.5, (y) / unit * 15) * 0.7 + bumps_at(&small, (x) / unit * 14, (y) / unit * 30) * 0.3)
	bool is_wooded = l->growth > 0.12;
	for (int x = 0; x < columns; x++) {
		double u = (x - hill->x) / (tall * 4.4), rise = pow(most(1 - pow(fabs(u), 1.7), 0), 1.25);
		double bump = (wave_of(seed + 1, u * 5 + 30) - 0.5) * 0.24 * l->stray * (rise > 0);
		tops[x] = whole(foot - tall * clamp(rise * (1 + bump), 0, 1.2));
		first = smaller(first, tops[x]);
		for (int y = bigger(tops[x], 0); y <= last && tops[x] < foot; y++)
			dab(&brush, x, y, is_wooded ? PAINT_TREE : PAINT_GROUND, is_wooded ? 1 : SUN(x, y) > 0.55 ? 3 : 2);
	}
	if (!is_wooded) return;
	double step = most(tree * 0.42, 1.5), each = most(tree * 0.5, 2), y = first;
	for (int row = 0; y <= last + step; y += step, row++)
		for (int i = -1; i * each < columns; i++) {
			int x = whole((i + 0.5 * (row % 2) + (chance(seed, i, row) - 0.5) * 0.7) * each);
			int base = whole(y + (chance(seed, i, row + 700) - 0.5) * step);
			if (x < 0 || x >= columns || base < tops[x] || base > l->horizon || tops[x] >= foot) continue;
			int h = bigger(whole(tree * (0.7 + chance(seed, i, row + 900) * 0.6)), 2), light = light_at(l, x);
			double sun = SUN(x, base);
			/* Only what's near has the sun full on it; far off it's all one dark wood. */
			int lit = chance(seed, i, row + 1100) >= 0.55 ? 1 : (sun > 0.6 ? 3 : sun > 0.47 ? 2 : 1) + (depth > 0.47);
			for (int up = 0; up < h; up++) {
				int half = floored((double)(h - up) / h * tree * 0.24 + 0.4);
				for (int dx = -half; dx <= half; dx++) {
					bool is_lit = dx * light > 0 || (dx == 0 && up > h * 0.35);
					dab(&brush, x + dx, base - up, PAINT_TREE, is_lit ? lit : up < h * 0.25 || lit < 2 ? 0 : 1);
				}
			}
		}
	/* Haze gathers at its foot, before what's nearer. */
	double veil = l->land->mist * (1 - depth) * tall * 0.3;
	for (int row = whole(foot - veil); veil > 0 && row <= foot; row++)
		for (int x = 0; x < columns; x++)
			if (row >= tops[x] && (row - foot + veil) / veil > threshold_at(l, x, row) * 1.6) dab(&brush, x, row, PAINT_TREE, 2);
}

/* --- Heavy cloud all over a sky, and the low cloud that lies on the mountains, of the same stuff --- */

/* Heaps and folds over a plane, from 0 to 1: large ones, and smaller ones on those. */
typedef struct {
	Bumps aside[2], heaps[4];
} Billows;

static Billows billows_of(uint32_t seed) {
	Billows b = {.aside = {{.seed = seed + 11}, {.seed = seed + 12}}};
	for (uint32_t i = 0; i < 4; i++) b.heaps[i].seed = seed + i;
	return b;
}

static double billow_at(Billows *b, double x, double y) {
	double u = x + (bumps_at(&b->aside[0], x * 0.8, y * 0.8) - 0.5) * 1.1, v = y + (bumps_at(&b->aside[1], x * 0.8, y * 0.8) - 0.5) * 0.9;
	return bumps_at(&b->heaps[0], u, v) * 0.5 + bumps_at(&b->heaps[1], u * 2.1, v * 2.1) * 0.27 + bumps_at(&b->heaps[2], u * 4.3, v * 4.3) * 0.15 +
		bumps_at(&b->heaps[3], u * 8.7, v * 8.7) * 0.08;
}

#define CLOUD_DRIFT 0.3 /* how far cloud drifts in a turn, of the picture's shorter side */

static uint32_t deck_seed(const Land *l, const char *id) { return l->seed + (uint32_t)own_place(id) * 977; }

/* How light the cloud is at each pixel of the sky, in steps of the sky's colours. */
float *overcast_of(const Land *l, const char *id, double layering) {
	int columns = l->columns, rows = l->horizon + 1, steps = steps_of(l, RAMP_SKY);
	double unit = l->unit, drift = unit * CLOUD_DRIFT;
	uint32_t seed = deck_seed(l, id);
	size_t area = (size_t)columns * (size_t)rows;
	float *heaps = arena_alloc(l->arena, area * sizeof *heaps), *lights = arena_alloc(l->arena, area * sizeof *lights),
		*level = arena_alloc(l->arena, area * sizeof *level);
	Billows billows[2] = {billows_of(seed + 301), billows_of(seed + 301)};
	/* In layers they're long and thin, more so the farther off, with streaks of light between. */
	Bumps streaks[2] = {{.seed = seed + 305}, {.seed = seed + 305}}, wisps[2] = {{.seed = seed + 306}, {.seed = seed + 306}};
	for (int y = 0; y < rows; y++) {
		/* They're closer together the farther off, down by the horizon. */
		double off = (double)y / rows, far = 1 + off * 0.9, by_x = layering > 0 ? lerp(2.1, 1.5, layering) : 2.1;
		double down = y / unit * 3.4 * far * (layering > 0 ? 1 + layering * (0.5 + off * 1.5) : 1);
		for (int x = 0; x < columns; x++) {
#define ACROSS(by) ((x - (by)) / unit * far * by_x)
#define HEAP(by, which) billow_at(&billows[which], layering > 0 ? ACROSS(by) : (x - (by)) / unit * 2.1 * far, down)
#define LIGHT(by, which) (bumps_at(&streaks[which], ACROSS(by) * 1.7, down * 1.5) * 0.65 + bumps_at(&wisps[which], ACROSS(by) * 5, down * 4) * 0.35)
			heaps[y * columns + x] = (float)DRIFTING(l->flow, drift, HEAP);
			if (layering <= 0) continue;
			double streak = DRIFTING(l->flow, drift, LIGHT);
			lights[y * columns + x] = (float)(layering * (most(streak - 0.56, 0) * (0.4 + off * 2.3) * 2.1 - 0.09));
		}
	}
	/* Somewhere the light comes through. */
	int side = chance(seed, 303, 0) < 0.35 ? -1 : 1, fall = bigger(whole(unit * 0.018), 1);
	double bx = columns * (0.5 + side * (0.24 + chance(seed, 304, 0) * 0.16)), by = l->horizon * 0.42;
	double middle = lerp(0.1, 0.47, clamp((l->hour.bright - 0.42) / 0.58, 0, 1));
	for (int y = 0; y < rows; y++)
		for (int x = 0; x < columns; x++) {
			int at = y * columns + x;
			/* The tops of the heaps take the light, and their undersides lie in shade. */
			double heap = (double)heaps[at], under = (double)heaps[smaller(y + fall, rows - 1) * columns + bigger(x - fall, 0)];
			double through = exp(-square((x - bx) / (unit * 0.42)) - square((y - by) / (l->horizon * 0.5)));
			double tone = middle + (heap - 0.5) * 1.55 + (heap - under) * 2.2 + through * 0.42 * l->hour.bright;
			level[at] = (float)(clamp(tone + (double)lights[at], 0.06, 1) * steps);
		}
	return level;
}

/* Flat for most of the way between two colours, so cloud is patches of tone and not all dots. */
static double in_patches(double level) {
	double under = floor(level);
	return under + clamp((level - under - 0.5) / 0.26 + 0.5, 0, 1);
}

/* Cloud over a share of the sky, all of it at 1. */
void paint_overcast(const Land *l, const float *clouds, const PixelDeck *deck) {
	uint32_t seed = deck_seed(l, deck->id) + 341;
	Billows billows[2] = {billows_of(seed), billows_of(seed)};
	for (int y = 0; y < smaller(l->horizon + 1, l->rows); y++)
		for (int x = 0; x < l->columns; x++) {
			double cloud = (double)clouds[y * l->columns + x];
			if (deck->cover < 1) {
				/* In long banks, closer together down by the horizon. */
#define BANK(by, which) billow_at(&billows[which], (x - (by)) / l->unit * 1.25, y / l->unit * (4 + (double)y / l->horizon * 4))
				double inside = (0.24 + deck->cover * 0.56 - DRIFTING(l->flow, l->unit * CLOUD_DRIFT, BANK)) / 0.1;
				if (inside <= 0) continue;
				/* It thins out at its edges, and before open sky it's never the darker of the two. */
				double sky = sky_tone_at(l, y) * steps_of(l, RAMP_SKY);
				cloud = lerp(sky + 0.4, most(cloud, sky + 0.7), least(inside, 1));
			}
			set_sky(l, x, y, in_patches(cloud));
		}
}

/* Cloud lying low, in front of the mountains: the sky's own, worn thin along its lower edge. */
void paint_low_cloud(const Land *l, const float *clouds, const Cloud *of) {
	double wide = of->wide, half = wide / 2, high = wide * 0.17, x = of->x, y = of->y;
	Billows billows[2] = {billows_of(of->seed), billows_of(of->seed)};
	for (int row = bigger(floored(y - high * 2.4), 0); row < smaller(raised(y + high * 1.5), l->horizon); row++)
		for (int at = bigger(floored(x - half * 1.2), 0); at < x + half * 1.2 && at < l->columns; at++) {
			double u = (at - x) / half, v = (row - y) / high;
			/* Flat above, where it goes over into the sky, and in rags below. */
#define RAG(by, which) billow_at(&billows[which], (at - (by)) / wide * 7, row / wide * 15)
			double rim = 1 - pow(fabs(u), 2.6) - (v > 0 ? v * v : pow(v * 0.45, 6));
			double body = rim + (DRIFTING(l->flow, l->unit * CLOUD_DRIFT, RAG) - 0.5) * (v < 0 ? 0.5 : 1.5) - 0.1;
			/* The last of its rags are half there: the mountain shows through them. */
			if (body <= 0 || (body < 0.05 && threshold_at(l, at, row) > 0.5)) continue;
			double shade = clamp(v, 0, 1) * 0.5 + (wave_of(of->seed + 5, at / (wide * 0.08)) - 0.5) * 0.3;
			set_sky(l, at, row, clamp(in_patches((double)clouds[row * l->columns + at] - shade), 0, steps_of(l, RAMP_SKY)));
		}
}

/* Cloud lying on the tops of what's behind it, down to a row. Above them it's the sky's own, so nobody sees where the one ends, and
 * its underside hangs in folds and rags before the rock. `tops` is the first row of the land behind at each column. */
void paint_crest_cloud(const Land *l, const float *clouds, const Cloud *of, const int *tops) {
	double unit = l->unit, half = of->wide / 2, drift = unit * CLOUD_DRIFT, deep = unit * 0.1, cap = unit * 0.075;
	int steps = steps_of(l, RAMP_SKY), reach = bigger(whole(unit * 0.05), 1);
	double light = lerp(0.72, 1, clamp((l->hour.bright - 0.42) / 0.3, 0, 1));
	uint32_t seed = of->seed;
	Bumps heaps[2] = {{.seed = seed + 31}, {.seed = seed + 31}}, rags[2] = {{.seed = seed + 32}, {.seed = seed + 32}};
	for (int at = bigger(floored(of->x - half), 0); at < of->x + half && at < l->columns; at++) {
		/* It lifts off the tops towards its ends, and goes over them in one line, not up and down every tooth. */
		double ends = pow(fabs((at - of->x) / half), 2.4), lift = ends * unit * 0.42, crest = 0;
		int from = bigger(at - reach, 0), to = smaller(at + reach + 1, l->columns);
		for (int x = from; x < to; x++) crest += tops[x];
		crest /= to - from;
		for (int row = 0; row < of->y + deep && row < l->horizon; row++) {
#define CREST(by, which) bumps_at(&heaps[which], (at - (by)) / unit * 7, row / unit * 9)
#define SHRED(by, which) bumps_at(&rags[which], (at - (by)) / unit * 19, row / unit * 34)
			double heap = DRIFTING(l->flow, drift, CREST) - 0.5, rag = DRIFTING(l->flow, drift, SHRED) - 0.5;
			/* How far over its lowest a place is, in depths of its underside, and under its top. */
			double over = (of->y - lift - row) / deep + heap * 1.5 + rag * 0.7;
			double under = (row - crest) / cap + (1 - ends) * 1.1 + heap * 1.3 + rag * 0.35, body = least(over, row < tops[at] ? under : 1);
			if (body <= 0 || (body < 0.16 && threshold_at(l, at, row) > body / 0.16)) continue;
			/* Dark under its folds and light where they turn up, and then the sky's own. */
			double fold = (0.56 + heap * 0.6 + rag * 0.4 + clamp(over, 0, 1) * 0.28) * steps * light;
			double tone = lerp(fold, (double)clouds[row * l->columns + at], clamp((over - 0.8) / 1.2, 0, 1) * 0.75);
			set_sky(l, at, row, clamp(in_patches(tone), 0, steps));
		}
	}
}

/* A long thin cloud that lies along a slope, higher up the one way than the other. */
void paint_slope_cloud(const Land *l, const Cloud *of) {
	double wide = of->wide, half = wide / 2, drift = l->unit * CLOUD_DRIFT * 0.6, high = most(wide * 0.075, 1.5);
	int steps = steps_of(l, RAMP_SKY);
	uint32_t seed = of->seed;
	Bumps heaps[2] = {{.seed = seed + 21}, {.seed = seed + 21}}, wisps[2] = {{.seed = seed + 22}, {.seed = seed + 22}};
	for (int at = bigger(floored(of->x - half), 0); at < of->x + half && at < l->columns; at++) {
		double u = (at - of->x) / half;
		/* It climbs the slope in the middle, and runs out level at either end. Its top is heaped, and its underside worn to threads. */
		double middle = of->y - of->side * sin(u * 1.5) * half * 0.3, full = clamp((1 - pow(fabs(u), 2.2)) * 1.15, 0, 1);
		double top = high * full * (0.35 + wave_of(seed + 5, u * 3.4 + 9) * 1.1), under = high * full * (0.3 + wave_of(seed + 6, u * 5.2 + 9) * 0.7);
		for (int row = bigger(floored(middle - top * 1.3) - 1, 0); row < middle + under * 1.8 && row < l->horizon; row++) {
			double v = row < middle ? (middle - row) / (top + 0.1) : (row - middle) / (under + 0.1);
#define PUFF(by, which) bumps_at(&heaps[which], (at - (by)) / wide * 13, row / wide * 17)
#define THREAD(by, which) bumps_at(&wisps[which], (at - (by)) / wide * 9 - row / wide * 7, row / wide * 58)
			double heap = DRIFTING(l->flow, drift, PUFF) - 0.5, thread = DRIFTING(l->flow, drift, THREAD) - 0.5;
			double body = 1 - v + (row < middle ? heap * 0.7 : thread * 1.5);
			if (body <= 0 || (body < 0.14 && threshold_at(l, at, row) > body / 0.14)) continue;
			set_sky(l, at, row, clamp(js_round((0.72 + (middle - row) / high * 0.22 + heap * 0.4) * steps), 2, steps));
		}
	}
}
