#include "icons.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Linjal's patternIcons.ts: machine parts, signs and marks, each a family drawn from its own random
 * numbers. The numbers are drawn in Linjal's order: each moves the next along. */

#define TAU 6.283185307179586
#define COUNT(list) ((int)(sizeof(list) / sizeof *(list)))

void loops_add(Arena *arena, Loops *loops, Loop loop) {
	if (loops->n == loops->room) {
		int room = loops->room ? loops->room * 2 : 8;
		Loop *grown = arena_alloc(arena, (size_t)room * sizeof(Loop));
		if (loops->n) memcpy(grown, loops->v, (size_t)loops->n * sizeof(Loop));
		loops->v = grown;
		loops->room = room;
	}
	loops->v[loops->n++] = loop;
}

void loops_join(Arena *arena, Loops *loops, Loops more) {
	for (int i = 0; i < more.n; i++) loops_add(arena, loops, more.v[i]);
}

Loop loop_of(Arena *arena, const Vec *corners, int count, bool hole) {
	Loop loop = {arena_alloc(arena, (size_t)count * sizeof(Node)), count, hole};
	for (int i = 0; i < count; i++) loop.v[i].at = corners[i];
	return loop;
}

Loop loop_box(Arena *arena, double x, double y, double w, double h, bool hole) {
	return loop_of(arena, (Vec[]){{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, 4, hole);
}

Loop loop_cut_box(Arena *arena, double x, double y, double w, double h, double cut, int which, bool hole) {
	double c = fmin(cut, fmin(w / 2, h / 2));
	const Vec corners[4][3] = {{{x, y + c}, {x + c, y}, {x, y}}, {{x + w - c, y}, {x + w, y + c}, {x + w, y}},
		{{x + w, y + h - c}, {x + w - c, y + h}, {x + w, y + h}}, {{x + c, y + h}, {x, y + h - c}, {x, y + h}}};
	Vec spots[8];
	int n = 0;
	for (int i = 0; i < 4; i++) {
		if (which >> i & 1 && c > 0) {
			spots[n++] = corners[i][0];
			spots[n++] = corners[i][1];
		} else spots[n++] = corners[i][2];
	}
	return loop_of(arena, spots, n, hole);
}

/* The corners of an arc round a place, from one angle to another, either way round: at most 5. */
static int arc(Node *out, Vec at, double radius, double from, double to) {
	int steps = (int)fmax(ceil(fabs(to - from) / (M_PI / 2) - 1e-6), 1);
	double sweep = (to - from) / steps, reach = 4.0 / 3 * tan(sweep / 4) * radius;
	for (int i = 0; i <= steps; i++) {
		double angle = from + sweep * i, c = cos(angle), s = sin(angle);
		out[i] = (Node){.at = {at.x + c * radius, at.y + s * radius}, .has_out = i < steps, .has_into = i > 0};
		if (i < steps) out[i].out = (Vec){-s * reach, c * reach};
		if (i > 0) out[i].into = (Vec){s * reach, -c * reach};
	}
	return steps + 1;
}

/* An outline with room for so many corners. */
static Loop loop_new(Arena *arena, int room) { return (Loop){arena_alloc(arena, (size_t)room * sizeof(Node)), 0, false}; }

static void corner(Loop *loop, double x, double y) { loop->v[loop->n++] = (Node){.at = {x, y}}; }

Loop loop_circle(Arena *arena, Vec at, double radius, bool hole) {
	Loop loop = loop_new(arena, 5);
	loop.n = arc(loop.v, at, radius, 0, TAU) - 1;
	loop.v[0].into = loop.v[loop.n].into;
	loop.v[0].has_into = true;
	loop.hole = hole;
	return loop;
}

Loop loop_band(Arena *arena, Vec at, double outer, double inner, double from, double to) {
	Loop loop = loop_new(arena, 12);
	loop.n = arc(loop.v, at, outer, from, to);
	if (inner > 0) loop.n += arc(&loop.v[loop.n], at, inner, to, from);
	else corner(&loop, at.x, at.y);
	return loop;
}

Loop loop_round_box(Arena *arena, double x, double y, double w, double h, double radius, bool hole) {
	double r = fmin(radius, fmin(w / 2, h / 2)), quarter = TAU / 4;
	if (r <= 0) return loop_box(arena, x, y, w, h, hole);
	Node nodes[8];
	arc(nodes, (Vec){x + r, y + r}, r, 2 * quarter, 3 * quarter);
	arc(&nodes[2], (Vec){x + w - r, y + r}, r, 3 * quarter, 4 * quarter);
	arc(&nodes[4], (Vec){x + w - r, y + h - r}, r, 0, quarter);
	arc(&nodes[6], (Vec){x + r, y + h - r}, r, quarter, 2 * quarter);
	/* Where a side has no length its two corners are one. */
	Loop loop = loop_new(arena, 8);
	loop.hole = hole;
	for (int i = 0; i < 8; i++) {
		Node *last = loop.n ? &loop.v[loop.n - 1] : NULL;
		if (last && hypot(last->at.x - nodes[i].at.x, last->at.y - nodes[i].at.y) < 1e-9) {
			last->out = nodes[i].out;
			last->has_out = nodes[i].has_out;
		} else loop.v[loop.n++] = nodes[i];
	}
	Node *first = &loop.v[0], *last = &loop.v[loop.n - 1];
	if (hypot(first->at.x - last->at.x, first->at.y - last->at.y) < 1e-9) {
		first->into = last->into;
		first->has_into = last->has_into;
		loop.n--;
	}
	return loop;
}

Loops loops_placed(Arena *arena, Loops loops, Place place) {
	Loops moved = {arena_alloc(arena, (size_t)(loops.n + 1) * sizeof(Loop)), loops.n, loops.n + 1};
	double c = cos(place.turn), s = sin(place.turn);
	for (int i = 0; i < loops.n; i++) {
		const Loop *from = &loops.v[i];
		Loop *to = &moved.v[i];
		*to = (Loop){arena_alloc(arena, (size_t)from->n * sizeof(Node)), from->n, from->hole};
		for (int k = 0; k < from->n; k++) {
			Node node = from->v[k];
			Vec *const parts[3] = {&node.at, &node.out, &node.into};
			for (int part = 0; part < 3; part++) {
				double a = parts[part]->x * place.sx, b = parts[part]->y * place.sy;
				*parts[part] = (Vec){a * c - b * s, a * s + b * c};
			}
			node.at.x += place.x;
			node.at.y += place.y;
			to->v[k] = node;
		}
	}
	return moved;
}

void loops_invert(Loops loops) {
	for (int i = 0; i < loops.n; i++) loops.v[i].hole = !loops.v[i].hole;
}

/* --- Cells --- */

/* Where the sides that begin at a corner of the grid lead: two at most. */
typedef struct {
	int to[2][2], n;
} Ends;

Loops loops_of_cells(Arena *arena, const bool *filled, int columns, int rows, double x, double y, double side) {
	const int wide = columns + 1;
	Ends *from = arena_alloc(arena, (size_t)wide * (rows + 1) * sizeof(Ends));
	int *order = arena_alloc(arena, (size_t)wide * (rows + 1) * sizeof(int)), corners_used = 0;
	/* Every side between a filled cell and an empty one, going round the filled one clockwise. */
	for (int row = 0; row < rows; row++)
		for (int column = 0; column < columns; column++) {
			if (!filled[row * columns + column]) continue;
			const bool open[4] = {row == 0 || !filled[(row - 1) * columns + column],
				column == columns - 1 || !filled[row * columns + column + 1],
				row == rows - 1 || !filled[(row + 1) * columns + column], column == 0 || !filled[row * columns + column - 1]};
			const int sides[4][4] = {{column, row, column + 1, row}, {column + 1, row, column + 1, row + 1},
				{column + 1, row + 1, column, row + 1}, {column, row + 1, column, row}};
			for (int i = 0; i < 4; i++) {
				if (!open[i]) continue;
				int key = sides[i][1] * wide + sides[i][0];
				Ends *ends = &from[key];
				bool known = ends->n > 0;
				for (int k = 0; !known && k < corners_used; k++) known = order[k] == key;
				if (!known) order[corners_used++] = key;
				ends->to[ends->n][0] = sides[i][2];
				ends->to[ends->n++][1] = sides[i][3];
			}
		}
	Loops loops = {0};
	Vec *corners = arena_alloc(arena, ((size_t)wide * (rows + 1) * 2 + 1) * sizeof(Vec));
	for (int i = 0; i < corners_used; i++) {
		Ends *ends = &from[order[i]];
		const int start[2] = {order[i] % wide, order[i] / wide};
		while (ends->n > 0) {
			ends->n--;
			int here[2] = {ends->to[ends->n][0], ends->to[ends->n][1]}, n = 0;
			int way[2] = {here[0] - start[0], here[1] - start[1]};
			corners[n++] = (Vec){start[0], start[1]};
			while (here[0] != start[0] || here[1] != start[1]) {
				Ends *list = &from[here[1] * wide + here[0]];
				if (!list->n) break;
				/* Where two cells only meet at a corner, keep to this one: turn right. */
				int at = 0;
				for (int k = list->n - 1; k >= 0; k--)
					if (list->to[k][0] - here[0] == -way[1] && list->to[k][1] - here[1] == way[0]) at = k;
				int next[2] = {list->to[at][0], list->to[at][1]};
				if (at == 0) memcpy(list->to[0], list->to[1], sizeof list->to[0]);
				list->n--;
				int turned[2] = {next[0] - here[0], next[1] - here[1]};
				if (turned[0] != way[0] || turned[1] != way[1]) corners[n++] = (Vec){here[0], here[1]};
				memcpy(here, next, sizeof here);
				memcpy(way, turned, sizeof way);
			}
			/* The first corner is one only if the way turns there. */
			bool straight = n > 1 && ((corners[1].x == start[0] && corners[n - 1].x == start[0]) ||
				(corners[1].y == start[1] && corners[n - 1].y == start[1]));
			Poly kept = {corners + straight, n - straight};
			bool hole = poly_signed_area(kept) < 0;
			for (int k = 0; k < kept.n; k++) kept.p[k] = (Vec){x + kept.p[k].x * side, y + kept.p[k].y * side};
			loops_add(arena, &loops, loop_of(arena, kept.p, kept.n, hole));
		}
	}
	return loops;
}

/* --- Icons --- */

#define CUT 0.13 /* how wide the cuts between an icon's parts are */

typedef struct {
	Arena *arena;
	Rng rng;
	double flow;
	Loops loops;
} Icon;

static double next(Icon *i) { return rng_next(&i->rng); }
static int pick(Icon *i, int count) {
	int at = (int)(next(i) * count);
	return at < count ? at : count - 1;
}
#define PICK(icon, type, ...) (((const type[]){__VA_ARGS__})[pick(icon, COUNT(((const type[]){__VA_ARGS__})))])

static void add(Icon *i, Loop loop) { loops_add(i->arena, &i->loops, loop); }
#define ADD_CORNERS(icon, hole, ...) \
	add(icon, loop_of((icon)->arena, (const Vec[]){__VA_ARGS__}, COUNT(((const Vec[]){__VA_ARGS__})), hole))
static void add_box(Icon *i, double x, double y, double w, double h) { add(i, loop_box(i->arena, x, y, w, h, false)); }
static void add_box_hole(Icon *i, double x, double y, double w, double h) { add(i, loop_box(i->arena, x, y, w, h, true)); }
static void add_circle(Icon *i, double x, double y, double radius) { add(i, loop_circle(i->arena, (Vec){x, y}, radius, false)); }
static void add_circle_hole(Icon *i, double x, double y, double radius) { add(i, loop_circle(i->arena, (Vec){x, y}, radius, true)); }

/* Turns those from `first` on round the middle. */
static void turn_from(Icon *i, int first, double turn) {
	Loops some = {i->loops.v + first, i->loops.n - first, 0};
	Loops turned = loops_placed(i->arena, some, (Place){0, 0, 1, 1, turn});
	for (int k = 0; k < turned.n; k++) some.v[k] = turned.v[k];
}

static Vec round_at(double radius, double angle) { return (Vec){cos(angle) * radius, sin(angle) * radius}; }

/* Blades round a hub. */
static void rotor(Icon *i) {
	int blades = PICK(i, int, 3, 3, 4, 5, 6);
	double wide = 0.45 + next(i) * 0.25, lean = PICK(i, double, 0, 0, 0.35, -0.35), step = TAU / blades;
	/* Four blades never lean: crooked arms in fours can come out as a swastika. */
	bool round = next(i) < 0.5 || blades == 4;
	for (int k = 0; k < blades; k++) {
		double angle = step * k - TAU / 4, half = step * wide / 2;
		if (round) add(i, loop_band(i->arena, (Vec){0, 0}, 0.98, 0.4, angle - half, angle + half));
		else ADD_CORNERS(i, false, round_at(0.38, angle - half * 0.8), round_at(0.98, angle - half + lean),
			round_at(0.98, angle + half * 0.5 + lean), round_at(0.38, angle + half * 0.8));
	}
	if (next(i) < 0.5) add_circle(i, 0, 0, 0.24);
	else {
		add_circle(i, 0, 0, 0.27);
		add_circle_hole(i, 0, 0, 0.12);
	}
	turn_from(i, 0, i->flow * TAU);
}

/* Rings round a dot, broken here and there. */
static void target(Icon *i) {
	int rings = PICK(i, int, 1, 2, 2);
	add_circle(i, 0, 0, rings == 1 ? 0.38 : 0.2);
	for (int k = 0; k < rings; k++) {
		double outer = 0.98 - k * 0.38, room = CUT * 1.2 / outer;
		int gaps = PICK(i, int, 1, 2, 3, 4), first = i->loops.n;
		double start = pick(i, 4) * (TAU / 8);
		for (int gap = 0; gap < gaps; gap++)
			add(i, loop_band(i->arena, (Vec){0, 0}, outer, outer - 0.22, start + TAU * gap / gaps + room,
				start + TAU * (gap + 1) / gaps - room));
		turn_from(i, first, i->flow * TAU * (k % 2 == 0 ? 1 : -1));
	}
}

/* An arrow, sometimes with its shaft cut off or a bar it comes to. */
static void arrow(Icon *i) {
	double width = 0.24 + next(i) * 0.12, head = 0.75 + next(i) * 0.25, turn = pick(i, 8) * (TAU / 8);
	double tip = -0.95 + head, last = tip + CUT * 2 + 0.3;
	if (next(i) < 0.4) {
		ADD_CORNERS(i, false, {0, -0.95}, {0.85, tip}, {width, tip}, {width, 0.95}, {-width, 0.95}, {-width, tip}, {-0.85, tip});
	} else {
		ADD_CORNERS(i, false, {0, -0.95}, {0.9, tip}, {-0.9, tip});
		if (tip + CUT + 0.3 <= 0.96) add_box(i, -width, tip + CUT, width * 2, 0.3);
		if (last <= 0.96) add_box(i, -width, last, width * 2, 0.95 - last);
	}
	turn_from(i, 0, turn);
}

/* A mark of a few cells, mirrored across or both ways. Never the same turned by quarters: some of
 * those are swastikas. */
static void punched(Icon *i) {
	int side = PICK(i, int, 5, 5, 6, 7);
	bool down = next(i) < 0.5, cells[49], filled[49];
	for (int k = 0; k < side * side; k++) cells[k] = next(i) < 0.56;
	for (int row = 0; row < side; row++)
		for (int column = 0; column < side; column++) {
			int from = down && side - 1 - row < row ? side - 1 - row : row;
			filled[row * side + column] = cells[from * side + (side - 1 - column < column ? side - 1 - column : column)];
		}
	loops_join(i->arena, &i->loops, loops_of_cells(i->arena, filled, side, side, -0.95, -0.95, 1.9 / side));
}

/* Slabs with slanted ends, mirrored: an insignia, or a hull seen from the front. */
static void plates(Icon *i) {
	int rows = PICK(i, int, 2, 3, 3, 4);
	double talls[4], whole = 0, room = 1.9 - CUT * (rows - 1), y = -0.95;
	for (int k = 0; k < rows; k++) whole += talls[k] = 0.5 + next(i);
	for (int k = 0; k < rows; k++) {
		double tall = talls[k] / whole * room, wide = 0.5 + next(i) * 0.46;
		double inner = PICK(i, double, 0, 0, CUT / 2, 0.24, 0.36);
		double out = PICK(i, double, -1, 0, 1, 1) * fmin(tall, wide - inner - 0.15);
		double into = PICK(i, double, -1, 0, 0, 1) * fmin(tall, 0.3), top = y, low = y + tall;
		y = low + CUT;
		/* How far out each corner is; a slab that reaches the middle is one with its mirror. */
		double a = wide + fmin(out, 0), b = wide - fmax(out, 0);
		if (inner == 0) {
			ADD_CORNERS(i, false, {-a, top}, {a, top}, {b, low}, {-b, low});
			continue;
		}
		double c = fmax(inner + into, CUT / 2), d = fmax(inner - into, CUT / 2);
		for (int side = 1; side >= -1; side -= 2)
			ADD_CORNERS(i, false, {side * fmin(c, a - 0.1), top}, {side * a, top}, {side * b, low}, {side * fmin(d, b - 0.1), low});
	}
}

/* Grooves one inside the next, bent at a corner, as a plate is milled. */
static void grooves(Icon *i) {
	int count = PICK(i, int, 3, 4);
	double step = 1.9 / count, turn = pick(i, 4) * (TAU / 4);
	bool round = next(i) < 0.4;
	for (int k = 0; k < count; k++) {
		double outer = step * (k + 1), inner = outer - step * 0.55, slant = fmin(inner, step) * 0.8;
		if (round) {
			add(i, loop_band(i->arena, (Vec){-0.95, -0.95}, outer, inner, 0, TAU / 4));
			continue;
		}
		double a = outer - 0.95, b = outer - slant - 0.95, c = inner - 0.95, d = inner - slant * 0.75 - 0.95;
		ADD_CORNERS(i, false, {a, -0.95}, {a, b}, {b, a}, {-0.95, a}, {-0.95, c}, {d, c}, {c, d}, {c, -0.95});
	}
	turn_from(i, 0, turn);
}

/* Quarter circles, halves and squares in a small grid. */
static void modules(Icon *i) {
	int side = PICK(i, int, 2, 2, 3);
	double room = 1.96 / side, cell = room - CUT * 0.55;
	for (int k = 0; k < side * side; k++) {
		double x = -0.98 + k % side * room + CUT * 0.55 / 2, y = -0.98 + k / side * room + CUT * 0.55 / 2;
		double what = next(i);
		int turn = (int)(next(i) * 4);
		if (what < 0.55) {
			Vec at = {turn == 0 || turn == 3 ? x : x + cell, turn < 2 ? y : y + cell};
			double inner = next(i) < 0.4 ? cell * 0.45 : 0;
			add(i, loop_band(i->arena, at, cell, inner, TAU / 4 * turn, TAU / 4 * (turn + 1)));
		} else if (what < 0.7) add_circle(i, x + cell / 2, y + cell / 2, cell / 2);
		else if (what < 0.88) add_box(i, x, y, cell, cell);
	}
}

/* A toothed wheel. */
static void gear(Icon *i) {
	int teeth = PICK(i, int, 6, 8, 8, 10, 12);
	double step = TAU / teeth, deep = 0.7 + next(i) * 0.08;
	const double tooth[4][2] = {{deep, -0.32}, {0.97, -0.2}, {0.97, 0.2}, {deep, 0.32}};
	Vec corners[48];
	for (int k = 0; k < teeth * 4; k++) corners[k] = round_at(tooth[k % 4][0], step * (k / 4 + tooth[k % 4][1]));
	add(i, loop_of(i->arena, corners, teeth * 4, false));
	if (next(i) < 0.5) add_circle_hole(i, 0, 0, 0.36);
	else {
		add_circle_hole(i, 0, 0, 0.48);
		add_circle(i, 0, 0, 0.24);
	}
	turn_from(i, 0, i->flow * TAU);
}

/* A hexagonal nut or a bolt's head with its slot. */
static void nut(Icon *i) {
	Vec six[6], inner[6];
	for (int k = 0; k < 6; k++) {
		six[k] = round_at(0.98, TAU * k / 6);
		inner[k] = (Vec){six[k].y * 0.52, six[k].x * 0.52};
	}
	double what = next(i);
	add(i, loop_of(i->arena, six, 6, false));
	if (what < 0.4) add_circle_hole(i, 0, 0, 0.45);
	else if (what < 0.7) add_box_hole(i, -0.55, -0.11, 1.1, 0.22);
	else add(i, loop_of(i->arena, inner, 6, true));
	turn_from(i, 0, i->flow * TAU);
}

/* A sensor: a lens with its pupil. */
static void eye(Icon *i) {
	const double iris = 0.42;
	Loop lens = loop_new(i->arena, 2);
	lens.n = 2;
	lens.v[0] = (Node){{-1, 0}, {0.45, -0.75}, {0.45, 0.75}, true, true};
	lens.v[1] = (Node){{1, 0}, {-0.45, 0.75}, {-0.45, -0.75}, true, true};
	add(i, lens);
	add_circle_hole(i, 0, 0, iris);
	double pupil = next(i);
	if (pupil < 0.4) add_circle(i, 0, 0, iris - CUT);
	else if (pupil < 0.7) add_box(i, -0.09, -0.3, 0.18, 0.6);
	else add_box(i, -0.18, -0.18, 0.36, 0.36);
}

/* A sign with three corners and what it warns of. */
static void warning(Icon *i) {
	double what = next(i);
	ADD_CORNERS(i, false, {-0.12, -0.92}, {0.12, -0.92}, {1, 0.68}, {0.88, 0.88}, {-0.88, 0.88}, {-1, 0.68});
	if (what < 0.4) {
		add_box_hole(i, -0.1, -0.38, 0.2, 0.62);
		add_box_hole(i, -0.1, 0.38, 0.2, 0.2);
	} else if (what < 0.7) {
		ADD_CORNERS(i, true, {0.12, -0.45}, {-0.3, 0.2}, {-0.04, 0.2}, {-0.14, 0.66}, {0.3, 0.02}, {0.04, 0.02});
	} else {
		add_circle_hole(i, 0, 0.32, 0.34);
		add_circle(i, 0, 0.32, 0.17);
	}
}

static void add_drop(Icon *i, double scale, bool hole) {
	Loop drop = loop_new(i->arena, 4);
	drop.n = 4;
	drop.hole = hole;
	drop.v[0] = (Node){{0, 0.3 - 1.25 * scale}, {0, 0}, {0, 0}, true, true};
	drop.v[1] = (Node){{0.66 * scale, 0.3}, {0, 0.37 * scale}, {0, -0.4 * scale}, true, true};
	drop.v[2] = (Node){{0, 0.3 + 0.66 * scale}, {-0.37 * scale, 0}, {0.37 * scale, 0}, true, true};
	drop.v[3] = (Node){{-0.66 * scale, 0.3}, {0, -0.4 * scale}, {0, 0.37 * scale}, true, true};
	add(i, drop);
}

/* A drop, whole or half full. */
static void drop(Icon *i) {
	double slot = 0.2 + next(i) * 0.25;
	bool slotted = next(i) < 0.5;
	add_drop(i, 1, false);
	if (slotted) {
		add_box_hole(i, -0.32, slot, 0.64, 0.14);
		add_box_hole(i, -0.2, slot + 0.26, 0.4, 0.1);
	} else {
		add_drop(i, 0.7, true);
		add_drop(i, 0.38, false);
	}
}

/* A cell and how full it is. */
static void battery(Icon *i) {
	const int bars = 4;
	int full = (int)js_round(next(i) * (bars - 1)) + 1, lit = (full - 1 + (int)floor(i->flow * bars * 2)) % bars + 1;
	add_box(i, -0.28, -0.98, 0.56, 0.14);
	add(i, loop_cut_box(i->arena, -0.62, -0.75, 1.24, 1.7, 0.16, CUT_ALL, false));
	add_box_hole(i, -0.46, -0.58, 0.92, 1.37);
	for (int k = 0; k < lit; k++) add_box(i, -0.33, 0.43 - k * 0.31, 0.66, 0.22);
}

/* A lock, open or shut. */
static void lock(Icon *i) {
	double lift = next(i) < 0.4 ? 0.2 : 0;
	add(i, loop_cut_box(i->arena, -0.75, -0.08, 1.5, 1.03, 0.16, CUT_ALL, false));
	if (next(i) < 0.5) add_circle_hole(i, 0, 0.36, 0.18);
	else add_box_hole(i, -0.08, 0.16, 0.16, 0.48);
	Loop bow = loop_new(i->arena, 14);
	Vec at = {0, -0.38 - lift * 0.5};
	bow.n = arc(bow.v, at, 0.56, -TAU / 2, 0);
	corner(&bow, 0.56, -0.08 - CUT - lift);
	corner(&bow, 0.32, -0.08 - CUT - lift);
	bow.n += arc(&bow.v[bow.n], at, 0.32, 0, -TAU / 2);
	corner(&bow, -0.32, -0.08 - CUT);
	corner(&bow, -0.56, -0.08 - CUT);
	add(i, bow);
}

/* Waves going out from a corner or a mast. */
static void signal_icon(Icon *i) {
	const int waves = 3;
	int lit = (waves - 1 + (int)floor(i->flow * waves * 2)) % waves + 1;
	bool cornered = next(i) < 0.5;
	double from = cornered ? -TAU / 4 : -TAU / 4 - TAU / 8;
	Vec at = cornered ? (Vec){-0.8, 0.8} : (Vec){0, 0.75};
	add_circle(i, at.x, at.y, 0.2);
	for (int k = 0; k < lit; k++) add(i, loop_band(i->arena, at, 0.68 + k * 0.5, 0.42 + k * 0.5, from, from + TAU / 4));
}

/* A chip with its legs. */
static void chip(Icon *i) {
	int legs = PICK(i, int, 3, 4);
	double step = 1.3 / legs;
	add(i, loop_cut_box(i->arena, -0.65, -0.65, 1.3, 1.3, 0.2, CUT_TOP_LEFT, false));
	if (next(i) < 0.5) add_box_hole(i, -0.34, -0.34, 0.68, 0.68);
	else add_circle_hole(i, 0, 0, 0.32);
	for (int k = 0; k < legs; k++) {
		double at = -0.65 + step * (k + 0.5) - 0.08;
		add_box(i, at, -0.98, 0.16, 0.2);
		add_box(i, at, 0.78, 0.16, 0.2);
		add_box(i, -0.98, at, 0.2, 0.16);
		add_box(i, 0.78, at, 0.2, 0.16);
	}
}

/* The front of a machine's head: a visor, vents. */
static void unit(Icon *i) {
	double cut = 0.2 + next(i) * 0.25;
	add(i, loop_cut_box(i->arena, -0.72, -0.95, 1.44, 1.9, cut, CUT_ALL, false));
	if (next(i) < 0.5) add_box_hole(i, -0.72 + 0.16, -0.32, 1.12, 0.3);
	else add(i, loop_round_box(i->arena, -0.5, -0.4, 1, 0.4, 0.2, true));
	add_box(i, -0.98, -0.3, 0.26 - CUT, 0.7);
	add_box(i, 0.72 + CUT, -0.3, 0.26 - CUT, 0.7);
	if (next(i) < 0.6) add_box(i, 0.1, -0.25, 0.2, 0.16);
	int vents = PICK(i, int, 2, 3);
	for (int k = 0; k < vents; k++) add_box_hole(i, -0.26, 0.24 + k * 0.2, 0.52, 0.1);
}

/* A cross, whole, hollow or in four arms. */
static void cross(Icon *i) {
	double w = 0.3 + next(i) * 0.08, what = next(i);
	if (what < 0.35) {
		ADD_CORNERS(i, false, {-w, -0.95}, {w, -0.95}, {w, -w}, {0.95, -w}, {0.95, w}, {w, w}, {w, 0.95}, {-w, 0.95},
			{-w, w}, {-0.95, w}, {-0.95, -w}, {-w, -w});
		add_box_hole(i, -w * 0.55, -w * 0.55, w * 1.1, w * 1.1);
		return;
	}
	for (int k = 0; k < 4; k++) {
		ADD_CORNERS(i, false, {-w, -0.95}, {w, -0.95}, {w, -w - 0.02}, {0, -CUT * 0.9}, {-w, -w - 0.02});
		turn_from(i, k, TAU / 4 * k);
	}
	if (what >= 0.7) turn_from(i, 0, TAU / 8);
}

/* Bars of different heights. */
static void levels(Icon *i) {
	int bars = PICK(i, int, 3, 4, 5);
	double step = 1.9 / bars;
	bool middle = next(i) < 0.4;
	for (int k = 0; k < bars; k++) {
		double low = next(i), high = next(i), wave = sin(TAU * (i->flow + low)) - sin(TAU * low);
		double tall = fmin(fmax(0.35 + high * 1.5 + wave * 0.35, 0.2), 1.9);
		add_box(i, -0.95 + k * step, middle ? -tall / 2 : 0.95 - tall, step - CUT, tall);
	}
}

/* Two halves of a ring, or of a plate, slid past each other. */
static void split(Icon *i) {
	double slide = 0.14 + next(i) * 0.2, inner = next(i) < 0.6 ? 0.36 : 0, turn = pick(i, 4) * (TAU / 8), half = CUT / 2;
	add(i, loop_band(i->arena, (Vec){-slide, -half}, 0.8, inner, TAU / 2, TAU));
	add(i, loop_band(i->arena, (Vec){slide, half}, 0.8, inner, 0, TAU / 2));
	turn_from(i, 0, turn);
}

/* A plate seen from its corner, in layers. */
static void layers(Icon *i) {
	int count = PICK(i, int, 2, 3);
	ADD_CORNERS(i, false, {0, -0.95}, {0.95, -0.45}, {0, 0.05}, {-0.95, -0.45});
	for (int k = 0; k < count; k++) {
		double y = -0.45 + 0.2 + k * 0.36;
		ADD_CORNERS(i, false, {-0.95, y}, {0, y + 0.5}, {0.95, y}, {0.95, y + 0.2}, {0, y + 0.7}, {-0.95, y + 0.2});
	}
}

/* Someone at work here. */
static void operator(Icon *i) {
	if (next(i) < 0.5) add_circle(i, 0, -0.5, 0.4);
	else add(i, loop_cut_box(i->arena, -0.38, -0.9, 0.76, 0.78, 0.18, CUT_ALL, false));
	if (next(i) < 0.5) add(i, loop_band(i->arena, (Vec){0, 0.92}, 0.88, 0, TAU / 2, TAU));
	else add(i, loop_cut_box(i->arena, -0.85, 0.04, 1.7, 0.88, 0.35, CUT_TOP_LEFT | CUT_TOP_RIGHT, false));
}

/* A capsule, one half hollow. */
static void capsule(Icon *i) {
	const double half = 0.42, radii[3] = {half, half - 0.16, half};
	double turn = pick(i, 4) * (TAU / 8);
	for (int k = 0; k < 3; k++) {
		Loop end = loop_new(i->arena, 7);
		end.n = arc(end.v, (Vec){0, -0.53}, radii[k], -TAU / 2, 0);
		corner(&end, radii[k], -CUT / 2 - (half - radii[k]));
		corner(&end, -radii[k], -CUT / 2 - (half - radii[k]));
		end.hole = k == 1;
		add(i, end);
	}
	turn_from(i, 2, TAU / 2);
	turn_from(i, 0, turn);
}

/* A valve in its pipe. */
static void valve(Icon *i) {
	for (int side = -1; side <= 1; side += 2)
		ADD_CORNERS(i, false, {side * 0.95, -0.42}, {side * CUT / 2, -0.03}, {side * CUT / 2, 0.23}, {side * 0.95, 0.62});
	add_box(i, -0.09, -0.55, 0.18, 0.4);
	if (next(i) < 0.5) add_box(i, -0.45, -0.86, 0.9, 0.2);
	else add(i, loop_band(i->arena, (Vec){0, -0.62 - 0.02}, 0.34, 0, TAU / 2, TAU));
}

/* Round and round. */
static void cycle(Icon *i) {
	int parts = PICK(i, int, 2, 3);
	double step = TAU / parts;
	for (int k = 0; k < parts; k++) {
		double from = step * k + 0.12, to = step * (k + 1) - 0.55;
		const Vec head[3] = {round_at(0.99, to), round_at(0.68, to + 0.48), round_at(0.35, to)};
		Loop loop = loop_new(i->arena, 13);
		loop.n = arc(loop.v, (Vec){0, 0}, 0.8, from, to);
		for (int c = 0; c < 3; c++) corner(&loop, head[c].x, head[c].y);
		loop.n += arc(&loop.v[loop.n], (Vec){0, 0}, 0.54, to, from);
		add(i, loop);
	}
	turn_from(i, 0, i->flow * TAU);
}

enum { ROTOR, TARGET, ARROW, PUNCHED, PLATES, GROOVES, MODULES, GEAR, NUT, EYE, WARNING, DROP, BATTERY, LOCK, SIGNAL, CHIP,
	UNIT, CROSS, LEVELS, SPLIT, LAYERS, OPERATOR, CAPSULE, VALVE, CYCLE, FAMILIES };

static const struct {
	void (*draw)(Icon *);
	double often; /* against 1: marks and machine parts more than what any app has */
} FAMILY[FAMILIES] = {{rotor, 1.5}, {target, 1}, {arrow, 1}, {punched, 1.6}, {plates, 3.5}, {grooves, 1.6}, {modules, 1.8},
	{gear, 1}, {nut, 1}, {eye, 1}, {warning, 1}, {drop, 0.7}, {battery, 0.5}, {lock, 0.4}, {signal_icon, 0.5}, {chip, 1},
	{unit, 1}, {cross, 1}, {levels, 1}, {split, 1.5}, {layers, 1}, {operator, 0.35}, {capsule, 1}, {valve, 1}, {cycle, 1}};

static const struct {
	int count;
	uint8_t families[FAMILIES];
} ICON_SETS[] = {
	[ICONS_ALL] = {FAMILIES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24}},
	[ICONS_PARTS] = {10, {ROTOR, GEAR, NUT, EYE, CHIP, UNIT, VALVE, LAYERS, BATTERY, CAPSULE}},
	[ICONS_MARKS] = {8, {PUNCHED, PLATES, GROOVES, MODULES, SPLIT, CROSS, TARGET, LEVELS}},
	[ICONS_SIGNS] = {9, {ARROW, WARNING, DROP, LOCK, SIGNAL, OPERATOR, CYCLE, CROSS, BATTERY}},
};

Loops icon_of(Arena *arena, double seed, double flow, enum IconSet set) {
	Icon icon = {.arena = arena, .rng = rng_make(seed * 7919 + 101), .flow = flow};
	const uint8_t *families = ICON_SETS[set].families;
	int count = ICON_SETS[set].count, family = families[0];
	double whole = 0;
	for (int i = 0; i < count; i++) whole += FAMILY[families[i]].often;
	double left = next(&icon) * whole;
	for (int i = 0; i < count; i++)
		if ((left -= FAMILY[families[i]].often) < 0) {
			family = families[i];
			break;
		}
	FAMILY[family].draw(&icon);
	/* A punched mark can come out all but empty; then it's a wheel. */
	if (!icon.loops.n) gear(&icon);
	return icon.loops;
}

/* --- Letters --- */

static const Letter *letter_of(int font, char c) {
	int at = c - FIRST_LETTER;
	return at >= 0 && at < LETTER_COUNT && FONTS[font].letters[at].advance ? &FONTS[font].letters[at] : NULL;
}

static bool near(Vec a, Vec b) { return hypot(a.x - b.x, a.y - b.y) < 0.05; }

static double area_of(const Loop *loop) {
	double twice = 0;
	for (int i = 0; i < loop->n; i++) {
		Vec a = loop->v[i].at, b = loop->v[(i + 1) % loop->n].at;
		twice += a.x * b.y - b.x * a.y;
	}
	return twice / 2;
}

/* The next step of a letter's outline. */
static int step_of(const uint8_t **at) {
	int step = 0, shift = 0;
	do step |= (**at & 0x7f) << shift, shift += 7;
	while (*(*at)++ & 0x80);
	return step;
}

/* On to the next point of a letter's outline, in tenths, and what is drawn to it. */
static int next_point(const uint8_t **at, int point[2]) {
	int x = step_of(at), way = x & 3;
	if (way == TO_END) return way;
	x >>= 2;
	int y = step_of(at);
	point[0] += x & 1 ? -(x / 2 + 1) : x / 2;
	point[1] += y & 1 ? -(y / 2 + 1) : y / 2;
	return way;
}

static Loops glyph_of(Arena *arena, const Font *font, const uint8_t *steps) {
	Loops loops = {0};
	Loop loop = {0};
	Vec at = {0, 0};
	int point[2] = {0, 0};
	for (;;) {
		int way = next_point(&steps, point);
		if (way == TO_START || way == TO_END) {
			if (loop.n) {
				/* The way back to the start is the first corner's own. */
				Node *first = &loop.v[0], *last = &loop.v[loop.n - 1];
				if (loop.n > 1 && near(first->at, last->at)) {
					first->into = last->into;
					first->has_into = last->has_into;
					loop.n--;
				}
				loops_add(arena, &loops, loop);
			}
			if (way == TO_END) break;
			int most = 2;
			const uint8_t *ahead = steps;
			for (int unused[2] = {0, 0}, then; (then = next_point(&ahead, unused)) == TO_LINE || then == TO_BEND;) most++;
			loop = loop_new(arena, most);
		}
		Vec to = {point[0] / 10.0, point[1] / 10.0}, bend = to;
		if (way == TO_BEND) {
			next_point(&steps, point);
			to = (Vec){point[0] / 10.0, point[1] / 10.0};
		}
		Node *last = loop.n ? &loop.v[loop.n - 1] : NULL;
		if (!last || !near(to, last->at)) {
			Node node = {.at = to};
			if (way == TO_BEND) {
				/* As the cubic curve that draws the same line. */
				Vec c1 = {at.x + (bend.x - at.x) * 2 / 3, at.y + (bend.y - at.y) * 2 / 3};
				Vec c2 = {to.x + (bend.x - to.x) * 2 / 3, to.y + (bend.y - to.y) * 2 / 3};
				last->out = (Vec){c1.x - last->at.x, c1.y - last->at.y};
				node.into = (Vec){c2.x - to.x, c2.y - to.y};
				last->has_out = node.has_into = true;
			}
			loop.v[loop.n++] = node;
		}
		at = to;
	}
	/* A letter's largest outline is its outside; those that run the other way are its holes. */
	double outside = 0;
	for (int i = 0; i < loops.n; i++) {
		double area = area_of(&loops.v[i]);
		if (fabs(area) > fabs(outside)) outside = area;
	}
	for (int i = 0; i < loops.n; i++) loops.v[i].hole = area_of(&loops.v[i]) * outside < 0;
	double scale = 1 / (font->cap_height / 10.0);
	return loops_placed(arena, loops, (Place){0, 0, scale, scale, 0});
}

Loops letters_of(Arena *arena, Glyphs *glyphs, const char *text, int font, double spacing) {
	Loops loops = {0};
	double x = 0;
	for (; *text; text++) {
		const Letter *letter = letter_of(font, *text);
		if (letter) {
			int at = *text - FIRST_LETTER;
			if (!glyphs->known[font][at]) glyphs->of[font][at] = glyph_of(arena, &FONTS[font], &LETTER_STEPS[letter->steps]);
			glyphs->known[font][at] = true;
			loops_join(arena, &loops, loops_placed(arena, glyphs->of[font][at], (Place){x, 0, 1, 1, 0}));
		} else letter = letter_of(font, '0');
		x += letter->advance / 10.0 / (FONTS[font].cap_height / 10.0) + spacing;
	}
	return loops;
}

double letters_width(const char *text, int font, double spacing) {
	double x = 0;
	for (; *text; text++) {
		const Letter *letter = letter_of(font, *text);
		if (!letter) letter = letter_of(font, '0');
		x += letter->advance / 10.0 / (FONTS[font].cap_height / 10.0) + spacing;
	}
	return fmax(x - spacing, 0);
}

double letter_cut(Arena *arena, char letter, int font, int pieces, Polys *out) {
	Glyphs *glyphs = arena_alloc(arena, sizeof *glyphs);
	const char text[2] = {letter};
	const Loops loops = letters_of(arena, glyphs, text, font, 0);
	for (int i = 0; i < loops.n; i++) {
		const Loop *loop = &loops.v[i];
		Vec *spots = arena_alloc(arena, (size_t)(loop->n * pieces) * sizeof *spots);
		int n = 0;
		for (int k = 0; k < loop->n; k++) {
			const Node *a = &loop->v[k], *b = &loop->v[(k + 1) % loop->n];
			const Vec c1 = {a->at.x + a->out.x, a->at.y + a->out.y}, c2 = {b->at.x + b->into.x, b->at.y + b->into.y};
			for (int j = 0; j < (a->has_out ? pieces : 1); j++) {
				const double t = (double)j / pieces, u = 1 - t;
				spots[n++] = (Vec){u * u * u * a->at.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * b->at.x,
					u * u * u * a->at.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * b->at.y};
			}
		}
		polys_add(arena, out, spots, n);
	}
	return letters_width(text, font, 0);
}
