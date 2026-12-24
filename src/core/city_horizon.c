#include "city_parts.h"

/* What nearer things leave in sight of what's behind them, for a scene that stands on the ground and is seen from above,
 * taken from the front to the back. Whatever stands on the ground hides all that's under its own top edge, so all that has
 * to be known is one line across the picture, how high up it's covered so far. What of a face lies over it is seen. */

#define HAIR 1e-4        /* closer than this two places are one */
#define LEAST_AREA 0.02  /* what's seen of a face is left out when it's no larger */

/* Whether the middle one of three places is on the straight way between the others, or all but. */
static bool is_between(Vec a, Vec b, Vec c) {
	double along = hypot(c.x - a.x, c.y - a.y), off = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
	return fabs(off) <= 0.012 * fmax(along, 0.05);
}

static bool is_one(Vec a, Vec b) { return fabs(a.x - b.x) < 0.011 && fabs(a.y - b.y) < 0.011; }

Face face_of(const Vec *corners, int count) {
	Face face = {.uppers = 0};
	int left = 0, right = 0;
	double turn = 0;
	for (int i = 0; i < count; i++) {
		Vec at = corners[i], next = corners[(i + 1) % count];
		turn += at.x * next.y - next.x * at.y;
		if (at.x < corners[left].x) left = i;
		if (at.x > corners[right].x) right = i;
	}
	/* With y down the page, a way round that adds up to more than 0 is clockwise: over the top. */
	int step = turn > 0 ? 1 : count - 1;
	for (int i = left;; i = (i + step) % count) {
		face.upper[face.uppers++] = corners[i];
		if (i == right) break;
	}
	for (int i = left;; i = (i + count - step) % count) {
		face.lower[face.lowers++] = corners[i];
		if (i == right) break;
	}
	return face;
}

Horizon horizon_new(Maker *m, double min_x, double max_x, double min_y, double max_y) {
	Horizon h = {.m = m, .min_x = min_x, .max_x = max_x, .min_y = min_y};
	path_add(m, &h.line, (Vec){min_x, max_y});
	path_add(m, &h.line, (Vec){max_x, max_y});
	return h;
}

/* How high an edge is at a place, along the piece of it that starts at `a`. */
static double height_on(const Vec *a, double x) {
	double width = a[1].x - a[0].x;
	return width < HAIR ? a[1].y : a[0].y + (a[1].y - a[0].y) * (x - a[0].x) / width;
}

/* The last corner at or before a place, that has one after it. Two are over one another where it jumps. */
static int corner_before(const Horizon *h, double x) {
	int low = 0, high = h->line.n - 1;
	while (low < high) {
		int middle = (low + high + 1) / 2;
		if (h->line.p[middle].x <= x + HAIR) low = middle;
		else high = middle - 1;
	}
	return low < h->line.n - 2 ? low : h->line.n - 2;
}

Horizon horizon_part(const Horizon *whole, double from, double to) {
	Horizon h = {.m = whole->m, .min_y = whole->min_y};
	h.min_x = held(from, whole->min_x, whole->max_x);
	h.max_x = held(to, h.min_x, whole->max_x);
	int last = corner_before(whole, h.max_x) + 1;
	for (int i = corner_before(whole, h.min_x); i <= last; i++) path_add(h.m, &h.line, whole->line.p[i]);
	return h;
}

bool horizon_shows(const Horizon *h, double x, double y) {
	if (x < h->min_x || x > h->max_x || y < h->min_y) return false;
	return y < height_on(&h->line.p[corner_before(h, x)], x);
}

/* A stretch over which a face's edges and the horizon are all straight: where it starts and ends, and how high the upper
 * edge, the lower one and the horizon are there. */
typedef struct {
	double x0, x1, u0, u1, l0, l1, h0, h1, to;
	int u, l, h;
} Stretch;

static bool stretch_first(const Horizon *h, const Face *face, Stretch *s) {
	double from = fmax(face->upper[0].x, h->min_x);
	*s = (Stretch){.x1 = from, .to = fmin(face->upper[face->uppers - 1].x, h->max_x)};
	if (s->to - from < HAIR) return false;
	s->h = corner_before(h, from);
	return true;
}

static bool stretch_next(const Horizon *h, const Face *face, bool with_lower, Stretch *s) {
	double x = s->x0 = s->x1;
	if (!(x < s->to - HAIR)) return false;
	const Vec *upper = face->upper, *lower = face->lower, *line = h->line.p;
	while (s->u < face->uppers - 2 && upper[s->u + 1].x <= x + HAIR) s->u++;
	while (with_lower && s->l < face->lowers - 2 && lower[s->l + 1].x <= x + HAIR) s->l++;
	while (s->h < h->line.n - 2 && line[s->h + 1].x <= x + HAIR) s->h++;
	double next = fmin(s->to, fmin(upper[s->u + 1].x, line[s->h + 1].x));
	if (with_lower) next = fmin(next, lower[s->l + 1].x);
	if (next <= x + HAIR) next = s->to;
	s->x1 = next;
	s->u0 = height_on(&upper[s->u], x), s->u1 = height_on(&upper[s->u], next);
	if (with_lower) s->l0 = height_on(&lower[s->l], x), s->l1 = height_on(&lower[s->l], next);
	s->h0 = height_on(&line[s->h], x), s->h1 = height_on(&line[s->h], next);
	return true;
}

/* A corner of a piece, unless it's one with the last, or takes the place of one on the way to it. */
static void piece_add(Horizon *h, int first, Vec at) {
	at = (Vec){js_round(at.x * 100) / 100, js_round(at.y * 100) / 100};
	Path *out = &h->out;
	if (out->n > first && is_one(out->p[out->n - 1], at)) return;
	if (out->n > first + 1 && is_between(out->p[out->n - 2], out->p[out->n - 1], at)) out->n--;
	path_add(h->m, out, at);
}

static void piece_close(Horizon *h) {
	int first = h->out.n;
	for (int i = 0; i < h->over.n; i++) piece_add(h, first, h->over.p[i]);
	for (int i = h->under.n - 1; i >= 0; i--) piece_add(h, first, h->under.p[i]);
	h->over.n = h->under.n = 0;
	Poly piece = {h->out.p + first, h->out.n - first};
	Vec *p = piece.p;
	while (piece.n > 2 && is_one(p[0], p[piece.n - 1])) piece.n--;
	if (piece.n > 3 && is_between(p[piece.n - 2], p[piece.n - 1], p[0])) piece.n--;
	if (piece.n > 3 && is_between(p[piece.n - 1], p[0], p[1])) piece.p++, piece.n--;
	if (piece.n <= 2 || poly_area(piece) <= LEAST_AREA) {
		h->out.n = first;
		return;
	}
	if (h->seen.n == h->seen.cap) {
		Poly *grown = arena_alloc(h->m->arena, (size_t)(h->seen.cap += h->seen.cap + 16) * sizeof *grown);
		for (int i = 0; i < h->seen.n; i++) grown[i] = h->seen.v[i];
		h->seen.v = grown;
	}
	h->seen.v[h->seen.n++] = piece;
}

/* A stretch where the upper edge and what's under it are both straight. */
static void piece_on(Horizon *h, double x0, double x1, double u0, double u1, double b0, double b1) {
	double d0 = b0 - u0, d1 = b1 - u1;
	if (d0 <= HAIR && d1 <= HAIR) {
		piece_close(h);
		return;
	}
	Vec start = {x0, u0}, end = {x1, u1}, start_under = {x0, b0}, end_under = {x1, b1};
	if (d0 < -HAIR || d1 < -HAIR) {
		double t = d0 / (d0 - d1);
		Vec cross = {x0 + (x1 - x0) * t, u0 + (u1 - u0) * t};
		if (d0 < 0) {
			piece_close(h);
			start = start_under = cross;
		} else {
			path_add(h->m, &h->over, start);
			path_add(h->m, &h->over, cross);
			path_add(h->m, &h->under, start_under);
			piece_close(h);
			return;
		}
	}
	path_add(h->m, &h->over, start);
	path_add(h->m, &h->over, end);
	path_add(h->m, &h->under, start_under);
	path_add(h->m, &h->under, end_under);
}

static bool crosses(double d0, double d1) { return (d0 > HAIR && d1 < -HAIR) || (d0 < -HAIR && d1 > HAIR); }

const Polys *horizon_seen(Horizon *h, const Face *face) {
	Stretch s;
	h->seen.n = h->out.n = 0;
	if (!stretch_first(h, face, &s)) return &h->seen;
	while (stretch_next(h, face, true, &s)) {
		double d0 = s.l0 - s.h0, d1 = s.l1 - s.h1;
		if (!crosses(d0, d1)) {
			piece_on(h, s.x0, s.x1, s.u0, s.u1, fmin(s.l0, s.h0), fmin(s.l1, s.h1));
			continue;
		}
		/* The face's lower edge goes in under the horizon, or comes out from it. */
		double t = d0 / (d0 - d1), x = lerp(s.x0, s.x1, t), u = lerp(s.u0, s.u1, t), l = lerp(s.l0, s.l1, t);
		piece_on(h, s.x0, x, s.u0, u, fmin(s.l0, s.h0), l);
		piece_on(h, x, s.x1, u, s.u1, l, fmin(s.l1, s.h1));
	}
	piece_close(h);
	return &h->seen;
}

/* A corner of the line that's to take the place of a stretch of the horizon. */
static void next_add(Horizon *h, double x, double y) {
	Path *next = &h->next;
	const Vec *last = next->n ? next->p + next->n - 1 : NULL;
	if (last && fabs(last->x - x) < HAIR && fabs(last->y - y) < HAIR) return;
	if (next->n > 1) {
		double width = x - last[-1].x, share = width < HAIR ? 0 : (last->x - last[-1].x) / width;
		double on_line = last[-1].y + (y - last[-1].y) * share;
		if (width >= HAIR && fabs(on_line - last->y) < HAIR) next->n--;
	}
	path_add(h->m, next, (Vec){x, y});
}

void horizon_cover(Horizon *h, const Face *face) {
	Stretch s;
	if (!stretch_first(h, face, &s)) return;
	double from = s.x1, to = s.to;
	bool has_changed = false;
	h->next.n = 0;
	while (stretch_next(h, face, false, &s)) {
		double d0 = s.h0 - s.u0, d1 = s.h1 - s.u1;
		has_changed |= d0 > HAIR || d1 > HAIR;
		next_add(h, s.x0, fmin(s.u0, s.h0));
		if (crosses(d0, d1)) {
			double t = d0 / (d0 - d1);
			next_add(h, lerp(s.x0, s.x1, t), lerp(s.u0, s.u1, t));
		}
		next_add(h, s.x1, fmin(s.u1, s.h1));
	}
	if (!has_changed) return;
	/* The corners strictly between the two ends go, and what it was at the ends stays beside them. */
	const Vec *line = h->line.p;
	int first = corner_before(h, from), last;
	while (first > 0 && line[first].x > from - HAIR) first--;
	double before = height_on(&line[first], fmin(from, line[first + 1].x));
	bool at_start = line[first].x > from - HAIR;
	for (last = first; last < h->line.n && line[last].x < to + HAIR;) last++;
	first += !at_start;
	int beside = corner_before(h, to);
	double after = height_on(&line[beside], held(to, line[beside].x, line[beside + 1].x));
	bool jumps = from > h->min_x + HAIR && fabs(before - h->next.p[0].y) > HAIR;
	if (to < h->max_x - HAIR && fabs(after - h->next.p[h->next.n - 1].y) > HAIR) path_add(h->m, &h->next, (Vec){to, after});
	int more = h->next.n + jumps - (last - first), left = h->line.n - last;
	for (int i = 0; i < more; i++) path_add(h->m, &h->line, (Vec){0});
	Vec *into = h->line.p + first;
	memmove(into + h->next.n + jumps, h->line.p + last, (size_t)left * sizeof(Vec));
	if (jumps) *into++ = (Vec){from, before};
	memcpy(into, h->next.p, (size_t)h->next.n * sizeof(Vec));
	h->line.n = last + more + left;
}
