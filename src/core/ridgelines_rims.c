#include "ridgelines_parts.h"

/* The rims of Ridgelines: lines round the whole land, as round a slab cut out of it, and the slab's front. */

/* --- The slab --- */

/* As if the land were flat, so far out from it. */
typedef struct {
	Vec corners[4]; /* from the back left round to the front left */
	double middle, half, bow; /* how far its lines bow down half its width from the middle */
} Slab;

static Slab slab_of(const Drawing *d, double out) {
	const Land *land = d->land;
	const Ridgelines *r = &d->m->p->ridgelines;
	Slab slab = {.middle = (land->left + land->right) / 2, .half = (land->right - land->left) / 2, .bow = r->horizon_curve * d->m->h * 0.25};
	for (int i = 0; i < 4; i++) {
		bool front = i > 1, right = i == 1 || i == 2;
		double share = front ? 1 : r->back_width, wide = slab.half * share + out;
		slab.corners[i] = (Vec){slab.middle + (right ? wide : -wide), (front ? land->bottom + out : land->top - out) + slab.bow * share * share};
	}
	return slab;
}

/* Where the front's foot is, so far down under its two corners: seen from above it's a little narrower. */
static void find_feet(const Drawing *d, const Vec corners[4], double down, Vec feet[2]) {
	const Slab slab = slab_of(d, 0);
	double slant = slab.half * (1 - d->m->p->ridgelines.back_width) / fmax(slab.corners[3].y - slab.corners[0].y, 1);
	double inward = fmin(slant * 0.78 * down, slab.half * 0.9);
	feet[0] = (Vec){corners[3].x + inward, corners[3].y + down};
	feet[1] = (Vec){corners[2].x - inward, corners[2].y + down};
}

static Vec rounded(Vec at) { return (Vec){to_hundredth(at.x), to_hundredth(at.y)}; }

/* From one side to the other, bowed as the lines are. */
static Edge bowed(Vec from, Vec to, double bow) {
	double third = (to.x - from.x) / 3;
	return (Edge){.from = rounded(from), .to = rounded(to), .out = {third, -bow * (4.0 / 3)}, .into = {-third, -bow * (4.0 / 3)}, .curved = bow > 0};
}

/* As deep as the deepest rim on the land's own edge. */
void find_front(Drawing *d) {
	const Ridgelines *r = &d->m->p->ridgelines;
	double drop = 0;
	for (int i = 0; i < r->rim_count; i++)
		if (r->rims[i].offset == 0) drop = fmax(drop, r->rims[i].drop);
	if (drop == 0) return;
	const Slab slab = slab_of(d, 0);
	Vec feet[2];
	find_feet(d, slab.corners, drop * d->m->h, feet);
	d->front = (Front){true, bowed(slab.corners[2], slab.corners[3], slab.bow), bowed(feet[1], feet[0], slab.bow)};
}

/* A little darker than what lies on it. */
static void add_front(const Drawing *d) {
	Maker *m = d->m;
	const Edge *foot = &d->front.foot, over = d->front.top, top = {.from = over.to, .to = over.from, .out = over.into, .into = over.out, .curved = over.curved};
	Path path = {0};
	edge_path(m, &path, &top);
	path_add(m, &path, top.to);
	edge_path(m, &path, foot);
	path_add(m, &path, foot->to);
	Tint land = land_color(d->looks, &d->land->lines[d->land->count - 1], 0);
	add_outline(m, add_item(m, I_FILL, tint_color(tint_mix(land, d->looks->ground, 0.3))), &path);
}

/* --- The land's own edges --- */

static Vec end_of(const Drawing *d, const Ridge *line, double at) {
	int place = (int)fmin(floor(at), d->last - 1);
	return (Vec){place_x(&d->land->places, at), y_between(line->ys, d->last, place, at - place)};
}

/* From each line's ends to the next one's, and to the slab's corners. */
void find_sides(Drawing *d) {
	const Slab slab = slab_of(d, 0);
	const Vec *corners = slab.corners;
	for (int i = 0; i < d->land->count; i++) {
		const Ridge *line = &d->land->lines[i];
		bool last = i + 1 == d->land->count;
		Shown *shown = &d->shown[i];
		Vec left = end_of(d, line, line->span.from), right = end_of(d, line, line->span.to);
		if (i == 0) {
			shown->sides[shown->side_count++] = (Piece){corners[0], left};
			shown->sides[shown->side_count++] = (Piece){corners[1], right};
		}
		shown->sides[shown->side_count++] = (Piece){left, last ? corners[3] : end_of(d, line + 1, line[1].span.from)};
		shown->sides[shown->side_count++] = (Piece){right, last ? corners[2] : end_of(d, line + 1, line[1].span.to)};
	}
}

/* The edge at the back, as far as it's in sight: along the farthest line, and the next with it, since a line
 * that comes in at the back is flat there before it rises. */
static Edges find_back(const Drawing *d, bool hides) {
	Arena *arena = d->m->arena;
	const Ridge *line = d->land->lines, *next = d->land->count > 1 ? line + 1 : line;
	double *ys = arena_alloc(arena, ((size_t)d->last + 1) * sizeof(double));
	for (int i = 0; i <= d->last; i++) ys[i] = fmin(line->ys[i], next->ys[i]);
	Stretch *stretches = arena_alloc(arena, ((size_t)d->last + 1) * sizeof(Stretch));
	int count = 0, first = (int)ceil(line->span.from), last = (int)floor(line->span.to);
	double from = -1;
	for (int i = first; i <= last; i++) {
		bool seen = !hides || ys[i] <= d->skyline[i * FINER] + 0.4;
		if (seen && from < 0) from = i == first ? line->span.from : i;
		if (from < 0 || (seen && i < last)) continue;
		double to = seen ? line->span.to : i - 1;
		if (to - from > 1) stretches[count++] = (Stretch){from, to};
		from = -1;
	}
	Edges edges = {0};
	add_curves(d, ys, join_runs(arena, ys, d->last, d->land->places.step * 0.05, LONGEST_CURVE), stretches, count, &edges);
	return edges;
}

/* --- A rim --- */

#define SAME_PLACE 0.02 /* what ends this near to each other ends in one place */

static double apart(Vec a, Vec b) { return hypot(a.x - b.x, a.y - b.y); }

/* The first end there is of a rim at a place, or one of its own. */
static Vec end_at(const Edges *edges, Vec at) {
	for (int i = 0; i < edges->count; i++) {
		if (apart(edges->v[i].from, at) < SAME_PLACE) return edges->v[i].from;
		if (apart(edges->v[i].to, at) < SAME_PLACE) return edges->v[i].to;
	}
	return rounded(at);
}

static void join(Arena *arena, Edges *edges, Edge edge) {
	if (apart(edge.from, edge.to) <= SAME_PLACE) return;
	const Vec to = edge.to;
	edge.from = edge.to = end_at(edges, edge.from);
	edge.starts = !edges->count || apart(edges->v[edges->count - 1].to, edge.from) > 0;
	edges_add(arena, edges, edge);
	edges->v[edges->count - 1].to = end_at(edges, to);
}

static void join_straight(Arena *arena, Edges *edges, Vec from, Vec to) { join(arena, edges, (Edge){.from = from, .to = to}); }

/* How far down the slab's lines are bowed so far from its middle. */
static double bow_at(const Slab *slab, double off) { return slab->bow * (off / slab->half) * (off / slab->half); }

/* An edge of the slab from side to side, bowed as the lines are, over a stretch of its way. */
static void join_across(Arena *arena, Edges *edges, const Slab *slab, Vec a, Vec b, double from, double to) {
	double start = mixed(a.x, b.x, from) - slab->middle, end = mixed(a.x, b.x, to) - slab->middle, half = slab->half;
	double flat = a.y - bow_at(slab, a.x - slab->middle), bend = slab->bow / (half * half), third = (end - start) / 3;
	join(arena, edges, (Edge){.from = {slab->middle + start, flat + bow_at(slab, start)}, .to = {slab->middle + end, flat + bow_at(slab, end)},
		.out = {to_hundredth(third), to_hundredth(2 * bend * start * third)}, .into = {to_hundredth(-third), to_hundredth(-2 * bend * end * third)},
		.curved = slab->bow > 0});
}

/* Pieces that go on from each other in a straight line made one, in place: how many are left. */
static int straightened(Piece *pieces, int count) {
	int made = 0;
	for (int k = 0; k < count; k++) {
		const Piece piece = pieces[k];
		int i = 0;
		while (i < made && apart(pieces[i].to, piece.from) >= SAME_PLACE) i++;
		if (i < made) {
			Vec start = pieces[i].from, end = pieces[i].to, way = {piece.to.x - start.x, piece.to.y - start.y};
			double off = fabs((end.x - start.x) * way.y - (end.y - start.y) * way.x), length = hypot(way.x, way.y);
			if (off / (length == 0 ? 1 : length) < 0.15) {
				pieces[i].to = piece.to;
				continue;
			}
		}
		pieces[made++] = piece;
	}
	return made;
}

/* The land's sides, but for scraps of them in sight between two hills, that would only be dots. */
static void join_sides(const Drawing *d, Edges *edges, double least) {
	Arena *arena = d->m->arena;
	int count = 0, chains = 0;
	Piece *pieces = arena_alloc(arena, (size_t)d->land->count * 4 * sizeof(Piece));
	for (int i = 0; i < d->land->count; i++)
		for (int k = 0; k < d->shown[i].side_count; k++) pieces[count++] = d->shown[i].sides[k];
	count = straightened(pieces, count);
	/* Those that go on from each other are together: which each is in, and where each chain ends by now. */
	int *in = arena_alloc(arena, ((size_t)count + 1) * sizeof(int));
	Vec *ends = arena_alloc(arena, ((size_t)count + 1) * sizeof(Vec));
	double *lengths = arena_alloc(arena, ((size_t)count + 1) * sizeof(double));
	for (int i = 0; i < count; i++) {
		int at = 0;
		while (at < chains && apart(ends[at], pieces[i].from) >= SAME_PLACE) at++;
		if (at == chains) lengths[chains++] = 0;
		in[i] = at;
		ends[at] = pieces[i].to;
		lengths[at] += apart(pieces[i].from, pieces[i].to);
	}
	for (int at = 0; at < chains; at++)
		for (int i = 0; i < count && lengths[at] > least; i++)
			if (in[i] == at) join_straight(arena, edges, pieces[i].from, pieces[i].to);
}

/* The back of a rim that's out from the land, where no land stands before it. */
static void join_back(const Drawing *d, Edges *edges, const Slab *slab, bool hides) {
	enum { CHECKS = 512 };
	const Places *places = &d->land->places;
	Vec left = slab->corners[0], right = slab->corners[1];
	double from = -1;
	for (int i = 0; i <= CHECKS; i++) {
		double share = (double)i / CHECKS, x = mixed(left.x, right.x, share);
		double y = left.y - bow_at(slab, left.x - slab->middle) + bow_at(slab, x - slab->middle);
		double place = js_round((x - places->xs[0]) / places->step);
		bool hidden = hides && place >= 0 && place <= d->last && d->skyline[(int)place * FINER] < y - 0.8;
		if (!hidden && from < 0) from = share;
		if (from < 0 || (!hidden && i < CHECKS)) continue;
		join_across(d->m->arena, edges, slab, left, right, from, hidden ? (double)(i - 1) / CHECKS : 1);
		from = -1;
	}
}

/* Without what the land in front of it hides. */
static Edges rim_edges(const Drawing *d, const Rim *rim, const Edges *back, bool hides) {
	const Maker *m = d->m;
	Arena *arena = m->arena;
	const Slab slab = slab_of(d, rim->offset * fmin(m->w, m->h));
	const Vec *corners = slab.corners;
	Edges edges = {0};
	if (rim->offset > 0) {
		join_back(d, &edges, &slab, hides);
		join_straight(arena, &edges, corners[1], corners[2]);
		join_straight(arena, &edges, corners[3], corners[0]);
	} else {
		for (int i = 0; i < back->count; i++) join(arena, &edges, back->v[i]);
		join_sides(d, &edges, m->p->line_width * rim->width * 4);
	}
	join_across(arena, &edges, &slab, corners[3], corners[2], 0, 1);
	if (rim->drop > 0) {
		Vec feet[2];
		find_feet(d, corners, rim->drop * m->h, feet);
		join_straight(arena, &edges, corners[3], feet[0]);
		join_straight(arena, &edges, corners[2], feet[1]);
		join_across(arena, &edges, &slab, feet[0], feet[1], 0, 1);
	}
	return edges;
}

void add_rims(const Drawing *d, bool hides) {
	Maker *m = d->m;
	const Pattern *p = m->p;
	const Ridgelines *r = &p->ridgelines;
	if (d->front.has) add_front(d);
	if (!r->rim_count) return;
	const Edges back = find_back(d, hides);
	bool glows = r->glow_strength > 0 && r->glow_reach > 0;
	for (int i = 0; i < r->rim_count; i++) {
		const Rim *rim = &r->rims[i];
		const Edges edges = rim_edges(d, rim, &back, hides);
		if (glows) {
			Layer *layer = add_layer(m);
			layer->glow_radius = r->glow_reach;
			layer->glow_strength = r->glow_strength;
		}
		Item *item = add_item(m, I_LINE, see_through(own_line(p, mark_ramp(p, rim->tone)), rim->opacity));
		item->width = to_hundredth(p->line_width * (1 + r->width_growth) * rim->width);
		item->cap = CAP_ROUND;
		edges_chains(m, item, &edges, false);
		if (glows) end_layer(m);
	}
}
