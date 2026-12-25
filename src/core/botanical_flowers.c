#include "botanical_parts.h"

/* Botanical's flowers, Linjal's patternFlowers.ts. Each is one thing seen from where it happens to be: rings of petals that
 * stand up from its foot as bowls in one another, turned toward us or away. Full face, from the side, half open and from
 * behind are all the same flower, and what's nearer hides what's not. */

/* How far a flower is turned from us where the green leaves that hold it begin to show, and as a bud. */
#define SHOWS_CALYX 0.95
#define BUD_VIEW 1.2

/* How far a flower's own bowl goes from lying flat to closed. */
static double rise_of(double cup) { return 0.12 + cup * 0.42; }
static double curl_of(double cup) { return cup <= 1 ? cup * 1.5 : lerp(1.5, 0.95, cup - 1); }

FlowerLook flower_look(const PlantFlower *flower, const double *throws, bool is_leading) {
	const double tilt = flower->own[FLOWER_TILT], cup = clamp(flower->own[FLOWER_CUP] + (throws[6] - 0.5) * 0.24, 0, 1);
	const int form = (int)flower->own[FLOWER_FORM];
	const bool is_behind = !is_leading && form == FLOWER_OPEN && throws[0] < tilt * 0.16;
	const double view = is_behind ? lerp(2.2, 2.75, throws[1]) : pow(throws[1], lerp(2, 0.4, tilt)) * fmin(tilt * 2.7, 1.45);
	/* Always from the side, or it isn't a cup. */
	if (form == FLOWER_CUPPED) return (FlowerLook){lerp(1.2, 1.5, throws[1]), lerp(1.35, 1.65, throws[6]), 1, false};
	const double closed = flower->own[FLOWER_CLOSED] * (is_leading ? 0.4 : 1);
	if (throws[7] < closed) return (FlowerLook){lerp(0.95, 1.4, throws[1]), fmax(cup, lerp(0.7, 0.95, throws[6])), 1, !is_leading && throws[7] < closed * 0.55};
	/* Turned all the way to the side it's a flower held half up, not a plate seen edge on. */
	const double held = is_behind ? 0 : clamp((view - 0.8) / 0.5, 0, 1);
	return (FlowerLook){view, fmax(cup, held * lerp(0.46, 0.62, throws[6])), 1, false};
}

/* A look part of the way to it from a bud's: closed, then opening and turning to where it looks. */
FlowerLook flower_opening(FlowerLook look, double open) {
	if (open >= 1 || look.is_bud) return look;
	const double view = look.view > BUD_VIEW ? look.view : lerp(BUD_VIEW, look.view, open);
	const double held = look.view > SHOWS_CALYX ? 1 : clamp((view - SHOWS_CALYX) / (BUD_VIEW - SHOWS_CALYX), 0, 1);
	return (FlowerLook){view, lerp(fmax(1, look.cup), look.cup, open), held, false};
}

void look_room(const FlowerLook *look, double *on, double *r) {
	*on = 0.1, *r = 0.5;
	if (look->is_bud) return;
	const Facing facing = {.view = look->view, .rise = rise_of(look->cup), .curl = curl_of(look->cup), .reach = 1};
	const double far = facing_at(&facing, 0, 1).x, near = facing_at(&facing, PI, 1).x, wide = fabs(facing_at(&facing, PI / 2, 1).y);
	const double low = fmin(fmin(far, near), -0.12), high = fmax(far, near);
	*on = (low + high) / 2;
	*r = fmax(wide, (high - low) / 2) * 0.97;
}

/* Levels for one stage of a flower: petals side by side lie on each other in three rows at most. */
enum { EACH_ROW = 6, EACH_STAGE = 18, MOST_IN_RING = 48 };

static Vec from_there(Vec at, double way, double far) { return (Vec){at.x + cos(way) * far, at.y + sin(way) * far}; }

/* Where the stem comes in to a flower from as both grew, as an angle on the page. */
static double came_from(const Thing *thing) {
	const Vec *spots = thing->stem->spots.v, at = spots[thing->spot];
	int from = thing->spot;
	while (from > 0 && distance(spots[from], at) <= thing->length * 0.85) from--;
	return atan2(spots[from].y - at.y, spots[from].x - at.x);
}

/* The green leaves that hold a flower, and what they sit on. */
static void draw_calyx(Drawing *d, const Thing *thing, const Facing *facing, int level, double turned) {
	const double radius = thing->length * thing->look.held;
	const Rgba color = ink_of(d, thing->stem->species->own[SPECIES_COLOR]);
	const bool is_behind = facing->view > PI / 2;
	Facing own = *facing, flat = *facing;
	own.rise *= 0.8;
	own.reach = radius * (is_behind ? 0.46 : 0.36);
	Loops sepals = {0};
	for (int i = 0; i < 5 && thing->flower->own[FLOWER_FORM] != FLOWER_CUPPED; i++) {
		const double angle = turned + i / 5.0 * TAU;
		if (faces_us(&own, angle, 0.2) <= 0) keep_loop(d->arena, &sepals, petal_loop(d->arena, &own, angle, 0.36, radius * 0.03, own.reach, PETAL_POINTED));
	}
	put_body(d, level + PUT_BODY, &(Pen){.color = color, .rim = d->rim * 0.35}, &sepals);
	flat.at = (Vec){0, 0};
	flat.heading = 0;
	const double across = fabs(facing_at(&flat, PI / 2, radius * 0.16).y);
	body_one(d, level + EACH_ROW + PUT_BODY, &(Pen){.color = color}, round_loop(d->arena, facing->at, across, is_behind ? 0.9 : 0.72, facing->heading));
}

/* The heart of a flower and the threads that stand round it, each with its grain. */
static void draw_heart(Drawing *d, const Thing *thing, const Facing *facing, int level, double turned) {
	const double radius = thing->length, *flower = thing->own, heart = radius * flower[FLOWER_HEART], fine = d->fine;
	const Rgba color = ink_of(d, flower[FLOWER_HEART_COLOR]);
	const int count = radius / d->scale > 14 ? (int)flower[FLOWER_STAMENS] : 0;
	Facing own = *facing;
	own.rise = 0.75, own.curl = 0.3, own.reach = radius;
	const double squash = fmax(cos(facing->view), 0.5), dot = fmax(radius * 0.034, 0.8);
	const Vec middle = from_there(facing->at, facing->heading, sin(facing->view) * heart * 0.55);
	/* Neighbours on levels of their own: two that touch in one shape would cut each other out. */
	Loops threads = {0}, grains[2] = {{0}, {0}};
	for (int i = 0; i < count; i++) {
		const double angle = turned + (i + 0.3 * (i % 3)) / count * TAU, far = heart * 1.25 + radius * (const double[]){0.11, 0.2, 0.15}[i % 3];
		const Vec end = facing_at(&own, angle, far);
		keep_loop(d->arena, &threads, line_straight(d->arena, facing_at(&own, angle, heart * 0.7), end));
		keep_loop(d->arena, &grains[i % 2], round_loop(d->arena, end, dot, 1, 0));
	}
	if (d->own[GARDEN_DETAIL] > 0.2 && radius / d->scale > 34 && heart > 0)
		put_at(d, level + PUT_UNDER, &(Pen){.color = color_mix(color, d->ground, 0.35), .line_width = fine * 0.8}, &threads);
	put_at(d, level + PUT_BODY, &(Pen){.color = color}, &grains[0]);
	put_at(d, level + PUT_INSIDE, &(Pen){.color = color}, &grains[1]);
	if (heart > 0) body_one(d, level + EACH_ROW + PUT_BODY, &(Pen){.color = color, .rim = d->rim * 0.5}, round_loop(d->arena, middle, heart, squash, facing->heading));
	if (d->own[GARDEN_DRAWING] == DRAWN_FLAT || heart / d->scale <= 8) return;
	/* Its crown: strokes that run out from its middle. */
	const double c = cos(facing->heading), s = sin(facing->heading);
	Loops crown = {0};
	for (int i = 0; i < 7; i++) {
		const double angle = turned + i / 7.0 * TAU;
		Vec ends[2];
		for (int k = 0; k < 2; k++) {
			const double far = k ? 0.66 : 0.24, x = cos(angle) * heart * far * squash, y = sin(angle) * heart * far;
			ends[k] = (Vec){middle.x + x * c - y * s, middle.y + x * s + y * c};
		}
		keep_loop(d->arena, &crown, line_straight(d->arena, ends[0], ends[1]));
	}
	put_at(d, level + EACH_ROW + PUT_LINES, &(Pen){.color = color_mix(color, d->ground, 0.45), .line_width = fine * 0.9}, &crown);
}

typedef struct {
	double angle, half, reach;
	int row; /* 0 under its neighbours, 1 over them */
	bool is_within, is_sliver, is_outer;
} RingPetal;

/* Each ring stands up steeper than the one round it. */
static Facing facing_of(const Thing *thing, const Seat *seat, int index, int last, double reach) {
	const double cup = thing->look.cup, standing = clamp(cup * 0.9 + (last > 0 ? (double)index / last * 0.36 : 0), 0, fmax(cup, 1.05));
	return (Facing){seat->at, thing->heading + seat->turn, thing->look.view, rise_of(standing), curl_of(standing), reach};
}

/* What all of a flower's rings go by. */
typedef struct {
	const Thing *thing;
	const Seat *seat;
	const PetalRing *rings[MOST_PETALS];
	int last; /* of them */
	double from, turned, own_rim, edge_width;
	bool is_small;
	Rng rng;
} Bloom;

/* One of a ring's petals, or what's in it: `half` of its width, from so far out to so far. */
static Loop petal_cut(Drawing *d, const Bloom *b, const Facing *facing, const RingPetal *petal, double half, double start, double end, int form) {
	return petal_loop(d->arena, facing, petal->angle, petal->half * half, start, end, (petal->is_sliver || b->is_small) && form == PETAL_FRILLED ? PETAL_ROUND : form);
}

static void draw_ring(Drawing *d, Bloom *b, int index) {
	const Thing *thing = b->thing;
	const double *ring = b->rings[index]->own, radius = thing->length, view = thing->look.view, cup = fmin(thing->look.cup, 1);
	const int form = (int)ring[PETAL_FORM], last = b->last;
	int count = (int)ring[PETAL_COUNT];
	if (count > 4 && form != PETAL_NARROW) count += (int)floor(rng_next(&b->rng) * 3) - 1;
	if (count < 3) count = 3;
	const double reach = radius * ring[PETAL_REACH] * lerp(0.95, 1.05, rng_next(&b->rng)), room = TAU / count / 2;
	const Facing facing = facing_of(thing, b->seat, index, last, reach);
	const double foot = radius * fmax(thing->own[FLOWER_HEART] * 0.55, 0.05);
	/* The more they stand up the less room there is, so they lie over each other sooner. */
	const double wide = form == PETAL_NARROW ? ring[PETAL_WIDTH] : ring[PETAL_WIDTH] * (1 + cup * 0.55);
	const bool is_overlapped = wide > 1.04, is_line = d->is_line;
	b->turned += ring[PETAL_TURN] * room * 2 + room + (rng_next(&b->rng) - 0.5) * room * 0.6;
	/* One petal in front, and the next ring's between them. */
	if (thing->own[FLOWER_FORM] == FLOWER_CUPPED) b->turned = PI + index * room + (thing->throws[4] - 0.5) * 0.9;
	RingPetal petals[MOST_IN_RING];
	Facing grew = facing;
	grew.at = (Vec){0, 0};
	grew.heading = b->seat->grew;
	for (int i = 0; i < count; i++) {
		const double a = rng_next(&b->rng), b1 = rng_next(&b->rng), c = rng_next(&b->rng);
		RingPetal *petal = &petals[i];
		*petal = (RingPetal){.angle = b->turned + (double)i / count * TAU + (a - 0.5) * room * 0.24, .half = room * wide * (1 - 0.1 * b1),
			.reach = reach * (1 - (is_overlapped ? 0.17 : 0.1) * c), .row = !is_overlapped ? 0 : i == count - 1 && count % 2 ? 2 : i % 2};
		const double faces = faces_us(&facing, petal->angle, 0.5);
		petal->is_within = faces > 0;
		/* Seen all but edge on, a petal is a sliver: nothing shows in it, and its frills would be thorns. */
		petal->is_sliver = fabs(faces) < (b->is_small ? 0.5 : 0.34);
		/* Rings lie on each other in the flower's own shade, and on the rest in the ground's colour, but for the petals its
		 * stem goes in under, so that it does: those it goes in under as they grew, or petals would gain and lose their edge
		 * as the breeze has the flower nod. */
		const Vec way = facing_at(&grew, petal->angle, reach);
		const double off = atan2(way.y, way.x) - b->from;
		petal->is_outer = !petal->is_sliver && (index > 0 || fabs(atan2(sin(off), cos(off))) > 0.62 || view > 0.9);
	}
	const Rgba color = ink_of(d, ring[PETAL_COLOR]), deep = ring[PETAL_FOOT_COLOR] ? ink_of(d, ring[PETAL_FOOT_COLOR]) : ink_glow(color);
	/* Inside the bowl it's in its own shade: more so further in, and as it's turned away. One of a few shades, so flowers that
	 * differ a little are drawn together. */
	const bool is_same = index > 0 && b->rings[index - 1]->own[PETAL_COLOR] == ring[PETAL_COLOR];
	const double asked = (is_same ? index * 0.16 : 0) + sin(fmin(view, PI / 2)) * (0.12 + cup * 0.3);
	const Rgba inside = color_mix(color, deep, clamp(js_round(asked / 0.15) * 0.15, 0, 0.75)), line = is_line ? color : color_mix(deep, d->ground, 0.22);
	const bool is_covered = index < last && b->rings[index + 1]->own[PETAL_REACH] > ring[PETAL_REACH] * 0.62;
	if (index == 0 && !is_line && !is_overlapped && count < 7 && view < 1) {
		/* The green leaves under it, seen between its petals. */
		Loops between = {0};
		for (int i = 0; i < count; i++) {
			const double next = petals[(i + 1) % count].angle + (i == count - 1 ? TAU : 0);
			keep_loop(d->arena, &between, petal_loop(d->arena, &facing, (petals[i].angle + next) / 2, room * 0.42, foot, reach * 0.62, PETAL_POINTED));
		}
		put_at(d, PUT_UNDER, &(Pen){.color = ink_of(d, thing->stem->species->own[SPECIES_COLOR])}, &between);
	}
	for (int side = 1; side >= 0; side--) {
		const int stage = side ? index : last * 2 + 2 - index;
		const Rgba front = side ? inside : color;
		for (int row = 0; row < (is_overlapped ? 3 : 1); row++) {
			const int level = stage * EACH_STAGE + row * EACH_ROW;
			const bool is_apart = is_line || (index == 0 && side), has_foot = d->own[GARDEN_DRAWING] == DRAWN_SHADED && side && ring[PETAL_FOOT_REACH] > 0.02;
			const bool has_lines = d->own[GARDEN_DETAIL] > 0.2 && reach / d->scale > 40 && !(side && is_covered);
			Loops outer = {0}, joined = {0}, feet = {0}, lines = {0};
			for (int i = 0; i < count; i++) {
				const RingPetal *petal = &petals[i];
				if (petal->row != row || petal->is_within != (side == 1)) continue;
				keep_loop(d->arena, petal->is_outer ? &outer : &joined, petal_cut(d, b, &facing, petal, 1, foot, petal->reach, form));
				if (petal->is_sliver) continue;
				if (has_foot) keep_loop(d->arena, &feet, petal_cut(d, b, &facing, petal, 0.7, foot, foot + (petal->reach - foot) * ring[PETAL_FOOT_REACH], PETAL_POINTED));
				for (int k = -1; has_lines && k <= 1; k++) {
					if (k && form == PETAL_NARROW) continue;
					const double off = k * (side ? 0.34 : 0.42), from = side ? 0.14 : 0.2, to = side ? k ? 0.5 : 0.66 : k ? 0.6 : 0.74;
					Vec spots[3];
					for (int j = 0; j < 3; j++) {
						const double t = (const double[]){from, (from + to) / 2, to}[j];
						spots[j] = facing_at(&facing, petal->angle + off * petal->half * lerp(0.55, 1, t), foot + (petal->reach - foot) * t);
					}
					keep_loop(d->arena, &lines, line_through(d->arena, spots, 3));
				}
			}
			put_body(d, level + PUT_BODY, is_apart ? &(Pen){.color = front, .rim = b->own_rim} : &(Pen){.color = front, .rim = b->edge_width, .rim_color = deep, .has_rim_color = true}, &outer);
			put_body(d, level + PUT_BODY, &(Pen){.color = front}, &joined);
			put_at(d, level + PUT_INSIDE, &(Pen){.color = color_mix(inside, deep, 0.8)}, &feet);
			put_at(d, level + PUT_LINES, &(Pen){.color = line, .line_width = d->fine}, &lines);
		}
	}
}

/* A flower with its petals in rings, however it's turned and however far it's open. */
static void draw_rings(Drawing *d, const Thing *thing, const Seat *seat) {
	const PlantFlower *flower = thing->flower;
	const Stem *stem = thing->stem;
	const double radius = thing->length, view = thing->look.view;
	Bloom b = {.thing = thing, .seat = seat, .from = came_from(thing), .rng = rng_make(floor(thing->throws[5] * 1e9)), .own_rim = fmin(d->rim, radius * 0.05)};
	/* A small one has fewer rings: they'd be nothing but their edges. */
	b.is_small = radius / d->scale < 52;
	int count = 0;
	for (int i = 0; i < flower->petal_count; i++)
		if (!b.is_small || flower->petal_count < 4 || i % 2 == 0 || i == flower->petal_count - 1) b.rings[count++] = &flower->petals[i];
	b.last = count - 1;
	b.edge_width = fmin(d->fine * (b.is_small || flower->own[FLOWER_FORM] == FLOWER_CUPPED ? 0.9 : 1.5), radius * 0.03);
	b.turned = rng_next(&b.rng) * TAU;
	for (int i = 0; i < count; i++) draw_ring(d, &b, i);
	if (view < PI / 2 - 0.05) {
		const Facing facing = facing_of(thing, seat, b.last, b.last, radius);
		draw_heart(d, thing, &facing, count * EACH_STAGE, rng_next(&b.rng) * TAU);
	}
	const int top = (b.last * 2 + 3) * EACH_STAGE;
	const double turned = rng_next(&b.rng) * TAU;
	if (view > SHOWS_CALYX) {
		const Facing facing = facing_of(thing, seat, 0, b.last, radius);
		draw_calyx(d, thing, &facing, top, turned);
	}
	if (view <= PI / 2) return;
	/* From behind its stem lies over it: as much of it as was over the flower when both grew, the same spots however it's bent
	 * since. */
	const Vec *spots = stem->spots.v;
	Vec *over = arena_alloc(d->arena, (size_t)(thing->spot + 1) * sizeof(Vec));
	int n = 0;
	for (int i = 0; i <= thing->spot; i++)
		if (distance(spots[i], spots[thing->spot]) < radius * 1.25) over[n++] = seat->tail[i];
	if (n < 2) return;
	put_one(d, top + EACH_ROW * 2 + PUT_LINES, &(Pen){.color = ink_of(d, stem->species->own[SPECIES_COLOR]), .line_width = lerp(1, stem->taper, 0.85) * stem->width},
		line_through(d->arena, over, n));
}

/* A flower not open yet: a drop of its colour, held by its green leaves. */
static void draw_bud(Drawing *d, const Thing *thing, const Seat *seat) {
	const PlantFlower *flower = thing->flower;
	const double *throws = thing->throws, radius = thing->length * 0.66, heading = thing->heading + seat->turn, rim = d->rim;
	const Vec foot = from_there(seat->at, heading, -radius * 0.35);
	const Rgba color = ink_of(d, flower->petal_count ? flower->petals[0].own[PETAL_COLOR] : flower->own[FLOWER_HEART_COLOR]);
	const Rgba deep = ink_glow(color), green = ink_of(d, thing->stem->species->own[SPECIES_COLOR]);
	/* Some have only begun to show their colour, others are all but open. */
	const double showing = lerp(1.55, 2.05, throws[2]), wide = lerp(0.3, 0.38, throws[3]), leaf = lerp(1.05, 1.3, throws[4]);
	/* Two halves of it, the green leaves to either side, and the one in front. */
	const struct {
		double off, half, length, tip;
	} drops[] = {{-0.12, wide, showing, 0.35}, {0.14, wide * 0.78, showing * 0.95, 0.4}, {-0.62, 0.2, leaf, 0.6}, {0.62, 0.2, leaf, 0.6}, {0.02, 0.24, 0.95, 0.6}};
	Rib ribs[5];
	Loop loops[5];
	for (int i = 0; i < 5; i++) {
		ribs[i] = (Rib){foot, heading + drops[i].off, -drops[i].off * 1.3, radius * drops[i].length};
		loops[i] = drop_of(d->arena, &ribs[i], drops[i].half, 0.42, drops[i].tip, d->scale);
	}
	body_one(d, PUT_BODY, &(Pen){.color = color_mix(color, deep, 0.45), .rim = rim}, loops[0]);
	body_one(d, EACH_ROW + PUT_BODY, &(Pen){.color = color, .rim = d->fine * 1.5, .rim_color = deep, .has_rim_color = true}, loops[1]);
	if (d->own[GARDEN_DETAIL] > 0.2 && radius / d->scale > 30) {
		const Vec spots[] = {rib_at(&ribs[1], 0.45), rib_at(&ribs[1], 0.62), rib_at(&ribs[1], 0.8)};
		put_one(d, EACH_ROW + PUT_LINES, &(Pen){.color = color_mix(deep, d->ground, 0.2), .line_width = d->fine}, line_through(d->arena, spots, 3));
	}
	put_body(d, EACH_STAGE + PUT_BODY, &(Pen){.color = green, .rim = rim * 0.35}, &(Loops){&loops[2], 2, 2});
	body_one(d, EACH_STAGE + EACH_ROW + PUT_BODY, &(Pen){.color = green, .rim = rim * 0.35}, loops[4]);
}

static Loop line_up(Drawing *d, const Rib *rib, double a, double b) {
	const Vec spots[] = {rib_at(rib, 0), rib_at(rib, a), rib_at(rib, b), rib_at(rib, 1)};
	return line_through(d->arena, spots, 4);
}

/* Small flowers up the end of a stem, or on spokes from it. */
static void draw_head(Drawing *d, const Thing *thing, const Seat *seat) {
	const PlantFlower *flower = thing->flower;
	const double *throws = thing->throws, radius = thing->length, heading = thing->heading + seat->turn;
	const Rgba green = ink_of(d, thing->stem->species->own[SPECIES_COLOR]);
	const Rgba color = ink_of(d, flower->petal_count ? flower->petals[0].own[PETAL_COLOR] : flower->own[FLOWER_HEART_COLOR]);
	/* Heads side by side lie in two rows, on levels of their own: in one they'd cut each other out. */
	Loops rows[2] = {{0}, {0}}, hearts[2] = {{0}, {0}}, lines = {0};
	const bool is_spike = flower->own[FLOWER_FORM] == FLOWER_SPIKE;
	if (is_spike) {
		const Rib rib = {seat->at, heading, (throws[3] - 0.5) * 0.7, radius * lerp(1.9, 2.5, throws[2])};
		const int pairs = 7 + (int)floor(throws[4] * 4);
		for (int i = 0; i < pairs * 2; i++) {
			const double t = (double)(i / 2) / pairs, way = heading + rib.bend * t;
			const int side = i % 2 ? -1 : 1;
			const Rib own = {rib_at(&rib, lerp(0.02, 0.92, t)), way + side * lerp(1.05, 0.5, t), -side * 0.5, radius * lerp(0.5, 0.16, t)};
			keep_loop(d->arena, &rows[0], drop_of(d->arena, &own, 0.24, 0.62, 0.15, d->scale));
		}
		keep_loop(d->arena, &rows[0], round_loop(d->arena, rib_at(&rib, 0.97), radius * 0.07, 1, 0));
		keep_loop(d->arena, &lines, line_up(d, &rib, 0.35, 0.7));
	} else {
		const int spokes = 9 + (int)floor(throws[2] * 2) * 2;
		const double spread = lerp(1.9, 2.5, throws[3]), each = radius * 0.075;
		const Vec foot = from_there(seat->at, heading, -radius * 0.45);
		for (int i = 0; i < spokes; i++) {
			const double off = i / (spokes - 1.0) - 0.5, way = heading + off * spread;
			/* Every other one is shorter, and stands before the rest. */
			const int row = i % 2;
			const double far = radius * (lerp(1.32, 1.05, fabs(off) * 2) * (row ? 0.8 : 1)) * lerp(0.95, 1.05, throws[i % 8]);
			const Rib own = {foot, way - off * 0.7, off * 1.4, far};
			const Vec tip = rib_at(&own, 1);
			keep_loop(d->arena, &lines, line_up(d, &own, 0.33, 0.66));
			keep_loop(d->arena, &hearts[row], round_loop(d->arena, tip, each, 1, 0));
			for (int k = 0; k < 6; k++) keep_loop(d->arena, &rows[row], round_loop(d->arena, from_there(tip, way + k / 6.0 * TAU, each * 2.1), each * 0.92, 1, 0));
		}
	}
	put_at(d, PUT_UNDER, &(Pen){.color = green, .line_width = fmax(d->fine, radius * (is_spike ? 0.05 : 0.035))}, &lines);
	for (int row = 0; row < 2; row++) {
		put_body(d, row * EACH_ROW + PUT_BODY, &(Pen){.color = color, .rim = d->rim * 0.4}, &rows[row]);
		put_at(d, row * EACH_ROW + PUT_INSIDE, &(Pen){.color = ink_of(d, flower->own[FLOWER_HEART_COLOR])}, &hearts[row]);
	}
}

void draw_flower(Drawing *d, const Thing *thing, const Seat *seat) {
	const int form = (int)thing->own[FLOWER_FORM];
	if (form == FLOWER_SPIKE || form == FLOWER_UMBEL) draw_head(d, thing, seat);
	else if (thing->look.is_bud || !thing->flower->petal_count) draw_bud(d, thing, seat);
	else draw_rings(d, thing, seat);
}
