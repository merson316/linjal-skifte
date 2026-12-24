#include "ridgelines_parts.h"

#include <string.h>

/* What's behind the land: the ground, lit towards the horizon if asked, and suns, moons and planets,
 * each less what nearer ones hide of it. */

/* Only land that runs from edge to edge has a lit sky. */
bool has_sky_light(const Pattern *p) {
	const Ridgelines *r = &p->ridgelines;
	return r->sky_light > 0 && r->room_beside < 0.005 && r->room_above > 0;
}

Rgba horizon_color(const Pattern *p) {
	double light = p->ridgelines.sky_light;
	return has_sky_light(p) ? color_mix(p->colors[0], mark_ramp(p, light * 0.5), light) : p->colors[0];
}

static Paint *paint_of(Maker *m, bool radial, int count, Stop **stops) {
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*stops = arena_alloc(m->arena, (size_t)count * sizeof(Stop));
	*paint = (Paint){.radial = radial, .stops = *stops, .count = count};
	return paint;
}

void add_sky(Maker *m) {
	const Pattern *p = m->p;
	add_backdrop(m);
	if (!has_sky_light(p)) return;
	Stop *stops;
	Paint *paint = paint_of(m, false, 3, &stops);
	paint->to.y = m->h * fmin(p->ridgelines.room_above * 1.05, 1);
	stops[0] = (Stop){0, p->colors[0]};
	stops[1] = (Stop){0.55, color_mix(p->colors[0], mark_colors(p)[0], p->ridgelines.sky_light * 0.6)};
	stops[2] = (Stop){1, horizon_color(p)};
	m->scene.items[m->scene.count - 1].paint = paint;
}

#define HALO_REACH 3.4 /* how far the lit air round an orb reaches, in times the orb's own reach */
#define MOST_SHADE 0.36 /* how much of the sky's colour the farther of two alike takes on */

typedef struct {
	const Orb *orb;
	Vec at;
	double radius;
	Rgba color;
} Sun;

/* A round hole in an orb, where a nearer one stands. */
typedef struct {
	Vec at;
	double radius;
	double shows; /* how much of the orb is still seen in it */
} Hole;

/* One layer of an orb that's partly seen through others: it brings what's under it, seen at `from`,
 * up to `until`. */
typedef struct {
	double from, until;
} Seen;

static double layer_strength(Seen layer, double share) {
	return share * layer.from >= 1 ? 1 : 1 - (1 - share * layer.until) / (1 - share * layer.from);
}

/* How far into each other two of them are; below 0 they're that far apart. */
static double overlap_of(const Sun *one, const Sun *other) {
	return one->radius + other->radius - hypot(one->at.x - other->at.x, one->at.y - other->at.y);
}

static bool is_lined(const Orb *orb) { return orb->style == ORB_RING || orb->style == ORB_LINES; }

/* How far towards the sky's colour each goes, so that a nearer one of its colour is seen in front of
 * it: one step off the shades of those it stands behind, up or down, not past them all, or a row of
 * them would fade to nothing. */
static void find_shades(const Sun *suns, int count, double *shades) {
	struct {
		double shade, weight, separation;
	} before[MOST_ORBS];
	for (int i = count - 2; i >= 0; i--) {
		int found = 0;
		for (int k = i + 1; k < count; k++) {
			/* A ring or lines stand on what's behind them only as far as it's seen through them. */
			double stands = is_lined(suns[k].orb) ? 1 - suns[k].orb->fill_opacity : 1;
			double overlap = overlap_of(&suns[i], &suns[k]) / fmin(suns[i].radius, suns[k].radius);
			if (stands == 0 || overlap <= 0) continue;
			int at = found++;
			for (; at > 0 && before[at - 1].shade > shades[k]; at--) before[at] = before[at - 1];
			before[at].shade = shades[k];
			before[at].weight = ridge_alikeness(suns[i].color, suns[k].color) * smoothly(0, 0.2, overlap) * stands;
			before[at].separation = suns[k].orb->separation;
		}
		double shade = 0;
		for (int k = 0; k < found; k++) {
			double step = before[k].separation * MOST_SHADE;
			double too_like = 1 - smoothly(step * 0.5, step * 0.9 + 1e-6, fabs(shade - before[k].shade));
			/* With next to no separation it takes the nearer one's very shade, and they melt together. */
			double pull = fmax(too_like, 1 - smoothly(0, 0.2, before[k].separation)) * before[k].weight;
			shade = mixed(shade, fmin(before[k].shade + step, 0.8), pull);
		}
		shades[i] = shade;
	}
}

/* What a nearer orb takes out of one behind it: all it covers, and round a ring or lines, whose edge
 * is none, a gap as well. What's filled hides what's filled behind it by itself. */
static bool hole_of(const Maker *m, const Sun *behind, const Sun *nearer, Hole *hole) {
	const Orb *orb = nearer->orb;
	double shows = orb->style == ORB_FULL ? 0 : 1 - orb->fill_opacity;
	if (orb->style == ORB_FULL && !is_lined(behind->orb)) return false;
	double hair = fmin(m->w, m->h) * 0.007 * ridge_alikeness(behind->color, nearer->color);
	double gap = fmin(fmax(hair, m->p->line_width * 1.4), nearer->radius * 0.12);
	/* What's hidden goes on a little under the edge, farther under one that fades, so no sky shows between. */
	double under = fmin(orb->style == ORB_FULL ? 0.4 : 1.2, nearer->radius * 0.04);
	double out = is_lined(orb) ? gap * orb->separation * 2 : -under;
	*hole = (Hole){nearer->at, nearer->radius + out, shows};
	return overlap_of(behind, nearer) + out > 0 && shows != 1;
}

/* --- Outlines --- */

/* A quarter of a circle as one curve, from the right on round by the bottom. */
static Edge quarter_of(Vec at, double radius, int quarter) {
	static const Vec ways[5] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 0}};
	Vec a = ways[quarter], b = ways[quarter + 1];
	double k = radius * QUARTER;
	return (Edge){.from = {at.x + a.x * radius, at.y + a.y * radius}, .to = {at.x + b.x * radius, at.y + b.y * radius},
		.out = {b.x * k, b.y * k}, .into = {a.x * k, a.y * k}, .curved = true, .starts = quarter == 0};
}

static Vec blend(Vec a, Vec b, double t) { return (Vec){mixed(a.x, b.x, t), mixed(a.y, b.y, t)}; }

/* The part of a curve between two shares of its way. */
static Edge part_of(const Edge *edge, double from, double to) {
	Vec p[4] = {edge->from, {edge->from.x + edge->out.x, edge->from.y + edge->out.y},
		{edge->to.x + edge->into.x, edge->to.y + edge->into.y}, edge->to};
	/* What's after `from`, and of that what's before `to`. */
	const double cuts[2] = {from, from < 1 ? (to - from) / (1 - from) : 1};
	for (int i = 0; i < 2; i++) {
		double t = cuts[i];
		Vec ab = blend(p[0], p[1], t), bc = blend(p[1], p[2], t), cd = blend(p[2], p[3], t);
		Vec abc = blend(ab, bc, t), bcd = blend(bc, cd, t), middle = blend(abc, bcd, t);
		if (i == 0) p[0] = middle, p[1] = bcd, p[2] = cd;
		else p[1] = ab, p[2] = abc, p[3] = middle;
	}
	return (Edge){.from = p[0], .to = p[3], .out = {p[1].x - p[0].x, p[1].y - p[0].y},
		.into = {p[2].x - p[3].x, p[2].y - p[3].y}, .curved = true};
}

static Vec spot_on(const Edge *edge, double t) {
	double u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
	return (Vec){a * edge->from.x + b * (edge->from.x + edge->out.x) + c * (edge->to.x + edge->into.x) + d * edge->to.x,
		a * edge->from.y + b * (edge->from.y + edge->out.y) + c * (edge->to.y + edge->into.y) + d * edge->to.y};
}

/* How far outside a circle a place is. One drawn as four curves isn't quite round, so its edge is
 * looked for the way the place lies. */
static double outside(const Hole *circle, Vec spot) {
	double x = fabs(spot.x - circle->at.x), y = fabs(spot.y - circle->at.y), low = 0, high = 1, out = hypot(x, y) - circle->radius;
	if (fabs(out) > circle->radius * 0.001) return out;
	const Edge unit = quarter_of((Vec){0, 0}, 1, 0);
	Vec edge = unit.from;
	for (int i = 0; i < 50; i++) {
		double t = (low + high) / 2;
		edge = spot_on(&unit, t);
		if (edge.y * x < edge.x * y) low = t;
		else high = t;
	}
	return hypot(x, y) - hypot(edge.x, edge.y) * circle->radius;
}

#define CLOSE 1e-9 /* two edges nearer than this are one */

/* Whether a place on the edge of circle `own` is on the edge of what's left of the first circle when
 * the others are taken out of it, as far as circle `other` has a say in that. */
static bool is_edge(const Hole *circles, int own, int other, Vec spot) {
	double out = outside(&circles[other], spot);
	return own > 0 && other == 0 ? out < -CLOSE : out > (other < own || own == 0 ? CLOSE : -CLOSE);
}

/* The places along a side where it goes in or out of a circle. */
static int crossings_of(const Hole *circles, int own, int other, const Edge *edge, double *cuts) {
	enum { STEPS = 64 };
	int found = 0;
	bool before = is_edge(circles, own, other, edge->from);
	for (int i = 1; i <= STEPS; i++) {
		bool now = is_edge(circles, own, other, spot_on(edge, (double)i / STEPS));
		if (now == before) continue;
		double low = (double)(i - 1) / STEPS, high = (double)i / STEPS;
		for (int k = 0; k < 45; k++) {
			double t = (low + high) / 2;
			if (is_edge(circles, own, other, spot_on(edge, t)) == before) low = t;
			else high = t;
		}
		cuts[found++] = (low + high) / 2;
		before = now;
	}
	return found;
}

/* The sides of what's left of a disc without its holes, each on its own. */
static Edges sides_left(Maker *m, const Hole *circles, int count) {
	Edges sides = {0};
	double cuts[2 + 65 * MOST_ORBS];
	for (int own = 0; own < count; own++) {
		for (int quarter = 0; quarter < 4; quarter++) {
			Edge edge = quarter_of(circles[own].at, circles[own].radius, quarter);
			int found = 1;
			cuts[0] = 0;
			for (int other = 0; other < count; other++)
				if (other != own) found += crossings_of(circles, own, other, &edge, &cuts[found]);
			cuts[found++] = 1;
			for (int i = 1; i < found; i++) {
				double cut = cuts[i];
				int at = i;
				for (; cuts[at - 1] > cut; at--) cuts[at] = cuts[at - 1];
				cuts[at] = cut;
			}
			for (int i = 1; i < found; i++) {
				if (cuts[i] - cuts[i - 1] < 1e-9) continue;
				Vec middle = spot_on(&edge, (cuts[i - 1] + cuts[i]) / 2);
				bool kept = true;
				for (int other = 0; other < count && kept; other++) kept = other == own || is_edge(circles, own, other, middle);
				if (!kept) continue;
				Edge part = part_of(&edge, cuts[i - 1], cuts[i]);
				/* A hole goes round the other way. */
				if (own > 0) part = (Edge){.from = part.to, .to = part.from, .out = part.into, .into = part.out, .curved = true};
				edges_add(m->arena, &sides, part);
			}
		}
	}
	return sides;
}

/* Strings the sides together into outlines, each going on where the one before it ends. */
static void add_rings(Maker *m, Item *item, const Edges *sides) {
	bool *used = arena_alloc(m->arena, (size_t)sides->count + 1);
	for (int first = 0; first < sides->count; first++) {
		if (used[first]) continue;
		Path path = {0};
		for (int at = first; at >= 0;) {
			used[at] = true;
			edge_path(m, &path, &sides->v[at]);
			Vec end = sides->v[at].to, start = sides->v[first].from;
			double nearest = hypot(start.x - end.x, start.y - end.y);
			at = -1;
			for (int i = 0; i < sides->count; i++) {
				double off = used[i] ? INFINITY : hypot(sides->v[i].from.x - end.x, sides->v[i].from.y - end.y);
				if (off < nearest) nearest = off, at = i;
			}
		}
		add_outline(m, item, &path);
	}
}

typedef struct {
	double from, to;
} Reach;

/* The parts of a way from 0 to `whole` that none of the stretches takes. */
static int left_of(double whole, Reach *taken, int count, Reach *left) {
	double from = 0;
	int found = 0;
	for (int i = 1; i < count; i++) {
		Reach one = taken[i];
		int at = i;
		for (; at > 0 && taken[at - 1].from > one.from; at--) taken[at] = taken[at - 1];
		taken[at] = one;
	}
	for (int i = 0; i <= count; i++) {
		double start = i < count ? taken[i].from : whole;
		if (fmin(start, whole) - from > 1e-6) left[found++] = (Reach){from, fmin(start, whole)};
		if (i < count) from = fmax(from, taken[i].to);
	}
	return found;
}

static Vec rounded_at(double x, double y) { return (Vec){to_hundredth(x), to_hundredth(y)}; }

/* A circle's line, but where the holes are. True if it's all there. */
static bool ring_left(Maker *m, const Sun *sun, const Hole *holes, int count, Edges *edges) {
	Reach taken[2 * MOST_ORBS], left[2 * MOST_ORBS + 1];
	double radius = sun->radius;
	int found = 0;
	for (int i = 0; i < count; i++) {
		double dx = holes[i].at.x - sun->at.x, dy = holes[i].at.y - sun->at.y, apart = hypot(dx, dy), hole = holes[i].radius;
		if (apart + hole <= radius) continue; /* inside, it doesn't reach the line */
		if (apart + radius <= hole) {
			taken[found++] = (Reach){0, TAU};
			continue;
		}
		double wide = acos(clamped((radius * radius + apart * apart - hole * hole) / (2 * radius * apart), -1, 1));
		double start = wrapped(atan2(dy, dx) - wide, TAU), end = start + wide * 2;
		taken[found++] = (Reach){start, fmin(end, TAU)};
		if (end > TAU) taken[found++] = (Reach){0, end - TAU};
	}
	int arcs = left_of(TAU, taken, found, left);
	if (arcs == 1 && left[0].from == 0 && left[0].to == TAU) {
		for (int i = 0; i < 4; i++) edges_add(m->arena, edges, quarter_of(sun->at, radius, i));
		return true;
	}
	for (int k = 0; k < arcs; k++) {
		/* No more than a quarter of the circle to a curve. */
		double wide = left[k].to - left[k].from;
		int many = (int)fmax(ceil(wide / (TAU / 4) - 1e-9), 1);
		double reach = 4.0 / 3 * tan(wide / many / 4) * radius;
		for (int i = 0; i < many; i++) {
			double a = mixed(left[k].from, left[k].to, (double)i / many), b = mixed(left[k].from, left[k].to, (double)(i + 1) / many);
			edges_add(m->arena, edges, (Edge){.from = rounded_at(sun->at.x + cos(a) * radius, sun->at.y + sin(a) * radius),
				.to = rounded_at(sun->at.x + cos(b) * radius, sun->at.y + sin(b) * radius),
				.out = rounded_at(-sin(a) * reach, cos(a) * reach), .into = rounded_at(sin(b) * reach, -cos(b) * reach),
				.curved = true, .starts = i == 0});
		}
	}
	return false;
}

/* An angle's cosine and sine, exact where it's level or upright. */
static Vec turn_of(double degrees) {
	double angle = degrees / 360 * TAU;
	return (Vec){js_round(cos(angle) * 1e9) / 1e9, js_round(sin(angle) * 1e9) / 1e9};
}

static Vec turned(Vec at, Vec middle, Vec turn, int way) {
	double dx = at.x - middle.x, dy = at.y - middle.y;
	return (Vec){middle.x + dx * turn.x - dy * turn.y * way, middle.y + dx * turn.y * way + dy * turn.x};
}

/* Lines across a circle, evenly down it, cut off where the holes are. They're laid level with the
 * holes turned back round its middle, then turned with them. */
static void chords_left(Maker *m, const Sun *sun, const Hole *holes, int count, Edges *edges) {
	Vec turn = turn_of(sun->orb->angle), at = sun->at;
	double radius = sun->radius;
	int many = (int)clamped(js_round(radius * 2 / fmax(m->p->line_width * 3.6, radius / 13)), 3, 60);
	for (int i = 0; i < many; i++) {
		double down = (i + 0.5) / many * 2 - 1, y = at.y + down * radius, reach = sqrt(1 - down * down) * radius, left = at.x - reach;
		Reach taken[MOST_ORBS], parts[MOST_ORBS + 1];
		int found = 0;
		for (int k = 0; k < count; k++) {
			Vec hole = turn.x == 1 ? holes[k].at : turned(holes[k].at, at, turn, -1);
			double off = fabs(hole.y - y), half = sqrt(fmax(holes[k].radius * holes[k].radius - off * off, 0));
			if (half > 0) taken[found++] = (Reach){hole.x - half - left, hole.x + half - left};
		}
		int lines = left_of(reach * 2, taken, found, parts);
		for (int k = 0; k < lines; k++) {
			Vec a = {left + parts[k].from, y}, b = {left + parts[k].to, y};
			if (turn.x != 1) a = turned(a, at, turn, 1), b = turned(b, at, turn, 1);
			edges_add(m->arena, edges, (Edge){.from = rounded_at(a.x, a.y), .to = rounded_at(b.x, b.y), .starts = true});
		}
	}
}

/* --- Drawing --- */

/* A colour fading to nothing across an orb, from its top to its bottom or turned from there, however
 * much of it nearer ones hide. */
static const Paint *fading_away(Maker *m, const Sun *sun, Seen layer, const Edges *sides) {
	enum { STEPS = 12 };
	Vec turn = turn_of(sun->orb->angle), at = sun->at;
	Extent box = edges_extent(sides);
	double r = sun->radius;
	Stop *stops;
	Paint *paint = paint_of(m, false, layer.from == 0 ? 2 : STEPS + 1, &stops);
	paint->from = (Vec){at.x + turn.y * r, at.y - turn.x * r};
	paint->to = (Vec){at.x - turn.y * r, at.y + turn.x * r};
	if (turn.x == 1) {
		bool is_whole = fabs(box.top - at.y + r) < 0.01 && fabs(box.bottom - at.y - r) < 0.01;
		paint->from.x = paint->to.x = is_whole ? (box.left + box.right) / 2 : box.left;
	}
	if (layer.from == 0) {
		stops[0] = (Stop){0.1, see_through(sun->color, layer.until)};
		stops[1] = (Stop){1, see_through(sun->color, 0)};
		return paint;
	}
	/* Over a fainter layer that fades too, its strength bends on the way down. */
	for (int i = 0; i <= STEPS; i++)
		stops[i] = (Stop){0.1 + 0.9 * i / STEPS, see_through(sun->color, layer_strength(layer, 1 - (double)i / STEPS))};
	return paint;
}

static void add_halo(Maker *m, const Sun *sun) {
	enum { STEPS = 8 };
	if (sun->orb->halo <= 0) return;
	Stop *stops;
	Paint *paint = paint_of(m, true, STEPS + 1, &stops);
	paint->from = paint->to = sun->at;
	paint->radius = fmax(sun->radius * HALO_REACH, 0.01);
	/* Quick to fade at first, then slowly to nothing, as light does in haze. */
	for (int i = 0; i <= STEPS; i++)
		stops[i] = (Stop){(double)i / STEPS, see_through(sun->color, sun->orb->halo * 0.62 * pow(1 - (double)i / STEPS, 2.2))};
	Item *item = add_item(m, I_FILL, sun->color);
	add_ellipse(m, item, sun->at, sun->radius * HALO_REACH, sun->radius * HALO_REACH);
	item->paint = paint;
}

/* An orb in its style, without its holes, as one of its layers. */
static void add_orb(Maker *m, const Sun *sun, const Hole *holes, int count, Seen layer) {
	bool is_whole = layer.until == 1 && layer.from == 0;
	Rgba color = is_whole ? sun->color : see_through(sun->color, layer_strength(layer, 1));
	Edges edges = {0};
	if (is_lined(sun->orb)) {
		bool closed = false;
		if (sun->orb->style == ORB_RING) closed = ring_left(m, sun, holes, count, &edges);
		else chords_left(m, sun, holes, count, &edges);
		if (!edges.count) return;
		Item *line = add_item(m, I_LINE, color);
		line->width = m->p->line_width * 1.4;
		line->cap = CAP_ROUND;
		edges_chains(m, line, &edges, closed);
		return;
	}
	Hole circles[MOST_ORBS + 1] = {{sun->at, sun->radius, 1}};
	memcpy(&circles[1], holes, (size_t)count * sizeof(Hole));
	edges = sides_left(m, circles, count + 1);
	if (!edges.count) return;
	Item *item = add_item(m, I_FILL, color);
	add_rings(m, item, &edges);
	if (sun->orb->style == ORB_FADING) item->paint = fading_away(m, sun, layer, &edges);
}

/* An orb behind others that are partly seen through: once for each strength it shows at, faintest
 * first, each without the holes it shows less in. A fainter one goes on under the stronger, so
 * there's no seam between them. */
static void add_layers_of(Maker *m, const Sun *sun, const Hole *holes, int count) {
	Seen layer = {0, 0};
	while (layer.until < 1) {
		Hole kept[MOST_ORBS];
		int left = 0;
		layer = (Seen){layer.until, 1};
		for (int i = 0; i < count; i++)
			if (holes[i].shows > layer.from && holes[i].shows < layer.until) layer.until = holes[i].shows;
		for (int i = 0; i < count; i++)
			if (holes[i].shows < layer.until) kept[left++] = holes[i];
		add_orb(m, sun, kept, left, layer);
	}
}

void add_orbs(Maker *m) {
	const Ridgelines *r = &m->p->ridgelines;
	Sun suns[MOST_ORBS];
	double shades[MOST_ORBS] = {0};
	for (int i = 0; i < r->orb_count; i++) {
		const Orb *orb = &r->orbs[i];
		suns[i] = (Sun){orb, {orb->x * m->w, orb->y * m->h}, orb->size * fmin(m->w, m->h) / 2, mark_ramp(m->p, orb->tone)};
	}
	find_shades(suns, r->orb_count, shades);
	for (int i = 0; i < r->orb_count; i++) {
		Hole holes[MOST_ORBS];
		int count = 0;
		for (int k = i + 1; k < r->orb_count; k++) count += hole_of(m, &suns[i], &suns[k], &holes[count]);
		Sun shown = suns[i];
		shown.color = color_mix(suns[i].color, m->p->colors[0], shades[i]);
		add_halo(m, &suns[i]);
		add_layers_of(m, &shown, holes, count);
	}
}
