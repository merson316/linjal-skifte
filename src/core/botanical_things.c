#include "botanical_parts.h"

/* How Botanical draws each thing that grew but its flowers, Linjal's patternPlantsDrawn.ts: a sure silhouette first, then a
 * little inside it (the half in shade, a rib and veins, an edge folded over). */

#define RIB_WIDTH 0.03 /* where it starts, as a share of its leaf's length */
/* How much of a leaf's width its rim takes at most, on either side: it's drawn over the leaf's own edge, and would leave
 * nothing of the leaflets of a small one. */
#define MOST_RIM 0.25
#define STALK_FOOT 1.5 /* how much wider its stalk is where it leaves the stem */

/* How wide a leaf is, or one of the leaflets it's made of. */
static double narrowest_of(const double *leaf, double length) {
	return leaf[LEAF_FORM] == LEAF_FROND ? length * 0.7 / leaf[LEAF_PARTS] * lerp(0.92, 0.5, leaf[LEAF_DEPTH]) : length * leaf[LEAF_WIDTH];
}

static void draw_leaf(Drawing *d, const Thing *thing, const Seat *seat) {
	const double *leaf = thing->own, *throws = thing->throws, length = thing->length, room = length / d->scale, detail = d->own[GARDEN_DETAIL];
	const Stem *stem = thing->stem;
	const double heading = thing->heading + seat->turn, c = cos(heading), s = sin(heading), far = thing->stalk;
	const Vec at = seat->at;
	const Rib rib = {{at.x + c * far, at.y + s * far}, heading, thing->bend, length};
	const Rgba color = ink_of(d, leaf[LEAF_COLOR]);
	const bool is_line = d->is_line, is_shaded = d->own[GARDEN_DRAWING] == DRAWN_SHADED;
	Loops drawn[LEAF_LAYERS] = {{0}};
	leaf_drawn(d->arena, &rib,
		&(LeafCut){(int)leaf[LEAF_FORM], leaf[LEAF_WIDTH] / 2, leaf[LEAF_BELLY], leaf[LEAF_TIP], leaf[LEAF_PARTS], leaf[LEAF_DEPTH], leaf[LEAF_SHARPNESS], leaf[LEAF_TEETH]},
		&(LeafLie){
			.turn = (throws[3] - 0.5) * 1.5,
			/* The light comes from above, so the half further down is in shade: down as it grew, or a leaf that the breeze swings
			 * past upright would change sides in the middle of its swing. */
			.shade_side = cos(seat->grew + thing->bend / 2) >= 0 ? 1 : -1,
			.fold = thing->lie == LIES_FOLDED && room > 34 ? 0.45 + throws[5] * 0.4 : 0,
			.is_edge_on = thing->lie == LIES_ON_EDGE,
			.veins = detail == 0 ? -1 : room < 40 ? 0 : (int)js_round(lerp(0, 8, detail) * clamp(room / 100, 0, 1.3)),
			.rib_width = fmax(length * RIB_WIDTH, 1),
			.scale = d->scale,
		}, drawn);
	const Rgba line = is_line ? color : color_mix(color, d->ground, 0.62), back = leaf[LEAF_BACK_COLOR] ? ink_of(d, leaf[LEAF_BACK_COLOR]) : ink_back(d, color);
	const bool is_turned = drawn[LEAF_NEAR].n > 0;
	void (*const over)(Drawing *, int, const Pen *, const Loops *) = is_line ? put_body : put_at;
	put_body(d, PUT_BODY, &(Pen){.color = is_turned && is_shaded ? back : color, .rim = fmin(d->rim, narrowest_of(leaf, length) * MOST_RIM)}, &drawn[LEAF_BODIES]);
	if (is_shaded && !is_turned) {
		/* Deeper, and no greyer. */
		const Lab lab = color_lab(color);
		put_at(d, PUT_INSIDE, &(Pen){.color = leaf[LEAF_SHADE_COLOR] ? ink_of(d, leaf[LEAF_SHADE_COLOR]) :
			color_shown((Lab){lab.l * (d->is_dark ? 0.8 : 0.84), lab.a * 1.08, lab.b * 1.08})}, &drawn[LEAF_HALVES]);
	}
	over(d, PUT_INSIDE, &(Pen){.color = color}, &drawn[LEAF_NEAR]);
	put_at(d, PUT_LINES, &(Pen){.color = line, .line_width = d->fine}, &drawn[LEAF_VEINS]);
	/* A frond hangs on its rib, so that one is as its stem is. */
	put_at(d, PUT_LINES, &(Pen){.color = leaf[LEAF_FORM] == LEAF_FROND ? color : line}, &drawn[LEAF_RIBS]);
	over(d, PUT_OVER, &(Pen){.color = back}, &drawn[LEAF_FOLDS]);
	/* Its stalk grows out of the stem a little before it, and goes on over the leaf's rim to its rib. Never thicker than its
	 * stem is there. */
	const Rgba green = ink_of(d, stem->species->own[SPECIES_COLOR]);
	const double thin = fmin(length * RIB_WIDTH * 1.1, stem->width * lerp(1, stem->taper, (double)thing->spot / (stem->spots.n - 1)) * 0.62);
	if (far > 0) {
		const double behind = fmin(far * 0.8, length * 0.1), out = (behind + far) * 0.5, x = cos(seat->way), y = sin(seat->way);
		Knot ends[2] = {{.at = {at.x - x * behind, at.y - y * behind}, .out = {x * out, y * out}, .has_out = true},
			{.at = rib.base, .into = {-c * far * 0.45, -s * far * 0.45}, .has_into = true}};
		Loop stalk = {ends, 2};
		put_stalk(d, &(Pen){.color = green, .line_width = thin * STALK_FOOT, .taper = 1 / STALK_FOOT}, &(Loops){&stalk, 1, 1});
	}
	const double on = fmax(d->rim * 2, thin);
	const Rib foot = {{rib.base.x - c * on, rib.base.y - s * on}, heading, 0, on + length * 0.07};
	put_one(d, PUT_TOP, &(Pen){.color = green}, leaf_wedge(d->arena, &foot, 0, 1, thin * 1.5));
}

static void draw_berries(Drawing *d, const Thing *thing, const Seat *seat) {
	enum { MOST_BERRIES = 24 };
	const double *own = thing->own, radius = thing->length, heading = thing->heading + seat->turn, rim = d->rim;
	const int count = (int)own[BERRY_COUNT], form = (int)own[BERRY_FORM];
	const Vec at = seat->at;
	const Rgba color = ink_of(d, own[BERRY_COLOR]);
	/* As large as leaves each clear of the next, laid as they are. */
	const double room = 0.83 / sqrt(count), each = radius * (count == 1 ? 0.5 : room / (1 + room)), r = each * 0.9;
	Vec backs[3];
	for (int i = 0; i < 3; i++) {
		const double far = (const double[]){1.15, 0.25, 0.6}[i];
		backs[i] = (Vec){at.x - cos(heading) * radius * far, at.y - sin(heading) * radius * far};
	}
	Loops stalks = {0}, bodies = {0}, crowns = {0}, shines = {0};
	for (int i = 0; i < count && i < MOST_BERRIES; i++) {
		Vec place = at;
		double way = heading;
		if (count > 1) {
			/* Round one another as seeds in a head are, so none lies on the next. */
			const double far = (radius - each) * sqrt((i + 0.5) / count), round = heading + i * 2.39996 + thing->throws[0] * 3;
			place = (Vec){at.x + cos(round) * far, at.y + sin(round) * far};
			way = atan2(place.y - backs[2].y, place.x - backs[2].x);
		}
		/* Their stalks part from the stem one by one, each in a bow of its own. */
		keep_loop(d->arena, &stalks, line_between(d->arena, backs[0], backs[1], place));
		if (form == BERRY_BUD) {
			const Rib rib = {{place.x - cos(way) * r, place.y - sin(way) * r}, way, 0, r * 2.3};
			keep_loop(d->arena, &bodies, drop_of(d->arena, &rib, 0.3, 0.44, 0.3, d->scale));
		} else {
			keep_loop(d->arena, &bodies, round_loop(d->arena, place, r, 1, 0));
		}
		/* A seed head wears a flat crown, and a berry shines. */
		if (form == BERRY_SEED) keep_loop(d->arena, &crowns, round_loop(d->arena, (Vec){place.x + cos(way) * r, place.y + sin(way) * r}, r * 0.72, 0.36, way));
		if (form == BERRY_ROUND && !d->is_line && each / d->scale > 4)
			keep_loop(d->arena, &shines, round_loop(d->arena, (Vec){place.x - each * 0.3, place.y - each * 0.32}, each * 0.2, 1, 0));
	}
	put_at(d, PUT_UNDER, &(Pen){.color = ink_of(d, thing->stem->species->own[SPECIES_COLOR]), .line_width = fmax(d->fine, radius * 0.06)}, &stalks);
	put_body(d, PUT_BODY, &(Pen){.color = color, .rim = rim * 0.6}, &bodies);
	put_body(d, PUT_OVER, &(Pen){.color = ink_back(d, color), .rim = fmax(rim * 0.4, 0.6)}, &crowns);
	put_at(d, PUT_INSIDE, &(Pen){.color = ink_back(d, color)}, &shines);
}

static void draw_tendril(Drawing *d, const Thing *thing, const Seat *seat) {
	const double *own = thing->own;
	Places lines[2];
	const int count = tendril_spots(d->arena, seat->at, thing->heading + seat->turn, thing->side, thing->length, own[TENDRIL_TURNS], thing->throws, lines);
	Loops shown = {0};
	for (int i = 0; i < count && seat->grown > 0.02; i++) {
		const Places part = up_to(d->arena, lines[i], seat->grown, 0);
		keep_loop(d->arena, &shown, line_through(d->arena, part.v, part.n));
	}
	const Rgba color = ink_of(d, own[TENDRIL_COLOR] ? own[TENDRIL_COLOR] : thing->stem->species->own[SPECIES_COLOR]);
	put_at(d, PUT_BODY, &(Pen){.color = color, .line_width = thing->length * 0.075, .taper = 0.4}, &shown);
}

void draw_plant_thing(Drawing *d, const Thing *thing, const Seat *seat) {
	switch (thing->sort) {
	case ON_LEAVES: draw_leaf(d, thing, seat); break;
	case ON_FLOWERS: draw_flower(d, thing, seat); break;
	case ON_BERRIES: draw_berries(d, thing, seat); break;
	default: draw_tendril(d, thing, seat);
	}
}
