#include <stdlib.h>
#include <string.h>

#include "metro_parts.h"

/* The lattice of a Metro, where its lines meet, and which of those places each goes through: Linjal's metroGrid.ts, metroHubs.ts and metroLines.ts. */

/* What the styles are. Hubs go to these spots, as shares of the picture's long and short side, the most needed first. */
static const struct {
	uint8_t lattice, spots_of, spot_count, hubs[2], through[2], is_along, loops;
	float strays, sways; /* how far the seed moves each, and all of them together to one side */
} LOOKS[METRO_STYLES] = {
	[METRO_INTERCHANGE] = {0, 0, 6, {4, 6}, {2, 3}, .strays = 0.07f},
	[METRO_TRUNK] = {0, 6, 3, {2, 3}, {2, 3}, 1, .strays = 0.04f, .sways = 0.12f},
	[METRO_ORBITAL] = {0, 9, 7, {5, 7}, {2, 3}, .loops = 1, .strays = 0.03f},
	[METRO_CORRIDOR] = {0, 16, 4, {3, 4}, {3, 4}, 1, .strays = 0.03f, .sways = 0.08f},
	[METRO_GRID] = {1, 0, 6, {3, 5}, {1, 2}, .strays = 0.08f},
	[METRO_SIXTY] = {2, 0, 6, {4, 6}, {1, 3}, .strays = 0.07f},
	[METRO_CALM] = {0, 20, 1, {1, 1}, {1, 1}, .strays = 0.06f},
};
static const uint8_t SPOTS[21][2] = {{50, 50}, {30, 34}, {70, 66}, {68, 28}, {32, 72}, {50, 20}, {50, 50}, {28, 50}, {72, 50}, {50, 50}, {30, 50}, {70, 50},
	{50, 20}, {50, 80}, {36, 24}, {64, 76}, {52, 42}, {24, 66}, {80, 42}, {66, 42}, {64, 42}};

enum { MOST_PLACES = 6000, ROOM_ROUND = 2 };
enum { LEAST_APART = 4, MOST_MOVED = 2, LEAST_END = 4 };

static double share_of(float of) { return js_round(of * 100) / 100; }

/* --- The lattice --- */

static Vec about(const Rails *o, Vec at, double s) {
	const double x = at.x - o->middle.x, y = at.y - o->middle.y;
	return (Vec){o->middle.x + x * o->turn.x - y * s, o->middle.y + x * s + y * o->turn.x};
}

Vec rail_at(const Rails *o, double c, double r) {
	const double x = c - o->half_columns, y = r - o->half_rows;
	const Vec at = about(o, (Vec){o->middle.x + (x + y * o->lattice->down.x) * o->step, o->middle.y + y * o->lattice->down.y * o->step}, o->turn.y);
	/* Off halfway between two roundings. */
	return (Vec){at.x + 1e-7, at.y + 1e-7};
}

Vec rail_heading(const Rails *o, Node at, int way) {
	const Vec from = rail_at(o, at.c, at.r), to = rail_at(o, at.c + o->lattice->steps[way][0], at.r + o->lattice->steps[way][1]);
	const double x = to.x - from.x, y = to.y - from.y, far = sqrt(x * x + y * y);
	return (Vec){x / far, y / far};
}

static Node node_of(const Rails *o, double x, double y) {
	const double row = js_round(y / o->lattice->down.y + HAIR), column = js_round(x - row * o->lattice->down.x + HAIR);
	return (Node){(int)between(column + o->half_columns, 0, o->columns - 1), (int)between(row + o->half_rows, 0, o->rows - 1)};
}

Node rail_near(const Rails *o, Vec at) {
	at = about(o, at, -o->turn.y);
	return node_of(o, (at.x - o->middle.x) / o->step, (at.y - o->middle.y) / o->step);
}
Node rail_of_units(const Rails *o, Vec at) { return node_of(o, at.x / UNIT, at.y / UNIT); }

bool rail_inside(const Rails *o, Node place, double within) {
	const Vec at = rail_at(o, place.c, place.r);
	const double by = within * o->step - HAIR;
	return at.x >= by && at.x <= o->m->w - by && at.y >= by && at.y <= o->m->h - by;
}

Vec rail_units(const Rails *o, Node at) {
	const double c = at.c - o->half_columns, r = at.r - o->half_rows;
	return (Vec){js_round((c + r * o->lattice->down.x) * UNIT), js_round(r * o->lattice->down.y * UNIT)};
}

int rails_between(const Rails *o, Node a, Node b) {
	const int c = b.c - a.c, r = b.r - a.r, x = abs(c), y = abs(r), most = x > y ? x : y;
	return o->ways == 8 ? most : o->ways == 4 ? x + y : most > abs(c + r) ? most : abs(c + r);
}

int rail_way(const Rails *o, Node from, Node to) {
	for (int i = 0; i < o->ways; i++)
		if (o->lattice->steps[i][0] == to.c - from.c && o->lattice->steps[i][1] == to.r - from.r) return i;
	return -1;
}

static void lay_lattice(Rails *o) {
	const Pattern *p = o->m->p;
	o->lattice = &LATTICES[LOOKS[p->variant].lattice];
	o->ways = o->lattice->count, o->half = o->ways / 2;
	const double angle = p->angle / 360 * TAU;
	o->turn = (Vec){cos(angle), sin(angle)}, o->middle = (Vec){o->m->w / 2, o->m->h / 2};
	Vec low = {INFINITY, INFINITY}, high = {-INFINITY, -INFINITY};
	for (int i = 0; i < 4; i++) {
		const Vec at = about(o, (Vec){i & 1 ? o->m->w : 0, i & 2 ? o->m->h : 0}, -o->turn.y);
		low = (Vec){fmin(low.x, at.x), fmin(low.y, at.y)}, high = (Vec){fmax(high.x, at.x), fmax(high.y, at.y)};
	}
	/* No finer than there are places to look through. */
	for (double step = 1;; step *= 1.03) {
		o->step = fmax(step, p->size);
		for (int i = 0; i < 2; i++) {
			const double by = i ? o->step : step;
			const double rows = ceil((high.y - low.y) / 2 / (by * o->lattice->down.y) - HAIR) + ROOM_ROUND;
			const double columns = ceil((high.x - low.x) / 2 / by + rows * o->lattice->down.x - HAIR) + ROOM_ROUND;
			if ((rows * 2 + 1) * (columns * 2 + 1) > MOST_PLACES) break;
			if (!i) continue;
			o->half_rows = (int)rows, o->half_columns = (int)columns;
			o->rows = o->half_rows * 2 + 1, o->columns = o->half_columns * 2 + 1, o->many = o->rows * o->columns;
			for (int way = 0; way < o->ways; way++) o->headings[way] = rail_heading(o, (Node){0, 0}, way);
			return;
		}
	}
}

/* --- Hubs --- */

static int score_at(const Rails *o, Node at) {
	int sum = 0;
	for (int i = 0; i < o->hub_count; i++) {
		const int c = at.c - o->hubs[i].at.c, r = at.r - o->hubs[i].at.r;
		int off = 1 << 30;
		for (int k = 0; k < o->half; k++) {
			const int by = abs(c * o->lattice->steps[k][1] - r * o->lattice->steps[k][0]);
			if (by < off) off = by;
		}
		sum += off == 0 ? 6 : off < 3 ? -4 : 0;
	}
	return sum;
}

static bool is_apart(const Rails *o, Node at) {
	for (int i = 0; i < o->hub_count; i++)
		if (rails_between(o, o->hubs[i].at, at) < LEAST_APART) return false;
	return true;
}

/* A place near one that lies on a straight way from as many hubs as it can: one that's only just off such a way gives lines a jog. */
static Node in_line(const Rails *o, Node place) {
	Node best = place;
	int most = score_at(o, place);
	for (int i = 0; i < 25; i++) {
		const Node at = {place.c + i % 5 - MOST_MOVED, place.r + i / 5 - MOST_MOVED};
		const int far = rails_between(o, at, place);
		if (far > MOST_MOVED || !rail_inside(o, at, 1) || !is_apart(o, at)) continue;
		const int score = score_at(o, at) - far * 2;
		if (score > most) best = at, most = score;
	}
	return best;
}

static int sign(double x) { return (x > 0) - (x < 0); }

/* Hubs on a ring with eight even sides and one in its middle, and every place on it from one of them round to that one again. False where
 * there's no room for it. */
static bool lay_ring(const Rails *o, int many, Node *places, Nodes *course) {
	enum { SIDE = 2, SLANT = 3 };
	Rng deal = rng_make(o->seed * 67 + 13);
	const double w = o->m->w, h = o->m->h;
	const int shorter = (int)floor(fmin(w, h) * 0.3 / o->step), reach = shorter > SIDE + SLANT ? shorter : SIDE + SLANT, further = (int)floor(fabs(w - h) * 0.13 / o->step);
	const int rx = reach + (w >= h ? further : 0), ry = reach + (w >= h ? 0 : further), slant = (int)fmax(SLANT, js_round(reach * 0.55)), hx = rx - slant, hy = ry - slant;
	double at[2];
	for (int i = 0; i < 2; i++) {
		const double wide = i ? h : w, most = fmax(wide / 2 - ((i ? ry : rx) + 1.5) * o->step, 0);
		at[i] = wide / 2 + between((rng_next(&deal) * 2 - 1) * 0.06 * wide, -most, most);
	}
	const Node middle = rail_near(o, (Vec){at[0], at[1]});
	const int half = slant / 2, flips = rng_next(&deal) < 0.5 ? 1 : -1;
	int slides[4];
	for (int i = 0; i < 4; i++) slides[i] = (int)js_round(rng_next(&deal) * ((i < 2 ? hy : hx) - 1)) * (i % 2 ? -flips : flips);
	const Node spots[7] = {{0, 0}, {-rx, slides[0]}, {rx, slides[1]}, {slides[2], -ry}, {slides[3], ry}, {-flips * (hx + half), -(ry - half)}, {flips * (hx + half), ry - half}};
	for (int by = -1; by < 2; by += 2)
		if (!rail_inside(o, (Node){middle.c + rx * by, middle.r}, 0) || !rail_inside(o, (Node){middle.c, middle.r + ry * by}, 0)) return false;
	for (int i = 0; i < many; i++) {
		places[i] = (Node){middle.c + spots[i].c, middle.r + spots[i].r};
		for (int k = 0; k < i; k++)
			if (rails_between(o, places[i], places[k]) < 3) return false;
	}
	if (!course) return true;
	const Node corners[8] = {{-rx, -hy}, {-hx, -ry}, {hx, -ry}, {rx, -hy}, {rx, hy}, {hx, ry}, {-hx, ry}, {-rx, hy}};
	Node *round = arena_alloc(o->m->arena, (size_t)(rx + ry) * 8 * sizeof *round);
	int n = 0, first = 0;
	for (int i = 0; i < 8; i++) {
		const int x = corners[(i + 1) % 8].c - corners[i].c, y = corners[(i + 1) % 8].r - corners[i].r, length = abs(x) > abs(y) ? abs(x) : abs(y);
		for (int k = 0; k < length; k++) {
			round[n] = (Node){middle.c + corners[i].c + sign(x) * k, middle.r + corners[i].r + sign(y) * k};
			if (rails_between(o, round[n], places[1]) == 0) first = n;
			n++;
		}
	}
	*course = (Nodes){arena_alloc(o->m->arena, (size_t)(n + 1) * sizeof(Node)), n + 1};
	for (int i = 0; i <= n; i++) course->v[i] = round[(first + i) % n];
	return true;
}

/* The ring that hubs lie on, if that's where they were dealt. */
static Nodes ring_course(const Rails *o) {
	Nodes course = {0};
	Node ring[7];
	const int many = o->hub_count < 7 ? o->hub_count : 7;
	if (!LOOKS[o->m->p->variant].loops || many < 5 || !lay_ring(o, many, ring, &course)) return (Nodes){0};
	for (int i = 0; i < many; i++)
		if (rails_between(o, ring[i], o->hubs[i].at)) return (Nodes){0};
	return course;
}

static void add_hub(Rails *o, Node at, bool is_placed, uint32_t ids) { o->hubs[o->hub_count++] = (MetHub){at, is_placed, ids}; }

static void deal_hubs(Rails *o) {
	const double w = o->m->w, h = o->m->h;
	const int style = o->m->p->variant;
	const double strays = share_of(LOOKS[style].strays), sways = share_of(LOOKS[style].sways);
	Rng deal = rng_make(o->seed * 53 + 7);
	const double more = rng_next(&deal);
	const bool flips[] = {rng_next(&deal) < 0.5, rng_next(&deal) < 0.5};
	const int most = o->count + o->own->line_count, least = LOOKS[style].hubs[0];
	int wanted = least + (int)(more * (LOOKS[style].hubs[1] - least + 1));
	if (wanted > most) wanted = most > 1 ? most : 1;
	Node ring[7];
	if (LOOKS[style].loops && wanted > 4 && lay_ring(o, wanted, ring, NULL)) {
		for (int i = 0; i < wanted; i++) add_hub(o, ring[i], false, 0);
		return;
	}
	const double sway = (rng_next(&deal) * 2 - 1) * sways;
	for (int i = 0; i < LOOKS[style].spot_count; i++) {
		Rng random = rng_make(o->seed * 61 + i * 19 + 5);
		double to[2];
		for (int side = 0; side < 2; side++) {
			/* Hubs along a trunk move along it only, or it would go up and down. */
			const double moved = SPOTS[LOOKS[style].spots_of + i][side] / 100.0 + (sways > 0 && side ? sway : (rng_next(&random) * 2 - 1) * strays);
			to[side] = flips[side] ? 1 - moved : moved;
		}
		const double x = to[w < h], y = to[w >= h], over = fmin(o->step * 2 / w, 0.5), down = fmin(o->step * 2 / h, 0.5);
		Vec at = {between(x, over, 1 - over) * w, between(y, down, 1 - down) * h};
		if (sways > 0 && o->m->p->angle != 0) {
			/* A row of hubs turns with the map, as far out as there's room for. */
			at = about(o, at, o->turn.y);
			const double left = o->step * 2, out = fmax(fmax(fabs(at.x - w / 2) / fmax(w / 2 - left, 1), fabs(at.y - h / 2) / fmax(h / 2 - left, 1)), 1);
			at = (Vec){w / 2 + (at.x - w / 2) / out, h / 2 + (at.y - h / 2) / out};
		}
		const Node place = in_line(o, rail_near(o, at));
		if (o->hub_count < wanted && rail_inside(o, place, 0) && is_apart(o, place)) add_hub(o, place, false, 0);
	}
	if (!o->hub_count) add_hub(o, rail_near(o, o->middle), false, 0);
}

static int hub_at(const Rails *o, Node at) {
	for (int i = 0; i < o->hub_count; i++)
		if (rails_between(o, o->hubs[i].at, at) == 0) return i;
	return -1;
}

void rails_lay(Rails *o) {
	const Metro *own = o->own;
	lay_lattice(o);
	deal_hubs(o);
	if (own->deals_hubs || !own->hub_count) return;
	const Rails dealt = *o;
	o->hub_count = 0;
	for (int i = 0; i < own->hub_count; i++) {
		const Node place = rail_near(o, (Vec){own->hubs[i].x * o->m->w, own->hubs[i].y * o->m->h});
		/* One that's still where it was dealt is no more there than before it was someone's own. */
		bool is_placed = hub_at(&dealt, place) < 0;
		for (int k = 0; k < own->line_count; k++) is_placed |= own->lines[k].hub_count && memchr(own->lines[k].hubs, i, (size_t)own->lines[k].hub_count);
		const int here = hub_at(o, place);
		if (here < 0) add_hub(o, place, is_placed, 1u << i);
		else o->hubs[here].ids |= 1u << i, o->hubs[here].is_placed |= is_placed;
	}
}

/* --- Lines --- */

typedef struct {
	Rails *o;
	Vec spots[MOST_METRO_HUBS];
	int served[MOST_METRO_HUBS], in_row[MOST_METRO_HUBS], on_trunk[MOST_METRO_HUBS];
	Node *ends;
	int end_count;
} Planning;
typedef struct {
	int8_t chosen[MOST_METRO_HUBS];
	int count;
	bool is_loop;
	Vec way, out[2];
	double inside[2]; /* or below 0 */
} Dealt;

/* Half a turn of ways a line can lie, in whole numbers, each as long as the next within a little. */
static Vec way_by(int by) {
	static const int8_t WAYS[12][2] = {{8, 0}, {8, 2}, {7, 4}, {6, 6}, {4, 7}, {2, 8}, {0, 8}, {-2, 8}, {-4, 7}, {-6, 6}, {-7, 4}, {-8, 2}};
	const int8_t *way = WAYS[around(by, 12)];
	const int to = around(by, 24) < 12 ? 1 : -1;
	return (Vec){way[0] * to, way[1] * to};
}
static double dot_of(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
static double cross_of(Vec a, Vec b) { return a.x * b.y - a.y * b.x; }
static Vec from_to(Vec a, Vec b) { return (Vec){b.x - a.x, b.y - a.y}; }

/* By the first of their numbers, then the second, then their own. */
static void sort_hubs(int8_t *hubs, int count, double (*keys)[2]) {
	for (int i = 1; i < count; i++)
		for (int k = i; k > 0; k--) {
			const int8_t a = hubs[k - 1], b = hubs[k];
			const double *x = keys[a], *y = keys[b];
			if (x[0] != y[0] ? x[0] < y[0] : x[1] != y[1] ? x[1] < y[1] : a < b) break;
			hubs[k - 1] = b, hubs[k] = a;
		}
}

/* In the order they come, going round their middle. */
static void round_the_middle(const Planning *g, int8_t *chosen, int count) {
	Vec middle = {0, 0}, from[MOST_METRO_HUBS];
	for (int i = 0; i < count; i++) middle.x += g->spots[chosen[i]].x, middle.y += g->spots[chosen[i]].y;
	for (int i = 0; i < count; i++) from[chosen[i]] = (Vec){g->spots[chosen[i]].x * count - middle.x, g->spots[chosen[i]].y * count - middle.y};
	for (int i = 1; i < count; i++)
		for (int k = i; k > 0; k--) {
			const int8_t a = chosen[k - 1], b = chosen[k];
			const Vec one = from[a], other = from[b];
			const bool low = one.y < 0 || (one.y == 0 && one.x < 0), other_low = other.y < 0 || (other.y == 0 && other.x < 0);
			const double cross = cross_of(one, other);
			if (low != other_low ? !low : cross != 0 ? cross > 0 : a < b) break;
			chosen[k - 1] = b, chosen[k] = a;
		}
}

static Node place_on(const Planning *g, int hub, Vec way, int by) {
	return rail_of_units(g->o, (Vec){g->spots[hub].x + way.x * by * UNIT / 8, g->spots[hub].y + way.y * by * UNIT / 8});
}

/* Where a line that goes on from a hub some way ends: past the edge, or a part of the way there. */
static Node end_from(Planning *g, int hub, Vec way, double inside, bool *is_inside) {
	const Rails *o = g->o;
	int far = 1;
	while (far < o->columns + o->rows && rail_inside(o, place_on(g, hub, way, far), 0)) far++;
	for (int by = (int)floor(far * (0.5 + inside * 0.35)); inside >= 0 && by >= LEAST_END; by--) {
		const Node place = place_on(g, hub, way, by);
		bool is_free = rail_inside(o, place, 1) && is_apart(o, place);
		for (int i = 0; i < g->end_count && is_free; i++) is_free = rails_between(o, place, g->ends[i]) >= LEAST_END;
		if (!is_free) continue;
		g->ends[g->end_count++] = place;
		*is_inside = true;
		return place;
	}
	*is_inside = false;
	return place_on(g, hub, way, far + 1);
}

static void add_stop(const Planning *g, LinePlan *plan, Node at, int hub, Node *before) {
	if (!plan->stop_count || rails_between(g->o, at, *before)) plan->hub_of[plan->stop_count] = (int8_t)hub, plan->stops[plan->stop_count++] = at;
	*before = at;
}

static void stop_by(const Planning *g, LinePlan *plan) {
	Node before;
	plan->stop_count = 0;
	for (int i = 0; i < plan->hub_count; i++) add_stop(g, plan, g->o->hubs[plan->hubs[i]].at, plan->hubs[i], &before);
}

static void with_ends(Planning *g, LinePlan *plan, const Vec *out, const double *inside) {
	const int last = plan->hubs[plan->hub_count - 1];
	const Node from = end_from(g, plan->hubs[0], out[0], inside[0], &plan->ends_inside[0]), to = end_from(g, last, out[1], inside[1], &plan->ends_inside[1]);
	Node before;
	plan->stop_count = 0;
	add_stop(g, plan, from, -1, &before);
	for (int i = 0; i < plan->hub_count; i++) add_stop(g, plan, g->o->hubs[plan->hubs[i]].at, plan->hubs[i], &before);
	add_stop(g, plan, to, -1, &before);
}

static bool goes_on(const Rails *o, const LinePlan *plan) {
	Vec before = rail_units(o, plan->stops[0]);
	const Vec whole = from_to(before, rail_units(o, plan->stops[plan->stop_count - 1]));
	for (int i = 1; i < plan->stop_count; i++) {
		const Vec at = rail_units(o, plan->stops[i]);
		if (!(dot_of(from_to(before, at), whole) > 0)) return false;
		before = at;
	}
	return true;
}

/* Hubs next to each other for a line along the trunk, where there's room for one more: how many, if there are any. */
static int along_trunk(Planning *g, int most, int8_t *chosen) {
	const int all = g->o->hub_count;
	for (int many = most < all ? most : all; many > 1; many--) {
		int best = -1, least = 0;
		for (int from = 0; from <= all - many; from++) {
			int load = 0, sum = 0;
			for (int i = from; i < from + many - 1; i++) load = g->on_trunk[i] > load ? g->on_trunk[i] : load;
			for (int i = from; i < from + many; i++) sum += g->served[g->in_row[i]];
			if (load < g->o->own->most_together && (best < 0 || sum < least)) best = from, least = sum;
		}
		if (best < 0) continue;
		for (int i = 0; i < many; i++) {
			g->on_trunk[best + i] += i < many - 1;
			chosen[i] = (int8_t)g->in_row[best + i];
		}
		return many;
	}
	return 0;
}

static int bend_by(double by, double most) { return (int)js_round((by * 2 - 1) * most); }

static void deal_line(Planning *g, Dealt *line, int index) {
	const Rails *o = g->o;
	const int style = o->m->p->variant, all = o->hub_count;
	Rng random = rng_make(o->seed * 97 + index * 31.0 + 11);
	enum { TILT, MORE, LEFT, RIGHT, STARTS_IN, ENDS_IN, START_AT, END_AT, ROLLS };
	double d[ROLLS];
	for (int i = 0; i < ROLLS; i++) d[i] = rng_next(&random);
	const int first_on = all >= 4, ring = all - first_on;
	*line = (Dealt){.is_loop = index < LOOKS[style].loops + o->own->loop_count && ring > 2};
	if (line->is_loop) {
		/* The next loop inside takes fewer, or they'd all be one. */
		line->count = ring - index > 3 ? ring - index : 3;
		for (int i = 0; i < line->count; i++) line->chosen[i] = (int8_t)(i + first_on);
		round_the_middle(g, line->chosen, line->count);
	} else {
		Rng base = rng_make(o->seed * 43 + 3);
		const bool is_along = LOOKS[style].is_along, is_wide = o->m->w >= o->m->h;
		const int most = LOOKS[style].through[0] + (int)(d[MORE] * (LOOKS[style].through[1] - LOOKS[style].through[0] + 1));
		/* Every fourth line goes across the trunk, which leaves no side of the picture empty. */
		if (is_along && index % 4 != 3) line->count = along_trunk(g, index < 2 ? all : most, line->chosen);
		const bool on_trunk = line->count;
		const int lies = is_along ? (is_wide == on_trunk ? 0 : 6) + (int)js_round(d[TILT] * 2 - 1) * (on_trunk ? 0 : 2) :
			(int)(rng_next(&base) * 12) + index * 5 + (int)(d[TILT] * 2);
		const Vec way = way_by(lies);
		/* The one fewest lines go by comes first, so each has its two before any has many. */
		int first = 0;
		for (int i = 1; i < all; i++)
			if (g->served[i] < g->served[first]) first = i;
		if (!on_trunk) line->chosen[0] = (int8_t)first, line->count = 1;
		for (int k = 1; !is_along && k < most; k++) {
			int best = -1;
			double least = 0;
			for (int i = 0; i < all; i++) {
				bool fits = !memchr(line->chosen, i, (size_t)line->count);
				for (int j = 0; j < line->count && fits; j++) {
					const Vec to = from_to(g->spots[line->chosen[j]], g->spots[i]);
					fits = fabs(cross_of(way, to)) * 10 < fabs(dot_of(way, to)) * 8;
				}
				const Vec to = from_to(g->spots[first], g->spots[i]);
				const double score = fabs(dot_of(way, to)) + fabs(cross_of(way, to)) + g->served[i] * 24 * UNIT;
				if (fits && (best < 0 || score < least)) best = i, least = score;
			}
			if (best >= 0) line->chosen[line->count++] = (int8_t)best;
		}
		/* Lines that lie along each other go off to the same side at both ends, or all would cross. */
		const int start = bend_by(d[LEFT], on_trunk ? 4 : 2), end = on_trunk ? -start : bend_by(d[RIGHT], 2);
		line->way = way, line->out[0] = way_by(lies + 12 + start), line->out[1] = way_by(lies + end);
		for (int i = 0; i < 2; i++) line->inside[i] = d[STARTS_IN + i] < o->own->ends_inside ? d[START_AT + i] : -1;
	}
	for (int i = 0; i < line->count; i++) g->served[line->chosen[i]]++;
}

/* A hub with too few lines takes those that come nearest, whatever they were to go through. */
static void serve_all(Planning *g, Dealt *dealt) {
	const Rails *o = g->o;
	for (int i = 0; i < o->hub_count; i++)
		while (g->served[i] < (o->count < 2 ? o->count : 2)) {
			Dealt *nearest = NULL;
			double least = INFINITY;
			for (Dealt *line = dealt; line < dealt + o->count; line++) {
				if (line->is_loop || memchr(line->chosen, i, (size_t)line->count)) continue;
				double off = INFINITY;
				for (int k = 0; k < line->count; k++) off = fmin(off, fabs(cross_of(line->way, from_to(g->spots[line->chosen[k]], g->spots[i]))));
				if (off < least) nearest = line, least = off;
			}
			if (!nearest) break;
			nearest->chosen[nearest->count++] = (int8_t)i;
			g->served[i]++;
		}
}

void rails_plan(Rails *o) {
	const Metro *own = o->own;
	Arena *arena = o->m->arena;
	Planning g = {.o = o, .ends = arena_alloc(arena, (size_t)(o->count * 2 + 1) * sizeof(Node))};
	o->plans = arena_alloc(arena, (size_t)(own->line_count + o->count + 1) * sizeof *o->plans);
	double keys[MOST_METRO_HUBS][2] = {{0}};
	int8_t row[MOST_METRO_HUBS];
	for (int i = 0; i < o->hub_count; i++) {
		g.spots[i] = rail_units(o, o->hubs[i].at);
		keys[i][0] = o->m->w >= o->m->h ? g.spots[i].x : g.spots[i].y, row[i] = (int8_t)i;
	}
	sort_hubs(row, o->hub_count, keys);
	for (int i = 0; i < o->hub_count; i++) g.in_row[i] = row[i];
	for (int i = 0; i < own->line_count; i++) {
		const MetroLine *line = &own->lines[i];
		LinePlan *plan = &o->plans[o->plan_count];
		*plan = (LinePlan){.is_own = true, .ends_inside = {true, true}};
		for (int k = 0; k < line->hub_count; k++)
			for (int hub = 0; hub < o->hub_count; hub++)
				if (o->hubs[hub].ids >> line->hubs[k] & 1 && !memchr(plan->hubs, hub, (size_t)plan->hub_count)) plan->hubs[plan->hub_count++] = (int8_t)hub;
		if (plan->hub_count < 2) continue;
		strcpy(plan->id, line->id);
		for (int k = 0; k < plan->hub_count; k++) g.served[plan->hubs[k]]++;
		plan->is_loop = line->is_loop && plan->hub_count > 2;
		stop_by(&g, plan);
		o->plan_count++;
	}
	Dealt *dealt = arena_alloc(arena, (size_t)(o->count + 1) * sizeof *dealt);
	for (int i = 0; i < o->count; i++) deal_line(&g, &dealt[i], i);
	serve_all(&g, dealt);
	for (int i = 0; i < o->count; i++) {
		const Dealt *line = &dealt[i];
		LinePlan *plan = &o->plans[o->plan_count++];
		*plan = (LinePlan){.hub_count = line->count, .is_loop = line->is_loop};
		char *digit = plan->id + 1;
		plan->id[0] = 'l';
		for (int by = i + 1 > 99 ? 100 : i + 1 > 9 ? 10 : 1; by; by /= 10) *digit++ = (char)('0' + (i + 1) / by % 10);
		memcpy(plan->hubs, line->chosen, sizeof plan->hubs);
		if (line->is_loop) {
			stop_by(&g, plan);
			if (!i) plan->course = ring_course(o);
			continue;
		}
		for (int k = 0; k < o->hub_count; k++) keys[k][0] = dot_of(line->way, g.spots[k]);
		sort_hubs(plan->hubs, plan->hub_count, keys);
		const int before = g.end_count;
		with_ends(&g, plan, line->out, line->inside);
		if (goes_on(o, plan)) continue;
		g.end_count = before;
		with_ends(&g, plan, (Vec[]){{-line->way.x, -line->way.y}, line->way}, line->inside);
	}
}
