#include "oneline_parts.h"

/* A line whose width changes along it can't be stroked, so its outline is filled: down one side of it and back
 * up the other. Linjal's widthProfile.ts, for a line whose points say how wide it is there. */

#define OUTLINE_SLACK 0.08     /* how far off the outline may be */
#define ARC_STEP (M_PI / 10)
#define HARDLY_TURNS 0.35      /* two pieces that turn by less than this meet in one point a side */
#define MITER_WIDEST (M_PI * 0.84)

typedef struct {
	Vec at, heading; /* the way the curve itself runs, at the ends of an open line */
	double half;     /* of the line's width here */
	bool has_heading;
} Spot;

typedef struct {
	Spot *v;
	int n;
	bool miters;
	int smooth_from; /* corners from this one on, and as far from the end, are one point if they hardly turn */
} Spots;

static double length_of(Vec v) { return hypot(v.x, v.y); }

/* Which way a curve sets off from one of its ends, 1 long. */
static Vec heading_from(Vec start, Vec a, Vec b, Vec c) {
	Vec to = distance(a, start) > 1e-6 ? a : distance(b, start) > 1e-6 ? b : distance(c, start) > 1e-6 ? c : start;
	double length = distance(to, start);
	return length > 0 ? (Vec){(to.x - start.x) / length, (to.y - start.y) / length} : (Vec){0, 0};
}

/* How many straight pieces a curve takes for a line that's `half` wide to either side of it. */
static int pieces_of(const Curve *curve, double half) {
	double total = 0, turn = 0;
	Vec before = {0, 0};
	bool any = false;
	for (int i = 0; i < 3; i++) {
		Vec side = {curve->p[i + 1].x - curve->p[i].x, curve->p[i + 1].y - curve->p[i].y};
		double length = length_of(side);
		total += length;
		if (length <= 1e-6) continue;
		if (any) turn += fabs(atan2(before.x * side.y - before.y * side.x, before.x * side.x + before.y * side.y));
		before = side;
		any = true;
	}
	return (int)clamp(ceil(sqrt((total + half * turn) * turn / (8 * OUTLINE_SLACK))), 1, 60);
}

/* A line as points close enough together to stand for its curves, without doubles, and with room for one more
 * at either end. */
static Spots spots_of(Arena *arena, const Strand *strand, double half) {
	int room = 3;
	for (int i = 0; i < strand->count; i++) room += pieces_of(&strand->curves[i], half) + 1;
	Spots spots = {.v = arena_alloc(arena, (size_t)room * sizeof(Spot))};
	spots.v++;
	for (int i = 0; i < strand->count; i++) {
		const Curve *curve = &strand->curves[i];
		int pieces = pieces_of(curve, half);
		double from = strand->shares[i], to = strand->shares[i + 1];
		for (int k = 0; k <= pieces; k++) {
			Vec at = curve_at(curve, (double)k / pieces);
			if (spots.n && distance(at, spots.v[spots.n - 1].at) <= 1e-6) continue;
			spots.v[spots.n++] = (Spot){.at = at, .half = half * (from + (to - from) * k / pieces)};
		}
	}
	if (!strand->closed && spots.n > 1) {
		const Vec *a = strand->curves[0].p, *b = strand->curves[strand->count - 1].p;
		Spot *first = &spots.v[0], *last = &spots.v[spots.n - 1];
		Vec back = heading_from(b[3], b[2], b[1], b[0]);
		first->heading = heading_from(a[0], a[1], a[2], a[3]);
		last->heading = (Vec){-back.x, -back.y};
		first->has_heading = last->has_heading = true;
	}
	return spots;
}

/* Points round a middle from one direction on by `sweep`, without its ends. */
static void add_arc(Maker *m, Path *path, Vec middle, double radius, double from, double sweep) {
	int count = (int)fmax(ceil(fabs(sweep) / ARC_STEP), 1);
	for (int i = 1; i < count; i++) {
		double angle = from + sweep * i / count;
		path_add(m, path, (Vec){middle.x + cos(angle) * radius, middle.y + sin(angle) * radius});
	}
}

/* The gap on the outside of a turn, from the side of the piece before it to that of the one after. */
static void add_corner(Maker *m, Path *path, const Spot *a, Vec last, Vec normal, bool miters) {
	double start = atan2(last.y - a->at.y, last.x - a->at.x), sweep = atan2(normal.y, normal.x) - start;
	while (sweep > M_PI) sweep -= M_PI * 2;
	while (sweep < -M_PI) sweep += M_PI * 2;
	if (!miters) {
		add_arc(m, path, a->at, a->half, start, sweep);
	} else if (fabs(sweep) < MITER_WIDEST) {
		double reach = a->half / cos(sweep / 2), angle = start + sweep / 2;
		path_add(m, path, (Vec){a->at.x + cos(angle) * reach, a->at.y + sin(angle) * reach});
	}
}

/* One side of a line: to the left of the way it runs for `side` 1, to the right for -1. */
static Path side_of(Maker *m, const Spots *spots, int side) {
	Path path = {0};
	for (int i = 0; i + 1 < spots->n; i++) {
		const Spot *a = &spots->v[i], *b = &spots->v[i + 1];
		double length = distance(a->at, b->at);
		Vec normal = {-(b->at.y - a->at.y) / length * side, (b->at.x - a->at.x) / length * side}, from = normal, to = normal;
		if (a->has_heading && i == 0) from = (Vec){-a->heading.y * side, a->heading.x * side};
		if (b->has_heading && i + 2 == spots->n) to = (Vec){-b->heading.y * side, b->heading.x * side};
		bool joined = false;
		if (path.n && a->half > 1e-6 && i >= spots->smooth_from && i < spots->n - spots->smooth_from) {
			Vec *last = &path.p[path.n - 1];
			double x = (last->x - a->at.x) / a->half, y = (last->y - a->at.y) / a->half, straight = x * normal.x + y * normal.y;
			joined = straight > cos(HARDLY_TURNS);
			if (joined) {
				/* Where the two pieces' sides cross, on the line halfway between them. */
				double by = a->half / (1 + straight);
				*last = (Vec){a->at.x + (x + normal.x) * by, a->at.y + (y + normal.y) * by};
			}
		}
		if (!joined) {
			if (i > 0 && a->half > 1e-6 && path.n) {
				Vec before = a[-1].at;
				double turn = (a->at.x - before.x) * (b->at.y - a->at.y) - (a->at.y - before.y) * (b->at.x - a->at.x);
				if (turn * side < 0) add_corner(m, &path, a, path.p[path.n - 1], normal, spots->miters);
			}
			path_add(m, &path, (Vec){a->at.x + from.x * a->half, a->at.y + from.y * a->half});
		}
		path_add(m, &path, (Vec){b->at.x + to.x * b->half, b->at.y + to.y * b->half});
	}
	return path;
}

/* Past the end of a line, from its left side round to its right. */
static void add_cap(Maker *m, Path *path, const Spot *end, const Spot *before, enum Cap cap) {
	double heading = atan2(end->at.y - before->at.y, end->at.x - before->at.x), half = end->half;
	if (half <= 1e-6 || cap == CAP_BUTT) return;
	if (cap == CAP_ROUND) {
		add_arc(m, path, end->at, half, heading + M_PI / 2, -M_PI);
		return;
	}
	Vec on = {cos(heading) * half, sin(heading) * half};
	path_add(m, path, (Vec){end->at.x - on.y + on.x, end->at.y + on.x + on.y});
	path_add(m, path, (Vec){end->at.x + on.y + on.x, end->at.y - on.x + on.y});
}

static void add_whole(Maker *m, Item *item, const Path *path) {
	if (path->n >= 3) add_outline(m, item, path);
}

/* A line that's open, or a dash of one. */
static void add_open(Maker *m, Maker *own, Item *item, const Spots *spots, enum Cap cap) {
	Path path = side_of(own, spots, 1), right = side_of(own, spots, -1);
	add_cap(own, &path, &spots->v[spots->n - 1], &spots->v[spots->n - 2], cap);
	for (int i = right.n - 1; i >= 0; i--) path_add(own, &path, right.p[i]);
	add_cap(own, &path, &spots->v[0], &spots->v[1], cap);
	add_whole(m, item, &path);
}

/* A line cut into dashes that are as wide as the whole of it is where they lie. */
static void add_dashes(Maker *m, Maker *own, Item *item, const Spots *spots, const Strand *strand, enum Cap cap) {
	Spots dash = *spots;
	const double whole = strand->dash + fmax(strand->gap, 0.01);
	double start = -fmod(fmod(strand->dash_from, whole) + whole, whole), along = 0;
	dash.v = arena_alloc(own->arena, (size_t)spots->n * 2 * sizeof(Spot));
	dash.n = 0;
	for (int i = 0; i + 1 < spots->n; i++) {
		const Spot *a = &spots->v[i], *b = &spots->v[i + 1];
		const double length = distance(a->at, b->at), end = along + length;
		for (; start < end; start += whole) {
			const double from = fmax(start, along), to = fmin(start + strand->dash, end);
			for (int k = dash.n > 0; to > from && k < 2; k++) {
				double t = ((k ? to : from) - along) / length;
				dash.v[dash.n++] = t <= 0 ? *a : t >= 1 ? *b : (Spot){.at = lerp_vec(a->at, b->at, t), .half = lerp(a->half, b->half, t)};
			}
			if (start + strand->dash > end) break; /* it goes on along the next piece */
			if (dash.n > 1) add_open(m, own, item, &dash, cap);
			dash.n = 0;
		}
		along = end;
	}
	if (dash.n > 1) add_open(m, own, item, &dash, cap);
}

void add_strand(Maker *m, Arena *scratch, Item *item, const Strand *strand, double half, enum Cap cap, bool miters) {
	/* What's worked on the way isn't kept. */
	Maker own = {.arena = scratch};
	Spots spots = spots_of(scratch, strand, half);
	if (spots.n < (strand->closed ? 3 : 2)) return; /* too small to have a side */
	spots.miters = miters;
	spots.smooth_from = strand->closed && strand->dash <= 0 ? 2 : 1;
	if (strand->dash > 0) {
		add_dashes(m, &own, item, &spots, strand, cap);
		return;
	}
	if (strand->closed) {
		/* Round and round: the corner where it meets itself is joined like any other. */
		Spot first = spots.v[1], last = spots.v[spots.n - 2];
		spots.v[-1] = last;
		spots.v[spots.n] = first;
		spots.v--;
		spots.n += 2;
		for (int side = 1; side >= -1; side -= 2) {
			Path path = side_of(&own, &spots, side);
			path.p += 2;
			path.n -= 3;
			for (int i = 0, k = path.n - 1; side < 0 && i < k; i++, k--) {
				Vec kept = path.p[i];
				path.p[i] = path.p[k];
				path.p[k] = kept;
			}
			add_whole(m, item, &path);
		}
		return;
	}
	add_open(m, &own, item, &spots, cap);
}
