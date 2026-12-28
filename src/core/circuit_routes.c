#include <stdlib.h>
#include <string.h>

#include "circuit_parts.h"

/* Every place is taken once, so no two traces ever touch. One goes straight, turns an eighth now and then, keeps to the trace beside it
 * when there is one, and ends where there's nowhere left to go. */

static const int8_t EIGHTHS[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}},
	QUARTERS[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}}, SIXTHS[6][2] = {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}};
const Lattice LATTICES[3] = {{8, EIGHTHS, {0, 1}}, {4, QUARTERS, {0, 1}}, {6, SIXTHS, {0.5, 0.86602540378443864676}}};

typedef struct {
	const RouteWants *wants;
	int ways, quarter;
	uint8_t *taken, *slants; /* which slants cross the square down and right of a place: 1 falling, 2 rising */
	int8_t *way_at;          /* or -1 */
	Vec headings[8];
	int16_t (*places)[2]; /* of every route, one after another */
	int place_count;
	Route *routes;
	int count;
	int c, r, way, since_turn; /* of the one that's growing */
} Board;

static Vec led(const Lattice *lattice, int way) {
	const int8_t *step = lattice->steps[way];
	return (Vec){step[0] + step[1] * lattice->down.x, step[1] * lattice->down.y};
}

static bool is_open(const Board *b, int c, int r) {
	return c >= 0 && r >= 0 && c < b->wants->columns && r < b->wants->rows && !b->taken[r * b->wants->columns + c];
}

/* Which slant a step is, and the square it crosses: 0 for others. */
static int slant_of(const Board *b, int c, int r, int way, int *at) {
	const int dx = b->wants->lattice->steps[way][0], dy = b->wants->lattice->steps[way][1];
	if (b->ways != 8 || !dx || !dy) return 0;
	*at = (dy < 0 ? r - 1 : r) * b->wants->columns + (dx < 0 ? c - 1 : c);
	return dx == dy ? 1 : 2;
}

static bool can_go(const Board *b, int c, int r, int way) {
	int at;
	if (!is_open(b, c + b->wants->lattice->steps[way][0], r + b->wants->lattice->steps[way][1])) return false;
	const int slant = slant_of(b, c, r, way, &at);
	return !slant || !(b->slants[at] & (3 - slant));
}

static void take(Board *b) {
	const int at = b->r * b->wants->columns + b->c;
	b->places[b->place_count][0] = (int16_t)b->c, b->places[b->place_count++][1] = (int16_t)b->r;
	b->taken[at] = 1, b->way_at[at] = (int8_t)b->way;
}

static void go(Board *b, int next) {
	int at;
	const int slant = slant_of(b, b->c, b->r, next, &at);
	if (slant) b->slants[at] |= (uint8_t)slant;
	b->since_turn = next == b->way ? b->since_turn + 1 : 0;
	b->way = next;
	b->c += b->wants->lattice->steps[next][0], b->r += b->wants->lattice->steps[next][1];
	take(b);
}

static int turned_by(const Board *b, int way, int by) { return (way + by + 2 * b->ways) % b->ways; }

/* How good a step is, of those that can be taken. */
static double score_of(const Board *b, Rng *rng, int next, bool is_straight, const Vec *pull) {
	const RouteWants *wants = b->wants;
	const int nc = b->c + wants->lattice->steps[next][0], nr = b->r + wants->lattice->steps[next][1];
	double score = is_straight ? 0.2 + wants->straightness * 2.2 : rng_next(rng) * 1.6;
	if (!can_go(b, nc, nr, next)) score -= 0.9;
	for (int side = 1; side >= -1; side -= 2) {
		const int8_t *step = wants->lattice->steps[turned_by(b, next, side * b->quarter)];
		const int bc = nc + step[0], br = nr + step[1];
		if (bc < 0 || br < 0 || bc >= wants->columns || br >= wants->rows) continue;
		const int beside = b->way_at[br * wants->columns + bc];
		if (beside >= 0 && (beside + b->ways - next) % (b->ways / 2) == 0) score += wants->togetherness * 1.6;
	}
	if (pull) score += (b->headings[next].x * pull->x + b->headings[next].y * pull->y) * 2.4;
	return score;
}

/* How many places it takes: 0 if it's too short to be a trace, and then it's as if it was never there. */
static int grow(Board *b, const Start *start, int index, bool is_from_chip, int least) {
	const RouteWants *wants = b->wants;
	Rng rng = rng_make(wants->seed * 131 + index * 17.0 + 3);
	const double share = rng_next(&rng);
	if (!is_open(b, start->column, start->row)) return 0;
	const int first = b->place_count;
	b->c = start->column, b->r = start->row, b->way = start->heading, b->since_turn = 2;
	take(b);
	const double far = rng_next(&rng);
	const int longest = (int)fmax(js_round(wants->longest * (0.35 + 1.3 * (far * far))), 2);
	const bool is_winding = rng_next(&rng) < wants->windings;
	const int reach = 3 + (int)(rng_next(&rng) * 5), tight = 1 + (int)(rng_next(&rng) * 2);
	for (int wound = 0; b->place_count - first < longest;) {
		if (is_winding && b->place_count - first > 3 && b->quarter * 4 == b->ways) {
			/* One bend of a winding: out to the side, along, and back. */
			const int ahead = b->way, aside = turned_by(b, ahead, wound % 2 ? -b->quarter : b->quarter), before = b->place_count;
			for (int i = 0; i < (wound ? reach : (reach + 1) / 2) && b->place_count - first < longest && can_go(b, b->c, b->r, aside); i++) go(b, aside);
			for (int i = 0; i < tight && b->place_count - first < longest && can_go(b, b->c, b->r, ahead); i++) go(b, ahead);
			wound++;
			if (b->place_count - before < 2) break;
			continue;
		}
		const Vec pull = wants->pull ? wants->pull(wants->of, b->c, b->r) : (Vec){0};
		int best = -1;
		double most = -INFINITY;
		/* Two turns at once would be a hook, so there's a step between them. */
		for (int i = 0; i < (b->since_turn > 0 ? 3 : 1); i++) {
			const int next = turned_by(b, b->way, i == 2 ? -1 : i);
			if (!can_go(b, b->c, b->r, next)) continue;
			const double score = score_of(b, &rng, next, i == 0, wants->pull ? &pull : NULL);
			if (score > most) best = next, most = score;
		}
		/* Nowhere on: round a corner if that's all there is, once. */
		for (int by = 2; best < 0 && by >= -2 && b->ways == 8 && b->since_turn > 1; by -= 4)
			if (can_go(b, b->c, b->r, turned_by(b, b->way, by))) best = turned_by(b, b->way, by);
		if (best < 0) break;
		go(b, best);
	}
	const int count = b->place_count - first;
	if (count < least) {
		for (int i = first; i < b->place_count; i++) {
			const int c = b->places[i][0], r = b->places[i][1], at = r * wants->columns + c;
			int square;
			b->taken[at] = 0;
			if (i > first) {
				/* The step that led here, as its slant is asked for from where it began. */
				const int way = b->way_at[at], slant = slant_of(b, b->places[i - 1][0], b->places[i - 1][1], way, &square);
				if (slant) b->slants[square] &= (uint8_t)(3 - slant);
			}
			b->way_at[at] = -1;
		}
		b->place_count = first;
		return 0;
	}
	b->routes[b->count++] = (Route){(const int16_t (*)[2])b->places + first, count, start->owner, share, is_from_chip};
	return count;
}

Route *routes_of(Arena *arena, const RouteWants *wants, uint8_t *taken, int *count) {
	const int all = wants->columns * wants->rows, ways = wants->lattice->count;
	Board b = {.wants = wants, .ways = ways, .quarter = (int)js_round(ways / 4.0), .taken = taken};
	b.slants = arena_alloc(arena, (size_t)all), b.way_at = arena_alloc(arena, (size_t)all);
	memset(b.slants, 0, (size_t)all), memset(b.way_at, -1, (size_t)all);
	b.places = arena_alloc(arena, (size_t)all * sizeof *b.places);
	b.routes = arena_alloc(arena, (size_t)(all / 2 + 1) * sizeof *b.routes);
	for (int i = 0; i < ways; i++) {
		const Vec to = led(wants->lattice, i);
		const double length = js_hypot(to.x, to.y);
		b.headings[i] = (Vec){to.x / length, to.y / length};
	}
	for (int i = 0; i < wants->start_count; i++) grow(&b, &wants->starts[i], i, true, 2);

	/* The rest of the board, from places in a dealt order, each trace with a few beside it. */
	Rng rng = rng_make(wants->seed * 977 + 5);
	int *order = arena_alloc(arena, (size_t)all * sizeof *order), left = 0, covered = 0, owner = 1000;
	for (int i = 0; i < all; i++) order[i] = i, left += !taken[i];
	for (int i = all - 1; i > 0; i--) {
		const int j = (int)(rng_next(&rng) * (i + 1)), kept = order[i];
		order[i] = order[j], order[j] = kept;
	}
	const double wanted = js_round(left * between(wants->fullness, 0, 1));
	for (int i = 0; i < all; i++) {
		int way = (int)(rng_next(&rng) * ways);
		const int beside = (int)(pow(rng_next(&rng), 1.5) * 9 * wants->togetherness), at = order[i];
		if (covered >= wanted || taken[at]) continue;
		const int c = at % wants->columns, r = at / wants->columns;
		if (wants->pull) {
			const Vec pull = wants->pull(wants->of, c, r);
			way = 0;
			for (int k = 1; k < ways; k++)
				if (b.headings[k].x * pull.x + b.headings[k].y * pull.y > b.headings[way].x * pull.x + b.headings[way].y * pull.y) way = k;
		}
		owner++;
		const int8_t *step = wants->lattice->steps[turned_by(&b, way, b.quarter)];
		for (int k = 0; k <= beside; k++) {
			const int length = grow(&b, &(Start){c + step[0] * k, r + step[1] * k, way, owner}, 5000 + i * 11 + k, false, 4);
			if (!length) break;
			covered += length;
		}
	}
	*count = b.count;
	return b.routes;
}

int step_towards(const Lattice *lattice, Vec way) {
	int best = 0;
	double most = -INFINITY;
	for (int i = 0; i < lattice->count; i++) {
		const Vec to = led(lattice, i);
		const double alike = (to.x * way.x + to.y * way.y) / js_hypot(to.x, to.y);
		if (alike > most + 1e-9) best = i, most = alike;
	}
	return best;
}
