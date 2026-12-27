#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "figures_parts.h"

/* The figures of Figures: each is one object with an outline of its own, drawn round the middle of its room in ink on one ground, and
 * says what it's made of, counted off the drawing. As Linjal's patternFigureShapes.ts has them. */

static double thrown(Figure *f) { return rng_next(&f->rng); }
static double angle_thrown(Figure *f) { return thrown(f) * TAU; }
static int way_thrown(Figure *f) { return thrown(f) < 0.5 ? -1 : 1; }
static double thrown_once(double seed) {
	Rng rng = rng_make(seed);
	return rng_next(&rng);
}
static int amount_of(double from, double to, double density) { return (int)js_round(from * pow(to / from, density)); }
static Vec on(Vec at, double angle, double far) { return (Vec){at.x + cos(angle) * far, at.y + sin(angle) * far}; }
/* How many waves, corners or lobes: as many as asked for, or from `least` on as thrown. */
static int lobes_of(Figure *f, int least, int more) { return f->own->lobe_count > 0 ? (int)f->own->lobe_count : least + (int)(thrown(f) * more); }

/* Which of a row of parts take the accent: as large a share, all in one run. */
static bool is_lit(const Figure *f, int i, int amount) { return f->own->accent_share > 0 && i < fmax(js_round(amount * f->own->accent_share), 1); }
static Rgba ink_of(const Figure *f, int i, int amount) { return is_lit(f, i, amount) ? f->inks.accent : f->inks.ink; }

static void line(const Figure *f, const Vec *spots, int count, Rgba color, double width, bool closed) {
	pen_line(f->pen, spots, count, color, width, 0, closed ? PEN_CLOSED : 0);
}
static void area(const Figure *f, const Vec *spots, int count, Rgba color) {
	pen_area(f->pen, color);
	pen_outline(f->pen, spots, count);
}
static Vec *room_for(const Figure *f, int count) { return arena_alloc(f->pen->m->arena, (size_t)count * sizeof(Vec)); }

/* Areas in a row, `each` places round, those in the accent apart. Neighbours go in shapes of their own, so that two that come to touch don't join. */
static void row_of_areas(const Figure *f, const Vec *spots, int each, const int *counts, int amount) {
	for (int k = 0; k < 4; k++) {
		pen_area(f->pen, k > 1 ? f->inks.accent : f->inks.ink);
		for (int i = k % 2; i < amount; i += 2)
			if (is_lit(f, i, amount) == (k > 1)) pen_outline(f->pen, &spots[i * each], counts ? counts[i] : each);
	}
}

/* How many places the parts of a round figure move on in a loop: enough to bring each onto another, or all the way round where some have
 * a colour of their own. */
static double steps_of(const Figure *f, int amount) { return f->own->accent_share > 0 ? amount : fmax(js_round(amount / 5.0), 1); }

/* A smooth sway of a circle, about -1 to 1, that comes back after a turn and after a loop. */
typedef struct {
	double from[3];
	int often[3], laps[3];
} Sway;
static Sway sway_make(Figure *f, int lobes) {
	Sway sway = {.often = {lobes, lobes + 1, lobes > 2 ? lobes - 1 : 1}};
	for (int i = 0; i < 3; i++) sway.from[i] = angle_thrown(f), sway.laps[i] = way_thrown(f);
	return sway;
}
static double sway_at(const Sway *sway, double angle, double phase, double time) {
	static const double SIZES[] = {1, 0.45, 0.35};
	double sum = 0;
	for (int i = 0; i < 3; i++) sum += SIZES[i] * sin(sway->often[i] * angle + sway->from[i] + phase * sway->often[i] * 0.5 + sway->laps[i] * time * TAU);
	return sum / 1.8;
}

static void draw_rosette(Figure *f, Fact *facts) {
	enum { PLACES = 96 };
	const Figures *own = f->own;
	const int leaves = amount_of(16, 130, f->density);
	const double inner = f->reach * own->hole, half = (f->reach - inner) / 2, middle = (f->reach + inner) / 2, full = part_way(0.35, 1.05, thrown(f));
	const int lobes = lobes_of(f, 2, 4);
	const double skew = (thrown(f) - 0.5) * 1.6, steps = steps_of(f, leaves);
	double ways[PLACES], fars[PLACES], nears[PLACES];
	for (int j = 0; j < PLACES; j++) {
		const double round = (double)j / PLACES * TAU, far = middle + cos(round) * half;
		const double aside = sin(round) * half * full + sin(round * 2) * half * 0.3 * skew;
		ways[j] = atan2(aside, far), fars[j] = hypot(aside, far);
		/* The hole takes the lobes' outline, and the rim stays round. */
		nears[j] = inner * own->bend * 0.55 * (0.5 - 0.5 * cos(round));
	}
	for (int i = leaves - 1; i >= 0; i--) {
		const double angle = (i + f->time * steps) / leaves * TAU;
		Vec spots[PLACES];
		for (int j = 0; j < PLACES; j++) spots[j] = on(f->at, angle + ways[j], fmin(fars[j] + nears[j] * sin(lobes * (angle + ways[j])), f->reach));
		line(f, spots, PLACES, ink_of(f, i, leaves), f->thin * own->weight, true);
	}
	say(&facts[0], "LEAVES", "%d", leaves);
	say(&facts[1], "LOBES", "%d", lobes);
}

static void draw_rings(Figure *f, Fact *facts) {
	enum { PLACES = 180 };
	const Figures *own = f->own;
	const int amount = amount_of(6, 44, f->density), lobes = lobes_of(f, 2, 3);
	const Sway sway = sway_make(f, lobes);
	const double heavy = angle_thrown(f), turn_each = part_way(-1.6, 1.6, thrown(f)), leans = angle_thrown(f), reach = f->reach;
	const double inner = reach * part_way(0.1, 1, own->hole), step = (reach - inner) / fmax(amount - 0.5, 1), room = 1 / (1 + own->bend * 0.32);
	for (int i = 0; i < amount; i++) {
		const double share = i / fmax(amount - 1, 1);
		const Vec middle = on(f->at, leans, (1 - share) * own->lean * reach * 0.3);
		Vec sides[2][PLACES];
		for (int j = 0; j < PLACES; j++) {
			const double angle = (double)j / PLACES * TAU, far = part_way(inner, reach, share) * room;
			const double pushed = far + reach * own->bend * 0.3 * share * sway_at(&sway, angle, share * turn_each, f->time);
			const double thick = step * between(0.5 * own->weight * (1 + own->swell * 0.95 * cos(angle - heavy - share * turn_each - f->time * TAU)), 0.03, 0.96);
			for (int side = 0; side < 2; side++) sides[side][j] = on(middle, angle, fmax(pushed + (side ? -1 : 1) * thick / 2, 0.01));
		}
		area(f, sides[0], PLACES, ink_of(f, i, amount));
		pen_hole(f->pen, sides[1], PLACES);
	}
	say(&facts[0], "RINGS", "%d", amount);
	say(&facts[1], "WAVES", "%d", lobes);
}

static void draw_nested(Figure *f, Fact *facts) {
	static const uint8_t SIDES[] = {3, 4, 5, 6, 6, 8};
	const Figures *own = f->own;
	const int amount = amount_of(5, 32, f->density), sides = own->lobe_count > 2 ? (int)own->lobe_count : SIDES[(int)(thrown(f) * 6)];
	thrown(f);
	const double off = angle_thrown(f) + f->time * TAU, turn_way = way_thrown(f), least = part_way(0.04, 0.9, own->hole);
	const double upright = sides % 2 ? -M_PI / 2 : M_PI / sides, thick = between(0.5 * own->weight, 0.04, 0.96);
	for (int i = 0; i < amount * 2; i++) {
		/* Bands thin out towards the inside, by as much as Swell says. */
		const double share = (i / 2 + (i % 2) * thick) / amount, far = part_way(1, least, pow(share, part_way(1, 0.55, own->swell)));
		const Vec middle = on(f->at, off, (1 - far) * own->lean * f->reach * cos(M_PI / sides) * 0.96);
		const double turn = upright + turn_way * share * own->bend * (TAU / sides) * 1.5;
		Vec spots[24];
		for (int k = 0; k < sides; k++) spots[k] = on(middle, turn + (double)k / sides * TAU, far * f->reach);
		area(f, spots, sides, i % 2 ? f->inks.ground : ink_of(f, i / 2, amount));
	}
	say(&facts[0], "BANDS", "%d", amount);
	say(&facts[1], "SIDES", "%d", sides);
}

static void draw_blocks(Figure *f, Fact *facts) {
	enum { MOST_SIDE = 15 };
	const Figures *own = f->own;
	const int side = amount_of(4, MOST_SIDE, f->density);
	const double wide = f->reach / side, tall = wide * part_way(0.42, 0.6, thrown(f)), highest = f->reach * part_way(0.16, 1.2, own->bend);
	struct {
		double x, y, from, laps;
	} waves[3];
	for (int i = 0; i < 3; i++) {
		waves[i].x = (thrown(f) - 0.5) * 2.4, waves[i].y = (thrown(f) - 0.5) * 2.4;
		waves[i].from = angle_thrown(f), waves[i].laps = way_thrown(f);
	}
	double apart = part_way(0, 0.34, thrown(f));
	if (thrown(f) < 0.5) apart = 0;
	/* Its tallest reach as far up as its nearest corner does down. */
	const double base = f->at.y + highest * 0.42, width = f->thin * own->weight * 0.9, lit = fmax(js_round(side * side * own->accent_share), 1);
	const Inks *inks = &f->inks;
	int units = 0;
	double most = 0;
	/* Those one step further off than the next never hide each other, so they're drawn in one go. */
	for (int row = 0; row <= 2 * (side - 1); row++) {
		struct {
			Vec back, right, front, left;
			double up;
			bool is_lit;
		} blocks[MOST_SIDE];
		int n = 0;
		for (int i = row >= side ? row - side + 1 : 0; i <= row && i < side; i++) {
			const int j = row - i;
			const double u = (i + 0.5) / side - 0.5, v = (j + 0.5) / side - 0.5;
			if (fmax(fabs(u), fabs(v)) * 2 < own->hole * 0.85) continue;
			double wave = 0;
			for (int k = 0; k < 3; k++) wave += sin((u * waves[k].x + v * waves[k].y) * TAU + waves[k].from + waves[k].laps * f->time * TAU);
			const double stray = thrown_once(f->seed * 91 + i * 37 + j * 1009);
			const double up = fmax(part_way(0.5 + wave / 6, stray, 0.25 + own->swell * 0.5), 0.05) * highest;
			units++;
			most = fmax(most, up);
			Vec corners[4];
			for (int k = 0; k < 4; k++) {
				const double x = i + (k == 1 || k == 2 ? 1 - apart / 2 : apart / 2), y = j + (k > 1 ? 1 - apart / 2 : apart / 2);
				corners[k] = (Vec){f->at.x + (x - y) * wide, base + (x + y - side) * tall - up};
			}
			blocks[n].back = corners[0], blocks[n].right = corners[1], blocks[n].front = corners[2], blocks[n].left = corners[3];
			blocks[n].up = up;
			blocks[n++].is_lit = own->accent_share > 0 && thrown_once(f->seed * 13 + i * 211 + j * 17) * side * side < lit;
		}
		pen_area(f->pen, inks->ground);
		for (int k = 0; k < n; k++) {
			const Vec left = blocks[k].left, front = blocks[k].front, right = blocks[k].right;
			const double up = blocks[k].up;
			pen_outline(f->pen, (Vec[]){blocks[k].back, right, {right.x, right.y + up}, {front.x, front.y + up}, {left.x, left.y + up}, left}, 6);
		}
		for (int is = 0; is < 2; is++) {
			pen_area(f->pen, is ? inks->accent : inks->ink);
			for (int k = 0; k < n; k++)
				if (blocks[k].is_lit == is) pen_outline(f->pen, &blocks[k].back, 4);
		}
		/* One side is shaded by lines lying level, closer the heavier. */
		for (int k = 0; k < n; k++) {
			const Vec front = blocks[k].front, right = blocks[k].right;
			const double up = blocks[k].up;
			const int lines = (int)(up / fmax(wide * 0.17, width * 2.4));
			for (int i = 1; i <= lines; i++) {
				const double y = (double)i / (lines + 1) * up;
				pen_two(f->pen, front.x, front.y + y, right.x, right.y + y, inks->ink, width * 0.8);
			}
		}
		for (int k = 0; k < n; k++) {
			const Vec left = blocks[k].left, front = blocks[k].front, right = blocks[k].right;
			const double up = blocks[k].up;
			line(f, (Vec[]){left, {left.x, left.y + up}, {front.x, front.y + up}, front}, 4, inks->ink, width, false);
			line(f, (Vec[]){{front.x, front.y + up}, {right.x, right.y + up}, right}, 3, inks->ink, width, false);
		}
	}
	say(&facts[0], "BLOCKS", "%d", units);
	say(&facts[1], "TALLEST", "!%.1f", most / wide);
}

static void draw_dots(Figure *f, Fact *facts) {
	enum { SIZES = 14 };
	static const uint8_t LOBES[] = {2, 4, 4, 6, 8};
	const Figures *own = f->own;
	const int side = amount_of(11, 61, f->density) | 1, lobes = own->lobe_count > 0 ? (int)own->lobe_count : LOBES[(int)(thrown(f) * 5)];
	const double round = 1.2 + thrown(f) * 2, across = thrown(f) * 1.1, from = angle_thrown(f), reach = f->reach;
	const bool is_whole = thrown(f) < 0.5;
	const Vec middle = on((Vec){0, 0}, from, own->lean * own->lean * 0.7);
	const double most = reach * 2 * 0.92 / side * between(0.96 * pow(own->weight, 0.5), 0.2, 2.4) * f->pen->turned->scale;
	double *shares = arena_alloc(f->pen->m->arena, (size_t)(side * side) * sizeof *shares);
	int amount = 0;
	for (int lit = 0; lit < 2; lit++) {
		const Rgba color = lit ? f->inks.accent : f->inks.ink;
		pen_dots(f->pen, color, most, SIZES);
		for (int i = 0; i < side * side; i++) {
			const double x = (i % side + 0.5) / side * 2 - 1, y = (i / side + 0.5) / side * 2 - 1;
			if (!lit) {
				const double edge = hypot(x, y);
				if ((!is_whole && edge > 1) || edge < own->hole * 0.5) continue;
				amount++;
				const double far = hypot(x - middle.x, y - middle.y);
				const double rule = cos(far * round * TAU * 0.5 - f->time * TAU + own->bend * 2 * fmin(far * 1.3, 1) * cos(lobes * atan2(y, x))) +
					across * 0.5 * cos((x * x - y * y) * 5 + f->time * TAU);
				shares[i] = between(0.5 + rule * (0.3 + own->swell * 0.3), 0.06, 1);
			}
			if (shares[i] > 0 && (own->accent_share > 0 && shares[i] > 1 - own->accent_share * 0.9) == lit)
				pen_dot(f->pen, (Vec){f->at.x + x * reach * 0.92, f->at.y + y * reach * 0.92}, shares[i], color, most, SIZES);
		}
	}
	say(&facts[0], "DOTS", "%d", amount);
	say(&facts[1], "GRID", "%d^%d", side, side);
}

static void draw_pleats(Figure *f, Fact *facts) {
	const Figures *own = f->own;
	const int folds = amount_of(5, 30, f->density), lobes = lobes_of(f, 1, 2);
	const double from[] = {angle_thrown(f), angle_thrown(f)}, lift = part_way(0.1, 0.34, thrown(f)), depth = f->reach * 2 / folds * 0.32;
	/* Every fold's edges: where its line is across, and how high and low it goes. */
	Vec edges[2][61];
	for (int i = 0; i <= folds * 2; i++) {
		/* Folds are wider on one side, by as much as Swell says. */
		const double share = i / (folds * 2.0), x = f->at.x + (part_way(share, pow(share, 1.9), own->swell) * 2 - 1) * f->reach;
		for (int k = 0; k < 2; k++) {
			const double curve = sin(share * lobes * M_PI + from[k] + (k ? -1 : 1) * f->time * TAU);
			edges[k][i] = (Vec){x, f->at.y + (k ? 1 : -1) * f->reach * (0.62 + lift * own->bend * 1.6 * curve) + (i % 2 ? -depth : depth)};
		}
	}
	for (int lit = 0; lit < 2; lit++) {
		pen_area(f->pen, lit ? f->inks.accent : f->inks.ink);
		for (int i = 0; i < folds * 2; i += 2)
			if (is_lit(f, i / 2, folds) == lit) pen_outline(f->pen, (Vec[]){edges[0][i], edges[0][i + 1], edges[1][i + 1], edges[1][i]}, 4);
	}
	const int lines = amount_of(8, 60, 1 - own->hole * 0.8);
	for (int i = 1; i < folds * 2; i += 2)
		for (int k = 0; k <= lines; k++) {
			const double share = (double)k / lines;
			pen_two(f->pen, edges[0][i].x, part_way(edges[0][i].y, edges[1][i].y, share), edges[0][i + 1].x,
				part_way(edges[0][i + 1].y, edges[1][i + 1].y, share), f->inks.ink, f->thin * own->weight * 0.8);
		}
	say(&facts[0], "FOLDS", "%d", folds);
	say(&facts[1], "LINES", "%d", (lines + 1) * folds);
}

static void draw_orb(Figure *f, Fact *facts) {
	enum { EACH = 142 };
	const Figures *own = f->own;
	const int amount = amount_of(10, 64, f->density), lobes = lobes_of(f, 2, 3);
	const double reach = f->reach, step = reach * 2 / amount, from = angle_thrown(f) + f->time * TAU;
	const Vec light = {cos(from) * own->lean * 1.1, sin(from) * own->lean * 1.1};
	const double deep = sqrt(fmax(1 - light.x * light.x - light.y * light.y, 0.05)), ripple = angle_thrown(f), way_off = angle_thrown(f);
	Vec *spots = room_for(f, amount * EACH);
	int counts[64];
	for (int i = 0; i < amount; i++) {
		const double y = (i + 0.5) / amount * 2 - 1, half = sqrt(fmax(1 - y * y, 0));
		const int pieces = (int)fmax(js_round(half * 70), 6);
		counts[i] = pieces * 2 + 2;
		for (int j = 0; j <= pieces; j++) {
			const double x = part_way(-half, half, (double)j / pieces), z = sqrt(fmax(1 - x * x - y * y, 0)), lit = between(x * light.x + y * light.y + z * deep, 0, 1);
			/* Waves run over the ball, and the lines ride them. */
			const double wave = own->bend * 0.75 * step * sin(lobes * 2 * x + ripple + f->time * TAU + y * 3 + way_off) * z;
			const double thick = step * between(part_way(0.5, pow(lit, part_way(1, 2.6, own->hole)), 0.35 + own->swell * 0.65) * own->weight, 0.02, 0.97);
			const double middle = f->at.y + y * reach + wave;
			spots[i * EACH + j] = (Vec){f->at.x + x * reach, middle - thick / 2};
			spots[i * EACH + counts[i] - 1 - j] = (Vec){f->at.x + x * reach, middle + thick / 2};
		}
	}
	row_of_areas(f, spots, EACH, counts, amount);
	say(&facts[0], "LINES", "%d", amount);
	say(&facts[1], "LIT", "!%d%%", (int)js_round(50 + 50 * deep));
}

/* A knot that lies on a ring, and strands beside each other along it. */
typedef struct {
	Figure *f;
	int through, round, strands, pieces;
	double tube, spin, width;
} Knot;
static Vec knot_place(const Knot *k, double share, double aside, double turned) {
	const Figures *own = k->f->own;
	const double far = 1 - k->tube * (1 - cos(share * TAU * k->round)) * (0.75 + own->bend * 0.5), wide = part_way(0.3, 0.75, own->swell) * k->tube;
	return on(k->f->at, share * TAU * k->through + turned, (far * (1 - wide * 0.5) + aside * wide) * k->f->reach);
}
static double knot_share(const Knot *k, int i) { return (double)((i % k->pieces + k->pieces) % k->pieces) / k->pieces; }
static void draw_strands(const Knot *k, int from, int to, Vec *spots) {
	for (int strand = 0; strand < k->strands; strand++) {
		const double aside = k->strands == 1 ? 0 : (double)strand / (k->strands - 1) - 0.5;
		for (int i = from; i < to; i++) spots[i - from] = knot_place(k, knot_share(k, i), aside, k->spin);
		line(k->f, spots, to - from, ink_of(k->f, strand, k->strands), k->width, to - from == k->pieces);
	}
}
static double side_of(Vec p, Vec q, Vec r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); }

static void draw_knot(Figure *f, Fact *facts) {
	static const uint8_t KNOTS[][2] = {{2, 3}, {2, 5}, {3, 4}, {3, 5}, {2, 7}, {3, 7}, {4, 5}, {3, 8}, {5, 6}};
	enum { MOST_PIECES = 450, MOST_CROSSINGS = 200 };
	const Figures *own = f->own;
	const int loops = (int)own->lobe_count;
	Knot k = {.f = f, .through = 2 + (loops + 1) % 2, .round = loops, .strands = amount_of(2, 18, f->density), .tube = part_way(0.42, 0.12, own->hole)};
	if (loops <= 2) {
		const uint8_t *picked = KNOTS[(int)(thrown(f) * 9)];
		k.through = picked[0], k.round = picked[1];
	}
	k.pieces = 90 * (k.through > 3 ? k.through : 3);
	k.spin = f->time * TAU / k.round;
	const double band = part_way(0.3, 0.75, own->swell) * k.tube * f->reach;
	k.width = k.strands == 1 ? band * between(own->weight * 0.8, 0.05, 1.4) : f->thin * own->weight * 1.1;
	/* Looked for as it lies at rest, a hair past a round start, so there are as many all through. */
	Vec middle[MOST_PIECES + 1], *spots = room_for(f, MOST_PIECES * 2);
	for (int i = 0; i <= k.pieces; i++) middle[i] = knot_place(&k, (i % k.pieces + 0.31) / k.pieces, 0, 0);
	struct {
		int over, far;
		double step, slant;
	} crossings[MOST_CROSSINGS];
	int n = 0;
	for (int i = 0; i < k.pieces; i++)
		for (int j = i + 4; j < k.pieces - (i < 4 ? 4 : 0) && n < MOST_CROSSINGS; j++) {
			const Vec a = middle[i], b = middle[i + 1], c = middle[j], d = middle[j + 1];
			if (side_of(a, b, c) * side_of(a, b, d) >= 0 || side_of(c, d, a) * side_of(c, d, b) >= 0) continue;
			const Vec u = {b.x - a.x, b.y - a.y}, v = {d.x - c.x, d.y - c.y};
			const double first = hypot(u.x, u.y), second = hypot(v.x, v.y);
			const bool is_first = sin((double)i / k.pieces * TAU * k.round) > sin((double)j / k.pieces * TAU * k.round);
			crossings[n].over = is_first ? i : j, crossings[n].step = is_first ? first : second;
			crossings[n++].slant = fabs(u.x * v.y - u.y * v.x) / (first * second);
		}
	draw_strands(&k, 0, k.pieces, spots);
	/* Where it goes over itself a strip of the ground is laid under it, and it's drawn again there. */
	const double wide = band + (k.strands == 1 ? k.width - band : k.width) + f->thin * 7;
	for (int i = 0; i < n; i++) {
		int nearest = k.pieces;
		for (int j = 0; j < n; j++) {
			if (crossings[j].over == crossings[i].over) continue;
			const int off = abs((crossings[j].over - crossings[i].over + k.pieces + k.pieces / 2) % k.pieces - k.pieces / 2);
			if (off < nearest) nearest = off;
		}
		const double far = ceil(wide * 1.05 / fmax(crossings[i].slant, 0.4) / fmax(crossings[i].step, 1e-6));
		crossings[i].far = (int)fmax(fmin(far, floor(nearest * 0.6)), 2);
	}
	f->pen->areas++;
	for (int i = 0; i < n; i++) {
		const int far = crossings[i].far, from = crossings[i].over - far;
		for (int j = 0; j <= far * 2; j++) spots[j] = knot_place(&k, knot_share(&k, from + j), 0, k.spin);
		line(f, spots, far * 2 + 1, f->inks.ground, wide, false);
	}
	f->pen->areas++;
	for (int i = 0; i < n; i++) draw_strands(&k, crossings[i].over - crossings[i].far - 1, crossings[i].over + crossings[i].far + 2, spots);
	say(&facts[0], "CROSSINGS", "%d", n);
	say(&facts[1], "STRANDS", "%d", k.strands);
}

static void draw_whorl(Figure *f, Fact *facts) {
	const Figures *own = f->own;
	const int arms = own->lobe_count > 2 ? (int)own->lobe_count * 2 : amount_of(8, 64, f->density), way = way_thrown(f);
	const double wound = way * part_way(0.1, 1.5, own->bend) * M_PI, inner = part_way(0.02, 0.92, own->hole), curl = part_way(0.6, 1.7, thrown(f)), steps = steps_of(f, arms);
	/* So many places along each that it reads as a curve however large it is. */
	const int places = 20 * (int)ceil((2 + fabs(wound) * sqrt(f->reach) * 1.4) / 20), each = places * 2 + 2;
	Vec *spots = room_for(f, arms * each);
	for (int j = 0; j <= places; j++) {
		const double share = (double)j / places, far = part_way(inner, 1, share), taper = part_way(1, pow(fmax(sin(share * M_PI), 0), 0.8), own->swell);
		const double wide = TAU / arms * between(0.5 * own->weight * taper, 0.015, 0.97), bent = wound * pow(share, curl);
		for (int i = 0; i < arms; i++) {
			const double from = (i + f->time * steps) / arms * TAU + bent;
			spots[i * each + j] = on(f->at, from + wide / 2, far * f->reach);
			spots[i * each + each - 1 - j] = on(f->at, from - wide / 2, far * f->reach);
		}
	}
	row_of_areas(f, spots, each, NULL, arms);
	say(&facts[0], "ARMS", "%d", arms);
	say(&facts[1], "WOUND", "%d~", (int)js_round(fabs(wound / M_PI * 180)));
}

static void draw_burst(Figure *f, Fact *facts) {
	enum { MOST_RAYS = 220 };
	const Figures *own = f->own;
	const int rays = amount_of(24, MOST_RAYS, f->density), lobes = lobes_of(f, 3, 7);
	const double off = angle_thrown(f), reach = f->reach;
	const Sway sway = sway_make(f, lobes);
	const Vec middle = on(f->at, off, own->lean * reach * 0.35);
	/* As wide as there's room for between two of them, and no wider. */
	const double wide = M_PI / rays * between(own->weight, 0.05, 1.9) * 0.5, room = 0.94 * reach * sin(M_PI / rays);
	double longest = 0;
	Vec spots[MOST_RAYS * 4];
	for (int i = 0; i < rays; i++) {
		const double angle = (double)i / rays * TAU, stray = thrown_once(f->seed * 71 + i * 13);
		const double far = between(1 - own->bend * (0.42 - 0.42 * sway_at(&sway, angle, 0, f->time)) - stray * 0.12 * own->bend, 0.1, 1);
		longest = fmax(longest, far);
		const double near = fmin(part_way(0.03, 0.9, own->hole), far * 0.94);
		/* Pointed at the rim or at the middle, or as wide all along. */
		const Vec end = on(f->at, angle, far * reach), root = on(middle, angle, near * reach), across = {-sin(angle), cos(angle)};
		const double root_wide = fmin(wide * reach * part_way(0.5, 1.1, own->swell) * part_way(0.4, 1, own->hole), near * room);
		const double end_wide = fmin(wide * reach * part_way(0.9, 0.04, own->swell), far * room);
		for (int k = 0; k < 4; k++) {
			const Vec at = k % 3 ? end : root;
			const double by = (k < 2 ? 1 : -1) * (k % 3 ? end_wide : root_wide);
			spots[i * 4 + k] = (Vec){at.x + across.x * by, at.y + across.y * by};
		}
	}
	row_of_areas(f, spots, 4, NULL, rays);
	say(&facts[0], "RAYS", "%d", rays);
	say(&facts[1], "LONGEST", "!%.2f", longest);
}

static void draw_stack(Figure *f, Fact *facts) {
	enum { HALF = 37 };
	const Figures *own = f->own;
	const int plates = amount_of(5, 30, f->density), lobes = lobes_of(f, 1, 3);
	const double from = angle_thrown(f), second = angle_thrown(f), tilt = part_way(0.2, 0.36, thrown(f)), reach = f->reach;
	const double width = f->thin * own->weight, step = reach * 1.72 / plates;
	for (int i = 0; i < plates; i++) {
		const double share = i / fmax(plates - 1, 1);
		const double wave = sin(share * lobes * TAU + from + f->time * TAU) * 0.6 + sin(share * (lobes + 1.5) * TAU + second - f->time * TAU) * 0.4;
		const double radius = reach * between(0.6 + own->bend * 0.62 * wave, 0.08, 0.98), flat = radius * tilt;
		const Vec foot = {f->at.x + sin(share * TAU + f->time * TAU + second) * own->lean * reach * 0.22, f->at.y + reach * 0.86 - i * step};
		const Vec top = {foot.x, foot.y - step * part_way(0.3, 0.92, own->swell)};
		const Rgba color = ink_of(f, i, plates);
		/* The ground under all of it, and then its edge: the half in front at the foot, and back along the top. */
		for (int k = 0; k < 2; k++) {
			Vec spots[HALF * 2];
			arc_of(spots, foot, radius, flat, 0, M_PI, HALF - 1);
			arc_of(&spots[HALF], top, radius, flat, k ? M_PI : -M_PI, 0, HALF - 1);
			area(f, spots, HALF * 2, k ? color : f->inks.ground);
		}
		Vec round[161];
		line(f, round, arc_of(round, top, radius, flat, 0, TAU, 0), color, width, true);
		/* A ring on top, as far in as Hole says. */
		if (own->hole > 0.02) line(f, round, arc_of(round, top, radius * own->hole, flat * own->hole, 0, TAU, 0), f->inks.ink, width * 0.8, true);
	}
	say(&facts[0], "PLATES", "%d", plates);
	say(&facts[1], "WAISTS", "%d", lobes);
}

static void draw_slats(Figure *f, Fact *facts) {
	enum { MOST_AMOUNT = 110 };
	static const uint8_t TURNS[] = {1, 1, 2, 2, 3, 3, 4};
	const Figures *own = f->own;
	/* Half turns: with an odd number of them it has one side only. */
	const int amount = amount_of(18, MOST_AMOUNT, f->density), turns = own->lobe_count > 0 ? (int)own->lobe_count : TURNS[(int)(thrown(f) * 7)];
	const double over = part_way(0.55, 1.15, thrown(f)), across = angle_thrown(f), wide = part_way(0.44, 0.1, own->hole), each = TAU / amount;
	const double thick = each * between(part_way(0.35, 0.92, own->swell) * pow(own->weight, 0.5), 0.06, 0.98);
	struct {
		Vec spots[4];
		double z;
		int i;
	} all[MOST_AMOUNT], one;
	/* The furthest first. */
	for (int i = 0; i < amount; i++) {
		one.i = i, one.z = 0;
		for (int k = 0; k < 4; k++) {
			const double angle = i * each + (k % 3 ? 1 : -1) * thick / 2, out = k > 1 ? 1 : -1, twist = angle * turns / 2 + across + f->time * M_PI * 2;
			const double far = 1 - wide * 0.72 + cos(twist) * out * wide, z = sin(twist) * out * wide + own->bend * 0.3 * sin(angle * 2 + across), y = sin(angle) * far;
			const double z1 = y * sin(over) + z * cos(over), near = 1 / (1 - z1 * 0.22);
			one.spots[k] = (Vec){f->at.x + cos(angle) * far * f->reach * near * 0.94, f->at.y + (y * cos(over) - z * sin(over)) * f->reach * near * 0.94};
			one.z += z1;
		}
		int at = i;
		for (; at > 0 && all[at - 1].z > one.z; at--) all[at] = all[at - 1];
		all[at] = one;
	}
	for (int i = 0; i < amount; i++) {
		const Rgba color = ink_of(f, all[i].i, amount);
		area(f, all[i].spots, 4, poly_signed_area((Poly){all[i].spots, 4}) > 0 ? color : f->inks.ground);
		line(f, all[i].spots, 4, color, f->thin * own->weight * 0.8, true);
	}
	say(&facts[0], "SLATS", "%d", amount);
	say(&facts[1], "HALF TURNS", "%d", turns);
}

static void draw_moire(Figure *f, Fact *facts) {
	enum { PLACES = 120, ALONG = 16 };
	const Figures *own = f->own;
	const int amount = amount_of(14, 70, f->density), lobes = lobes_of(f, 2, 5);
	const double from = angle_thrown(f), apart = own->lean * f->reach * 0.42, far = f->reach - apart / 2;
	const bool is_fan = thrown(f) < 0.4;
	for (int side = 0; side < 2; side++) {
		const Vec middle = on(f->at, from + side * M_PI + f->time * TAU, apart / 2);
		const Rgba color = side && own->accent_share > 0 ? f->inks.accent : f->inks.ink;
		for (int i = 0; i < amount; i++) {
			const double share = (i + 1.0) / amount, first = (double)i / amount * TAU, radius = part_way(own->hole, 1, share) * far;
			Vec spots[PLACES];
			for (int k = 0; is_fan && k <= ALONG; k++)
				spots[k] = on(middle, first + own->bend * 1.3 * (side ? -1 : 1) * pow((double)k / ALONG, 1.5), part_way(fmax(own->hole, 0.05), 1, (double)k / ALONG) * far);
			for (int k = 0; !is_fan && k < PLACES; k++) {
				const double angle = (double)k / PLACES * TAU;
				spots[k] = on(middle, angle, radius * (1 - own->bend * 0.13 * (1 + sin(lobes * (angle + (side ? from : 0)) + share * 2.4))));
			}
			line(f, spots, is_fan ? ALONG + 1 : PLACES, color, f->thin * own->weight, !is_fan);
		}
	}
	say(&facts[0], is_fan ? "LINES" : "CIRCLES", "%d", amount * 2);
	say(&facts[1], "APART", "%.2f", own->lean * 0.42);
}

/* What a tile of an emblem can be, in a square from 0 to 1, its corner the emblem's middle: how many places. */
static int tile_of(Vec *out, int tile, double thick) {
	/* Straight ones, and then pieces of a disc: a corner, and the arc's middle and its quarters. */
	static const int8_t CORNERS[3][4][2] = {{{0, 0}, {1, 0}, {1, 1}, {0, 1}}, {{0, 0}, {1, 0}, {0, 1}}, {{1, 1}, {1, 0}, {0, 1}}};
	static const int8_t ARCS[5][6] = {{0, 0, 0, 0, 0, 1}, {1, 1, 1, 1, 2, 3}, {1, 0, 1, 0, 1, 2}, {0, 1, 0, 1, -1, 0}, {1, 1, 0, 0, 1, 0}};
	enum { PIECES = 24 };
	if (tile == 0 || tile == 6 || tile == 7) {
		const int which = tile ? tile - 5 : 0, count = tile ? 3 : 4;
		for (int i = 0; i < count; i++) out[i] = (Vec){CORNERS[which][i][0], CORNERS[which][i][1]};
		return count;
	}
	if (tile <= 5) {
		const int8_t *arc = ARCS[tile - 1];
		out[0] = (Vec){arc[0], arc[1]};
		return 1 + arc_of(&out[1], (Vec){arc[2], arc[3]}, 1, 1, arc[4] * M_PI / 2, arc[5] * M_PI / 2, PIECES);
	}
	/* A ring has a side fewer than it's drawn with. */
	if (tile == 10) return arc_of(out, (Vec){0.5, 0.5}, 0.5 * thick + 0.12, 0.5 * thick + 0.12, 0, TAU, 32) - 1;
	const Vec at = {tile - 8, tile - 8};
	const double from = (tile - 8) * M_PI, to = from + M_PI / 2;
	const int count = arc_of(out, at, 1, 1, from, to, PIECES);
	return count + arc_of(&out[count], at, 1 - thick, 1 - thick, to, from, PIECES);
}

static void draw_emblem(Figure *f, Fact *facts) {
	const Figures *own = f->own;
	const int half = (int)js_round(part_way(1.6, 7.4, f->density));
	const double side = f->reach / half, thick = between(0.42 * own->weight, 0.06, 0.94), spare = part_way(0, 0.16, own->swell);
	int amount = 0;
	for (int lit = 0; lit < 2; lit++) {
		pen_area(f->pen, lit ? f->inks.accent : f->inks.ink);
		for (int row = 0; row < half; row++)
			for (int column = row; column < half; column++) {
				Rng rng = rng_make(f->seed * 401 + row * 53 + column * 7);
				const double picked = rng_next(&rng), chance = rng_next(&rng), chosen = rng_next(&rng), far = hypot(row + 0.5, column + 0.5) / half;
				if ((double)column / half < own->hole * 0.7 - 0.05 || (far > 1.06 && chance < 0.4 + own->bend * 0.6)) continue;
				const int copies = row == column ? 4 : 8;
				if (!lit) amount += copies;
				if ((chosen < own->accent_share) != lit) continue;
				/* Tiles turn over one after another, from the middle out: narrow, and wide again. */
				const double since = f->time - far * 0.45, flip = fabs(cos(M_PI * between((since - floor(since)) * 4, 0, 1)));
				Vec tile[52], spots[52];
				const int count = tile_of(tile, (int)(picked * 11), thick);
				for (int i = 0; i < count; i++)
					tile[i] = (Vec){(column + 0.5 + (tile[i].x - 0.5) * (1 - spare) * fmax(flip, 0.02)) * side, (row + 0.5 + (tile[i].y - 0.5) * (1 - spare)) * side};
				/* The same in each of eight parts, so it's whole whichever way it's turned. */
				for (int k = 0; k < copies; k++) {
					const int x = k % 2 ? -1 : 1, y = k / 2 % 2 ? -1 : 1;
					for (int i = 0; i < count; i++) {
						const Vec one = tile[i];
						spots[i] = (Vec){f->at.x + x * (k > 3 ? one.y : one.x), f->at.y + y * (k > 3 ? one.x : one.y)};
					}
					pen_outline(f->pen, spots, count);
				}
			}
	}
	say(&facts[0], "TILES", "%d", amount);
	say(&facts[1], "FOLDS", "8");
}

const FigureDrawing FIGURE_DRAWINGS[FIGURE_KINDS] = {
	{"ROSETTE", draw_rosette}, {"RINGS", draw_rings}, {"NESTED", draw_nested}, {"BLOCKS", draw_blocks}, {"DOTS", draw_dots}, {"PLEATS", draw_pleats},
	{"ORB", draw_orb}, {"KNOT", draw_knot}, {"WHORL", draw_whorl}, {"BURST", draw_burst}, {"STACK", draw_stack}, {"SLATS", draw_slats},
	{"MOIRE", draw_moire}, {"EMBLEM", draw_emblem},
};
