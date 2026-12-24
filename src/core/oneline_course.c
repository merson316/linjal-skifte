#include <string.h>

#include "oneline_parts.h"
#include "own.h"

/* Where One line's line lies on the page, Linjal's patternOneLineCourse.ts: its way over the grid, made finer
 * where a shape in the picture asks for it, its turns rounded and the whole of it bent by what pulls and
 * sways it. */

#define MOST_SQUARES 5200 /* the line comes by, however fine it's asked for */
#define MOST_STOPS 12000  /* with what's finer in places */

static double cross(Vec a, Vec b) { return a.x * b.y - a.y * b.x; }

static double or_one(double x) { return x > 0 ? x : 1; }

/* --- Curves --- */

bool curve_is_straight(const Curve *c) {
	return c->p[0].x == c->p[1].x && c->p[0].y == c->p[1].y && c->p[2].x == c->p[3].x && c->p[2].y == c->p[3].y;
}

Vec curve_at(const Curve *curve, double t) {
	const Vec *p = curve->p;
	if (curve_is_straight(curve)) return lerp_vec(p[0], p[3], t);
	double u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
	return (Vec){a * p[0].x + b * p[1].x + c * p[2].x + d * p[3].x, a * p[0].y + b * p[1].y + c * p[2].y + d * p[3].y};
}

/* In two at `t`. */
static void curve_split(const Curve *curve, double t, Curve *first, Curve *rest) {
	const Vec *p = curve->p;
	if (curve_is_straight(curve)) {
		Vec middle = lerp_vec(p[0], p[3], t), start = p[0], end = p[3];
		*first = (Curve){{start, start, middle, middle}};
		*rest = (Curve){{middle, middle, end, end}};
		return;
	}
	Vec start = p[0], end = p[3], a = lerp_vec(p[0], p[1], t), b = lerp_vec(p[1], p[2], t), c = lerp_vec(p[2], p[3], t);
	Vec d = lerp_vec(a, b, t), e = lerp_vec(b, c, t), f = lerp_vec(d, e, t);
	*first = (Curve){{start, a, d, f}};
	*rest = (Curve){{f, e, c, end}};
}

Curve curve_part(const Curve *curve, double from, double to) {
	Curve part = *curve, unused;
	if (from > 0) curve_split(curve, from, &unused, &part);
	if (to < 1) curve_split(&(Curve){{part.p[0], part.p[1], part.p[2], part.p[3]}}, (to - from) / (1 - from), &part, &unused);
	return part;
}

static double curve_length(const Curve *c) {
	if (curve_is_straight(c)) return distance(c->p[0], c->p[3]);
	double rough = distance(c->p[0], c->p[1]) + distance(c->p[1], c->p[2]) + distance(c->p[2], c->p[3]), total = 0;
	int pieces = (int)clamp(ceil(rough / 8), 6, 40);
	Vec last = curve_at(c, 0);
	for (int i = 1; i <= pieces; i++) {
		Vec at = curve_at(c, (double)i / pieces);
		total += distance(last, at);
		last = at;
	}
	return total;
}

/* --- What bends it all --- */

#define TABLE_SIDE 44 /* squares across the longer side of the table that's kept in */
#define CARRY_STEPS 6 /* in which a place is carried to where it ends up */

/* Where a place ends up, and how a step across the page and one down it come out there. */
typedef struct {
	Vec at, across, down;
} Carried;

typedef struct {
	Box box;
	int columns, rows;
	Vec *table; /* how far each place is carried, with one more row and column all round */
} Carry;

typedef struct {
	Vec at, across;
	double reach, strength;
	bool is_band;
} Well;

typedef struct {
	Box box;
	int well_count, land_count;
	Well wells[MOST_FOCUSES];
	double hills[MOST_OF_LINE], forces[MOST_OF_LINE];
	Noise lands[MOST_OF_LINE];
} Stream;

static double wide_of(Box box) { return box.max_x - box.min_x; }
static double tall_of(Box box) { return box.max_y - box.min_y; }

static Vec stream_at(const Stream *s, Vec at) {
	Vec v = {0, 0};
	for (int i = 0; i < s->well_count; i++) {
		const Well *well = &s->wells[i];
		double dx = (at.x - well->at.x) / well->reach, dy = (at.y - well->at.y) / well->reach;
		if (well->is_band) {
			double off = dx * well->across.x + dy * well->across.y;
			double much = -well->strength * off * exp(-off * off / 2) * well->reach;
			v.x += well->across.x * much;
			v.y += well->across.y * much;
		} else {
			double much = -well->strength * exp(-(dx * dx + dy * dy) / 2) * well->reach;
			v.x += dx * much;
			v.y += dy * much;
		}
	}
	double px = at.x - s->box.min_x, py = at.y - s->box.min_y;
	for (int i = 0; i < s->land_count; i++) {
		double hill = s->hills[i];
		v.x += (noise_at(&s->lands[i], px, py) - 0.5) * s->forces[i];
		v.y += (noise_at(&s->lands[i], px + hill * 9.3, py + hill * 5.1) - 0.5) * s->forces[i];
	}
	/* Still at the box's edge, and full strength a little way in. */
	double x = 2 * px / wide_of(s->box) - 1, y = 2 * py / tall_of(s->box) - 1;
	return (Vec){v.x * fmax(1 - x * x * x * x, 0), v.y * fmax(1 - y * y * y * y, 0)};
}

/* Along the stream, which never runs out over the box's edge. Streams don't cross, so neither does a line
 * carried by one, however strong it is. */
static Vec carry_along(const Stream *s, Vec at) {
	const double half = 0.5 / CARRY_STEPS;
	for (int step = 0; step < CARRY_STEPS; step++) {
		Vec a = stream_at(s, at), b = stream_at(s, (Vec){at.x + a.x * half, at.y + a.y * half});
		at = (Vec){at.x + b.x / CARRY_STEPS, at.y + b.y / CARRY_STEPS};
	}
	return at;
}

static Vec *table_at(const Carry *carry, int column, int row) {
	return &carry->table[(row + 1) * (carry->columns + 3) + column + 1];
}

static Vec beyond(Vec inner, Vec next) { return (Vec){inner.x * 2 - next.x, inner.y * 2 - next.y}; }

/* Where what pulls and sways the lines carries a place in the box, or NULL when nothing does. It's worked out
 * for a table of places and read off smoothly between them. */
static Carry *carry_make(Arena *arena, const Pattern *p, Box box, double shift) {
	const OneLine *line = &p->one_line;
	const double width = wide_of(box), height = tall_of(box);
	Stream *s = arena_alloc(arena, sizeof *s);
	s->box = box;
	/* Several together bend it no further than one at its strongest does. */
	double share = 0;
	for (int i = 0; i < line->sway_count; i++) share += line->sways[i].strength;
	share = fmax(share, 1);
	for (int i = 0; i < line->sway_count; i++) {
		const LineSway *sway = &line->sways[i];
		if (sway->strength <= 0) continue;
		int at = s->land_count++;
		s->hills[at] = fmax(width, height) * sway->scale;
		s->forces[at] = sway->strength * s->hills[at] * 0.55 / share;
		s->lands[at] = noise_make(arena, p->seed + 97.0 + own_place(sway->id) * 1009.0, s->hills[at], 0);
		noise_drift(&s->lands[at], shift - js_round(shift), p->finish.field_reach);
	}
	for (int i = 0; i < line->focus_count; i++) {
		const LineFocus *focus = &line->focuses[i];
		if (focus->pull == 0) continue;
		double turn = focus->turn * M_PI / 180;
		s->wells[s->well_count++] = (Well){.at = {box.min_x + focus->x * width, box.min_y + focus->y * height},
			.reach = fmax(focus->size * fmin(width, height) / 2, 1) * 0.72, .strength = focus->pull * 1.05,
			.is_band = focus->shape == SHAPE_BAND, .across = {-sin(turn), cos(turn)}};
	}
	if (!s->land_count && !s->well_count) return NULL;
	double cell = fmax(width, height) / TABLE_SIDE;
	Carry *carry = arena_alloc(arena, sizeof *carry);
	*carry = (Carry){.box = box, .columns = (int)fmax(js_round(width / cell), 4), .rows = (int)fmax(js_round(height / cell), 4)};
	const int columns = carry->columns, rows = carry->rows;
	carry->table = arena_alloc(arena, (size_t)(columns + 3) * (rows + 3) * sizeof(Vec));
	for (int r = 0; r <= rows; r++)
		for (int c = 0; c <= columns; c++) {
			Vec at = {box.min_x + c * width / columns, box.min_y + r * height / rows}, to = carry_along(s, at);
			*table_at(carry, c, r) = (Vec){to.x - at.x, to.y - at.y};
		}
	/* All round, straight on from the two inside them. */
	for (int r = 0; r <= rows; r++) {
		*table_at(carry, -1, r) = beyond(*table_at(carry, 0, r), *table_at(carry, 1, r));
		*table_at(carry, columns + 1, r) = beyond(*table_at(carry, columns, r), *table_at(carry, columns - 1, r));
	}
	for (int c = -1; c <= columns + 1; c++) {
		*table_at(carry, c, -1) = beyond(*table_at(carry, c, 0), *table_at(carry, c, 1));
		*table_at(carry, c, rows + 1) = beyond(*table_at(carry, c, rows), *table_at(carry, c, rows - 1));
	}
	return carry;
}

/* How much each of four places in a row counts between the middle two, and how fast that changes. */
static void weigh(double t, double weights[4], double slopes[4]) {
	double t2 = t * t, t3 = t2 * t;
	weights[0] = (-t3 + 2 * t2 - t) / 2, weights[1] = (3 * t3 - 5 * t2 + 2) / 2;
	weights[2] = (-3 * t3 + 4 * t2 + t) / 2, weights[3] = (t3 - t2) / 2;
	slopes[0] = (-3 * t2 + 4 * t - 1) / 2, slopes[1] = (9 * t2 - 10 * t) / 2;
	slopes[2] = (-9 * t2 + 8 * t + 1) / 2, slopes[3] = (3 * t2 - 2 * t) / 2;
}

static Carried carry_to(const Carry *carry, Vec at) {
	Carried to = {at, {1, 0}, {0, 1}};
	if (!carry) return to;
	const double by_x = carry->columns / wide_of(carry->box), by_y = carry->rows / tall_of(carry->box);
	double gx = clamp((at.x - carry->box.min_x) / wide_of(carry->box) * carry->columns, 0, carry->columns);
	double gy = clamp((at.y - carry->box.min_y) / tall_of(carry->box) * carry->rows, 0, carry->rows);
	int c = (int)fmin(floor(gx), carry->columns - 1), r = (int)fmin(floor(gy), carry->rows - 1);
	double wx[4], wy[4], sx[4], sy[4];
	weigh(gx - c, wx, sx);
	weigh(gy - r, wy, sy);
	for (int j = 0; j < 4; j++)
		for (int i = 0; i < 4; i++) {
			Vec off = *table_at(carry, c + i - 1, r + j - 1);
			double here = wx[i] * wy[j], across = sx[i] * wy[j] * by_x, down = wx[i] * sy[j] * by_y;
			to.at.x += off.x * here, to.at.y += off.y * here;
			to.across.x += off.x * across, to.across.y += off.y * across;
			to.down.x += off.x * down, to.down.y += off.y * down;
		}
	return to;
}

/* --- The shapes in the picture --- */

struct Amount {
	const LineFocus *focus;
	const Carry *carry;
	bool is_night;
	Vec middle;
	double reach, c, s, edge;
	Noise land; /* of hills */
};

double smooth_step(double t) {
	double held = clamp(t, 0, 1);
	return held * held * (3 - 2 * held);
}

static double outside_heart(double x, double y) {
	double px = fabs(x) * 0.62, near = fmax(1 - px / 0.26, 0);
	/* Its cleft goes deep: drawn by a line and not an edge, a shallow one is lost. */
	double py = 0.56 - y * 0.62 + 0.13 * (near * near) * clamp(0.5 - y, 0, 1);
	if (py + px > 1) return (hypot(px - 0.25, py - 0.75) - M_SQRT2 / 4) / 0.62;
	double low = 0.5 * fmax(px + py, 0), nearest = fmin(hypot(px, py - 1), hypot(px - low, py - low));
	return px == py ? 0 : (px > py ? nearest : -nearest) / 0.62;
}

static double outside_star(double x, double y) {
	/* Folded into one tenth of it: from a tip to the corner beside it. */
	double far = hypot(x, y), turn = mod(atan2(x, -y) + M_PI / 5, 2 * M_PI / 5) - M_PI / 5;
	double px = far * fabs(sin(turn)), py = far * cos(turn);
	const Vec tip = {0, 1.06}, dent = {0.46 * sin(M_PI / 5), 0.46 * cos(M_PI / 5)};
	double ex = dent.x - tip.x, ey = dent.y - tip.y;
	double along = clamp(((px - tip.x) * ex + (py - tip.y) * ey) / (ex * ex + ey * ey), 0, 1);
	double off = hypot(px - tip.x - ex * along, py - tip.y - ey * along);
	return ex * (py - tip.y) - ey * (px - tip.x) > 0 ? off : -off;
}

/* How far a place is outside a shape's edge (below 0, inside), the shape about 1 from its middle. */
static double outside_of(enum LineShape shape, double x, double y) {
	switch (shape) {
	case SHAPE_RING: return fabs(hypot(x, y) - 0.76) - 0.24;
	case SHAPE_MOON: return fmax(hypot(x, y) - 1, 0.86 - hypot(x - 0.5, y + 0.1));
	case SHAPE_BAND: return fabs(y) - 0.5;
	case SHAPE_HEART: return outside_heart(x, y);
	case SHAPE_STAR: return outside_star(x, y);
	default: return hypot(x, y) - 1;
	}
}

static Amount amount_make(Arena *arena, const Pattern *p, const LineFocus *focus, const Carry *carry, double w, double h) {
	/* Its place is one in the whole picture, so a bare edge round the line doesn't move it. */
	double reach = fmax(focus->size * fmin(w, h) / 2, 1), turn = -focus->turn * M_PI / 180;
	Amount a = {.focus = focus, .carry = carry, .is_night = color_lightness(p->colors[0]) < 0.5,
		.middle = {focus->x * w, focus->y * h}, .reach = reach, .c = cos(turn), .s = sin(turn)};
	switch (focus->shape) {
	case SHAPE_HILLS:
		a.land = noise_make(arena, p->seed + 211.0 + own_place(focus->id) * 1013.0, reach * 1.1, 0);
		a.edge = 0.02 + focus->softness * 0.3;
		break;
	case SHAPE_BALL: a.edge = fmax(focus->softness * 0.9, 1e-6); break;
	default: a.edge = fmax(focus->softness * 1.4, 1e-6);
	}
	return a;
}

/* It's asked of where the line isn't bent yet, and looked up where that comes to lie, so a shape keeps its own
 * outline however much the line sways. */
static double amount_of(const Amount *a, Vec at) {
	if (a->carry) at = carry_to(a->carry, at).at;
	if (a->focus->shape == SHAPE_HILLS)
		return smooth_step((noise_at(&a->land, at.x - a->middle.x, at.y - a->middle.y) - 0.52) / a->edge + 0.5);
	double dx = (at.x - a->middle.x) / a->reach, dy = (at.y - a->middle.y) / a->reach;
	double x = dx * a->c - dy * a->s, y = dx * a->s + dy * a->c;
	if (a->focus->shape != SHAPE_BALL) return smooth_step(0.5 - outside_of(a->focus->shape, x, y) / a->edge);
	/* Drawn by its dark side, or on a dark ground, where the line is the light, by its lit one: from the upper
	 * left, and a little light back from below on its dark side. */
	double far = hypot(x, y), up = sqrt(fmax(1 - far * far, 0)), lit = fmax(-x * 0.5 - y * 0.56 + up * 0.66, 0);
	double glint = fmax(x * 0.62 + y * 0.66 - up * 0.2, 0), back = glint * glint * glint * 0.55;
	double much = a->is_night ? lit * 1.05 + back : 1 - lit * 0.8 - back;
	return clamp(much, 0.3, 1) * smooth_step((1 - far) / a->edge + (far <= 1 ? 0.5 : 0));
}

/* --- The way it goes --- */

/* A curve in squares, with how large the squares are where it starts and ends. */
typedef struct {
	Curve curve;
	double sizes[2];
	bool is_straight, starts_sharp; /* at a corner that isn't rounded */
} Bend;

/* A place the line turns at, or its end. */
typedef struct {
	Vec at;
	double size;
} Corner;

/* The way back from a corner and the way on, and half of how far the nearer of the next ones is. */
typedef struct {
	Vec back, on;
	double most;
	bool is_end;
} Way;

/* Corners by where they are, the last of those at one place. */
typedef struct {
	int64_t *keys;
	int *values; /* counted from 1 */
	size_t mask;
} Places;

static int64_t key_of(double x, double y) { return (int64_t)js_round(x * 64) * 65536 + (int64_t)js_round(y * 64); }

static size_t slot_of(const Places *places, int64_t key) {
	size_t slot = (size_t)((uint64_t)key * 0x9e3779b97f4a7c15u >> 32) & places->mask;
	while (places->values[slot] && places->keys[slot] != key) slot = (slot + 1) & places->mask;
	return slot;
}

typedef struct {
	const Corner *corners;
	const Way *ways;
	Places places;
	bool nests; /* rounds wider than the tightest, one inside the other */
} Rounds;

static bool is_same(Vec a, Vec b) { return fabs(a.x - b.x) + fabs(a.y - b.y) < 1e-6; }

/* The corner nested inside another by a square, or -1. */
static int inner_of(const Rounds *r, int i) {
	const Way *way = &r->ways[i];
	const Corner *corner = &r->corners[i];
	if (!r->nests || way->is_end) return -1;
	int64_t key = key_of(corner->at.x + (way->back.x + way->on.x) * corner->size, corner->at.y + (way->back.y + way->on.y) * corner->size);
	int inner = r->places.values[slot_of(&r->places, key)] - 1;
	if (inner < 0 || r->ways[inner].is_end || r->corners[inner].size != corner->size) return -1;
	const Way *other = &r->ways[inner];
	return (is_same(other->back, way->back) && is_same(other->on, way->on)) ||
		(is_same(other->back, way->on) && is_same(other->on, way->back)) ? inner : -1;
}

/* How far from each corner its round starts, in squares: what's asked for, as much as the way to the next
 * corners leaves room for, and no further round than the corner nested inside it by a square, so lines that
 * turn side by side keep their distance all the way round. */
static double *rounds_of(Arena *arena, const Corner *corners, int count, bool closed, double roundness) {
	Way *ways = arena_alloc(arena, (size_t)count * sizeof(Way));
	double *found = arena_alloc(arena, (size_t)count * sizeof(double));
	int *chain = arena_alloc(arena, (size_t)count * sizeof(int));
	Rounds r = {.corners = corners, .ways = ways, .nests = roundness > 1};
	size_t room = 16;
	while (room < (size_t)count * 2) room *= 2;
	r.places = (Places){arena_alloc(arena, room * sizeof(int64_t)), arena_alloc(arena, room * sizeof(int)), room - 1};
	for (int i = 0; i < count; i++) {
		Vec at = corners[i].at, before = corners[(i + count - 1) % count].at, after = corners[(i + 1) % count].at;
		found[i] = -1;
		if (r.nests) {
			size_t slot = slot_of(&r.places, key_of(at.x, at.y));
			r.places.keys[slot] = key_of(at.x, at.y);
			r.places.values[slot] = i + 1;
		}
		if (!closed && (i == 0 || i == count - 1)) {
			ways[i].is_end = true;
			continue;
		}
		double back = distance(at, before), on = distance(at, after);
		ways[i] = (Way){{(before.x - at.x) / back, (before.y - at.y) / back}, {(after.x - at.x) / on, (after.y - at.y) / on},
			fmin(back, on) / 2, false};
	}
	for (int first = 0; first < count; first++) {
		/* From the outermost corner in, then back out: a spiral nests them as deep as it's wide. */
		int n = 0;
		for (int i = first; i >= 0 && found[i] < 0; i = inner_of(&r, i)) {
			chain[n++] = i;
			found[i] = 0;
		}
		while (n-- > 0) {
			int i = chain[n], inner = inner_of(&r, i);
			double size = corners[i].size, most = !r.nests ? size / 2 : inner >= 0 ? found[inner] + size : size;
			if (!ways[i].is_end) found[i] = fmin(fmin(roundness * size / 2, ways[i].most), most);
		}
	}
	return found;
}

/* Every other row shifted a quarter of a square each way, and whatever lies between by as much. */
static double shifted_row(double y, double zigzag) {
	double up = mod(y - 0.5, 2);
	return (up < 1 ? up * 2 - 1 : 3 - up * 2) * 0.25 * zigzag;
}

#define WIDEST_ROUND 8 /* times as wide as the tightest turn that the widest one can open out */

static Vec ahead(Vec at, Vec way, double far) { return (Vec){at.x + way.x * far, at.y + way.y * far}; }

/* A route as straight runs and rounded turns, in squares. */
static Bend *bends_of(Arena *arena, const Route *route, const OneLine *line, int *bend_count) {
	/* Half of it rounds the tightest turns all the way, the other half opens out the wider ones. */
	const double roundness = line->roundness <= 0.5 ? line->roundness * 2 : 1 + (line->roundness - 0.5) * 2 * (WIDEST_ROUND - 1);
	const int count = route->n;
	const bool closed = route->closed;
	Corner *spots = arena_alloc(arena, (size_t)count * sizeof(Corner)), *corners = arena_alloc(arena, (size_t)count * sizeof(Corner));
	for (int i = 0; i < count; i++) {
		const Square *at = &route->v[i];
		spots[i] = (Corner){{at->x + (line->zigzag > 0 ? shifted_row(at->y, line->zigzag) : 0), at->y}, at->size};
	}
	int many = 0;
	for (int i = 0; i < count; i++) {
		/* Where it goes straight on, its squares alike on both sides, there's no corner. */
		const Corner *a = &spots[(i + count - 1) % count], *b = &spots[i], *c = &spots[(i + 1) % count];
		double turn = cross((Vec){b->at.x - a->at.x, b->at.y - a->at.y}, (Vec){c->at.x - b->at.x, c->at.y - b->at.y});
		bool ends = !closed && (i == 0 || i == count - 1);
		if (ends || fabs(turn) >= 1e-9 || a->size != b->size || b->size != c->size) corners[many++] = *b;
	}
	const double *rounds = rounds_of(arena, corners, many, closed, roundness);
	const int lines = closed ? many : many - 1;
	Bend *bends = arena_alloc(arena, (size_t)many * 2 * sizeof(Bend));
	int n = 0;
	bool sharp = closed && rounds[0] == 0;
	for (int i = 0; i < lines; i++) {
		const Corner *from = &corners[i], *to = &corners[(i + 1) % many], *next = &corners[(i + 2) % many];
		double leave = rounds[i], arrive = rounds[(i + 1) % many], length = distance(from->at, to->at);
		double end_size = lerp(from->size, to->size, (length - arrive) / length);
		if (length - leave - arrive > 1e-6) {
			Vec a = lerp_vec(from->at, to->at, leave / length), b = lerp_vec(from->at, to->at, (length - arrive) / length);
			bends[n++] = (Bend){{{a, lerp_vec(a, b, 1.0 / 3), lerp_vec(a, b, 2.0 / 3), b}},
				{lerp(from->size, to->size, leave / length), end_size}, true, sharp};
		}
		if (arrive > 0) {
			double on = distance(to->at, next->at);
			Vec into = {(to->at.x - from->at.x) / length, (to->at.y - from->at.y) / length};
			Vec out = {(next->at.x - to->at.x) / on, (next->at.y - to->at.y) / on};
			double turn = acos(clamp(into.x * out.x + into.y * out.y, -1, 1));
			Vec start = ahead(to->at, into, -arrive), end = ahead(to->at, out, arrive);
			/* A part of a circle as one curve. */
			double handle = turn < 1e-6 ? arrive / 3 : 4.0 / 3 * tan(turn / 4) * arrive / tan(turn / 2);
			bends[n++] = (Bend){{{start, ahead(start, into, handle), ahead(end, out, -handle), end}},
				{end_size, lerp(to->size, next->size, arrive / on)}, false, false};
		}
		sharp = arrive == 0;
	}
	*bend_count = n;
	return bends;
}

/* --- Finer where a shape asks for it --- */

typedef struct {
	const Amount *amounts;
	int count;
	double details[MOST_FOCUSES];
	double w, h; /* a square's */
	Vec corner;
} Finer;

/* Whether a shape wants a square that fine in it or `reach` of it around, asked at a few places each way. */
static bool asks(const Finer *f, Square square, double reach, int places, int wanted) {
	for (int k = 0; k < f->count; k++) {
		if (wanted > f->details[k]) continue;
		for (int i = 0; i < places * places; i++) {
			double x = square.x + ((double)(i % places) / (places - 1) - 0.5) * reach * square.size;
			double y = square.y + ((double)(i / places) / (places - 1) - 0.5) * reach * square.size;
			Vec at = {f->corner.x + x * f->w, f->corner.y + y * f->h};
			if (amount_of(&f->amounts[k], at) * f->details[k] >= wanted - 0.5) return true;
		}
	}
	return false;
}

/* A square beside one that's made finer twice over is made finer once, so it goes by steps. */
static bool is_finer(void *context, Square square, int level) {
	return asks(context, square, 0.86, 3, level) || asks(context, square, 2.6, 5, level + 1);
}

static Route finer_route(Arena *arena, Route route, Finer f, double seed) {
	double depth = 0;
	for (int i = 0; i < f.count; i++) depth = fmax(depth, f.details[i]);
	Route fine = route;
	/* Where that comes to more than it can hold, the shapes added last give way, so one put there first looks
	 * the same whatever is added after it. */
	for (int deep = 1; deep <= depth; deep++) {
		int wanting = 0; /* those that aren't fine enough yet, whose giving way changes anything */
		for (int i = 0; i < f.count; i++) wanting += f.details[i] >= deep;
		for (int whole = f.count; whole >= 0; whole--) {
			if (whole < f.count) {
				if (f.details[whole] < deep) continue;
				f.details[whole] = deep - 1;
				wanting--;
			}
			Route next = route;
			if (route_refine(arena, &next, deep, is_finer, &f, seed, MOST_STOPS)) {
				fine = next;
				break;
			}
			if (!wanting) break;
		}
	}
	return fine;
}

/* --- How much room it has --- */

/* How fast a line's room changes along it at most, in px a px, where it runs into finer squares and where it's
 * bent: faster there looks like a knot in it. */
#define STEEPEST 0.6
#define STEEPEST_BENT 0.3
#define WIDEST_IN_TURN 1.9 /* as a share of how round the turn is: at 2 its inner side comes to a point */
#define CREST_ROUNDS 8     /* times over that the crests between two narrow places are worn down */
#define LOOKS_APART 0.3    /* places on a line that say how near another part is, in its room there */

/* The radius a curve turns by at a place on it. */
static double roundness_at(const Piece *piece, double t) {
	if (piece->is_straight) return INFINITY;
	const Vec *p = piece->curve.p;
	double u = 1 - t, a = u * u, b = 2 * u * t, c = t * t;
	double vx = 3 * (a * (p[1].x - p[0].x) + b * (p[2].x - p[1].x) + c * (p[3].x - p[2].x));
	double vy = 3 * (a * (p[1].y - p[0].y) + b * (p[2].y - p[1].y) + c * (p[3].y - p[2].y));
	double wx = 6 * (u * (p[2].x - 2 * p[1].x + p[0].x) + t * (p[3].x - 2 * p[2].x + p[1].x));
	double wy = 6 * (u * (p[2].y - 2 * p[1].y + p[0].y) + t * (p[3].y - 2 * p[2].y + p[1].y));
	double speed = hypot(vx, vy);
	return speed * speed * speed / fmax(fabs(vx * wy - vy * wx), 1e-9);
}

/* Places all along the line, in squares over the box so nearness is asked of a few. */
typedef struct {
	const Course *course;
	Box box;
	double cell;
	int columns, rows, count;
	int *firsts, *nexts; /* counted from 1 */
	Vec *at;
	double *far; /* along the line */
} Looks;

static int column_of(const Looks *l, double x) { return (int)clamp(floor((x - l->box.min_x) / l->cell), 0, l->columns - 1); }
static int row_of(const Looks *l, double y) { return (int)clamp(floor((y - l->box.min_y) / l->cell), 0, l->rows - 1); }

/* A place on the line, and which way is across it there. */
typedef struct {
	Vec at, normal;
	bool is_end;
} Touch;

/* How wide a circle is that touches the line at one place and goes through another. The end of the line is
 * round, so what lies ahead of it is as near as what's beside it. */
static double through(const Touch *touch, Vec to) {
	double dx = to.x - touch->at.x, dy = to.y - touch->at.y, far = dx * dx + dy * dy;
	return touch->is_end ? sqrt(far) : far / fmax(fabs(dx * touch->normal.x + dy * touch->normal.y), 1e-9);
}

static double wide_at(const Looks *l, const Touch *touch, int nearest, double off) {
	int beside = (int)clamp(nearest + (off > 0) - (off < 0), 0, l->count - 1);
	return through(touch, lerp_vec(l->at[nearest], l->at[beside], fabs(off)));
}

static double measured_room(const Looks *l, const Piece *piece, double t, double most) {
	const Course *course = l->course;
	Vec way = way_at(piece, t);
	double own = piece->from + t * piece->length;
	Touch touch = {curve_at(&piece->curve, t), {-way.y, way.x}, !course->closed && (own < 1e-6 || own > course->length - 1e-6)};
	Vec at = touch.at;
	double edge = 2 * fmin(fmin(at.x - l->box.min_x, l->box.max_x - at.x), fmin(at.y - l->box.min_y, l->box.max_y - at.y));
	double least = fmin(most, fmax(edge, 0));
	int nearest = -1, left = column_of(l, at.x - most), right = column_of(l, at.x + most), bottom = row_of(l, at.y + most);
	for (int row = row_of(l, at.y - most); row <= bottom; row++)
		for (int column = left; column <= right; column++)
			for (int i = l->firsts[row * l->columns + column] - 1; i >= 0; i = l->nexts[i] - 1) {
				double wide = through(&touch, l->at[i]);
				if (wide >= least) continue;
				double apart = fabs(l->far[i] - own);
				/* What's next to it along the line is the line itself going on. */
				if ((course->closed ? fmin(apart, course->length - apart) : apart) <= most * 0.8) continue;
				least = wide;
				nearest = i;
			}
	if (nearest < 0) return least;
	/* Between the places looked at it may come a little nearer: closed in on from both sides. */
	double low = -1, high = 1;
	for (int round = 0; round < 9; round++) {
		double third = (high - low) / 3;
		if (wide_at(l, &touch, nearest, low + third) < wide_at(l, &touch, nearest, high - third)) high -= third;
		else low += third;
	}
	return fmin(least, wide_at(l, &touch, nearest, (low + high) / 2));
}

static Looks looks_make(Arena *arena, const Course *course) {
	Looks l = {.course = course, .box = course->box};
	int *looks = arena_alloc(arena, (size_t)course->count * sizeof(int));
	double rooms = 0;
	for (int i = 0; i < course->count; i++) {
		const Piece *piece = &course->pieces[i];
		const double *room = piece->rooms;
		looks[i] = (int)fmax(ceil(piece->length / fmax(fmin(fmin(room[0], room[1]), room[2]) * LOOKS_APART, 0.5)), 2);
		l.count += looks[i];
		for (int k = 0; k < 3; k++) rooms += room[k];
	}
	l.cell = fmax(rooms / (course->count * 3), 1);
	l.columns = (int)ceil(wide_of(l.box) / l.cell) + 1;
	l.rows = (int)ceil(tall_of(l.box) / l.cell) + 1;
	l.firsts = arena_alloc(arena, (size_t)l.columns * l.rows * sizeof(int));
	l.nexts = arena_alloc(arena, (size_t)l.count * sizeof(int));
	l.at = arena_alloc(arena, (size_t)l.count * sizeof(Vec));
	l.far = arena_alloc(arena, (size_t)l.count * sizeof(double));
	int n = 0;
	for (int i = 0; i < course->count; i++)
		for (int look = 0; look < looks[i]; look++, n++) {
			const Piece *piece = &course->pieces[i];
			double t = (look + 0.5) / looks[i];
			l.at[n] = curve_at(&piece->curve, t);
			l.far[n] = piece->from + t * piece->length;
			int *first = &l.firsts[row_of(&l, l.at[n].y) * l.columns + column_of(&l, l.at[n].x)];
			l.nexts[n] = *first;
			*first = n + 1;
		}
	return l;
}

/* How much room each piece of a line really has where its squares aren't all alike, measured from the line as
 * it lies: the widest circle that touches it there, on either side, and reaches no other part of it, nor the
 * box's edge. That's half the way to a line beside it, and no more than a turn is round, so the line can be all
 * but as wide as its room and never touches itself however it's bent. */
static void measure_rooms(Arena *arena, Course *course, bool is_bent) {
	const double steepest = is_bent ? STEEPEST_BENT : STEEPEST;
	Looks looks = looks_make(arena, course);
	/* Three to a piece, its last the next one's first. */
	const int last = course->count * 2;
	double *spots = arena_alloc(arena, ((size_t)last + 1) * sizeof(double)), *found = arena_alloc(arena, ((size_t)last + 1) * sizeof(double));
	for (int i = 0; i <= last; i++) found[i] = INFINITY;
	for (int i = 0; i < course->count; i++)
		for (int on = 0; on < 3; on++) {
			const Piece *piece = &course->pieces[i];
			int at = i * 2 + on;
			double t = on / 2.0;
			spots[at] = piece->from + t * piece->length;
			/* A joint is looked at once, but is as tight as the tighter of the two that meet there. */
			double seen = on == 0 && i > 0 ? found[at] : measured_room(&looks, piece, t, piece->rooms[on]);
			found[at] = fmin(fmin(found[at], seen), WIDEST_IN_TURN * roundness_at(piece, t));
		}
	/* It comes to a narrow place little by little, from either side. */
	for (int round = 0; round < (course->closed ? 2 : 1); round++) {
		if (course->closed) found[0] = found[last] = fmin(found[0], found[last]);
		for (int i = 1; i <= last; i++) found[i] = fmin(found[i], found[i - 1] + (spots[i] - spots[i - 1]) * steepest);
		for (int i = last - 1; i >= 0; i--) found[i] = fmin(found[i], found[i + 1] + (spots[i + 1] - spots[i]) * steepest);
	}
	for (int round = 0; round < CREST_ROUNDS; round++)
		for (int i = 1; i < last; i++) {
			double span = spots[i + 1] - spots[i - 1];
			double level = lerp(found[i - 1], found[i + 1], (spots[i] - spots[i - 1]) / span);
			found[i] = fmin(found[i], lerp(found[i], level, fmin(found[i] / span, 1)));
		}
	for (int i = 0; i < course->count; i++) memcpy(course->pieces[i].rooms, &found[i * 2], 3 * sizeof(double));
}

/* --- The whole line on the page --- */

typedef struct {
	Course *course;
	const Carry *carry;
	double w, h, fit, columns; /* a square's sides, and how much all is drawn in by to fit */
	int room;
} Laying;

static Vec place_of(const Laying *l, Vec at) {
	return (Vec){l->course->box.min_x + ((at.x - l->columns / 2) * l->fit + l->columns / 2) * l->w, l->course->box.min_y + at.y * l->h};
}

/* Where a place on a bend comes out, which way it goes there, and the room beside it: a square's own, by how
 * much of what's there lies across the line. */
static Vec as_drawn(const Laying *l, const Bend *bend, Vec at, Vec to, double share, Vec *way, double *room) {
	Carried spot = carry_to(l->carry, place_of(l, at));
	Vec page = {to.x * l->w * l->fit, to.y * l->h};
	*way = (Vec){spot.across.x * page.x + spot.down.x * page.y, spot.across.y * page.x + spot.down.y * page.y};
	double far = hypot(way->x, way->y) / or_one(hypot(page.x, page.y));
	*room = fabs(cross(spot.across, spot.down)) / or_one(far) * (lerp(bend->sizes[0], bend->sizes[1], share) * l->course->square);
	return spot.at;
}

/* The part of a bend between two shares of it, as a piece of the line. */
static void lay(Laying *l, const Bend *bend, double from, double to) {
	Course *course = l->course;
	Curve curve = curve_part(&bend->curve, from, to);
	const Vec *p = curve.p;
	Vec way_a, way_b, unused;
	Piece piece = {.is_straight = bend->is_straight && !l->carry, .from = course->length,
		.places = {place_of(l, p[0]), place_of(l, p[3])}, .starts_sharp = bend->starts_sharp && from == 0};
	Vec a = as_drawn(l, bend, p[0], (Vec){p[1].x - p[0].x, p[1].y - p[0].y}, from, &way_a, &piece.rooms[0]);
	Vec b = as_drawn(l, bend, p[3], (Vec){p[3].x - p[2].x, p[3].y - p[2].y}, to, &way_b, &piece.rooms[2]);
	piece.rooms[1] = (piece.rooms[0] + piece.rooms[2]) / 2;
	if (l->carry)
		as_drawn(l, bend, curve_at(&curve, 0.5), (Vec){p[3].x + p[2].x - p[1].x - p[0].x, p[3].y + p[2].y - p[1].y - p[0].y},
			(from + to) / 2, &unused, &piece.rooms[1]);
	if (piece.is_straight) piece.curve = (Curve){{a, a, b, b}};
	else piece.curve = (Curve){{a, {a.x + way_a.x, a.y + way_a.y}, {b.x - way_b.x, b.y - way_b.y}, b}};
	piece.length = curve_length(&piece.curve);
	if (piece.length < 1e-6 || course->count == l->room) return;
	course->pieces[course->count++] = piece;
	course->length += piece.length;
}

Course course_make(Arena *arena, const Pattern *p, double w, double h) {
	const OneLine *line = &p->one_line;
	const double inset = line->inset * fmin(w, h);
	Course course = {.box = {inset, inset, w - inset, h - inset}, .finest = 1};
	const double width = wide_of(course.box), height = tall_of(course.box);
	const int style = p->variant;
	int columns, rows;
	route_grid(style, width, height, fmax(fmax(p->size, sqrt(width * height / MOST_SQUARES)), 2), p->count, &columns, &rows);
	/* These run as much down as across, so there's no choosing which comes first. */
	bool runs_down = line->runs_down && style != V_WANDER && style != V_COILED;
	Route route = route_make(arena, style, columns, rows, p->seed, p->stray, p->count, runs_down);

	/* Shapes go by the sway at rest: were it asked anew as the sway drifts, the line would take another way. */
	course.amounts = arena_alloc(arena, MOST_FOCUSES * sizeof(Amount));
	const Carry *at_rest = line->focus_count ? carry_make(arena, p, course.box, 0) : NULL;
	Laying l = {.course = &course, .w = width / columns, .h = height / rows, .columns = columns};
	Finer finer = {.amounts = course.amounts, .count = line->focus_count, .w = l.w, .h = l.h, .corner = {inset, inset}};
	for (int i = 0; i < line->focus_count; i++) {
		course.amounts[i] = amount_make(arena, p, &line->focuses[i], at_rest, w, h);
		finer.details[i] = line->focuses[i].detail;
	}
	route = finer_route(arena, route, finer, p->seed);

	l.carry = carry_make(arena, p, course.box, p->finish.field_shift);
	/* Shifted rows stick out by a quarter of a square on either side: all is drawn in to fit. */
	l.fit = columns / (columns + line->zigzag * 0.5);
	course.closed = route.closed;
	course.square = sqrt(l.w * l.h);
	for (int i = 0; i < route.n; i++) course.finest = fmin(course.finest, route.v[i].size);
	int bend_count;
	const Bend *bends = bends_of(arena, &route, line, &bend_count);
	/* A long run is laid in pieces: of about a square where it's bent, each following the bend, and of a few
	 * where what's beside it can be finer. */
	int *parts = arena_alloc(arena, (size_t)bend_count * sizeof(int));
	for (int i = 0; i < bend_count; i++) {
		const Bend *bend = &bends[i];
		double own = fmax(fmin(bend->sizes[0], bend->sizes[1]), 0.5) * (l.carry ? 1 : 2);
		parts[i] = l.carry || (course.finest < 1 && bend->is_straight) ?
			(int)fmax(ceil(distance(bend->curve.p[0], bend->curve.p[3]) / own - 1e-6), 1) : 1;
		l.room += parts[i];
	}
	course.pieces = arena_alloc(arena, ((size_t)l.room + 1) * sizeof(Piece));
	for (int i = 0; i < bend_count; i++)
		for (int part = 0; part < parts[i]; part++) lay(&l, &bends[i], (double)part / parts[i], (part + 1.0) / parts[i]);
	bool is_measured = l.carry || course.finest < 1;
	if (is_measured) measure_rooms(arena, &course, l.carry);
	course.room_share = is_measured ? 1 : fmin(l.w * l.fit, l.h) / course.square;
	return course;
}

double amount_at(const Course *course, int focus, Vec at) { return amount_of(&course->amounts[focus], at); }

/* A curve through the three known. */
double room_at(const Piece *piece, double t) {
	const double *room = piece->rooms;
	return room[0] * (1 - t) * (1 - 2 * t) + room[1] * 4 * t * (1 - t) + room[2] * t * (2 * t - 1);
}

Vec way_at(const Piece *piece, double t) {
	const Curve *curve = &piece->curve;
	Vec a = piece->is_straight ? curve->p[0] : curve_at(curve, fmax(t - 0.01, 0));
	Vec b = piece->is_straight ? curve->p[3] : curve_at(curve, fmin(t + 0.01, 1));
	double length = or_one(distance(a, b));
	return (Vec){(b.x - a.x) / length, (b.y - a.y) / length};
}
