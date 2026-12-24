#include <string.h>

#include "opart_parts.h"

/* Bends of the plane that can lie over each other as they please and never tear or fold it: each says how fast
 * every place is pushed, and which way, and each place is carried along by all of them for the same while. */

enum { STEPS = 10, PLACES_ASIDE = 48 };

/* The push at a place, and how it changes across and down. */
typedef struct {
	double x, y, xx, xy, yx, yy;
} Push;

static Push push_at(const Bend *bends, int count, Vec at) {
	Push push = {0};
	for (const Bend *b = bends; b < bends + count; b++) {
		double dx = (at.x - b->at.x) / b->reach, dy = (at.y - b->at.y) / b->reach, strength = b->strength;
		Vec along = b->along;
		double off = dx * along.x + dy * along.y;
		double left = b->kind == WARP_ROLL ? 1 - off * off : 1 - dx * dx - dy * dy;
		if (left <= 0) continue;
		double share = pow(left, b->fall), slope = -2 * b->fall * pow(left, b->fall - 1);
		if (b->kind == WARP_ROLL) {
			double speed = strength * b->reach * off * share, change = strength * (share + off * off * slope);
			push.x += speed * along.x;
			push.y += speed * along.y;
			push.xx += change * along.x * along.x;
			push.xy += change * along.x * along.y;
			push.yx += change * along.y * along.x;
			push.yy += change * along.y * along.y;
		} else if (b->kind == WARP_BULGE) {
			push.x += strength * b->reach * dx * share;
			push.y += strength * b->reach * dy * share;
			push.xx += strength * (share + slope * dx * dx);
			push.xy += strength * slope * dx * dy;
			push.yx += strength * slope * dx * dy;
			push.yy += strength * (share + slope * dy * dy);
		} else if (b->kind == WARP_TWIRL) {
			push.x -= strength * b->reach * dy * share;
			push.y += strength * b->reach * dx * share;
			push.xx -= strength * slope * dx * dy;
			push.xy -= strength * (share + slope * dy * dy);
			push.yx += strength * (share + slope * dx * dx);
			push.yy += strength * slope * dx * dy;
		} else {
			/* It swings across the way it runs. */
			double turn = M_PI * b->waves, phase = off * turn - b->run * TAU, swing = strength * sin(phase);
			double rise = strength * cos(phase) * turn * share / b->reach;
			double change_x = rise * along.x + swing * slope * dx / b->reach, change_y = rise * along.y + swing * slope * dy / b->reach;
			push.x -= swing * share * along.y;
			push.y += swing * share * along.x;
			push.xx -= change_x * along.y;
			push.xy -= change_y * along.y;
			push.yx += change_x * along.x;
			push.yy += change_y * along.x;
		}
	}
	return push;
}

static Vec moved(Vec at, Vec by, double times) { return (Vec){at.x + by.x * times, at.y + by.y * times}; }

static Bent plus(Bent place, Bent more, double by) {
	return (Bent){moved(place.at, more.at, by), moved(place.across, more.across, by), moved(place.down, more.down, by)};
}

static Bent change_of(const Bend *bends, int count, Bent place, double by) {
	Push p = push_at(bends, count, place.at);
	return (Bent){{p.x * by, p.y * by},
		{(p.xx * place.across.x + p.xy * place.across.y) * by, (p.yx * place.across.x + p.yy * place.across.y) * by},
		{(p.xx * place.down.x + p.xy * place.down.y) * by, (p.yx * place.down.x + p.yy * place.down.y) * by}};
}

/* Where nothing bends the plane, nothing ever comes. */
static bool is_bent(const Bend *bends, int count, Vec at) {
	for (const Bend *b = bends; b < bends + count; b++) {
		double dx = at.x - b->at.x, dy = at.y - b->at.y;
		if (b->kind == WARP_ROLL ? fabs(dx * b->along.x + dy * b->along.y) < b->reach : dx * dx + dy * dy < b->reach * b->reach)
			return true;
	}
	return false;
}

Bent bend_place(const Bend *bends, int count, Vec at, bool back) {
	Bent place = {at, {1, 0}, {0, 1}};
	if (!is_bent(bends, count, at)) return place;
	const double by = (back ? -1.0 : 1.0) / STEPS;
	for (int i = 0; i < STEPS; i++) {
		Bent first = change_of(bends, count, place, by), second = change_of(bends, count, plus(place, first, 0.5), by);
		Bent third = change_of(bends, count, plus(place, second, 0.5), by), fourth = change_of(bends, count, plus(place, third, 1), by);
		place = plus(plus(plus(plus(place, first, 1.0 / 6), second, 1.0 / 3), third, 1.0 / 3), fourth, 1.0 / 6);
	}
	return place;
}

Vec bend_way(double degrees) { return (Vec){cos(degrees * M_PI / 180), sin(degrees * M_PI / 180)}; }

static double out_from(const Bend *b, Vec at) {
	double dx = (at.x - b->at.x) / b->reach, dy = (at.y - b->at.y) / b->reach;
	return b->kind == WARP_ROLL ? fabs(dx * b->along.x + dy * b->along.y) : hypot(dx, dy);
}

double bend_nearness(const Bend *b, Vec at) { return fmin(fmax(1 - out_from(b, at), 0), 1); }

double bend_hold(const Bend *b, Vec at) {
	double out = out_from(b, at);
	return pow(fmax(1 - out * out, 0), b->fall);
}

static void follow_back(Sheet *s, double x, double y) {
	Vec at = bend_place(s->bends, s->bend_count, (Vec){x, y}, true).at;
	double dx = at.x - s->middle.x, dy = at.y - s->middle.y;
	Vec flat = {dx * s->cos + dy * s->sin, dy * s->cos - dx * s->sin};
	s->shown.low = (Vec){fmin(s->shown.low.x, flat.x), fmin(s->shown.low.y, flat.y)};
	s->shown.high = (Vec){fmax(s->shown.high.x, flat.x), fmax(s->shown.high.y, flat.y)};
}

Sheet sheet_make(Maker *m, const Bend *bends, int bend_count, int turns) {
	double turn = m->p->angle * M_PI / 180;
	Sheet s = {.m = m, .bends = bends, .bend_count = bend_count, .turns = turns, .middle = {m->w / 2, m->h / 2},
		.cos = cos(turn), .sin = sin(turn), .shown = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}}};
	/* As nothing tears, what's in the picture is what's inside its edge followed back to the sheet. */
	for (int i = 0; i <= PLACES_ASIDE; i++) {
		double x = m->w * ((double)i / PLACES_ASIDE), y = m->h * ((double)i / PLACES_ASIDE);
		follow_back(&s, x, 0);
		follow_back(&s, x, m->h);
		follow_back(&s, 0, y);
		follow_back(&s, m->w, y);
	}
	return s;
}

/* --- Outlines on the page --- */

void loop_start(Sheet *s, Vec at) {
	s->making.start = at;
	s->making.n = 0;
}

void loop_add(Sheet *s, Piece piece) {
	Loop *loop = &s->making;
	if (loop->n == loop->room) {
		int room = loop->room ? loop->room * 2 : 256;
		Piece *grown = arena_alloc(s->m->arena, (size_t)room * sizeof(Piece));
		if (loop->n) memcpy(grown, loop->pieces, (size_t)loop->n * sizeof(Piece));
		loop->pieces = grown;
		loop->room = room;
	}
	loop->pieces[loop->n++] = piece;
}

Loop loop_kept(Sheet *s) {
	Loop kept = s->making;
	kept.pieces = arena_alloc(s->m->arena, (size_t)kept.n * sizeof(Piece));
	memcpy(kept.pieces, s->making.pieces, (size_t)kept.n * sizeof(Piece));
	return kept;
}

static void take(Box *box, Vec at) {
	*box = (Box){{fmin(box->low.x, at.x), fmin(box->low.y, at.y)}, {fmax(box->high.x, at.x), fmax(box->high.y, at.y)}};
}

bool loop_shows(const Loop *loop, Box box) {
	Box round = {loop->start, loop->start};
	Vec from = loop->start;
	for (int i = 0; i < loop->n; i++) {
		const Piece *piece = &loop->pieces[i];
		if (piece->curved) {
			take(&round, moved(from, piece->out, 1));
			take(&round, moved(piece->to, piece->into, 1));
		}
		take(&round, piece->to);
		from = piece->to;
	}
	return round.high.x > box.low.x && round.low.x < box.high.x && round.high.y > box.low.y && round.low.y < box.high.y;
}

void ink_add(Sheet *s, Inked inked) {
	if (s->count == s->room) {
		int room = s->room ? s->room * 2 : 256;
		Inked *grown = arena_alloc(s->m->arena, (size_t)room * sizeof(Inked));
		if (s->count) memcpy(grown, s->inked, (size_t)s->count * sizeof(Inked));
		s->inked = grown;
		s->room = room;
	}
	s->inked[s->count++] = inked;
}
