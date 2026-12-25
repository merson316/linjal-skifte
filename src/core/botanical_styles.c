#include "botanical_parts.h"

/* How each of Botanical's styles lays its main stems, and what grows on them first: the second half of Linjal's
 * patternPlants.ts. The order in which things are thrown is Linjal's, so each number is drawn on a line of its own. */

enum { RANKS = 6 };
/* How large the flowers of a picture are beside each other, dealt out in turn. */
static const double RANK[RANKS] = {1.14, 0.66, 0.9, 0.56, 1, 0.74};

/* Which way something goes that's as likely to go either. */
static int either(Growing *g) { return thrown(g) < 0.5 ? 1 : -1; }

static Places new_places(Growing *g, int count) { return (Places){arena_alloc(g->arena, (size_t)count * sizeof(Vec)), count}; }

static Vec beyond(Vec at, double way, double far) { return (Vec){at.x + cos(way) * far, at.y + sin(way) * far}; }

/* So many of a list, dealt so that each comes up as evenly as its share allows. */
static const PlantSpecies **dealt_in_turn(Growing *g, const PlantSpecies *const *list, int count, int wanted, double roll) {
	const PlantSpecies **dealt = arena_alloc(g->arena, (size_t)wanted * sizeof *dealt);
	double owed[MOST_SPECIES], whole = 0;
	for (int i = 0; i < count; i++) whole += list[i]->own[SPECIES_SHARE];
	if (whole == 0) whole = 1;
	for (int i = 0; i < count; i++) owed[i] = list[i]->own[SPECIES_SHARE] / whole * (i ? 1 - roll : roll);
	for (int k = 0; k < wanted; k++) {
		int next = 0;
		for (int i = 0; i < count; i++) {
			owed[i] += list[i]->own[SPECIES_SHARE] / whole;
			if (owed[i] > owed[next] + 1e-9) next = i;
		}
		owed[next] -= 1;
		dealt[k] = list[next];
	}
	return dealt;
}

/* The same of all there are, or of those that flower if any does. */
static const PlantSpecies **dealt_species(Growing *g, int wanted, double roll, bool flowering) {
	const Botanical *b = &g->what->p->botanical;
	const PlantSpecies *list[MOST_SPECIES];
	int count = 0;
	for (int i = 0; flowering && i < b->species_count; i++)
		if (list_count(g, &b->species[i], ON_FLOWERS)) list[count++] = &b->species[i];
	if (!count)
		for (; count < b->species_count; count++) list[count] = &b->species[count];
	return dealt_in_turn(g, list, count, wanted, roll);
}

/* What grows on each of the main stems: of only a few, one flowers if anything does. */
static const PlantSpecies **dealt_stems(Growing *g, int count) {
	const PlantSpecies **dealt = dealt_species(g, count, thrown(g), false);
	bool flowers = false;
	for (int i = 0; i < count; i++) flowers |= list_count(g, dealt[i], ON_FLOWERS) > 0;
	if (flowers) return dealt;
	const Botanical *b = &g->what->p->botanical;
	dealt[0] = &b->species[0];
	for (int i = b->species_count - 1; i >= 0; i--)
		if (list_count(g, &b->species[i], ON_FLOWERS)) dealt[0] = &b->species[i];
	return dealt;
}

/* --- Trailing and Foliage --- */

/* The spot at which a stem that goes round comes in over an edge of the picture. */
static int entry_of(const Growing *g, Places spots) {
	const Vec first = spots.v[0], last = spots.v[spots.n - 1];
	const bool across = fabs(last.x - first.x) > HAIR, is_back = across ? last.x < first.x : last.y < first.y;
	const double side = across ? g->what->w : g->what->h;
	int best = 0;
	double most = 0;
	for (int i = 0; i < spots.n; i++) {
		const double inside = mod((across ? spots.v[i].x : spots.v[i].y) + HAIR, side);
		if (!i || (is_back ? inside > most : inside < most)) most = inside, best = i;
	}
	return best % (spots.n - 1);
}

/* How a long stem swings to either side of its middle line. */
typedef struct {
	double swell, waves, phase, a, b, stray;
} Swing;

static double swing_at(const Swing *s, double t) {
	return s->swell * (sin(TAU * (s->waves * t + s->phase)) + s->stray * 0.3 * sin(TAU * ((s->waves + 1) * t + s->a)) +
		s->stray * 0.24 * sin(TAU * (fmax(s->waves - 1, 1) * t + s->b)));
}

/* Long stems that wind side by side over the edges, `asked` leaves apart, with a branch curling into every bend. */
static void trail(Growing *g, double asked, double most, bool has_branches) {
	const double w = g->what->w, h = g->what->h, unit = g->unit, stray = g->what->p->stray, wanted = g->what->p->angle * PI / 180;
	const Vec ways[] = {{w, 0}, {0, h}, {w, h}, {w, -h}};
	int nearest = 0;
	double least = INFINITY;
	for (int i = 0; i < 4; i++) {
		const double off = fabs(sin(atan2(ways[i].y, ways[i].x) - wanted));
		if (off < least - 1e-9) least = off, nearest = i;
	}
	Vec run = ways[nearest];
	/* Run the way that's asked, not its opposite. */
	if (cos(atan2(run.y, run.x) - wanted) < 0) run = (Vec){-run.x, -run.y};
	const Vec other = nearest == 1 ? (Vec){w, 0} : (Vec){0, h};
	const double length = hypot(run.x, run.y);
	const Vec normal = {-run.y / length, run.x / length};
	const double between = fabs(other.x * normal.x + other.y * normal.y);
	const int count = (int)fmax(js_round(between / (unit * asked)), 1);
	const double room = between / count;
	const int waves = (int)fmax(js_round(length / (room * 2.15)), 1);
	const double start_x = thrown(g), start_y = thrown(g), phase = thrown(g);
	Stem **stems = arena_alloc(g->arena, (size_t)count * sizeof *stems);
	const PlantSpecies **dealt = dealt_stems(g, count);
	for (int i = 0; i < count; i++) {
		const double a = thrown(g), b = thrown(g), c = thrown(g);
		const Swing swing = {room * lerp(0.1, most, dealt[i]->own[SPECIES_ARCH]), waves, phase + i * 0.5, a, b, stray};
		const int last = (int)fmax(ceil(length * 1.2 / (unit * 0.11)), 12);
		const double aside = i + (c - 0.5) * 0.16 * stray;
		const Vec from = {w * start_x + other.x * aside / count, h * start_y + other.y * aside / count};
		Stem stem = {.spots = new_places(g, last + 1), .species = dealt[i], .width = unit * 0.05 * dealt[i]->own[SPECIES_THICKNESS], .taper = 1,
			.is_endless = true, .scale = 1, .shrink = 0.4, .from = i % 3 * 0.1, .to = 0.9 + i % 3 * 0.1};
		for (int k = 0; k <= last; k++) {
			const double t = (double)k / last, off = swing_at(&swing, t);
			stem.spots.v[k] = (Vec){from.x + run.x * t + normal.x * off, from.y + run.y * t + normal.y * off};
		}
		stem.entry = entry_of(g, stem.spots);
		stems[i] = planted(g, stem);
	}
	/* Into the hollow of each bend, a branch that leaves well before it and curls round. */
	Stem **twigs = arena_alloc(g->arena, (size_t)count * waves * 2 * sizeof *twigs);
	int twig_count = 0;
	for (int i = 0; has_branches && i < count; i++) {
		const int last = stems[i]->spots.n - 1;
		for (int bend = 0; bend < waves * 2; bend++) {
			const double t = mod((bend + 0.5) / 2 / waves - phase - i * 0.5, 1);
			/* Which side of its own middle line the stem is on there. */
			const int at = (int)js_round(t * last), side = sin(TAU * (waves * t + phase + i * 0.5)) > 0 ? 1 : -1;
			const double a = thrown(g), b = thrown(g), reach = room * lerp(0.56, 0.7, a), on = room * lerp(0.02, 0.2, b) / length;
			const int back = (int)js_round(0.36 / waves * last), spot = at - back > 1 ? at - back : 1;
			const Vec crest = stems[i]->spots.v[at];
			const Vec to = {crest.x - normal.x * side * reach + run.x * on, crest.y - normal.y * side * reach + run.y * on};
			twigs[twig_count++] = planted(g, twig_to(g, stems[i], spot, to, 0.62, 0.3, stems[i]->scale));
		}
	}
	const int first = (int)floor(thrown(g) * RANKS);
	for (int i = 0; i < twig_count; i++) {
		const double rank = RANK[(first + i) % RANKS];
		with_end(g, twigs[i], (Ending){.radius = room * 0.3 * 1.12, .blooms = 1, .rank = rank, .is_leading = rank > 0.8});
	}
	for (int i = 0; i < twig_count; i++) with_leaves(g, twigs[i], 0.16, 0.84);
	for (int i = 0; i < count; i++) with_leaves(g, stems[i], 0, 0.995);
}

static void lay_trailing(Growing *g) { trail(g, 3.3, 0.34, true); }

/* Stems side by side in a bed, close enough for their leaves to lie over each other. */
static void lay_foliage(Growing *g) { trail(g, 1.75, 0.55, false); }

/* --- Scattered --- */

static double nearest_copy(double off, double side) { return off - side * js_round(off / side); }

/* Places all over, thrown one at a time to where there's most room of a dozen. */
static Places strewn_places(Growing *g, int count) {
	Places places = new_places(g, count);
	const double w = g->what->w, h = g->what->h;
	for (int i = 0; i < count; i++) {
		double most = -1;
		for (int tried = 0; tried < 14; tried++) {
			const double x = thrown(g), y = thrown(g);
			const Vec at = {w * x, h * y};
			double off = INFINITY;
			for (int k = 0; k < i; k++) off = fmin(off, hypot(nearest_copy(at.x - places.v[k].x, w), nearest_copy(at.y - places.v[k].y, h)));
			if (off > most) most = off, places.v[i] = at;
		}
	}
	return places;
}

/* Cut sprigs lying about, each clear of the next, with small ones and single leaves between. */
static void lay_scattered(Growing *g) {
	const double unit = g->unit, stray = g->what->p->stray, across = unit * 2.7;
	const int count = (int)clamp(js_round(g->what->w * g->what->h / (across * across)), 1, 400);
	const PlantSpecies **dealt = dealt_stems(g, count);
	const Places places = strewn_places(g, count);
	Stem *sprigs[400];
	for (int i = 0; i < count; i++) {
		const double turn = thrown(g), length = thrown(g), bow = thrown(g), way = g->what->p->angle * PI / 180 + (turn - 0.5) * TAU * stray;
		const double reach = unit * lerp(1.05, 1.35, length), dx = cos(way) * reach, dy = sin(way) * reach;
		const double arch = dealt[i]->own[SPECIES_ARCH] * (bow < 0.5 ? -1 : 1) * lerp(0.5, 1.2, fabs(bow - 0.5) * 2);
		const Vec at = places.v[i];
		sprigs[i] = planted(g, stem_between(g, (Vec){at.x - dx, at.y - dy}, (Vec){at.x + dx * 0.8, at.y + dy * 0.8}, arch, dealt[i], 0.86, 0));
	}
	const int first = (int)floor(thrown(g) * RANKS);
	for (int i = 0; i < count; i++) {
		const double rank = RANK[(first + i) % RANKS];
		with_end(g, sprigs[i], (Ending){.radius = unit * 0.75, .blooms = 1, .rank = rank, .is_leading = rank > 0.8});
	}
	for (int i = 0; i < count; i++) with_leaves(g, sprigs[i], 0.2, 0.86);
}

/* --- Meadow --- */

/* Plants rising from the foot, the tall ones first, thinning out towards the sky. */
static void lay_meadow(Growing *g) {
	const Botanical *b = &g->what->p->botanical;
	const double w = g->what->w, h = g->what->h, unit = g->unit, stray = g->what->p->stray;
	const int count = (int)clamp(js_round(w / (unit * 0.62)), 3, 160);
	Stem *stems[160];
	for (int i = 0; i < count; i++) {
		double throws[6], whole = 0;
		for (int k = 0; k < 6; k++) throws[k] = thrown(g);
		for (int k = 0; k < b->species_count; k++) whole += b->species[k].own[SPECIES_SHARE];
		int which = 0;
		for (double left = throws[0] * whole; which < b->species_count - 1 && (left -= b->species[which].own[SPECIES_SHARE]) >= 0;) which++;
		const PlantSpecies *species = &b->species[which];
		const double x = (i + 0.5 + (throws[1] - 0.5) * stray) / count * w;
		/* Every third or so stands tall, the others fill in under it. */
		const double rank = (const double[]){1, 0.5, 0.72}[i % 3], scale = lerp(0.62, 1, throws[4]) * lerp(0.85, 1, rank);
		/* Low enough to keep its flower in the picture. */
		const double tall = fmin(h * lerp(0.3, 0.86, rank * lerp(1 - 0.5 * stray, 1, throws[2])), h - unit * scale * 1.1 * head_of(g, species));
		const double lean = (throws[3] - 0.5) * tall * 0.5 * species->own[SPECIES_ARCH] * (0.5 + stray);
		const double arch = -(lean > 0 ? 1.0 : lean < 0 ? -1.0 : 0.0) * species->own[SPECIES_ARCH] * 0.35;
		stems[i] = planted(g, stem_between(g, (Vec){x, h + unit * 0.3}, (Vec){x + lean, h - tall}, arch, species, scale, throws[5] * 0.4));
	}
	/* The tall ones are the large ones. */
	for (int i = 0; i < count; i++)
		with_end(g, stems[i], (Ending){.radius = unit * 0.7, .blooms = 1, .rank = (const double[]){1.1, 0.7, 0.86}[i % 3], .is_leading = i % 3 == 0});
	for (int i = 0; i < count; i++) with_leaves(g, stems[i], 0.08, 0.84);
}

static double room_in_meadow(void *context, Vec at) {
	const Growing *g = context;
	const double along = at.x / g->unit, seed = g->what->seed, swell = sin(along * 0.41 + seed) * 0.5 + sin(along * 0.93 + seed * 1.7) * 0.5;
	return at.y - (g->what->h - g->what->h * (0.5 + swell * 0.16));
}

/* --- Wreath and Border --- */

/* What a garland goes round, up both sides from the foot: an ellipse, or a frame with round corners. */
typedef struct {
	bool is_frame;
	double unit, half_w, half_h, corner; /* how far it is from the middle to its middle line */
	Vec middle;
	double length;
} GarlandWay;

static GarlandWay course_of(const Growing *g, bool is_frame) {
	const double w = g->what->w, h = g->what->h, shorter = fmin(w, h), unit = g->unit;
	GarlandWay c = {.is_frame = is_frame, .unit = unit, .middle = {w / 2, h / 2}};
	if (is_frame) {
		const double size = g->what->size, inset = fmin(size * 0.85, shorter * 0.2);
		c.half_w = w / 2 - inset;
		c.half_h = h / 2 - inset;
		c.corner = fmin(fmin(c.half_w, c.half_h), size) * 0.7;
		c.length = ((c.half_w - c.corner) * 2 + (c.half_h - c.corner) * 2 + c.corner * PI / 2 * 2) * 2;
		return c;
	}
	/* Round, and drawn out where the picture is wide or tall. */
	const double radius = fmax(shorter * 0.5 - fmax(unit * 0.92, shorter * 0.12), shorter * 0.2);
	const double drawn = radius * lerp(1, 1.42, clamp(fmax(w, h) / shorter - 1, 0, 0.8) / 0.8);
	c.half_w = w > h ? drawn : radius;
	c.half_h = w > h ? radius : drawn;
	c.length = (c.half_w + c.half_h) / 2 * PI * 2;
	return c;
}

/* A corner of the frame, turned from the way `start` by how far on it is. */
static Vec corner_at(const GarlandWay *c, double on, double x, double y, double start) {
	return beyond((Vec){x, y}, start - on / c->corner, c->corner);
}

/* Round the frame from the middle of the foot, to the right and up. */
static Vec ahead(const GarlandWay *c, double off) {
	const double a = (c->half_w - c->corner) * 2 / 2, b = (c->half_h - c->corner) * 2, round = c->corner * PI / 2;
	if (off < a) return (Vec){off, c->half_h};
	if (off < a + round) return corner_at(c, off - a, a, c->half_h - c->corner, PI / 2);
	if (off < a + round + b) return (Vec){c->half_w, c->half_h - c->corner - (off - a - round)};
	if (off < a + round * 2 + b) return corner_at(c, off - (a + round + b), a, c->corner - c->half_h, 0);
	return (Vec){a - (off - a - round * 2 - b), -c->half_h};
}

/* A place so far round, from -0.5 to 0.5, and so far out from the middle line. */
static Vec garland_at(const GarlandWay *c, double t, double out) {
	if (!c->is_frame) {
		const double way = PI / 2 - t * TAU;
		return (Vec){c->middle.x + cos(way) * (c->half_w + out), c->middle.y + sin(way) * (c->half_h + out)};
	}
	const double off = fmin(fabs(t), 0.5) * c->length;
	const Vec at = ahead(c, off);
	const double wave = sin(off / c->length * TAU * js_round(c->length / (c->unit * 4.2))) * c->unit;
	return (Vec){c->middle.x + (t < 0 ? -1 : 1) * at.x * (1 + (out - wave * 0.12) / fmax(c->half_w, 1)),
		c->middle.y + at.y * (1 + (out - wave * 0.12) / fmax(c->half_h, 1))};
}

enum { MOST_STRANDS = 3 };
/* Stems wound round each other that climb both sides from the foot, and all but meet. */
static void add_garland(Growing *g, const GarlandWay *c, int strands, Stem **stems) {
	const double unit = g->unit, length = c->length / 2;
	const PlantSpecies **dealt = dealt_species(g, strands, thrown(g), false);
	const int count = (int)fmax(ceil(length / (unit * 0.11)), 8);
	const double twists = fmax(js_round(length / (unit * 1.9)), 1), phase = thrown(g), wide = unit * 0.15;
	for (int i = 0; i < 2 * strands; i++) {
		const int side = i < strands ? 1 : -1, strand = i % strands;
		Stem stem = {.spots = new_places(g, count + 1), .species = dealt[strand], .width = unit * 0.045 * dealt[strand]->own[SPECIES_THICKNESS], .taper = 0.45,
			.scale = 1, .shrink = 0.75, .from = 0.05 * strand, .to = 0.9};
		for (int k = 0; k <= count; k++) {
			const double t = (double)k / count, wound = sin(TAU * (twists * t / 2 + phase + (double)strand / strands));
			/* They start from the foot a little apart, and end where the other side's do. */
			stem.spots.v[k] = garland_at(c, side * (0.012 * strand + t * (0.488 - 0.03 * strand)), wound * wide);
		}
		stems[i] = planted(g, stem);
	}
}

/* Flowers gathered in one place of a garland, so many at most: the largest in the middle, buds to its ends. */
static void add_cluster(Growing *g, const GarlandWay *c, Stem **stems, int stem_count, double t, int count, double scale) {
	/* How far along, how far out and how large each is, and whether it's one that the picture is about, or a bud. */
	static const struct {
		double along, out, rank;
		bool is_leading, is_bud;
	} CLUSTER[] = {{0, 0.05, 1.16, true, false}, {1.18, -0.2, 0.86, true, false}, {-1.12, 0.24, 0.76, true, false}, {0.62, 0.72, 0.5, false, false},
		{-0.5, -0.7, 0.56, false, false}, {2.02, 0.22, 0.52, false, false}, {-1.95, -0.12, 0.46, false, true}, {2.6, -0.24, 0.4, false, true}};
	const double unit = g->unit, step = unit * 0.78 * scale / c->length;
	const PlantSpecies **sorts = dealt_species(g, count, 1, true);
	const Vec middle = garland_at(c, t, 0);
	const int mirrored = either(g);
	for (int i = 0; i < count; i++) {
		const Vec place = garland_at(c, t + mirrored * CLUSTER[i].along * step, CLUSTER[i].out * unit * 0.78 * scale);
		/* From whichever stem comes nearest, a little before it. */
		Stem *stem = stems[0];
		int nearest = 1;
		double least = INFINITY;
		for (int k = 0; k < stem_count; k++) {
			for (int spot = 2; spot < stems[k]->spots.n - 3; spot++) {
				const double far = distance(stems[k]->spots.v[spot], place);
				if (far < least - HAIR) least = far, stem = stems[k], nearest = spot;
			}
		}
		const int before = (int)js_round(unit * 0.5 / (unit * 0.11)), back = nearest - before > 1 ? nearest - before : 1;
		/* It looks away from the middle of them, so they open out all round. */
		const double outwards = atan2(place.y - middle.y, place.x - middle.x);
		const Vec from = stem->spots.v[back], to = i ? beyond(place, outwards, -unit * 0.1) : place;
		const Places spots = arched_to(g->arena, from, way_along(stem->spots, back), to, clamp(0.5, 0, distance(place, from)), unit * 0.09);
		Stem twig = twig_along(g, stem, back, spots, scale, 0.64);
		twig.species = sorts[i];
		Stem *kept = planted(g, twig);
		with_end(g, kept, (Ending){unit * 0.9 * scale, 9, CLUSTER[i].rank, 0.42, CLUSTER[i].is_leading, CLUSTER[i].is_bud});
		with_leaves(g, kept, 0.3, 0.7);
	}
}

/* Where a garland's flowers are gathered: so far round, so many, and how large. */
typedef struct {
	double t, scale;
	int count;
} Gathered;

/* A garland with its flowers gathered in two places, across from each other. */
static void dress(Growing *g, const GarlandWay *c, const Gathered places[2], int strands) {
	enum { SORTS = 60 };
	const double unit = g->unit;
	Stem *stems[2 * MOST_STRANDS];
	const int stem_count = 2 * strands;
	add_garland(g, c, strands, stems);
	for (int i = 0; i < 2; i++) add_cluster(g, c, stems, stem_count, places[i].t, places[i].count, places[i].scale);
	/* Short twigs to one side and the other: berries, a bud, a spray of leaves. */
	const PlantSpecies **sorts = dealt_species(g, SORTS, thrown(g), false);
	for (int k = 0, twigs = 0; k < stem_count; k++) {
		const int count = (int)fmax(js_round(length_of_spots(stems[k]->spots) / (unit * 1.5)), 1), last = stems[k]->spots.n - 1;
		for (int i = 0; i < count; i++) {
			const int spot = (int)clamp(js_round((i + 0.2 + thrown(g) * 0.5) / count * last), 1, last - 4);
			const double way = way_along(stems[k]->spots, spot) + (i % 2 ? 0.7 : -0.7), far = unit * lerp(0.5, 0.85, thrown(g));
			Stem twig = twig_to(g, stems[k], spot, beyond(stems[k]->spots.v[spot], way, far), 0.55, 0.36, stems[k]->scale);
			twig.species = sorts[twigs++ % SORTS];
			Stem *kept = planted(g, twig);
			with_end(g, kept, (Ending){.radius = unit * 0.4, .blooms = 0.3, .rank = 1, .is_bud = true});
			with_leaves(g, kept, 0.2, 0.86);
		}
		with_end(g, stems[k], (Ending){.radius = unit * 0.4, .rank = 1});
	}
	for (int k = 0; k < stem_count; k++) with_leaves(g, stems[k], 0.02, 0.97);
}

static void lay_wreath(Growing *g) {
	const GarlandWay c = course_of(g, false);
	const int side = either(g);
	const double turn = thrown(g), across = thrown(g);
	dress(g, &c, (Gathered[]){{side * lerp(0.015, 0.09, turn), 1, 8}, {-side * lerp(0.42, 0.47, across), 0.74, 4}}, 3);
}

/* Flowers round to a lower corner on one side, and to the upper one across from it. */
static void lay_border(Growing *g) {
	const GarlandWay c = course_of(g, true);
	const int side = either(g);
	const double foot = c.half_w - c.corner, up = (c.half_h - c.corner) * 2, round = c.corner * PI / 2;
	dress(g, &c, (Gathered[]){{side * ((foot + round / 2) / c.length), 0.92, 8}, {-side * ((foot + round * 1.5 + up) / c.length), 0.84, 6}}, 2);
}

static double room_in_wreath(void *context, Vec at) {
	const Growing *g = context;
	const GarlandWay c = course_of(g, false);
	const double x = at.x - c.middle.x, y = at.y - c.middle.y, out = hypot(x / c.half_w, y / c.half_h), least = fmin(c.half_w, c.half_h);
	/* Right in the middle there's no way out to measure along: it's as far as it gets. */
	return fmin(g->unit * 0.7, least * 0.45) - fabs(out > 0 ? (out - 1) * hypot(x, y) / out : least);
}

static double room_in_border(void *context, Vec at) {
	const Growing *g = context;
	const GarlandWay c = course_of(g, true);
	const double dx = fabs(at.x - c.middle.x) - c.half_w + c.corner, dy = fabs(at.y - c.middle.y) - c.half_h + c.corner;
	return g->unit * 0.8 - fabs(hypot(fmax(dx, 0), fmax(dy, 0)) + fmin(fmax(dx, dy), 0) - c.corner);
}

/* --- Pressed --- */

/* Roots, thin and wandering, down from the foot of a plant that was lifted whole. */
static void add_roots(Growing *g, const Stem *stem, double length) {
	enum { ROOTS = 7, STEPS = 12 };
	const double down = way_along(stem->spots, 0) + PI;
	for (int i = 0; i < ROOTS; i++) {
		const double a = thrown(g), b = thrown(g), c = thrown(g), fan = i / (ROOTS - 1.0) - 0.5;
		const double reach = length * lerp(1, 0.62, fabs(fan) * 2) * lerp(0.75, 1.1, a);
		double way = down + fan * 1.9;
		Stem root = {.spots = new_places(g, STEPS + 1), .species = stem->species, .width = fmax(stem->width * lerp(0.62, 0.34, fabs(fan) * 2), g->unit * 0.012),
			.taper = 0.22, .to = 0.5, .scale = stem->scale, .shrink = 0.4};
		root.spots.v[0] = stem->spots.v[0];
		for (int k = 0; k < STEPS; k++) {
			/* They spread, then turn down again, wavering as they go. */
			way += (down - way) * 0.09 + sin(k * lerp(0.7, 1.2, b) + c * TAU) * 0.2;
			root.spots.v[k + 1] = beyond(root.spots.v[k], way, reach / STEPS);
		}
		planted(g, root);
	}
}

/* One plant whole on its sheet, root and all; with more species, one of each side by side. */
static void lay_pressed(Growing *g) {
	const Botanical *b = &g->what->p->botanical;
	const double w = g->what->w, h = g->what->h, unit = g->unit;
	const int count = (int)clamp(floor(w / (h * 0.5)), 1, b->species_count);
	const double each = w / (count + (count > 1 ? 0.6 : 0)), reach = fmin(each * 0.46, h * 0.5);
	/* Large for its sheet, by half of what it would take to fill it. */
	const double scale = clamp(sqrt(h * 0.34 / unit), 0.6, 2) * (count > 1 ? 0.8 : 1);
	Stem *plants[MOST_SPECIES];
	for (int i = 0; i < count; i++) {
		const double middle = w / 2 + (i - (count - 1) / 2.0) * each, lean = (thrown(g) - 0.5) * 0.12, bow = thrown(g), foot = h * 0.13;
		const Vec root = {middle - lean * h, h - foot - h * 0.04}, tip = {middle + lean * h, h * lerp(0.25, 0.29, thrown(g))};
		const double arch = (bow < 0.5 ? -1 : 1) * b->species[i].own[SPECIES_ARCH] * 0.45;
		plants[i] = planted(g, stem_between(g, root, tip, arch, &b->species[i], scale, 0));
		add_roots(g, plants[i], foot);
	}
	for (int k = 0; k < count; k++) {
		Stem *stem = plants[k];
		with_end(g, stem, (Ending){fmin(unit * scale, room_over(g, stem)), 9, 1.1, 0.4, true, false});
		const double length = length_of_spots(stem->spots);
		const int branches = (int)fmax(js_round(length / (unit * scale * 0.95)), 2), first = either(g);
		Stem **twigs = arena_alloc(g->arena, (size_t)branches * sizeof *twigs);
		for (int i = 0; i < branches; i++) {
			const double t = lerp(0.24, 0.72, (double)i / (branches - 1));
			const int spot = (int)js_round(t * (stem->spots.n - 1)), side = i % 2 ? first : -first;
			const double way = way_along(stem->spots, spot) + side * lerp(0.95, 0.6, t);
			const double far = fmin(length * 0.46, reach) * lerp(1, 0.55, t) * lerp(0.85, 1.05, thrown(g));
			twigs[i] = planted(g, twig_to(g, stem, spot, beyond(stem->spots.v[spot], way, far), 0.6, 0.42, scale * lerp(0.9, 0.66, t)));
		}
		for (int i = 0; i < branches; i++)
			with_end(g, twigs[i], (Ending){.radius = unit * scale, .rank = (const double[]){0.86, 0.62, 0.5, 0.7}[i % 4], .blooms = 1.2, .is_bud = i % 3 == 1});
		with_leaves(g, stem, 0.06, 0.82);
		for (int i = 0; i < branches; i++) with_leaves(g, twigs[i], 0.24, 0.86);
	}
}

/* It stands alone: nothing is put in round it but what's its own. */
static double no_room(void *context, Vec at) {
	(void)context, (void)at;
	return 0;
}

/* --- Climbing --- */

/* A line that curls in on itself as a scroll does: so many radians round, `side` way, ever tighter, to 0.42 of how wide its
 * first turn is. */
static Places volute_from(Growing *g, Vec from, double heading, int side, double radius, double turn, double step) {
	const double left = 0.42, length = radius * turn * (1 + left) / 2;
	const int count = (int)clamp(ceil(length / step), 6, 90);
	Places spots = new_places(g, count + 1);
	spots.v[0] = from;
	for (int i = 0; i < count; i++) {
		const double by = length / count / (radius * lerp(1, left, (i + 0.5) / count));
		spots.v[i + 1] = beyond(spots.v[i], heading + side * by / 2, length / count);
		heading += side * by;
	}
	return spots;
}

/* Vines that rise from the foot of the picture, with scrolls to either side that curl round a flower. */
static void lay_climbing(Growing *g) {
	const double w = g->what->w, h = g->what->h, unit = g->unit, stray = g->what->p->stray;
	const int count = (int)fmax(js_round(w / clamp(unit * 5.2, h * 0.55, h * 1.3)), 1);
	const double room = w / count;
	const int scrolls = (int)fmax(js_round(h / (room * 0.44)), 2);
	const double radius = fmin(room * 0.235, h / scrolls * 0.62);
	const PlantSpecies **dealt = dealt_stems(g, count);
	Stem **stems = arena_alloc(g->arena, (size_t)count * sizeof *stems), **twigs = arena_alloc(g->arena, (size_t)count * scrolls * sizeof *twigs);
	int *firsts = arena_alloc(g->arena, (size_t)count * sizeof *firsts), twig_count = 0;
	for (int i = 0; i < count; i++) {
		const double a = thrown(g), b = thrown(g), c = thrown(g), middle = (i + 0.5 + (a - 0.5) * 0.12 * stray) * room;
		const double from = h + unit * 0.2, to = -unit * 0.1;
		const int steps = (int)fmax(ceil((from - to) / (unit * 0.11)), 12);
		firsts[i] = b < 0.5 ? 1 : -1;
		Stem stem = {.spots = new_places(g, steps + 1), .species = dealt[i], .width = unit * 0.075 * dealt[i]->own[SPECIES_THICKNESS], .taper = 0.35, .scale = 1,
			.shrink = 0.4, .to = 0.9};
		for (int k = 0; k <= steps; k++) {
			const double t = (double)k / steps;
			/* It leans away from each scroll it sends out. */
			stem.spots.v[k] = (Vec){middle + firsts[i] * cos(PI * scrolls * t) * radius * lerp(0.25, 0.42, c), lerp(from, to, t)};
		}
		stems[i] = planted(g, stem);
	}
	const int start = (int)floor(thrown(g) * RANKS);
	for (int i = 0; i < count; i++) {
		const int last = stems[i]->spots.n - 1;
		for (int k = 0; k < scrolls; k++) {
			const double a = thrown(g), b = thrown(g);
			const int side = k % 2 ? firsts[i] : -firsts[i], spot = (int)clamp(js_round((k + 0.12) / scrolls * last), 2, last - 4);
			const Places spots = volute_from(g, stems[i]->spots.v[spot], way_along(stems[i]->spots, spot) + side * 0.12, side, radius * lerp(0.92, 1.1, a) * 1.12,
				PI * lerp(1.12, 1.5, b), unit * 0.1);
			twigs[twig_count++] = planted(g, twig_along(g, stems[i], spot, spots, stems[i]->scale, 0.72));
		}
	}
	for (int i = 0; i < twig_count; i++) {
		const double rank = RANK[(start + i) % RANKS];
		with_end(g, twigs[i], (Ending){.radius = radius * 0.62, .blooms = 1, .rank = fmax(rank, 0.7), .is_leading = rank > 0.6});
	}
	for (int i = 0; i < twig_count; i++) with_leaves(g, twigs[i], 0.12, 0.8);
	for (int i = 0; i < count; i++) with_leaves(g, stems[i], 0.03, 0.97);
}

const struct PlantStyle PLANT_STYLES[] = {
	[BOTANICAL_TRAILING] = {lay_trailing, true, false, false, 1, NULL},
	[BOTANICAL_FOLIAGE] = {lay_foliage, true, false, false, 2.2, NULL},
	[BOTANICAL_CLIMBING] = {lay_climbing, false, false, false, 1, NULL},
	[BOTANICAL_SCATTERED] = {lay_scattered, true, true, false, 1, NULL},
	[BOTANICAL_MEADOW] = {lay_meadow, false, false, true, 1, room_in_meadow},
	[BOTANICAL_WREATH] = {lay_wreath, false, false, false, 1.6, room_in_wreath},
	[BOTANICAL_BORDER] = {lay_border, false, false, false, 1, room_in_border},
	[BOTANICAL_PRESSED] = {lay_pressed, false, false, true, 1, no_room},
};
