#include "opart_parts.h"

/* The figures that Op art bends, each laid out on a flat sheet: checks, stripes, dots and cubes. */

enum { SIDE_HALVINGS = 5, ARC_HALVINGS = 3 }; /* into how many halves of halves a side is cut at most */
#define STEP_ALONG 48   /* how far apart a long line is first followed, in px */
#define DOTS_APART 1.52 /* for each px a square would be, so there's as much of either */
#define CUBE_SIDE 1.12
#define TUCKED 0.7      /* how far one side of a cube reaches under the next, in px, so no ground shows between */

/* A place on the sheet, where it is on the page and what becomes of a step from it. */
typedef struct {
	double u, v;
	Bent bent;
	bool flat, known;
} Spot;

static Spot spot_at(const Sheet *s, double u, double v) {
	Vec flat = {s->middle.x + u * s->cos - v * s->sin, s->middle.y + u * s->sin + v * s->cos};
	Bent bent = bend_place(s->bends, s->bend_count, flat, false);
	return (Spot){u, v, bent, bent.at.x == flat.x && bent.at.y == flat.y, true};
}

static Vec step_of(const Sheet *s, const Spot *spot, double du, double dv) {
	double dx = du * s->cos - dv * s->sin, dy = du * s->sin + dv * s->cos;
	const Bent *b = &spot->bent;
	return (Vec){b->across.x * dx + b->down.x * dy, b->across.y * dx + b->down.y * dy};
}

/* How far the middle of a curve lies from where it should. */
static double off_by(const Spot *from, const Spot *to, Vec out, Vec into, const Spot *middle) {
	Vec a = from->bent.at, b = to->bent.at, at = middle->bent.at;
	return hypot((a.x + b.x) / 2 + (out.x + into.x) * 3 / 8 - at.x, (a.y + b.y) / 2 + (out.y + into.y) * 3 / 8 - at.y);
}

/* A straight side on the sheet, as curves on the page. */
static void add_side(Sheet *s, const Spot *from, const Spot *to, int halvings) {
	double du = to->u - from->u, dv = to->v - from->v;
	Spot middle = spot_at(s, from->u + du / 2, from->v + dv / 2);
	if (from->flat && to->flat && middle.flat) {
		loop_add(s, (Piece){.to = to->bent.at});
		return;
	}
	Vec out = step_of(s, from, du / 3, dv / 3), into = step_of(s, to, -du / 3, -dv / 3);
	/* One that turns back on itself is cut whatever its middle says, which could be right by chance. */
	bool turns_back = out.x * into.x + out.y * into.y >= 0;
	if (halvings == 0 || (off_by(from, to, out, into, &middle) < CLOSE_ENOUGH && !turns_back)) {
		loop_add(s, (Piece){to->bent.at, out, into, true});
		return;
	}
	add_side(s, from, &middle, halvings - 1);
	add_side(s, &middle, to, halvings - 1);
}

/* An outline with straight sides on the sheet. */
static void make_loop(Sheet *s, const Spot *corners, int count) {
	loop_start(s, corners[0].bent.at);
	for (int i = 0; i < count; i++) add_side(s, &corners[i], &corners[(i + 1) % count], SIDE_HALVINGS);
}

static bool made_shows(const Sheet *s) { return loop_shows(&s->making, (Box){{0, 0}, {s->m->w, s->m->h}}); }

static double size_for(const Maker *m) { return fmax(fmax(m->p->size, sqrt(m->w * m->h * 0.5 / 4000)), 2); }

/* How far the figure has gone: once round is as many steps as there are inks. */
static double gone_by(const Sheet *s) {
	double shift = s->m->p->finish.flow_shift;
	return (shift - floor(shift)) * s->turns;
}

Board board_make(double ink_share, double size) {
	/* With less ink the squares shrink round their middles; with more, wide and narrow rows take turns. */
	double small = sqrt(fmin(ink_share * 2, 1)), wide = ink_share > 0.5 ? (1 + sqrt(2 * ink_share - 1)) / 2 : 0.5;
	return (Board){size, wide, (1 - small) * size / 2};
}

double board_line(const Board *board, int k) { return (floor_half(k) * 2 + floor_mod(k, 2) * board->wide * 2) * board->size; }

void ink_checks(Sheet *s) {
	const double size = size_for(s->m), offset = gone_by(s) * 2 * size - size / 2;
	const Board board = board_make(s->m->p->op_art.ink_share, size);
	const int first_i = (int)floor((s->shown.low.x - offset) / size) - 2, last_i = (int)ceil((s->shown.high.x - offset) / size) + 2;
	const int first_j = (int)floor((s->shown.low.y - offset) / size) - 2, last_j = (int)ceil((s->shown.high.y - offset) / size) + 2;
	/* Corners that two squares meet at are only worked out once: those of the row's upper side and its lower. */
	const size_t across = (size_t)(last_i - first_i + 2);
	Spot *rows[2] = {arena_alloc(s->m->arena, across * sizeof(Spot)), arena_alloc(s->m->arena, across * sizeof(Spot))};
	for (int j = first_j; j <= last_j; j++) {
		for (size_t i = 0; i < across; i++) rows[floor_mod(j + 1, 2)][i].known = false;
		for (int i = first_i; i <= last_i; i++) {
			if (floor_mod(i + j, 2)) continue;
			Spot corners[4];
			for (int k = 0; k < 4; k++) {
				int a = i + (k == 1 || k == 2), b = j + (k > 1);
				double u = board_line(&board, a) + offset, v = board_line(&board, b) + offset;
				Spot *kept = &rows[floor_mod(b, 2)][a - first_i];
				if (board.inset > 0) corners[k] = spot_at(s, u + (a > i ? -board.inset : board.inset), v + (b > j ? -board.inset : board.inset));
				else corners[k] = kept->known ? *kept : (*kept = spot_at(s, u, v));
			}
			make_loop(s, corners, 4);
			if (!made_shows(s)) continue;
			Vec sum = {0, 0};
			for (int k = 0; k < 4; k++) sum = (Vec){sum.x + corners[k].bent.at.x, sum.y + corners[k].bent.at.y};
			ink_add(s, (Inked){.loop = loop_kept(s), .middle = {sum.x / 4, sum.y / 4},
				.turn = floor_mod(floor_half(j) + floor_half(i), s->turns)});
		}
	}
}

/* The places along a line across the sheet, without those in the middle of a stretch that's flat. */
static int follow_line(const Sheet *s, Spot *out, int first, int count, double v, bool backwards) {
	Spot before = {0}, here = spot_at(s, (double)(backwards ? first + count - 1 : first) * STEP_ALONG, v);
	int kept = 0;
	for (int i = 0; i < count; i++) {
		int next_at = backwards ? first + count - 2 - i : first + i + 1;
		Spot next = i < count - 1 ? spot_at(s, (double)next_at * STEP_ALONG, v) : (Spot){0};
		if (i == 0 || i == count - 1 || !here.flat || !before.flat || !next.flat) out[kept++] = here;
		before = here;
		here = next;
	}
	return kept;
}

void ink_stripes(Sheet *s) {
	const double apart = s->m->p->size * 2, gone = gone_by(s), half = s->m->p->op_art.ink_share * apart / 2;
	const int first = (int)floor(s->shown.low.x / STEP_ALONG) - 1, last = (int)ceil(s->shown.high.x / STEP_ALONG) + 1;
	const int from = (int)floor(s->shown.low.y / apart - gone) - 1, to = (int)ceil(s->shown.high.y / apart - gone) + 1;
	const int along = last - first + 1;
	Spot *corners = arena_alloc(s->m->arena, (size_t)along * 2 * sizeof(Spot));
	for (int k = from; k <= to; k++) {
		double v = (k + gone) * apart;
		int count = follow_line(s, corners, first, along, v - half, false);
		count += follow_line(s, corners + count, first, along, v + half, true);
		loop_start(s, corners[0].bent.at);
		for (int i = 0; i < count; i++) {
			const Spot *next = &corners[(i + 1) % count];
			if (corners[i].u == next->u) loop_add(s, (Piece){.to = next->bent.at});
			else add_side(s, &corners[i], next, SIDE_HALVINGS);
		}
		if (made_shows(s)) ink_add(s, (Inked){.loop = loop_kept(s), .middle = corners[0].bent.at, .turn = floor_mod(k, s->turns)});
	}
}

/* Part of a circle on the sheet, as curves on the page. */
static void add_arc(Sheet *s, Vec middle, double radius, const Spot *from, const Spot *to, double start, double end, int halvings) {
	double half = (start + end) / 2, by = radius * 4 * tan((end - start) / 4) / 3;
	Spot between = spot_at(s, middle.x + cos(half) * radius, middle.y + sin(half) * radius);
	Vec out = step_of(s, from, -sin(start) * by, cos(start) * by), into = step_of(s, to, sin(end) * by, -cos(end) * by);
	if (halvings == 0 || off_by(from, to, out, into, &between) < CLOSE_ENOUGH) {
		loop_add(s, (Piece){to->bent.at, out, into, true});
		return;
	}
	add_arc(s, middle, radius, from, &between, start, half, halvings - 1);
	add_arc(s, middle, radius, &between, to, half, end, halvings - 1);
}

/* Goes through a lattice near what shows, each row half a step along from the one over it. */
static void stagger(Sheet *s, double across, double down, double offset, void (*ink)(Sheet *, Vec, int, double), double size) {
	for (int j = (int)floor(s->shown.low.y / down) - 1; j <= (int)ceil(s->shown.high.y / down) + 1; j++) {
		double start = offset + j * across / 2;
		int last = (int)ceil((s->shown.high.x - start) / across) + 1;
		for (int i = (int)floor((s->shown.low.x - start) / across) - 1; i <= last; i++)
			ink(s, (Vec){start + i * across, j * down}, floor_mod(i - j, s->turns), size);
	}
}

static void ink_dot(Sheet *s, Vec at, int turn, double radius) {
	Spot middle = spot_at(s, at.x, at.y);
	/* How far it can reach at most, for passing over what's well off the picture. */
	Vec across = step_of(s, &middle, radius, 0), down = step_of(s, &middle, 0, radius), on = middle.bent.at;
	double reach = (hypot(across.x, across.y) + hypot(down.x, down.y)) * 2 + radius;
	if (on.x < -reach || on.x > s->m->w + reach || on.y < -reach || on.y > s->m->h + reach) return;
	Spot rim[4];
	for (int k = 0; k < 4; k++) rim[k] = spot_at(s, at.x + cos(k * TAU / 4) * radius, at.y + sin(k * TAU / 4) * radius);
	loop_start(s, rim[0].bent.at);
	for (int k = 0; k < 4; k++) add_arc(s, at, radius, &rim[k], &rim[(k + 1) % 4], k * TAU / 4, (k + 1) * TAU / 4, ARC_HALVINGS);
	if (made_shows(s)) ink_add(s, (Inked){.loop = loop_kept(s), .middle = on, .turn = turn});
}

void ink_dots(Sheet *s) {
	double apart = size_for(s->m) * DOTS_APART, radius = apart * sqrt(s->m->p->op_art.ink_share * sqrt(3) / TAU);
	stagger(s, apart, apart * sqrt(3) / 2, gone_by(s) * apart, ink_dot, radius);
}

static void ink_cube(Sheet *s, Vec at, int turn, double side) {
	static const double corners[6][2] = {{0, 0}, {1, -0.5}, {1, 0.5}, {0, 1}, {-1, 0.5}, {-1, -0.5}};
	double wide = side * sqrt(3) / 2;
	Spot spots[6];
	for (int k = 0; k < 6; k++) spots[k] = spot_at(s, at.x + corners[k][0] * wide, at.y + corners[k][1] * side);
	make_loop(s, spots, 6);
	if (!made_shows(s)) return;
	Inked inked = {.loop = loop_kept(s), .middle = spots[0].bent.at, .turn = turn};
	Vec step = step_of(s, &spots[0], 1, 0);
	double tucked = fmin(1 + TUCKED / (hypot(step.x, step.y) * wide), 1.2);
	const Spot lighter[4] = {spots[0], spot_at(s, at.x + tucked * wide, at.y + -tucked / 2 * side),
		spot_at(s, at.x + tucked * wide, at.y + (1 - tucked / 2) * side), spots[3]};
	make_loop(s, lighter, 4);
	inked.over = loop_kept(s);
	ink_add(s, inked);
}

/* Cubes stacked up, seen from a corner: their tops are the ground, one side ink, the other between. */
void ink_cubes(Sheet *s) {
	double side = size_for(s->m) * CUBE_SIDE, wide = side * sqrt(3) / 2;
	stagger(s, wide * 2, side * 1.5, gone_by(s) * wide * 2, ink_cube, side);
}
