#include "pixel_parts.h"

/* What stands near enough to be seen for what it is: stones, tufts, trees with air between their boughs, and those so near that
 * their bark and their leaves show. */

void paint_pebble(const Brush *b, int x, int y, double wide, uint32_t seed, int light) {
	double half = most(wide / 2, 0.6), high = most(half * (0.75 + chance(seed, 1, 0) * 0.5), 1);
	for (int up = 0; up <= high; up++) {
		int reach = whole(half * sqrt(most(1 - square(up / (high + 0.6)), 0)));
		for (int dx = -reach; dx <= reach; dx++) {
			double lit = up / high + dx / most(half, 1) * light * 0.5;
			dab(b, x + dx, y - up, PAINT_ROCK, lit > 0.55 ? 5 : lit > 0.15 ? 4 : up == 0 ? 1 : 3);
		}
	}
}

/* Blades from one foot, leaning out. */
void paint_tuft(const Brush *b, int x, int y, double tall, uint32_t seed, int blades, double sway) {
	for (int i = 0; i < blades; i++) {
		double lean = (chance(seed, i, 1) - 0.5) * 1.3, high = most(tall * (0.5 + chance(seed, i, 2) * 0.5), 1);
		double foot = x + (chance(seed, i, 3) - 0.5) * blades * 0.55;
		int tone = 2 + floored(chance(seed, i, 4) * 3);
		for (int up = 0; up < high; up++) {
			double s = up / high;
			dab(b, whole(foot + lean * high * 0.5 * s * s + sway * s * s), y - up, PAINT_TREE, up < high * 0.25 ? 1 : tone);
		}
	}
}

/* --- Boulders and banks --- */

/* How high a boulder is, in thousandths, at each so many thousandths of the way across. */
static const uint16_t SHARP[][2] = {{0, 300}, {10, 780}, {25, 1000}, {60, 985}, {150, 880}, {240, 800}, {270, 830}, {420, 720}, {500, 580},
	{660, 500}, {800, 420}, {900, 240}, {960, 100}, {1000, 0}};
static const uint16_t ROUND[][2] = {{0, 0}, {80, 500}, {250, 880}, {450, 1000}, {680, 900}, {880, 550}, {1000, 0}};
static const uint16_t BROKEN[][2] = {{0, 0}, {100, 450}, {220, 620}, {380, 1000}, {520, 860}, {660, 900}, {850, 400}, {1000, 0}};

static double form_at(const uint16_t (*form)[2], double u) {
	int next = 0;
	while (form[next][0] / 1000.0 < u) next++;
	if (!next) return form[0][1] / 1000.0;
	double a = form[next - 1][0] / 1000.0, b = form[next][0] / 1000.0;
	return lerp(form[next - 1][1] / 1000.0, form[next][1] / 1000.0, (u - a) / most(b - a, 1e-6));
}

typedef struct {
	const uint16_t (*form)[2];
	uint32_t seed;
	double tall, wide, from;
	int side;
	Bumps bends, blocks, grains, pits, cracks;
} Boulder;

/* How far its face stands out at a place: blocks split along its beds, which lean the way it does, and the grain on them. */
static double face_at(Boulder *r, double dx, double up) {
	double u = dx * r->side / r->tall, v = up / r->tall, along = u * 0.8 + v * 0.6, across = v * 0.8 - u * 0.6;
	double bend = (bumps_at(&r->bends, u * 3, v * 3) - 0.5) * 0.5;
	return (1 - fabs(2 * bumps_at(&r->blocks, along * 2.6 + 9 + bend, across * 3.4) - 1)) * 1.2 +
		(1 - fabs(2 * bumps_at(&r->grains, along * 7 + 9, across * 9 + bend) - 1)) * 0.5 + bumps_at(&r->pits, u * 21, v * 21) * 0.3;
}

/* A sharp one stands on its low end, with its prow out over the ground. */
static int boulder_foot(const Boulder *r, int dx) {
	double under = r->form == SHARP ? r->tall * 0.4 * clamp(1 - (dx * r->side - r->from) / r->wide * 1.35, 0, 1) : 0;
	return whole((wave_of(r->seed + 9, dx / (r->tall * 0.13)) - 0.35) * (r->tall * 0.07) * 1.6 + under);
}

static double boulder_top(const Boulder *r, int dx) {
	double u = clamp((dx * r->side - r->from) / r->wide, 0, 1);
	double chips = (wave_of(r->seed, u * 9 + 3) - 0.5) * 0.1 + (wave_of(r->seed + 1, u * 27 + 3) - 0.5) * 0.045;
	return r->tall * most(form_at(r->form, u) + chips * least(least(u * 8, (1 - u) * 5), 1), 0);
}

/* Its steep side, worn in and out from the top down, in ledges and small nicks. */
static double worn_at(const Boulder *r, double up) {
	double v = up / r->tall;
	return r->tall * (((1 - v) * 0.05 + (wave_of(r->seed + 12, v * 4.3) - 0.3) * 0.075) * clamp((1 - v) * 7, 0.15, 1) +
		(wave_of(r->seed + 13, v * 11) - 0.5) * 0.035 + (wave_of(r->seed + 14, v * 31) - 0.5) * 0.02);
}

/* Planes broken off it in the light and in shade, pits, cracks and a dark foot. */
void paint_boulder(const Brush *b, const Plant *at, int look, int side) {
	const Land *l = b->pen.l;
	uint32_t seed = at->seed;
	int x = at->x, y = at->y, light = at->light;
	double tall = at->tall, wide = most(tall * (look == LOOKS_SHARP ? 0.98 : look == LOOKS_ROUND ? 1.35 : 1.2), 3), from = -wide / 2;
	Boulder r = {look == LOOKS_SHARP ? SHARP : look == LOOKS_ROUND ? ROUND : BROKEN, seed, tall, wide, from, side,
		{.seed = seed + 4}, {.seed = seed + 5}, {.seed = seed + 6}, {.seed = seed + 7}, {.seed = seed + 10}};
	bool is_sharp = look == LOOKS_SHARP;
	/* Its shade lies on the ground along its foot, longer on the side away from the light. */
	for (int dx = floored(from); dx <= -from; dx++) {
		double length = tall * (0.05 + 0.03 * wave_of(seed + 15, dx / (tall * 0.09)));
		int column = x + dx - whole(light * tall * 0.03);
		for (int down = 0; down <= length; down++) {
			int row = y - boulder_foot(&r, dx) + down;
			if (is_ground(l, column, row)) dab(b, column, row, PAINT_GROUND, down < length * 0.6 ? 1 : 2);
		}
	}
	/* Past the sides there's nothing to work out, but for what sways in from there on the water. */
	int past = whole(l->unit / 4) + 8;
	for (int dx = bigger(floored(from), -past - x); dx <= least(-from, l->columns + past - x); dx++) {
		double top = boulder_top(&r, dx);
		/* It's sunk in the ground, which rises and falls along its foot. */
		int foot = boulder_foot(&r, dx);
		for (int up = foot; up <= whole(top); up++) {
			double inside = dx * side - from - worn_at(&r, up);
			if (is_sharp && inside < 0) continue;
			double depth = (top - up) / tall, face = face_at(&r, dx, up);
			double lean = (face_at(&r, dx + 1.5, up) - face_at(&r, dx - 1.5, up)) * -light * tall * 0.03;
			double fall = (face - face_at(&r, dx, up + 1.5)) * tall * 0.035;
			/* The upper side is in the light, and what it leans over in shade, with a broken edge. */
			double edge = 0.2 + (wave_of(seed + 8, dx * side / (tall * 0.12)) - 0.5) * 0.2, shade = clamp((depth - edge) / 0.16, 0, 1);
			double tone = 4.7 - shade * 1.2 + (lean + fall) * 1.7 + (face - 0.95) * 0.9;
			/* Cracks along its beds. */
			double u = dx * side / tall, v = up / tall;
			if (fabs(bumps_at(&r.cracks, (u * 0.8 + v * 0.6) * 4, (v * 0.8 - u * 0.6) * 11) - 0.5) < 0.022) tone -= 1.6;
			if (face < 0.46) tone = least(tone, 1.6);
			if (up <= foot + tall * 0.02) tone = least(tone, 1);
			/* Its worn side turns away, and catches light only on its ledges. */
			if (is_sharp && inside < tall * 0.03) tone -= light * side < 0 ? -0.4 : 1.3;
			dab(b, x + dx, y - up, PAINT_ROCK, clamp(tone, 0, 5));
		}
	}
	/* Sand has blown up against it in places, and grass grows there, over its foot. */
	int drifts = bigger(whole(wide / tall * 3.4), 2);
	for (int i = 0; i < drifts; i++) {
		double middle = from + (i + chance(seed, i, 23)) / drifts * wide, half = tall * (0.06 + chance(seed, i, 24) * 0.07);
		double high = half * (0.35 + chance(seed, i, 25) * 0.3);
		for (int dx = whole(middle - half); dx <= middle + half; dx++) {
			int foot = boulder_foot(&r, dx), rise = whole(high * most(1 - square((dx - middle) / half), 0));
			if (!is_ground(l, x + dx, y - foot + 2)) continue;
			/* Down past its shade, so the sand runs on into the rest of the bank. */
			for (int up = foot - whole(rise * 1.6); up <= foot + rise; up++)
				dab(b, x + dx, y - up, PAINT_GROUND, chance(seed + 26, (x + dx) >> 1, up) < 0.12 ? 2 : up == foot + rise ? 4 : 3);
		}
	}
	for (int i = 0; i < whole(wide / (tall * 0.085)); i++) {
		int dx = whole(from + chance(seed, i, 21) * wide), row = y - boulder_foot(&r, dx) + 2;
		if (chance(seed, i, 20) >= 0.62 || !is_ground(l, x + dx, row)) continue;
		double size = tall * (0.06 + chance(seed, i, 22) * 0.1);
		paint_tuft(b, x + dx, row, size, seed + (uint32_t)i, 5 + whole(size * 0.35), 0);
	}
}

/* A broad back that goes under the water at both ends. */
int bank_top(const Land *l, const Bank *bank, int x) {
	double bay = ((wave_of(bank->seed + 1, x / (l->unit * 0.13)) - 0.5) * 0.24 +
		(wave_of(bank->seed + 2, x / (l->unit * 0.045)) - 0.5) * 0.09) * bank->ruggedness;
	return whole(bank->y + (l->rows - bank->y) * clamp(pow(fabs((x - bank->x) / bank->half), 1.9) + bay, -0.12, 1.05));
}

int *by_row(Arena *arena, const int *rows, int count) {
	int low = 0, high = 0;
	for (int i = 0; i < count; i++) low = i ? smaller(low, rows[i]) : rows[i], high = i ? bigger(high, rows[i]) : rows[i];
	int *starts = arena_alloc(arena, (size_t)(high - low + 2) * sizeof *starts), *order = arena_alloc(arena, (size_t)(count + 1) * sizeof *order);
	for (int i = 0; i < count; i++) starts[rows[i] - low + 1]++;
	for (int i = 0; i < high - low; i++) starts[i + 1] += starts[i];
	for (int i = 0; i < count; i++) order[starts[rows[i] - low]++] = i;
	return order;
}

/* Sand and gravel in the light, with stones and tufts of grass on it. */
void paint_bank(const Brush *b, const Bank *bank, int light, bool is_stony) {
	const Land *l = b->pen.l;
	uint32_t seed = bank->seed;
	double unit = l->unit, growth = l->growth;
	int from = bigger(floored(bank->x - bank->half * 1.1), 0), to = smaller(raised(bank->x + bank->half * 1.1), l->columns);
	int wet = bigger(whole(unit * 0.012), 1);
	Bumps lies = {.seed = seed + 3}, before = {.seed = seed + 3}, grains = {.seed = seed + 4}, grasses = {.seed = seed + 8};
	for (int px = from; px < to; px++) {
		int top = bank_top(l, bank, px);
		for (int y = bigger(top, 0); y < l->rows; y++) {
			double u = px / unit, v = y / unit, large = bumps_at(&lies, u * 9, v * 20);
			double lie = large * 0.65 + bumps_at(&grains, u * 30, v * 60) * 0.35;
			double tone = 3 + (lie - 0.5) * 2 + (large - bumps_at(&before, (u - 0.012) * 9, (v - 0.008) * 20)) * -light * 5;
			if (y < top + wet) tone = 1;
			else if (y < top + wet * 2) tone = 2;
			else {
				/* Gravel, a pixel or two at a time. */
				double grit = chance(seed + 5, px >> 1, y);
				tone += grit < 0.07 ? -1 : grit > 0.95 ? 1 : 0;
			}
			if (is_stony && y >= top + wet) {
				/* Shingle: pale stones side by side, a dark chink between some. */
				double stone = chance(seed + 6, (px + y % 2) >> 1, y);
				tone = y < top + wet * 2 || stone < 0.13 ? 2 : stone < 0.5 + (lie - 0.5) * 1.2 ? 4 : 5;
			}
			dab(b, px, y, PAINT_GROUND, clamp(tone, 0, 5));
		}
	}
	int pieces = bigger(whole((to - from) / unit * 60), 0);
	int *columns = arena_alloc(l->arena, (size_t)(2 * pieces + 1) * sizeof *columns), *rows = columns + pieces;
	for (int i = 0; i < pieces; i++) {
		columns[i] = whole(lerp(from, to, chance(seed, i, 50)));
		rows[i] = whole(lerp(bank_top(l, bank, columns[i]) + wet, l->rows + unit * 0.02, pow(chance(seed, i, 51), 1.3)));
	}
	const int *order = by_row(l->arena, rows, pieces);
	for (int k = 0; k < pieces; k++) {
		int i = order[k], px = columns[i], y = rows[i];
		/* Grass keeps together, in the hollows. */
		bool is_grass = !is_stony && bumps_at(&grasses, px / unit * 6, y / unit * 9) < 0.28 + growth * 0.4;
		if (is_grass && chance(seed, i, 52) < 0.35 + growth * 0.5) {
			double tall = unit * (0.018 + chance(seed, i, 53) * 0.032);
			paint_tuft(b, px, y, tall, seed + (uint32_t)i * 7, 4 + floored(tall * 0.8), 0);
		} else if (chance(seed, i, 54) < 0.45) {
			paint_pebble(b, px, y, unit * (0.006 + square(chance(seed, i, 55)) * 0.026), seed + (uint32_t)i, light);
		}
	}
}

/* --- Trees near by --- */

/* How long a bough is at a share of the way from the lowest to the top. */
static double form_of(enum Conifer which, double t) {
	if (which == FIR) return pow(1 - t, 0.7) * (0.72 + 0.28 * least(t * 6, 1));
	if (which == WOOD_PINE) return pow(most(1 - t, 0), 0.6) * (0.55 + 0.45 * least(t * 3, 1)) + 0.05;
	return pow(most(1 - t, 0), 0.62) * (0.45 + 0.55 * least(t * 4, 1)) + 0.03;
}

void paint_conifer(const Brush *b, const Plant *tree, enum Conifer which) {
	/* How far up its boughs begin and how far the longest reach, how far apart they are, how much they hang, and how thick each is
	 * with needles. A wood's pine grew among others: bare for half its height, with its crown up in the light. */
	static const struct {
		double bare, reach, apart, droop, thick;
	} habits[] = {{0.1, 0.18, 0.034, 0.4, 0.3}, {0.42, 0.17, 0.042, 0.1, 0.34}, {0.19, 0.33, 0.044, -0.05, 0.17}};
	uint32_t seed = tree->seed;
	int x = tree->x, y = tree->y, h = bigger(whole(tree->tall), 4);
	double bend = (chance(seed, 1, 0) - 0.5) * h * 0.05;
#define TRUNK_AT(up) whole(x + bend * sin((up) / h * 2.6))
	for (int up = 0; up < h * 0.95; up++) {
		double half = most(h * 0.026 * pow(1 - (double)up / h, 0.8), 0.5);
		for (int dx = -floored(half); dx <= floored(half + 0.4); dx++)
			dab(b, TRUNK_AT((double)up) + dx, y - up, PAINT_GROUND, dx * tree->light > 0 || half < 1 ? 2 : 1);
	}
	double apart = most(h * habits[which].apart, 1.5), from = h * habits[which].bare;
	int count = floored((h * 0.985 - from) / apart);
	for (int n = 0; n < count; n++) {
		double t = (double)n / bigger(count - 1, 1);
		int first = chance(seed, n, 2) < 0.5 ? -1 : 1;
		for (int side = first, turn = 0; turn < 2; turn++, side = -side) {
			double length = h * habits[which].reach * form_of(which, t) * (0.38 + chance(seed, n, side + 5) * 0.84);
			double up = from + n * apart + (chance(seed, n, side + 9) - 0.5) * apart;
			int start = TRUNK_AT(up), reach = bigger(whole(length), t > 0.9 ? 0 : 1);
			bool is_sunny = side * tree->light > 0;
			for (int i = 0; i <= reach; i++) {
				double s = (double)i / bigger(reach, 1), cy = y - up + habits[which].droop * reach * pow(s, 1.5);
				/* A pad of needles, thickest a little out from the trunk and ragged along its edge. */
				double pad = most(reach * habits[which].thick, 0.8) * pow(sin(TAU / 2 * (0.16 + s * 0.78)), 0.7);
				double rag = chance(seed, n * 7 + side, i + 30), over = pad * (0.45 + rag * 0.6), under = pad * (0.35 + (1 - rag) * 0.75);
				for (int dy = -whole(over); dy <= whole(under); dy++) {
					double v = (dy + over) / most(over + under, 1);
					double lit = (is_sunny ? 1 : 0.35) * (0.45 + s * 0.6) * (1 - v) * (0.55 + tree->sun * 0.75);
					double own = lit + wave_of(seed + (uint32_t)n, i * 0.9 + dy) * 0.32;
					dab(b, start + side * i, whole(cy + dy), PAINT_TREE, v > 0.82 ? 0 : own > 0.78 ? 4 : own > 0.52 ? 3 : own > 0.28 ? 2 : 1);
				}
			}
		}
	}
	dab(b, TRUNK_AT(h - 1.0), y - h + 1, PAINT_TREE, 3);
	dab(b, TRUNK_AT((double)h), y - h, PAINT_TREE, 3);
}

typedef struct {
	double x, y, r;
	int i;
} Heap;

static void add_heap(Heap *heaps, int count, Heap one) {
	for (; count > 0 && heaps[count - 1].y > one.y; count--) heaps[count] = heaps[count - 1];
	heaps[count] = one;
}

/* Small heaps of leaves, lit from above on one side. */
void paint_bush(const Brush *b, const Plant *at) {
	enum { HEAPS = 6 };
	uint32_t seed = at->seed;
	double r = most(at->tall / 2, 1.2);
	Heap heaps[HEAPS];
	for (int i = 0; i < HEAPS; i++)
		add_heap(heaps, i, (Heap){at->x + (chance(seed, i, 1) - 0.5) * r * 1.9, at->y - r * (0.35 + chance(seed, i, 2) * 1.1),
			r * (0.42 + chance(seed, i, 3) * 0.34), i});
	for (int i = 0; i < HEAPS; i++) {
		const Heap *heap = &heaps[i];
		for (int py = floored(heap->y - heap->r); py <= least(heap->y + heap->r, at->y); py++)
			for (int px = floored(heap->x - heap->r); px <= heap->x + heap->r; px++) {
				double u = (px - heap->x) / heap->r, v = (py - heap->y) / heap->r;
				if (u * u + v * v > 1.05 - chance(seed, px, py) * 0.3) continue;
				double lit = -v * 0.7 + u * at->light * 0.5 + (at->sun - 0.5) * 0.7;
				dab(b, px, py, PAINT_TREE, clamp(js_round(2.3 + lit * 2.1), 0, 4));
			}
	}
}

/* Leaves by how large they are: a speck, a small one, one with lobes, and one close by. `o` is a leaf's light half and `x` its
 * dark one, and between two rows there's a stroke. */
static const char *const LEAVES[4][4] = {{"o", "ox", "o/x"}, {".o./oox/.x.", "oo/xx", "o.o/xox", "oo./.ox"},
	{".o.o./ooooo/.xox./x.x.x", "o..o./ooox./.ooxx/..x..", ".oo../oooox/.oxx./..x.x", "..o../ooxoo/.xxx./..x.."},
	{"..o.o../.ooooo./ooooxxx/.ooxxx./o.oxx.x/...x...", ".o..o../oooooo./.oooxxx/ooxxxx./..xxx.x/..x....",
		"...o.../o.ooo.o/oooxxxx/.ooxxx./o..x..x"}};
static const uint8_t LEAF_COUNTS[4] = {3, 4, 4, 3};

static void paint_leaf(const Brush *b, int x, int y, int size, double luck, int tone) {
	size = within(size, 0, 3);
	const char *leaf = LEAVES[size][floored(luck * LEAF_COUNTS[size] * 0.999)];
	int wide = 0, high = 1;
	for (const char *at = leaf; *at; at++) high += *at == '/', wide += high == 1;
	int turn = floored(luck * 97) % 2 == 1 ? -1 : 1, dx = -(wide >> 1), dy = -(high >> 1);
	for (; *leaf; leaf++, dx++) {
		if (*leaf == '/') dx = -(wide >> 1) - 1, dy++;
		else if (*leaf != '.') dab(b, x + turn * dx, y + dy, PAINT_TREE, bigger(tone - (*leaf == 'x'), 0));
	}
}

/* A pixel of bark, in tones from 0 in a crack to 4 in the light. */
static void bark(const Brush *b, int x, int y, int tone) {
	pen_at(&b->pen, x, y, tone_of(b->soil, PAINT_GROUND, smaller(tone, b->lightest)));
}

/* A limb from one place to another, thinner towards its end and lit along the one side. */
static void paint_limb(const Brush *b, Vec from, Vec to, double thick, double thin, int light) {
	int steps = bigger(raised(hypot(to.x - from.x, to.y - from.y)), 1);
	for (int i = 0; i <= steps; i++) {
		double t = (double)i / steps, half = most(lerp(thick, thin, t) / 2, 0.5);
		int cx = whole(lerp(from.x, to.x, t)), cy = whole(lerp(from.y, to.y, t));
		for (int d = -floored(half); d <= floored(half - 0.01); d++) {
			bark(b, cx + d, cy, half > 1 && d * light >= half - 1.2 ? 2 : d * light > 0 ? 1 : 0);
			if (fabs(to.y - from.y) < fabs(to.x - from.x)) bark(b, cx, cy + d, d < 0 ? 1 : 0);
		}
	}
}

typedef struct {
	const Plant *at;
	double high, thick, lean; /* in pixels to one up */
	double moss, taper;       /* how thin it is at its upper end, of what it is at its foot */
} Stem;

/* The middle of a stem at a height, which wanders a little on the way up. */
static double stem_at(const Stem *s, double up) {
	uint32_t seed = s->at->seed + 1;
	return s->at->x + s->lean * up +
		(wave_of(seed, up / (s->thick * 3.4)) - wave_of(seed, 0)) * s->thick * 0.4 * least(up / s->high * 6, 1);
}

/* Bark in long plates with dark cracks between, round and lit on one side, with moss over it. */
static void paint_stem(const Brush *b, const Stem *stem) {
	uint32_t seed = stem->at->seed;
	double thick = stem->thick;
	int light = stem->at->light, y = stem->at->y;
	Bumps plates = {.seed = seed + 2}, chips = {.seed = seed + 3}, mosses = {.seed = seed + 4}, tufts = {.seed = seed + 5};
	bool is_fine = thick >= 9;
	for (int up = -whole(thick * 0.12); up <= stem->high; up++) {
		double flare = exp(-most(up, 0) / (thick * 0.55)) * 0.55, knots = (wave_of(seed + 6, up / (thick * 0.8)) - 0.5) * 0.16;
		double half = most(thick / 2 * (lerp(1, stem->taper, pow(clamp(up / stem->high, 0, 1), 0.8)) + flare + knots), 0.7);
		double middle = stem_at(stem, bigger(up, 0));
		int from = whole(middle - half), to = whole(middle + half);
		for (int px = from - 2; px <= to + 2; px++) {
			double s = (px - middle) / half, round = s * light;
			/* Its roots go into the ground at different depths, not along a line. */
			if (up < (wave_of(seed + 7, px / (thick * 0.22)) - 0.3) * thick * 0.7) continue;
			/* Moss keeps to the foot and to one side, and stands out over the edge a little. */
			double grows = bumps_at(&mosses, px / (thick * 0.42), up / (thick * 0.75)) * 0.75 + bumps_of(seed + 5, px / 2.6, up / 2.2) * 0.25 +
				most(1 - fabs(up / (thick * 3.2) - 1), 0) * 0.22 - most(1 - up / (thick * 1.1), 0) * 0.3 - s * light * 0.1;
			bool is_mossy = stem->moss > 0 && grows > 1.02 - stem->moss * 0.62;
			int over = is_mossy ? whole(bumps_of(seed + 5, px / 1.7 + 40, up / 1.9) * 2 - 0.4) : 0;
			if (px < from - over || px > to + over) continue;
			if (is_mossy) {
				dab(b, px, y - up, PAINT_TREE, clamp(1.2 + round * 1.2 + (bumps_at(&tufts, px / 1.6, up / 1.5) - 0.5) * 2.4, 0, 4));
				continue;
			}
			double crack = bumps_at(&plates, s * (is_fine ? 2.6 : 1.4) + 9, up / (thick * 0.62) + s * 0.4);
			double chip = bumps_at(&chips, px / 1.9, up / 3.1);
			double tone = fabs(crack - 0.5) < (is_fine ? 0.07 : 0.05) ? 0 : 1.1 + round * 1.1 + (chip - 0.5) * 1.7 + (crack > 0.62 ? 0.5 : 0);
			bark(b, px, y - up, within(whole(tone), 0, 4));
		}
	}
}

/* Grass and leaves before the foot of what stands in them. */
static void paint_footing(const Brush *b, const Plant *at, double wide, double tall) {
	int many = bigger(whole(wide / 2.5), 3);
	for (int i = 0; i < many; i++)
		paint_tuft(b, whole(at->x + ((i + 0.5) / many - 0.5) * wide * 1.5), at->y + 1 + i % 2, tall * (0.6 + chance(at->seed, i, 61) * 0.8),
			at->seed + (uint32_t)i * 3, 5, 0);
}

/* A leafy stalk: leaves to either side by turns, smaller towards its top. */
static void paint_herb(const Brush *b, int x, int y, double tall, uint32_t seed, int sun) {
	int high = bigger(whole(tall * (0.7 + chance(seed, 1, 0) * 0.6)), 3), apart = bigger(whole(tall * 0.13), 2);
	int size = tall < 9 ? 0 : tall < 40 ? 1 : 2;
	double lean = (chance(seed, 2, 0) - 0.5) * 0.6;
	for (int up = 0; up <= high; up++) {
		int cx = whole(x + lean * up * up / high), n = up / apart;
		dab(b, cx, y - up, PAINT_TREE, 1);
		if (up % apart || up < apart) continue;
		double reach = (1 - (double)up / high) * tall * 0.2 + 1.5;
		for (int side = -1; side <= 1; side += 2) {
			int tone = within(1 + sun + floored(chance(seed, n, side + 4) * 2.4), 0, 4);
			paint_leaf(b, whole(cx + side * reach), y - up, size, chance(seed, n, side + 8), tone);
			if (reach > 4) paint_leaf(b, whole(cx + side * reach * 0.45), y - up + 1, size, 0.3, bigger(tone - 1, 0));
		}
	}
}

/* A trunk so close that it goes up out of the picture: `tall` is how wide it is. */
void paint_trunk(const Brush *b, const Plant *at, double moss, int side, bool is_rooted) {
	double thick = most(at->tall, 2);
	paint_stem(b, &(Stem){at, at->y + 2, thick, side * -0.1, moss, 0.78});
	if (!is_rooted) return;
	/* What grows round it hides where it goes into the ground. */
	for (int i = 0; i < 7; i++)
		paint_herb(b, whole(at->x + ((i + 0.5) / 7 - 0.5) * thick * 2.4), at->y + 2, thick * (0.45 + chance(at->seed, i, 62) * 0.5),
			at->seed + (uint32_t)i, i % 3 == 0);
	paint_footing(b, at, thick * 1.7, thick * 0.4);
}

/* Leaves on a twig's end, `wide` to either side: the dark ones behind first, and light ones over them. */
static void paint_spray(const Brush *b, Vec at, double wide, double high, uint32_t seed, double sun, int leaf) {
	int many = bigger(whole(wide * high * 3 / (const double[]){1.2, 3.4, 8.5, 16}[leaf]), 2);
	for (int i = 0; i < many; i++) {
		double turn = chance(seed, i, 1) * TAU, out = sqrt(chance(seed, i, 2)), u = cos(turn) * out, v = sin(turn) * out;
		double share = (double)i / many, tone = (share < 0.4 ? 0 : share < 0.8 ? 0.8 : 1.7) + sun * 1.6 - v * 0.5;
		paint_leaf(b, whole(at.x + u * wide), whole(at.y + v * high), leaf, chance(seed, i, 3), within(whole(tone), 0, 4));
	}
}

/* A broad tree among others and farther off: a round crown in heaps, over a dark foot. */
void paint_crown(const Brush *b, const Plant *at) {
	enum { HEAPS = 9 };
	uint32_t seed = at->seed;
	double tall = at->tall;
	Heap heaps[HEAPS];
	for (int i = 0; i < HEAPS; i++)
		add_heap(heaps, i, (Heap){(chance(seed, i, 1) - 0.5) * (i < 3 ? 0.8 : 1), 0.2 + i / 9.0 * 0.62 + (chance(seed, i, 2) - 0.5) * 0.14, 0, i});
	for (int i = 0; i < HEAPS; i++) {
		double u = heaps[i].x, v = heaps[i].y, reach = sin(TAU / 2 * clamp(v + 0.12, 0, 1)) * 0.5;
		paint_spray(b, (Vec){at->x + u * reach * tall * 1.5, at->y - v * tall}, tall * 0.24, tall * 0.17, seed * 7 + (uint32_t)heaps[i].i,
			clamp(at->sun + u * at->light * 0.5 + (v - 0.5) * 0.5, 0, 1), tall >= 13);
	}
}

typedef struct {
	Vec at;
	bool is_front;
} Spray;

/* A broadleaf tree: a stem that parts into limbs, and sprays of leaves with sky between them. */
void paint_broadleaf(const Brush *b, const Plant *at, double moss, int side, bool is_rooted) {
	enum { SPRAYS = 46, LIMBS = 7, JOINTS = LIMBS * 4 + 4 };
	uint32_t seed = at->seed;
	int x = at->x, y = at->y, light = at->light;
	(void)x;
	double tall = at->tall, thick = most(tall * 0.05, 1.4);
	Stem stem = {at, tall * 0.9, thick, side * 0.035, moss, 0.3};
	double crown = stem_at(&stem, tall * 0.68);
	Spray sprays[SPRAYS];
	for (int i = 0; i < SPRAYS; i++) {
		/* Rings of them, the outer ones more, so the crown's edge is full and its inside airy. */
		double turn = fmod(i * 2.399963 + chance(seed, i, 11) * 0.7, TAU), out = sqrt((i + 0.6) / SPRAYS) * (0.86 + chance(seed, i, 12) * 0.24);
		sprays[i] = (Spray){{crown + cos(turn) * out * tall * 0.36, y - tall * 0.7 + sin(turn) * out * tall * (sin(turn) > 0 ? 0.27 : 0.33)},
			chance(seed, i, 13) < 0.55};
	}
	/* A few great limbs, and a branch from the nearest of them to every spray. */
	Vec joints[JOINTS];
	for (int i = 0; i < LIMBS; i++) {
		double turn = TAU / 2 * (1.02 + i / 6.0 * 0.96) + (chance(seed, i, 21) - 0.5) * 0.3, up = tall * 0.44 * (1 + i % 3 * 0.2);
		double reach = tall * (0.24 + chance(seed, i, 22) * 0.08);
		Vec from = {stem_at(&stem, up), y - up}, end = {from.x + cos(turn) * reach, from.y + sin(turn) * reach * 1.15 - tall * 0.03};
		/* It ends among leaves, never bare in the sky. */
		Vec to = sprays[0].at;
		for (int k = 1; k < SPRAYS; k++)
			if (hypot(sprays[k].at.x - end.x, sprays[k].at.y - end.y) < hypot(to.x - end.x, to.y - end.y)) to = sprays[k].at;
		paint_limb(b, from, to, most(thick * 0.42, 1), 1, light);
		for (int k = 0; k < 4; k++) {
			double t = (const double[]){0.35, 0.6, 0.85, 1}[k];
			joints[i * 4 + k] = (Vec){lerp(from.x, to.x, t), lerp(from.y, to.y, t)};
		}
	}
	for (int k = 0; k < 4; k++) {
		double t = (const double[]){0.55, 0.65, 0.75, 0.88}[k];
		joints[LIMBS * 4 + k] = (Vec){stem_at(&stem, tall * t), y - tall * t};
	}
	int leaf = tall < 34 ? 0 : tall < 110 ? 1 : 2;
	for (int front = 0; front < 2; front++) {
		if (front) paint_stem(b, &stem);
		for (int i = 0; i < SPRAYS; i++) {
			if (sprays[i].is_front != front) continue;
			Vec to = sprays[i].at, joint = joints[0];
#define AWAY(one) (hypot((one).x - to.x, (one).y - to.y) + most(to.y - (one).y, 0) * 0.7)
			for (int k = 1; k < JOINTS; k++)
				if (AWAY(joints[k]) < AWAY(joint)) joint = joints[k];
			paint_limb(b, joint, to, most(thick * 0.13, 1), 1, light);
		}
		for (int i = 0; i < SPRAYS; i++) {
			if (sprays[i].is_front != front) continue;
			double lit = (sprays[i].at.x - crown) * light / (tall * 0.36), wide = tall * (0.052 + chance(seed, i, 14) * 0.03);
			paint_spray(b, sprays[i].at, wide, wide * 0.62, seed * 31 + (uint32_t)i,
				clamp((front ? 0.35 : 0) + lit * 0.4 + chance(seed, i, 15) * 0.4, 0, 1), leaf);
		}
	}
	if (is_rooted) paint_footing(b, at, thick * 2.4, most(thick * 0.8, 2));
}

/* Leaves that hang in from over the picture on a branch: `tall` is how far they reach across. */
void paint_branch(const Brush *b, const Plant *at, int side) {
	enum { TWIGS = 13 };
	uint32_t seed = at->seed;
	double tall = at->tall;
	Vec from = {at->x + side * tall * 0.75, least(-2, at->y - tall * 0.3)}, roots[TWIGS], ends[TWIGS];
	for (int i = 0; i < TWIGS; i++) {
		double t = 0.25 + i / 12.0 * 0.75;
		roots[i] = (Vec){lerp(from.x, at->x - side * tall * 0.3, t), lerp(from.y, at->y - tall * 0.2, pow(t, 1.4))};
		ends[i] = (Vec){roots[i].x - side * tall * 0.08 * chance(seed, i, 2), roots[i].y + (chance(seed, i, 1) - 0.35) * tall * 0.36};
	}
	paint_limb(b, from, roots[6], most(tall * 0.03, 1), 1, at->light);
	paint_limb(b, roots[6], roots[12], 1, 1, at->light);
	for (int i = 0; i < TWIGS; i++) {
		paint_limb(b, roots[i], ends[i], 1, 1, at->light);
		double wide = tall * (0.1 + chance(seed, i, 3) * 0.06);
		paint_spray(b, ends[i], wide, wide * 0.6, seed * 17 + (uint32_t)i, 0.45 + chance(seed, i, 4) * 0.55, tall < 26 ? 1 : tall < 62 ? 2 : 3);
	}
}

/* An old spruce: boughs that hang, each with a curtain of twigs along it, down over the next. */
void paint_spruce(const Brush *b, const Plant *at, bool is_rooted) {
	uint32_t seed = at->seed;
	int x = at->x, y = at->y, h = bigger(whole(at->tall), 6);
	double trunk = most(h * 0.024, 1);
	for (int up = 0; up < h * 0.97; up++) {
		int half = whole(trunk / 2 * pow(1 - (double)up / h, 0.7));
		for (int dx = -half; dx <= half; dx++)
			dab(b, x + dx, y - up, PAINT_GROUND, dx * at->light > 0 && chance(seed, dx, up >> 1) < 0.7 ? 2 : 1);
	}
	double apart = most(h * 0.027, 1.6), from = h * 0.13;
	int count = floored((h * 0.975 - from) / apart);
	for (int n = 0; n < count; n++) {
		double t = (double)n / bigger(count - 1, 1);
		double reach = h * 0.215 * pow(1 - t, 0.8) * (0.7 + 0.3 * least(t * 7, 1)) + 1;
		/* One to each side, and now and then a short one straight at whoever looks. */
		for (int turn = 0, way = n % 2 ? 1 : -1; turn < 3; turn++) {
			int side = (turn - 1) * way;
			double luck = chance(seed, n, side + 5), start = y - from - n * apart - (chance(seed, n, side + 9) - 0.5) * apart * 1.4;
			int length = bigger(whole(reach * (side == 0 ? 0.42 : 0.56 + luck * 0.58)), 1);
			double droop = lerp(0.62, -0.25, pow(t, 1.6)) + (luck - 0.5) * 0.16;
			for (int i = side ? 0 : -length; i <= length; i++) {
				double s = (double)(i < 0 ? -i : i) / length;
				/* Out and down, and up again at its tip. */
				double bend = length * (droop * pow(s, 1.35) - most(s - 0.72, 0) * 0.55);
				double cy = start + bend / (side ? 1 : 2), strand = chance(seed + (uint32_t)n, i >> 1, side + 20);
				double hang = most(length * 0.3, 1.6) * pow(sin(TAU / 2 * clamp(0.16 + s * 0.8, 0, 1)), 0.6) * (0.35 + strand * 0.95);
				for (int dy = strand < 0.55 ? 0 : -1; dy <= hang; dy++) {
					double v = (dy + 1) / (hang + 1), out = (side * at->light > 0 ? 0.95 : 0.35) * (0.3 + s * 0.8);
					double own = out * (1 - v * 0.9) + (strand - 0.5) * 0.45 + (side ? 0 : -0.1);
					int tone = v > 0.8 ? 0 : own > 0.78 ? 3 : own > 0.42 ? 2 : own > 0.08 ? 1 : 0;
					/* Between two twigs it's dark. */
					if (v > 0.15 && chance(seed + (uint32_t)n, i, side + 40) < 0.34) tone = bigger(tone - 1, 0);
					dab(b, x + (side ? side * i : i), whole(cy + dy), PAINT_TREE, tone);
				}
			}
		}
	}
	for (int up = 0; up < h * 0.03; up++) dab(b, x, y - whole(h * 0.985) + up, PAINT_TREE, 2);
	if (is_rooted) paint_footing(b, at, trunk * 3, most(h * 0.02, 2));
}

/* A young spruce: a thin leader, and a whorl of light boughs for each year it has grown. No two are alike: one is slim and one
 * full, one leans, one has lost its lower boughs, and one its top. */
void paint_young_spruce(const Brush *b, const Plant *at, bool is_rooted) {
	uint32_t seed = at->seed;
	int x = at->x, y = at->y, h = bigger(whole(at->tall), 5);
#define LUCK(n) chance(seed, n, 71)
	double age = LUCK(1), full = 0.72 + LUCK(2) * 0.5, lean = (LUCK(3) - 0.5) * 0.13;
	bool is_broken = LUCK(4) < 0.12 && h > 24;
	double bare_to = LUCK(5) < 0.3 ? 0.14 + LUCK(6) * 0.22 : 0; /* how far up its lower boughs are bare */
#define MIDDLE_AT(up) whole(x + lean * (up) + (wave_of(seed + 72, (up) / (h * 0.4)) - 0.5) * h * 0.03)
	double apart = most(h * lerp(0.082, 0.056, age), 2.2), from = h * 0.05, lead = h * 0.975, top = is_broken ? h * 0.74 : h;
	int count = bigger(whole((lead - from) / apart), 1) + 1;
	double step = (lead - 1.5 - from) / (count - 1);
	/* What's behind, dark: it's thicker low down. */
	for (int up = whole(h * bare_to); up < h * 0.66; up++) {
		double half = h * 0.11 * full * (1 - up / (h * 0.7)) * (0.6 + chance(seed, up, 31) * 0.7);
		for (int dx = -whole(half); dx <= half; dx++)
			if (chance(seed, dx + 50, up) < 0.86)
				dab(b, MIDDLE_AT(up) + dx, y - up, PAINT_TREE, chance(seed, dx + 90, up >> 1) < 0.3 ? 1 : 0);
	}
	for (int up = 0; up < top; up++) {
		bool is_leader = up > h * 0.86;
		dab(b, MIDDLE_AT(up), y - up, is_leader ? PAINT_TREE : PAINT_GROUND, is_leader ? 2 : 1);
	}
	for (int n = 0; n < count; n++) {
		double up = from + n * step, t = (double)n / bigger(count - 1, 1);
		if (up > top) break;
		bool is_bare = t < bare_to;
		for (int turn = 0, order = n % 2 ? 1 : -1; turn < 3; turn++) {
			int side = (turn - 1) * order, lit = side * at->light > 0;
			double luck = chance(seed, n, side + 5);
			/* Now and then one is missing. */
			if ((is_bare && luck < 0.45) || luck > 0.95) continue;
			double spread = h * 0.25 * full * pow(1 - t, lerp(0.75, 1, age)) * (0.62 + luck * 0.6) + 2.4;
			int length = bigger(whole(side == 0 ? spread * 0.4 : spread * (is_bare ? 0.6 : 1)), 1);
			double start = y - up - (luck - 0.5) * apart * 0.5, rise = side == 0 ? -0.35 : lerp(lerp(0.2, -0.08, age), 0.62, t);
			double way = side == 0 ? (luck < 0.5 ? -0.5 : 0.5) : side;
			for (int i = 0; i <= length; i++) {
				double s = (double)i / length;
				int cx = whole(MIDDLE_AT(up) + way * i), cy = whole(start - length * (rise * s - 0.16 * sin(TAU / 2 * s)));
				if (is_bare) {
					dab(b, cx, cy, PAINT_GROUND, 1);
					continue;
				}
				dab(b, cx, cy, PAINT_TREE, s > 0.72 ? 2 + lit : 1 + (lit && s > 0.35));
				/* Twigs stand off it like the teeth of a comb, longest near the stem. */
				for (int k = 1, tooth = i % 2 == 0 ? 1 + whole((1 - s) * length * 0.16 * full) : 1; k <= tooth; k++)
					dab(b, cx, cy + k, PAINT_TREE, k == 1 && s > 0.3 ? 1 : 0);
				if (i % 3 == 1 && s < 0.9) dab(b, cx, cy - 1, PAINT_TREE, 2 + lit);
			}
		}
	}
	if (is_rooted) paint_footing(b, at, h * 0.16, most(h * 0.09, 2));
}

/* --- Undergrowth --- */

/* Highest where it's put, and uneven all along. */
static int growth_top(const Land *l, const Plant *at, int px) {
	double tall = at->tall, away = fabs((double)px - at->x) / l->columns;
	double bump = (wave_of(at->seed + 1, px / (tall * 2.6)) - 0.5) * tall * 0.7 + (wave_of(at->seed + 2, px / (tall * 0.7)) - 0.5) * tall * 0.36;
	return whole(at->y + pow(away, 1.4) * (tall * 0.9) * 2 + bump);
}

/* A plant with broad round leaves on stalks, each light on top with a dark edge under it. */
static void paint_butterbur(const Brush *b, int x, int y, double tall, uint32_t seed) {
	int many = 3 + floored(chance(seed, 1, 0) * 3);
	for (int i = 0; i < many; i++) {
		int cx = whole(x + (chance(seed, i, 2) - 0.5) * tall * 1.8), cy = whole(y - tall * (0.35 + chance(seed, i, 3) * 0.6));
		double half = most(tall * (0.2 + chance(seed, i, 4) * 0.16), 1.6), high = most(half * 0.5, 1);
		for (int dy = -whole(high); dy <= whole(high) + 1; dy++) {
			double reach = half * sqrt(most(1 - square(dy / (high + 0.5)), 0));
			for (int dx = -whole(reach); dx <= whole(reach); dx++) {
				/* Its edge turns down, dark, and its ribs run out from where the stalk is. */
				bool is_rib = dy <= 0 ? dx == 0 : fabs(fabs((double)dx) - dy * 2) < 1;
				bool is_edge = dy > high || (dy > 0 && fabs((double)dx) >= reach - 1);
				dab(b, cx + dx, cy + dy, PAINT_TREE, is_edge ? 1 : is_rib ? 2 : dy < 0 ? 4 : 3);
			}
		}
	}
}

/* A flat head of small flowers on a stalk over the rest. */
static void paint_flower(const Brush *b, int x, int y, int high, double size, Rgba color) {
	static const int8_t bloom[][3] = {{-2, 0, 3}, {-1, -1, 5}, {0, 0, 4}, {0, -1, 4}, {1, -1, 5}, {2, 0, 4}};
	for (int up = 0; up < high; up++) dab(b, x, y - up, PAINT_TREE, 2);
	for (int i = 0; i < 6; i++)
		if (size > 12 || (bloom[i][0] > -2 && bloom[i][0] < 2))
			set_pixel(b->pen.l, x + bloom[i][0], y - high + bloom[i][1],
				color.a ? (Tone){ramp_of_color(b->pen.l, color, 0), bloom[i][2]} : tone_of(b->soil, PAINT_GROUND, bloom[i][2]));
}

/* All that grows over the ground from a line on down to the picture's foot, row upon row. */
void paint_undergrowth(const Brush *b, const Plant *at, const PixelThing *thing) {
	const Land *l = b->pen.l;
	uint32_t seed = at->seed;
	double tall = at->tall;
	Bumps suns = {.seed = seed + 3}, kinds = {.seed = seed + 4}, dims = {.seed = seed + 5};
	int first = growth_top(l, at, 0);
	for (int px = 0; px < l->columns; px++) {
		int top = growth_top(l, at, px);
		first = smaller(first, top);
		for (int py = bigger(top, 0); py < l->rows; py++)
			dab(b, px, py, PAINT_TREE, bumps_at(&dims, px / (tall * 0.22), py / (tall * 0.16)) > 0.6 ? 1 : 0);
	}
	double step = most(tall * 0.22, 1.5), each = most(tall * 0.27, 1.8), line = first;
	for (int row = 0; line < l->rows + tall; row++, line += step) {
		/* What's nearer is larger. */
		double size = tall * lerp(0.62, 1.12, clamp((line - first) / bigger(l->rows - first, 1), 0, 1));
		for (int i = -1; i * each < l->columns + each; i++) {
			int id = row * 977 + i;
			int x = whole((i + (chance(seed, id, 1) - 0.5) * 1.2) * each), y = whole(line + (chance(seed, id, 2) - 0.5) * step);
			if (y < growth_top(l, at, within(x, 0, l->columns - 1)) + 1) continue;
			double sun = bumps_at(&suns, x / (l->unit * 0.2), y / (l->unit * 0.08));
			double kind = bumps_at(&kinds, x / (l->unit * 0.13), y / (l->unit * 0.07)) + (chance(seed, id, 3) - 0.5) * 0.3;
			uint32_t own = seed * 3 + (uint32_t)id;
			int lift = sun > 0.6 ? 1 : sun > 0.4 ? 0 : -1;
			if (kind > 0.74) {
				if (chance(seed, id, 5) < 0.3) paint_butterbur(b, x, y, size * 0.55, own);
			} else if (kind > 0.42) {
				paint_herb(b, x, y, size * 0.7, own, lift);
			} else if (chance(seed, id, 6) < 0.7) {
				Brush shaded = *b;
				shaded.shades = true;
				shaded.lift = lift;
				paint_tuft(&shaded, x, y, size * 0.8, own, 6, 0);
			} else {
				paint_spray(b, (Vec){x, y - size * 0.4}, size * 0.34, size * 0.26, own, 0.3 + sun * 0.7, size >= 12);
			}
			for (int n = 0; n < thing->flower_count; n++)
				if (chance(seed + (uint32_t)n * 31, id, 7) < thing->flowers[n].amount * 0.16 * (kind > 0.3 ? 1.4 : 0.5))
					paint_flower(b, x, y, whole(size * (0.75 + chance(seed, id, 8) * 0.35)), size, thing->flowers[n].color);
		}
	}
}
