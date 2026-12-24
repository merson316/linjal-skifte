#include "ridgelines_parts.h"

#include <string.h>

/* Ridgelines: a land seen from the side, drawn in level lines one in front of the other, each rising
 * where the land does and hiding what's behind it. */

#define PIECE_CHECKS 6 /* in how many places a crossing piece is asked whether nearer land hides it */
#define MOST_INK 0.6 /* how much of the room to the next line one can take, where the land is flat */
#define MIST_STEPS 24
#define STOP_TOLERANCE 3 /* how far off a colour may be without a stop, in steps of 255 */

/* --- Sides, and what they make --- */

void edges_add(Arena *arena, Edges *edges, Edge edge) {
	if (edges->count == edges->room) {
		int room = edges->room ? edges->room * 2 : 16;
		Edge *grown = arena_alloc(arena, (size_t)room * sizeof(Edge));
		if (edges->count) memcpy(grown, edges->v, (size_t)edges->count * sizeof(Edge));
		edges->v = grown;
		edges->room = room;
	}
	edges->v[edges->count++] = edge;
}

Extent extent_with(Extent extent, Vec at) {
	return (Extent){fmin(extent.left, at.x), fmin(extent.top, at.y), fmax(extent.right, at.x), fmax(extent.bottom, at.y)};
}

Extent edges_extent(const Edges *edges) {
	Extent extent = {INFINITY, INFINITY, -INFINITY, -INFINITY};
	for (int i = 0; i < edges->count; i++) {
		const Edge *edge = &edges->v[i];
		extent = extent_with(extent_with(extent, edge->from), edge->to);
		if (!edge->curved) continue;
		extent = extent_with(extent, (Vec){edge->from.x + edge->out.x / 1.5, edge->from.y + edge->out.y / 1.5});
		extent = extent_with(extent, (Vec){edge->to.x + edge->into.x / 1.5, edge->to.y + edge->into.y / 1.5});
	}
	return extent;
}

void edge_path(Maker *m, Path *path, const Edge *edge) {
	if (!edge->curved) {
		path_add(m, path, edge->from);
		return;
	}
	path_curve(m, path, edge->from, (Vec){edge->from.x + edge->out.x, edge->from.y + edge->out.y},
		(Vec){edge->to.x + edge->into.x, edge->to.y + edge->into.y}, edge->to);
}

void edges_chains(Maker *m, Item *item, const Edges *edges, bool closed) {
	int count = 0, *lengths = arena_alloc(m->arena, ((size_t)edges->count + 1) * sizeof(int));
	Path path = {0};
	for (int i = 0; i < edges->count; i++) {
		int before = path.n;
		if (i == 0 || edges->v[i].starts) count++;
		edge_path(m, &path, &edges->v[i]);
		if (!closed && (i + 1 == edges->count || edges->v[i + 1].starts)) path_add(m, &path, edges->v[i].to);
		lengths[count - 1] += path.n - before;
	}
	Chain *chains = arena_alloc(m->arena, ((size_t)count + 1) * sizeof(Chain));
	for (int i = 0, at = 0; i < count; at += lengths[i++]) chains[i] = (Chain){path.p + at, lengths[i], closed};
	item->chains = chains;
	item->chain_count = count;
}

/* --- Where a line lies between its places: a smooth curve through all of them --- */

/* How it leans at one of them: down for each place across. */
static double lean_at(const double *ys, int last, int i) {
	return (ys[i + 1 < last ? i + 1 : last] - ys[i > 1 ? i - 1 : 0]) / 2;
}

/* A curve from `a` to `b` that leaves and arrives leaning as given, a share of the way along. */
static double curve_at(double a, double lean_a, double b, double lean_b, double t) {
	double t2 = t * t, t3 = t * t * t;
	return a * (2 * t3 - 3 * t2 + 1) + lean_a * (t3 - 2 * t2 + t) + b * (3 * t2 - 2 * t3) + lean_b * (t3 - t2);
}

double y_between(const double *ys, int last, int i, double t) {
	int next = i + 1 < last ? i + 1 : last;
	return curve_at(ys[i], lean_at(ys, last, i), ys[next], lean_at(ys, last, next), t);
}

/* --- What shows --- */

static double line_y(const Drawing *d, const Ridge *line, double x) {
	const Places *places = &d->land->places;
	double at = clamped((x - places->xs[0]) / places->step, 0, d->last);
	int i = (int)fmin(floor(at), d->last - 1);
	return y_between(line->ys, d->last, i, at - i);
}

/* How much of the way from `a` to `b` a crossing line meets a side, that's at these places on the two lines. */
static double cut_at(double a, double b, const double side[2]) {
	double nears = b - a - (side[1] - side[0]);
	return fabs(nears) < 1e-9 ? 0 : (side[0] - a) / nears;
}

/* The lines that cross the land between a line and the next, from the one to the other. */
static void find_net(const Drawing *d, int one) {
	if (one + 1 >= d->land->count) return;
	const Ridge *line = &d->land->lines[one], *next = line + 1;
	Shown *shown = &d->shown[one];
	const Places *places = &d->land->places;
	double left = places->xs[0], right = places->xs[d->last];
	const double lefts[2] = {place_x(places, line->span.from), place_x(places, next->span.from)};
	const double rights[2] = {place_x(places, line->span.to), place_x(places, next->span.to)};
	double from = fmin(ceil((left - line->crossing) / line->apart), ceil((left - next->crossing) / next->apart));
	double to = fmax(floor((right - line->crossing) / line->apart), floor((right - next->crossing) / next->apart));
	if (to < from) return;
	shown->net = arena_alloc(d->m->arena, (size_t)(to - from + 1) * sizeof(Piece));
	for (double k = from; k <= to; k++) {
		double a = line->crossing + k * line->apart, b = next->crossing + k * next->apart;
		/* Cut at the land's sides, where one of its ends is past them. */
		double start = a >= lefts[0] && a <= rights[0] ? 0 : cut_at(a, b, a < lefts[0] ? lefts : rights);
		double end = b >= lefts[1] && b <= rights[1] ? 1 : cut_at(a, b, b < lefts[1] ? lefts : rights);
		if (end - start <= 1e-6) continue;
		double ya = line_y(d, line, a), yb = line_y(d, next, b);
		shown->net[shown->net_count++] = (Piece){{mixed(a, b, start), mixed(ya, yb, start)}, {mixed(a, b, end), mixed(ya, yb, end)}};
	}
}

static double sky_above(const Drawing *d, double x) {
	const Places *places = &d->land->places;
	double at = clamped((x - places->xs[0]) / places->step * FINER, 0, d->last * FINER);
	int i = (int)fmin(floor(at), d->last * FINER - 1);
	return mixed(d->skyline[i], d->skyline[i + 1], at - i);
}

/* How far in sight a crossing piece is some of the way along. */
static double piece_clear(const Drawing *d, const Piece *piece, double t) {
	double x = mixed(piece->from.x, piece->to.x, t), y = mixed(piece->from.y, piece->to.y, t);
	/* Its own end lies on the next line, which mustn't count as hiding it. */
	return fmin(sky_above(d, x) - y + 0.25, y);
}

/* Cuts a crossing piece to what nearer land leaves in sight: false if that's nothing. */
static bool piece_cut(const Drawing *d, Piece *piece) {
	double before = piece_clear(d, piece, 0), from = before > 0 ? 0 : -1, to = 1;
	for (int k = 1; k <= PIECE_CHECKS; k++) {
		double clear = piece_clear(d, piece, (double)k / PIECE_CHECKS), change = before - clear;
		double crossed = (k - 1 + before / (change == 0 ? 1 : change)) / PIECE_CHECKS;
		if (clear > 0 && from < 0) {
			from = crossed;
		} else if (clear <= 0 && from >= 0) {
			to = crossed;
			break;
		}
		before = clear;
	}
	if (from < 0 || to - from < 0.02) return false;
	Piece whole = *piece;
	piece->from = (Vec){mixed(whole.from.x, whole.to.x, from), mixed(whole.from.y, whole.to.y, from)};
	piece->to = (Vec){mixed(whole.from.x, whole.to.x, to), mixed(whole.from.y, whole.to.y, to)};
	return true;
}

static int pieces_cut(const Drawing *d, Piece *pieces, int count) {
	int left = 0;
	for (int i = 0; i < count; i++) {
		Piece piece = pieces[i];
		if (piece_cut(d, &piece)) pieces[left++] = piece;
	}
	return left;
}

/* What shows of each line, hidden by all that's nearer, and where the land ends in the sky. */
static void find_shown(Drawing *d) {
	int count = d->last * FINER;
	double *fine = arena_alloc(d->m->arena, ((size_t)count + 1) * sizeof(double));
	Stretch *found = arena_alloc(d->m->arena, ((size_t)count + 1) * sizeof(Stretch));
	for (int i = 0; i <= count; i++) d->skyline[i] = d->m->h;
	for (int one = d->land->count - 1; one >= 0; one--) {
		const double *ys = d->land->lines[one].ys;
		const Stretch span = d->land->lines[one].span;
		Shown *shown = &d->shown[one];
		int stretches = 0, first = (int)ceil(span.from * FINER), last = (int)floor(span.to * FINER);
		shown->net_count = pieces_cut(d, shown->net, shown->net_count);
		shown->side_count = pieces_cut(d, shown->sides, shown->side_count);
		for (int i = first; i <= last && i < count; i++) fine[i] = y_between(ys, d->last, i / FINER, (double)(i % FINER) / FINER);
		fine[count] = ys[d->last];
		/* How far in sight each place is: over the nearer land, and under the picture's top. */
		double before = fmin(d->skyline[first] - fine[first], fine[first]), from = before > 0 ? span.from * FINER : -1;
		for (int i = first + 1; i <= last; i++) {
			double clear = fmin(d->skyline[i] - fine[i], fine[i]);
			if (clear > 0 && from < 0) {
				from = i - 1 + before / (before - clear);
			} else if (clear <= 0 && from >= 0) {
				double to = i - 1 + before / (before - clear);
				if (to - from > 0.05) found[stretches++] = (Stretch){from / FINER, to / FINER};
				from = -1;
			}
			before = clear;
		}
		if (from >= 0) found[stretches++] = (Stretch){from / FINER, span.to};
		shown->stretches = arena_alloc(d->m->arena, ((size_t)stretches + 1) * sizeof(Stretch));
		memcpy(shown->stretches, found, (size_t)stretches * sizeof(Stretch));
		shown->stretch_count = stretches;
		for (int i = first; i <= last; i++) d->skyline[i] = fmin(d->skyline[i], fine[i]);
	}
}

/* --- A line as curves --- */

/* Which runs of a line's places one curve can take without being seen to differ, joined two by two:
 * 1 is the whole line, and each has its halves at twice its number and one more. */
uint8_t *join_runs(Arena *arena, const double *ys, int count, double tolerance, int longest) {
	uint8_t *joined = arena_alloc(arena, (size_t)count * 2);
	memset(joined + count, 1, (size_t)count);
	for (int length = 2; length <= longest && length <= count; length *= 2) {
		int first = count / length;
		for (int run = 0; run < first; run++) {
			int node = first + run, from = run * length, to = from + length;
			if (!joined[node * 2] || !joined[node * 2 + 1]) continue;
			double lean_a = lean_at(ys, count, from) * length, lean_b = lean_at(ys, count, to) * length;
			bool close = true;
			for (int i = 1; i < length && close; i++)
				close = fabs(curve_at(ys[from], lean_a, ys[to], lean_b, (double)i / length) - ys[from + i]) <= tolerance;
			joined[node] = close;
		}
	}
	return joined;
}

/* A stretch of a line on its way to being curves. */
typedef struct {
	const Drawing *d;
	const double *ys;
	const uint8_t *joined;
	Stretch stretch;
	double at;
	Vec point;
	bool starts;
	Edges *edges;
} Walk;

static Vec point_at(const Walk *walk, double at) {
	const Places *places = &walk->d->land->places;
	int last = walk->d->last, i = (int)fmin(floor(at), last - 1);
	if (at == i) return (Vec){places->xs[i], to_hundredth(walk->ys[i])};
	return (Vec){to_hundredth(places->xs[0] + at * places->step), to_hundredth(y_between(walk->ys, last, i, at - i))};
}

static double lean_along(const Walk *walk, double at) {
	int last = walk->d->last, i = (int)fmin(floor(at), last - 1);
	if (at == i || at == last) return lean_at(walk->ys, last, (int)at);
	double before = fmax(at - i - 1e-3, 0), after = fmin(at - i + 1e-3, 1);
	return (y_between(walk->ys, last, i, after) - y_between(walk->ys, last, i, before)) / (after - before);
}

static void walk_run(Walk *walk, int node, int start, int length) {
	double end = start + length;
	if (end <= walk->stretch.from || start >= walk->stretch.to) return;
	bool is_whole = start >= walk->stretch.from && end <= walk->stretch.to;
	if (length > 1 && !(is_whole && walk->joined[node])) {
		walk_run(walk, node * 2, start, length / 2);
		walk_run(walk, node * 2 + 1, start + length / 2, length / 2);
		return;
	}
	/* A piece too short to draw is left to the next, or to the line's end. */
	double next = fmin(end, walk->stretch.to), third = (next - walk->at) / 3, step = walk->d->land->places.step;
	if (next - walk->at <= 1e-6) return;
	Vec to = point_at(walk, next);
	edges_add(walk->d->m->arena, walk->edges, (Edge){.from = walk->point, .to = to,
		.out = {to_hundredth(third * step), to_hundredth(lean_along(walk, walk->at) * third)},
		.into = {to_hundredth(-third * step), to_hundredth(-lean_along(walk, next) * third)},
		.curved = true, .starts = walk->starts, .at = (walk->at + next) / 2});
	walk->at = next;
	walk->point = to;
	walk->starts = false;
}

void add_curves(const Drawing *d, const double *ys, const uint8_t *joined, const Stretch *stretches, int count, Edges *edges) {
	for (int i = 0; i < count; i++) {
		Walk walk = {.d = d, .ys = ys, .joined = joined, .stretch = stretches[i],
			.at = stretches[i].from, .starts = true, .edges = edges};
		walk.point = point_at(&walk, walk.at);
		walk_run(&walk, 1, 0, d->last);
	}
}

static void add_net(const Drawing *d, int one, Edges *edges) {
	const Places *places = &d->land->places;
	for (int i = 0; i < d->shown[one].net_count; i++) {
		const Piece *piece = &d->shown[one].net[i];
		Vec a = {to_hundredth(piece->from.x), to_hundredth(piece->from.y)}, b = {to_hundredth(piece->to.x), to_hundredth(piece->to.y)};
		edges_add(d->m->arena, edges, (Edge){.from = a, .to = b, .starts = true,
			.at = clamped(((a.x + b.x) / 2 - places->xs[0]) / places->step, 0, d->last)});
	}
}

/* --- Colours along a line, or down the land under it --- */

/* One colour, or stops across from the left or down from the top. */
typedef struct {
	Rgba color;
	Stop *stops;
	int count; /* 0 for one colour */
	bool down;
} Coat;

/* The place that's furthest off a plain blend gets a stop, then each half is asked the same. */
static void keep_stops(const Spot *spots, bool *kept, int from, int to) {
	const Spot *a = &spots[from], *b = &spots[to];
	double length = b->share - a->share, furthest = STOP_TOLERANCE;
	int at = 0;
	for (int i = from + 1; i < to; i++) {
		double t = (spots[i].share - a->share) / (length == 0 ? 1 : length);
		for (int k = 0; k < 3; k++) {
			double off = fabs(mixed(a->color.v[k], b->color.v[k], t) - spots[i].color.v[k]);
			if (off > furthest) furthest = off, at = i;
		}
	}
	if (!at) return;
	kept[at] = true;
	keep_stops(spots, kept, from, at);
	keep_stops(spots, kept, at, to);
}

/* The colours found, without those that are on the way between others. */
static Coat coat_of(const Drawing *d, int count, bool down) {
	const Spot *spots = d->spots;
	bool *kept = d->kept;
	memset(kept, 0, (size_t)count);
	kept[0] = kept[count - 1] = true;
	/* Where a colour ends and the next begins there's a stop of each. */
	for (int i = 1, start = 0; i < count; i++) {
		bool parts = spots[i].share == spots[i - 1].share;
		if (!parts && i < count - 1) continue;
		int end = parts ? i - 1 : i;
		kept[start] = kept[end] = kept[i] = true;
		keep_stops(spots, kept, start, end);
		start = i;
	}
	Coat coat = {.color = tint_color(spots[0].color), .down = down};
	int found = 0;
	bool plain = true;
	for (int i = 0; i < count; i++) found += kept[i];
	coat.stops = arena_alloc(d->m->arena, (size_t)found * sizeof(Stop));
	for (int i = 0; i < count; i++) {
		if (!kept[i]) continue;
		Stop stop = {clamped(spots[i].share, 0, 1), tint_color(spots[i].color)};
		plain = plain && memcmp(&stop.color, &coat.color, sizeof stop.color) == 0;
		coat.stops[coat.count++] = stop;
	}
	if (plain) coat.count = 0;
	return coat;
}

/* A line's colour, or that of the land right under it. */
typedef struct {
	const Ridge *line;
	double shown; /* less than all of it lets through what's behind */
	bool land;
} Asked;

static Tint color_at(const Drawing *d, const Asked *asked, double at, double height) {
	if (asked->land) return lit_land_color(d->looks, asked->line, at, height);
	Tint color = line_color(d->looks, asked->line, at, height);
	return asked->shown < 1 ? tint_mix(air_at(d->looks, asked->line), color, asked->shown) : color;
}

static double height_at(const Drawing *d, const Ridge *line, double at) {
	int i = (int)fmin(floor(at), d->last - 1);
	return mixed(line->heights[i], line->heights[i + 1], at - i);
}

/* From one place along a line to another, in as few stops as show every change. */
static Coat coat_along(const Drawing *d, const Asked *asked, double from, double to, bool has_breaks) {
	const Ridge *line = asked->line;
	double whole = to - from == 0 ? 1 : to - from;
	int count = 0, break_count = has_breaks ? d->break_count : 0;
	Spot *spots = d->spots;
	spots[count++] = (Spot){0, color_at(d, asked, from, height_at(d, line, from))};
	for (int i = (int)floor(from) + 1; i < to; i++) {
		double start = fmax(i - 1, from), a = height_at(d, line, start), b = line->heights[i], passed[MOST_LOTS];
		/* The very places a peak's own colours begin, or end, in the order the line comes to them. */
		int many = 0;
		for (int k = 0; k < break_count; k++) {
			double height = d->breaks[a > b ? break_count - 1 - k : k];
			if ((a > height) != (b > height)) passed[many++] = height;
		}
		for (int k = 0; k < many; k++) {
			double at = mixed(start, i, clamped((passed[k] - a) / (b - a), 0, 1));
			double before = k == 0 ? a : (passed[k - 1] + passed[k]) / 2, after = k == many - 1 ? b : (passed[k] + passed[k + 1]) / 2;
			spots[count++] = (Spot){(at - from) / whole, color_at(d, asked, at, before)};
			spots[count++] = (Spot){(at - from) / whole, color_at(d, asked, at, after)};
		}
		if (i % 2 == 0 || break_count > 0) spots[count++] = (Spot){(i - from) / whole, color_at(d, asked, i, b)};
	}
	spots[count++] = (Spot){(to - from) / whole, color_at(d, asked, to, height_at(d, line, to))};
	return coat_of(d, count, false);
}

/* A line's own colours over a stretch of it, as far as it's there. */
static Coat line_coat(const Drawing *d, const Ridge *line, double from, double to, double shown) {
	Asked asked = {line, shown, false};
	if (d->looks->line_plain) return (Coat){.color = tint_color(color_at(d, &asked, 0, 0))};
	return coat_along(d, &asked, from, to, !d->looks->has_own);
}

/* The land under a line, down from `top` to `floor`. */
static Coat land_coat(const Drawing *d, const Ridge *line, double top, double floor) {
	const Ridgelines *r = &d->m->p->ridgelines;
	if (r->land_fill == LAND_UNFILLED) return (Coat){.color = d->m->p->colors[0]};
	if (r->land_fill == LAND_FLAT) {
		if (d->looks->land_plain) return (Coat){.color = tint_color(land_color(d->looks, line, 0))};
		return coat_along(d, &(Asked){line, 1, true}, line->span.from, line->span.to, false);
	}
	/* It sinks into the air at the back of what's in front. */
	Tint air = air_at(d->looks, line);
	double highest = fmax((line->base - top) / fmax(line->rise, 1e-6), 0);
	for (int i = 0; i <= MIST_STEPS + 1; i++) {
		double height = i > MIST_STEPS ? 0 : highest * (1 - (double)i / MIST_STEPS);
		double share = i > MIST_STEPS ? 1 : (line->base - height * line->rise - top) / fmax(floor - top, 1e-6);
		d->spots[i] = (Spot){share, tint_mix(land_color(d->looks, line, height), air, 0.88 * (1 - smoothly(0, 0.6, height)))};
	}
	return coat_of(d, MIST_STEPS + 2, true);
}

/* Puts colours on an item, laid across the box of what it's of. */
static void lay_coat(Maker *m, Item *item, const Coat *coat, Extent box, double strength) {
	item->color = see_through(coat->color, strength);
	if (!coat->count) return;
	for (int i = 0; i < coat->count; i++) coat->stops[i].color = see_through(coat->stops[i].color, strength);
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*paint = (Paint){.from = {box.left, box.top}, .to = {coat->down ? box.left : box.right, coat->down ? box.bottom : box.top},
		.stops = coat->stops, .count = coat->count};
	item->paint = paint;
}

/* --- Drawing --- */

/* However many lines there are and however little room, there's ground to see between them. */
static double width_of(const Pattern *p, const Ridge *line) {
	return fmin(p->line_width * (1 + p->ridgelines.width_growth * line->along), line->gap * MOST_INK);
}

/* A line in the pattern's style, as wide as one of the land's. How far it's seen through is left to its colours. */
static Item *add_stroke(Maker *m, const Edges *edges, double width) {
	Item *item = add_item(m, I_LINE, (Rgba){0, 0, 0, 255});
	double strength = m->p->finish.line_opacity;
	set_stroke(item, m->p, width);
	item->opacity = strength > 0 ? item->opacity / strength : 1;
	edges_chains(m, item, edges, false);
	return item;
}

/* The land under a line, down to where the next one's covers it. */
static void add_area(const Drawing *d, int one, bool has_line) {
	Maker *m = d->m;
	const Ridge *line = &d->land->lines[one], *next = one + 1 < d->land->count ? line + 1 : NULL;
	const Places *places = &d->land->places;
	Edges edges = {0};
	add_curves(d, line->ys, d->joined[one], &line->span, 1, &edges);
	double gap = next ? next->base - line->base : one > 0 ? line->base - line[-1].base : fmin(m->w, m->h) * 0.05, lowest = -INFINITY;
	for (int i = 0; i <= d->last; i++) lowest = fmax(lowest, next ? fmax(line->ys[i], next->ys[i]) : line->ys[i]);
	double floor = to_hundredth(lowest + fmax(gap, 0) * (next ? 0.2 : 1) + 1);
	Path path = {0};
	for (int i = 0; i < edges.count; i++) edge_path(m, &path, &edges.v[i]);
	path_add(m, &path, edges.v[edges.count - 1].to);
	/* The nearest ends where the front of the slab begins, if it has one. */
	Edge below = {.from = {to_hundredth(place_x(places, line->span.to)), floor}, .to = {to_hundredth(place_x(places, line->span.from)), floor}};
	if (!next && d->front.has) below = d->front.top;
	edge_path(m, &path, &below);
	path_add(m, &path, below.to);
	if (has_line) add_net(d, one, &edges);
	double top = fmin(edges_extent(&edges).top, floor);
	edges_add(m->arena, &edges, below);
	Extent box = edges_extent(&edges);
	edges.count--;
	/* One that comes in at the back or goes out at the front fades with its line. */
	bool fades = line->shown < 1;
	if (fades) add_layer(m)->opacity = fmax(line->shown, 0);
	Item *item = add_item(m, I_FILL, m->p->colors[0]);
	add_outline(m, item, &path);
	Coat coat = land_coat(d, line, top, floor);
	lay_coat(m, item, &coat, box, 1);
	if (has_line) {
		coat = line_coat(d, line, line->span.from, line->span.to, 1);
		lay_coat(m, add_stroke(m, &edges, width_of(m->p, line)), &coat, box, m->p->finish.line_opacity);
	}
	if (fades) end_layer(m);
}

/* What shows of a line, and of those that cross the land from it to the next. */
static Edges parts_of(const Drawing *d, int one) {
	Edges edges = {0};
	add_curves(d, d->land->lines[one].ys, d->joined[one], d->shown[one].stretches, d->shown[one].stretch_count, &edges);
	add_net(d, one, &edges);
	return edges;
}

static void add_ridge(const Drawing *d, int one) {
	const Ridge *line = &d->land->lines[one];
	const Places *places = &d->land->places;
	Edges edges = parts_of(d, one);
	if (!edges.count) return;
	/* Its colours are laid across what's drawn of it, however little that is. */
	double left = INFINITY, right = -INFINITY;
	for (int i = 0; i < edges.count; i++) {
		left = fmin(left, fmin(edges.v[i].from.x, edges.v[i].to.x));
		right = fmax(right, fmax(edges.v[i].from.x, edges.v[i].to.x));
	}
	double from = clamped((left - places->xs[0]) / places->step, line->span.from, line->span.to);
	double to = clamped((right - places->xs[0]) / places->step, line->span.from, line->span.to);
	Coat coat = line_coat(d, line, to > from ? from : line->span.from, to > from ? to : line->span.to, line->shown);
	Item *item = add_stroke(d->m, &edges, width_of(d->m->p, line));
	lay_coat(d->m, item, &coat, edges_extent(&edges), d->m->p->finish.line_opacity);
}

/* What's drawn alike of lines that glow: one colour, and one width. */
typedef struct {
	Rgba color;
	double width;
	Edges edges;
	int last; /* the side added last, by its number among all of them */
} Alike;

typedef struct {
	Alike *v;
	int count, room;
	int *found, slots; /* where each is by its colour and width, or 0; a power of two */
} Alikes;

static uint32_t slot_of(Rgba color, double width) {
	return ((uint32_t)(color.r << 16 | color.g << 8 | color.b) + (uint32_t)js_round(width * 100) * 7919u) * 2654435761u >> 8;
}

static Alike *alike_of(Arena *arena, Alikes *all, Rgba color, double width) {
	if (all->count * 2 >= all->slots) {
		int slots = all->slots ? all->slots * 2 : 256;
		Alikes grown = {arena_alloc(arena, (size_t)slots / 2 * sizeof(Alike)), all->count, slots / 2,
			arena_alloc(arena, (size_t)slots * sizeof(int)), slots};
		if (all->count) memcpy(grown.v, all->v, (size_t)all->count * sizeof(Alike));
		*all = grown;
		for (int i = 0; i < all->count; i++) {
			uint32_t at = slot_of(all->v[i].color, all->v[i].width);
			while (all->found[at & (uint32_t)(slots - 1)]) at++;
			all->found[at & (uint32_t)(slots - 1)] = i + 1;
		}
	}
	for (uint32_t at = slot_of(color, width);; at++) {
		int *found = &all->found[at & (uint32_t)(all->slots - 1)];
		if (!*found) {
			all->v[all->count] = (Alike){.color = color, .width = width, .last = -2};
			*found = ++all->count;
		}
		Alike *one = &all->v[*found - 1];
		if (memcmp(&one->color, &color, sizeof color) == 0 && one->width == width) return one;
	}
}

/* All the lines in one, so they glow in one go however many there are. */
static void add_glowing(const Drawing *d) {
	Maker *m = d->m;
	const Pattern *p = m->p;
	Alikes all = {0};
	int number = 0;
	for (int one = 0; one < d->land->count; one++) {
		const Ridge *line = &d->land->lines[one];
		double width = to_hundredth(width_of(p, line));
		Tint air = air_at(d->looks, line);
		Edges edges = parts_of(d, one);
		for (int i = 0; i < edges.count; i++, number++) {
			Edge edge = edges.v[i];
			double at = d->looks->line_plain ? 0 : edge.at;
			Tint color = tint_mix(air, line_color(d->looks, line, at, line->heights[(int)js_round(at)]), line->shown);
			for (int k = 0; k < 3; k++) color.v[k] = js_round(color.v[k] / 6) * 6;
			Alike *alike = alike_of(m->arena, &all, tint_color(color), width);
			edge.starts = edge.starts || alike->last != number - 1;
			alike->last = number;
			edges_add(m->arena, &alike->edges, edge);
		}
	}
	Layer *layer = add_layer(m);
	layer->glow_radius = p->ridgelines.glow_reach;
	layer->glow_strength = p->ridgelines.glow_strength;
	/* Dashes go by the nearest line's width in all of them. */
	double nearest = width_of(p, &d->land->lines[d->land->count - 1]);
	for (int i = 0; i < all.count; i++) {
		Item *item = add_stroke(m, &all.v[i].edges, nearest);
		item->width = all.v[i].width;
		item->color = all.v[i].color;
	}
	end_layer(m);
}

/* All of the land in the ground's colour, to hide what's in the sky behind it. */
static void add_silhouette(const Drawing *d) {
	Maker *m = d->m;
	const double *xs = d->land->places.xs;
	Path path = {0};
	for (int i = 0; i <= d->last; i++) path_add(m, &path, (Vec){xs[i], to_hundredth(fmin(d->skyline[i * FINER], m->h))});
	path_add(m, &path, (Vec){xs[d->last], to_hundredth(m->h + 1)});
	path_add(m, &path, (Vec){xs[0], to_hundredth(m->h + 1)});
	add_outline(m, add_item(m, I_FILL, m->p->colors[0]), &path);
}

/* The heights where a peak's colours begin on land that isn't filled, each once and the lowest first. */
static void find_breaks(Drawing *d) {
	const Pattern *p = d->m->p;
	const Ridgelines *r = &p->ridgelines;
	if (r->colors_by != LAND_BY_PEAKS || r->land_fill != LAND_UNFILLED || p->color_count < 3) return;
	for (int i = 0; i < r->band_count; i++) {
		double from = r->peak_bands[i].from;
		int at = 0;
		while (at < d->break_count && d->breaks[at] < from) at++;
		if (at < d->break_count && d->breaks[at] == from) continue;
		memmove(&d->breaks[at + 1], &d->breaks[at], (size_t)(d->break_count++ - at) * sizeof(double));
		d->breaks[at] = from;
	}
}

static void add_land(Maker *m) {
	const Pattern *p = m->p;
	const Ridgelines *r = &p->ridgelines;
	Land land = land_make(m);
	int count = land.count, last = land.places.count;
	bool glows = r->glow_strength > 0 && r->glow_reach > 0, is_filled = r->land_fill != LAND_UNFILLED;
	Drawing d = {.m = m, .land = &land, .looks = looks_make(m, &land.places), .last = last};
	d.joined = arena_alloc(m->arena, (size_t)count * sizeof *d.joined);
	d.shown = arena_alloc(m->arena, (size_t)count * sizeof(Shown));
	d.skyline = arena_alloc(m->arena, ((size_t)last * FINER + 1) * sizeof(double));
	size_t room = (size_t)last * (2 * MOST_LOTS + 1) + MIST_STEPS + 2;
	d.spots = arena_alloc(m->arena, room * sizeof(Spot));
	d.kept = arena_alloc(m->arena, room * sizeof(bool));
	find_breaks(&d);
	/* A line coloured bit by bit needs its bits. */
	int longest = glows && !d.looks->line_plain ? 4 : LONGEST_CURVE;
	for (int i = 0; i < count; i++) {
		d.joined[i] = join_runs(m->arena, land.lines[i].ys, last, fmin(m->w, m->h) * 0.00025, longest);
		if (r->cross_line_count > 0) find_net(&d, i);
	}
	if (r->rim_count > 0) find_sides(&d);
	if (is_filled) find_front(&d);
	/* Filled land hides what's behind it by itself. */
	bool covers = !glows && (r->hidden_lines == HIDDEN_COVERED || (is_filled && r->hidden_lines == HIDDEN_CUT));
	for (int i = 0; i < count && (covers || is_filled); i++) add_area(&d, i, covers);
	bool hides = covers || r->hidden_lines != HIDDEN_SHOWN;
	if (!hides) {
		for (int i = 0; i < count; i++) d.shown[i].stretches = &land.lines[i].span, d.shown[i].stretch_count = 1;
	} else if (!covers || r->rim_count > 0) {
		find_shown(&d);
		if (!covers && !is_filled && (has_sky_light(p) || r->orb_count > 0)) add_silhouette(&d);
	}
	if (glows) add_glowing(&d);
	for (int i = 0; i < count && !glows && !covers; i++) add_ridge(&d, i);
	add_rims(&d, hides);
}

void add_ridgelines(Maker *m) {
	add_sky(m);
	add_orbs(m);
	add_land(m);
}
