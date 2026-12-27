#include "icons.h"
#include "splitcolor_parts.h"

/* What a Split colour draws, about 1 tall with its middle at 0. Flat figures and solid ones are sides, each an outline in a
 * plane of its own; round ones are given by how far along and how far round them a place is. */

static double bent(double before, double from, double to, double after, double t) {
	const double steep = (to - before) / 2, next = (after - from) / 2;
	return (2 * from - 2 * to + steep + next) * t * t * t + (3 * to - 3 * from - 2 * steep - next) * t * t + steep * t + from;
}

Spot spot_mixed(Spot a, Spot b, double share) { return (Spot){lerp(a.x, b.x, share), lerp(a.y, b.y, share), lerp(a.z, b.z, share)}; }
static Spot taken(Spot a, Spot b) { return (Spot){a.x - b.x, a.y - b.y, a.z - b.z}; }
static double dot(Spot a, Spot b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Spot cross(Spot a, Spot b) { return (Spot){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static Spot unit(Spot a) {
	double length = sqrt(dot(a, a));
	if (length == 0) length = 1;
	return (Spot){a.x / length, a.y / length, a.z / length};
}

/* --- The flat ones --- */

static void round_loop(Maker *m, Polys *loops, int count, double wide, double tall, Vec middle) {
	Path path = {0};
	for (int i = 0; i < count; i++) {
		const double turn = (double)i / count * TAU;
		path_add(m, &path, (Vec){middle.x + sin(turn) * wide, middle.y - cos(turn) * tall});
	}
	polys_add(m->arena, loops, path.p, path.n);
}

static void heart_like(Maker *m, Polys *loops, int figure) {
	const int count = figure == SPLIT_HEART ? 96 : figure == SPLIT_STAR ? 10 : figure == SPLIT_FLOWER ? 160 : 80;
	Path path = {0};
	for (int i = 0; i < count; i++) {
		const double t = (double)i / count * TAU, s = sin(t);
		if (figure == SPLIT_HEART) {
			const double y = 13 * cos(t) - 5 * cos(2 * t) - 2 * cos(3 * t) - cos(4 * t);
			path_add(m, &path, (Vec){16 * s * s * s / 30, -(y + 2.5) / 29});
		} else if (figure == SPLIT_DROP) {
			path_add(m, &path, (Vec){0.34 * s * pow(sin(t / 2), 1.4) * 1.12, 0.02 - 0.5 * cos(t)});
		} else {
			const double reach = figure == SPLIT_STAR ? (i % 2 ? 0.24 : 0.54) : 0.36 + 0.15 * cos(t * 6);
			path_add(m, &path, (Vec){s * reach, -cos(t) * reach});
		}
	}
	polys_add(m->arena, loops, path.p, path.n);
}

static void add_arc(Maker *m, Path *path, Vec at, double reach, double from, double to, int count) {
	for (int i = 0; i < count; i++) {
		const double turn = lerp(from, to, i / (count - 1.0));
		path_add(m, path, (Vec){at.x + cos(turn) * reach, at.y + sin(turn) * reach});
	}
}

static void crescent(Maker *m, Polys *loops) {
	const double from = 0.62;
	Path path = {0};
	add_arc(m, &path, (Vec){0.08, 0}, 0.5, from, TAU - from, 60);
	const Vec tip = path.p[0];
	const double middle = tip.x - 0.08, half = atan2(tip.y, tip.x - middle);
	add_arc(m, &path, (Vec){middle, 0}, hypot(tip.x - middle, tip.y), TAU - half, half, 48);
	polys_add(m->arena, loops, path.p, path.n);
}

static void arch(Maker *m, Polys *loops) {
	Path path = {0};
	path_add(m, &path, (Vec){-0.5, 0.46});
	add_arc(m, &path, (Vec){0, 0.02}, 0.5, M_PI, TAU, 40);
	path_add(m, &path, (Vec){0.5, 0.46});
	path_add(m, &path, (Vec){0.24, 0.46});
	add_arc(m, &path, (Vec){0, 0.02}, 0.24, TAU, M_PI, 40);
	path_add(m, &path, (Vec){-0.24, 0.46});
	polys_add(m->arena, loops, path.p, path.n);
}

static void letter_loops(Maker *m, Polys *loops, int letter) {
	const char text[2] = {(char)(letter < 26 ? 'A' + letter : '0' + letter - 26)};
	Glyphs *glyphs = arena_alloc(m->arena, sizeof *glyphs);
	const Loops all = letters_of(m->arena, glyphs, text, FONT_POSTER, 0);
	const double half = letters_width(text, FONT_POSTER, 0) / 2;
	for (int i = 0; i < all.n; i++) {
		const Loop *loop = &all.v[i];
		Path path = {0};
		for (int k = 0; k < loop->n; k++) {
			const Node *a = &loop->v[k], *b = &loop->v[(k + 1) % loop->n];
			const Vec c1 = {a->at.x + a->out.x, a->at.y + a->out.y}, c2 = {b->at.x + b->into.x, b->at.y + b->into.y};
			for (int j = 0; j < (a->has_out ? 8 : 1); j++) {
				const double t = j / 8.0, u = 1 - t;
				path_add(m, &path, (Vec){u * u * u * a->at.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * b->at.x - half,
					u * u * u * a->at.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * b->at.y + 0.5});
			}
		}
		polys_add(m->arena, loops, path.p, path.n);
	}
}

/* A limb by where its joints are and how wide it is there, in thousandths: bent softly and with round ends. */
static void limb(Maker *m, Polys *loops, const int16_t (*joints)[3], int count) {
	double along[25][3];
	int n = 0;
	for (int i = 0; i < count - 1; i++)
		for (int k = 0; k < 8; k++, n++)
			for (int j = 0; j < 3; j++)
				along[n][j] = bent(joints[i ? i - 1 : 0][j] / 1000.0, joints[i][j] / 1000.0, joints[i + 1][j] / 1000.0,
					joints[i + 2 < count ? i + 2 : count - 1][j] / 1000.0, k / 8.0);
	for (int j = 0; j < 3; j++) along[n][j] = joints[count - 1][j] / 1000.0;
	Path path = {0};
	for (int side = 0; side < 2; side++) {
		const double turn = side ? -M_PI / 2 : M_PI / 2;
		for (int k = 0; k <= n + 7; k++) {
			const int at = k > n ? n : k, i = side ? n - at : at; /* down one side, round its end, and back up the other */
			const double *a = along[i > 0 ? i - 1 : 0], *b = along[i < n ? i + 1 : n];
			const double way = atan2(b[1] - a[1], b[0] - a[0]) + turn - (k > n ? (k - n) / 8.0 * M_PI : 0);
			path_add(m, &path, (Vec){along[i][0] + cos(way) * along[i][2], along[i][1] + sin(way) * along[i][2]});
		}
	}
	polys_add(m->arena, loops, path.p, path.n);
}

static FigureSide *side_add(FigureSides *sides) { return &sides->v[sides->n++]; }

/* Somebody walking by, each limb by itself so that they stay apart. */
static void person(Maker *m, FigureSides *sides) {
	static const int16_t LIMBS[6][4][3] = {
		{{20, -290, 36}, {100, -130, 27}, {200, -50, 17}, {235, -65, 17}},
		{{0, -30, 62}, {115, 170, 46}, {150, 420, 24}, {225, 455, 20}},
		{{0}},
		{{20, -290, 78}, {12, -170, 77}, {0, -40, 70}},
		{{0, -30, 62}, {-20, 180, 47}, {-175, 385, 26}, {-150, 460, 19}},
		{{10, -290, 36}, {-75, -130, 28}, {-90, 30, 18}, {-80, 60, 20}},
	};
	static const int8_t NEAR[6] = {-7, -3, 0, 0, 3, 7};
	for (int i = 0; i < 6; i++) {
		FigureSide *side = side_add(sides);
		*side = (FigureSide){.middle = {0, 0, NEAR[i] / 100.0}, .across = {1, 0, 0}, .down = {0, 1, 0}};
		if (i == 2) round_loop(m, &side->loops, 40, 0.054, 0.072, (Vec){0.045, -0.425});
		else limb(m, &side->loops, LIMBS[i], i == 3 ? 3 : 4);
	}
}

/* --- The solid ones --- */

/* A side from its corners, which go round it. */
static void add_side(Maker *m, FigureSides *sides, const Spot *corners, int count) {
	FigureSide *side = side_add(sides);
	Spot middle = {0};
	for (int i = 0; i < count; i++) middle = (Spot){middle.x + corners[i].x / count, middle.y + corners[i].y / count, middle.z + corners[i].z / count};
	Spot facing = unit(cross(taken(corners[1], corners[0]), taken(corners[2], corners[0])));
	/* Whichever way its corners went round, it faces away from the solid's own middle. */
	if (dot(facing, middle) < 0) facing = (Spot){-facing.x, -facing.y, -facing.z};
	const Spot up = fabs(facing.y) > 0.95 ? (Spot){0, 0, facing.y > 0 ? -1 : 1} : (Spot){0, 1, 0};
	const double lean = dot(up, facing);
	*side = (FigureSide){.middle = middle, .facing = facing, .is_solid = true};
	side->down = unit(taken(up, (Spot){facing.x * lean, facing.y * lean, facing.z * lean}));
	side->across = cross(side->down, facing);
	Path path = {0};
	for (int i = 0; i < count; i++) {
		const Spot off = taken(corners[i], middle);
		path_add(m, &path, (Vec){dot(off, side->across), dot(off, side->down)});
	}
	polys_add(m->arena, &side->loops, path.p, path.n);
}

static void solid(Maker *m, FigureSides *sides, int figure) {
	enum { CAP_UPPER = 1, CAP_LOWER = 2, WALLS = 4, TO_TOP = 8, TO_FOOT = 16 };
	/* Two level rings of corners, their reach and height in hundredths, what lies between them, and the tips over and under. */
	static const struct {
		uint8_t corners, half_turned, parts;
		int8_t reach[2], y[2], top, foot;
	} SOLIDS[] = {
		{4, 1, CAP_UPPER | CAP_LOWER | WALLS, {52, 52}, {-37, 37}, 0, 0},
		{7, 0, CAP_UPPER | WALLS | TO_FOOT, {27, 46}, {-34, -12}, 0, 46},
		{5, 0, TO_TOP | TO_FOOT, {38, 38}, {4, 4}, -52, 52},
		{6, 0, CAP_UPPER | CAP_LOWER | WALLS, {34, 34}, {-46, 46}, 0, 0},
		{4, 1, CAP_LOWER | TO_TOP, {56, 56}, {36, 36}, -44, 0},
	};
	const int which = figure - SPLIT_CUBE, count = SOLIDS[which].corners, parts = SOLIDS[which].parts;
	Spot rings[2][8];
	for (int k = 0; k < 2; k++) {
		for (int i = 0; i < count; i++) {
			const double at = (i + SOLIDS[which].half_turned * 0.5) / count * TAU, reach = SOLIDS[which].reach[k] / 100.0;
			rings[k][i] = (Spot){cos(at) * reach, SOLIDS[which].y[k] / 100.0, sin(at) * reach};
		}
		rings[k][count] = rings[k][0];
	}
	for (int k = 0; k < 2; k++)
		if (parts & (CAP_UPPER << k)) add_side(m, sides, rings[k], count);
	for (int i = 0; i < count && parts & WALLS; i++)
		add_side(m, sides, (Spot[]){rings[0][i], rings[0][i + 1], rings[1][i + 1], rings[1][i]}, 4);
	for (int k = 0; k < 2; k++)
		for (int i = 0; i < count && parts & (TO_TOP << k); i++)
			add_side(m, sides, (Spot[]){rings[k][i], rings[k][i + 1], {0, (k ? SOLIDS[which].foot : SOLIDS[which].top) / 100.0, 0}}, 3);
}

FigureSides split_sides(Maker *m, const SplitFigure *f) {
	FigureSides sides = {0};
	if (f->figure == SPLIT_PERSON) person(m, &sides);
	else if (f->figure < SPLIT_DISC) solid(m, &sides, f->figure);
	else {
		FigureSide *side = side_add(&sides);
		*side = (FigureSide){.across = {1, 0, 0}, .down = {0, 1, 0}};
		Polys *loops = &side->loops;
		if (f->figure == SPLIT_DISC || f->figure == SPLIT_DONUT) round_loop(m, loops, 96, 0.5, 0.5, (Vec){0, 0});
		if (f->figure == SPLIT_DONUT) round_loop(m, loops, 60, 0.23, 0.23, (Vec){0, 0});
		if (f->figure >= SPLIT_HEART && f->figure <= SPLIT_DROP) heart_like(m, loops, f->figure);
		if (f->figure == SPLIT_FLOWER) round_loop(m, loops, 40, 0.1, 0.1, (Vec){0, 0});
		if (f->figure == SPLIT_CRESCENT) crescent(m, loops);
		if (f->figure == SPLIT_ARCH) arch(m, loops);
		if (f->figure == SPLIT_LETTER) letter_loops(m, loops, f->letter);
	}
	return sides;
}

/* --- The round ones --- */

double split_length(int figure) {
	static const uint16_t LENGTHS[] = {0, 230, 360, 115, 260, 320, 110, 120, 130, 110}; /* in hundredths */
	return figure > SPLIT_CLOTH ? 0 : LENGTHS[figure] / 100.0;
}

double split_slenderness(int figure) {
	switch (figure) {
	case SPLIT_RING: return 2.6;
	case SPLIT_KNOT: return 8;
	case SPLIT_BALL: return 0.7;
	case SPLIT_SHELL: return 6;
	case SPLIT_SPRING: return 9;
	case SPLIT_CLOTH: return 0.8;
	}
	return split_length(figure) / 1.6;
}

/* The line that a knot or a spring is a tube round. */
static Spot tube_line(int figure, double along) {
	if (figure == SPLIT_SPRING) {
		const double turn = along * TAU * 3.25;
		return (Spot){0.31 * cos(turn), lerp(-0.42, 0.42, along), 0.31 * sin(turn)};
	}
	const double turn = along * TAU, out = 0.29 + 0.12 * cos(3 * turn);
	return (Spot){out * cos(2 * turn), -0.17 * sin(3 * turn), out * sin(2 * turn)};
}

/* What's turned on a lathe, by how far out it is at each height, in thousandths. */
static Spot lathed(int figure, double along, double round) {
	static const uint16_t OUTLINES[3][13][2] = {
		{{0, 190}, {60, 130}, {160, 100}, {300, 200}, {500, 320}, {680, 310}, {840, 210}, {950, 150}, {1000, 180}},
		{{0, 310}, {150, 335}, {300, 320}, {420, 240}, {500, 80}, {620, 45}, {780, 45}, {900, 90}, {970, 240}, {1000, 270}},
		{{0, 10}, {30, 120}, {140, 190}, {260, 150}, {330, 90}, {360, 200}, {400, 200}, {440, 100}, {620, 120}, {780, 200}, {860, 230}, {900, 330}, {1000, 350}},
	};
	static const uint8_t LAST[3] = {8, 9, 12};
	const int which = figure - SPLIT_VASE, last = LAST[which];
	const double at = along * last;
	const int i = (int)fmin(floor(at), last - 1);
	double made[2];
	for (int k = 0; k < 2; k++) {
		double near[4];
		for (int n = 0; n < 4; n++) near[n] = OUTLINES[which][(int)clamp(i - 1 + n, 0, last)][k] / 1000.0;
		made[k] = bent(near[0], near[1], near[2], near[3], at - i);
	}
	const double out = fmax(made[1], 0);
	return (Spot){cos(round * TAU) * out, made[0] - 0.5, sin(round * TAU) * out};
}

Spot split_place(int figure, double along, double round) {
	const double tube = round * TAU;
	switch (figure) {
	case SPLIT_RING: {
		const double turn = along * TAU, out = 0.36 + 0.14 * cos(tube);
		return (Spot){cos(turn) * out, 0.14 * sin(tube), sin(turn) * out};
	}
	case SPLIT_KNOT:
	case SPLIT_SPRING: {
		const Spot at = tube_line(figure, along), way = unit(taken(tube_line(figure, along + 0.002), at));
		const Spot side = unit((Spot){-way.z, 0, way.x}), up = cross(way, side);
		const double c = cos(tube) * 0.085, s = sin(tube) * 0.085;
		return (Spot){at.x + side.x * c + up.x * s, at.y + side.y * c + up.y * s, at.z + side.z * c + up.z * s};
	}
	case SPLIT_SHELL: {
		/* As wide a step everywhere, so its tip isn't a knot of lines. */
		const double grown = lerp(0.045, 1, along), turn = (1 + log(grown) / 3.1) * TAU * 3.1, out = 0.29 * grown + 0.23 * grown * cos(tube);
		return (Spot){cos(turn) * out, 0.23 * grown * sin(tube) - 0.62 * (1 - grown) + 0.26, sin(turn) * out};
	}
	case SPLIT_BALL: {
		const double down = along * M_PI, out = 0.5 * sin(down);
		return (Spot){out * cos(tube), -0.5 * cos(down), out * sin(tube)};
	}
	case SPLIT_CLOTH: {
		const double x = lerp(-0.85, 0.85, round), z = lerp(-0.6, 0.6, along);
		return (Spot){x, 0.11 * sin(x * 6 + z * 3) + 0.07 * sin(z * 8 - x * 2.4), z};
	}
	}
	return lathed(figure, along, round);
}
