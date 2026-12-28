#include <stdlib.h>
#include <string.h>

#include "coral_parts.h"

/* Linjal's Coral: closed lines that grow, and fold because they can't touch. */

enum { IN_MIDDLE, STREWN, IN_ROWS, ON_FLOOR };
/* What a style is, in hundredths. Settings of the same name go on from there. */
typedef struct {
	uint8_t from, layout, grows, coloring, symmetry, layers, bristles, size;
	int16_t reach, inset, fold; /* `fold`: how much wider its folds are than the setting says, if not as wide */
} Look;
static const Look LOOKS[CORAL_STYLES] = {
	[CORAL_PLAIN] = {FROM_CIRCLE, IN_MIDDLE, .size = 20, .reach = 85, .inset = -13, .coloring = CORAL_TINTED_OUTWARD},
	[CORAL_BRAIN] = {FROM_CIRCLE, IN_MIDDLE, .size = 50, .reach = 260, .inset = -12},
	[CORAL_COLONY] = {FROM_CIRCLE, STREWN, .size = 8, .reach = 105, .inset = -13, .coloring = CORAL_TINTED_EACH},
	[CORAL_SNOWFLAKE] = {FROM_STAR, IN_MIDDLE, .size = 30, .reach = 62, .inset = -13, .symmetry = 6, .grows = GROWS_AT_TIPS, .coloring = CORAL_TINTED_OUTWARD, .fold = 170},
	[CORAL_POLYPS] = {FROM_CIRCLE, IN_MIDDLE, .size = 20, .reach = 75, .inset = -13, .bristles = 70, .coloring = CORAL_TINTED_OUTWARD, .fold = 180},
	[CORAL_AGES] = {FROM_CIRCLE, IN_MIDDLE, .size = 20, .reach = 100, .inset = -13, .layers = 5, .fold = 130},
	[CORAL_RING] = {FROM_RING, IN_MIDDLE, .size = 62, .reach = 60},
	[CORAL_HEART] = {FROM_HEART, IN_MIDDLE, .size = 62, .reach = 45},
	[CORAL_REEF] = {FROM_BAR, ON_FLOOR, .size = 100, .reach = 150, .inset = -5, .grows = GROWS_ALONG, .coloring = CORAL_TINTED_EACH},
	[CORAL_RIPPLES] = {FROM_BAR, IN_ROWS, .size = 100, .reach = 105, .inset = -13, .coloring = CORAL_TINTED_EACH},
	[CORAL_FRAME] = {FROM_FRAME, IN_MIDDLE, .size = 80, .reach = 75},
	[CORAL_BEADS] = {FROM_CIRCLE, STREWN, .size = 9, .reach = 95, .inset = -13, .coloring = CORAL_TINTED_EACH},
	[CORAL_SMALL] = {FROM_CIRCLE, IN_MIDDLE, .size = 10, .reach = 10},
};
#define OF(value) ((double)(value) / 100)

static const double APART = 1.35; /* how far lines keep apart, next to a fold's width */
enum { MOST_POINTS = 8000 };      /* past as many as it can have, its folds are made wider */
enum { MOST_STARTING = 16000 };   /* and what's put in by hand has no more in all, as it starts */
static const double MOST_LOOKS = 3e8; /* places asked about for bristles: a link can crowd them all into one */

static double between(double x, double low, double high) { return fmin(fmax(x, low), high); }
static double part_way(double from, double to, double share) { return from + (to - from) * share; }

/* --- What starts to grow, and how it will --- */

typedef struct {
	Maker *m;
	CoralBed bed;
	double spacing;
	int starting;
	struct {
		Vec at;
		double radius;
	} *taken;
	int taken_count;
} Start;

/* Outlines from -0.5 to 0.5 each way, going round: how many places each has. */
static int outline_of(int kind, int arms, int which, Vec *out) {
	static const Vec SQUARE[] = {{-0.45, -0.45}, {0.45, -0.45}, {0.45, 0.45}, {-0.45, 0.45}}, TRIANGLE[] = {{0, -0.52}, {0.5, 0.36}, {-0.5, 0.36}},
		BAR[] = {{-0.5, -0.09}, {0.5, -0.09}, {0.5, 0.09}, {-0.5, 0.09}};
	int n = 0;
	switch (kind) {
	case FROM_SQUARE: memcpy(out, SQUARE, sizeof SQUARE); return 4;
	case FROM_TRIANGLE: memcpy(out, TRIANGLE, sizeof TRIANGLE); return 3;
	case FROM_BAR: memcpy(out, BAR, sizeof BAR); return 4;
	case FROM_STAR:
		for (; n < arms * 2; n++) {
			const Vec at = coral_turn((double)n / (arms * 2) - 0.25);
			const double far = n % 2 ? 0.24 : 0.55;
			out[n] = (Vec){at.x * far, at.y * far};
		}
		return n;
	case FROM_HEART:
		for (; n < 80; n++) {
			const Vec at = coral_turn(n / 80.0);
			const double c = at.x, s = at.y, twice = 2 * c * c - 1, thrice = 4 * c * c * c - 3 * c, four = 2 * twice * twice - 1;
			out[n] = (Vec){16 * s * s * s / 33, -(13 * c - 5 * twice - 2 * thrice - four) / 33 - 0.07};
		}
		return n;
	default:
		for (; n < 96; n++) {
			const Vec at = coral_turn(n / 96.0);
			const double radius = which ? 0.36 : 0.5;
			out[n] = (Vec){at.x * radius, at.y * radius};
		}
		return n;
	}
}

/* An outline with a point about every so far of its way round, as many as `by` goes into, as one more line. */
static void add_loop(Start *s, const Vec *outline, int sides, int by, int owner, bool is_hole) {
	double lengths[98], whole = 0;
	for (int i = 0; i < sides; i++) {
		const Vec a = outline[i], b = outline[(i + 1) % sides];
		whole += lengths[i] = sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
	}
	const int count = (int)fmax(js_round(whole / s->spacing / by), ceil(6.0 / by)) * by;
	if ((s->starting += count) > MOST_STARTING) return;
	CoralLoop *loop = &s->bed.loops[s->bed.loop_count++];
	*loop = (CoralLoop){arena_alloc(s->m->arena, (size_t)count * sizeof(Vec)), count, owner, is_hole};
	double gone = 0;
	for (int i = 0, side = 0; i < count; i++) {
		const double wanted = (double)i / count * whole;
		while (side < sides - 1 && gone + lengths[side] <= wanted) gone += lengths[side++];
		const double share = lengths[side] > 0 ? (wanted - gone) / lengths[side] : 0;
		const Vec a = outline[side], b = outline[(side + 1) % sides];
		loop->spots[i] = (Vec){part_way(a.x, b.x, share), part_way(a.y, b.y, share)};
	}
}

static int add_middle(Start *s, Vec at) {
	s->bed.middles[s->bed.middle_count] = at;
	return s->bed.middle_count++;
}

static void add_start(Start *s, int kind, Vec at, double size, Vec turn, bool is_kept) {
	const double radius = size / 2 * (kind == FROM_SQUARE || kind == FROM_STAR ? 1.2 : 1);
	for (int i = 0; i < s->taken_count && !is_kept; i++) {
		const double dx = at.x - s->taken[i].at.x, dy = at.y - s->taken[i].at.y, room = radius + s->taken[i].radius + s->bed.apart;
		if (dx * dx + dy * dy <= room * room) return;
	}
	s->taken[s->taken_count].at = at, s->taken[s->taken_count++].radius = radius;
	const int owner = add_middle(s, at), symmetry = s->bed.symmetry;
	for (int k = 0; k < (kind == FROM_RING ? 2 : 1); k++) {
		Vec outline[98];
		const int n = outline_of(kind, symmetry > 2 ? symmetry : 5, k, outline);
		for (int i = 0; i < n; i++) {
			const Vec o = outline[i];
			outline[i] = (Vec){at.x + (o.x * turn.x - o.y * turn.y) * size, at.y + (o.x * turn.y + o.y * turn.x) * size};
		}
		add_loop(s, outline, n, symmetry, owner, k);
	}
}

static void add_box(Start *s, Vec middle, double w, double h, bool is_hole) {
	const Vec box[] = {{middle.x - w, middle.y - h}, {middle.x + w, middle.y - h}, {middle.x + w, middle.y + h}, {middle.x - w, middle.y + h}};
	add_loop(s, box, 4, s->bed.symmetry, add_middle(s, middle), is_hole);
}

/* Each as far from the others as the best of a few throws gets it. */
static void strew(Start *s, Rng *rng, int from, double large, double by) {
	const Pattern *p = s->m->p;
	const CoralBed *b = &s->bed;
	for (int i = 0; i < p->count; i++) {
		const double much = rng_next(rng), size = large * part_way(0.6, 1.5, much * much);
		const Vec turn = coral_turn(p->angle / 360 + rng_next(rng));
		Vec best = b->heart;
		double most = -1;
		for (int k = 0; k < 12; k++) {
			Vec at;
			at.x = part_way(b->least.x + by, b->past.x - by, rng_next(rng));
			at.y = part_way(b->least.y + by, b->past.y - by, rng_next(rng));
			double far = b->unit * 9;
			for (int j = 0; j < s->taken_count; j++) {
				const double dx = at.x - s->taken[j].at.x, dy = at.y - s->taken[j].at.y;
				far = fmin(far, sqrt(dx * dx + dy * dy) - s->taken[j].radius);
			}
			if (far > most) best = at, most = far;
		}
		add_start(s, from, best, size, from == FROM_CIRCLE ? coral_turn(p->angle / 360) : turn, false);
	}
}

/* Bars from side to side, one above the other. */
static void lay_rows(Start *s, double tall) {
	enum { SIDES = 48 };
	const CoralBed *b = &s->bed;
	const int count = (int)s->m->p->count;
	const double thick = fmax(fmin(tall / count * 0.24, b->unit * 0.05) * b->own->start_size, b->apart * 0.8);
	const double from = b->least.x + b->apart * 0.3, to = b->past.x - b->apart * 0.3;
	for (int i = 0; i < count; i++) {
		const double y = part_way(b->least.y, b->past.y, (i + 0.5) / count);
		Vec bar[2 * (SIDES + 1)];
		for (int k = 0; k <= SIDES; k++) {
			const double wave = coral_turn((double)k / SIDES * 1.5 + i * 0.37).y;
			bar[k] = (Vec){part_way(from, to, (double)k / SIDES), y - thick / 2 + wave * thick * 0.6};
			bar[2 * SIDES + 1 - k] = (Vec){bar[k].x, bar[k].y + thick};
		}
		add_loop(s, bar, 2 * (SIDES + 1), b->symmetry, add_middle(s, (Vec){b->heart.x, y}), false);
	}
}

static void bed_make(Start *s) {
	Maker *m = s->m;
	const Pattern *p = m->p;
	const Coral *own = &p->coral;
	const Look *look = &LOOKS[p->variant];
	CoralBed *b = &s->bed;
	const double w = m->w, h = m->h, unit = fmin(w, h), inset = fmin(own->inset, own->inset < 0 ? own->inset : 0.45) + OF(look->inset);
	b->own = own, b->unit = unit, b->heart = (Vec){w / 2, h / 2}, b->seed = p->seed;
	b->least = (Vec){inset * unit, inset * unit}, b->past = (Vec){w - inset * unit, h - inset * unit};
	const double wide = b->past.x - b->least.x, tall = b->past.y - b->least.y, reach = between(own->reach * OF(look->reach), 0.01, 1.25);
	/* What each point has to itself once everything has settled, as measured: any nearer and there'd be too many. */
	const double least = sqrt(w * h * 0.82 * reach / (MOST_POINTS * 0.137));
	b->apart = fmax(fmax(p->size * APART * (look->fold ? OF(look->fold) : 1), 1), least);
	s->spacing = b->apart * 0.4;
	b->symmetry = own->symmetry > 1 ? (int)own->symmetry : look->symmetry ? look->symmetry : 1;
	const Vec turned = coral_turn(p->angle / 360);
	b->up = (Vec){turned.y, -turned.x};
	const size_t room = (size_t)p->count + MOST_CORAL_PIECES + 1;
	b->middles = arena_alloc(m->arena, room * sizeof(Vec));
	b->loops = arena_alloc(m->arena, (room * 2 + MOST_CORAL_PIECES) * sizeof(CoralLoop));
	s->taken = arena_alloc(m->arena, room * sizeof *s->taken);

	/* What's put there by hand comes first, so the style's own keep clear of it. */
	for (int i = 0; i < own->piece_count; i++) {
		const CoralPiece *piece = &own->pieces[i];
		const Vec at = {piece->x * w, piece->y * h};
		if (piece->kind == CORAL_PIECE_STONE) {
			b->stones[b->stone_count].at = at, b->stones[b->stone_count++].radius = piece->size * unit / 2;
			s->taken[s->taken_count].at = at, s->taken[s->taken_count++].radius = piece->size * unit / 2;
		} else {
			add_start(s, piece->kind + 1, at, fmax(piece->size * unit, b->apart * 1.2), coral_turn(piece->turn / 360), true);
		}
	}
	const int from = own->starts_from == FROM_AUTO || look->from == FROM_FRAME ? look->from : own->starts_from;
	const double large = fmax(OF(look->size) * own->start_size * unit, b->apart * 1.2);
	Rng rng = rng_make((double)p->seed * 61 + 5);
	if (from == FROM_FRAME) {
		/* Only the opening grows: what's round it is the picture's own edge. */
		const double share = between(OF(look->size) * own->start_size, 0.1, 0.96);
		add_box(s, b->heart, wide / 2 * share, tall / 2 * share, true);
	} else if (look->layout == IN_MIDDLE) {
		add_start(s, from, b->heart, large, turned, true);
	} else if (look->layout == STREWN) {
		strew(s, &rng, from, large, fmin(fmin(sqrt(wide * tall * fmin(reach, 1) / p->count / 3.141592653589793) * 0.7, wide * 0.3), tall * 0.3));
	} else if (look->layout == ON_FLOOR) {
		/* Low ones side by side on the ground, which rise. */
		const double each = wide / p->count;
		for (int i = 0; i < p->count; i++) {
			const double across = fmax(each * part_way(0.35, 0.7, rng_next(&rng)), b->apart * 1.5) * fmin(own->start_size, 1.6);
			const double up = fmax(tall * 0.07 * own->start_size, b->apart * 0.8);
			const double x = b->least.x + each * (i + 0.5 + (rng_next(&rng) - 0.5) * 0.3);
			add_box(s, (Vec){x, b->past.y - up / 2}, across / 2, up / 2, false);
		}
	} else {
		lay_rows(s, tall);
	}
	/* A stone that a coral started round is a hole in it. */
	for (int i = 0; i < b->stone_count; i++) {
		const Vec at = b->stones[i].at;
		int around = 0;
		while (around < b->loop_count && (b->loops[around].is_hole || !contour_holds(&(Contour){b->loops[around].spots, b->loops[around].n, true}, at))) around++;
		if (around == b->loop_count) continue;
		Vec hole[96];
		const int n = outline_of(FROM_CIRCLE, 5, 0, hole);
		const double radius = b->stones[i].radius + b->apart * 0.45;
		for (int k = 0; k < n; k++) hole[k] = (Vec){at.x + hole[k].x * 2 * radius, at.y + hole[k].y * 2 * radius};
		add_loop(s, hole, n, 1, b->loops[around].owner, true);
	}
	b->grows = own->grows_at ? own->grows_at : look->grows;
	b->is_floor = look->layout == ON_FLOOR;
	b->patches = noise_make(m->arena, p->seed + 5.0, unit * 0.32, 0.2);
	b->soil = noise_make(m->arena, p->seed + 4.0, unit * 0.45, 0);
	for (int i = 0; i < 2; i++) b->flows[i] = noise_make(m->arena, p->seed + 6.0 + i, unit * 0.5 * own->current_size, 0.1);
	b->most = (int)js_round(fmin(MOST_POINTS * (least / b->apart) * (least / b->apart), MOST_POINTS));
	b->middle = b->middle_count ? b->middles[0] : b->heart;
	/* It repeats itself only by itself, from something that's the same all the way round. */
	if (b->middle_count != 1 || b->stone_count || (from != FROM_CIRCLE && from != FROM_RING && from != FROM_STAR)) b->symmetry = 1;
}

/* --- How it's drawn --- */

/* A line at an age as it's drawn: made fatter or thinner, rippled and swayed. */
typedef struct {
	Vec *spots, *out; /* and which way is out of it, there */
	int n, owner;
	bool is_hole;
} Line;

typedef struct {
	Maker *m;
	const CoralBed *bed;
	const Look *look;
	double time, fatness, looks;
	Noise where_to, how_far;
	bool flips_x, flips_y;
	const int *color_of; /* each coral's */
	Path path;
} Drawing;

static Line *lines_at(const Drawing *d, const CoralStage *stage) {
	const CoralBed *b = d->bed;
	const Coral *own = b->own;
	Arena *arena = d->m->arena;
	Line *lines = arena_alloc(arena, (size_t)b->loop_count * sizeof *lines);
	for (int loop = 0; loop < b->loop_count; loop++) {
		const int n = stage->starts[loop + 1] - stage->starts[loop];
		const double *xs = stage->xs + stage->starts[loop], *ys = stage->ys + stage->starts[loop];
		Line *line = &lines[loop];
		*line = (Line){arena_alloc(arena, (size_t)n * sizeof(Vec)), arena_alloc(arena, (size_t)n * sizeof(Vec)), n, b->loops[loop].owner, b->loops[loop].is_hole};
		const Vec from = b->middles[line->owner];
		/* Which way is out depends on which way it goes round. */
		double area = 0;
		for (int k = 0; k < n; k++) area += xs[k] * ys[(k + 1) % n] - xs[(k + 1) % n] * ys[k];
		const double side = (area > 0 ? 1 : -1) * (line->is_hole ? -1 : 1);
		for (int k = 0; k < n; k++) {
			const int i = (k + n - 1) % n, j = (k + 1) % n;
			const double x = xs[k], y = ys[k], dx = xs[j] - xs[i], dy = ys[j] - ys[i], length = js_hypot(dx, dy), far = length != 0 ? length : 1;
			const Vec out = {dy / far * side, -dx / far * side};
			const double run = js_hypot(x - from.x, y - from.y) / (own->ripple_length * b->unit * 0.5), wave = sin((run - d->time) * TAU) * own->ripple;
			const double by = (d->fatness * 0.26 + wave * 0.12 * (1 - fabs(d->fatness) * 0.6)) * b->apart;
			const double angle = (noise_at(&d->where_to, x, y) * 3 + d->time) * TAU, sways = own->sway * noise_at(&d->how_far, x, y) * b->apart * 0.5;
			line->spots[k] = (Vec){x + out.x * by + cos(angle) * sways, y + out.y * by + sin(angle) * sways};
			line->out[k] = out;
		}
	}
	return lines;
}

static Vec shown(const Drawing *d, double x, double y) { return (Vec){d->flips_x ? d->m->w - x : x, d->flips_y ? d->m->h - y : y}; }

/* The colours across the picture, or out from a coral's middle, over what they're of. */
static const Paint *paint_over(const Drawing *d, Vec least, Vec most, bool is_outward) {
	const Pattern *p = d->m->p;
	const int marks = mark_count(p);
	Paint *paint = arena_alloc(d->m->arena, sizeof *paint);
	Stop *stops = arena_alloc(d->m->arena, (size_t)marks * sizeof *stops);
	for (int i = 0; i < marks; i++) stops[i] = (Stop){(double)i / (marks - 1), mark_colors(p)[i]};
	const Vec size = {most.x - least.x, most.y - least.y};
	*paint = (Paint){.radial = is_outward, .stops = stops, .count = marks};
	if (is_outward) {
		paint->from = (Vec){least.x + size.x * 0.5, least.y + size.y * 0.5}, paint->radius = fmax(fmax(size.x, size.y) * 0.5, 0.01);
		return paint;
	}
	const double way = p->angle / 360 * TAU, c = cos(way), s = sin(way), run = fabs(c) * d->m->w + fabs(s) * d->m->h;
	Vec ends[2];
	for (int i = 0; i < 2; i++)
		ends[i] = (Vec){least.x + size.x * (js_round((0.5 + c * (i - 0.5) * run / d->m->w) * 1e6) / 1e6),
			least.y + size.y * (js_round((0.5 + s * (i - 0.5) * run / d->m->h) * 1e6) / 1e6)};
	paint->from = ends[0], paint->to = ends[1];
	return paint;
}

/* Lines of the corals of one colour, or of all of them if that's below 0, as a shape. `coloring` is how its paint goes, if it's
 * not in one colour. */
static void add_shape(Drawing *d, const Line *lines, int only, Rgba color, int coloring, bool is_ink, double shift) {
	Maker *m = d->m;
	const Pattern *p = m->p;
	const bool is_opening = d->look->from == FROM_FRAME;
	Polys drawn = {0}, grown;
	Vec least = {INFINITY, INFINITY}, most = {-INFINITY, -INFINITY};
	if (is_opening) {
		const Vec box[] = {{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}};
		polys_add(m->arena, &drawn, box, 4);
		least = box[0], most = box[2];
	}
	for (int i = 0; i < d->bed->loop_count; i++) {
		const Line *line = &lines[i];
		if (only >= 0 && d->color_of[line->owner] != only) continue;
		Vec *spots = arena_alloc(m->arena, (size_t)line->n * sizeof(Vec));
		for (int k = 0; k < line->n; k++) spots[k] = shown(d, line->spots[k].x + shift * 0.7, line->spots[k].y + shift);
		Path *path = &d->path;
		path->n = 0;
		for (int k = 0; k < line->n; k++) {
			Vec out, into;
			const Vec a = spots[k], b = spots[(k + 1) % line->n];
			line_handles(spots, line->n, true, k, &out, &into);
			path_curve(m, path, a, out, into, b);
			/* As far as Linjal takes a shape to reach. */
			const Vec reached[3] = {a, {a.x + (out.x - a.x) / 1.5, a.y + (out.y - a.y) / 1.5}, {b.x + (into.x - b.x) / 1.5, b.y + (into.y - b.y) / 1.5}};
			for (int e = 0; e < 3; e++) {
				least = (Vec){fmin(least.x, reached[e].x), fmin(least.y, reached[e].y)};
				most = (Vec){fmax(most.x, reached[e].x), fmax(most.y, reached[e].y)};
			}
		}
		/* A hole goes round the other way. */
		if (line->is_hole != (poly_signed_area((Poly){path->p, path->n}) < 0))
			for (int a = 0, b = path->n - 1; a < b; a++, b--) {
				const Vec kept = path->p[a];
				path->p[a] = path->p[b], path->p[b] = kept;
			}
		polys_add(m->arena, &drawn, path->p, path->n);
	}
	if (!drawn.n) return;
	grown = is_opening ? (Polys){drawn.v + 1, drawn.n - 1, 0} : drawn; /* there's no line round the picture */
	const Paint *paint = coloring ? paint_over(d, least, most, coloring == CORAL_TINTED_OUTWARD) : NULL;
	if (d->bed->own->drawn_as == CORAL_LINES && is_ink) {
		add_lines(m, grown, T_APART, own_line(p, color), p->line_width)->paint = p->finish.has_line_color ? NULL : paint;
		return;
	}
	const Rgba black = {0, 0, 0, 255}, edge = own_line(p, color_mix(p->colors[0], black, 0.55));
	const enum Side side = p->has_lines ? p->finish.side : S_CENTER;
	if (side == S_OUTSIDE) add_lines(m, grown, T_APART, edge, p->line_width)->width *= 2;
	Item *item = add_item(m, I_FILL, color);
	item->shape = drawn, item->paint = paint;
	/* To one side of its edge the ink keeps a line of its own as well, as in Linjal. */
	if (side != S_CENTER && is_ink) add_lines(m, grown, T_APART, own_line(p, color_mix(mark_colors(p)[0], black, 0.45)), p->line_width);
	if (!p->has_lines || side == S_OUTSIDE) return;
	Item *line = add_lines(m, grown, T_APART, edge, p->line_width);
	if (side == S_CENTER) return;
	Polys *within = arena_alloc(m->arena, sizeof *within);
	*within = drawn;
	line->width *= 2, line->within = within;
}

static void add_beads(Drawing *d, const Line *lines, int age, int color) {
	const int marks = mark_count(d->m->p);
	Path spots = {0};
	for (int i = 0; i < d->bed->loop_count; i++)
		for (int k = 0; k < lines[i].n && (d->color_of[lines[i].owner] + age) % marks == color; k += 2)
			path_add(d->m, &spots, shown(d, lines[i].spots[k].x, lines[i].spots[k].y));
	if (!spots.n) return;
	Item *item = add_item(d->m, I_DOTS, mark_colors(d->m->p)[color]);
	item->mark = M_CIRCLE, item->size = fmax(d->bed->apart * (0.5 + d->fatness * 0.3), 0.5);
	item->spots = spots.p, item->spot_count = spots.n;
}

/* Hairs along its outline, each only as long as there's room before the next fold. */
static void add_bristles(Drawing *d, const Line *lines, double length) {
	Maker *m = d->m;
	const CoralBed *b = d->bed;
	const Coral *own = b->own;
	const double apart = b->apart, fold = apart / APART, all = length * fold;
	Vec least = {INFINITY, INFINITY}, most = {-INFINITY, -INFINITY};
	int count = 0;
	for (int i = 0; i < b->loop_count; i++)
		for (int k = 0; k < lines[i].n; k++, count++) {
			const Vec at = lines[i].spots[k];
			least = (Vec){fmin(least.x, at.x), fmin(least.y, at.y)}, most = (Vec){fmax(most.x, at.x), fmax(most.y, at.y)};
		}
	if (!count) return;
	/* Every point by the square it's in, with one more square all round. */
	const int left = (int)floor(least.x / apart) - 1, top = (int)floor(least.y / apart) - 1;
	const int columns = (int)floor(most.x / apart) - left + 2, rows = (int)floor(most.y / apart) - top + 2;
	int *first = arena_alloc(m->arena, (size_t)(columns * rows + 2) * sizeof(int));
	struct Point {
		Vec at;
		int line, i;
	} *points = arena_alloc(m->arena, (size_t)count * sizeof *points);
#define SQUARE_OF(x, y) ((int)(floor((y) / apart) - top) * columns + (int)(floor((x) / apart) - left))
	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < b->loop_count; i++)
			for (int k = 0; k < lines[i].n; k++) {
				const Vec at = lines[i].spots[k];
				const int square = SQUARE_OF(at.x, at.y);
				if (pass) points[first[square + 1]++] = (struct Point){at, i, k};
				else first[square + 2]++;
			}
		for (int i = 2; i < columns * rows + 2 && !pass; i++) first[i] += first[i - 1];
	}
	Polys hairs = {0};
	const int every = (int)js_round(own->bristle_spacing);
	for (int i = 0; i < b->loop_count; i++) {
		for (int k = 0; k < lines[i].n; k += every) {
			const Vec spot = lines[i].spots[k], out = lines[i].out[k];
			const double lean = sin((noise_at(&d->where_to, spot.x, spot.y) * 2 - d->time) * TAU) * 0.3, c = cos(lean), s = sin(lean);
			const Vec way = {out.x * c - out.y * s, out.x * s + out.y * c};
			int reached = 0;
			for (bool is_free = true; reached < 6;) {
				const double x = spot.x + way.x * all * (reached + 1) / 6, y = spot.y + way.y * all * (reached + 1) / 6;
				const double column = floor(x / apart) - left, row = floor(y / apart) - top;
				for (int near = 0; near < 9 && is_free; near++) {
					const double nc = column + near % 3 - 1, nr = row + near / 3 - 1;
					if (nc < 0 || nr < 0 || nc >= columns || nr >= rows) continue;
					const int square = (int)nr * columns + (int)nc;
					d->looks += first[square + 1] - first[square];
					for (int j = first[square]; j < first[square + 1] && is_free; j++) {
						const double dx = points[j].at.x - x, dy = points[j].at.y - y;
						is_free = !(dx * dx + dy * dy < apart * apart * 0.05 && (points[j].line != i || abs(points[j].i - k) > 2));
					}
				}
				if (!is_free || d->looks > MOST_LOOKS) break;
				reached++;
			}
			/* Never none at all, so the same hairs are there all through a loop. */
			const double far = fmax(reached / 6.0, 0.04) * all;
			polys_add(m->arena, &hairs, (Vec[]){shown(d, spot.x, spot.y), shown(d, spot.x + way.x * far, spot.y + way.y * far)}, 2);
		}
	}
	Item *item = add_lines(m, hairs, T_OPEN, mark_colors(m->p)[mark_count(m->p) - 1], 0);
	item->width = fmin(fmax(own->bristle_width * fold, 0.2), 200);
	item->dash = item->gap = item->dash_from = 0, item->cap = CAP_ROUND, item->opacity = 1;
}

/* A colour for each coral, by its place among them: those of one colour as far apart as can be. */
static const int *colors_apart(Arena *arena, const CoralBed *b, int count) {
	int *picked = arena_alloc(arena, (size_t)(b->middle_count + 1) * sizeof(int));
	for (int i = 0; i < b->middle_count; i++) {
		double farthest = -1;
		for (int color = 0; color < count; color++) {
			double nearest = 1e12 - color;
			for (int j = 0; j < i; j++) {
				const double dx = b->middles[i].x - b->middles[j].x, dy = b->middles[i].y - b->middles[j].y;
				if (picked[j] == color) nearest = fmin(nearest, dx * dx + dy * dy);
			}
			if (nearest > farthest) farthest = nearest, picked[i] = color;
		}
	}
	return picked;
}

void add_coral(Maker *m) {
	const Pattern *p = m->p;
	const Coral *own = &p->coral;
	const Look *look = &LOOKS[p->variant];
	Start start = {.m = m};
	bed_make(&start);
	const CoralBed *b = &start.bed;
	const int marks = mark_count(p), layers = own->layer_count ? (int)own->layer_count : look->layers ? look->layers : 1;
	Drawing drawing = {.m = m, .bed = b, .look = look, .time = p->finish.flow_shift - floor(p->finish.flow_shift), .fatness = own->fatness,
		.where_to = noise_make(m->arena, p->seed + 8.0, b->unit * 0.6, 0.15), .how_far = noise_make(m->arena, p->seed + 9.0, b->unit * 0.6, 0.15),
		.color_of = colors_apart(m->arena, b, marks)}, *d = &drawing;
	double ages[9];
	Line *lines[9];
	for (int k = 0; k < layers; k++) ages[layers - 1 - k] = own->grown * (1 - k * fmin(own->layer_gap, 0.95 / layers));
	const CoralStage *stages = coral_ages(m->arena, b, ages, layers);
	for (int k = 0; k < layers; k++) lines[k] = lines_at(d, &stages[layers - 1 - k]);
	const bool is_beads = own->drawn_as == CORAL_DOTS || (p->variant == CORAL_BEADS && own->drawn_as == CORAL_FILLED);
	const int coloring = own->coloring ? own->coloring : look->coloring ? look->coloring : CORAL_TINTED_ACROSS;
	const double bristles = fmax(own->bristle_length, OF(look->bristles));
	add_backdrop(m);
	/* Folded over, each part of the picture is drawn through a window of its own: down before across. */
	for (int pane = 0; pane < 4; pane++) {
		const int i = pane >> 1 | (pane & 1) << 1;
		if (i & ~own->mirror) continue;
		d->flips_x = i & MIRROR_SIDES, d->flips_y = i & MIRROR_ENDS;
		if (own->mirror) {
			const double w = own->mirror & MIRROR_SIDES ? m->w / 2 : m->w, h = own->mirror & MIRROR_ENDS ? m->h / 2 : m->h, x = d->flips_x ? w : 0, y = d->flips_y ? h : 0;
			Polys *window = arena_alloc(m->arena, sizeof *window);
			polys_add(m->arena, window, (Vec[]){{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, 4);
			add_layer(m)->clip = window;
		}
		for (int k = 0; k < layers; k++) {
			if (own->relief > 0 && own->drawn_as != CORAL_LINES && !is_beads) {
				const Rgba under = k ? mark_ramp(p, (k - 1.0) / layers) : p->colors[0];
				const Rgba shadow = color_mix(color_mix(under, mark_colors(p)[0], 0.35), (Rgba){0, 0, 0, 255}, 0.4);
				add_shape(d, lines[k], -1, shadow, 0, false, own->relief * b->apart * 0.5);
			}
			if (is_beads) for (int c = 0; c < marks; c++) add_beads(d, lines[k], k, c);
			else if (layers > 1) add_shape(d, lines[k], -1, mark_ramp(p, k / (layers - 1.0)), 0, true, 0);
			else if (marks == 1 || coloring == CORAL_TINTED_ONE) add_shape(d, lines[k], -1, mark_colors(p)[0], 0, true, 0);
			else if (coloring == CORAL_TINTED_EACH) for (int c = 0; c < marks; c++) add_shape(d, lines[k], c, mark_colors(p)[c], 0, true, 0);
			else add_shape(d, lines[k], -1, mark_colors(p)[0], coloring, true, 0);
			if (bristles > 0 && !k) add_bristles(d, lines[k], bristles);
		}
	}
	end_layer(m);
}
