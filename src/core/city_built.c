#include "city_parts.h"

/* An Isometric city as it's built and drawn, from the front to the back. */

#define FLOOR 0.34       /* how high one floor is, and how far apart windows are, in plots */
#define WINDOW_STEP 0.3
#define LEAST_TIP 1.8    /* how tall something is that a beacon can be on */

/* --- What's drawn, by what it is and its level --- */

static Lot *lot_of(Town *t, int section, int level, Part part) {
	int *head = &t->heads[((unsigned)level * 7 + part * 0x9e3779b1u + (part >> 11)) >> 7 & 255];
	for (int at = *head; at; at = t->lots[at - 1].next) {
		Lot *lot = &t->lots[at - 1];
		if (lot->part == part && lot->level == level && lot->section == section) return lot;
	}
	ADD(t->arena, t->lots, t->lot_count, (Lot){.level = level, .next = *head, .section = (uint8_t)section, .part = part, .color = hue_of(&t->hues, part)});
	*head = t->lot_count;
	return &t->lots[t->lot_count - 1];
}

void put_loop(Town *t, int section, int level, Part part, const Vec *corners, int count) {
	if (corners && count < 3) return;
	Lot *lot = lot_of(t, section, level, part);
	if (!corners || !lot->color.a) return;
	polys_add(t->arena, &lot->loops, corners, count);
	Poly loop = lot->loops.v[lot->loops.n - 1];
	/* All go round the same way, so where two lie over one another there's no hole. */
	bool turns = poly_signed_area(loop) < 0;
	for (int i = 0; i < count; i++) {
		Vec at = corners[turns ? count - 1 - i : i];
		loop.p[i] = (Vec){js_round(at.x * 1000) / 1000, js_round(at.y * 1000) / 1000};
	}
}

Poly in_picture(Town *t, const Vec *corners, int count) {
	Poly poly = {arena_alloc(t->arena, (size_t)count * sizeof(Vec)), count};
	bool is_in = true;
	memcpy(poly.p, corners, (size_t)count * sizeof(Vec));
	for (int i = 0; i < count; i++) is_in &= corners[i].x >= 0 && corners[i].x <= t->w && corners[i].y >= 0 && corners[i].y <= t->h;
	if (!is_in) return poly_in_box(t->arena, poly, t->w, t->h);
	poly.n = corners_tidy(poly.p, count);
	return poly;
}

void put_flat(Town *t, int section, int level, Part part, const Vec *plan, int count) {
	Vec corners[16];
	for (int i = 0; i < count; i++) corners[i] = view_at(&t->view, plan[i].x, plan[i].y, 0);
	Poly poly = in_picture(t, corners, count);
	put_loop(t, section, level, part, poly.p, poly.n);
}

void put_plot(Town *t, int section, int level, Part part, Plot p) {
	put_flat(t, section, level, part, (Vec[]){{p.i0, p.j0}, {p.i1, p.j0}, {p.i1, p.j1}, {p.i0, p.j1}}, 4);
}

static void put_plots(Town *t, int section, int level, Part part, Plots plots) {
	for (int i = 0; i < plots.n; i++) put_plot(t, section, level, part, plots.v[i]);
}

/* What's seen of a face. The horizon keeps to the other three sides of the picture; the top one cuts it here. */
static const Polys *seen_of(Town *t, Horizon *h, const Face *face) {
	Polys *seen = (Polys *)horizon_seen(h, face);
	int kept = 0;
	for (int i = 0; i < seen->n; i++) {
		Poly one = seen->v[i];
		bool is_over = false;
		for (int k = 0; k < one.n; k++) is_over |= one.p[k].y < 0;
		if (is_over) one = poly_in_box(t->arena, one, t->w, t->h);
		if (one.n > 2) seen->v[kept++] = one;
	}
	seen->n = kept;
	return seen;
}

static bool put_pieces(Town *t, int section, int level, Part part, const Polys *pieces) {
	for (int i = 0; i < pieces->n; i++) put_loop(t, section, level, part, pieces->v[i].p, pieces->v[i].n);
	return pieces->n > 0;
}

bool put_seen(Town *t, Horizon *h, int section, int level, Part part, const Face *face) {
	return put_pieces(t, section, level, part, seen_of(t, h, face));
}

static bool seen(Town *t, int level, Part part, const Face *face) { return put_seen(t, &t->horizon, STILL, level, part, face); }

/* --- Shadows --- */

/* What a box throws on what lies so high. */
static Plot shadow_of(const Volume *one, double z, double length) {
	double near = fmax(one->z0 - z, 0) * length, far = (one->z1 - z) * length;
	return (Plot){one->plot.i0 + fmin(near, far), one->plot.j0, one->plot.i1 + fmax(near, far), one->plot.j1};
}

static bool is_within(const Plot *one, const Plot *other) {
	return one->i1 <= other->i1 && one->i0 >= other->i0 && one->j0 >= other->j0 && one->j1 <= other->j1;
}

/* On the ground, but for shadows that lie inside the one of what they stand on. */
static void throw_shadows(Town *t, Plots *thrown, const Volume *one, const Plot *under) {
	const Plot shadow = shadow_of(one, 0, t->shadow_length);
	bool is_inside = under && is_within(&shadow, under);
	if (!is_inside) ADD(t->arena, thrown->v, thrown->n, shadow);
	for (int i = 0; i < one->on_count; i++) throw_shadows(t, thrown, one->on[i], is_inside ? under : &shadow);
}

/* All that throws a shadow on a row of plots, by `j`: where each row's start among them, for `rows` rows from the first. */
typedef struct {
	int first, rows;
	int *starts;
	Volume **thrower;
} Throwers;

static void gather(Town *t, Volume *one) {
	ADD(t->arena, t->volumes, t->volume_count, one);
	for (int i = 0; i < one->on_count; i++) gather(t, one->on[i]);
}

static Throwers throwers_of(Town *t) {
	Throwers by = {0};
	int last = 0;
	if (!t->volume_count) return by;
	by.first = INT32_MAX;
	for (int i = 0; i < t->volume_count; i++) {
		by.first = (int)fmin(by.first, floor(t->volumes[i]->plot.j0));
		last = i ? (int)fmax(last, ceil(t->volumes[i]->plot.j1)) : (int)ceil(t->volumes[i]->plot.j1);
	}
	by.rows = last - by.first + 1;
	by.starts = arena_alloc(t->arena, ((size_t)by.rows + 2) * sizeof(int));
	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < t->volume_count; i++)
			for (int j = (int)floor(t->volumes[i]->plot.j0); j < t->volumes[i]->plot.j1; j++) {
				int *start = &by.starts[j - by.first + 2 - pass];
				if (pass) by.thrower[(*start)++] = t->volumes[i];
				else ++*start;
			}
		if (pass) break;
		for (int k = 1; k < by.rows + 2; k++) by.starts[k] += by.starts[k - 1];
		by.thrower = arena_alloc(t->arena, ((size_t)by.starts[by.rows + 1] + 1) * sizeof(Volume *));
	}
	return by;
}

/* Where higher houses beside a roof, and what stands on it, leave it in shade: over what's seen of the roof. */
static void shade_roof(Town *t, const Throwers *by, const Volume *roof, int number, int level) {
	const Plot *on = &roof->plot;
	Plots shades = {0};
	for (int j = (int)floor(on->j0); j < on->j1; j++) {
		for (int k = by->starts[j - by->first]; k < by->starts[j - by->first + 1]; k++) {
			Volume *one = by->thrower[k];
			if (one->z1 - roof->z1 <= 0.03 || one == roof || one->stamp == number) continue;
			one->stamp = number;
			Plot s = shadow_of(one, roof->z1, t->shadow_length);
			s = (Plot){fmax(s.i0, on->i0), fmax(s.j0, on->j0), fmin(s.i1, on->i1), fmin(s.j1, on->j1)};
			if (s.i1 - s.i0 > 0.01 && s.j1 - s.j0 > 0.01) ADD(t->arena, shades.v, shades.n, s);
		}
	}
	if (shades.n > 1) shades = plots_united(t->arena, shades.v, shades.n);
	for (int i = 0; i < shades.n; i++) {
		const Plot *s = &shades.v[i];
		const Vec corners[4] = {view_at(&t->view, s->i0, s->j0, roof->z1), view_at(&t->view, s->i1, s->j0, roof->z1),
			view_at(&t->view, s->i1, s->j1, roof->z1), view_at(&t->view, s->i0, s->j1, roof->z1)};
		Face face = face_of(corners, 4);
		put_seen(t, &t->horizon, SHADOWS, level, PART(P_SHADOW, 0, 0, 0, 0), &face);
	}
}

/* --- Houses --- */

typedef struct {
	Town *t;
	Throwers throwers;
	double floors, steps; /* as high and as far apart as can still be seen */
	struct Tip {
		Vec at;
		double height, turn, deal;
		Polys light, glow;
	} *tips;
	int tip_count, roof_count;
	bool has_beacons, has_shadows, has_windows;
} Drawing;

static int shade_at(double shade) { return (int)js_round(held(shade, 0, 1) * SHADES); }

/* A window that can have a light on, over the wall or the dark window that's there without: which light it has, or -1. */
static int light_in(Drawing *d, const Polys *pieces, double lit_from, Rng *turns) {
	Town *t = d->t;
	if (!pieces->n || !d->has_windows) return -1;
	double turn = rng_next(turns), deal = rng_next(turns), over = t->lit * (1 + 0.55 * sin(TAU * (t->flow + turn))) - lit_from;
	if (!(over > 0)) return -1;
	int at = sort_dealt(&t->city->sorts[CITY_LIGHTS], KIND(LIGHT_WINDOWS), deal);
	if (at < 0) return -1;
	/* It comes on by way of half its light. */
	put_pieces(t, MOVING, ON_WINDOW, PART(P_WINDOW, at, 0, 0, over < t->lit * 0.03 ? 50 : 100), pieces);
	return at;
}

/* A wall as it's seen from its left end to its right one. */
typedef struct {
	Volume *one;
	bool on_light;
	double wide;
	int level;
} Wall;

static Vec on_wall(const Town *t, const Wall *w, double at, double z) {
	const Plot *p = &w->one->plot;
	return w->on_light ? view_at(&t->view, p->i0 + at, p->j1, z) : view_at(&t->view, p->i1, p->j1 - at, z);
}

static Face pane_of(const Town *t, const Wall *w, double from, double to, double low, double high) {
	return (Face){.upper = {on_wall(t, w, from, high), on_wall(t, w, to, high)}, .lower = {on_wall(t, w, from, low), on_wall(t, w, to, low)},
		.uppers = 2, .lowers = 2};
}

static void draw_windows(Drawing *d, const Wall *w) {
	Town *t = d->t;
	Volume *one = w->one;
	const double floors = d->floors, steps = d->steps, wide = w->wide;
	const int count = (int)floor((one->z1 - one->z0 - 0.12) / floors), columns = (int)floor((wide - 0.08) / steps);
	if (count < 1 || columns < 1 || one->windows == W_NONE) return;
	const double margin = (wide - columns * steps) / 2;
	const Part unlit = FACE(shade_at(one->shade), w->on_light ? LIGHT : SHADE, w->on_light ? 20 : 26, one->wall_set);
	Rng rng = rng_make(one->salt * 2 + w->on_light), turns = rng_make(one->salt * 2 + w->on_light + 7e6);
	for (int column = 0; column < columns && one->windows == W_STRIPS; column++) {
		double from = margin + (column + 0.28) * steps;
		Face face = pane_of(t, w, from, from + steps * 0.44, one->z0 + 0.1, one->z1 - 0.1);
		seen(t, w->level, unlit, &face);
	}
	bool is_band = one->windows == W_BANDS;
	for (int floor = 0; floor < count; floor++) {
		double low = one->z0 + 0.1 + floor * floors + floors * 0.2, high = low + floors * 0.52;
		/* Now and then a whole floor is lit, or a wall stays dark. */
		double whole_from = rng_next(&rng) / 0.22;
		for (int column = 0; column < (is_band ? 1 : columns); column++) {
			double from = is_band ? margin * 0.6 + 0.02 : margin + (column + 0.24) * steps, to = is_band ? wide - margin * 0.6 - 0.02 : from + steps * 0.52;
			double own = is_band ? 0 : rng_next(&rng);
			Face face = pane_of(t, w, from, to, low, high);
			const Polys *pieces = seen_of(t, &t->horizon, &face);
			if ((is_band || one->windows == W_GRID) && pieces->n) put_pieces(t, STILL, w->level, unlit, pieces);
			int at = light_in(d, pieces, is_band ? whole_from : fmin(own / 0.55, fmax(whole_from, own / 3)), &turns);
			if (at >= 0 && one->is_mirrored) ADD(t->arena, one->panes, one->pane_count, (Pane){w->on_light, (uint8_t)at, from, to, low, high});
		}
	}
}

/* Whether corners go round clockwise on the page: a side that does is seen from outside. */
static bool is_turned_here(const Vec *corners, int count) { return poly_signed_area((Poly){(Vec *)corners, count}) * 2 > 0.01; }

/* The corners of a roof's sides, each given round clockwise as it's seen from outside: along `i` and `j` at the start, in
 * the middle or at the end (0 to 2), and 1 if it's as high as the top. */
typedef struct {
	uint8_t roof, facing, count, at[4][3];
} RoofSide;
static const RoofSide SIDES[] = {
	{FLAT, UP, 4, {{0, 0, 0}, {2, 0, 0}, {2, 2, 0}, {0, 2, 0}}},
	{RIDGE_I, SLOPE_LIGHT, 4, {{0, 1, 1}, {2, 1, 1}, {2, 2, 0}, {0, 2, 0}}},
	{RIDGE_I, SLOPE_BACK, 4, {{0, 0, 0}, {2, 0, 0}, {2, 1, 1}, {0, 1, 1}}},
	{RIDGE_J, SLOPE_SHADE, 4, {{1, 0, 1}, {2, 0, 0}, {2, 2, 0}, {1, 2, 1}}},
	{RIDGE_J, SLOPE_BACK, 4, {{0, 0, 0}, {1, 0, 1}, {1, 2, 1}, {0, 2, 0}}},
	{POINT, SLOPE_LIGHT, 3, {{1, 1, 1}, {2, 2, 0}, {0, 2, 0}}},
	{POINT, SLOPE_SHADE, 3, {{1, 1, 1}, {2, 0, 0}, {2, 2, 0}}},
	{POINT, SLOPE_BACK, 3, {{0, 0, 0}, {1, 1, 1}, {0, 2, 0}}},
	{POINT, UP, 3, {{0, 0, 0}, {2, 0, 0}, {1, 1, 1}}},
};

/* A wall between two corners on the ground, with the top of a gable halfway if there's one. */
static Face wall_of(const Town *t, const Volume *one, Vec from, Vec to, bool has_gable) {
	const View *v = &t->view;
	Face face = {.upper = {view_at(v, from.x, from.y, one->z1)}, .lower = {view_at(v, from.x, from.y, one->z0), view_at(v, to.x, to.y, one->z0)},
		.uppers = 1, .lowers = 2};
	if (has_gable) face.upper[face.uppers++] = view_at(v, (from.x + to.x) / 2, (from.y + to.y) / 2, one->z1 + one->pitch);
	face.upper[face.uppers++] = view_at(v, to.x, to.y, one->z1);
	return face;
}

/* A row of ridges, each upright towards the light and sloping away behind, the front one first. */
static void draw_saw(Town *t, const Volume *one, int level) {
	const Plot p = one->plot;
	const View *v = &t->view;
	int count = (int)fmax(js_round((p.j1 - p.j0) / 0.5), 1), roof = shade_at(one->roof_shade);
	double step = (p.j1 - p.j0) / count, top = one->z1 + one->pitch;
	for (int k = count - 1; k >= 0; k--) {
		double back = p.j0 + k * step, front = p.j0 + (k + 1) * step;
		Vec low_left = view_at(v, p.i0, front, one->z1), low = view_at(v, p.i1, front, one->z1), high = view_at(v, p.i1, front, top),
			high_left = view_at(v, p.i0, front, top), behind = view_at(v, p.i1, back, one->z1), behind_left = view_at(v, p.i0, back, one->z1);
		Face pane = face_of((Vec[]){low_left, low, high, high_left}, 4), side = face_of((Vec[]){low, high, behind}, 3),
			slope = face_of((Vec[]){high_left, high, behind, behind_left}, 4);
		seen(t, level, FACE(roof, LIGHT, 12, one->roof_set), &pane);
		seen(t, level, FACE(shade_at(one->shade), SHADE, 0, one->wall_set), &side);
		seen(t, level, FACE(roof, UP, 0, one->roof_set), &slope);
		horizon_cover(&t->horizon, &pane);
		horizon_cover(&t->horizon, &side);
		horizon_cover(&t->horizon, &slope);
	}
}

/* Each draws one and says what faces it has, for what's behind it. */
static int draw_box(Drawing *d, Volume *one, int level, Face faces[7]) {
	Town *t = d->t;
	const View *v = &t->view;
	const Plot p = one->plot;
	int count = 2, share = shade_at(one->shade), roof = shade_at(one->roof_shade);
	/* The side the light's on, along `i`, and the one in shade, along `j`. */
	faces[0] = wall_of(t, one, (Vec){p.i0, p.j1}, (Vec){p.i1, p.j1}, one->roof == RIDGE_J);
	faces[1] = wall_of(t, one, (Vec){p.i1, p.j1}, (Vec){p.i1, p.j0}, one->roof == RIDGE_I);
	bool lit = seen(t, level, one->is_green ? PART(P_TREE_LIGHT, 0, 0, 0, 0) : FACE(share, LIGHT, 0, one->wall_set), &faces[0]);
	bool shaded = seen(t, level, one->is_green ? PART(P_TREE_SHADE, 0, 0, 0, 0) : FACE(share, SHADE, 0, one->wall_set), &faces[1]);
	bool has_detail = t->city->detail > 0 && !one->is_plain;
	if (lit && (has_detail || one->is_plain)) draw_windows(d, &(Wall){one, true, p.i1 - p.i0, level + 300});
	if (shaded && (has_detail || one->is_plain)) draw_windows(d, &(Wall){one, false, p.j1 - p.j0, level + 300});
	if (one->roof == SAW) {
		draw_saw(t, one, level);
		return count;
	}
	for (size_t i = 0; i < sizeof SIDES / sizeof *SIDES; i++) {
		const RoofSide *side = &SIDES[i];
		if (side->roof != one->roof) continue;
		Vec corners[4];
		const double is[3] = {p.i0, (p.i0 + p.i1) / 2, p.i1}, js[3] = {p.j0, (p.j0 + p.j1) / 2, p.j1};
		for (int k = 0; k < side->count; k++)
			corners[k] = view_at(v, is[side->at[k][0]], js[side->at[k][1]], one->z1 + (side->at[k][2] ? one->pitch : 0));
		if (!is_turned_here(corners, side->count)) continue;
		Face *face = &faces[count++];
		*face = face_of(corners, side->count);
		bool is_seen = seen(t, level, one->is_green ? PART(P_LAWN, 0, 0, 0, 0) : FACE(roof, side->facing, 0, one->roof_set), face);
		if (!is_seen || one->roof != FLAT) continue;
		/* A rim round the roof, and what lies in shade on it. */
		const double rim = 0.055;
		if (has_detail && !one->is_green && rim * v->half_w > t->unit * 1.1 && p.i1 - p.i0 > 0.3 && p.j1 - p.j0 > 0.3) {
			const Plot q = inset(p, rim);
			Face inner = face_of((Vec[]){view_at(v, q.i0, q.j0, one->z1), view_at(v, q.i1, q.j0, one->z1), view_at(v, q.i1, q.j1, one->z1),
				view_at(v, q.i0, q.j1, one->z1)}, 4);
			seen(t, level + 300, FACE(roof, UP, 10, one->roof_set), &inner);
		}
		if (d->has_shadows) shade_roof(t, &d->throwers, one, ++d->roof_count, level + 400);
	}
	return count;
}

/* Along the front of a ring, from the left at 0 to the right at 1: always round the same corners, so what meets there meets
 * exactly. */
static int ring_front(Vec *out, Vec at, double wide, double deep, int sides, double from, double to) {
	double stops[20] = {from, to};
	int count = 2;
	for (int k = 0; k <= sides + 2; k++) {
		double stop = k == sides + 1 ? 0.42 : k == sides + 2 ? 0.68 : (double)k / sides;
		if (stop <= from || stop >= to) continue;
		int into = count++;
		for (; stops[into - 1] > stop; into--) stops[into] = stops[into - 1];
		if (stops[into - 1] != stop) {
			stops[into] = stop;
			continue;
		}
		for (count--; into < count; into++) stops[into] = stops[into + 1];
	}
	for (int i = 0; i < count; i++) {
		double angle = M_PI * (1 - stops[i]);
		out[i] = (Vec){at.x + cos(angle) * wide, at.y + sin(angle) * deep};
	}
	return count;
}

/* And over the top of one, as high as it's given. */
static int ring_over(Vec *out, Vec at, double wide, double tall, int sides, double from, double to) {
	for (int k = 0; k <= sides; k++) {
		double angle = M_PI * (1 - lerp(from, to, (double)k / sides));
		out[k] = (Vec){at.x + cos(angle) * wide, at.y - sin(angle) * tall};
	}
	return sides + 1;
}

/* A round one, as wide as fits its plot. */
static int draw_round(Drawing *d, Volume *one, int level, Face faces[7]) {
	Town *t = d->t;
	const Plot p = one->plot;
	double radius = fmin(p.i1 - p.i0, p.j1 - p.j0) / 2 * M_SQRT2, i = (p.i0 + p.i1) / 2, j = (p.j0 + p.j1) / 2;
	double wide = radius * t->view.half_w, deep = radius * t->view.half_h;
	int sides = (int)held(js_round(wide / (3 * t->unit)), 4, 14), share = shade_at(one->shade);
	Vec foot = view_at(&t->view, i, j, one->z0), head = view_at(&t->view, i, j, one->z1);
	if (one->kind == DOME) {
		double tall = fmax(foot.y - head.y, 1);
		Face *whole = &faces[0], shaded = {.uppers = 0};
		whole->uppers = ring_over(whole->upper, foot, wide, tall, sides, 0, 1);
		whole->lowers = ring_front(whole->lower, foot, wide, deep, sides, 0, 1);
		seen(t, level, FACE(share, UP, 0, one->roof_set), whole);
		/* The side in shade, bounded by a curve down from the top. */
		shaded.uppers = ring_over(shaded.upper, foot, wide, tall, sides, 0.5, 1);
		for (int k = 0; k <= sides; k++) {
			double angle = M_PI / 2 * ((double)k / sides);
			shaded.lower[shaded.lowers++] = (Vec){foot.x + sin(angle) * wide * 0.35, foot.y + deep * 0.92 - (tall + deep * 0.92) * cos(angle)};
		}
		double last = shaded.lower[shaded.lowers - 1].x;
		for (int k = 0; k < whole->lowers; k++)
			if (whole->lower[k].x > last + 0.01) shaded.lower[shaded.lowers++] = whole->lower[k];
		seen(t, level + 300, FACE(share, SLOPE_SHADE, 0, one->roof_set), &shaded);
		return 1;
	}
	static const uint8_t facings[3] = {LIGHT, SLOPE_SHADE, SHADE};
	const double ends[4] = {0, 0.42, 0.68, 1};
	for (int k = 0; k < 3; k++) {
		faces[k].uppers = ring_front(faces[k].upper, head, wide, deep, sides, ends[k], ends[k + 1]);
		faces[k].lowers = ring_front(faces[k].lower, foot, wide, deep, sides, ends[k], ends[k + 1]);
		seen(t, level, FACE(share, facings[k], 0, one->wall_set), &faces[k]);
	}
	faces[3].uppers = ring_over(faces[3].upper, head, wide, deep, sides, 0, 1);
	faces[3].lowers = ring_front(faces[3].lower, head, wide, deep, sides, 0, 1);
	seen(t, level, FACE(shade_at(one->roof_shade), UP, 0, one->roof_set), &faces[3]);
	if (one->windows == W_NONE || t->city->detail <= 0 || one->is_plain) return 4;
	Rng rng = rng_make(one->salt);
	int count = (int)floor((one->z1 - one->z0 - 0.12) / d->floors);
	for (int floor = 0; floor < count; floor++) {
		double low = one->z0 + 0.1 + (floor + 0.2) * d->floors, lit_from = rng_next(&rng) / 0.4;
		Face band;
		band.uppers = ring_front(band.upper, view_at(&t->view, i, j, low + d->floors * 0.5), wide, deep, sides, 0.04, 0.96);
		band.lowers = ring_front(band.lower, view_at(&t->view, i, j, low), wide, deep, sides, 0.04, 0.96);
		const Polys *pieces = seen_of(t, &t->horizon, &band);
		put_pieces(t, STILL, level + 300, FACE(share, SHADE, 5, one->wall_set), pieces);
		light_in(d, pieces, lit_from, &rng);
	}
	return 4;
}

/* A round spot over the top of something, as what's in front leaves it to be seen. */
static Polys spot_at(Town *t, Vec at, double radius, int sides) {
	Vec corners[14];
	Polys kept = {0};
	outline_round(corners, at, radius, sides, M_PI / sides);
	Face face = face_of(corners, sides);
	const Polys *pieces = seen_of(t, &t->horizon, &face);
	for (int i = 0; i < pieces->n; i++) polys_add(t->arena, &kept, pieces->v[i].p, pieces->v[i].n);
	return kept;
}

/* What's tall enough for a beacon, and its top. */
static void note_tip(Drawing *d, const Volume *one) {
	Town *t = d->t;
	double height = one->z1 + one->pitch, i = (one->plot.i0 + one->plot.i1) / 2, j = (one->plot.j0 + one->plot.j1) / 2;
	if (!d->has_beacons || one->on_count || one->is_green || height < LEAST_TIP) return;
	Vec at = view_at(&t->view, i, j, height);
	double wide = fmax(t->view.half_w * 0.05, t->unit * 2);
	at.y -= wide * 0.6;
	Polys light = spot_at(t, at, wide, 8);
	if (!light.n) return;
	Rng own = own_random(t->seed, js_round(i * 20), js_round(j * 20), 52);
	double turn = rng_next(&own), deal = rng_next(&own);
	ADD(t->arena, d->tips, d->tip_count, (struct Tip){at, height, turn, deal, light, spot_at(t, at, wide * 3.4, 14)});
}

static void put_grown(Town *t, int level, Part part, Vec about, const Polys *loops, double by) {
	for (int i = 0; i < loops->n; i++) {
		Poly loop = loops->v[i];
		for (int k = 0; k < loop.n; k++) loop.p[k] = (Vec){lerp(about.x, loop.p[k].x, by), lerp(about.y, loop.p[k].y, by)};
		put_loop(t, MOVING, level, part, loop.p, loop.n);
	}
}

/* Beacons on the tallest roofs, those first, each as large as it is at this moment. */
static void light_beacons(Drawing *d) {
	Town *t = d->t;
	const CitySorts *lights = &t->city->sorts[CITY_LIGHTS];
	Ordered *order = arena_alloc(t->arena, ((size_t)d->tip_count + 1) * sizeof *order);
	int count = 0;
	for (int i = 0; i < d->tip_count; i++) order[i] = (Ordered){-d->tips[i].height, i};
	order_up(order, d->tip_count);
	while (count < d->tip_count && order[count].key <= order[0].key * 0.5) count++;
	for (int k = 0; k < count && (double)k / count < fmin(sorts_total(lights, KIND(LIGHT_BEACONS)), 1); k++) {
		const struct Tip *tip = &d->tips[order[k].at];
		int at = sort_dealt(lights, KIND(LIGHT_BEACONS), tip->deal);
		double large = 0.72 + 0.28 * sin(TAU * (t->flow * 3 + tip->turn));
		put_grown(t, ON_BEACON, PART(P_BEACON, at, 0, 0, 22), tip->at, &tip->glow, large);
		put_grown(t, ON_BEACON + 100, PART(P_BEACON, at, 0, 0, 100), tip->at, &tip->light, large);
	}
}

static void draw_volume(Drawing *d, Volume *one, int level) {
	Town *t = d->t;
	Face faces[7];
	note_tip(d, one);
	for (int i = 0; i < t->lakes.n && !one->is_mirrored; i++) one->is_mirrored = is_mirrored(&t->lakes.v[i], one, &t->view);
	int count = one->kind == BOX ? draw_box(d, one, level, faces) : draw_round(d, one, level, faces);
	/* What stands on it is nearer than all of what's behind, and lies over it. */
	for (int i = 0; i < one->on_count; i++) draw_volume(d, one->on[i], level + 1000);
	for (int i = 0; i < count; i++) horizon_cover(&t->horizon, &faces[i]);
}

/* --- Trees --- */

/* The side of a tall one, from where it's widest up to its point or down to its foot. */
static Vec tall_side(double u, double across, Vec foot, double wide, double tall, bool is_up) {
	double widest = foot.y - tall * 0.27;
	return is_up ? (Vec){foot.x + across * (1 - u * (0.22 + 0.78 * u)), widest + (foot.y - tall - widest) * u} :
		(Vec){foot.x + across * (1 - 0.72 * u * u), widest + (foot.y + wide * 0.18 - widest) * u};
}

static Face tall_between(double left, double right, Vec foot, double wide, double tall, int sides) {
	Face face = {.uppers = 0};
	for (int k = 0; k <= sides; k++) {
		face.upper[face.uppers++] = tall_side((double)k / sides, left, foot, wide, tall, true);
		face.lower[face.lowers++] = tall_side((double)k / sides, left, foot, wide, tall, false);
	}
	for (int k = sides; k >= 0; k--) {
		if (k < sides) face.upper[face.uppers++] = tall_side((double)k / sides, right, foot, wide, tall, true);
		face.lower[face.lowers++] = tall_side((double)k / sides, right, foot, wide, tall, false);
	}
	return face;
}

/* A crown lies between two halves of ovals. */
static Face crown_of(Vec at, double wide, double tall, double under, int sides) {
	Face face;
	face.uppers = ring_over(face.upper, at, wide, tall, sides, 0, 1);
	face.lowers = ring_over(face.lower, at, wide, -under, sides, 0, 1);
	return face;
}

static void draw_tree(Town *t, const Standing *tree) {
	const CitySort *sort = &t->city->sorts[CITY_TREES].at[tree->sort];
	const Part light = sort->has_color ? PART(P_OWN_TREE, tree->sort, LIGHT, 0, 0) : PART(P_TREE_LIGHT, 0, 0, 0, 0);
	const Part shade = sort->has_color ? PART(P_OWN_TREE, tree->sort, SHADE, 0, 0) : PART(P_TREE_SHADE, 0, 0, 0, 0);
	Vec at = view_at(&t->view, tree->i, tree->j, 0);
	double wide = tree->radius * M_SQRT2 * t->view.half_w, high = tree->height * t->view.rise;
	if (wide < t->unit * 4.4) return;
	if (sort->kind == TREE_POINTED) {
		const Vec tip = {at.x, at.y - high}, low = {at.x, at.y + wide * 0.5};
		Face left = face_of((Vec[]){{at.x - wide, at.y}, tip, low}, 3), right = face_of((Vec[]){tip, {at.x + wide, at.y}, low}, 3);
		seen(t, ON_STORY, light, &left);
		seen(t, ON_STORY, shade, &right);
		horizon_cover(&t->horizon, &left);
		horizon_cover(&t->horizon, &right);
		return;
	}
	int sides = (int)held(js_round(wide * 1.2), 4, 9);
	Face crown, lit;
	if (sort->kind == TREE_TALL) {
		double tall = fmax(high, wide * 2);
		crown = tall_between(-wide, wide, at, wide, tall, sides);
		/* A dark edge along the lit side parts it from one right behind it. */
		lit = tall_between(-wide * 0.8, wide * 0.28, at, wide, tall, sides);
	} else {
		double middle = at.y - fmax(high * 0.72, wide * 0.85);
		/* A crown right down to the ground, lit from the upper left. */
		crown = crown_of((Vec){at.x, middle}, wide, wide, at.y + wide * 0.2 - middle, sides);
		lit = crown_of((Vec){at.x - wide * 0.12, middle - wide * 0.04}, wide * 0.84, wide * 0.92, wide * 0.42, sides);
	}
	seen(t, ON_STORY, shade, &crown);
	seen(t, ON_STORY + 300, light, &lit);
	horizon_cover(&t->horizon, &crown);
}

/* --- The ground --- */

/* A street between two crossings: a dashed line down an avenue, stripes to cross at, and lamps. */
static void lay_street(Town *t, Plots *dashes, Plot plot, bool along_i, bool is_avenue) {
	double from = along_i ? plot.i0 : plot.j0, to = along_i ? plot.i1 : plot.j1, near = along_i ? plot.j0 : plot.i0, far = along_i ? plot.j1 : plot.i1;
	double half = t->view.half_w;
	int count = (int)fmax(js_round((to - from) / (is_avenue ? 0.95 : 1.25)), 1);
	for (int k = 0; k < count && half * 0.3 > t->unit * 3; k++) {
		/* Now on one side and now on the other. */
		double at = lerp(from, to, (k + 0.5) / count), over = k % 2 == 0 ? near + 0.06 : far - 0.06;
		ADD(t->arena, t->lamps, t->lamp_count, along_i ? (Vec){at, over} : (Vec){over, at});
	}
	if (t->p->variant == CITY_BLOCKS || t->city->detail <= 0 || half * 0.05 < t->unit * 0.7 || !is_avenue || far - near <= 0.5) return;
	double middle = (near + far) / 2;
#define DASH(a0, a1, b0, b1) ADD(t->arena, dashes->v, dashes->n, along_i ? (Plot){a0, b0, a1, b1} : (Plot){b0, a0, b1, a1})
	for (double at = from + 0.5; at < to - 0.7; at += 0.62) DASH(at, at + 0.3, middle - 0.022, middle + 0.022);
	for (double at = near + 0.1; at < far - 0.1; at += 0.15) DASH(from + 0.1, from + 0.32, at, at + 0.075);
}

int lamp_light(const Town *t, Vec at) {
	const CitySorts *lights = &t->city->sorts[CITY_LIGHTS];
	int lamps[MOST_CITY_SORTS], count = 0;
	for (int i = 0; i < lights->count; i++)
		if (lights->at[i].kind == LIGHT_LAMPS) lamps[count++] = i;
	Rng own = own_random(t->seed, js_round(at.x * 20), js_round(at.y * 20), 51);
	return count ? lamps[pick_by(rng_next(&own), count)] : -1;
}

/* What the lamps lay on the ground. From afar that's one small patch, and up close a round one with a brighter middle. */
static void lay_lamps(Town *t) {
	bool is_close = t->view.half_w * 0.3 >= t->unit * 10;
	double room = t->view.half_w;
	for (int i = 0; i < t->lamp_count; i++) {
		Vec at = view_at(&t->view, t->lamps[i].x, t->lamps[i].y, 0), corners[16];
		int which = lamp_light(t, t->lamps[i]), sides = is_close ? 16 : 10;
		if (which < 0) return;
		if (at.x < -room || at.x > t->w + room || at.y < -room || at.y > t->h + room) continue;
		for (int near = 0; near < 1 + is_close; near++) {
			double reach = (near ? 0.27 : 0.5) * M_SQRT2;
			for (int k = 0; k < sides; k++) {
				double angle = (double)k / sides * TAU;
				corners[k] = (Vec){at.x + cos(angle) * reach * t->view.half_w, at.y + sin(angle) * reach * t->view.half_h};
			}
			Poly pool = in_picture(t, corners, sides);
			put_loop(t, STILL, ON_LAMP + near * 10, PART(P_LAMP, which, 0, 0, near ? 50 : 27), pool.p, pool.n);
		}
	}
}

static bool is_water(const Plots *waters, double i, double j) {
	for (int k = 0; k < waters->n; k++) {
		const Plot *p = &waters->v[k];
		if (i > p->i0 && i < p->i1 && j > p->j0 && j < p->j1) return true;
	}
	return false;
}

/* The walls down to water that's sunk so deep: along the two sides away from who looks. */
static void lay_quays(Town *t, const Plots *waters, double deep) {
	double down = deep * t->view.rise / (2 * t->view.half_h);
	for (int k = 0; k < waters->n; k++) {
		const Plot p = waters->v[k];
		double mi = (p.i0 + p.i1) / 2, mj = (p.j0 + p.j1) / 2;
		if (!is_water(waters, mi, p.j0 - 0.01)) {
			double end = is_water(waters, p.i1 + 0.01, mj) ? p.i1 + down : p.i1;
			put_flat(t, STILL, ON_WATER + 20, PART(P_QUAY_LIGHT, 0, 0, 0, 0),
				(Vec[]){{p.i0, p.j0}, {p.i1, p.j0}, {end, p.j0 + down}, {p.i0 + down, p.j0 + down}}, 4);
		}
		if (!is_water(waters, p.i0 - 0.01, mj)) {
			double end = is_water(waters, mi, p.j1 + 0.01) ? p.j1 + down : p.j1;
			put_flat(t, STILL, ON_WATER + 20, PART(P_QUAY_SHADE, 0, 0, 0, 0),
				(Vec[]){{p.i0, p.j0}, {p.i0 + down, p.j0 + down}, {p.i0 + down, end}, {p.i0, p.j1}}, 4);
		}
	}
}

/* Whether anything on a stretch of the plan, as high as the highest stands, is in the picture. */
static bool is_in_sight(const Town *t, Plot p) {
	const View *v = &t->view;
	return view_at(v, p.i1, p.j0, 0).x > 0 && view_at(v, p.i0, p.j1, 0).x < t->w && view_at(v, p.i1, p.j1, 0).y > 0 &&
		view_at(v, p.i0, p.j0, 0).y - (t->highest + 1) * v->rise < t->h;
}

/* --- All of it --- */

static void dress(Volume *one, uint8_t wall_set, uint8_t roof_set, bool is_plain) {
	one->wall_set = wall_set;
	one->roof_set = roof_set;
	one->is_plain = is_plain;
	for (int i = 0; i < one->on_count; i++) dress(one->on[i], wall_set, roof_set, is_plain);
}

/* In the colours its place in the city gives it: the pattern's own, or a set's. */
static void dress_for(Town *t, Volume *one, bool is_plain, uint32_t near, int a, int b) {
	uint8_t walls = 0, roofs = 0;
	for (int k = 0; k < t->city->set_count; k++) {
		const CityColors *set = &t->city->sets[k];
		bool is_there = !set->place_id[0];
		for (int i = 0; i < t->city->place_count && !is_there; i++)
			is_there = strcmp(t->city->places[i].id, set->place_id) == 0 && (one->place == i || (near >> i & 1));
		Rng own = own_random(t->seed, a, b, 200 + own_place(set->id));
		if (!is_there || rng_next(&own) >= set->share) continue;
		if (set->covers != COVERS_ROOFS) walls = (uint8_t)(k + 1);
		if (set->covers != COVERS_WALLS) roofs = (uint8_t)(k + 1);
	}
	dress(one, walls, roofs, is_plain);
}

/* What lies on the ground, but for what blocks lay there. */
typedef struct {
	Plots dashes, pavements, parks;
} Grounds;

/* What stands in a cell of the plan: a block, or a stretch of a street. */
static void build_cell(Town *t, Grounds *on, int a, int b) {
	const Track *across = &t->along_i.v[a], *down = &t->along_j.v[b];
	const Plot plot = {across->from, down->from, across->to, down->to};
	if (!is_in_sight(t, plot)) return;
	Cell cell = {a, b, t->standing_count, 0, true};
	if (across->is_street || down->is_street) {
		int park = park_over(t, a, b);
		if (park >= 0) {
			Plots *green = t->city->places[park].kind == PLACE_LAKE ? &t->lakes : &on->parks;
			ADD(t->arena, green->v, green->n, plot);
			return;
		}
		if (across->is_street != down->is_street) lay_street(t, &on->dashes, plot, down->is_street, across->is_avenue || down->is_avenue);
	} else {
		int green = green_of(t, across, down), style = style_of(t, across, down);
		bool is_alike = false, is_lake = green >= 0 && t->city->places[green].kind == PLACE_LAKE;
		if (green >= 0) green_build(t, plot, across->index, down->index, green);
		else is_alike = block_build(t, plot, across->index, down->index, style);
		Plots *ground = green < 0 ? &on->pavements : is_lake ? &t->lakes : &on->parks;
		ADD(t->arena, ground->v, ground->n, plot);
		cell.is_open = is_lake;
		cell.count = t->standing_count - cell.first;
		uint32_t near = centers_of(t, across, down);
		for (int k = 0; k < cell.count; k++) {
			Volume *one = t->standing[cell.first + k].volume;
			if (one) dress_for(t, one, style == CITY_BLOCKS, near, across->index * 64 + (is_alike ? 0 : k), down->index);
		}
	}
	ADD(t->arena, t->cells, t->cell_count, cell);
}

void city_build(Town *t) {
	Drawing d = {.t = t};
	const City *city = t->city;
	const CitySorts *lights = &city->sorts[CITY_LIGHTS];
	Grounds on = {0};
	/* Cell by cell from the front, along the way it's seen. */
	for (int away = t->along_i.n + t->along_j.n - 2; away >= 0; away--)
		for (int a = away - t->along_j.n + 1 > 0 ? away - t->along_j.n + 1 : 0; a <= away && a < t->along_i.n; a++)
			build_cell(t, &on, a, away - a);
	const Plots cells = t->lakes;
	t->lakes = plots_united(t->arena, cells.v, cells.n);
	put_plots(t, STILL, ON_PAVEMENT, PART(P_PAVEMENT, 0, 0, 0, 0), on.pavements);
	put_plots(t, STILL, ON_LAWN, PART(P_LAWN, 0, 0, 0, 0), plots_united(t->arena, on.parks.v, on.parks.n));
	put_plots(t, STILL, ON_LAWN, PART(P_LAWN, 0, 0, 0, 0), t->lawns);
	put_plots(t, STILL, ON_PATH, PART(P_PATH, 0, 0, 0, 0), plots_united(t->arena, t->paths.v, t->paths.n));
	put_plots(t, STILL, ON_MARKING, PART(P_MARKING, 0, 0, 0, 0), on.dashes);
	lay_lamps(t);
	put_plots(t, STILL, ON_WATER, PART(P_WATER, 0, 0, 0, 0), t->lakes);
	put_plots(t, STILL, ON_WATER, PART(P_WATER, 0, 0, 0, 0), t->pools);
	lay_quays(t, &cells, 0.3);
	lay_quays(t, &t->pools, 0.1);

	for (int i = 0; i < t->standing_count; i++)
		if (t->standing[i].volume) gather(t, t->standing[i].volume);
	d.has_shadows = hue_of(&t->hues, PART(P_SHADOW, 0, 0, 0, 0)).a > 0;
	if (d.has_shadows) {
		Plots thrown = {0};
		d.throwers = throwers_of(t);
		for (int i = 0; i < t->standing_count; i++)
			if (t->standing[i].volume) throw_shadows(t, &thrown, t->standing[i].volume, NULL);
		t->shades = plots_united(t->arena, thrown.v, thrown.n);
		put_plots(t, SHADOWS, ON_SHADOW, PART(P_SHADOW, 0, 0, 0, 0), t->shades);
	}

	/* Each light has its place among them, whatever is lit first. */
	for (int i = 0; i < lights->count; i++) {
		bool is_window = lights->at[i].kind == LIGHT_WINDOWS;
		if (lights->at[i].kind == LIGHT_LAMPS) continue;
		d.has_windows |= is_window;
		d.has_beacons |= !is_window;
		for (int half = 1; half >= 0; half--) {
			int level = is_window ? ON_WINDOW : half ? ON_BEACON : ON_BEACON + 100;
			put_loop(t, MOVING, level, PART(is_window ? P_WINDOW : P_BEACON, i, 0, 0, !half ? 100 : is_window ? 50 : 22), NULL, 0);
		}
		if (is_window) put_loop(t, MOVING, ON_WATER + 7, PART(P_WINDOW, i, 0, 0, 55), NULL, 0);
	}
	d.has_beacons &= t->hues.after_dark > 0;
	t->lit = fmin(sorts_total(lights, KIND(LIGHT_WINDOWS)), 1) * t->hues.light.windows;
	d.floors = FLOOR * fmax(ceil(11 * t->unit / (FLOOR * t->view.rise)), 1);
	d.steps = WINDOW_STEP * fmax(ceil(9 * t->unit / (WINDOW_STEP * t->view.half_w)), 1);
	t->horizon = horizon_new(t->m, 0, t->w, 0, t->h);
	t->fronts = arena_alloc(t->arena, (size_t)t->along_i.n * (size_t)t->along_j.n * sizeof *t->fronts);
	for (int i = 0; i < t->cell_count; i++) {
		const Cell *cell = &t->cells[i];
		if (cell->is_open) {
			const Track *across = &t->along_i.v[cell->a], *down = &t->along_j.v[cell->b];
			/* Room at either side for what moves past its edge. */
			const double beside = 0.7;
			Horizon *front = arena_alloc(t->arena, sizeof *front);
			*front = horizon_part(&t->horizon, view_at(&t->view, across->from - beside, down->to + beside, 0).x,
				view_at(&t->view, across->to + beside, down->from - beside, 0).x);
			t->fronts[cell->a * t->along_j.n + cell->b] = front;
		}
		for (int k = 0; k < cell->count; k++) {
			const Standing *one = &t->standing[cell->first + k];
			if (one->volume) draw_volume(&d, one->volume, ON_STORY);
			else draw_tree(t, one);
		}
	}
	light_beacons(&d);
}
