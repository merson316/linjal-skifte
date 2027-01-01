#include <stdlib.h>
#include <string.h>

#include "metro_parts.h"

/* The way each line of a Metro takes from stop to stop: the cheapest there is, in whole numbers, as Linjal's metroRoutes.ts. */

/* The most places looked at for all lines together, how much of that one search may take, and how much is kept for the lines still to come. */
enum { MOST_WORK = 700000, MOST_OF_ONE = MOST_WORK / 10 };
#define KEPT_SHARE 0.6
/* What things cost, where a step along a row is 10. */
enum { COST_TURN = 8, COST_STRAIGHTNESS = 40, COST_OUTSIDE = 60, COST_EDGE = 14, COST_PARTING = 34, COST_CROSSING = 5, COST_NEAR_HUB = 30, COST_PAST_HUB = 60, COST_PAST_END = 150,
	COST_SHORT_RUN = 14, COST_BESIDE_LOOP = 12 };
/* How many steps a line goes on before it may turn again, and how many it had better. */
enum { LEAST_RUN = 3, GOOD_RUN = 6, RUNS = GOOD_RUN + 1 };

typedef struct {
	uint32_t whose; /* the hubs of the line, a bit for each, and whether someone made it */
	int goal;       /* or -1 for what steps cost */
	const int *v;
} Known;

typedef struct {
	Rails *o;
	uint8_t *lines, *on_loop;                       /* of each track, which is a place and one of half the ways from it */
	uint8_t *used, *near_hub, *end_of_line, *ground; /* of each place */
	int8_t *hub_at;
	uint32_t *marks, mark; /* places that have been seen, by the last number given out */
	Arena *kept, *scratch; /* what's known since the last line was laid, and what's used over and over */
	Known *known;
	int known_count, known_room;
	uint64_t *heap; /* what it costs, and then the state */
	int heap_count, heap_room;
	int *cost, *from, *seen, state_room, searches;
	int step_costs[8], shared_costs[8], turn_cost, work;
	double stops_at; /* where the line in hand has had all the work it may */
} Routing;

/* --- The least first, and of two alike the lower state --- */

static void heap_put(Routing *g, int cost, int state) {
	if (g->heap_count == g->heap_room) {
		uint64_t *grown = arena_alloc(g->scratch, (size_t)(g->heap_room = g->heap_room ? g->heap_room * 2 : 4096) * sizeof *grown);
		if (g->heap_count) memcpy(grown, g->heap, (size_t)g->heap_count * sizeof *grown);
		g->heap = grown;
	}
	const uint64_t one = (uint64_t)(uint32_t)cost << 32 | (uint32_t)state;
	int i = g->heap_count++;
	for (; i > 0 && one < g->heap[(i - 1) / 2]; i = (i - 1) / 2) g->heap[i] = g->heap[(i - 1) / 2];
	g->heap[i] = one;
}

static bool heap_take(Routing *g, int *cost, int *state) {
	if (!g->heap_count) return false;
	const uint64_t least = g->heap[0], last = g->heap[--g->heap_count];
	int i = 0;
	for (int down = 1; down < g->heap_count; down = i * 2 + 1) {
		down += down + 1 < g->heap_count && g->heap[down + 1] < g->heap[down];
		if (last <= g->heap[down]) break;
		g->heap[i] = g->heap[down], i = down;
	}
	g->heap[i] = last;
	*cost = (int)(least >> 32), *state = (int)(uint32_t)least;
	return true;
}

/* --- What steps cost --- */

static bool is_there(const Rails *o, int c, int r) { return c >= 0 && r >= 0 && c < o->columns && r < o->rows; }

static int track_of(const Rails *o, int from, int to, int way) { return (way < o->half ? from : to) * o->half + way % o->half; }

/* Whether another track lies right beside this one, where a bundle has no room. */
static bool is_crowded(const Routing *g, int c, int r, int way) {
	const Rails *o = g->o;
	const int x = o->lattice->steps[way][0], y = o->lattice->steps[way][1];
	for (int i = 0; i < 4; i++) {
		int dx, dy;
		if (o->ways == 6) {
			const int8_t *step = o->lattice->steps[(way + i + 1 + i / 2) % 6];
			dx = step[0], dy = step[1];
		} else if (o->ways == 8 && x && y) dx = i % 2 ? 0 : i ? -x : x, dy = i % 2 ? i > 1 ? -y : y : 0;
		else dx = i % 2 ? -y : y, dy = i % 2 ? -x : x;
		const int fc = c + dx, fr = r + dy, tc = fc + x, tr = fr + y;
		if (is_there(o, fc, fr) && is_there(o, tc, tr) && g->lines[track_of(o, fr * o->columns + fc, tr * o->columns + tc, way)]) return true;
	}
	return false;
}

/* What each step costs whatever came before it, by its place and way, or -1 where there's none. */
static void cost_steps(const Routing *g, uint32_t mine, bool is_own, int *costs) {
	const Rails *o = g->o;
	for (int at = 0; at < o->many; at++)
		for (int way = 0; way < o->ways; way++) {
			const int c = at % o->columns, r = at / o->columns, tc = c + o->lattice->steps[way][0], tr = r + o->lattice->steps[way][1];
			int *cost = &costs[at * o->ways + way];
			*cost = -1;
			if (!is_there(o, tc, tr)) continue;
			const int to = tr * o->columns + tc, track = track_of(o, at, to, way), hub = g->hub_at[to];
			const bool is_shared = g->lines[track], is_others = hub >= 0 && !(mine >> hub & 1);
			if (g->lines[track] >= o->own->most_together || (is_own && is_others) || (!is_shared && is_crowded(g, c, r, way))) continue;
			*cost = (is_shared ? g->shared_costs[way] : g->step_costs[way]) + g->on_loop[track] * COST_BESIDE_LOOP + (is_others && !is_shared ? COST_PAST_HUB : 0) +
				g->ground[to] + g->end_of_line[to] * COST_PAST_END + (!is_shared && g->used[to] && hub < 0 ? COST_CROSSING : 0);
		}
}

/* The least it costs from every place to one of them, turns left out, or -1 where there's no way. */
static void cost_to(Routing *g, int goal, const int *costs, int *least) {
	const Rails *o = g->o;
	memset(least, -1, (size_t)o->many * sizeof *least);
	g->heap_count = 0, least[goal] = 0;
	heap_put(g, 0, goal);
	for (int cost, to; heap_take(g, &cost, &to);) {
		if (cost > least[to]) continue;
		for (int way = 0; way < o->ways; way++) {
			const int c = to % o->columns - o->lattice->steps[way][0], r = to / o->columns - o->lattice->steps[way][1], from = r * o->columns + c;
			if (!is_there(o, c, r) || costs[from * o->ways + way] < 0) continue;
			const int total = cost + costs[from * o->ways + way];
			if (least[from] >= 0 && total >= least[from]) continue;
			least[from] = total;
			heap_put(g, total, from);
		}
	}
}

/* Worked out once for each line, as several searches ask for it. */
static const int *known_for(Routing *g, uint32_t whose, int goal) {
	const Rails *o = g->o;
	for (int i = 0; i < g->known_count; i++)
		if (g->known[i].whose == whose && g->known[i].goal == goal) return g->known[i].v;
	int *made = arena_alloc(g->kept, (size_t)o->many * (goal < 0 ? (size_t)o->ways : 1) * sizeof *made);
	if (goal < 0) cost_steps(g, whose, whose >> 31, made);
	else cost_to(g, goal, known_for(g, whose, -1), made);
	if (g->known_count == g->known_room) {
		Known *grown = arena_alloc(g->scratch, (size_t)(g->known_room = g->known_room ? g->known_room * 2 : 64) * sizeof *grown);
		if (g->known_count) memcpy(grown, g->known, (size_t)g->known_count * sizeof *grown);
		g->known = grown;
	}
	g->known[g->known_count++] = (Known){whose, goal, made};
	g->work += o->many >> 2;
	if (g->work > MOST_WORK) g->work = MOST_WORK;
	return made;
}

/* --- One search --- */

static bool is_once(Routing *g, const Node *places, int count) {
	g->mark++;
	for (int i = 0; i < count; i++) {
		uint32_t *mark = &g->marks[rail_index(g->o, places[i])];
		if (*mark == g->mark) return false;
		*mark = g->mark;
	}
	return true;
}

/* The way from stop to stop, each as an index. None if there's no way, or it has had all the work it may. */
static Nodes search(Routing *g, const Node *stops, int stop_count, const LinePlan *plan, int turned) {
	const Rails *o = g->o;
	Nodes best = {0};
	int best_total = 0;
	if (g->work >= g->stops_at) return best;
	const double stops_at = fmin(g->work + MOST_OF_ONE, g->stops_at);
	const int legs = stop_count - 1, ways = o->ways, many = o->many;
	uint32_t whose = (uint32_t)plan->is_own << 31;
	for (int i = 0; i < plan->hub_count; i++) whose |= 1u << plan->hubs[i];
	const int *const costs = known_for(g, whose, -1), *to_stop[MOST_METRO_HUBS + MOST_ENDS];
	int left[MOST_METRO_HUBS + MOST_ENDS] = {0}, goal[MOST_METRO_HUBS + MOST_ENDS];
	for (int i = 0; i <= legs; i++) goal[i] = rail_index(o, stops[i]);
	for (int i = 0; i < legs; i++) to_stop[i] = known_for(g, whose, goal[i + 1]);
	for (int i = legs - 1; i >= 0; i--) {
		if (to_stop[i][goal[i]] < 0) return best;
		left[i] = left[i + 1] + to_stop[i][goal[i]];
	}
	const int size = legs * many * ways * RUNS;
	if (g->state_room < size) {
		/* Kept from one search to the next, since clearing them takes longer than most searches. */
		g->cost = arena_alloc(g->scratch, (size_t)size * 3 * sizeof(int));
		g->from = g->cost + size, g->seen = g->from + size, g->state_room = size;
	}
	/* A state is new to this search until it's marked with its number, and done one past that. */
	const int is_new = g->searches++ * 2 + 1, is_done = is_new + 1;
	int *const cost = g->cost, *const from = g->from, *const seen = g->seen;
	int set_off = 0;
	g->heap_count = 0;
	if (plan->is_loop) {
		const Vec before = rail_units(o, stops[legs - 1]), after = rail_units(o, stops[1]);
		set_off = around(step_towards(o->lattice, (Vec){after.x - before.x, after.y - before.y}) + turned, ways);
	}
	for (int way = plan->is_loop ? set_off : 0; way < (plan->is_loop ? set_off + 1 : ways); way++) {
		/* A line that begins here goes on straight for a while first, or its end would be a hook. */
		const int state = (goal[0] * ways + way) * RUNS + (plan->ends_inside[0] && !plan->is_loop ? 0 : GOOD_RUN);
		cost[state] = 0, from[state] = -1, seen[state] = is_new;
		heap_put(g, left[0], state);
	}
	for (int at_least, state; heap_take(g, &at_least, &state);) {
		if (best.n && at_least >= best_total) return best;
		if (seen[state] == is_done) continue;
		if (g->work >= stops_at) return best;
		g->work++;
		seen[state] = is_done;
		const int run = state % RUNS, way = state / RUNS % ways, at = state / (RUNS * ways) % many, leg = state / (RUNS * ways * many), c = at % o->columns, r = at / o->columns;
		for (int i = 0; i < (run >= LEAST_RUN ? 3 : 1); i++) {
			const int next = (way + (i == 2 ? ways - 1 : i)) % ways, step = costs[at * ways + next];
			if (step < 0) continue;
			const int to = (r + o->lattice->steps[next][1]) * o->columns + c + o->lattice->steps[next][0];
			const bool is_shared = g->lines[track_of(o, at, to, next)], is_at_stop = to == goal[leg + 1], is_end = is_at_stop && leg == legs - 1;
			/* A loop comes back the way it set out, so its last bend is as round as the rest. */
			if (is_end && plan->is_loop && next != set_off) continue;
			if (is_end && !plan->is_loop && plan->ends_inside[1] && (i ? 1 : run + 1) < LEAST_RUN) continue;
			/* Joining others or leaving them is best done where there's a hub. */
			const int bc = c - o->lattice->steps[way][0], br = r - o->lattice->steps[way][1];
			const bool is_parting = g->hub_at[at] < 0 && is_there(o, bc, br) && !g->lines[track_of(o, br * o->columns + bc, at, way)] == is_shared;
			const int total = cost[state] + step + (i ? g->turn_cost + (GOOD_RUN - run) * COST_SHORT_RUN + g->ground[at] * 2 : 0) +
				(is_parting ? COST_PARTING * (1 + g->near_hub[at]) : 0) + (g->near_hub[to] && !is_at_stop && at != goal[leg] ? COST_NEAR_HUB : 0);
			if (is_end) {
				if (best.n && total >= best_total) continue;
				int count = 1;
				for (int back = state; back >= 0; back = from[back]) count++;
				Nodes found = {arena_alloc(o->m->arena, (size_t)count * sizeof(Node)), count};
				found.v[--count] = rail_node(o, to);
				for (int back = state; back >= 0; back = from[back]) found.v[--count] = rail_node(o, back / (RUNS * ways) % many);
				if (is_once(g, found.v, found.n - plan->is_loop)) best = found, best_total = total;
				continue;
			}
			const int on = leg + is_at_stop, then = ((on * many + to) * ways + next) * RUNS + (i ? 1 : run < GOOD_RUN ? run + 1 : GOOD_RUN), least = to_stop[on][to];
			if (least < 0 || !(seen[then] < is_new || (seen[then] == is_new && total < cost[then]))) continue;
			seen[then] = is_new, cost[then] = total, from[then] = state;
			heap_put(g, total + least + left[on + 1], then);
		}
	}
	return best;
}

/* --- What's done with a way --- */

static int track_by(const Rails *o, Nodes line, int step) {
	return track_of(o, rail_index(o, line.v[step]), rail_index(o, line.v[step + 1]), rail_way(o, line.v[step], line.v[step + 1]));
}

static bool has_room(const Routing *g, Nodes line) {
	for (int i = 0; i < line.n - 1; i++)
		if (g->lines[track_by(g->o, line, i)] >= g->o->own->most_together) return false;
	return true;
}

static int place_in(Nodes line, Node at, int from) {
	for (int i = from; i < line.n; i++)
		if (line.v[i].c == at.c && line.v[i].r == at.r) return i;
	return -1;
}

/* The same way, but staying with a line it would leave and join again. */
static Nodes staying_with(Routing *g, Nodes places, const LinePlan *plan, Nodes other) {
	const Rails *o = g->o;
	int first = -1, last = -1, shared = 0;
	g->mark++;
	for (int i = 0; i < places.n; i++) g->marks[rail_index(o, places.v[i])] = g->mark;
	for (int i = 0; i < places.n - 1; i++) {
		const int track = track_by(o, places, i);
		bool is_shared = false;
		for (int k = 0; k < other.n - 1 && !is_shared; k++)
			is_shared = g->marks[rail_index(o, other.v[k])] == g->mark && g->marks[rail_index(o, other.v[k + 1])] == g->mark && track_by(o, other, k) == track;
		if (!is_shared) continue;
		if (first < 0) first = i;
		last = i, shared++;
	}
	if (first < 0 || shared == last - first + 1) return places;
	const int from = place_in(other, places.v[first], 0), to = place_in(other, places.v[last + 1], 0), way = from < to ? 1 : -1;
	const int between_them = abs(to - from) + 1;
	Nodes made = {arena_alloc(o->m->arena, (size_t)(places.n + between_them) * sizeof(Node)), 0};
	for (int i = 0; i < first; i++) made.v[made.n++] = places.v[i];
	for (int i = 0; i < between_them; i++) made.v[made.n++] = other.v[from + i * way];
	for (int i = last + 2; i < places.n; i++) made.v[made.n++] = places.v[i];
	int before = -1;
	for (int i = 1; i < made.n - 1; i++) {
		const int by = around(rail_way(o, made.v[i], made.v[i + 1]) - rail_way(o, made.v[i - 1], made.v[i]), o->ways);
		if (!by) continue;
		if ((by != 1 && by != o->ways - 1) || (before >= 0 ? i - before < LEAST_RUN : plan->ends_inside[0] && i < LEAST_RUN)) return places;
		before = i;
	}
	if (before >= 0 && plan->ends_inside[1] && made.n - 1 - before < LEAST_RUN) return places;
	for (int i = 0; i < plan->stop_count; i++)
		if (place_in(made, plan->stops[i], 0) < 0) return places;
	return is_once(g, made.v, made.n) && has_room(g, made) ? made : places;
}

/* Whether a line may end here: with no other line on it or right beside it. */
static bool is_open(const Routing *g, Node at) {
	const Rails *o = g->o;
	bool open = !g->used[rail_index(o, at)];
	for (int i = 0; i < o->ways && open; i++) {
		const int c = at.c + o->lattice->steps[i][0], r = at.r + o->lattice->steps[i][1];
		open = !is_there(o, c, r) || !g->used[r * o->columns + c];
	}
	return open;
}

/* Its ends go out of the picture where other lines are in the way of them. */
static void open_ends(const Routing *g, LinePlan *plan, bool is_all_out) {
	const Rails *o = g->o;
	if (plan->is_loop || plan->is_own) return;
	for (int side = 0; side < 2; side++) {
		const int end = side ? plan->stop_count - 1 : 0, before = side ? end - 1 : 1;
		if (!plan->ends_inside[side] || (!is_all_out && is_open(g, plan->stops[end]))) continue;
		const Vec from = rail_units(o, plan->stops[before]), to = rail_units(o, plan->stops[end]);
		Node out = plan->stops[end];
		for (int by = 2; by < o->columns + o->rows && rail_inside(o, out, 0); by++)
			out = rail_of_units(o, (Vec){from.x + js_round((to.x - from.x) * by / 2), from.y + js_round((to.y - from.y) * by / 2)});
		plan->stops[end] = out, plan->ends_inside[side] = false;
	}
}

/* Whether a way is hardly longer than it has to be, between any two stops: or the line looks lost. */
static bool is_direct(const Rails *o, Nodes places, const Node *stops, int count) {
	int gone = 0;
	for (int i = 1; i < count && places.n; i++) {
		const int at = place_in(places, stops[i], gone + 1);
		if (!(at - gone <= rails_between(o, stops[i - 1], stops[i]) * 1.35 + 3)) return false;
		gone = at;
	}
	return places.n;
}

static int bends_of(const Rails *o, Nodes line) {
	int bends = 0;
	for (int i = 2; i < line.n; i++) bends += rail_way(o, line.v[i - 2], line.v[i - 1]) != rail_way(o, line.v[i - 1], line.v[i]);
	return bends;
}

/* Without some of its hubs: only those from one on. */
static LinePlan with_hubs(const LinePlan *plan, int from, int many) {
	LinePlan left = *plan;
	left.hub_count = many, left.stop_count = 0;
	memcpy(left.hubs, plan->hubs + from, (size_t)many);
	for (int i = 0; i < plan->stop_count; i++) {
		if (plan->hub_of[i] >= 0 && !memchr(left.hubs, plan->hub_of[i], (size_t)many)) continue;
		left.hub_of[left.stop_count] = plan->hub_of[i], left.stops[left.stop_count++] = plan->stops[i];
	}
	return left;
}

static Nodes find_way(Routing *g, LinePlan *kept) {
	const Rails *o = g->o;
	const LinePlan plan = *kept;
	Node whole[MOST_METRO_HUBS + MOST_ENDS + 1];
	int count = plan.stop_count;
	memcpy(whole, plan.stops, sizeof plan.stops);
	if (plan.is_loop) whole[count++] = plan.stops[0];
	Nodes found = {0};
	if (count < 2) return found;
	if (plan.course.n && has_room(g, plan.course)) found = plan.course;
	else
		/* Which way a loop sets out is a guess, so the roundest of those beside it is taken. */
		for (int i = 0; i < (plan.is_loop ? 3 : 1); i++) {
			const Nodes one = search(g, whole, count, &plan, i == 2 ? -1 : i);
			if (one.n && (!found.n || bends_of(o, one) < bends_of(o, found))) found = one;
		}
	if (plan.is_own || is_direct(o, found, whole, count)) return found;
	if (plan.is_loop) {
		/* Without one of its hubs there may be a ring where there's none through them all. */
		for (int out = 0; !found.n && out < plan.hub_count && plan.hub_count > 3; out++) {
			int left = 0;
			LinePlan less = plan;
			for (int i = 0; i < plan.stop_count; i++)
				if (i != out) less.hubs[left] = plan.hubs[i], less.stops[left++] = plan.stops[i];
			memcpy(whole, less.stops, sizeof less.stops);
			whole[left] = whole[0];
			found = search(g, whole, left + 1, &plan, 0);
			less.stop_count = less.hub_count = left;
			if (found.n) *kept = less;
		}
		return found;
	}
	/* With less to go through there may be a way, and a shorter one. */
	for (int many = plan.hub_count - 1; many > 0; many--)
		for (int from = 0; from <= plan.hub_count - many; from++) {
			const LinePlan less = with_hubs(&plan, from, many);
			if (less.stop_count < 2) continue;
			found = search(g, less.stops, less.stop_count, &less, 0);
			if (!is_direct(o, found, less.stops, less.stop_count)) continue;
			*kept = less;
			return found;
		}
	/* Where its ends are in the way of it, they go off the picture. */
	open_ends(g, kept, true);
	return search(g, kept->stops, kept->stop_count, kept, 0);
}

void rails_route(Rails *o) {
	Arena *arena = o->m->arena;
	const size_t many = (size_t)o->many, tracks = many * (size_t)o->half;
	Routing g = {.o = o, .kept = arena_new(), .scratch = arena_new()};
	g.lines = arena_alloc(g.scratch, tracks), g.on_loop = arena_alloc(g.scratch, tracks);
	g.used = arena_alloc(g.scratch, many), g.near_hub = arena_alloc(g.scratch, many), g.end_of_line = arena_alloc(g.scratch, many), g.ground = arena_alloc(g.scratch, many);
	g.hub_at = arena_alloc(g.scratch, many), g.marks = arena_alloc(g.scratch, many * sizeof *g.marks);
	memset(g.hub_at, -1, many);
	for (int i = 0; i < o->hub_count; i++) {
		const Node at = o->hubs[i].at;
		g.hub_at[rail_index(o, at)] = (int8_t)i;
		for (int k = 0; k < o->ways; k++) {
			const Node by = {at.c + o->lattice->steps[k][0], at.r + o->lattice->steps[k][1]};
			if (is_there(o, by.c, by.r)) g.near_hub[rail_index(o, by)] = 1;
		}
	}
	for (int i = 0; i < o->many; i++) g.ground[i] = rail_inside(o, rail_node(o, i), 1) ? 0 : rail_inside(o, rail_node(o, i), 0) ? COST_EDGE : COST_OUTSIDE;
	for (int i = 0; i < o->ways; i++) {
		g.step_costs[i] = o->ways == 8 && i % 2 ? 14 : 10;
		g.shared_costs[i] = (int)ceil(g.step_costs[i] * (100 - js_round(o->own->togetherness * 60)) / 100);
	}
	/* On a square lattice every turn is a whole corner, and a few of those are a staircase. */
	g.turn_cost = (COST_TURN + (int)js_round(o->own->straightness * COST_STRAIGHTNESS)) * (o->ways == 4 ? 2 : 1);

	o->lines = arena_alloc(arena, (size_t)(o->plan_count + 1) * sizeof *o->lines);
	for (int i = 0; i < o->plan_count; i++) {
		g.stops_at = MOST_WORK * (1 - (double)(o->plan_count - 1 - i) / o->plan_count * KEPT_SHARE);
		LinePlan plan = o->plans[i];
		open_ends(&g, &plan, false);
		Nodes found = find_way(&g, &plan);
		if (!found.n) continue;
		for (int k = 0; k < o->line_count && !plan.is_loop && !plan.is_own; k++)
			if (!o->lines[k].plan.is_loop) found = staying_with(&g, found, &plan, o->lines[k].places);
		if (!plan.is_loop) {
			/* Up to the first place past the edge, where it leaves, or it may run on along the edge. */
			int first = 0, last = found.n - 1;
			while (first < found.n && !rail_inside(o, found.v[first], 0)) first++;
			while (last > 0 && !rail_inside(o, found.v[last], 0)) last--;
			if (first < found.n) {
				const int from = plan.ends_inside[0] || !first ? 0 : first - 1, to = plan.ends_inside[1] || last + 2 > found.n ? found.n : last + 2;
				found = (Nodes){found.v + from, to - from};
			}
			g.end_of_line[rail_index(o, found.v[0])] = rail_inside(o, found.v[0], 0);
			g.end_of_line[rail_index(o, found.v[found.n - 1])] = rail_inside(o, found.v[found.n - 1], 0);
		}
		for (int k = 0; k < found.n; k++) g.used[rail_index(o, found.v[k])] = 1;
		for (int k = 0; k < found.n - 1; k++) {
			const int track = track_by(o, found, k);
			g.lines[track]++;
			if (plan.is_loop) g.on_loop[track] = 1;
		}
		g.known_count = 0;
		arena_free(g.kept);
		g.kept = arena_new();
		o->lines[o->line_count++] = (Running){.plan = plan, .places = found};
	}
	arena_free(g.kept);
	arena_free(g.scratch);
}
