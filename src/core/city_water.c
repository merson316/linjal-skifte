#include "city_parts.h"

/* What a lake of an Isometric city shows: what stands behind it, upside down, its lit windows among it; shallows along its
 * near shore; and what the sun lays on it while it's low. A mirrored city is a city: turned over, what's nearer hides what's
 * farther just as it does above, so the same horizon says what's seen of it. */

#define LAKE_DEPTH 0.3 /* under its streets, in plots */
#define WIDEST 2.4     /* the widest street that's left out of what it shows */

/* How far something behind a lake is from its shore; below 0 it isn't behind it. */
static double away_from(const Plot *lake, const Plot *one) { return fmax(lake->i0 - one->i1, lake->j0 - one->j1); }

/* Whether something stands behind a lake, near and high enough to be seen in it. */
static bool is_mirrored_to(const Plot *lake, const Plot *one, double top, const View *view) {
	double away = away_from(lake, one), nearer = held(away, 0, WIDEST);
	return away > -0.01 && view_at(view, one->i0, one->j1, 0).x < view_at(view, lake->i1, lake->j0, 0).x &&
		view_at(view, one->i1, one->j0, 0).x > view_at(view, lake->i0, lake->j1, 0).x &&
		view_at(view, one->i1 + nearer, one->j1 + nearer, -(top + LAKE_DEPTH * 2)).y > view_at(view, lake->i0, lake->j0, 0).y;
}
bool is_mirrored(const Plot *lake, const Volume *one, const View *view) { return is_mirrored_to(lake, &one->plot, one->z1 + one->pitch, view); }

static double top_of(const Volume *one) {
	double top = one->z1 + one->pitch;
	for (int i = 0; i < one->on_count; i++) top = fmax(top, top_of(one->on[i]));
	return top;
}

static bool is_water_at(const Town *t, double i, double j) {
	for (int k = 0; k < t->lakes.n; k++) {
		const Plot *p = &t->lakes.v[k];
		if (i > p->i0 && i < p->i1 && j > p->j0 && j < p->j1) return true;
	}
	return false;
}

/* The shallows along a lake's near shore, widest halfway along each side: a lighter band. */
static void lay_shallows(Town *t, const Plot *lake) {
	Rng own = own_random(t->seed, js_round(lake->i0 * 10), js_round(lake->j0 * 10), 61);
	double turns[2], large[2], mi = (lake->i0 + lake->i1) / 2, mj = (lake->j0 + lake->j1) / 2;
	for (int k = 0; k < 2; k++) turns[k] = rng_next(&own);
	for (int k = 0; k < 2; k++) large[k] = rng_next(&own);
	for (int k = 0; k < 2; k++) {
		if (k ? is_water_at(t, lake->i1 + 0.01, mj) : is_water_at(t, mi, lake->j1 + 0.01)) continue;
		double length = k ? lake->j1 - lake->j0 : lake->i1 - lake->i0;
		Vec corners[15];
		for (int i = 0; i < 15; i++) {
			double s = i == 0 ? 0 : i == 1 ? 1 : 1 - (i - 1) / 14.0;
			double off = i < 2 ? 0 : fmin(0.9, length * 0.16) * (0.75 + large[k] * 0.5) * pow(sin(M_PI * s),
				0.7) * (1 + 0.22 * sin(TAU * (s * 1.6 + turns[k])));
			corners[i] = k ? (Vec){lake->i1 - off, lake->j0 + s * length} : (Vec){lake->i0 + s * length, lake->j1 - off};
		}
		put_flat(t, STILL, ON_WATER + 4, PART(P_SHALLOWS, 0, 0, 0, 0), corners, 15);
	}
}

/* A stroke of light or of open water, level on the page: about its middle, so long to each side, and as it is now. */
static void lay_glint(Town *t, int level, Part part, double x, double y, double half, double thin, double turn) {
	double reach = half * (0.74 + 0.26 * sin(TAU * (t->flow * 3 + turn)));
	Poly stroke = in_picture(t, (Vec[]){{x - reach, y}, {x - reach * 0.3, y - thin}, {x + reach * 0.4, y - thin * 0.8}, {x + reach, y},
		{x + reach * 0.3, y + thin}, {x - reach * 0.4, y + thin * 0.8}}, 6);
	put_loop(t, MOVING, level, part, stroke.p, stroke.n);
}

/* Where a lake's far and near shore are on the page, straight over a place. */
static void shores_at(const Plot *lake, const View *v, double x, double *top, double *bottom) {
	double across = (x - v->middle.x) / v->half_w;
	*top = v->middle.y + fmax(lake->i0 * 2 - across, lake->j0 * 2 + across) * v->half_h;
	*bottom = v->middle.y + fmin(lake->i1 * 2 - across, lake->j1 * 2 + across) * v->half_h;
}

/* The sun's own light: strokes one under another, short far off and longer near. */
static void lay_sun(Town *t, const Plot *lake, double share, enum PartKind part) {
	const View *v = &t->view;
	double x = lerp(view_at(v, lake->i0, lake->j1, 0).x, view_at(v, lake->i1, lake->j0, 0).x, share), top, bottom;
	shores_at(lake, v, x, &top, &bottom);
	Rng own = own_random(t->seed, js_round(lake->i0 * 10), js_round(share * 100), 62);
	double apart = fmax(v->half_h * 0.34, t->unit * 5), from = top + LAKE_DEPTH * v->rise + apart;
	for (double y = from; y < bottom - apart * 0.8; y += apart) {
		double down = (y - from) / fmax(bottom - from, 1), aside = rng_next(&own), length = rng_next(&own), turn = rng_next(&own);
		if (rng_next(&own) < 0.12) continue;
		double wide = v->half_w * lerp(0.2, 1.15, pow(down, 0.8));
		lay_glint(t, ON_WATER + 12, PART(part, 0, 0, 0, 0), x + (aside - 0.5) * wide * 0.9, y, wide * (0.35 + length * 0.65),
			fmax(v->half_h * lerp(0.045, 0.1, down), t->unit * 0.9), turn);
	}
}

/* A lamp's light in the water under the far shore: a few strokes, less and less of them. */
static void lay_lamp(Town *t, const Plot *lake, Vec lamp) {
	static const uint8_t shares[] = {100, 72, 85, 50, 34};
	const View *v = &t->view;
	double x = view_at(v, lamp.x, lamp.y, 0).x, top, bottom;
	Part part = PART(P_LAMP, lamp_light(t, lamp), 0, 0, 50);
	shores_at(lake, v, x, &top, &bottom);
	double apart = fmax(v->half_h * 0.2, t->unit * 3.2), first = top + LAKE_DEPTH * v->rise + apart * 0.8;
	put_loop(t, MOVING, ON_WATER + 11, part, NULL, 0);
	for (int k = 0; k < 5; k++) {
		double y = first + k * apart * (1 + k * 0.12);
		if (y < bottom - t->unit * 2)
			lay_glint(t, ON_WATER + 11, part, x + (k % 2 == 0 ? -1 : 1) * v->half_w * 0.02, y, v->half_w * 0.17 * (shares[k] / 100.0),
				fmax(v->half_h * 0.05, t->unit * 0.9), fmod(x / 97 + k * 0.23, 1) + 1);
	}
}

/* --- What stands behind it --- */

/* From here on the page is upside down: up is down into the water. */
typedef struct {
	Town *t;
	Horizon horizon;
	double nearer; /* the street between is left out by so much */
	Vec left, right;
} Mirror;

static Vec over(const Mirror *m, double i, double j, double z) {
	Vec at = view_at(&m->t->view, i, j, -2 * LAKE_DEPTH - z);
	return (Vec){at.x, -at.y};
}

static Vec mirrored(const Mirror *m, double i, double j, double z) {
	Vec at = over(m, i, j, z);
	return (Vec){at.x, at.y - m->nearer};
}

/* What's seen of a face in this water, the right way up. */
static void put_mirrored(Mirror *m, int section, int level, Part part, const Face *face) {
	Town *t = m->t;
	const View *v = &t->view;
	const Polys *pieces = horizon_seen(&m->horizon, face);
	for (int i = 0; i < pieces->n; i++) {
		Poly one = pieces->v[i];
		for (int k = 0; k < one.n; k++) one.p[k].y = -one.p[k].y;
		one = poly_clip(t->arena, one, m->left, (Vec){-v->half_h, v->half_w});
		one = poly_clip(t->arena, one, m->right, (Vec){v->half_h, v->half_w});
		one = poly_in_box(t->arena, one, t->w, t->h);
		if (one.n > 2) put_loop(t, section, level, part, one.p, one.n);
	}
}

static void put_wall(Mirror *m, const Volume *one, enum Facing facing, const Face *face) {
	int shade = (int)js_round(held(one->shade, 0, 1) * SHADES);
	put_mirrored(m, STILL, ON_WATER + 6, PART(P_MIRROR, shade, facing, one->wall_set, 0), face);
}

static Face side_of(const Mirror *m, Vec from, Vec to, double z0, double z1, const Vec *ridge) {
	Face face = {.upper = {mirrored(m, from.x, from.y, z1)}, .lower = {mirrored(m, from.x, from.y, z0), mirrored(m, to.x, to.y, z0)},
		.uppers = 1, .lowers = 2};
	if (ridge) face.upper[face.uppers++] = *ridge;
	face.upper[face.uppers++] = mirrored(m, to.x, to.y, z1);
	return face;
}

static void lay_mirrored(Mirror *m, const Volume *one) {
	const Plot p = one->plot;
	const double ci = (p.i0 + p.i1) / 2, cj = (p.j0 + p.j1) / 2, top = one->z1 + one->pitch;
	Face faces[4];
	int count = 2;
	if (one->kind == BOX) {
		const Vec a = {p.i0, p.j1}, b = {p.i1, p.j1}, c = {p.i1, p.j0};
		Vec light_ridge = mirrored(m, ci, p.j1, top), shade_ridge = mirrored(m, p.i1, cj, top), tip = mirrored(m, ci, cj, top);
		faces[0] = side_of(m, a, b, one->z0, one->z1, one->roof == RIDGE_J ? &light_ridge : NULL);
		faces[1] = side_of(m, b, c, one->z0, one->z1, one->roof == RIDGE_I ? &shade_ridge : NULL);
		if (one->roof == POINT) {
			Vec left = mirrored(m, a.x, a.y, one->z1), middle = mirrored(m, b.x, b.y, one->z1), right = mirrored(m, c.x, c.y, one->z1);
			faces[2] = face_of((Vec[]){left, tip, middle}, 3);
			faces[3] = face_of((Vec[]){middle, tip, right}, 3);
			count = 4;
		}
	} else {
		static const int8_t drum[3][2] = {{-10, 10}, {0, 10}, {10, 10}}, dome[5][2] = {{-10, 0}, {-7, 7}, {0, 10}, {7, 7}, {10, 0}};
		double wide = fmin(p.i1 - p.i0, p.j1 - p.j0) / 2 * M_SQRT2 * m->t->view.half_w;
		Vec foot = mirrored(m, ci, cj, one->z0), head = mirrored(m, ci, cj, top);
		int half = one->kind == DRUM ? 1 : 2;
		for (int k = 0; k < 2; k++) {
			Face *face = &faces[k];
			face->uppers = half + 1, face->lowers = 2;
			for (int i = 0; i <= half; i++) {
				const int8_t *at = one->kind == DRUM ? drum[k * half + i] : dome[k * half + i];
				face->upper[i] = (Vec){foot.x + at[0] / 10.0 * wide, lerp(foot.y, head.y, at[1] / 10.0)};
			}
			face->lower[0] = (Vec){face->upper[0].x, foot.y};
			face->lower[1] = (Vec){face->upper[half].x, foot.y};
		}
	}
	for (int k = 0; k < count; k++) put_wall(m, one, k % 2 ? SHADE : LIGHT, &faces[k]);
	for (int k = 0; k < one->pane_count; k++) {
		const Pane *pane = &one->panes[k];
		Vec from = pane->on_light ? (Vec){p.i0 + pane->from, p.j1} : (Vec){p.i1, p.j1 - pane->from};
		Vec to = pane->on_light ? (Vec){p.i0 + pane->to, p.j1} : (Vec){p.i1, p.j1 - pane->to};
		Face face = side_of(m, from, to, pane->low, pane->high, NULL);
		put_mirrored(m, MOVING, ON_WATER + 7, PART(P_WINDOW, pane->at, 0, 0, 55), &face);
	}
	for (int k = 0; k < count; k++) horizon_cover(&m->horizon, &faces[k]);
	/* What stands on it is set back from its walls, so they hide the foot of that. */
	for (int k = 0; k < one->on_count; k++) lay_mirrored(m, one->on[k]);
}

/* The far shore hides what's behind it up to where its own wall ends in the water. */
static void cover_shore(Mirror *m, Vec from, Vec to, bool is_water) {
	double z = is_water ? -2 * LAKE_DEPTH : 0;
	Face face = {.upper = {over(m, from.x, from.y, z), over(m, to.x, to.y, z)}, .uppers = 2};
	horizon_cover(&m->horizon, &face);
}

/* Strokes of open water over what's mirrored, more of them the farther it reaches from the shore. */
static void break_up(const Mirror *m, const Plot *lake) {
	Town *t = m->t;
	const View *v = &t->view;
	Rng own = own_random(t->seed, js_round(lake->i0 * 10), js_round(lake->j0 * 10), 63);
	double apart = fmax(v->half_h * 0.3, t->unit * 5), step = v->half_w * 0.8, top = view_at(v, lake->i0, lake->j0, 0).y;
	int rows = (int)ceil((view_at(v, lake->i1, lake->j1, 0).y - top) / apart);
	for (int row = 1; row < rows; row++) {
		for (double x = m->left.x; x < m->right.x; x += step) {
			double aside = rng_next(&own), down = rng_next(&own), length = rng_next(&own), turn = rng_next(&own), is_in = rng_next(&own);
			Vec at = {x + aside * step, top + (row + down * 0.5) * apart};
			double shore, bottom;
			shores_at(lake, v, at.x, &shore, &bottom);
			double far = (at.y - shore) / fmax(v->rise * 5, 1);
			if (at.y > bottom || far < 0.12 || is_in > 0.12 + far * 0.75 || horizon_shows(&m->horizon, at.x, -at.y)) continue;
			far = fmin(far, 1);
			lay_glint(t, ON_WATER + 8, PART(P_WATER, 0, 0, 0, 0), at.x, at.y, v->half_w * (0.22 + length * 0.4 + far * 0.25),
				fmax(v->half_h * lerp(0.03, 0.09, far), t->unit * 0.7), turn);
		}
	}
}

/* Short glints, in twos and threes, where it's laid out by its own places. */
static void lay_ripples(Town *t, const Plot *lake) {
	if (t->view.half_w * 0.04 < t->unit * 0.7) return;
	for (int a = (int)ceil(lake->i0 / 1.6); a * 1.6 < lake->i1; a++) {
		for (int b = (int)ceil(lake->j0 / 1.6); b * 1.6 < lake->j1; b++) {
			Rng own = own_random(t->seed, a, b, 31);
			double is_in = rng_next(&own), x = rng_next(&own), y = rng_next(&own), length = rng_next(&own), count = rng_next(&own),
				turn = rng_next(&own);
			for (int k = 0; is_in <= 0.42 && k < 1 + count * 2; k++) {
				double from = a * 1.6 + x * 1.2 + k * 0.22, j = b * 1.6 + y * 1.2 + k * 0.2, to = from + 0.3 + length * 0.4 - k * 0.1;
				double middle = (from + to) / 2, half = (to - from) / 2 * (0.55 + 0.45 * sin(TAU * (t->flow * 2 + turn + k * 0.12)));
				if (from > lake->i0 + 0.4 && to < lake->i1 - 0.2 && j > lake->j0 + 0.4 && j < lake->j1 - 0.2 && half > 0.02)
					put_plot(t, MOVING, ON_WATER + 10, PART(P_RIPPLE, 0, 0, 0, 0), &(Plot){middle - half, j, middle + half, j + 0.05});
			}
		}
	}
}

static void lay_lake(Town *t, const Plot *lake) {
	const View *v = &t->view;
	Mirror m = {.t = t, .left = view_at(v, lake->i0, lake->j1, 0), .right = view_at(v, lake->i1, lake->j0, 0)};
	Vec apex = view_at(v, lake->i0, lake->j0, 0), foot = view_at(v, lake->i1, lake->j1, 0);
	if (m.right.x < 0 || m.left.x > t->w || foot.y < 0 || apex.y > t->h) return;
	lay_shallows(t, lake);
	/* The street between would leave only the tops of houses in the water, far from the shore, so it's left out: the first
	 * row stands right at the water, and the rest behind that. */
	const Volume **behind = arena_alloc(t->arena, ((size_t)t->standing_count + 1) * sizeof *behind);
	int count = 0;
	double nearest = WIDEST;
	for (int i = 0; i < t->standing_count; i++) {
		const Volume *one = t->standing[i].volume;
		if (!one || !is_mirrored_to(lake, &one->plot, top_of(one), v)) continue;
		behind[count++] = one;
		nearest = fmin(nearest, away_from(lake, &one->plot));
	}
	m.nearer = fmax(nearest, 0) * 2 * v->half_h;
	m.horizon = horizon_new(t->m, m.left.x, m.right.x, -foot.y, -apex.y);
	cover_shore(&m, (Vec){lake->i0, lake->j1}, (Vec){lake->i0, lake->j0}, is_water_at(t, lake->i0 - 0.01, (lake->j0 + lake->j1) / 2));
	cover_shore(&m, (Vec){lake->i0, lake->j0}, (Vec){lake->i1, lake->j0}, is_water_at(t, (lake->i0 + lake->i1) / 2, lake->j0 - 0.01));
	for (int i = 0; i < count; i++) lay_mirrored(&m, behind[i]);
	break_up(&m, lake);
	if (fmin(lake->i1 - lake->i0, lake->j1 - lake->j0) >= 2.4 && v->half_w * 0.1 > t->unit) {
		lay_sun(t, lake, 0.36, P_MORNING);
		lay_sun(t, lake, 0.64, P_EVENING);
	}
	for (int i = 0; i < t->lamp_count && lamp_light(t, t->lamps[i]) >= 0; i++) {
		const Vec at = t->lamps[i];
		double away = away_from(lake, &(Plot){at.x, at.y, at.x, at.y});
		if (away > 0 && away < WIDEST && !is_water_at(t, at.x, at.y)) lay_lamp(t, lake, at);
	}
}

void water_lay(Town *t) {
	put_loop(t, MOVING, ON_WATER + 12, PART(P_MORNING, 0, 0, 0, 0), NULL, 0);
	put_loop(t, MOVING, ON_WATER + 12, PART(P_EVENING, 0, 0, 0, 0), NULL, 0);
	for (int i = 0; i < t->lakes.n; i++) lay_lake(t, &t->lakes.v[i]);
	for (int i = 0; i < t->lakes.n; i++) lay_ripples(t, &t->lakes.v[i]);
}
