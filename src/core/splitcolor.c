#include <string.h>

#include "own.h"
#include "splitcolor_parts.h"

/* Linjal's Split colour: a figure drawn by lines alone, once in every colour, each a step from the last. The colours add up as
 * light does (or as ink, on a pale ground), so it's white where they all lie and coloured only where they part. From one side it
 * can come loose: its lines break into pieces that drift off. */

/* A line in a figure's own room, or the outline of one cell of a mesh, which comes loose whole. */
typedef struct {
	Spot *places;
	const Spot *on_figure; /* where its places are on the figure itself, where a straight piece cuts through it */
	double *sight;         /* for each place whether it's seen: above 0, and at 0 just where the line goes out of sight; NULL is all */
	double per_turn;       /* how many places it takes for one turn, there and back or once round, if it turns */
	int n;
	bool is_cell;
} Line;

typedef struct {
	Line *v;
	int n, room;
} Lines;

/* A line on the page, and whether its last place joins its first. */
typedef struct {
	Vec *p;
	double *sight;
	int n, room;
	bool closed;
} Run;

typedef struct {
	Run *v;
	int n, room;
} Runs;

/* A list with room for one more. */
static void *grown(Maker *m, void *list, int count, int *room, size_t size) {
	if (count < *room) return list;
	*room = *room ? *room * 2 : 8;
	void *more = arena_alloc(m->arena, (size_t)*room * size);
	if (count) memcpy(more, list, (size_t)count * size);
	return more;
}

static Line *line_add(Maker *m, Lines *lines, int places) {
	lines->v = grown(m, lines->v, lines->n, &lines->room, sizeof *lines->v);
	Line *line = &lines->v[lines->n++];
	*line = (Line){.places = arena_alloc(m->arena, (size_t)places * sizeof *line->places), .n = places};
	return line;
}

static void run_put(Maker *m, Run *run, Vec at, double sight) {
	int room = run->room;
	run->p = grown(m, run->p, run->n, &room, sizeof *run->p);
	run->sight = grown(m, run->sight, run->n, &run->room, sizeof *run->sight);
	run->p[run->n] = at;
	run->sight[run->n++] = sight;
}

static void runs_add(Maker *m, Runs *runs, Run run) {
	runs->v = grown(m, runs->v, runs->n, &runs->room, sizeof *runs->v);
	runs->v[runs->n++] = run;
}

/* --- Which figures there are --- */

/* How each kind stands by itself, in degrees: turned, seen from above, and leaning. Then in hundredths how much of its room it
 * fills, how wide it is next to its height, and how fine its lines are, since narrow parts want finer ones to be seen by. */
static const struct {
	int8_t turn, tilt, angle;
	uint8_t room, wide, fine;
} STANDS[SPLIT_KINDS] = {
	[SPLIT_RING] = {0, 48, -20, 112, 100, 100}, [SPLIT_KNOT] = {0, 66, 0, 108, 100, 100}, [SPLIT_BALL] = {0, 32, 18, 100, 100, 100},
	[SPLIT_SHELL] = {20, 24, 12, 105, 100, 100}, [SPLIT_SPRING] = {0, 16, 26, 95, 100, 100}, [SPLIT_VASE] = {0, 18, 0, 100, 70, 100},
	[SPLIT_GOBLET] = {0, 20, 0, 100, 72, 80}, [SPLIT_PAWN] = {0, 16, 0, 100, 70, 75}, [SPLIT_CLOTH] = {24, 42, 0, 135, 170, 100},
	[SPLIT_CUBE] = {34, 26, 0, 90, 100, 100}, [SPLIT_GEM] = {12, 27, 0, 100, 100, 75}, [SPLIT_CRYSTAL] = {20, 16, 10, 100, 80, 80},
	[SPLIT_COLUMN] = {14, 24, 0, 100, 80, 100}, [SPLIT_PYRAMID] = {24, 18, 0, 100, 100, 100}, [SPLIT_DISC] = {0, 0, 0, 100, 100, 100},
	[SPLIT_DONUT] = {0, 0, 0, 100, 100, 85}, [SPLIT_CRESCENT] = {0, 0, 0, 100, 100, 100}, [SPLIT_HEART] = {0, 0, 0, 100, 100, 100},
	[SPLIT_STAR] = {0, 0, 0, 100, 100, 78}, [SPLIT_FLOWER] = {0, 0, 0, 100, 100, 72}, [SPLIT_DROP] = {0, 0, 0, 100, 65, 100},
	[SPLIT_ARCH] = {0, 0, 0, 95, 100, 72}, [SPLIT_PERSON] = {0, 0, 0, 108, 60, 60}, [SPLIT_LETTER] = {0, 0, 0, 100, 65, 62},
};

/* How much room so many take beside each other, each as much as it's large. */
static double up_to(double shrunk, double slim, int count) {
	double sum = 0;
	for (int i = 0; i < count; i++) sum += pow(shrunk, i);
	return sum * slim;
}

/* The figures that the seed deals. */
static int deal_figures(const Maker *m, SplitFigure *figures) {
	/* Those that are something by themselves whichever way they're drawn. */
	static const uint8_t DEALT[] = {SPLIT_RING, SPLIT_KNOT, SPLIT_BALL, SPLIT_SHELL, SPLIT_SPRING, SPLIT_VASE, SPLIT_GOBLET, SPLIT_CLOTH, SPLIT_CUBE,
		SPLIT_GEM, SPLIT_CRYSTAL, SPLIT_COLUMN, SPLIT_HEART, SPLIT_DONUT, SPLIT_STAR, SPLIT_FLOWER, SPLIT_CRESCENT, SPLIT_PERSON};
	const SplitColor *own = &m->p->split;
	Rng rng = rng_make((double)m->p->seed * 7717 + 334);
	int figure = DEALT[(int)(rng_next(&rng) * sizeof DEALT)];
	if (own->subject != SPLIT_ANY) figure = own->subject;
	double strays[3];
	for (int i = 0; i < 3; i++) strays[i] = rng_next(&rng) * 2 - 1;
	const int count = (int)own->figure_count;
	const bool is_wide = m->w >= m->h, is_flat = split_is_flat(figure);
	const double longer = fmax(m->w, m->h), shorter = fmin(m->w, m->h), shrunk = 1 - own->smaller_by;
	/* Under each other they need their height, beside each other only their width. */
	const double slim = is_wide ? STANDS[figure].wide / 100.0 : 1;
	/* Beside each other the long way, in as many rows as leave each the most room; going off into the distance, always in one. */
	int rows = 1;
	double room = 0;
	for (int k = 1; k <= 3 && k <= count && (k == 1 || own->smaller_by == 0); k++) {
		const double one = fmin(longer * 0.93 / up_to(shrunk, slim, (count + k - 1) / k), shorter / k) / shorter;
		if (k == 1 || one > room * 1.3) rows = k, room = one;
	}
	const int in_row = (count + rows - 1) / rows;
	const double step = room * shorter * 1.02 / longer;
	for (int i = 0; i < count; i++) {
		const int row = i / in_row, here = count - row * in_row < in_row ? count - row * in_row : in_row, place = i - row * in_row;
		const double small = pow(shrunk, place), along = 0.5 + (up_to(shrunk, slim, place) + small * slim / 2 - up_to(shrunk, slim, here) / 2) * step;
		const double down = (row + 0.5) / rows, share = count > 1 ? i / (count - 1.0) : 0, turned = (i - (count - 1) / 2.0) * 14;
		SplitFigure *f = &figures[i];
		*f = USUAL_SPLIT_FIGURE;
		f->id[0] = 'f', f->id[1] = (char)('1' + i);
		f->figure = figure;
		f->x = is_wide ? along : down, f->y = is_wide ? down : along;
		f->size = room * (count > 1 ? 0.8 : 0.86) * (STANDS[figure].room / 100.0) * small;
		/* A few of one are turned a little further each, as if it were seen going round. */
		f->turn = figure == SPLIT_PERSON ? turned : is_flat ? 0 : STANDS[figure].turn + strays[0] * (split_is_round(figure) ? 24 : 8) + turned;
		f->tilt = is_flat ? 0 : STANDS[figure].tilt + strays[1] * 9;
		f->angle = STANDS[figure].angle + strays[2] * (is_flat ? 5 : 9) + (is_flat && figure != SPLIT_PERSON ? turned * 0.6 : 0);
		/* Small ones want finer lines to be seen by. */
		if (count > 1) f->line_scale = sqrt(room) * exp(lerp(1.7, -0.45, share) * own->finer_by);
	}
	return count;
}

/* --- Lines laid across a side --- */

/* The way lines run laid level, and bent straight, so that any side can be gone through row by row. */
typedef struct {
	double cos, sin, bend;
} Laying;

static Vec laid(const Laying *l, Vec at) {
	const double across = at.x * l->cos + at.y * l->sin;
	return (Vec){across, at.y * l->cos - at.x * l->sin + l->bend * across * across};
}

static Spot place_on(const FigureSide *side, const Laying *l, double across, double down) {
	const double y = down - l->bend * across * across, u = across * l->cos - y * l->sin, v = across * l->sin + y * l->cos;
	const Spot *o = &side->middle, *a = &side->across, *d = &side->down;
	return (Spot){o->x + a->x * u + d->x * v, o->y + a->y * u + d->y * v, o->z + a->z * u + d->z * v};
}

/* A strip of a side that a line can go down without leaving it: how far across it is, row by row. */
typedef struct {
	double from, to;
	Vec *spans; /* from x to y */
	int n;
} Strip;

static Strip *new_strip(Maker *m, double y, int rows) {
	Strip *strip = arena_alloc(m->arena, sizeof *strip);
	*strip = (Strip){y, y, arena_alloc(m->arena, (size_t)rows * sizeof(Vec)), 0};
	return strip;
}

static bool strip_touches(const Strip *strip, Vec span) {
	const Vec last = strip->spans[strip->n - 1];
	return last.x < span.y && last.y > span.x;
}

typedef struct {
	Strip **v;
	int n, room;
} Strips;

static void strips_add(Maker *m, Strips *strips, Strip *strip) {
	strips->v = grown(m, strips->v, strips->n, &strips->room, sizeof *strips->v);
	strips->v[strips->n++] = strip;
}

/* A laid side cut into strips: it parts where a row of it falls in two, as either side of a hole. */
static Strips strips_of(Maker *m, const Polys *loops, double top, double foot, double spacing) {
	const double step = clamp(spacing / 3, 0.006, 0.012);
	const int count = (int)fmax(4, ceil((foot - top) / step));
	int corners = 0;
	for (int i = 0; i < loops->n; i++) corners += loops->v[i].n;
	double *crossed = arena_alloc(m->arena, (size_t)(corners + 1) * sizeof *crossed);
	Strips done = {0}, open = {0}, next = {0};
	for (int i = 0; i <= count; i++) {
		const double y = lerp(top + 1e-6, foot - 1e-6, (double)i / count);
		int n = 0;
		for (int k = 0; k < loops->n; k++) {
			const Poly *loop = &loops->v[k];
			for (int j = 0; j < loop->n; j++) {
				const Vec a = loop->p[j], b = loop->p[(j + 1) % loop->n];
				if ((a.y > y) == (b.y > y)) continue;
				const double x = a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x);
				int at = n++;
				for (; at && crossed[at - 1] > x; at--) crossed[at] = crossed[at - 1];
				crossed[at] = x;
			}
		}
		const Vec *spans = (const Vec *)crossed;
		n /= 2;
		next.n = 0;
		for (int k = 0; k < n; k++) {
			Strip *before = NULL;
			int befores = 0, others = 0;
			for (int j = 0; j < open.n; j++)
				if (strip_touches(open.v[j], spans[k])) before = open.v[j], befores++;
			for (int j = 0; j < n && befores == 1; j++) others += strip_touches(before, spans[j]);
			strips_add(m, &next, befores == 1 && others == 1 ? before : new_strip(m, y, count + 1));
		}
		for (int j = 0; j < open.n; j++) {
			bool goes_on = false;
			for (int k = 0; k < n; k++) goes_on |= next.v[k] == open.v[j];
			if (!goes_on) strips_add(m, &done, open.v[j]);
		}
		for (int k = 0; k < n; k++) next.v[k]->to = y, next.v[k]->spans[next.v[k]->n++] = spans[k];
		const Strips swapped = open;
		open = next, next = swapped;
	}
	for (int j = 0; j < open.n; j++) strips_add(m, &done, open.v[j]);
	return done;
}

static Vec across_at(const Strip *strip, double y) {
	const double at = clamp((y - strip->from) / (strip->to - strip->from), 0, 1) * (strip->n - 1);
	const int i = (int)fmin(floor(at), strip->n - 2);
	const Vec a = strip->spans[i], b = strip->spans[i + 1];
	return (Vec){lerp(a.x, b.x, at - i), lerp(a.y, b.y, at - i)};
}

/* How far down each row is when lines crowd towards one end, from 0 to 1, and back again. */
static double crowded(double crowding, double row, bool back) {
	double power = 1 + fabs(crowding) * 1.8;
	if (back) power = 1 / power;
	return crowding < 0 ? pow(clamp(row, 0, 1), power) : 1 - pow(1 - clamp(row, 0, 1), power);
}

/* What every figure's lines are laid by. */
typedef struct {
	Maker *m;
	const SplitColor *own;
	int style;
	double spacing;
	uint32_t seed;
	Lines lines;
	int pieces; /* that have come loose so far: a link's could have no end of them */
} Drawing;

/* A side's outlines laid level, in short pieces for lines and as they are for a mesh. */
static Polys laid_loops(Maker *m, const FigureSide *side, const Laying *l, bool is_fine, Vec *least, Vec *most) {
	Polys made = {0};
	*least = (Vec){INFINITY, INFINITY}, *most = (Vec){-INFINITY, -INFINITY};
	for (int i = 0; i < side->loops.n; i++) {
		const Poly *loop = &side->loops.v[i];
		Path path = {0};
		for (int k = 0; k < loop->n; k++) {
			const Vec a = loop->p[k], b = loop->p[(k + 1) % loop->n];
			const int count = is_fine ? (int)fmax(1, ceil(hypot(b.x - a.x, b.y - a.y) / 0.04)) : 1;
			for (int j = 0; j < count; j++) {
				const Vec at = laid(l, (Vec){lerp(a.x, b.x, (double)j / count), lerp(a.y, b.y, (double)j / count)});
				path_add(m, &path, at);
				*least = (Vec){fmin(least->x, at.x), fmin(least->y, at.y)};
				*most = (Vec){fmax(most->x, at.x), fmax(most->y, at.y)};
			}
		}
		polys_add(m->arena, &made, path.p, path.n);
	}
	return made;
}

static void lines_across(Drawing *d, const FigureSide *side, const Laying *l, uint32_t seed) {
	const SplitColor *own = d->own;
	const double spacing = d->spacing, crowding = own->crowding;
	Vec least, most;
	const Polys loops = laid_loops(d->m, side, l, true, &least, &most);
	const double top = least.y, tall = most.y - top, rows = tall / spacing;
	const Strips strips = strips_of(d->m, &loops, top, most.y, spacing);
	int which = -1;
	for (int s = 0; s < strips.n; s++) {
		const Strip *strip = strips.v[s];
		if (strip->n < 2) continue;
		which++;
		const double first = crowded(crowding, (strip->from - top) / tall, true) * rows, last = crowded(crowding, (strip->to - top) / tall, true) * rows;
		if (d->style == SPLIT_HATCHING) {
			for (int row = (int)ceil(first - 0.5); row < ceil(last - 0.5); row++) {
				const double y = top + crowded(crowding, (row + 0.5) / rows, false) * tall;
				const Vec span = across_at(strip, y);
				/* A thin limb frays by less, or it would be lost among its own ends. */
				const double stray = own->raggedness * fmin(0.2, (span.y - span.x) * 0.6);
				const double start = span.x - throw_at(row, which * 2, seed) * stray, end = span.y + throw_at(row, which * 2 + 1, seed) * stray;
				const int count = (int)fmax(1, ceil((end - start) / 0.05));
				Line *line = line_add(d->m, &d->lines, count + 1);
				for (int k = 0; k <= count; k++) line->places[k] = place_on(side, l, lerp(start, end, (double)k / count), y);
				line->per_turn = count * 2; /* a stroke is half a turn: it only goes there */
			}
			continue;
		}
		const int count = (int)fmax(2, ceil((last - first) * 14));
		Line *line = line_add(d->m, &d->lines, count + 1);
		for (int i = 0; i <= count; i++) {
			const double row = lerp(first, last, (double)i / count), y = top + crowded(crowding, row / rows, false) * tall, gone = fmod(row, 2);
			const Vec span = across_at(strip, y);
			const double share = d->style != SPLIT_ZIGZAG ? 0.5 - 0.5 * cos(row * M_PI) : gone < 1 ? gone : 2 - gone;
			line->places[i] = place_on(side, l, lerp(span.x, span.y, share), y + (d->style == SPLIT_LOOPS ? sin(row * M_PI) * spacing * 1.5 : 0));
		}
		if (d->style != SPLIT_ZIGZAG) line->per_turn = count / (last - first) * 2;
	}
}

/* A side in cells, those whose middles are on it. */
static void mesh_across(Drawing *d, const FigureSide *side, const Laying *l) {
	const double spacing = d->spacing * 1.8;
	Vec least, most;
	const Polys loops = laid_loops(d->m, side, l, false, &least, &most);
	const double wide = most.x - least.x, tall = most.y - least.y;
	const int columns = (int)fmax(1, js_round(wide / spacing)), rows = (int)fmax(1, js_round(tall / spacing));
	for (int i = 0; i < rows * columns; i++) {
		const int row = i / columns, column = i % columns;
		const double x = least.x + (column + 0.5) / columns * wide, y = least.y + (row + 0.5) / rows * tall;
		bool is_on = false;
		for (int k = 0; k < loops.n; k++) {
			const Poly *loop = &loops.v[k];
			for (int j = 0; j < loop->n; j++) {
				const Vec a = loop->p[j], b = loop->p[(j + 1) % loop->n];
				if ((a.y > y) != (b.y > y) && x < a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x)) is_on = !is_on;
			}
		}
		if (!is_on) continue;
		Line *line = line_add(d->m, &d->lines, 4);
		line->is_cell = true;
		for (int k = 0; k < 4; k++)
			line->places[k] = place_on(side, l, least.x + (column + (k == 1 || k == 2)) / (double)columns * wide, least.y + (row + k / 2) / (double)rows * tall);
	}
}

/* --- Lines wound round a round figure --- */

/* Lines lean along it: a bend leaves a line no longer straight round. */
static Spot leaning(int figure, double lean, double along, double round) {
	if (figure <= SPLIT_KNOT) return split_place(figure, along + sin(round * TAU) * lean * 0.2, round);
	return split_place(figure, clamp(along + sin(round * TAU) * lean * 0.3 * sin(along * M_PI), 0, 1), round);
}

static void lines_round(Drawing *d, int figure) {
	const SplitColor *own = d->own;
	const bool is_open = figure == SPLIT_CLOTH, is_ring = figure <= SPLIT_KNOT; /* its far end is its near one, so a line has whole turns */
	const double exactly = fmin(split_length(figure) / d->spacing, 260 * 1.4), rows = is_ring ? fmax(3, js_round(exactly)) : fmax(2, exactly);
	const double crowding = is_ring ? 0 : own->crowding, lean = own->line_bend * 0.35;
	/* The places a line has once across a cloth, which is as wide as the picture and waves on the way, or once round. */
	const int each = is_open ? 72 : 60;
	if (d->style == SPLIT_MESH) {
		const int along = (int)fmax(3, js_round(rows * 0.55)), wide = (int)fmax(4, js_round(along / split_slenderness(figure)));
		for (int i = 0; i < along * wide; i++) {
			Line *line = line_add(d->m, &d->lines, 4);
			line->is_cell = true;
			for (int k = 0; k < 4; k++)
				line->places[k] = leaning(figure, lean, crowded(crowding, (i / wide + (k == 1 || k == 2)) / (double)along, false), (i % wide + k / 2) / (double)wide);
		}
		return;
	}
	if (d->style == SPLIT_HATCHING) {
		for (int row = 0; row < floor(rows); row++) {
			const double along = crowded(crowding, (row + 0.5) / rows, false), one = throw_at(row, 1, d->seed), other = throw_at(row, 2, d->seed);
			const double from = is_open ? -one * own->raggedness * 0.2 : one;
			const double to = is_open ? 1 + other * own->raggedness * 0.2 : one + 1 - other * own->raggedness;
			Line *line = line_add(d->m, &d->lines, each + 1);
			for (int i = 0; i <= each; i++) line->places[i] = leaning(figure, lean, along, lerp(from, to, (double)i / each));
			line->per_turn = is_open ? each * 2 : each;
		}
		return;
	}
	/* A zigzag goes round in straight lines, and loops hurry and wait on their way. */
	const int count = (int)ceil(rows * each), step = d->style == SPLIT_ZIGZAG && !is_open ? 8 : 1;
	Line *line = line_add(d->m, &d->lines, count / step + 1);
	for (int i = 0; i <= count; i += step) {
		const double row = (double)i / count * rows, along = crowded(crowding, row / rows, false), gone = fmod(row, 2);
		Spot *at = &line->places[i / step];
		if (is_open) *at = split_place(figure, clamp(along, 0, 1), d->style != SPLIT_ZIGZAG ? 0.5 - 0.5 * cos(row * M_PI) : gone < 1 ? gone : 2 - gone);
		else *at = leaning(figure, lean, along, d->style == SPLIT_LOOPS ? row + 0.13 * sin(row * TAU * 3) : row);
	}
	if (d->style != SPLIT_ZIGZAG) line->per_turn = is_open ? each * 2 : each;
}

/* A line's turns gone over to so many straight pieces, by as much as they're to be angular. */
static void make_angular(Drawing *d, Line *line) {
	if (line->per_turn == 0) return;
	const Spot *places = line->places;
	const double last = line->n - 1, step = line->per_turn / d->own->corner_count;
	Spot *made = arena_alloc(d->m->arena, (size_t)line->n * sizeof *made);
	for (int i = 0; i < line->n; i++) {
		const double from = floor(i / step + 1e-9) * step, to = fmin(from + step, last);
		Spot straight = places[i];
		if (to > from) {
			Spot ends[2];
			for (int k = 0; k < 2; k++) {
				const double at = k ? to : from, near = fmin(floor(at), last);
				ends[k] = spot_mixed(places[(int)near], places[(int)fmin(near + 1, last)], at - near);
			}
			straight = spot_mixed(ends[0], ends[1], (i - from) / (to - from));
		}
		made[i] = spot_mixed(places[i], straight, d->own->angularity);
	}
	line->on_figure = places;
	line->places = made;
}

/* --- From a figure's own room to the page --- */

typedef struct {
	const SplitColor *own;
	double size, flow, turn_cos, turn_sin, tilt_cos, tilt_sin, angle_cos, angle_sin;
	Vec middle;
	bool is_warped;
} View;

static const double FAR = 3.6; /* how far off whoever looks is */

static View view_of(const Maker *m, const SplitFigure *f, double lag) {
	const SplitColor *own = &m->p->split;
	const double flow = m->p->finish.flow_shift, paced = flow * f->pace;
	/* A flat one swings to either side as it turns, or edge on there'd be nothing to see. */
	const double gone = split_is_flat(f->figure) ? 50 * sin(paced * TAU) : paced * 360;
	/* Those that are the same from every side nod and sway as they go, and a ring tumbles right over. */
	const bool nods = f->figure == SPLIT_BALL || (f->figure >= SPLIT_VASE && f->figure <= SPLIT_PAWN);
	const double nod = nods ? 24 * sin(paced * TAU) : f->figure == SPLIT_RING ? gone : 0, sway = nods ? 24 * sin(paced * 2 * TAU) : 0;
	/* A round one shows its lag by its tilt alone. */
	const double turn = (f->turn + gone + lag) / 360 * TAU, tilt = (-f->tilt - nod - lag * 0.6) / 360 * TAU, angle = (f->angle + sway / 2) / 360 * TAU;
	return (View){.own = own, .size = f->size * fmin(m->w, m->h), .flow = flow, .turn_cos = cos(turn), .turn_sin = sin(turn), .tilt_cos = cos(tilt),
		.tilt_sin = sin(tilt), .angle_cos = cos(angle), .angle_sin = sin(angle), .middle = {f->x * m->w, f->y * m->h},
		.is_warped = own->wring != 0 || own->ripple_depth != 0};
}

static Spot turned_to(const View *v, Spot at) {
	const double x = at.x * v->turn_cos + at.z * v->turn_sin, z = at.z * v->turn_cos - at.x * v->turn_sin;
	const double y = at.y * v->tilt_cos - z * v->tilt_sin;
	return (Spot){x * v->angle_cos - y * v->angle_sin, x * v->angle_sin + y * v->angle_cos, at.y * v->tilt_sin + z * v->tilt_cos};
}

/* Where a place is on the page, and how near it is, in the figure's own measure. */
static Spot seen_at(const View *v, Spot at) {
	if (v->is_warped) {
		/* Wrung round its own height, and swelling and thinning along it, in waves that run as it flows. */
		const double depth = v->own->ripple_depth, wave = sin((at.y * v->own->ripple_count - v->flow) * TAU);
		const double swell = (1 + depth * 0.45 * wave) / (1 + depth * 0.2), wrung = v->own->wring * M_PI * at.y;
		const double c = cos(wrung) * swell, s = sin(wrung) * swell;
		at = (Spot){at.x * c + at.z * s, at.y, at.z * c - at.x * s};
	}
	const Spot to = turned_to(v, at);
	const double near = FAR / (FAR - to.z) * v->size;
	return (Spot){v->middle.x + to.x * near, v->middle.y + to.y * near, to.z};
}

static Vec on_page(const View *v, Spot at) {
	const Spot seen = seen_at(v, at);
	return (Vec){seen.x, seen.y};
}

static bool side_is_seen(const View *v, const FigureSide *side) {
	/* Wrung, a solid shows its sides from behind, so all of them are drawn. */
	if (!side->is_solid || fabs(v->own->wring) > 0.25) return true;
	const Spot n = turned_to(v, side->facing), at = turned_to(v, side->middle);
	return n.x * -at.x + n.y * -at.y + n.z * (FAR - at.z) > 0;
}

/* How near a round figure is at each place of a small picture of it, which says what lies behind some of it. */
typedef struct {
	float *nearest;
	double left, top, step;
	int wide, tall;
} Nearness;

static void lay_patch(Nearness *n, Spot a, Spot b, Spot c) {
	const double ax = (a.x - n->left) / n->step, ay = (a.y - n->top) / n->step, bx = (b.x - n->left) / n->step, by = (b.y - n->top) / n->step;
	const double cx = (c.x - n->left) / n->step, cy = (c.y - n->top) / n->step, area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
	if (fabs(area) < 1e-9) return;
	const int last_x = (int)fmax(fmax(ax, bx), cx), last_y = (int)fmax(fmax(ay, by), cy);
	for (int y = (int)ceil(fmin(fmin(ay, by), cy)); y <= last_y; y++)
		for (int x = (int)ceil(fmin(fmin(ax, bx), cx)); x <= last_x; x++) {
			const double of_b = ((x - ax) * (cy - ay) - (cx - ax) * (y - ay)) / area, of_c = ((bx - ax) * (y - ay) - (x - ax) * (by - ay)) / area;
			if (of_b < -1e-6 || of_c < -1e-6 || of_b + of_c > 1 + 1e-6) continue;
			const float near = (float)(a.z + (b.z - a.z) * of_b + (c.z - a.z) * of_c);
			float *at = &n->nearest[y * n->wide + x];
			if (near > *at) *at = near;
		}
}

static Nearness nearness_of(Maker *m, int figure, const View *v) {
	enum { ROUND = 48 };
	const int along = (int)ceil(90 * fmax(1, split_length(figure) / 1.6)), count = (along + 1) * (ROUND + 1);
	Spot *spots = arena_alloc(m->arena, (size_t)count * sizeof *spots);
	double left = INFINITY, top = INFINITY, right = -INFINITY, foot = -INFINITY;
	for (int i = 0; i < count; i++) {
		const Spot at = spots[i] = seen_at(v, split_place(figure, (double)(i / (ROUND + 1)) / along, (double)(i % (ROUND + 1)) / ROUND));
		left = fmin(left, at.x), right = fmax(right, at.x), top = fmin(top, at.y), foot = fmax(foot, at.y);
	}
	Nearness n = {.left = left, .top = top, .step = fmax(fmax(right - left, foot - top), 1e-6) / 240};
	n.wide = (int)ceil((right - left) / n.step) + 2, n.tall = (int)ceil((foot - top) / n.step) + 2;
	n.nearest = arena_alloc(m->arena, (size_t)(n.wide * n.tall) * sizeof *n.nearest);
	for (int i = 0; i < n.wide * n.tall; i++) n.nearest[i] = -INFINITY;
	for (int i = 0; i < along * (ROUND + 1); i++) {
		if (i % (ROUND + 1) == ROUND) continue;
		const Spot *a = &spots[i], *c = a + ROUND + 1;
		lay_patch(&n, a[0], a[1], c[0]);
		lay_patch(&n, a[1], c[1], c[0]);
	}
	return n;
}

/* Above 0 where a place is seen, and 0 where it goes out of sight, so that a line can be cut just there. */
static double sight_of(const Nearness *n, const View *v, Spot place) {
	const Spot seen = seen_at(v, place);
	const int column = (int)clamp(floor((seen.x - n->left) / n->step), 0, n->wide - 2), row = (int)clamp(floor((seen.y - n->top) / n->step), 0, n->tall - 2);
	const float *at = &n->nearest[row * n->wide + column];
	/* By the farthest of those about it, or a line would be lost where the figure turns away. */
	const double front = fmin(fmin(at[0], at[1]), fmin(at[n->wide], at[n->wide + 1]));
	return fmin(seen.z + 0.005 - front, 1);
}

/* --- What has come loose, what's seen, and slices that have slid --- */

/* Adds the stretches of a line that are seen. It's done once pieces have come loose, so that one going round the edge of a figure
 * is cut shorter bit by bit. */
static void add_seen(Maker *m, Runs *made, const Run *run) {
	if (run->closed) {
		/* Half of it in sight is enough, or a figure in few cells would have holes at its edge. */
		int seen = 0;
		for (int i = 0; i < run->n; i++) seen += run->sight[i] > 0;
		if (seen * 2 >= run->n) runs_add(m, made, *run);
		return;
	}
	Run part = {0};
	for (int i = 0; i < run->n; i++) {
		const double here = run->sight[i], before = i ? run->sight[i - 1] : here;
		if ((here > 0) != (before > 0)) {
			const double share = before / (before - here);
			run_put(m, &part, (Vec){lerp(run->p[i - 1].x, run->p[i].x, share), lerp(run->p[i - 1].y, run->p[i].y, share)}, 1);
			if (here <= 0) {
				if (part.n > 1) runs_add(m, made, part);
				part = (Run){0};
			}
		}
		if (here > 0) run_put(m, &part, run->p[i], 1);
	}
	if (part.n > 1) runs_add(m, made, part);
}

static double smooth(double t) {
	const double at = clamp(t, 0, 1);
	return at * at * (3 - 2 * at);
}

/* How loose what lies at a place on the page is, from 0 to 1. All of it is loose at a share of 1. */
static double loose_at(const View *v, Vec at) {
	const double way = v->own->loose_angle / 360 * TAU, from = lerp(0.62, -1.1, v->own->loose_share);
	return smooth((((at.x - v->middle.x) * cos(way) + (at.y - v->middle.y) * sin(way)) / v->size - from) / 0.55);
}

/* Moves a piece to where it has gone: along the way out, aside with those near it, and round. False if it's lost. */
static bool piece_goes(const Drawing *d, const View *v, Run *piece, double loose, int line, int number) {
	const SplitColor *own = d->own;
	const double way = own->loose_angle / 360 * TAU, dx = cos(way), dy = sin(way), reach = own->loose_reach * v->size * 0.5;
	Vec about = piece->p[piece->n / 2];
	if (piece->closed) {
		about = (Vec){0, 0};
		for (int i = 0; i < piece->n; i++) about.x += piece->p[i].x / piece->n, about.y += piece->p[i].y / piece->n;
	}
	const double one = throw_at(number, line * 3, d->seed), two = throw_at(number, line * 3 + 1, d->seed), three = throw_at(number, line * 3 + 2, d->seed);
	/* The last to be lost shrink away rather than blink out. */
	const double kept = clamp((three - loose * loose * own->piece_loss) * 6, 0, 1);
	if (kept == 0) return false;
	const double u = (about.x - v->middle.x) / v->size, w = (about.y - v->middle.y) / v->size;
	const double near = sin(u * 7.3 + 1.3) * cos(w * 6.1 + 0.7) + 0.5 * sin((u + w) * 11), drift = loose * loose, bob = sin((v->flow + one) * TAU) * 0.06;
	const double out = drift * reach * (0.25 + two + bob), across = (about.y - v->middle.y) * dx - (about.x - v->middle.x) * dy;
	const double aside = drift * reach * (near * 0.35 + (one - 0.5) * 0.7) * (1 - 0.6 * fmax(own->loose_gather, 0)) - loose * across * own->loose_gather * 0.9;
	const double spin = drift * own->piece_spin * (near + (one - 0.5) * 3.4 + bob * 2), length = kept * (piece->closed ? 1 : 1 - 0.4 * loose);
	const double c = cos(spin), s = sin(spin);
	for (int i = 0; i < piece->n; i++) {
		const double x = (piece->p[i].x - about.x) * length, y = (piece->p[i].y - about.y) * length;
		piece->p[i] = (Vec){about.x + x * c - y * s + dx * out - dy * aside, about.y + x * s + y * c + dy * out + dx * aside};
	}
	return true;
}

/* Ends a piece of a line: it goes on the run in hand while it's fast, and by itself once it's loose. */
static void end_piece(const Drawing *d, const View *v, Runs *made, Run *run, Run *piece, int line, int *number) {
	if (piece->n < 2) return;
	const double loose = loose_at(v, piece->p[piece->n / 2]);
	++*number;
	if (loose <= 0) {
		for (int i = run->n > 0; i < piece->n; i++) run_put(d->m, run, piece->p[i], piece->sight[i]);
		return;
	}
	if (run->n > 1) add_seen(d->m, made, run);
	run->n = 0;
	if (piece_goes(d, v, piece, loose, line, *number)) add_seen(d->m, made, piece);
}

/* A line on the page, with what has come loose of it in pieces. It's cut where it always is along the line, whichever way the
 * figure is turned, so each piece keeps its own way of going; how loose one is goes by where on the page it is. */
static void loosen(Drawing *d, const View *v, Runs *made, int which) {
	enum { MOST_PIECES = 1000000 };
	Maker *m = d->m;
	const Line *line = &d->lines.v[which];
	Run piece = {.closed = line->is_cell};
	if (line->is_cell || d->own->loose_share == 0) {
		for (int i = 0; i < line->n; i++) run_put(m, &piece, on_page(v, line->places[i]), line->sight ? line->sight[i] : 1);
		const Vec *p = piece.p;
		const double loose = d->own->loose_share == 0 ? 0 : loose_at(v, (Vec){(p[0].x + p[2].x) / 2, (p[0].y + p[2].y) / 2});
		if (loose <= 0 || piece_goes(d, v, &piece, loose, which, 0)) add_seen(m, made, &piece);
		return;
	}
	const double whole = d->own->piece_length * d->spacing;
	Run run = {0};
	double covered = 0;
	int number = 0;
	run_put(m, &piece, on_page(v, line->places[0]), line->sight ? line->sight[0] : 1);
	for (int i = 1; i < line->n; i++) {
		Spot at = line->places[i - 1];
		const Spot to = line->places[i];
		double seen = line->sight ? line->sight[i - 1] : 1;
		const double next = line->sight ? line->sight[i] : 1;
		double left = sqrt((to.x - at.x) * (to.x - at.x) + (to.y - at.y) * (to.y - at.y) + (to.z - at.z) * (to.z - at.z));
		while (covered + left >= whole && d->pieces < MOST_PIECES) {
			const double share = (whole - covered) / left;
			at = spot_mixed(at, to, share);
			seen = lerp(seen, next, share);
			const Vec cut = on_page(v, at);
			run_put(m, &piece, cut, seen);
			end_piece(d, v, made, &run, &piece, which, &number);
			d->pieces++;
			piece.n = 0;
			run_put(m, &piece, cut, seen);
			left -= whole - covered;
			covered = 0;
		}
		covered += left;
		run_put(m, &piece, on_page(v, to), next);
	}
	end_piece(d, v, made, &run, &piece, which, &number);
	if (run.n > 1) add_seen(m, made, &run);
}

/* Lines cut into level slices, each slid aside by some: what crosses a cut ends and begins there. */
static Runs slid(const Drawing *d, const View *v, const Runs *lines) {
	const double tall = v->size / d->own->slip_count, half = d->own->slip_count / 2, far = d->own->slip_distance * v->size * 1.2;
	Runs made = {0};
#define SLICE_AT(down) ((int)floor(((down) - v->middle.y) / tall + half))
#define MOVED(at, slice) ((Vec){(at).x + (throw_at(slice, 9, d->seed) - 0.5) * far, (at).y})
	for (int k = 0; k < lines->n; k++) {
		const Run *line = &lines->v[k];
		Run run = {.closed = line->closed};
		/* A cell goes whole with the slice that its middle is in. */
		int slice = SLICE_AT(line->closed ? (line->p[0].y + line->p[2].y) / 2 : line->p[0].y);
		for (int i = 0; i < line->n; i++) {
			const Vec to = line->p[i], from = line->p[i ? i - 1 : 0];
			const int next = line->closed ? slice : SLICE_AT(to.y);
			while (slice != next) {
				const int way = next > slice ? 1 : -1;
				const double cut_y = v->middle.y + (slice + (way > 0) - half) * tall, share = clamp((cut_y - from.y) / (to.y - from.y), 0, 1);
				const Vec cut = {lerp(from.x, to.x, share), cut_y};
				run_put(d->m, &run, MOVED(cut, slice), 1);
				runs_add(d->m, &made, run);
				slice += way;
				run = (Run){0};
				run_put(d->m, &run, MOVED(cut, slice), 1);
			}
			run_put(d->m, &run, MOVED(to, slice), 1);
		}
		runs_add(d->m, &made, run);
	}
#undef SLICE_AT
#undef MOVED
	return made;
}

/* A figure's lines on the page. */
static Runs drawn_figure(Maker *m, const SplitFigure *f, const View *v, int *pieces) {
	const Pattern *p = m->p;
	const SplitColor *own = &p->split;
	const double fine = f->line_scale * (STANDS[f->figure].fine / 100.0), closest = fmax(1, split_length(f->figure) / 1.4) / 260;
	const bool is_round = split_is_round(f->figure);
	Drawing d = {.m = m, .own = own, .style = p->variant, .spacing = fmax(p->size * fine / v->size, closest),
		.seed = ((uint32_t)p->seed + 7) * 0x9e3779b1u ^ (uint32_t)((uint64_t)own_place(f->id) * 0x7fffffff), .pieces = *pieces};
	if (is_round) lines_round(&d, f->figure);
	else {
		const double way = own->line_angle / 360 * TAU;
		const Laying laying = {cos(way), sin(way), own->line_bend * 1.6};
		FigureSides *sides = arena_alloc(m->arena, sizeof *sides);
		*sides = split_sides(m, f);
		for (int i = 0; i < sides->n; i++) {
			if (!side_is_seen(v, &sides->v[i])) continue;
			if (d.style == SPLIT_MESH) mesh_across(&d, &sides->v[i], &laying);
			else lines_across(&d, &sides->v[i], &laying, d.seed + (uint32_t)i * 101);
		}
	}
	const bool hides = is_round && !own->shows_far_side;
	const Nearness nearness = hides ? nearness_of(m, f->figure, v) : (Nearness){0};
	Runs made = {0};
	for (int i = 0; i < d.lines.n; i++) {
		Line *line = &d.lines.v[i];
		if (own->angularity != 0) make_angular(&d, line);
		if (hides) {
			line->sight = arena_alloc(m->arena, (size_t)line->n * sizeof *line->sight);
			for (int k = 0; k < line->n; k++) line->sight[k] = sight_of(&nearness, v, (line->on_figure ? line->on_figure : line->places)[k]);
		}
		loosen(&d, v, &made, i);
	}
	*pieces = d.pieces;
	return own->slip_distance == 0 ? made : slid(&d, v, &made);
}

void add_split_color(Maker *m) {
	const Pattern *p = m->p;
	const SplitColor *own = &p->split;
	const int count = mark_count(p);
	const double way = own->angle / 360 * TAU, between = count > 1 ? own->distance * fmin(m->w, m->h) / (count - 1) : 0;
	/* As light on a dark ground, unless somebody has said. */
	const bool is_light = own->mixing == MIXED_AUTO ? color_lightness(p->colors[0]) < 0.55 : own->mixing == MIXED_LIGHT;
	SplitFigure *dealt = arena_alloc(m->arena, MOST_SPLIT_FIGURES * sizeof *dealt);
	const SplitFigure *figures = own->deals_figures ? dealt : own->figures;
	const int figure_count = own->deals_figures ? deal_figures(m, dealt) : own->own_count;
	View views[MOST_SPLIT_FIGURES];
	Runs drawn[MOST_SPLIT_FIGURES];
	int pieces = 0;
	add_backdrop(m);
	for (int k = 0; k < count; k++) {
		const double off = k - (count - 1) / 2.0, turn = off * own->twist * TAU / 360, c = cos(turn), s = sin(turn);
		const Vec step = {cos(way) * between * off, sin(way) * between * off};
		int lines = 0;
		for (int i = 0; i < figure_count; i++) {
			/* Unless each colour lags behind the last, they're all drawn alike. */
			if (k == 0 || own->turn_lag != 0) {
				views[i] = view_of(m, &figures[i], off * own->turn_lag);
				drawn[i] = drawn_figure(m, &figures[i], &views[i], &pieces);
			}
			lines += drawn[i].n;
		}
		Chain *chains = arena_alloc(m->arena, (size_t)(lines + 1) * sizeof *chains);
		int n = 0;
		for (int i = 0; i < figure_count; i++) {
			const Vec middle = views[i].middle;
			for (int j = 0; j < drawn[i].n; j++) {
				const Run *run = &drawn[i].v[j];
				Vec *spots = arena_alloc(m->arena, (size_t)run->n * sizeof *spots);
				for (int at = 0; at < run->n; at++) {
					const double x = run->p[at].x - middle.x, y = run->p[at].y - middle.y;
					/* With a fan they lie together at one side and part towards the other. */
					const double share = clamp((x * cos(way) + y * sin(way)) / views[i].size + 0.5, 0, 1.4), apart = lerp(1, share * 2, own->fan);
					spots[at] = (Vec){middle.x + x * c - y * s + step.x * apart, middle.y + x * s + y * c + step.y * apart};
				}
				chains[n++] = (Chain){spots, run->n, run->closed};
			}
		}
		Item *item = add_item(m, I_LINE, own_line(p, mark_colors(p)[k]));
		item->chains = chains;
		item->chain_count = n;
		set_stroke(item, p, p->line_width);
		item->blend = is_light ? BLEND_ADD : BLEND_MULTIPLY;
	}
}
