#include <string.h>

#include "opart_parts.h"

/* A checkerboard rolled up round each tunnel's far end, its squares ever smaller towards it. The board is laid out by
 * how near a place is to every end at once (the sum of the logs of how far off they are) and by which way it lies
 * from them, as one complex number, so every square stays square. Several places on the page then share one on the
 * board, one round each end, and a square's outline is followed from corner to corner to stay on the same one. */

#define SMALLEST 2.2      /* how small a square may get, in px, before the rest of the way in is one hole */
#define LEVELS 4.2        /* how far a tunnel goes in, about, as the log of how much smaller it ends than it starts */
#define JUST_INSIDE 5e-5  /* how far inside its square an outline runs, so none goes right through where the way parts */
enum { HALVINGS = 6, MORE_HALVINGS = 6 }; /* of a side at most, and how many more right where the way parts */

/* The ends, from the picture's middle in shares of half its shorter side. */
typedef struct {
	Sheet *s;
	double unit;
	int count;
	Vec ends[MOST_TUNNELS];
} Tunnels;

static Vec minus(Vec a, Vec b) { return (Vec){a.x - b.x, a.y - b.y}; }
static double long_of(Vec a) { return hypot(a.x, a.y); }
static Vec times(Vec a, Vec b) { return (Vec){a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x}; }
static Vec over(Vec a, Vec b) {
	double size = b.x * b.x + b.y * b.y;
	if (size == 0) size = 1e-12;
	return (Vec){(a.x * b.x + a.y * b.y) / size, (a.y * b.x - a.x * b.y) / size};
}

/* Where on the board a place is, but for how many times round: out, and round. */
static Vec board_at(const Tunnels *t, Vec at) {
	Vec sum = {0, 0};
	for (int i = 0; i < t->count; i++) {
		Vec off = minus(at, t->ends[i]);
		double far = long_of(off);
		sum = (Vec){sum.x + log(far > 0 ? far : 1e-12), sum.y + atan2(off.y, off.x)};
	}
	return sum;
}

/* How far the board goes for a small step there, and how that changes. */
static Vec slope_at(const Tunnels *t, Vec at, Vec *bend) {
	Vec slope = {0, 0};
	*bend = (Vec){0, 0};
	for (int i = 0; i < t->count; i++) {
		Vec one = over((Vec){1, 0}, minus(at, t->ends[i]));
		slope = (Vec){slope.x + one.x, slope.y + one.y};
		*bend = minus(*bend, times(one, one));
	}
	return slope;
}

/* The place on from one, on the same turn round, by small steps each put right after. Midway between ends two turns
 * meet and the way on parts: the nearer to that, the smaller the steps, or it would come out on the other one. */
static Vec follow(const Tunnels *t, Vec at, Vec to) {
	for (int i = 0; i < 90; i++) {
		Vec left = minus(to, board_at(t, at)), bend;
		double round = fmod(left.y + M_PI, TAU);
		left.y = fmod(round + TAU, TAU) - M_PI;
		double far = long_of(left);
		if (far < 1e-10) break;
		Vec slope = slope_at(t, at, &bend);
		double bent = long_of(bend), safe = 0.3 * (slope.x * slope.x + slope.y * slope.y) / (bent > 0 ? bent : 1e-12);
		double by = fmin(1, fmax(safe, 1e-7) / far);
		Vec step = over((Vec){left.x * by, left.y * by}, slope);
		at = (Vec){at.x + step.x, at.y + step.y};
	}
	return at;
}

/* Every place on the page that lies at one of the board, one for each end, from a guess of them. */
static void find_places(const Tunnels *t, Vec on, Vec *places) {
	double size = exp(on.x);
	Vec target = {size * cos(on.y), size * sin(on.y)};
	for (int turn = 0; turn < 60; turn++) {
		double moved = 0;
		for (int i = 0; i < t->count; i++) {
			Vec product = {1, 0}, apart = {1, 0};
			for (int k = 0; k < t->count; k++) product = times(product, minus(places[i], t->ends[k]));
			for (int k = 0; k < t->count; k++)
				if (k != i) apart = times(apart, minus(places[i], places[k]));
			Vec step = over(minus(product, target), apart);
			places[i] = minus(places[i], step);
			moved = fmax(moved, long_of(step));
		}
		if (moved < 1e-9) break;
	}
}

/* The nearest of some places, the first of those as near. */
static int nearest(const Vec *places, int count, Vec at) {
	int best = 0;
	for (int i = 1; i < count; i++)
		if (long_of(minus(places[i], at)) < long_of(minus(places[best], at))) best = i;
	return best;
}

static double room_at(const Tunnels *t, Vec at) { return t->count ? long_of(minus(at, t->ends[nearest(t->ends, t->count, at)])) : INFINITY; }

/* Where an end goes that's to have room between it and those there already: where it is, right beside the one it's too
 * near, or else on the first place found round that, ever farther out. */
static Vec clear_of(const Tunnels *t, Vec end, double least) {
	if (room_at(t, end) > least * 0.999) return end;
	int near = 0;
	while (long_of(minus(end, t->ends[near])) >= least) near++;
	Vec by = t->ends[near];
	double way = atan2(end.y - by.y, end.x - by.x);
	/* Each turned on from the last by the golden angle. */
	for (int i = 0; i < 200; i++) {
		double out = least * (1 + i * 0.05), round = way + i * 2.4;
		Vec at = {by.x + cos(round) * out, by.y + sin(round) * out};
		if (room_at(t, at) > least * 0.999) return at;
	}
	return end;
}

static Bent spot_at(const Tunnels *t, Vec at) {
	const Sheet *s = t->s;
	return bend_place(s->bends, s->bend_count, (Vec){at.x * t->unit + s->middle.x, at.y * t->unit + s->middle.y}, false);
}

static Vec step_of(const Tunnels *t, const Bent *spot, Vec step) {
	return (Vec){(spot->across.x * step.x + spot->down.x * step.y) * t->unit, (spot->across.y * step.x + spot->down.y * step.y) * t->unit};
}

/* A side of a square, from a place on the page along the board, and the place it ends at. */
static Vec add_side(Tunnels *t, Vec from, Vec a, Vec b, int halvings) {
	Vec half = {(a.x + b.x) / 2, (a.y + b.y) / 2}, third = {(b.x - a.x) / 3, (b.y - a.y) / 3}, bend;
	Vec middle = follow(t, from, half), end = follow(t, middle, b);
	Bent start = spot_at(t, from), mid = spot_at(t, middle), stop = spot_at(t, end);
	Vec out = step_of(t, &start, over(third, slope_at(t, from, &bend)));
	Vec into = step_of(t, &stop, over((Vec){-third.x, -third.y}, slope_at(t, end, &bend)));
	/* Where the way parts the board all but stands still, and a step on it goes off anywhere. */
	double reach = long_of(minus(stop.at, start.at));
	bool lost = fmax(long_of(out), long_of(into)) > reach;
	Vec off = {(start.at.x + stop.at.x) / 2 + (out.x + into.x) * 3 / 8 - mid.at.x, (start.at.y + stop.at.y) / 2 + (out.y + into.y) * 3 / 8 - mid.at.y};
	bool tiny = halvings <= 0 && reach < CLOSE_ENOUGH * 10;
	if (lost ? tiny || halvings == -MORE_HALVINGS : long_of(off) < CLOSE_ENOUGH || halvings <= 0) {
		loop_add(t->s, lost ? (Piece){.to = stop.at} : (Piece){stop.at, out, into, true});
		return end;
	}
	return add_side(t, add_side(t, from, a, half, halvings - 1), half, b, halvings - 1);
}

/* The hole a tunnel ends in: a disk just wide enough to meet the squares round it. */
static void add_hole(Tunnels *t, Vec end, double hole) {
	const double by = hole * (4.0 / 3) * tan(TAU / 32); /* the handles for an eighth of a circle */
	Vec last = {0, 0};
	for (int i = 0; i <= 8; i++) {
		double x = cos(i * TAU / 8), y = sin(i * TAU / 8);
		Bent spot = spot_at(t, (Vec){end.x + x * hole, end.y + y * hole});
		Vec on = step_of(t, &spot, (Vec){-y * by, x * by});
		if (i) loop_add(t->s, (Piece){spot.at, last, {-on.x, -on.y}, true});
		else loop_start(t->s, spot.at);
		last = on;
	}
	ink_add(t->s, (Inked){.over = loop_kept(t->s), .middle = spot_at(t, end).at});
}

/* A square round one of the places that share it, from there; or round several, midway between ends. */
static void add_square(Tunnels *t, const Vec *places, bool *taken, int place, const Vec corners[4], int turn) {
	Vec at = places[place], middle = {0, 0};
	loop_start(t->s, spot_at(t, at).at);
	for (int lap = 0; lap < t->count; lap++) {
		taken[nearest(places, t->count, at)] = true;
		for (int c = 0; c < 4; c++) {
			if (lap == 0) middle = (Vec){middle.x + at.x / 4, middle.y + at.y / 4};
			at = add_side(t, at, corners[c], corners[(c + 1) % 4], HALVINGS);
		}
		if (taken[nearest(places, t->count, at)]) break;
	}
	if (loop_shows(&t->s->making, (Box){{0, 0}, {t->s->m->w, t->s->m->h}}))
		ink_add(t->s, (Inked){.loop = loop_kept(t->s), .middle = spot_at(t, middle).at, .turn = turn});
}

void ink_tunnels(Sheet *s) {
	const Maker *m = s->m;
	const Pattern *p = m->p;
	const OpArt *o = &p->op_art;
	if (!o->tunnel_count) {
		ink_checks(s);
		return;
	}
	Tunnels t = {.s = s, .unit = fmin(m->w, m->h) / 2};
	const int count = o->tunnel_count, often = 2 * s->turns;
	/* So many squares round each that those halfway out are the size asked for, and no more in all than there can be. */
	double most = sqrt(4000 * 2 * TAU / (LEVELS * count));
	const int around = (int)fmin(fmax(js_round(TAU * t.unit * 0.5 / p->size / often), 1), floor(most / often)) * often;
	const double cell = TAU / around, hole = SMALLEST * around / TAU / t.unit;
	for (int i = 0; i < count; i++) {
		/* Where the warps carry what comes to lie there, so its hole is where it was put. */
		Vec at = bend_place(s->bends, s->bend_count, (Vec){m->w * o->tunnels[i].x, m->h * o->tunnels[i].y}, true).at;
		Vec end = clear_of(&t, (Vec){(at.x - s->middle.x) / t.unit, (at.y - s->middle.y) / t.unit}, hole * 4);
		t.ends[t.count++] = end;
	}
	/* How deep each hole starts on the board, and how far out the picture's corners lie. */
	double depths[MOST_TUNNELS], deepest = INFINITY, furthest = -INFINITY;
	for (int i = 0; i < count; i++) {
		depths[i] = log(hole);
		for (int k = 0; k < count; k++)
			if (k != i) depths[i] += log(fmax(long_of(minus(t.ends[i], t.ends[k])), hole));
		deepest = fmin(deepest, depths[i]);
	}
	for (int i = 0; i < 4; i++) {
		Vec corner = {(i & 1 ? s->shown.high.x : s->shown.low.x) / t.unit, (i & 2 ? s->shown.high.y : s->shown.low.y) / t.unit};
		furthest = fmax(furthest, board_at(&t, corner).x);
	}
	const double shift = p->finish.flow_shift, gone = (shift - floor(shift)) * often, turned = p->angle * M_PI / 180 * count;
	const Board board = board_make(o->ink_share, cell);
	const double inset = fmax(board.inset, cell * JUST_INSIDE);
	const int last = (int)ceil((furthest - gone * cell) / cell) + 1, first = (int)floor((deepest - gone * cell) / cell) - 2;
	for (int j = 0; j < around; j++) {
		/* Far out they lie evenly round the middle of them all. */
		Vec places[MOST_TUNNELS];
		double size = exp((board_line(&board, last) + gone * cell) / count);
		for (int i = 0; i < count; i++) {
			double round = (board_line(&board, j) + turned + TAU * i) / count + 0.01;
			places[i] = (Vec){size * cos(round), size * sin(round)};
		}
		const double round = board_line(&board, j) + inset + turned, next_round = board_line(&board, j + 1) - inset + turned;
		for (int k = last; k >= first; k--) {
			const double out = board_line(&board, k) + gone * cell + inset, next_out = board_line(&board, k + 1) + gone * cell - inset;
			/* From the outer corner in, so a square cut short by its hole starts where there's page. */
			find_places(&t, (Vec){next_out, round}, places);
			if (floor_mod(j + k, 2)) continue;
			bool taken[MOST_TUNNELS] = {false};
			for (int i = 0; i < count; i++) {
				if (taken[i]) continue;
				int near = nearest(t.ends, count, places[i]);
				bool in = long_of(minus(places[i], t.ends[near])) < hole * 3;
				double from = in ? fmax(out, depths[near]) : out;
				if (from >= next_out) continue;
				const Vec corners[4] = {{next_out, round}, {next_out, next_round}, {from, next_round}, {from, round}};
				add_square(&t, places, taken, i, corners, floor_mod(floor_half(j) + floor_half(k), s->turns));
			}
		}
	}
	/* It's dark down there: in ink, or as the ground is where that's the darker. */
	if (color_lightness(mark_colors(p)[0]) < color_lightness(p->colors[0]))
		for (int i = 0; i < count; i++) add_hole(&t, t.ends[i], hole);
}
