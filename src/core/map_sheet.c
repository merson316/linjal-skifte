#include <string.h>

#include "map_parts.h"

/* The sheet a map is drawn on: its land and places, its inks, and the ways of drawing that every trade shares, as Linjal's patternMapSheet.ts has it. */

enum { MOST_LEVELS = 60 };

static double far(Vec a, Vec b) { return sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

/* --- Lines and outlines --- */

Vec *spots_for(Sheet *s, int count) { return arena_alloc(s->arena, (size_t)(count + 1) * sizeof(Vec)); }

/* A loop is thinned in two halves, since a line back to its own start has no length to go by. */
Poly thinned(Sheet *s, const Vec *spots, int count, bool closed, double tolerance) {
	Vec *out = spots_for(s, count + 2);
	if (!closed) {
		memcpy(out, spots, (size_t)count * sizeof *out);
		return (Poly){out, line_simplify(s->arena, out, count, tolerance)};
	}
	const int middle = count / 2;
	memcpy(out, spots, (size_t)(middle + 1) * sizeof *out);
	const int n = line_simplify(s->arena, out, middle + 1, tolerance) - 1;
	memcpy(out + n, spots + middle, (size_t)(count - middle) * sizeof *out);
	out[n + count - middle] = spots[0];
	return (Poly){out, n + line_simplify(s->arena, out + n, count - middle + 1, tolerance) - 1};
}

Poly chain_of(Sheet *s, const Vec *spots, int count, int most, double reach) {
	Vec *left = spots_for(s, count);
	Poly chain = {spots_for(s, count), 0};
	memcpy(left, spots, (size_t)count * sizeof *left);
	for (int next = 0; count > 0;) {
		const Vec last = chain.p[chain.n++] = left[next];
		memmove(left + next, left + next + 1, (size_t)(--count - next) * sizeof *left);
		if (count == 0 || chain.n >= most) break;
		double nearest = INFINITY;
		for (int i = 0; i < count; i++) {
			const double off = (left[i].x - last.x) * (left[i].x - last.x) + (left[i].y - last.y) * (left[i].y - last.y);
			if (off < nearest) nearest = off, next = i;
		}
		if (nearest > reach * reach) break;
	}
	return chain;
}

Vec along_line(const Vec *spots, int count, double share, Vec *way) {
	double left = 0;
	Vec none;
	if (!way) way = &none;
	*way = (Vec){1, 0};
	for (int i = 1; i < count; i++) left += far(spots[i - 1], spots[i]);
	left *= between(share, 0, 1);
	for (int i = 1; i < count; i++) {
		const Vec a = spots[i - 1], b = spots[i];
		const double length = far(a, b), t = length == 0 ? 0 : fmin(left / length, 1);
		if (left <= length || i == count - 1) {
			if (length != 0) *way = (Vec){(b.x - a.x) / length, (b.y - a.y) / length};
			return (Vec){part_way(a.x, b.x, t), part_way(a.y, b.y, t)};
		}
		left -= length;
	}
	return count ? spots[0] : (Vec){0, 0};
}

bool spaced_along(Spaced *on, const Vec *spots, int count, double apart) {
	if (!on->at) on->at = 1, on->left = apart / 2;
	for (; on->at < count; on->at++) {
		const Vec a = spots[on->at - 1], b = spots[on->at];
		const double length = far(a, b);
		if (length == 0) continue;
		if (on->left <= length) {
			on->way = (Vec){(b.x - a.x) / length, (b.y - a.y) / length};
			on->spot = (Vec){a.x + on->way.x * on->left, a.y + on->way.y * on->left};
			on->left += apart;
			return true;
		}
		on->left -= length;
	}
	return false;
}

/* By cutting its corners. */
Poly rounder(Sheet *s, Poly now, bool closed, int passes) {
	for (int pass = 0; pass < passes; pass++) {
		Poly cut = {spots_for(s, now.n * 2 + 2), 0};
		if (!closed) cut.p[cut.n++] = now.p[0];
		for (int i = 0; i < now.n - !closed; i++) {
			const Vec a = now.p[i], b = now.p[(i + 1) % now.n];
			cut.p[cut.n++] = (Vec){a.x * 0.75 + b.x * 0.25, a.y * 0.75 + b.y * 0.25};
			cut.p[cut.n++] = (Vec){a.x * 0.25 + b.x * 0.75, a.y * 0.25 + b.y * 0.75};
		}
		if (!closed) cut.p[cut.n++] = now.p[now.n - 1];
		now = cut;
	}
	return now;
}

Poly ring_of(Sheet *s, Vec at, double radius, int sides) {
	Poly ring = {spots_for(s, sides), sides};
	for (int i = 0; i < sides; i++) {
		const Vec way = coral_turn((double)i / sides);
		ring.p[i] = (Vec){at.x + way.x * radius, at.y + way.y * radius};
	}
	return ring;
}

Poly blob_of(Sheet *s, Vec at, double radius, Rng *rng, double squash, double unevenness, int sides) {
	Poly blob = {spots_for(s, sides), sides};
	for (int i = 0; i < sides; i++) {
		const Vec way = coral_turn((double)i / sides);
		const double out = radius * (1 + (rng_next(rng) - 0.5) * 2 * unevenness);
		blob.p[i] = (Vec){at.x + way.x * out, at.y + way.y * out * squash};
	}
	return rounder(s, blob, true, 2);
}

Vec out_from(Vec at, double share, double by) {
	const Vec way = coral_turn(share);
	return (Vec){at.x + way.y * by, at.y - way.x * by};
}

Poly placed(Sheet *s, const Vec *outline, int count, Vec at, double size, Vec way) {
	Poly sign = {spots_for(s, count), count};
	for (int i = 0; i < count; i++) {
		const double x = outline[i].x, y = outline[i].y;
		sign.p[i] = (Vec){at.x + (x * way.x - y * way.y) * size, at.y + (x * way.y + y * way.x) * size};
	}
	return sign;
}

bool is_dark(Rgba color) { return color.r * 0.3 + color.g * 0.59 + color.b * 0.11 < 110; }

/* --- The sheet itself --- */

Sheet *map_sheet_make(Maker *m, Arena *arena, const MapLook *look, double size) {
	static const double INTERVALS[] = {5, 10, 20, 25, 50, 100, 200, 250, 500, 1000};
	const Pattern *p = m->p;
	Sheet *s = arena_alloc(arena, sizeof *s);
	const double unit = fmax(size, 8) / 100;
	*s = (Sheet){.m = m, .p = p, .own = &p->map, .look = look, .arena = arena, .unit = unit, .width = m->w / unit, .height = m->h / unit, .seed = p->seed,
		.sea = p->map.sea_level, .flow = left_of(p->finish.flow_shift, 1), .rise = p->map.lift * 300, .origin = {m->w / 2, m->h / 2}};
	s->pen.m = m, s->pen.scratch = arena;
	const Rgba *marks = mark_colors(p), paper = p->colors[0];
	const int count = mark_count(p);
	Rgba *ramp = arena_alloc(arena, (size_t)(count + 1) * sizeof *ramp);
	ramp[0] = paper;
	memcpy(ramp + 1, marks, (size_t)count * sizeof *ramp);
	s->inks = (MapInks){paper, marks[0], marks[1 % count], marks[2 % count], marks[3 % count], marks[count - 1 < 4 ? count - 1 : 4],
		count > 5 ? marks[5] : color_mix(marks[0], paper, 0.55), marks, ramp, count, is_dark(paper)};
	const LandWants wants = {js_round(s->width * 100) / 100, js_round(s->height * 100) / 100, s->own->lift > 0 ? 330 : 0,
		s->own->land == GROUND_AUTO ? look->land : s->own->land, p};
	s->land = map_land_make(arena, &wants);
	/* The angle says where the sun is, from the top left at 0. */
	s->sun = coral_turn(0.625 + p->angle / 360);
	/* The land is as high as makes each contour line a round number of metres, so that what's written beside a top and what's written on the
	 * lines round it agree. */
	s->level_step = 1 / (between(js_round(p->count), 1, MOST_LEVELS) + 0.6);
	Rng rng = rng_make(s->seed * 3 + 1);
	const double wanted = (780 + rng_next(&rng) * 2400) * s->level_step;
	int i = 0;
	while (i < 9 && !(INTERVALS[i] >= wanted * 0.8)) i++;
	s->interval = INTERVALS[i], s->highest = s->interval / s->level_step;
	return s;
}

double share_of(const Sheet *s, int part) {
	const double set = s->own->shares[part], base = s->look->shares[part] / 100.0;
	return set <= 1 ? base * set : part_way(base, 1, set - 1);
}

/* Towns, roads and the rest are worked out when they're first asked for. */
const Places *places_of(Sheet *s) {
	if (s->known) return s->known;
	Vec own[MOST_MAP_PIECES];
	int count = 0;
	for (int i = 0; i < s->own->piece_count; i++) {
		const MapPiece *piece = &s->own->pieces[i];
		if (piece->kind == MAP_TOWN) own[count++] = (Vec){(piece->x - 0.5) * s->width, (piece->y - 0.5) * s->height};
	}
	s->known = arena_alloc(s->arena, sizeof *s->known);
	places_make(s->known, s->arena, &s->land, js_round(s->width * 100) / 100, js_round(s->height * 100) / 100, s->seed, own, count);
	return s->known;
}

Rng rng_named(const Sheet *s, int name) { return rng_make(s->seed * 577 + name * 131 + 17); }
int metres_at(const Sheet *s, Vec at) { return (int)fmax(js_round(height_at(s, at) * s->highest), 0); }
int metres_of(const Sheet *s, double level) { return (int)(js_round(level / s->level_step) * s->interval); }

static Vec put_slipped(const Sheet *s, Vec at, const double *level, Vec slip) {
	const double up = s->rise == 0 ? 0 : (level ? *level : fmax(height_at(s, at), s->sea)) * s->rise;
	return (Vec){s->origin.x + (at.x + slip.x) * s->unit, s->origin.y + (at.y + slip.y - up) * s->unit};
}
Vec lifted_at(const Sheet *s, Vec at, const double *level) { return put_slipped(s, at, level, (Vec){0, 0}); }

/* How far an ink is printed out of its place. */
static Vec slip_of(const Sheet *s, Rgba color) {
	for (int i = s->own->misprint > 0 && !s->never_slips ? s->inks.count - 1 : -1; i >= 0; i--) {
		const Rgba ink = s->inks.all[i];
		if (ink.r != color.r || ink.g != color.g || ink.b != color.b) continue;
		const Vec way = coral_turn(0.13 + i * 0.382);
		return (Vec){way.x * s->own->misprint * 7, way.y * s->own->misprint * 7};
	}
	return (Vec){0, 0};
}

static Vec *put_all(const Sheet *s, const Vec *spots, int count, const double *level, Vec slip) {
	Vec *out = arena_alloc(s->arena, (size_t)(count + 1) * sizeof *out);
	for (int i = 0; i < count; i++) out[i] = put_slipped(s, spots[i], level, slip);
	return out;
}

/* None at all is asked for too, for its place in the order. */
void lay_line(Sheet *s, const Vec *spots, int count, const Ink *ink) {
	if (count == 1) return;
	const Vec *on = put_all(s, spots, count, ink->level, ink->how & PEN_OWN ? (Vec){0, 0} : slip_of(s, ink->color));
	pen_curve(&s->pen, on, count, &(PenLine){ink->color, ink->width * s->unit, ink->dash, ink->gap, ink->shares, ink->how});
}

void lay_area(Sheet *s, const Polys *outlines, const Cover *cover) {
	const Vec slip = slip_of(s, cover->color);
	pen_rimmed_area(&s->pen, cover->color, cover->rim, cover->width * s->unit);
	for (int i = 0; i < outlines->n; i++) {
		const Poly one = outlines->v[i];
		const Vec *on = put_all(s, one.p, one.n, cover->level, slip);
		const bool is_hole = cover->holes && cover->holes[i];
		if (one.n < 3) continue;
		if (cover->is_smooth) pen_curved_outline(&s->pen, on, one.n, is_hole);
		else if (is_hole) pen_hole(&s->pen, on, one.n);
		else pen_outline(&s->pen, on, one.n);
	}
}

void lay_dots(Sheet *s, const Vec *spots, int count, Rgba color, double size) {
	const Vec slip = slip_of(s, color);
	pen_dots(&s->pen, color, size * s->unit, 1);
	for (int i = 0; i < count; i++) pen_dot(&s->pen, put_slipped(s, spots[i], NULL, slip), 1, color, size * s->unit, 1);
}

/* --- Areas over a level --- */

/* The hollows in them left out. A rim of the lowest goes round the field, so every one is closed. */
static Regions regions_of(Sheet *s, const Field *f, double sign, double level, double tolerance) {
	Arena *scratch = arena_new();
	const int wide = f->columns + 3;
	double *all = arena_alloc(scratch, (size_t)wide * (size_t)(f->rows + 3) * sizeof *all);
	for (int i = 0; i < wide * (f->rows + 3); i++) all[i] = -99;
	for (int r = 0; r <= f->rows; r++)
		for (int c = 0; c <= f->columns; c++) all[(r + 1) * wide + c + 1] = f->values[r * (f->columns + 1) + c] * sign;
	int count;
	const Contour *lines = field_contours(scratch, all, f->columns + 2, f->rows + 2, f->wide, f->tall, true, level, &count);
	Regions regions = {{0}, arena_alloc(s->arena, (size_t)count + 1)};
	for (int i = 0; i < count; i++) {
		if (!lines[i].closed || lines[i].n <= 6) continue;
		const Poly slim = thinned(s, lines[i].spots, lines[i].n, true, tolerance);
		if (slim.n > 3) polys_add(s->arena, &regions.outlines, slim.p, slim.n);
	}
	arena_free(scratch);
	const Polys *outlines = &regions.outlines;
	Vec(*boxes)[2] = arena_alloc(s->arena, (size_t)(outlines->n + 1) * sizeof *boxes);
	for (int i = 0; i < outlines->n; i++) {
		boxes[i][0] = boxes[i][1] = outlines->v[i].p[0];
		for (int k = 1; k < outlines->v[i].n; k++) {
			const Vec at = outlines->v[i].p[k];
			boxes[i][0] = (Vec){fmin(boxes[i][0].x, at.x), fmin(boxes[i][0].y, at.y)}, boxes[i][1] = (Vec){fmax(boxes[i][1].x, at.x), fmax(boxes[i][1].y, at.y)};
		}
	}
	for (int i = 0; i < outlines->n; i++) {
		const Vec at = outlines->v[i].p[0];
		for (int j = 0; j < outlines->n; j++)
			if (j != i && at.x > boxes[j][0].x && at.x < boxes[j][1].x && at.y > boxes[j][0].y && at.y < boxes[j][1].y &&
				contour_holds(&(Contour){outlines->v[j].p, outlines->v[j].n, true}, at)) regions.holes[i] = !regions.holes[i];
	}
	return regions;
}

Regions land_above(Sheet *s, double level) { return regions_of(s, &s->land.grid, 1, level, 0.5); }

void fill_above(Sheet *s, double level, Rgba color) {
	const Regions over = land_above(s, level);
	const double on = fmax(level, s->sea);
	AREA(s, &over.outlines, color, .holes = over.holes, .is_smooth = true, .level = &on);
}

Field field_of(Sheet *s, ValueAt value_at, void *of, double apart) {
	const double tall = s->height + (s->own->lift > 0 ? 640 : 0);
	Field f = {(int)ceil(s->width * 1.02 / apart), (int)ceil(tall * 1.02 / apart), NULL, s->width * 1.02, tall * 1.02};
	const int all = (f.columns + 1) * (f.rows + 1);
	f.values = arena_alloc(s->arena, (size_t)all * sizeof(double));
	for (int i = 0; i < all; i++) {
		const Vec at = field_place(&f, i % (f.columns + 1), i / (f.columns + 1));
		f.values[i] = value_at(of, at.x, at.y);
	}
	return f;
}

static void fill_signed(Sheet *s, const Field *field, double sign, double level, Rgba color) {
	const Regions over = regions_of(s, field, sign, level, 0.7);
	AREA(s, &over.outlines, color, .holes = over.holes, .is_smooth = true);
}
void fill_where(Sheet *s, const Field *field, double level, Rgba color) { fill_signed(s, field, 1, level, color); }

/* --- What a map is made of --- */

static Vec rises(const Sheet *s, Vec at) {
	const double by = 5;
	return (Vec){land_height(&s->land, at.x + by, at.y) - land_height(&s->land, at.x - by, at.y),
		land_height(&s->land, at.x, at.y + by) - land_height(&s->land, at.x, at.y - by)};
}
double light_at(const Sheet *s, Vec at) {
	const Vec d = rises(s, at);
	return -(d.x * s->sun.x + d.y * s->sun.y) * 14;
}
Vec slope_at(const Sheet *s, Vec at) {
	const Vec d = rises(s, at);
	return (Vec){d.x * 14, d.y * 14};
}

static double lit_at(void *of, double x, double y) {
	const Sheet *s = of;
	return land_height(&s->land, x, y) > s->sea - 0.02 ? light_at(s, (Vec){x, y}) : 0;
}

static double thousandths(double x) { return js_round(x * 1000) / 1000; }

/* Dark on the far sides, and a little light on the near. */
void shade_land(Sheet *s, Rgba dark, Rgba light, double strength, int steps) {
	const double amount = share_of(s, MAP_SHADING) * strength;
	if (amount <= 0) return;
	const Field field = field_of(s, lit_at, s, 6.5);
	for (int i = 0; i < steps; i++) fill_signed(s, &field, -1, 0.1 + i * 0.85 / steps, see_through(dark, thousandths(amount * 0.85 / steps)));
	const int lit = (int)ceil(steps * 0.6);
	for (int i = 0; i < lit; i++) fill_where(s, &field, 0.16 + i * 0.72 / lit, see_through(light, thousandths(amount * 0.51 / lit)));
}

void tint_land(Sheet *s, double from, Rgba color) {
	const double amount = share_of(s, MAP_HEIGHT_COLORS);
	if (from > s->sea) fill_above(s, from, amount >= 1 ? color : color_mix(s->inks.paper, color, amount));
}

int lay_contours(Sheet *s, Rgba color, bool is_sea, double opacity, Heavy **heavy) {
	const Pattern *p = s->p;
	int found = 0, room = 0;
	if (heavy) *heavy = NULL;
	if (!p->has_lines) return 0;
	/* They climb by whole heavy ones a loop, so they end as they began. */
	const int every = p->finish.heavy_every, levels = (int)between(js_round(p->count), 1, MOST_LEVELS);
	const double climb = s->flow * s->own->climb * (every > 1 ? every : 1);
	Ink inks[2];
	for (int i = 0; i < 2; i++) {
		inks[i] = (Ink){own_line(p, see_through(color, opacity)), p->line_width * (i ? 1.9 : 1), .how = PEN_OWN | PEN_SMOOTH};
		lay_line(s, NULL, 0, &inks[i]);
	}
	const int from = is_sea ? -(int)ceil(0.6 / s->level_step) : 1 - (int)ceil(climb), to = is_sea ? (int)ceil(fmax(s->sea, 0) / s->level_step) : levels + 1;
	const Field *g = &s->land.grid;
	for (int k = from; k < to; k++) {
		/* Where they lie on the land, whatever the water does: a tide goes over them. */
		const double level = (k + (is_sea ? 0 : climb)) * s->level_step;
		if (is_sea ? level > s->sea - s->level_step * 0.4 : level <= s->sea) continue;
		const bool is_heavy = !is_sea && every > 0 && k % every == 0;
		Arena *scratch = arena_new();
		int count;
		const Contour *lines = field_contours(scratch, g->values, g->columns, g->rows, g->wide, g->tall, false, level, &count);
		for (int i = 0; i < count; i++) {
			if (lines[i].n < 5) continue;
			const Poly slim = thinned(s, lines[i].spots, lines[i].n, lines[i].closed, 0.4);
			if (slim.n < 3) continue;
			Ink ink = inks[is_heavy];
			ink.how |= lines[i].closed ? PEN_CLOSED : 0, ink.level = &level;
			lay_line(s, slim.p, slim.n, &ink);
			if (!is_heavy || !heavy) continue;
			if (found == room) {
				Heavy *grown = arena_alloc(s->arena, (size_t)(room = room ? room * 2 : 32) * sizeof *grown);
				if (found) memcpy(grown, *heavy, (size_t)found * sizeof *grown);
				*heavy = grown;
			}
			Vec *kept = spots_for(s, lines[i].n);
			memcpy(kept, lines[i].spots, (size_t)lines[i].n * sizeof *kept);
			(*heavy)[found++] = (Heavy){{kept, lines[i].n}, level, lines[i].closed};
		}
		arena_free(scratch);
	}
	return found;
}

void lay_level(Sheet *s, const Field *f, double level, int least, double tolerance, const Ink *ink) {
	Arena *scratch = arena_new();
	int count;
	const Contour *lines = field_contours(scratch, f->values, f->columns, f->rows, f->wide, f->tall, false, level, &count);
	for (int i = 0; i < count; i++) {
		if (lines[i].n < least) continue;
		const Poly slim = thinned(s, lines[i].spots, lines[i].n, lines[i].closed, tolerance);
		Ink one = *ink;
		one.how |= PEN_SMOOTH | (lines[i].closed ? PEN_CLOSED : 0);
		lay_line(s, slim.p, slim.n, &one);
	}
	arena_free(scratch);
}

/* The sea over everything lower than it, in tints from the shore out to where it's deep. */
void flood_land(Sheet *s, const Rgba *waters, int count, Rgba shore, double width) {
	for (int i = 0; i < count; i++) {
		const Regions under = regions_of(s, &s->land.grid, -1, -s->sea + i * 0.07, 0.5);
		AREA(s, &under.outlines, waters[i], shore, i ? 0 : width, under.holes, true, &s->sea);
	}
}

static double wooded_at(void *of, double x, double y) {
	const Sheet *s = of;
	return land_height(&s->land, x, y) > s->sea + 0.006 ? wood_at(s->known, x, y) : -1;
}
void lay_woods(Sheet *s, Rgba color) {
	const double amount = share_of(s, MAP_WOODS);
	if (amount <= 0) return;
	places_of(s);
	const Field field = field_of(s, wooded_at, s, 7);
	fill_where(s, &field, 0.1 + (0.6 - amount) * 0.9, color);
}

int dry_runs(Sheet *s, Poly spots, Poly *runs) {
	int count = 0, from = 0;
	for (int i = 0; i <= spots.n; i++) {
		if (i < spots.n && is_dry(s, spots.p[i])) continue;
		if (i - from > 2) runs[count++] = (Poly){spots.p + from, i - from};
		from = i + 1;
	}
	return count;
}

void lay_rivers(Sheet *s, Rgba color, double strength) {
	const double amount = share_of(s, MAP_RIVERS);
	if (amount <= 0) return;
	/* More water shows smaller streams, and those already there grow. */
	const double least = part_way(16, 1.2, sqrt(amount));
	for (int i = 0; i < s->land.river_count; i++) {
		const River *river = &s->land.rivers[i];
		const int all = river->spots.n;
		int first = 0;
		while (first < all && !(river->flows[first] > least)) first++;
		if (all - first < 5) continue;
		const double wide = between(0.3 + sqrt(river->flows[all - 1]) * 0.3 * strength, 0.5, 6.5);
		const int from = first ? first - 1 : 0;
		Poly *runs = arena_alloc(s->arena, (size_t)(all / 3 + 1) * sizeof *runs);
		const int count = dry_runs(s, (Poly){river->spots.p + from, all - from}, runs);
		for (int k = 0; k < count; k++) {
			const int step = (int)fmax(js_round(runs[k].n / 22.0), 1), last = runs[k].n - 1;
			Vec *slim = spots_for(s, last);
			double *shares = arena_alloc(s->arena, (size_t)(last + 1) * sizeof *shares);
			int n = 0;
			for (int at = 0; at <= last; at++)
				if (at % step == 0 || at == last) slim[n++] = runs[k].p[at];
			for (int at = 0; at < n; at++) shares[at] = thousandths(0.35 + 0.65 * at / (n - 1));
			LINE(s, slim, n, color, ceil(wide * 2) / 2, .how = PEN_ROUND | PEN_SMOOTH, .shares = shares);
		}
	}
}

int towns_shown(Sheet *s, Town *towns) {
	const Places *all = places_of(s);
	int own = 0, count = 0;
	for (int i = 0; i < s->own->piece_count; i++) own += s->own->pieces[i].kind == MAP_TOWN;
	const int shown = own + (int)js_round((all->town_count - own) * share_of(s, MAP_TOWNS));
	for (int i = 0; i < shown && i < all->town_count; i++)
		if (is_dry(s, all->towns[i].at)) towns[count++] = all->towns[i];
	return count;
}

int roads_shown(Sheet *s, Road **roads) {
	const Places *all = places_of(s);
	const int shown = (int)ceil(all->road_count * share_of(s, MAP_ROADS));
	int room = 1, count = 0;
	for (int i = 0; i < shown && i < all->road_count; i++) room += all->roads[i].spots.n / 3;
	*roads = arena_alloc(s->arena, (size_t)room * sizeof **roads);
	Poly *runs = arena_alloc(s->arena, (size_t)room * sizeof *runs);
	for (int i = 0; i < shown && i < all->road_count; i++) {
		const int found = dry_runs(s, all->roads[i].spots, runs);
		for (int k = 0; k < found; k++) (*roads)[count++] = (Road){thinned(s, runs[k].p, runs[k].n, false, 0.7), all->roads[i].is_main};
	}
	return count;
}

int railways_shown(Sheet *s, Poly **lines) {
	const Places *all = places_of(s);
	const int shown = (int)ceil(all->railway_count * share_of(s, MAP_RAILWAYS));
	int count = 0;
	*lines = arena_alloc(s->arena, (size_t)((all->railways[0].n + all->railways[1].n) / 3 + 1) * sizeof **lines);
	for (int i = 0; i < shown && i < all->railway_count; i++) count += dry_runs(s, all->railways[i], *lines + count);
	return count;
}

/* --- Type --- */

static bool is_free(const Sheet *s, double x0, double y0, double x1, double y1) {
	const double edge = s->own->has_frame ? 46 : 6, half_x = s->width / 2, half_y = s->height / 2;
	if (!(x0 > edge - half_x && x1 < half_x - edge && y0 > edge - half_y && y1 < half_y - edge)) return false;
	for (int i = 0; i < s->taken_count; i++) {
		const double *box = s->taken[i];
		if (x1 > box[0] && x0 < box[2] && y1 > box[1] && y0 < box[3]) return false;
	}
	return true;
}

static void take(Sheet *s, double x0, double y0, double x1, double y1) {
	if (s->taken_count == s->taken_room) {
		double(*grown)[4] = arena_alloc(s->arena, (size_t)(s->taken_room = s->taken_room ? s->taken_room * 2 : 256) * sizeof *grown);
		if (s->taken_count) memcpy(grown, s->taken, (size_t)s->taken_count * sizeof *grown);
		s->taken = grown;
	}
	double *box = s->taken[s->taken_count++];
	box[0] = x0, box[1] = y0, box[2] = x1, box[3] = y1;
}

void keep_off(Sheet *s, Vec at, double reach_x, double reach_y) { take(s, at.x - reach_x, at.y - reach_y, at.x + reach_x, at.y + reach_y); }
bool has_room(const Sheet *s, Vec at, double reach_x, double reach_y) { return is_free(s, at.x - reach_x, at.y - reach_y, at.x + reach_x, at.y + reach_y); }

static PenType type_of(const Sheet *s, const Words *as) {
	const int face = s->own->lettering ? s->own->lettering : as->face ? as->face : s->look->lettering;
	return (PenType){as->color, as->halo, as->size * s->own->letter_size * s->unit, as->spacing, as->turn, as->align, face == LETTERING_TYPED ? FACE_TYPED : face,
		as->is_bold};
}

void lay_words(Sheet *s, const char *words, Vec at, const Words *as) {
	const PenType type = type_of(s, as);
	pen_type(&s->pen, words, lifted_at(s, at, NULL), &type);
}
void ready_words(Sheet *s, const Words *as, const char *letters) {
	const PenType type = type_of(s, as);
	pen_ready(&s->pen, &type, letters ? letters : "0123456789.-");
}

/* Each time one is asked for it's told whether it shows by how many names there are. */
void lay_label(Sheet *s, Vec at, const char *const *lines, int count, const Words *as) {
	Words own = *as;
	const bool has_box = own.box.a;
	if (own.size == 0) own.size = 10;
	if (own.gap == 0) own.gap = 7;
	if (has_box || own.bare) own.halo.a = 0;
	else if (!own.halo.a) own.halo = s->inks.paper;
	const PenType type = type_of(s, &own);
	const double size = own.size * s->own->letter_size;
	double w = 0, h = count * size * 1.12;
	for (int i = 0; i < count; i++) w = fmax(w, type_width(lines[i], size, type.face, type.spacing));
	if (has_box) w += 7, h += 5;
	const bool is_shown = left_of(s->asked++ * 0.618, 1) < share_of(s, MAP_NAMES) * 1.001;
	const int places = own.is_centered ? 1 : (own.steps + 1) * 8;
	for (int i = 0; i < places; i++) {
		const double gap = own.gap + i / 8 * 5;
		const Vec off = own.is_centered ? (Vec){-w / 2, -h / 2} : (Vec[]){{gap, -h / 2}, {-gap - w, -h / 2}, {-w / 2, gap}, {-w / 2, -gap - h},
			{gap * 0.8, gap * 0.6}, {gap * 0.8, -gap * 0.6 - h}, {-gap * 0.8 - w, gap * 0.6}, {-gap * 0.8 - w, -gap * 0.6 - h}}[i % 8];
		const double x = at.x + off.x, y = at.y + off.y;
		/* Cut off by the edge, a word is only half of one. */
		if (fabs(x + w / 2) + w / 2 > s->width / 2 || fabs(y + h / 2) + h / 2 > s->height / 2) continue;
		if (!own.is_centered && !is_free(s, x - 1, y - 1, x + w + 1, y + h + 1)) continue;
		take(s, x, y, x + w, y + h);
		if (!is_shown) return;
		/* Its box and letters stand together, however the land rises under them. */
		const double level = height_at(s, at);
		if (has_box) {
			const Vec on = lifted_at(s, (Vec){x, y}, &level);
			s->pen.areas++;
			pen_rimmed_area(&s->pen, own.box, own.color, 1.1 * s->unit);
			pen_outline(&s->pen, (Vec[]){on, {on.x + w * s->unit, on.y}, {on.x + w * s->unit, on.y + h * s->unit}, {on.x, on.y + h * s->unit}}, 4);
		}
		for (int k = 0; k < count; k++)
			pen_type(&s->pen, lines[k], lifted_at(s, (Vec){x + (has_box ? 3.5 : 0), y + (has_box ? 2.5 : 0) + (k + 0.56) * size * 1.12}, &level), &type);
		return;
	}
}

/* --- What's strewn over it, and what goes by --- */

int strewn(Sheet *s, int name, double apart, int most, Vec **spots) {
	Rng rng = rng_make(s->seed * 911 + name * 77 + 5);
	int count = 0;
	Vec *all = *spots = spots_for(s, most > 0 ? most : 0);
	for (int i = 0; i < most * 5 && count < most; i++) {
		const double x = rng_next(&rng), y = rng_next(&rng);
		const Vec at = {(x - 0.5) * s->width, (y - 0.5) * s->height};
		int k = 0;
		while (k < count && far(all[k], at) > apart) k++;
		if (k == count) all[count++] = at;
	}
	return count;
}

int travelers_on(const Sheet *s, const Poly *lines, int count, double each, Traveler *out) {
	const int many = (int)fmin(js_round(count * each * share_of(s, MAP_TRAVELERS) * 2), MOST_TRAVELERS);
	for (int i = 0; i < many; i++) {
		const double share = left_of(i * 0.382 + 0.2 + s->p->finish.flow_shift, 1);
		out[i].at = along_line(lines[i % count].p, lines[i % count].n, share, &out[i].way);
		/* It grows from nothing at one end, and is gone at the other. */
		out[i].size = between(fmin(share, 1 - share) * 14, 0, 1);
	}
	return many;
}
