#include "botanical_parts.h"

/* The outlines Botanical draws its plants with, Linjal's patternLeaves.ts: leaves of four builds, petals, and what's seen
 * inside them. Each is worked out along a rib that bends, as a few curves that are true at any size. */

void keep_loop(Arena *arena, Loops *loops, Loop loop) {
	loops->v = room_for(arena, loops->v, loops->n, &loops->room, sizeof *loops->v);
	loops->v[loops->n++] = loop;
}

static Loop new_loop(Arena *arena, int count) { return (Loop){arena_alloc(arena, (size_t)count * sizeof(Knot)), count}; }

static Vec minus(Vec a) { return (Vec){-a.x, -a.y}; }
static Vec way_of(double angle, double long_) { return (Vec){cos(angle) * long_, sin(angle) * long_}; }

/* --- Along a rib --- */

static double heading_at(const Rib *rib, double t) { return rib->heading + rib->bend * t; }

/* How long the chord of an arc is beside it. Straight and all but straight are one case, or a leaf would jump as it bends
 * through it. */
static double chord_of(double turn) { return fabs(turn) < 1e-4 ? 1 : sin(turn / 2) / (turn / 2); }

Vec rib_at(const Rib *rib, double t) {
	const double turn = rib->bend * t, way = rib->heading + turn / 2, reach = rib->length * t * chord_of(turn);
	return (Vec){rib->base.x + cos(way) * reach, rib->base.y + sin(way) * reach};
}

/* A place beside the rib: so far along, and so far to its right. */
static Vec beside(const Rib *rib, double t, double off) {
	const Vec at = rib_at(rib, t);
	const double way = heading_at(rib, t);
	return (Vec){at.x - sin(way) * off, at.y + cos(way) * off};
}

Widths widths_of(double belly, double tip) {
	Widths w = {.end = lerp(0.42, 1.55, tip)};
	w.start = clamp(w.end * belly / (1 - belly), 0.36, 3);
	const double at = w.start / (w.start + w.end);
	w.most = pow(at, w.start) * pow(1 - at, w.end);
	return w;
}

double width_at_share(const Widths *w, double t) { return t <= 0 || t >= 1 ? 0 : pow(t, w->start) * pow(1 - t, w->end) / w->most; }

/* --- Smooth stretches --- */

typedef Vec (*Place)(const void *of, double u);

/* A smooth stretch of outline through a place's way from 0 to 1, in so many curves. */
static Loop smooth_run(Arena *arena, Place at, const void *of, int count) {
	Loop run = new_loop(arena, count + 1);
	for (int i = 0; i <= count; i++) {
		const double u = (double)i / count, low = fmax(u - 0.004, 0), high = fmin(u + 0.004, 1), by = 1 / ((high - low) * count * 3);
		const Vec a = at(of, low), b = at(of, high), way = {(b.x - a.x) * by, (b.y - a.y) * by};
		run.v[i] = (Knot){at(of, u), minus(way), way, i > 0, i < count};
	}
	return run;
}

/* Two runs that share their ends made one closed outline: out along the one, back along the other. */
static Loop runs_joined(Arena *arena, Loop out, Loop back) {
	Loop whole = new_loop(arena, out.n + back.n - 2);
	for (int i = 0; i < out.n; i++) whole.v[i] = out.v[i];
	whole.v[0].into = back.v[0].out;
	whole.v[0].has_into = back.v[0].has_out;
	whole.v[out.n - 1].out = back.v[back.n - 1].into;
	whole.v[out.n - 1].has_out = back.v[back.n - 1].has_into;
	for (int i = back.n - 2, k = out.n; i > 0; i--, k++) whole.v[k] = (Knot){back.v[i].at, back.v[i].out, back.v[i].into, back.v[i].has_out, back.v[i].has_into};
	return whole;
}

/* What a stretch along a rib goes by. What's to the left of it has a width below 0. */
typedef struct {
	const Rib *rib;
	const Widths *widths;
	double wide, from, to, fold;
} Along;

static Vec along_rib(const void *of, double u) { return rib_at(((const Along *)of)->rib, u); }

/* Places closer together towards both ends, where an outline turns the most. */
static Vec along_blade(const void *of, double u) {
	const Along *a = of;
	const double t = (1 - cos(PI * u)) / 2;
	return beside(a->rib, t, a->wide * width_at_share(a->widths, t));
}

static Vec along_wedge(const void *of, double u) {
	const Along *a = of;
	return beside(a->rib, lerp(a->from, a->to, u), a->wide * (1 - u) / 2);
}

static Vec along_fold(const void *of, double u) {
	const Along *a = of;
	const double t = lerp(0.2, 0.93, u), swell = pow(sin(PI * u), 0.9);
	return beside(a->rib, t, a->wide * width_at_share(a->widths, t) * (1.02 - swell * a->fold));
}

Loop leaf_wedge(Arena *arena, const Rib *rib, double from, double to, double wide) {
	const Along right = {.rib = rib, .wide = wide, .from = from, .to = to}, left = {.rib = rib, .wide = -wide, .from = from, .to = to};
	return runs_joined(arena, smooth_run(arena, along_wedge, &right, 2), smooth_run(arena, along_wedge, &left, 2));
}

/* --- Leaves --- */

static Loop blade_edge(Arena *arena, const Rib *rib, const Widths *widths, double wide, double scale) {
	const double room = rib->length / scale;
	return smooth_run(arena, along_blade, &(Along){.rib = rib, .widths = widths, .wide = wide}, room > 46 ? 4 : room < 26 ? 2 : 3);
}

Loop drop_of(Arena *arena, const Rib *rib, double half, double belly, double tip, double scale) {
	const Widths widths = widths_of(belly, tip);
	const double wide = rib->length * half;
	return runs_joined(arena, blade_edge(arena, rib, &widths, wide, scale), blade_edge(arena, rib, &widths, -wide, scale));
}

/* Where along a leaf each of its notches is, and the top of each lobe between them. */
static double notch_at(int i, int lobes) { return lerp(0.04, 0.95, pow((double)i / lobes, 0.92)); }
static double lobe_top_at(int i, int lobes, double sharp) {
	return fmin(lerp(notch_at(i, lobes), notch_at(i + 1, lobes), lerp(0.62, 0.95, sharp)), 0.985);
}

/* An edge cut into lobes that point forward, each from one notch to the next. Teeth are the same, small, sharp and many. */
static Loop lobed_edge(Arena *arena, const Rib *rib, const Widths *widths, int side, double wide, int lobes, double depth, double sharp) {
	Loop edge = new_loop(arena, lobes * 2);
	edge.v[0] = (Knot){.at = rib_at(rib, 0)};
	for (int i = 0; i < lobes; i++) {
		const bool is_last = i == lobes - 1;
		const double a = notch_at(i, lobes), b = notch_at(i + 1, lobes);
		/* It leans forward, more the nearer the tip. */
		const double peak = lobe_top_at(i, lobes, sharp);
		const Vec top = is_last ? rib_at(rib, 1) : beside(rib, peak, side * wide * fmax(width_at_share(widths, peak), 0.02));
		const double outwards = heading_at(rib, a) + side * (PI / 2) * lerp(0.75, 0.55, (double)i / lobes);
		Knot *before = &edge.v[i * 2];
		const double reach = distance(top, before->at);
		before->out = way_of(outwards, reach * 0.5);
		before->has_out = true;
		if (is_last) {
			before[1] = (Knot){.at = top, .into = minus(way_of(heading_at(rib, 1) - side * 0.5, reach * 0.3)), .has_into = true};
			break;
		}
		const Vec inner = beside(rib, b, side * wide * fmax(width_at_share(widths, b), 0.02) * (1 - depth));
		const double way = heading_at(rib, peak) - side * lerp(0.1, 0.25, sharp), round = lerp(0.52, 0.08, sharp) * ((b - a) * rib->length);
		const double down = heading_at(rib, b) + side * (PI / 2) * 0.72;
		before[1] = (Knot){top, minus(way_of(way, round)), way_of(way, round * 0.75), true, true};
		before[2] = (Knot){.at = inner, .into = way_of(down, distance(top, inner) * 0.45), .has_into = true};
	}
	return edge;
}

/* How narrow half a leaf may be, as if at its usual size, and still show the veins in it. */
#define VEINED_FROM 15

/* A leaf with a single surface, plain, toothed or cut into lobes. */
static void blade_drawn(Arena *arena, const Rib *rib, const LeafCut *cut, const LeafLie *lie, Loops *drawn) {
	const bool is_lobed = cut->form == LEAF_LOBED && cut->parts > 0, is_plain = !is_lobed && cut->teeth <= 0.02;
	const double wide = rib->length * cut->half, tip = is_plain ? cut->tip : fmin(cut->tip, 0.6);
	const Widths widths = widths_of(cut->belly, tip);
	/* As many as it has, or as there's room for teeth. */
	const int parts = (int)fmax(js_round(cut->parts), 2), lobes = is_lobed ? parts : (int)js_round(clamp(rib->length / lie->scale / 11, 5, 11));
	const int lit = lie->shade_side == 1 ? -1 : 1;
	double half[2]; /* to the right, and to the left */
	Loop edges[2];
	for (int k = 0; k < 2; k++) {
		const int side = k ? -1 : 1;
		/* Half as wide as it is on one side, and nothing on the other, when it's seen edge on. */
		half[k] = lie->is_edge_on ? side == lit ? wide * 0.62 : 0 : wide * (1 - fmax(side * lie->turn, 0) * 0.72);
		edges[k] = is_plain ? blade_edge(arena, rib, &widths, side * half[k], lie->scale) :
			lobed_edge(arena, rib, &widths, side, half[k], lobes, is_lobed ? cut->depth : cut->teeth * 0.3, is_lobed ? cut->sharpness : 0.85);
	}
	const Loop middle = smooth_run(arena, along_rib, &(Along){.rib = rib}, 2);
	const int light = lit == 1 ? 0 : 1;
	if (lie->is_edge_on) {
		const Loop whole = is_plain ? blade_edge(arena, rib, &widths, lit * (wide * 1.02), lie->scale) :
			lobed_edge(arena, rib, &widths, lit, wide * 1.02, lobes, is_lobed ? cut->depth : cut->teeth * 0.3, is_lobed ? cut->sharpness : 0.85);
		keep_loop(arena, &drawn[LEAF_BODIES], runs_joined(arena, whole, middle));
		keep_loop(arena, &drawn[LEAF_NEAR], runs_joined(arena, edges[light], middle));
	} else {
		keep_loop(arena, &drawn[LEAF_BODIES], runs_joined(arena, edges[0], edges[1]));
		keep_loop(arena, &drawn[LEAF_HALVES], runs_joined(arena, middle, edges[!light]));
		if (lie->fold > 0 && is_plain) {
			/* The edge away from the shade lies over the leaf for a stretch, back to front. */
			const Along edge = {.rib = rib, .widths = &widths, .wide = lit * half[light]};
			Along inner = edge;
			inner.fold = 0.72 * lie->fold;
			keep_loop(arena, &drawn[LEAF_FOLDS], runs_joined(arena, smooth_run(arena, along_fold, &edge, 3), smooth_run(arena, along_fold, &inner, 3)));
		}
	}
	const Widths veined = widths_of(cut->belly, is_lobed ? tip : cut->tip);
	/* A lobed leaf's veins run out into its lobes, one to each. */
	const int count = is_lobed ? parts - 1 : lie->veins;
	for (int k = 0; lie->veins > 0 && k < 2; k++) {
		/* A half that's slim or turned away has none: they'd stand out past its edge. */
		if (half[k] / lie->scale < VEINED_FROM) continue;
		for (int i = 0; i < count; i++) {
			const double t = is_lobed ? notch_at(i, parts) + 0.02 : lerp(0.12, 0.8, (i + (k ? 0 : 0.3)) / count);
			const double to = is_lobed ? lobe_top_at(i, parts, cut->sharpness) - 0.01 : fmin(t + lerp(0.2, 0.1, t), 0.96);
			const double off = (k ? -1 : 1) * half[k] * width_at_share(&veined, to) * 0.74;
			if (fabs(off) / lie->scale < 5) continue;
			keep_loop(arena, &drawn[LEAF_VEINS], line_between(arena, rib_at(rib, t), beside(rib, lerp(t, to, is_lobed ? 0.3 : 0.42), off * 0.62),
				beside(rib, is_lobed ? lerp(t, to, 0.82) : to, off)));
		}
	}
	if (lie->veins >= 0) keep_loop(arena, &drawn[LEAF_RIBS], leaf_wedge(arena, rib, 0, 0.9, lie->rib_width));
}

/* A leaf of leaflets in pairs along a rib, with one at its end. */
static void frond_drawn(Arena *arena, const Rib *rib, const LeafCut *cut, const LeafLie *lie, Loops *drawn) {
	const int pairs = (int)fmax(js_round(cut->parts), 2);
	const Widths widths = widths_of(clamp(cut->belly, 0.15, 0.6), 0.5);
	const double wide = rib->length * cut->half, step = rib->length * 0.86 / pairs, belly = lerp(0.3, 0.6, 1 - cut->sharpness);
	/* With only a few pairs they're all of a size, and stand clear of its foot. */
	const double few = clamp((8 - pairs) / 5.0, 0, 1);
	for (int i = 0; i <= pairs * 2; i++) {
		const bool is_last = i == pairs * 2;
		const int side = i % 2 ? -1 : 1;
		Rib own;
		double half;
		if (is_last) {
			own = (Rib){rib_at(rib, 0.95), heading_at(rib, 0.95), rib->bend * 0.1, fmax(wide * 0.5, step * 1.1)};
			half = clamp(step / 2 / own.length, 0.1, 0.4);
		} else {
			const double t = lerp(lerp(0.1, 0.26, few), 0.94, (double)(i / 2) / pairs), lean = lerp(1.15, 0.6, t);
			const double length = wide * fmax(width_at_share(&widths, t), lerp(0.16, 0.72, few)) * (1 - fmax(side * lie->turn, 0) * 0.5);
			own = (Rib){rib_at(rib, t), heading_at(rib, t) + side * lean, -side * 0.35, length};
			/* As wide as leaves a gap to the next, however it leans. */
			half = clamp(step * sin(lean) * lerp(0.5, 0.92, 1 - cut->depth) / 2 / fmax(length, 1), 0.05, 0.5);
		}
		const Loop leaflet = drop_of(arena, &own, half, belly, cut->sharpness, lie->scale);
		keep_loop(arena, &drawn[LEAF_BODIES], leaflet);
		if (own.length / lie->scale > 26 && side == lie->shade_side) keep_loop(arena, &drawn[LEAF_HALVES], leaflet);
	}
	keep_loop(arena, &drawn[LEAF_RIBS], leaf_wedge(arena, rib, 0, 0.98, lie->rib_width));
}

/* What a palm's fingers spread from: a place at an angle from it, narrower on the side that's turned away. */
typedef struct {
	Vec middle;
	double heading, turn;
} Palm;

static Vec palm_at(const Palm *palm, double angle, double far) {
	const double sign = angle > 0 ? 1 : angle < 0 ? -1 : 0, squash = 1 - fmax(sign * palm->turn, 0) * 0.5 * fabs(sin(angle)), way = palm->heading + angle;
	return (Vec){palm->middle.x + cos(way) * far * squash, palm->middle.y + sin(way) * far * squash};
}

static Vec part_way(Vec to, Vec from, double by) { return (Vec){(to.x - from.x) * by, (to.y - from.y) * by}; }

/* A leaf whose fingers spread from where its stalk meets it. */
static void palm_drawn(Arena *arena, const Rib *rib, const LeafCut *cut, const LeafLie *lie, Loops *drawn) {
	const int fingers = (int)fmax(js_round(cut->parts), 3) | 1, middle = (fingers - 1) / 2;
	const double spread = lerp(1.5, 2.5, clamp(cut->half * 1.6, 0, 1)), reach = rib->length * 0.7, step = spread * 2 / (fingers - 1);
	const Palm palm = {rib_at(rib, 0.3), heading_at(rib, 0.3), lie->turn};
	const Vec foot = rib_at(rib, 0.16);
	Loop body = new_loop(arena, fingers * 2);
	body.v[0] = (Knot){.at = foot};
	for (int i = 0; i < fingers; i++) {
		const double angle = -spread + step * i, far = reach * lerp(1, 0.5, pow(fabs(angle) / spread, 1.4)), belly = lerp(0.62, 0.45, cut->sharpness);
		const double side = step * lerp(0.48, 0.4, cut->depth), round = lerp(0.3, 0.02, cut->sharpness) * far * step;
		const Vec top = palm_at(&palm, angle, far), across = {-sin(palm.heading + angle) * round, cos(palm.heading + angle) * round};
		const Vec into = part_way(palm_at(&palm, angle - side * 0.7, far * 0.82), top, 0.5), out = part_way(palm_at(&palm, angle + side * 0.7, far * 0.82), top, 0.5);
		Knot *before = &body.v[i * 2];
		before->out = part_way(palm_at(&palm, angle - side, far * belly), before->at, 0.7);
		before->has_out = true;
		before[1] = (Knot){top, {into.x - across.x, into.y - across.y}, {out.x + across.x, out.y + across.y}, true, true};
		Knot *next = i < fingers - 1 ? &before[2] : &body.v[0];
		if (i < fingers - 1) {
			const double beyond = reach * lerp(1, 0.5, pow(fabs(angle + step) / spread, 1.4));
			next->at = palm_at(&palm, angle + step / 2, fmin(far, beyond) * (1 - lerp(0.2, 0.82, cut->depth)));
		}
		next->into = part_way(palm_at(&palm, angle + side, far * belly), next->at, 0.7);
		next->has_into = true;
		if (lie->veins >= 0 && far / lie->scale > 14)
			keep_loop(arena, &drawn[LEAF_VEINS], line_between(arena, foot, palm_at(&palm, angle * 0.9, far * 0.42), palm_at(&palm, angle, far * 0.8)));
	}
	Loop half = new_loop(arena, middle * 2 + 2);
	for (int i = 0; i < half.n; i++) half.v[i] = body.v[i];
	half.v[0].has_into = half.v[half.n - 1].has_out = false;
	keep_loop(arena, &drawn[LEAF_BODIES], body);
	keep_loop(arena, &drawn[LEAF_HALVES], half);
	if (lie->veins >= 0) keep_loop(arena, &drawn[LEAF_RIBS], leaf_wedge(arena, rib, 0, 0.3, lie->rib_width));
}

void leaf_drawn(Arena *arena, const Rib *rib, const LeafCut *cut, const LeafLie *lie, Loops drawn[LEAF_LAYERS]) {
	(cut->form == LEAF_FROND ? frond_drawn : cut->form == LEAF_PALM ? palm_drawn : blade_drawn)(arena, rib, cut, lie, drawn);
}

/* --- Lines and rounds --- */

Loop line_through(Arena *arena, const Vec *spots, int count) {
	Loop line = new_loop(arena, count);
	for (int i = 0; i < count; i++) {
		const bool first = i == 0, last = i == count - 1;
		const Vec a = spots[first ? 0 : i - 1], b = spots[last ? i : i + 1];
		const double by = (first || last ? 1 : 0.5) / 3;
		const Vec way = {(b.x - a.x) * by, (b.y - a.y) * by};
		line.v[i] = (Knot){spots[i], minus(way), way, !first, !last};
	}
	return line;
}

Loop line_straight(Arena *arena, Vec from, Vec to) {
	Loop line = new_loop(arena, 2);
	line.v[0].at = from;
	line.v[1].at = to;
	return line;
}

/* Bowed towards a third place. */
Loop line_between(Arena *arena, Vec from, Vec bow, Vec to) {
	Loop line = line_straight(arena, from, to);
	line.v[0].out = (Vec){(bow.x - from.x) * 2 / 3, (bow.y - from.y) * 2 / 3};
	line.v[1].into = (Vec){(bow.x - to.x) * 2 / 3, (bow.y - to.y) * 2 / 3};
	line.v[0].has_out = line.v[1].has_into = true;
	return line;
}

Loop round_loop(Arena *arena, Vec at, double radius, double squash, double way) {
	const double c = cos(way), s = sin(way), k = QUARTER * radius;
	Loop round = new_loop(arena, 4);
	for (int i = 0; i < 4; i++) {
		const int right = i % 2 ? 0 : 1 - i, down = i % 2 ? 2 - i : 0;
		const double x = right * radius, y = down * radius, dx = -down * k, dy = right * k;
		const Vec out = {dx * squash * c - dy * s, dx * squash * s + dy * c};
		round.v[i] = (Knot){{at.x + (x * squash * c - y * s), at.y + (x * squash * s + y * c)}, minus(out), out, true, true};
	}
	return round;
}

static Places curl_from(Arena *arena, Vec at, double way, int side, double reach, double round) {
	const int count = (int)ceil(7 + round * 8);
	Places spots = {arena_alloc(arena, (size_t)(count + 1) * sizeof(Vec)), count + 1};
	spots.v[0] = at;
	for (int i = 0; i < count; i++) {
		const double t = (i + 0.5) / count, step = reach / count * lerp(1.75, 0.3, t);
		/* It bows away first, as if to take a run at it. */
		const double on = way + side * (round * TAU * pow(t, 2.1) - 0.55 * sin(PI * fmin(t * 1.7, 1)));
		spots.v[i + 1] = (Vec){spots.v[i].x + cos(on) * step, spots.v[i].y + sin(on) * step};
	}
	return spots;
}

/* Out in an easy bow, then round faster and faster into a curl. Some fork, with a smaller curl to the other side. */
int tendril_spots(Arena *arena, Vec from, double heading, int side, double radius, double turns, const double *throws, Places lines[2]) {
	const double reach = radius * lerp(3, 4.6, clamp(turns / 3, 0, 1));
	lines[0] = curl_from(arena, from, heading, side, reach, turns);
	if (throws[2] > 0.4) return 1;
	const int at = (int)js_round((lines[0].n - 1) * 0.24);
	const Vec fork = lines[0].v[at], before = lines[0].v[at - 1];
	lines[1] = curl_from(arena, fork, atan2(fork.y - before.y, fork.x - before.x), -side, reach * 0.52, turns * 0.8);
	return 2;
}

/* --- Petals --- */

Vec facing_at(const Facing *f, double angle, double far) {
	const double turn = f->curl * far / f->reach, chord = chord_of(turn), way = f->rise + turn / 2, out = cos(way) * far * chord, up = sin(way) * far * chord;
	const double x = cos(angle) * out * cos(f->view) + up * sin(f->view), y = sin(angle) * out, c = cos(f->heading), s = sin(f->heading);
	return (Vec){f->at.x + x * c - y * s, f->at.y + x * s + y * c};
}

double faces_us(const Facing *f, double angle, double t) {
	const double up = f->rise + f->curl * t;
	return cos(up) * cos(f->view) + sin(up) * cos(angle) * sin(f->view);
}

/* How far out a petal reaches across its end, from -1 at one side to 1 at the other. */
static double petal_end(int form, double v) {
	switch (form) {
	case PETAL_ROUND: return 1 - 0.3 * pow(fabs(v), 2.6);
	case PETAL_POINTED: return 1 - 0.46 * pow(fabs(v), 1.15);
	case PETAL_NOTCHED: return 1 - 0.24 * pow(fabs(v), 3) - 0.17 * exp(-(v / 0.26 * (v / 0.26)));
	case PETAL_FRILLED: return 0.97 - 0.2 * pow(fabs(v), 2.4) + 0.03 * cos(v * 8.2);
	default: return 1 - 0.13 * v * v;
	}
}

typedef struct {
	const Facing *facing;
	double angle, half, foot, reach, from, to; /* `half` below 0 is the other side */
	int form;
} Petal;

static Vec petal_side(const void *of, double u) {
	const Petal *p = of;
	u = lerp(p->from, p->to, u);
	const double far = lerp(p->foot, p->reach * petal_end(p->form, 1) * 0.98, u);
	const double swell = p->form == PETAL_NARROW ? pow(u, 0.35) : pow(sin(PI / 2 * u), 0.62);
	return facing_at(p->facing, p->angle + p->half * swell * lerp(0.92, 1, u), fmax(far, p->foot));
}

static Vec petal_over(const void *of, double u) {
	const Petal *p = of;
	const double v = lerp(-1, 1, lerp(p->from, p->to, u));
	/* Rounded over at the corners, where the sides come in. */
	const double round = p->form == PETAL_NARROW || p->form == PETAL_ROUND ? 0.02 : 0;
	return facing_at(p->facing, p->angle + p->half * v * (1 - round * v * v), p->reach * petal_end(p->form, v));
}

/* A corner that one way in and another way out meet at, made one smooth way on through it. */
static Knot softened(Vec at, Vec into, Vec out) {
	const double in_length = hypot(into.x, into.y), out_length = hypot(out.x, out.y), a = in_length > 0 ? in_length : 1, b = out_length > 0 ? out_length : 1;
	const Vec way = {out.x / b - into.x / a, out.y / b - into.y / a};
	const double whole = hypot(way.x, way.y), by = whole > 0 ? whole : 1;
	return (Knot){at, {-way.x / by * a, -way.y / by * a}, {way.x / by * b, way.y / by * b}, true, true};
}

/* From its foot out to its end, `half` of a turn to either side of `angle`: its sides swell out from the foot, and never past
 * the room it has. Out along one side, over the end and back along the other. */
Loop petal_loop(Arena *arena, const Facing *facing, double angle, double half, double foot, double reach, int form) {
	const bool is_pointed = form == PETAL_POINTED;
	const int count = form == PETAL_FRILLED ? 6 : form == PETAL_NOTCHED ? 4 : is_pointed ? 2 : 3;
	Petal petal = {facing, angle, -half, foot, reach, 0, 1, form};
	const Loop up = smooth_run(arena, petal_side, &petal, 2);
	petal.half = half;
	Loop top;
	if (is_pointed) {
		/* A corner in the middle, not a curve over it. */
		petal.to = 0.5;
		const Loop left = smooth_run(arena, petal_over, &petal, 1);
		petal.from = 0.5, petal.to = 1;
		const Loop right = smooth_run(arena, petal_over, &petal, 1);
		top = new_loop(arena, 3);
		top.v[0] = left.v[0];
		top.v[1] = (Knot){left.v[1].at, left.v[1].into, right.v[0].out, true, true};
		top.v[2] = right.v[1];
	} else {
		top = smooth_run(arena, petal_over, &petal, count);
	}
	petal.from = 1, petal.to = 0;
	const Loop down = smooth_run(arena, petal_side, &petal, 2);
	Loop whole = new_loop(arena, count + 5);
	whole.v[0] = up.v[0];
	whole.v[1] = up.v[1];
	for (int i = 0; i <= count; i++) {
		Knot knot = top.v[i];
		if (i == 0) knot = is_pointed ? (Knot){knot.at, up.v[2].into, knot.out, true, true} : softened(knot.at, up.v[2].into, knot.out);
		if (i == count) knot = is_pointed ? (Knot){knot.at, knot.into, down.v[0].out, true, true} : softened(knot.at, knot.into, down.v[0].out);
		whole.v[2 + i] = knot;
	}
	whole.v[count + 3] = down.v[1];
	whole.v[count + 4] = down.v[2];
	return whole;
}
